# pet-helper on Windows: screens, names and coordinates

`pet-helper.exe` must describe the desktop in exactly the terms `DesktopPet.exe` (Qt 6,
QML) sees it: monitor `name` == `QScreen::name()` and every coordinate in Qt's logical
pixels (the space of `QScreen::geometry()`), relative to the monitor where helper.py is
relative. The helper links QtCore only, so it cannot ask `QScreen`; instead it reproduces
what Qt's Windows platform plugin computes. Everything below was read from qtbase source
(branches 6.2 to dev; CI uses 6.8).

## DPI awareness

Qt 6 makes GUI apps *per-monitor DPI aware v2*. The helper does the same
(`dpi_awareness.cpp`: `SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2)`, falling back
to `SetProcessDpiAwareness`; plus `pet-helper.manifest` for MSVC builds). So every Win32
value the helper reads (`rcMonitor`, `GetCursorPos`, `DWMWA_EXTENDED_FRAME_BOUNDS`,
`GetWindowRect`) is in physical pixels, the space the Qt plugin itself works in.

## Scale factor per screen

`QHighDpiScaling::rawScaleFactor()` = the screen's logical DPI / base DPI. The Windows
plugin reports `GetDpiForMonitor(MDT_EFFECTIVE_DPI)` and a base of 96. Qt 6's default
rounding policy is `PassThrough`, then the factor is clamped to >= 1. So
`factor = max(1, effectiveDpi / 96)`: 1.25, 1.5, 1.75, ... This is also what the helper
reports as `scale`.

## Qt's logical desktop is not physical / scale

`QHighDpi::fromNativeScreenGeometry()` keeps each screen's **top-left at its native
(physical) position** and only scales the size (`QSize * qreal`, `qRound` per component).
Points and top-level window rects go through `scale(value, 1/factor, origin)`, i.e.
`(p - origin) / factor + origin` with `origin` = the native top-left of the screen used
for the conversion. Example: a 1920x1080 @100% primary and a 3840x2160 @150% screen to its
right give Qt screens `0,0 1920x1080` and `1920,0 2560x1440`; a point 300 physical px into
the second screen is logical `1920 + 200`. With mixed DPI the logical desktop therefore has
gaps/overlaps; that is fine because PetCore only uses positions relative to one screen.

The helper does the same (`qt_screen_model.h`, unit-tested in
`fake/tests/test_qt_screen_model.cpp`):

| value | conversion |
|---|---|
| monitor x, y, w, h | `QRect(nativeTopLeft, qRound(nativeSize / factor))` |
| window rect | origin and factor of the monitor the window is mostly on (`MonitorFromWindow(NEAREST)`) |
| cursor | origin and factor of the monitor under the pointer (`MonitorFromPoint`) |

helper.py's JSON then subtracts the focused monitor's x/y, giving `(p - origin) / factor`:
logical pixels relative to that screen, which is what PetCore draws with.

**Limits.** A window straddling two monitors with different DPI is converted with the
factor of the monitor holding most of it, so the part on the other monitor is off by the
DPI ratio (Qt has the same ambiguity). `QT_SCALE_FACTOR`, `QT_SCREEN_SCALE_FACTORS`,
`QT_SCALE_FACTOR_ROUNDING_POLICY`, `QT_ENABLE_HIGHDPI_SCALING=0` or a non-default
`QGuiApplication::setHighDpiScaleFactorRoundingPolicy()` in the app are not mirrored: if
the app (agent A) changes the rounding policy, `scaleFactorForDpi()` must change too.
Rounding can differ by 1 px from Qt where Qt rounds a different intermediate.

## Monitor names: `szDevice` is NOT `QScreen::name()` on Qt >= 6.4

The team contract assumed `MONITORINFOEX::szDevice` (`\\.\DISPLAY1`) equals
`QScreen::name()`. That was true up to Qt 6.3 only. `qwindowsscreen.cpp` now does:

* Qt 6.4: name = `monitorFriendlyDeviceName` (e.g. `DELL U2720Q`) of the first active
  `QueryDisplayConfig` path whose source GDI name equals `szDevice`.
* Qt >= 6.5 (6.8 in CI): the friendly names of **all** such paths (a clone group) joined
  with `|`, where a path's name is only added if its monitor's EDID can be read from the
  registry through SetupAPI and passes `QEdidParser::parse()`.
* Empty result: falls back to `szDevice`.
* Qt >= 6.4: duplicate names get a suffix: `QWindowsScreen::name()` returns
  `"<name> (<N>)"`, N assigned in `EnumDisplayMonitors` order by looking at the last
  same-named entry of a list in which the primary screen is prepended (this can produce two
  "(2)"s with three identical monitors; reproduced as-is).

`monitor_names.cpp` implements the branch matching `QT_VERSION` at compile time (the
helper is always built with the same Qt as the app), and `qtmodel::qtScreenList()`
reproduces the suffixes and Qt's screen order (primary first). The helper's
`workspace` for a monitor is its 1-based index in that order.

## Windows, focus and fullscreen

* Windows: `EnumWindows` (top of z-order first), keeping visible, non-minimized, titled,
  non-cloaked (`DWMWA_CLOAKED`, which also hides other virtual desktops) top-level windows
  that are not `WS_EX_TOOLWINDOW` (this skips the pet's own `Qt::Tool` windows), not
  click-through (`WS_EX_TRANSPARENT`) or non-activatable overlays, and not the shell
  (`Progman`, `WorkerW`, taskbars). Bounds: `DWMWA_EXTENDED_FRAME_BOUNDS` (no invisible
  resize borders). `app` = lower-case exe base name via `QueryFullProcessImageNameW`
  (empty for elevated processes we cannot open). `focusRank` = z-order index,
  `floating` = true for all (they overlap freely; helper.py then uses z-order for
  coverage), `id` = `0x` + HWND in hex.
* Workspaces: one per monitor (`"1"`, `"2"`, ... in Qt screen order). A window's workspace
  is the monitor it is mostly on. This mirrors Hyprland, where each monitor shows its own
  workspace, so `scan`/`geom` only consider windows on the focused monitor (with a single
  monitor everything is workspace `"1"`). Other virtual desktops are excluded by the
  cloaked filter.
* Focused monitor: the monitor of the foreground window; if the desktop or taskbar is
  focused, the monitor under the pointer.
* `fullscreen` per window: its window rect covers the whole monitor rect and it is not an
  ordinary maximized captioned window. `monitor`'s `fullscreen`: the foreground window is
  fullscreen, or `SHQueryUserNotificationState` reports a D3D exclusive fullscreen app or
  presentation mode.
* `overlayOpen` is always false.
