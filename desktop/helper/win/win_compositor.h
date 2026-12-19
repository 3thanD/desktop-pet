// Win32 compositor adapter: monitors, top-level windows (z-order), foreground window,
// cursor, fullscreen detection. All coordinates are converted to Qt 6 logical pixels
// (see qt_screen_model.h and win/README.md).
#pragma once
#include "../adapter.h"
#include "../compositor_ext.h"
#include <QRect>

struct WinMonitorInfo {
    void *hmon = nullptr;    // HMONITOR
    QRect native;            // rcMonitor, physical px
    QRect logical;           // == QScreen::geometry()
    double factor = 1.0;     // Qt device pixel ratio for this screen
    QString name;            // == QScreen::name()
    bool primary = false;
    QString workspace;       // "1".."N" in Qt screen order (one "workspace" per monitor)
};

class WinCompositor : public Compositor, public CompositorExt {
public:
    WinCompositor();
    QString name() const override { return QStringLiteral("windows"); }
    bool available() const override;
    QList<Monitor> monitors() const override;
    std::optional<Monitor> focusedMonitor() const override;
    std::optional<QList<Window>> listWindows() const override;
    std::optional<ActiveWindow> activeWindow() const override;
    std::optional<QPoint> cursorPos() const override;
    std::optional<bool> foregroundFullscreen() const override;

private:
    const WinMonitorInfo *monitorFor(void *hmon) const;
    QList<WinMonitorInfo> m_mons;   // Qt screen order; snapshot taken at construction
};
