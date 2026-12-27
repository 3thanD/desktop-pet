// macOS implementation of the Compositor adapter.
//
// Coordinates: CoreGraphics window bounds, CGDisplayBounds and CGEvent locations are all
// in points with the origin at the top left of the main display, which is exactly the
// space QScreen::geometry() uses on macOS. No conversion is needed.
//
// Permissions: nothing here triggers a privacy prompt. Window *titles* need Screen
// Recording permission, so they are simply left empty when macOS withholds them.
#include "mac_compositor.h"

#include <QHash>
#include <QRect>
#include <algorithm>
#include <cmath>
#include <libproc.h>
#include <unistd.h>

#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>

namespace {

// Lower-case executable name, e.g. "wezterm-gui", "ghostty", "terminal".
QString processApp(pid_t pid)
{
    static QHash<pid_t, QString> cache;
    const auto it = cache.constFind(pid);
    if (it != cache.constEnd())
        return *it;
    char path[PROC_PIDPATHINFO_MAXSIZE] = {0};
    QString app;
    if (proc_pidpath(pid, path, sizeof(path)) > 0)
        app = QString::fromUtf8(path).section(QLatin1Char('/'), -1).toLower();
    cache.insert(pid, app);
    return app;
}

// The pet's own windows.
bool isPet(pid_t pid)
{
    return pid == getpid() || processApp(pid) == QLatin1String("desktoppet");
}

double number(NSDictionary *d, CFStringRef key, double fallback)
{
    NSNumber *n = d[(__bridge NSString *)key];
    return [n isKindOfClass:[NSNumber class]] ? n.doubleValue : fallback;
}

QString text(NSDictionary *d, CFStringRef key)
{
    NSString *s = d[(__bridge NSString *)key];
    return [s isKindOfClass:[NSString class]] ? QString::fromNSString(s) : QString();
}

NSArray *onScreenWindows()
{
    // front to back
    return CFBridgingRelease(CGWindowListCopyWindowInfo(
        kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID));
}

}  // namespace

MacCompositor::MacCompositor()
{
    @autoreleasepool {
        for (NSScreen *s in NSScreen.screens) {
            const CGDirectDisplayID id =
                [s.deviceDescription[@"NSScreenNumber"] unsignedIntValue];
            const CGRect b = CGDisplayBounds(id);
            Screen m;
            m.name = QString::fromNSString(s.localizedName);   // what QScreen::name() returns
            m.x = int(std::lround(b.origin.x));
            m.y = int(std::lround(b.origin.y));
            m.w = int(std::lround(b.size.width));
            m.h = int(std::lround(b.size.height));
            m.scale = s.backingScaleFactor;
            if (@available(macOS 12.0, *))
                m.safeTop = int(std::ceil(s.safeAreaInsets.top));
            if (m.w > 0 && m.h > 0)
                m_screens.append(m);
        }
    }
}

bool MacCompositor::available() const { return !m_screens.isEmpty(); }

int MacCompositor::screenAt(double x, double y) const
{
    int best = -1;
    double bestDist = 0;
    for (int i = 0; i < m_screens.size(); ++i) {
        const Screen &s = m_screens[i];
        const double dx = std::max({double(s.x) - x, 0.0, x - double(s.x + s.w - 1)});
        const double dy = std::max({double(s.y) - y, 0.0, y - double(s.y + s.h - 1)});
        const double dist = dx * dx + dy * dy;
        if (best < 0 || dist < bestDist) {
            best = i;
            bestDist = dist;
        }
    }
    return best;
}

QList<Window> MacCompositor::windowsOnScreen(bool *ok) const
{
    QList<Window> out;
    @autoreleasepool {
        NSArray *list = onScreenWindows();
        *ok = list != nil;
        int rank = 0;
        for (NSDictionary *d in list) {
            // layer 0 = ordinary app windows; menus, the Dock, panels and the pet live above it
            if (number(d, kCGWindowLayer, -1) != 0 || number(d, kCGWindowAlpha, 1) <= 0.01)
                continue;
            const pid_t pid = pid_t(number(d, kCGWindowOwnerPID, 0));
            if (pid <= 0 || isPet(pid))
                continue;
            CGRect r = CGRectZero;
            NSDictionary *bounds = d[(__bridge NSString *)kCGWindowBounds];
            if (!bounds || !CGRectMakeWithDictionaryRepresentation((__bridge CFDictionaryRef)bounds, &r))
                continue;
            if (r.size.width < 40 || r.size.height < 40)   // invisible helper windows
                continue;
            const int si = screenAt(CGRectGetMidX(r), CGRectGetMidY(r));
            if (si < 0)
                continue;
            const Screen &s = m_screens[si];
            Window w;
            w.id = QString::number(qint64(number(d, kCGWindowNumber, 0)));
            w.app = processApp(pid);
            if (w.app.isEmpty())
                w.app = text(d, kCGWindowOwnerName).toLower();
            w.title = text(d, kCGWindowName);
            w.pid = pid;
            w.x = int(std::lround(r.origin.x));
            w.y = int(std::lround(r.origin.y));
            w.w = int(std::lround(r.size.width));
            w.h = int(std::lround(r.size.height));
            w.workspace = QString::number(si + 1);
            w.floating = true;   // Mac windows overlap freely; z-order decides coverage
            // full screen: spans the display from (at most) under the notch to the bottom edge
            w.fullscreen = w.x <= s.x && w.x + w.w >= s.x + s.w && w.y + w.h >= s.y + s.h
                && w.y <= s.y + s.safeTop;
            w.focusRank = rank++;
            out.append(w);
        }
    }
    return out;
}

std::optional<QList<Window>> MacCompositor::listWindows() const
{
    bool ok = false;
    const QList<Window> wins = windowsOnScreen(&ok);
    if (!ok)
        return std::nullopt;
    return wins;
}

int MacCompositor::focusedIndex(const QList<Window> &wins) const
{
    // The frontmost app's top window; with only the desktop focused, the pointer's screen.
    pid_t front = 0;
    @autoreleasepool {
        front = NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier;
    }
    for (const Window &w : wins)
        if (w.pid == front)
            return screenAt(w.x + w.w / 2.0, w.y + w.h / 2.0);
    if (const std::optional<QPoint> p = cursorPos())
        return screenAt(p->x(), p->y());
    return m_screens.isEmpty() ? -1 : 0;
}

QList<Monitor> MacCompositor::monitors() const
{
    bool ok = false;
    const int focused = focusedIndex(windowsOnScreen(&ok));
    QList<Monitor> out;
    for (int i = 0; i < m_screens.size(); ++i) {
        const Screen &s = m_screens[i];
        Monitor m;
        m.name = s.name;
        m.x = s.x; m.y = s.y; m.w = s.w; m.h = s.h;
        m.scale = s.scale;
        m.focused = i == focused;
        m.workspace = QString::number(i + 1);
        out.append(m);
    }
    return out;
}

std::optional<Monitor> MacCompositor::focusedMonitor() const
{
    const QList<Monitor> mons = monitors();
    for (const Monitor &m : mons)
        if (m.focused)
            return m;
    if (!mons.isEmpty())
        return mons.first();
    return std::nullopt;
}

std::optional<ActiveWindow> MacCompositor::activeWindow() const
{
    @autoreleasepool {
        NSRunningApplication *app = NSWorkspace.sharedWorkspace.frontmostApplication;
        if (!app || isPet(app.processIdentifier))
            return std::nullopt;
        bool ok = false;
        const QList<Window> wins = windowsOnScreen(&ok);
        for (const Window &w : wins)
            if (w.pid == app.processIdentifier)
                return ActiveWindow{w.app, w.title};
        return ActiveWindow{processApp(app.processIdentifier), QString()};
    }
}

std::optional<QPoint> MacCompositor::cursorPos() const
{
    CGEventRef e = CGEventCreate(nullptr);
    if (!e)
        return std::nullopt;
    const CGPoint p = CGEventGetLocation(e);
    CFRelease(e);
    return QPoint(int(std::floor(p.x)), int(std::floor(p.y)));
}

std::optional<bool> MacCompositor::foregroundFullscreen() const
{
    bool ok = false;
    const QList<Window> wins = windowsOnScreen(&ok);
    if (!ok)
        return std::nullopt;
    pid_t front = 0;
    @autoreleasepool {
        front = NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier;
    }
    const Window *fg = nullptr;
    for (const Window &w : wins)
        if (w.pid == front) {
            fg = &w;
            break;
        }
    if (!fg || !fg->fullscreen)
        return false;
    // On notched Macs a zoomed window under the menu bar has the same frame as a full-screen
    // one. The difference is the menu bar itself, which is off screen in full screen.
    const Screen &s = m_screens[screenAt(fg->x + fg->w / 2.0, fg->y + fg->h / 2.0)];
    if (s.safeTop <= 0 || fg->y <= s.y)
        return true;
    @autoreleasepool {
        for (NSDictionary *d in onScreenWindows()) {
            if (number(d, kCGWindowLayer, 0) != CGWindowLevelForKey(kCGMainMenuWindowLevelKey))
                continue;
            CGRect r = CGRectZero;
            NSDictionary *bounds = d[(__bridge NSString *)kCGWindowBounds];
            if (bounds && CGRectMakeWithDictionaryRepresentation((__bridge CFDictionaryRef)bounds, &r)
                && r.size.width >= s.w && CGRectContainsPoint(CGRectMake(s.x, s.y, s.w, s.h), r.origin))
                return false;
        }
    }
    return true;
}
