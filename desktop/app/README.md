# DesktopPet app (Windows port)

`DesktopPet.exe` runs the shared `PetCore.qml` on plain Qt 6 Quick through the
Quickshell compat layer (`../compat`), with a tray icon and a local IPC server.

## What ships (for the installer / zip)

`cmake --install build --prefix STAGE` puts these side by side in `STAGE/bin`:

| File | Notes |
|---|---|
| `DesktopPet.exe` | GUI app. **All QML/JS is compiled into its resources** (`qrc:/pet/`: Main.qml, PetCore.qml, PetMenu.qml, PetBall.qml, PetStore.qml, PetBuddy.qml, Sprites.js, and everything in `hosts/` incl. WindowsHost.qml). No loose QML to ship. |
| `pet-helper.exe` | console helper (agent B), must be next to DesktopPet.exe |
| Qt runtime | `windeployqt --qmldir <repo root> --qmldir desktop/compat --qmldir desktop/app DesktopPet.exe` (QML imports actually needed: `QtQuick`, `QtQml`; Quickshell modules are built into the exe, windeployqt may warn it can't find them — harmless) |

Needed Qt modules: Core, Gui, Qml, Quick, Widgets (tray), Network (QLocalServer).
On Windows the app renders with the **software** scene graph by default (reliable
per-pixel transparency); `opengl32sw.dll` is not needed.

## Running

```
DesktopPet.exe                 start, or show the already running pet
DesktopPet.exe feed            client mode: talk to the running pet over IPC
DesktopPet.exe status          JSON status (does not start the app)
```

Methods: everything in PetCore's `IpcHandler` (`feed fetch heal wake hungry fire heist
bubble <text> ping reload save moveTo <x> <y> status evolveSet <stage> <variant> newEgg
menu buddyTest <cmd> <code> <dur>`) plus app methods `on|show`, `off|hide`, `toggle`,
`visible`, `quit`, `targets`. Client mode starts the app first unless the method is
`status`, `ping`, `off`, `hide` or `quit`. The exe is a GUI-subsystem program: it
attaches to the parent console to print, but cmd/PowerShell do not wait for it
(use `Start-Process -Wait -NoNewWindow` or a console wrapper if output timing matters).

IPC: `QLocalServer` `desktop-pet-<USERNAME>` (user-only access), one JSON line
`{"method":"feed","args":[]}` → `{"result":"ok"}` / `{"error":"..."}`;
`{"error":"not-ready"}` until PetCore has registered.

## Tray

Show/Hide pet, Feed, Throw ball, Open menu, Launch at login (Windows; writes
`HKCU\Software\Microsoft\Windows\CurrentVersion\Run\DesktopPet` only when ticked,
removes it when unticked), Quit. Left-click the tray icon brings a hidden pet back.
`notify-send` from PetCore becomes a tray balloon. The pet menu's "turn off" hides
the pet (the app stays in the tray).

## Full-screen avoidance

Every 2 s: on Windows a native check (foreground window that is not ours/desktop/
taskbar covers its monitor, or the shell reports D3D full-screen / presentation
mode, on the pet's monitor); elsewhere `pet-helper monitor` and its optional
`"fullscreen"` field (absent = not full screen). While true, every pet window is hidden.

## Data locations (shared with pet-helper)

- `%USERPROFILE%\.config\desktop-pet\config.json`
- `%USERPROFILE%\.local\state\desktop-pet\` (state.json, status.json, memory.json)
- `%LOCALAPPDATA%\desktop-pet\run\desktop-pet\buddy.json` (build buddy hook)

## Environment knobs (tests / debugging)

`DESKTOP_PET_HELPER`, `DESKTOP_PET_IPC_NAME`, `DESKTOP_PET_GRAPHICS`
(software|opengl|d3d11|auto), `DESKTOP_PET_FULLSCREEN` (native|helper|off),
`DESKTOP_PET_FULLSCREEN_MS`, `DESKTOP_PET_STRICT_QML=1` (exit 3 on any QML warning).

## Tests

`tests/test_app.py` (ctest `app_end_to_end`, Linux offscreen, stub helper): strict QML
load, client-mode ping/status/feed/bubble, single instance, full-screen hide/show,
off/on, quit with exit 0 and saved state.
