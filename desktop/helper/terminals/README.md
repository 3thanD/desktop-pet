# Terminal adapters (Windows port, agent C)

Static library `pet_terminals` implementing the frozen `terminal.h` for `pet-helper`.
QtCore only. All terminal access is **read-only**: nothing here sends input to,
focuses, moves or resizes a window.

| Terminal | How | Status |
|---|---|---|
| WezTerm (`wezterm-gui`) | `wezterm cli --no-auto-start list / list-clients / get-text` | implemented, unit + fake-CLI tested on Linux, untested on real Windows |
| Windows Terminal (`windowsterminal`) | UI Automation TextPattern on the `TermControl` | implemented (Windows only), logic unit-tested, untested on real Windows |
| conhost (`ConsoleWindowClass`, owner shows as cmd/powershell/pwsh) | UI Automation TextPattern on the console window | same as above |
| alacritty, mintty, hyper, tabby, conemu, putty, ... | none | `knownUnsupportedTerminals()` → "unsupported terminal" hint, berries |

Kill switch: `PET_DISABLE_UIA=1` turns the UIA adapter off; Windows Terminal/conhost
then count as unsupported terminals.

## WezTerm geometry

1. Find the CLI: `$PET_WEZTERM`, else `wezterm.exe` next to the GUI process's own exe
   (portable/scoop/winget), else PATH, else `Program Files\WezTerm`.
2. Talk to *that* GUI: `WEZTERM_UNIX_SOCKET=%USERPROFILE%\.local\share\wezterm\gui-sock-<pid>`
   (also dodges wezterm#4456). `--no-auto-start` everywhere so a scan never starts a mux server.
3. Pick the pane: mux window by exact `window_title` == native title (or the only window);
   tab by the default `[i/n]` title prefix, else `list-clients` focused pane, else title
   match, else first tab; in the tab the zoomed pane, else `is_active`.
4. Cell size = `size.pixel_width/cols`, `size.pixel_height/rows` (exact; physical px).
5. Origin, as in `wezterm-gui/src/termwindow/render/pane.rs`: client origin (Win32
   `ClientToScreen`) + `padding_left + left_col*cw`, and
   `tab_bar (top) + padding_top + top_row*ch`. The grid is top-left aligned; the leftover
   (< 1 cell) goes right/bottom.
   - padding from `wezterm.lua` (default 1cell / 0.5cell; px, pt, cell, % supported);
   - tab bar: fancy (default) = `ceil(1.75 * ceil(title_pt * dpi/72 * 2400/2048))`
     (Roboto, 10pt on Windows); retro = one cell; hidden when disabled / one tab + hide.
   - Then sanity-checked against the real client size: if the leftover isn't within one
     cell, try tab bar ∈ {0, cell, fancy} and padding ∈ {0, 1cell, 0.5cell}. This repairs
     configs our regex parser can't read (wezterm.lua is a program).
6. Logical px: physical / scale, where scale = DWM frame size / logical window size
   (falls back to the monitor scale). Works whether pet-helper reports windows by DWM
   frame bounds (it does) or GetWindowRect.

## Windows Terminal / conhost geometry (UIA)

`IUIAutomation::ElementFromHandle(hwnd)` → the window itself (conhost) or the focused /
largest descendant `TermControl` with a TextPattern (Windows Terminal; splits work,
the focused pane wins). `GetVisibleRanges()[0]` gives the visible text and
`GetBoundingRectangles()` one rect per row; a degenerate range at its start expanded to
`TextUnit_Character` gives the exact first-cell rect → cw, ch and origin with no font
guessing. Rows = visible lines (capped by the element), cols = widest row rect (or the
element width when no cell rect is available). See `uia_logic.cpp`.

## Calibration fallback

If bites land beside letters, put nudges in `%USERPROFILE%\.config\desktop-pet\terminals.json`
(or `$PET_TERMINALS_JSON`):

```json
{ "wezterm": { "dx": 0, "dy": -3 }, "windowsterminal": { "dx": 1, "dy": 0, "cw": 0, "ch": 0, "fontPx": 0 } }
```

`dx`/`dy` (logical px) shift the grid; `cw`/`ch`/`fontPx` > 0 override. `debug.h`'s
`petterm::describeTerminal(window, scale)` returns the computed grid and the first rows
as JSON, for a `pet-helper term-debug`-style command.

## Tests (Linux, `ctest`)

`tests/`: text → cell rows (wide chars), WezTerm JSON / window-tab-pane selection /
wezterm.lua parsing / geometry at 100% and 150% with splits, hidden tab bars and zero
padding, UIA snapshot → grid (WT with cell rect, conhost without), frame choice
(DWM vs GetWindowRect), and the real `WezTermAdapter` end to end against
`tests/fake_wezterm.sh`. `win/winapi.cpp` (plain Win32/COM) is syntax-checked and linked
with mingw-w64; the Qt-side `Q_OS_WIN` branches are only compiled by CI (MSVC).

## Known gaps / to verify on real Windows

- WezTerm: `get-text` returns the live screen even if the user scrolled back; OS border
  for `window_decorations = "RESIZE"` and `window_frame.border_*` are ignored; per-monitor
  DPI mismatch if wezterm's `dpi` is overridden. Fancy tab-bar height is a formula.
- UIA: speed of `FindAll` on big Windows Terminal trees; whether `GetText` trims trailing
  blanks (harmless); conhost `element` rect is the whole window (only used as a cap).
- PetCore's hint strings still say "kitty" for `no-remote-control` (not ours to change).
