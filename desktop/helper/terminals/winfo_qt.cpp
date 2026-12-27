#include "winfo.h"
#include <QFileInfo>
#include <cmath>
#ifdef Q_OS_WIN
#include "win/winapi.h"
#elif defined(Q_OS_MACOS)
#include <libproc.h>
#endif

namespace petterm {

WindowGeometry resolveGeometry(const Window &w, double scale, const PhysRect &outer,
                               const PhysRect &dwmFrame, const PhysRect &client)
{
    WindowGeometry g;
    if (scale <= 0) scale = 1;
    const double ew = w.w * scale, eh = w.h * scale;
    auto err = [&](const PhysRect &r) { return std::fabs(r.w() - ew) + std::fabs(r.h() - eh); };
    const bool haveDwm = dwmFrame.w() > 0 && dwmFrame.h() > 0;
    g.frame = (haveDwm && err(dwmFrame) <= err(outer)) ? dwmFrame : outer;
    g.client = client;
    double s = scale;
    if (w.w > 0 && w.h > 0 && g.frame.w() > 0 && g.frame.h() > 0) {
        const double sw = g.frame.w() / w.w, sh = g.frame.h() / w.h;
        const double avg = (sw + sh) / 2;
        if (std::fabs(avg / scale - 1) < 0.15)
            s = avg;
    }
    g.scale = s;
    g.ok = g.frame.w() > 0 && g.frame.h() > 0;
    return g;
}

bool parseHwnd(const QString &id, quintptr *out)
{
    bool ok = false;
    QString s = id.trimmed();
    quint64 v = 0;
    if (s.startsWith(QLatin1String("0x"), Qt::CaseInsensitive))
        v = s.mid(2).toULongLong(&ok, 16);
    else
        v = s.toULongLong(&ok, 10);
    if (ok && out)
        *out = quintptr(v);
    return ok && v != 0;
}

WindowGeometry windowGeometry(const Window &w, double scale)
{
#ifdef Q_OS_WIN
    quintptr h = 0;
    if (parseHwnd(w.id, &h)) {
        const petwin::WindowRects r = petwin::windowRects(std::uintptr_t(h));
        if (r.ok) {
            auto cv = [](const petwin::Rect &x) { PhysRect p; p.l = x.l; p.t = x.t; p.r = x.r; p.b = x.b; return p; };
            return resolveGeometry(w, scale, cv(r.outer), cv(r.frame), cv(r.client));
        }
    }
#endif
    if (scale <= 0) scale = 1;
    PhysRect f;
    f.l = w.x * scale; f.t = w.y * scale; f.r = f.l + w.w * scale; f.b = f.t + w.h * scale;
    WindowGeometry g;
    g.frame = f;
    g.client = f;
#ifdef Q_OS_MACOS
    // Mac window bounds include the title bar, which full-screen windows don't have.
    if (!w.fullscreen)
        g.client.t += 28 * scale;
#endif
    g.scale = scale;
    g.ok = w.w > 0 && w.h > 0;
    return g;
}

QString processExeDir(qint64 pid)
{
#ifdef Q_OS_WIN
    const std::wstring p = petwin::processImagePath((unsigned long)pid);
    if (!p.empty())
        return QFileInfo(QString::fromStdWString(p)).absolutePath();
#elif defined(Q_OS_MACOS)
    char path[PROC_PIDPATHINFO_MAXSIZE] = {0};
    if (pid > 0 && proc_pidpath(int(pid), path, sizeof(path)) > 0)
        return QFileInfo(QString::fromUtf8(path)).absolutePath();
#else
    Q_UNUSED(pid);
#endif
    return QString();
}

} // namespace petterm
