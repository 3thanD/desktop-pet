#include "uia.h"
#include "calibration.h"
#include "uia_logic.h"
#include "winfo.h"
#include <algorithm>
#include <cmath>
#ifdef Q_OS_WIN
#include "win/winapi.h"
#endif

namespace petterm {

bool uiaDisabled()
{
    return qEnvironmentVariableIntValue("PET_DISABLE_UIA") != 0;
}

bool UiaTerminalAdapter::matches(const Window &w) const
{
#ifdef Q_OS_WIN
    if (uiaDisabled())
        return false;
    const QString a = w.app.toLower();
    if (a == QLatin1String("windowsterminal") || a == QLatin1String("openconsole") || a == QLatin1String("conhost"))
        return true;
    // Classic console windows report the attached shell (cmd, powershell...) as owner.
    quintptr h = 0;
    if (!parseHwnd(w.id, &h))
        return false;
    const std::wstring cls = petwin::windowClassName(std::uintptr_t(h));
    return cls == L"ConsoleWindowClass" || cls == L"CASCADIA_HOSTING_WINDOW_CLASS";
#else
    Q_UNUSED(w);
    return false;
#endif
}

int UiaTerminalAdapter::priority(const Window &w) const
{
    return w.title.contains(QLatin1String("btop"), Qt::CaseInsensitive) ? 0 : 1;
}

std::variant<GridInfo, QString> UiaTerminalAdapter::gridInfo(const Window &w, double scale) const
{
#ifdef Q_OS_WIN
    quintptr h = 0;
    if (!parseHwnd(w.id, &h))
        return QStringLiteral("unsupported-layout");
    const petwin::UiaSnapshot s = petwin::uiaSnapshot(std::uintptr_t(h));
    if (!s.ok)
        return QStringLiteral("unsupported-layout");
    auto cv = [](const petwin::Rect &x) { PhysRect p; p.l = x.l; p.t = x.t; p.r = x.r; p.b = x.b; return p; };
    UiaInput in;
    in.text = QString::fromStdWString(s.text);
    for (const petwin::Rect &r : s.lines)
        in.lines << cv(r);
    in.haveCell = s.haveCell;
    in.cell = cv(s.cell);
    in.element = cv(s.element);
    const UiaGrid ug = uiaToGrid(in);
    if (!ug.ok)
        return QStringLiteral("unsupported-layout");
    const WindowGeometry geo = windowGeometry(w, scale);
    if (!geo.ok)
        return QStringLiteral("unsupported-layout");

    const bool conhost = (s.className == L"ConsoleWindowClass");
    GridInfo g;
    g.cols = ug.cols;
    g.rows = ug.rows;
    g.cw = ug.cw / geo.scale;
    g.ch = ug.ch / geo.scale;
    g.ox = geo.relX(ug.ox);
    g.oy = geo.relY(ug.oy);
    g.font = conhost ? QStringLiteral("Consolas") : QStringLiteral("Cascadia Mono");
    // Only used to redraw burned letters: em size from the line height.
    g.fontPx = std::max(6, int(std::lround(g.ch / (conhost ? 1.15 : 1.3))));
    applyCalibration(g, calibrationFor(name()));
    cells_.insert(w.id, ug.cells);
    return g;
#else
    Q_UNUSED(w);
    Q_UNUSED(scale);
    return QStringLiteral("unsupported-layout");
#endif
}

std::optional<QStringList> UiaTerminalAdapter::readCells(const Window &w, const GridInfo &info) const
{
    const auto it = cells_.constFind(w.id);
    if (it == cells_.constEnd())
        return std::nullopt;
    QStringList rows = *it;
    while (rows.size() < info.rows) rows << QString();
    while (rows.size() > info.rows) rows.removeLast();
    return rows;
}

} // namespace petterm
