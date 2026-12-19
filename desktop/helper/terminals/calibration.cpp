#include "calibration.h"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtGlobal>
#include <cmath>

namespace petterm {

QString calibrationPath()
{
    const QString env = qEnvironmentVariable("PET_TERMINALS_JSON");
    if (!env.isEmpty())
        return env;
    return QDir::homePath() + QStringLiteral("/.config/desktop-pet/terminals.json");
}

Calibration calibrationFor(const QString &terminal)
{
    Calibration c;
    QFile f(calibrationPath());
    if (!f.open(QIODevice::ReadOnly))
        return c;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object().value(terminal).toObject();
    c.dx = o.value(QStringLiteral("dx")).toDouble(0);
    c.dy = o.value(QStringLiteral("dy")).toDouble(0);
    c.cw = o.value(QStringLiteral("cw")).toDouble(0);
    c.ch = o.value(QStringLiteral("ch")).toDouble(0);
    c.fontPx = o.value(QStringLiteral("fontPx")).toDouble(0);
    return c;
}

void applyCalibration(GridInfo &g, const Calibration &c)
{
    g.ox += c.dx;
    g.oy += c.dy;
    if (c.cw > 0) g.cw = c.cw;
    if (c.ch > 0) g.ch = c.ch;
    if (c.fontPx > 0) g.fontPx = int(std::lround(c.fontPx));
}

} // namespace petterm
