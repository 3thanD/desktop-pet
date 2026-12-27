// macOS adapter (CoreGraphics + AppKit). See mac_compositor.mm.
#pragma once
#include "../adapter.h"
#include "../compositor_ext.h"

class MacCompositor : public Compositor, public CompositorExt {
public:
    MacCompositor();
    QString name() const override { return QStringLiteral("macos"); }
    bool available() const override;
    QList<Monitor> monitors() const override;
    std::optional<Monitor> focusedMonitor() const override;
    std::optional<QList<Window>> listWindows() const override;
    std::optional<ActiveWindow> activeWindow() const override;
    std::optional<QPoint> cursorPos() const override;
    std::optional<bool> foregroundFullscreen() const override;

private:
    struct Screen {
        QString name;
        int x = 0, y = 0, w = 0, h = 0;
        double scale = 1.0;
        int safeTop = 0;   // height of the camera notch area, 0 without a notch
    };
    int screenAt(double x, double y) const;   // index of the containing or nearest screen, -1 if none
    int focusedIndex(const QList<Window> &wins) const;
    QList<Window> windowsOnScreen(bool *ok) const;
    QList<Screen> m_screens;                  // same order and names as QGuiApplication::screens()
};
