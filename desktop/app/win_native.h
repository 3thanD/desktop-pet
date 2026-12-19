// Small Win32 helpers kept free of Qt headers so they can be syntax-checked
// with mingw (x86_64-w64-mingw32-g++ -fsyntax-only win_native.cpp).
#pragma once

namespace winnative {
// True when the foreground window (not ours, not the desktop/taskbar) covers its
// whole monitor, or the shell reports a D3D full-screen app / presentation mode,
// and that monitor is the one `petHwnd` is on (any monitor if petHwnd is null).
bool foregroundFullscreen(void *petHwnd);
// Client mode of a GUI-subsystem exe: print into the console we were started from.
void attachParentConsole();
}
