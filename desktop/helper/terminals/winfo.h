// Window geometry in physical pixels, tied to the logical Window rect that the
// compositor adapter reported. Pure parts are testable on Linux.
#pragma once
#include "../adapter.h"
#include <QString>

namespace petterm {

struct PhysRect {
    double l = 0, t = 0, r = 0, b = 0;
    double w() const { return r - l; }
    double h() const { return b - t; }
};

struct WindowGeometry {
    bool ok = false;
    PhysRect frame;     // the physical rect that corresponds to Window{x,y,w,h}
    PhysRect client;    // client area, physical screen coords
    double scale = 1;   // physical px per logical px for this window
    // physical screen coordinate -> logical px relative to the window's top-left
    double relX(double px) const { return (px - frame.l) / scale; }
    double relY(double py) const { return (py - frame.t) / scale; }
};

// The compositor adapter may describe a window by GetWindowRect (with invisible resize
// borders) or by DWM's visible frame bounds. Pick whichever physical candidate matches
// the logical size best, and derive the effective scale from it.
WindowGeometry resolveGeometry(const Window &w, double scale, const PhysRect &outer,
                               const PhysRect &dwmFrame, const PhysRect &client);

// Real geometry on Windows (via HWND = Window::id). Elsewhere: client == frame ==
// the logical rect scaled (Linux compositors report client geometry).
WindowGeometry windowGeometry(const Window &w, double scale);

bool parseHwnd(const QString &id, quintptr *out);
QString processExeDir(qint64 pid);   // "" when unknown (always "" off Windows)

} // namespace petterm
