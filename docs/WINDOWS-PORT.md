# Windows port: team contract (branch `windows-port`)

Goal: a Windows build friends can download, unzip/install and play with. Same pet, same
`PetCore.qml`, no regressions to the Omarchy plugin.

## Core idea

`PetCore.qml`, `PetMenu.qml`, `PetBall.qml`, `PetStore.qml`, `PetBuddy.qml` and `Sprites.js`
stay **unchanged** and shared. On Windows they run inside a plain Qt 6 Quick app that ships a
small **Quickshell compatibility layer** (QML modules named `Quickshell`, `Quickshell.Io`,
`Quickshell.Wayland`) implementing only the subset these files use. Every OS interaction in
PetCore already goes through `python3 -I scripts/helper.py <cmd>`; on Windows the compat
`Process` rewrites that to a native `pet-helper.exe <cmd>` that prints the **same JSON**.

Edits to the shared QML/JS are allowed only if unavoidable, must be tiny, must keep Omarchy
behaviour identical, and must be called out in the agent's report.

## Layout and ownership (one owner per path; don't edit others' paths)

```
desktop/CMakeLists.txt            A  top level: app + add_subdirectory(helper)
desktop/compat/                   A  Quickshell compat QML modules (C++ + QML)
desktop/app/                      A  main.cpp, Main.qml (ShellRoot-equivalent), tray, IPC server,
                                     command-line subcommands (DesktopPet.exe feed|fetch|...)
desktop/app/hosts/WindowsHost.qml D  host adapter (same properties as OmarchyHost.qml)
desktop/helper/CMakeLists.txt     B  pet-helper executable; add_subdirectory(terminals, features)
desktop/helper/main.cpp           B  command dispatch, JSON out, scan/geom/monitor/cursor logic
desktop/helper/adapter.h          (shared, frozen) compositor adapter interface
desktop/helper/win/               B  Win32 adapter (monitors, windows, focus, cursor, fullscreen)
desktop/helper/fake/              B  fake adapter driven by a JSON fixture (Linux tests)
desktop/helper/terminals/         C  terminal adapters (WezTerm first, Windows Terminal stretch)
desktop/helper/terminals/terminal.h (shared, frozen)
desktop/helper/features/          D  dock-info/dock-steal/dock-restore (taskbar), talk (brain)
desktop/helper/features/features.h (shared, frozen)
desktop/shell/                    D  PowerShell build-buddy hook
.github/workflows/windows.yml     E  CI build, windeployqt, zip + installer, artifacts
desktop/installer/                E  Inno Setup script
docs/WINDOWS.md                   E  friend install & play guide (+ SmartScreen note)
docs/WINDOWS-TESTING.md           E  manual test checklist for friends
.github/ISSUE_TEMPLATE/windows_bug.yml E
```

## Fixed decisions

- Qt 6, C++17, CMake. CI builds with Qt **6.8 msvc2022_64**. Code must also build on the Linux
  container's Qt **6.4** (`apt install qt6-declarative-dev qt6-base-dev`) so the compat layer,
  helper core and tests can run here (`QT_QPA_PLATFORM=offscreen`). Guard newer APIs with
  `QT_VERSION_CHECK`. Win32-only code is under `#ifdef Q_OS_WIN`; check it compiles with
  `x86_64-w64-mingw32-g++ -fsyntax-only` where practical (no Qt for mingw here, so stub Qt
  includes only if needed — CI is the real compiler).
- Executables: `DesktopPet.exe` (GUI app, A) and `pet-helper.exe` (console, B) side by side.
  The app finds the helper next to itself (`QCoreApplication::applicationDirPath()`).
- Paths: keep PetCore's paths as-is. `Quickshell.env("HOME")` returns the user profile dir
  (`QDir::homePath()`), so data lives in `%USERPROFILE%\.config\desktop-pet` and
  `%USERPROFILE%\.local\state\desktop-pet` (fine for the friends preview). `XDG_RUNTIME_DIR`
  maps to `%LOCALAPPDATA%\desktop-pet\run`. Helper and app must agree on these.
- Coordinates in all helper JSON: **logical (device-independent) pixels**, the same space as
  Qt's `QScreen::geometry()`. Monitor `name` must equal `QScreen::name()` so PetCore's
  `screenByName()` works. Fields relative to the monitor exactly as helper.py does.
- Process rewriting in compat (A): `python3 -I <...>/helper.py ARGS` -> `pet-helper.exe ARGS`;
  `cp -f a b` and `mkdir -p d` -> native file ops; `notify-send ... title body` -> tray
  balloon; `<pluginDir>/bin/desktop-pet off` -> hide the pet (app keeps running in tray).
  Anything else: log and exit code 127.
- IPC: `QLocalServer` named `desktop-pet-<username>`. Protocol: one JSON line
  `{"method": "feed", "args": []}` -> one JSON line `{"result": "ok"}`. The compat
  `IpcHandler` exposes the target's functions through it. `DesktopPet.exe <method> [args]`
  is the client (launches the app if not running and the method is not `status`).
- Pet windows: frameless, transparent, always-on-top, `Qt::Tool` (no taskbar button),
  `WindowDoesNotAcceptFocus`; `mask: Region {}` = fully click-through
  (`Qt::WindowTransparentForInput`), `mask: Region { item: x }` = clickable only there.
  Must not cover full-screen apps (helper reports fullscreen; app hides when the foreground
  window is fullscreen).
- Never modify the user's taskbar, pinned items or system settings. The goblin heist is
  visual only (D).
- Brain: same as Linux — the local `claude` CLI, tools disabled, rate-limited, canned
  fallback. No other network access anywhere in the app or helper.
- Not code-signed for the preview; docs explain SmartScreen.

## Interfaces

See `desktop/helper/adapter.h`, `desktop/helper/terminals/terminal.h`,
`desktop/helper/features/features.h`. JSON shapes are those in `scripts/helper.py` and
`scripts/adapters/__init__.py` / `scripts/terminals/__init__.py`.

## Workflow

- Each agent works in its own clone on branch `win/<letter>-<name>` cut from `windows-port`,
  commits often, and pushes with `git -c push.negotiate=true push -u origin <branch>`.
  Never push to `main` or `windows-port`. The lead merges.
- Tests: whatever can run on Linux must have a test runnable with `ctest` (helper with the
  fake adapter, compat layer under offscreen, JSON shape checks).
- Report at the end: what was built, how it was verified, what is untested on real Windows,
  any shared-file edits, open risks.
