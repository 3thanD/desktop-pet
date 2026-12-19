// Fallback used only when desktop/helper/terminals/ provides no implementation yet
// (agent C owns the real one). No adapters: scan reports "no-terminal".
#include "terminals/terminal.h"

QList<TerminalAdapter *> terminalAdapters() { return {}; }
QStringList knownUnsupportedTerminals()
{
    return {QStringLiteral("windowsterminal"), QStringLiteral("wezterm-gui"), QStringLiteral("alacritty"),
            QStringLiteral("conhost"), QStringLiteral("openconsole")};
}
