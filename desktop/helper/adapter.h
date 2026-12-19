// Compositor/window-system adapter interface (frozen; see docs/WINDOWS-PORT.md).
// Mirrors scripts/adapters/__init__.py. All coordinates are logical (device-independent)
// pixels in the global desktop space used by QScreen::geometry().
#pragma once
#include <QString>
#include <QList>
#include <QPoint>
#include <memory>
#include <optional>

struct Monitor {
    QString name;          // must equal QScreen::name()
    int x = 0, y = 0, w = 0, h = 0;
    double scale = 1.0;
    bool focused = false;
    QString workspace;     // virtual desktop id, or "1"
    bool overlayOpen = false;
};

struct Window {
    QString id;            // stable address string (e.g. "0x1a2b3c" HWND)
    QString app;           // lower-case executable name without .exe, e.g. "wezterm-gui"
    QString title;
    qint64 pid = 0;
    int x = 0, y = 0, w = 0, h = 0;
    QString workspace;
    bool floating = true;
    bool fullscreen = false;
    int focusRank = 0;     // 0 = foreground / most recently focused (z-order rank)
};

struct ActiveWindow { QString app, title; };

class Compositor {
public:
    virtual ~Compositor() = default;
    virtual QString name() const = 0;
    virtual bool available() const = 0;
    virtual QList<Monitor> monitors() const = 0;
    virtual std::optional<Monitor> focusedMonitor() const = 0;
    virtual std::optional<QList<Window>> listWindows() const = 0;  // nullopt on failure
    virtual std::optional<ActiveWindow> activeWindow() const = 0;
    virtual std::optional<QPoint> cursorPos() const = 0;
};

// Returns the Win32 adapter on Windows; the fake adapter when the env var
// PET_FAKE_COMPOSITOR points at a JSON fixture; otherwise nullptr.
std::unique_ptr<Compositor> detectCompositor();
