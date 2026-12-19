// Make pet-helper per-monitor DPI aware (v2) so every Win32 API returns physical pixels,
// the same space Qt's Windows plugin works in. The manifest (pet-helper.manifest, MSVC)
// declares the same; this call covers builds without it. Must run before any HWND use.
#include <QtGlobal>
#ifdef Q_OS_WIN
#include <windows.h>
#include <shellscalingapi.h>

void petHelperInitProcess()
{
    using SetCtx = BOOL(WINAPI *)(HANDLE);
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll")) {
        auto fn = reinterpret_cast<SetCtx>(reinterpret_cast<void *>(
            GetProcAddress(user32, "SetProcessDpiAwarenessContext")));
        // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 == (HANDLE)-4 (Windows 10 1703+)
        if (fn && (fn(reinterpret_cast<HANDLE>(static_cast<LONG_PTR>(-4))) || GetLastError() == ERROR_ACCESS_DENIED))
            return;   // ERROR_ACCESS_DENIED: already set (e.g. by the manifest)
    }
    SetProcessDpiAwareness(PROCESS_PER_MONITOR_DPI_AWARE);   // Windows 8.1 fallback
}
#else
void petHelperInitProcess() {}
#endif
