# Quickshell compatibility layer (Windows port)

The shared pet files (`PetCore.qml`, `PetMenu.qml`, `PetBall.qml`, `PetStore.qml`,
`PetBuddy.qml`, `Sprites.js`) import `Quickshell`, `Quickshell.Io` and
`Quickshell.Wayland`. This folder implements **only the subset they use** with plain
Qt 6 Quick, so they load unchanged in `DesktopPet.exe`. Registration:
`QuickshellCompat::registerTypes()` + `installImageProvider(engine)` (register.h).

## Inventory: what the shared files use

| Module | Type / member | Used as | Compat behaviour |
|---|---|---|---|
| Quickshell | `Quickshell.env(name)` | `HOME`, `XDG_RUNTIME_DIR` | Windows: `HOME` = `QDir::homePath()` (%USERPROFILE%), `XDG_RUNTIME_DIR` = `%LOCALAPPDATA%/desktop-pet/run` (created). Others: real env; unset = `undefined` |
| | `Quickshell.screens` | list; `.name`, `.width`, `.height` | `ShellScreen` wrappers of `QGuiApplication::screens()` (name = `QScreen::name()`, logical geometry) |
| | `Quickshell.iconPath(name, fallback)` | carried dock icon | absolute existing file → image provider (images directly, `.lnk/.exe` via `QAbstractFileIconProvider`); Windows: else `<APPDATA>/Microsoft/Internet Explorer/Quick Launch/User Pinned/TaskBar/<name>.lnk`; else the fallback. Linux: freedesktop theme |
| | `SystemClock { precision: SystemClock.Minutes }` | `.date`, `.hours` | timer aligned to the next minute/hour/second |
| | `PanelWindow` | 4 windows | see below |
| | properties: `visible`, `screen`, `anchors {top,bottom,left,right}`, `margins {left,top,...}`, `implicitWidth/Height`, `width/height` (read), `color`, `exclusionMode`, `mask` | | |
| | `ExclusionMode.Ignore` | | accepted, no effect (no reserved zones) |
| | `Region {}`, `Region { item: x }` | `mask` | empty → `Qt::WindowTransparentForInput`; item → `QWindow::setMask(item rect in window coords)`, kept updated on x/y/size/visibility changes |
| | `ShellRoot`, `Scope` | (Main.qml) | plain object holders |
| Quickshell.Wayland | `WlrLayershell.namespace` | attached | window title; `"desktop-pet"` identifies the main pet window (full-screen check, petScreenName) |
| | `WlrLayershell.layer`: `WlrLayer.Top`, `WlrLayer.Overlay` | | all windows always-on-top; Overlay (menu) is raised on every update |
| | `WlrLayershell.keyboardFocus`: `WlrKeyboardFocus.None`, `.Exclusive` | | None → `Qt::WindowDoesNotAcceptFocus`; Exclusive → focusable + `requestActivate()` |
| Quickshell.Io | `Process` | `command`, `running`, `stdout: StdioCollector`, `onExited`, extra user props | QProcess + rewriting (below). Order on exit: `running=false` → `streamFinished` → `exited` |
| | `StdioCollector { waitForEnd: true; onStreamFinished }` | `.text` | full stdout |
| | `FileView` | `path`, `watchChanges`, `printErrors`, `atomicWrites`, `blockLoading`, `onLoaded`, `onLoadFailed`, `onFileChanged`, `text()`, `setText()`, `reload()` | async load (sync with `blockLoading`); `setText` writes immediately (QSaveFile when atomic, creates parent dirs, does not emit `loaded`); watcher on file + parent dir, `fileChanged` only for real external content changes |
| | `IpcHandler { target: "desktoppet"; function f(...): string }` | | registers with `CompatHost`; the app's QLocalServer calls the QML functions (string args converted to declared types; only QML-declared functions are callable) |

Not used and not implemented: `Variants`, `LazyLoader`, `PopupWindow`, `SplitParser`,
`Quickshell.Hyprland`, `WlrLayershell.exclusiveZone` semantics, `qs.Commons` (Omarchy
host only; `OmarchyHost.qml` and `Pet.qml` are not built on Windows).

## PanelWindow

A QObject owning a frameless, transparent, always-on-top `Qt::Tool` `QQuickWindow`
(no taskbar button). Children Items go to the window's content item. Geometry =
target screen geometry + margins; supported anchor combos: top+left (pet, ball,
overlay), all four (menu); left+right / top+bottom stretch, one side pins, none
centres. Updates are coalesced once per event-loop turn.

On Windows a window **without** a mask and a fully transparent `color` is painted
with alpha 1/255 so that it still receives clicks (the menu's click-outside
catcher; per-pixel-alpha windows pass clicks through alpha-0 pixels).

`CompatHost::setUserHidden()` / `setFullscreenHidden()` hide every PanelWindow
(tray "Hide pet", `desktop-pet off`, full-screen apps).

## Process rewriting (docs/WINDOWS-PORT.md)

| Command from QML | Runs |
|---|---|
| `python3 -I <...>/helper.py ARGS` | `pet-helper(.exe) ARGS` (`$DESKTOP_PET_HELPER`, else next to the exe; `CREATE_NO_WINDOW` on Windows). Linux without pet-helper: runs as is |
| `cp -f A B`, `mkdir -p D` | `QFile::copy` / `QDir::mkpath` |
| `notify-send [-a APP] TITLE BODY` | `CompatHost::notifyRequested` → tray balloon |
| `<...>/bin/desktop-pet off` | `CompatHost::petOffRequested` → app hides the pet |
| anything else | logged (`desktoppet.compat`), exit code 127 on Windows; run as is elsewhere |

Helper output whose `"monitor"` matches no `QScreen::name()` is rewritten to the
screen containing `"monitorGeom": {x,y,w,h}` (optional field), else the screen
under the cursor, else the primary screen, so PetCore's `screenByName()` always
finds a real screen even if name mapping differs on some hardware.

## Tests

`tests/tst_compat.cpp` (ctest `compat_default`, `compat_software`; offscreen, stub
helper): loads PetStore/PetBuddy alone and PetCore (with PetMenu/PetBall/...) with
`host: null` and fails on **any** warning; checks window flags, masks, geometry,
menu focus, hide flags, IPC calls, Process order and rewrites, FileView semantics,
monitor-name fallback. Linux only (the stub helper is Python).
