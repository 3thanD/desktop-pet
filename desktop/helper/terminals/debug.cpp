#include "debug.h"
#include "calibration.h"
#include <QJsonArray>

namespace petterm {

QJsonObject describeTerminal(const Window &w, double scale)
{
    QJsonObject o;
    o.insert(QStringLiteral("window"), w.id);
    o.insert(QStringLiteral("app"), w.app);
    o.insert(QStringLiteral("calibrationFile"), calibrationPath());
    for (TerminalAdapter *a : terminalAdapters()) {
        if (!a->matches(w))
            continue;
        o.insert(QStringLiteral("terminal"), a->name());
        const auto gi = a->gridInfo(w, scale);
        if (const QString *err = std::get_if<QString>(&gi)) {
            o.insert(QStringLiteral("error"), *err);
            return o;
        }
        const GridInfo g = std::get<GridInfo>(gi);
        o.insert(QStringLiteral("cols"), g.cols);
        o.insert(QStringLiteral("rows"), g.rows);
        o.insert(QStringLiteral("cw"), g.cw);
        o.insert(QStringLiteral("ch"), g.ch);
        o.insert(QStringLiteral("ox"), g.ox);
        o.insert(QStringLiteral("oy"), g.oy);
        o.insert(QStringLiteral("font"), g.font);
        o.insert(QStringLiteral("fontPx"), g.fontPx);
        if (const auto cells = a->readCells(w, g)) {
            QJsonArray rows;
            for (int i = 0; i < cells->size() && i < 5; ++i)
                rows.append(cells->at(i));
            o.insert(QStringLiteral("firstRows"), rows);
        } else {
            o.insert(QStringLiteral("error"), QStringLiteral("read-failed"));
        }
        return o;
    }
    o.insert(QStringLiteral("error"), knownUnsupportedTerminals().contains(w.app.toLower())
                                          ? QStringLiteral("unsupported-terminal") : QStringLiteral("no-terminal"));
    return o;
}

} // namespace petterm
