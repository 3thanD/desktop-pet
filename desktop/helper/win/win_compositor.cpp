// Win32 implementation of the Compositor adapter. Compiled only on Windows.
// The process is per-monitor DPI aware v2 (dpi_awareness.cpp), so every Win32
// coordinate here is in physical pixels; we convert to Qt logical pixels with the
// same formulas Qt uses (qt_screen_model.h).
#include "win_compositor.h"
#include "qt_screen_model.h"
#include "monitor_names.h"

#include <QFileInfo>
#include <QHash>
#include <QtGlobal>
#include <algorithm>
#include <iterator>
#include <string>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shellscalingapi.h>

namespace {

QRect toQRect(const RECT &r)
{
    return QRect(QPoint(r.left, r.top), QSize(r.right - r.left, r.bottom - r.top));
}

int monitorDpi(HMONITOR h)
{
    UINT dx = 0, dy = 0;
    if (SUCCEEDED(GetDpiForMonitor(h, MDT_EFFECTIVE_DPI, &dx, &dy)) && dx > 0)
        return int(dx);
    return 96;
}

struct RawMonitor {
    HMONITOR h;
    MONITORINFOEXW info;
};

BOOL CALLBACK enumMonitorProc(HMONITOR h, HDC, LPRECT, LPARAM p)
{
    RawMonitor m{};
    m.h = h;
    m.info.cbSize = sizeof(MONITORINFOEXW);
    if (GetMonitorInfoW(h, &m.info))   // Qt skips monitors whose info it can't read, too
        reinterpret_cast<QList<RawMonitor> *>(p)->append(m);
    return TRUE;
}

QString className(HWND h)
{
    wchar_t buf[256];
    const int n = GetClassNameW(h, buf, 256);
    return n > 0 ? QString::fromWCharArray(buf, n) : QString();
}

// The desktop, wallpaper host and taskbars: never "windows" for the pet.
bool isShellWindow(HWND h)
{
    if (!h || h == GetShellWindow() || h == GetDesktopWindow())
        return true;
    const QString cls = className(h);
    return cls == QLatin1String("Progman") || cls == QLatin1String("WorkerW")
        || cls == QLatin1String("Shell_TrayWnd") || cls == QLatin1String("Shell_SecondaryTrayWnd");
}

bool isCloaked(HWND h)
{
    DWORD cloaked = 0;
    return SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0;
}

QString windowTitle(HWND h)
{
    const int len = GetWindowTextLengthW(h);
    if (len <= 0)
        return QString();
    std::wstring buf(size_t(len) + 1, L'\0');
    const int n = GetWindowTextW(h, buf.data(), len + 1);
    return QString::fromWCharArray(buf.data(), std::max(n, 0));
}

// Lower-case executable base name without ".exe", e.g. "wezterm-gui". "" if unreadable
// (elevated processes deny PROCESS_QUERY_LIMITED_INFORMATION to non-elevated callers).
QString processApp(DWORD pid)
{
    static QHash<DWORD, QString> cache;
    auto it = cache.constFind(pid);
    if (it != cache.constEnd())
        return *it;
    QString app;
    if (HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
        wchar_t path[MAX_PATH * 4];
        DWORD size = DWORD(std::size(path));
        if (QueryFullProcessImageNameW(proc, 0, path, &size)) {
            app = QFileInfo(QString::fromWCharArray(path, int(size))).fileName().toLower();
            if (app.endsWith(QLatin1String(".exe")))
                app.chop(4);
        }
        CloseHandle(proc);
    }
    cache.insert(pid, app);
    return app;
}

// Visible bounds without the invisible resize borders of Windows 10/11.
QRect visibleBounds(HWND h)
{
    RECT r{};
    if (SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof(r))) && r.right > r.left)
        return toQRect(r);
    if (GetWindowRect(h, &r))
        return toQRect(r);
    return QRect();
}

// Fullscreen = the window rect covers its whole monitor (not just the work area) and it
// is not an ordinary maximized captioned window (those extend past the monitor by their
// invisible borders when the taskbar auto-hides). The shell is excluded by callers.
bool isFullscreenWindow(HWND h)
{
    RECT wr{};
    if (!GetWindowRect(h, &wr))
        return false;
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi))
        return false;
    const RECT &m = mi.rcMonitor;
    const bool covers = wr.left <= m.left && wr.top <= m.top && wr.right >= m.right && wr.bottom >= m.bottom;
    if (!covers)
        return false;
    const LONG style = GetWindowLongW(h, GWL_STYLE);
    const bool captioned = (style & WS_CAPTION) == WS_CAPTION;
    return !captioned || !IsZoomed(h);
}

// Windows the pet treats as real, visible top-level windows.
bool isCandidate(HWND h)
{
    if (!IsWindowVisible(h) || IsIconic(h))
        return false;
    const LONG ex = GetWindowLongW(h, GWL_EXSTYLE);
    if (ex & WS_EX_TOOLWINDOW)   // also skips the pet itself (Qt::Tool)
        return false;
    // Click-through overlays (e.g. GPU/game overlays spanning the screen) and
    // non-activatable helper surfaces are not windows a user sees as covering anything.
    if (ex & WS_EX_TRANSPARENT)
        return false;
    if ((ex & WS_EX_NOACTIVATE) && !(ex & WS_EX_APPWINDOW))
        return false;
    if (GetWindowTextLengthW(h) <= 0)
        return false;
    if (isCloaked(h))   // other virtual desktops, suspended UWP apps, hidden shell surfaces
        return false;
    return !isShellWindow(h);
}

BOOL CALLBACK enumWindowProc(HWND h, LPARAM p)
{
    reinterpret_cast<QList<HWND> *>(p)->append(h);
    return TRUE;
}

QString hwndId(HWND h)
{
    return QStringLiteral("0x") + QString::number(quintptr(h), 16);
}

HWND realForeground()
{
    HWND fg = GetForegroundWindow();
    return (fg && !isShellWindow(fg) && IsWindowVisible(fg)) ? fg : nullptr;
}

}  // namespace

WinCompositor::WinCompositor()
{
    QList<RawMonitor> raw;
    EnumDisplayMonitors(nullptr, nullptr, enumMonitorProc, reinterpret_cast<LPARAM>(&raw));

    QList<qtmodel::EnumeratedScreen> enumerated;
    for (int i = 0; i < raw.size(); ++i) {
        qtmodel::EnumeratedScreen e;
        e.enumIndex = i;
        e.name = qtBaseScreenName(raw[i].info);
        e.primary = (raw[i].info.dwFlags & MONITORINFOF_PRIMARY) != 0;
        enumerated.append(e);
    }
    const bool dedupe = QT_VERSION >= QT_VERSION_CHECK(6, 4, 0);
    const QList<qtmodel::EnumeratedScreen> ordered = qtmodel::qtScreenList(enumerated, dedupe);
    for (int i = 0; i < ordered.size(); ++i) {
        const RawMonitor &r = raw[ordered[i].enumIndex];
        WinMonitorInfo m;
        m.hmon = r.h;
        m.native = toQRect(r.info.rcMonitor);
        m.factor = qtmodel::scaleFactorForDpi(monitorDpi(r.h));
        m.logical = qtmodel::logicalScreenGeometry(m.native, m.factor);
        m.name = ordered[i].qtName();
        m.primary = ordered[i].primary;
        m.workspace = QString::number(i + 1);
        m_mons.append(m);
    }
}

bool WinCompositor::available() const
{
    return !m_mons.isEmpty();
}

const WinMonitorInfo *WinCompositor::monitorFor(void *hmon) const
{
    for (const WinMonitorInfo &m : m_mons)
        if (m.hmon == hmon)
            return &m;
    return m_mons.isEmpty() ? nullptr : &m_mons.first();
}

QList<Monitor> WinCompositor::monitors() const
{
    // Focus: the monitor of the foreground window; with only the desktop/taskbar focused,
    // the monitor under the pointer.
    HMONITOR focused = nullptr;
    if (HWND fg = realForeground()) {
        focused = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
    } else {
        POINT pt{};
        if (GetCursorPos(&pt))
            focused = MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY);
    }
    const WinMonitorInfo *fm = monitorFor(focused);
    QList<Monitor> out;
    for (const WinMonitorInfo &m : m_mons) {
        Monitor o;
        o.name = m.name;
        o.x = m.logical.x(); o.y = m.logical.y();
        o.w = m.logical.width(); o.h = m.logical.height();
        o.scale = m.factor;
        o.focused = (&m == fm);
        o.workspace = m.workspace;
        o.overlayOpen = false;
        out.append(o);
    }
    return out;
}

std::optional<Monitor> WinCompositor::focusedMonitor() const
{
    const QList<Monitor> mons = monitors();
    for (const Monitor &m : mons)
        if (m.focused)
            return m;
    if (!mons.isEmpty())
        return mons.first();
    return std::nullopt;
}

std::optional<QList<Window>> WinCompositor::listWindows() const
{
    QList<HWND> all;
    if (!EnumWindows(enumWindowProc, reinterpret_cast<LPARAM>(&all)))   // top of z-order first
        return std::nullopt;
    QList<Window> out;
    int rank = 0;
    for (HWND h : all) {
        if (!isCandidate(h))
            continue;
        const QRect nb = visibleBounds(h);
        if (nb.width() <= 0 || nb.height() <= 0)
            continue;
        const WinMonitorInfo *mon = monitorFor(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST));
        if (!mon)
            continue;
        const QRect lb = qtmodel::logicalRect(nb, mon->native.topLeft(), mon->factor);
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        Window w;
        w.id = hwndId(h);
        w.app = processApp(pid);
        w.title = windowTitle(h);
        w.pid = qint64(pid);
        w.x = lb.x(); w.y = lb.y(); w.w = lb.width(); w.h = lb.height();
        w.workspace = mon->workspace;
        w.floating = true;   // Windows windows overlap freely; z-order decides coverage
        w.fullscreen = isFullscreenWindow(h);
        w.focusRank = rank++;
        out.append(w);
    }
    return out;
}

std::optional<ActiveWindow> WinCompositor::activeWindow() const
{
    HWND fg = realForeground();
    if (!fg)
        return std::nullopt;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return ActiveWindow{processApp(pid), windowTitle(fg)};
}

std::optional<QPoint> WinCompositor::cursorPos() const
{
    POINT pt{};
    if (!GetCursorPos(&pt))
        return std::nullopt;
    const WinMonitorInfo *mon = monitorFor(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST));
    if (!mon)
        return std::nullopt;
    return qtmodel::logicalPoint(QPoint(pt.x, pt.y), mon->native.topLeft(), mon->factor);
}

std::optional<bool> WinCompositor::foregroundFullscreen() const
{
    QUERY_USER_NOTIFICATION_STATE state{};
    if (SUCCEEDED(SHQueryUserNotificationState(&state))
        && (state == QUNS_RUNNING_D3D_FULL_SCREEN || state == QUNS_PRESENTATION_MODE))
        return true;
    HWND fg = realForeground();
    return fg && !IsIconic(fg) && isFullscreenWindow(fg);
}
