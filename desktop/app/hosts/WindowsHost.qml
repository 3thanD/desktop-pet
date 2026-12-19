import QtQuick

// Windows host adapter: the Windows counterpart of OmarchyHost.qml (same
// property surface, consumed by PetCore.qml). Pure QtQuick, no C++ needed:
//   accent       the Windows accent color (Settings > Personalization > Colors),
//                read from the system palette (QPalette::Accent on Qt >= 6.6,
//                Highlight before that, which Windows also derives from the accent).
//   background,  neutral Windows 11 surfaces for the current light/dark app mode
//   foreground   (Qt.styleHints.colorScheme on Qt >= 6.5; on older Qt the mode
//                is guessed from the palette's window color).
//   colorsRaw    a tiny colors.toml-style palette (Sprites.themeColors parses it)
//                so fire, the dragon and the goblin get colors that read well on
//                the current mode instead of the generic fallbacks.
//   themeName    "windows-dark" / "windows-light". Sprites.themeInfo() does not
//                know these names, so the pet wears the default custom-theme bow;
//                users can still map them in config.themePets ("windows-dark": "cat").
//   uiFont       Segoe UI (falls back to the default sans font elsewhere)
//   popupBg/popupFg/popupBorder, selBg/selFg, radius   Windows 11-ish menu look
//   reload()     re-evaluate everything (bound to `DesktopPet.exe reload`)
// Everything is a binding on SystemPalette / styleHints, so changing the accent
// or switching light/dark in Windows settings updates the pet live (Qt re-reads
// the system palette on WM_SETTINGCHANGE and emits paletteChanged).
Item {
  id: host

  readonly property string name: "windows"

  // bumped by reload() to force every binding below to re-evaluate
  property int rev: 0

  SystemPalette { id: sys; colorGroup: SystemPalette.Active }

  function lum(c) { return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b }

  // Qt.styleHints.colorScheme: 0 Unknown, 1 Light, 2 Dark (Qt >= 6.5; undefined on 6.4)
  readonly property bool dark: {
    rev
    var cs = Qt.styleHints ? Qt.styleHints.colorScheme : undefined
    if (cs === 2) return true
    if (cs === 1) return false
    return lum(sys.window) < 0.5
  }

  readonly property color sysAccent: {
    rev
    var a = sys.accent   // undefined before Qt 6.6
    return (a !== undefined && a !== null) ? a : sys.highlight
  }
  // keep the accent readable on the background (the pet body is drawn in it)
  readonly property color accent: {
    var a = sysAccent
    if (dark && lum(a) < 0.18) return Qt.lighter(a, 1.7)
    if (!dark && lum(a) > 0.82) return Qt.darker(a, 1.6)
    return a
  }
  readonly property color background: dark ? "#202020" : "#f3f3f3"
  readonly property color foreground: dark ? "#ffffff" : "#1b1b1b"
  readonly property string uiFont: "Segoe UI"

  // popup look (context menu), close to Windows 11 menus
  readonly property color popupBg: dark ? "#2c2c2c" : "#f9f9f9"
  readonly property color popupFg: foreground
  readonly property color popupBorder: dark ? "#454545" : "#e5e5e5"
  readonly property color selBg: dark ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0, 0, 0, 0.05)
  readonly property color selFg: accent
  readonly property int radius: 8

  readonly property string themeName: dark ? "windows-dark" : "windows-light"

  // Windows Terminal "Campbell" (dark) and "One Half Light" (light) ANSI colors.
  readonly property var ansi: dark ? {
      red: "#e74856", yellow: "#f9f1a5", orange: "#f7934c", green: "#16c60c",
      cyan: "#61d6d6", blue: "#3b78ff", magenta: "#b4009e",
      bright_green: "#4ee34e", bright_cyan: "#9ae6e6", brown: "#a0522d" }
    : {
      red: "#e45649", yellow: "#c18301", orange: "#d75f00", green: "#50a14f",
      cyan: "#0997b3", blue: "#0184bc", magenta: "#a626a4",
      bright_green: "#3fa33f", bright_cyan: "#36a8bd", brown: "#8b4513" }

  function hex(c) {
    function h2(v) { var s = Math.round(v * 255).toString(16); return s.length < 2 ? "0" + s : s }
    return "#" + h2(c.r) + h2(c.g) + h2(c.b)
  }

  readonly property string colorsRaw: {
    var lines = [
      'mode = "' + (dark ? "dark" : "light") + '"',
      'accent = "' + hex(accent) + '"',
      'foreground = "' + hex(foreground) + '"',
      'background = "' + hex(background) + '"'
    ]
    for (var k in ansi) lines.push(k + ' = "' + ansi[k] + '"')
    return lines.join("\n") + "\n"
  }

  function reload() { rev++ }

  // Terminal wording for PetCore's one-time letter-eating hint (see PetCore.showHint).
  function letterHint(reason, terms) {
    var seen = terms && terms.length ? terms[0] : "another terminal"
    if (reason === "no-remote-control")
      return { bubble: "I'm hungry for letters, but your terminal won't let me read it!",
               body: "Letter-eating works in Windows Terminal, the classic console and WezTerm. "
                   + "For WezTerm, make sure wezterm.exe is installed next to wezterm-gui.exe." }
    if (reason === "unsupported-terminal")
      return { bubble: "I can't read " + seen + " yet. Berries it is!",
               body: "Letter-eating works in Windows Terminal, the classic console and WezTerm. "
                   + "Other terminals get berries instead." }
    return null
  }
}
