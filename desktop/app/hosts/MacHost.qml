import QtQuick

// macOS host adapter: the Mac counterpart of WindowsHost.qml and OmarchyHost.qml
// (same property surface, consumed by PetCore.qml). The accent color and light or
// dark mode come from System Settings > Appearance and update live.
Item {
  id: host

  readonly property string name: "macos"
  property int rev: 0

  SystemPalette { id: sys; colorGroup: SystemPalette.Active }

  function lum(c) { return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b }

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
  // keep the accent readable on the background (the pet's body is drawn in it)
  readonly property color accent: {
    var a = sysAccent
    if (dark && lum(a) < 0.18) return Qt.lighter(a, 1.7)
    if (!dark && lum(a) > 0.82) return Qt.darker(a, 1.6)
    return a
  }
  readonly property color background: dark ? "#1e1e1e" : "#ececec"
  readonly property color foreground: dark ? "#f5f5f7" : "#1d1d1f"
  readonly property string uiFont: ".AppleSystemUIFont"

  readonly property color popupBg: dark ? "#2a2a2c" : "#f6f6f6"
  readonly property color popupFg: foreground
  readonly property color popupBorder: dark ? "#48484a" : "#d2d2d7"
  readonly property color selBg: dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(0, 0, 0, 0.06)
  readonly property color selFg: accent
  readonly property int radius: 8

  readonly property string themeName: dark ? "macos-dark" : "macos-light"

  // Apple's system colors
  readonly property var ansi: dark ? {
      red: "#ff453a", yellow: "#ffd60a", orange: "#ff9f0a", green: "#32d74b",
      cyan: "#64d2ff", blue: "#0a84ff", magenta: "#bf5af2",
      bright_green: "#66e07a", bright_cyan: "#9be3ff", brown: "#ac8e68" }
    : {
      red: "#ff3b30", yellow: "#c79400", orange: "#ff9500", green: "#28a745",
      cyan: "#0a93b8", blue: "#007aff", magenta: "#af52de",
      bright_green: "#34c759", bright_cyan: "#32ade6", brown: "#a2845e" }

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
               body: "On a Mac, letter-eating works in WezTerm for now. Make sure it is installed in Applications." }
    if (reason === "unsupported-terminal")
      return { bubble: "I can't read " + seen + " yet. Berries it is!",
               body: "On a Mac, letter-eating works in WezTerm for now. Other terminals get berries instead." }
    return null
  }
}
