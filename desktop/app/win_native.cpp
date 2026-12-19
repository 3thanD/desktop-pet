#include "win_native.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#include <cstdio>
#include <cwchar>

bool winnative::foregroundFullscreen(void *petHwnd) {
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    if (pid == GetCurrentProcessId()) return false;

    wchar_t cls[64] = {0};
    GetClassNameW(fg, cls, 63);
    if (wcscmp(cls, L"Progman") == 0 || wcscmp(cls, L"WorkerW") == 0 || wcscmp(cls, L"Shell_TrayWnd") == 0 ||
        wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0)
        return false;

    HMONITOR mon = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
    if (petHwnd) {
        HMONITOR petMon = MonitorFromWindow(static_cast<HWND>(petHwnd), MONITOR_DEFAULTTONEAREST);
        if (petMon != mon) return false;
    }

    QUERY_USER_NOTIFICATION_STATE st;
    if (SUCCEEDED(SHQueryUserNotificationState(&st)) &&
        (st == QUNS_RUNNING_D3D_FULL_SCREEN || st == QUNS_PRESENTATION_MODE))
        return true;

    if (IsIconic(fg) || !IsWindowVisible(fg)) return false;
    MONITORINFO mi;
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(mon, &mi)) return false;
    RECT r;
    if (!GetWindowRect(fg, &r)) return false;
    const RECT &m = mi.rcMonitor;
    const bool covers = r.left <= m.left && r.top <= m.top && r.right >= m.right && r.bottom >= m.bottom;
    if (!covers) return false;
    // a normal maximized window with a title bar is not "full screen" (auto-hide taskbar case)
    const LONG style = GetWindowLongW(fg, GWL_STYLE);
    if (IsZoomed(fg) && (style & WS_CAPTION) == WS_CAPTION) return false;
    return true;
}

void winnative::attachParentConsole() {
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        FILE *f = nullptr;
        freopen_s(&f, "CONOUT$", "w", stdout);
        freopen_s(&f, "CONOUT$", "w", stderr);
    }
}

#else

bool winnative::foregroundFullscreen(void *) { return false; }
void winnative::attachParentConsole() {}

#endif
