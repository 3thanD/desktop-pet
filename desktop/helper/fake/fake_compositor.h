// Fake compositor adapter driven by a JSON fixture (env PET_FAKE_COMPOSITOR), so the
// full helper logic runs on Linux CI. The fixture uses the same field names as the
// Python adapters (scripts/adapters/__init__.py), see fake/README.md.
#pragma once
#include "../adapter.h"
#include "../compositor_ext.h"
#include <QJsonObject>

class FakeCompositor : public Compositor, public CompositorExt {
public:
    explicit FakeCompositor(const QString &fixturePath);
    QString name() const override { return QStringLiteral("fake"); }
    bool available() const override;
    QList<Monitor> monitors() const override;
    std::optional<Monitor> focusedMonitor() const override;
    std::optional<QList<Window>> listWindows() const override;
    std::optional<ActiveWindow> activeWindow() const override;
    std::optional<QPoint> cursorPos() const override;
    std::optional<bool> foregroundFullscreen() const override;

private:
    QJsonObject m_fx;
    bool m_loaded = false;
};
