#include "fake_terminal.h"
#include "fake_fixture.h"
#include "../terminals/terminal.h"
#include <QJsonArray>

static QJsonObject terminalsSection()
{
    const QString path = qEnvironmentVariable("PET_FAKE_COMPOSITOR");
    if (path.isEmpty())
        return {};
    return loadFakeFixture(path).value("terminals").toObject();
}

namespace {
class FakeTerminal : public TerminalAdapter {
public:
    QString name() const override { return QStringLiteral("fake"); }
    bool matches(const Window &w) const override
    {
        for (const QJsonValue &a : terminalsSection().value("apps").toArray())
            if (a.toString() == w.app)
                return true;
        return false;
    }
    int priority(const Window &w) const override { return entry(w).value("priority").toInt(10); }
    std::variant<GridInfo, QString> gridInfo(const Window &w, double) const override
    {
        const QJsonValue g = entry(w).value("grid");
        if (g.isString())
            return g.toString();
        if (!g.isObject())
            return QStringLiteral("no-remote-control");
        const QJsonObject o = g.toObject();
        GridInfo i;
        i.cols = o["cols"].toInt(); i.rows = o["rows"].toInt();
        i.cw = o["cw"].toDouble(); i.ch = o["ch"].toDouble();
        i.ox = o["ox"].toDouble(); i.oy = o["oy"].toDouble();
        i.font = o["font"].toString(); i.fontPx = o["fontPx"].toInt(12);
        return i;
    }
    std::optional<QStringList> readCells(const Window &w, const GridInfo &) const override
    {
        const QJsonValue l = entry(w).value("lines");
        if (!l.isArray())
            return std::nullopt;
        QStringList out;
        for (const QJsonValue &v : l.toArray())
            out << v.toString();
        return out;
    }

private:
    static QJsonObject entry(const Window &w)
    {
        return terminalsSection().value("windows").toObject().value(w.id).toObject();
    }
};
}  // namespace

bool fakeTerminalsActive() { return !terminalsSection().isEmpty(); }

QList<TerminalAdapter *> fakeTerminalAdapters()
{
    static FakeTerminal term;
    return {&term};
}

QStringList fakeKnownUnsupported()
{
    QStringList out;
    for (const QJsonValue &v : terminalsSection().value("known_unsupported").toArray())
        out << v.toString().toLower();
    return out;
}
