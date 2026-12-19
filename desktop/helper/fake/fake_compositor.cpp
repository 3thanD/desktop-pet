#include "fake_compositor.h"
#include "fake_fixture.h"
#include <QJsonArray>
#include <cmath>

static QString str(const QJsonValue &v)
{
    // workspace ids may be numbers (Hyprland) or strings in fixtures
    if (v.isDouble())
        return QString::number(v.toDouble(), 'g', 15);
    return v.toString();
}

FakeCompositor::FakeCompositor(const QString &fixturePath)
    : m_fx(loadFakeFixture(fixturePath)), m_loaded(!m_fx.isEmpty())
{
}

bool FakeCompositor::available() const
{
    return m_loaded && m_fx.value("available").toBool(true);
}

QList<Monitor> FakeCompositor::monitors() const
{
    QList<Monitor> out;
    for (const QJsonValue &v : m_fx.value("monitors").toArray()) {
        const QJsonObject o = v.toObject();
        Monitor m;
        m.name = o.value("name").toString();
        m.x = o.value("x").toInt(); m.y = o.value("y").toInt();
        m.w = o.value("w").toInt(); m.h = o.value("h").toInt();
        m.scale = o.value("scale").toDouble(1.0);
        m.focused = o.value("focused").toBool();
        m.workspace = str(o.value("workspace"));
        m.overlayOpen = o.value("overlay_open").toBool();
        out.append(m);
    }
    return out;
}

std::optional<Monitor> FakeCompositor::focusedMonitor() const
{
    const QList<Monitor> mons = monitors();
    for (const Monitor &m : mons)
        if (m.focused)
            return m;
    if (!mons.isEmpty())
        return mons.first();
    return std::nullopt;
}

std::optional<QList<Window>> FakeCompositor::listWindows() const
{
    const QJsonValue wv = m_fx.value("windows");
    if (!wv.isArray())
        return std::nullopt;
    QList<Window> out;
    for (const QJsonValue &v : wv.toArray()) {
        const QJsonObject o = v.toObject();
        Window w;
        w.id = o.value("id").toString();
        w.app = o.value("app").toString();
        w.title = o.value("title").toString();
        w.pid = qint64(o.value("pid").toDouble());
        w.x = o.value("x").toInt(); w.y = o.value("y").toInt();
        w.w = o.value("w").toInt(); w.h = o.value("h").toInt();
        w.workspace = str(o.value("workspace"));
        w.floating = o.value("floating").toBool();
        w.fullscreen = o.value("fullscreen").toBool();
        w.focusRank = o.value("focus_rank").toInt(99);
        out.append(w);
    }
    return out;
}

std::optional<ActiveWindow> FakeCompositor::activeWindow() const
{
    const QJsonValue a = m_fx.value("active");
    if (!a.isObject())
        return std::nullopt;
    return ActiveWindow{a["app"].toString(), a["title"].toString()};
}

std::optional<QPoint> FakeCompositor::cursorPos() const
{
    const QJsonArray c = m_fx.value("cursor").toArray();
    if (c.size() != 2)
        return std::nullopt;
    return QPoint(c[0].toInt(), c[1].toInt());
}

std::optional<bool> FakeCompositor::foregroundFullscreen() const
{
    const QJsonValue v = m_fx.value("foreground_fullscreen");
    if (!v.isBool())
        return std::nullopt;
    return v.toBool();
}
