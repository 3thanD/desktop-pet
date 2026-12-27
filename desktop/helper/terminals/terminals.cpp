// Registry of terminal adapters (mirrors scripts/terminals/__init__.py).
#include "terminal.h"
#include "uia.h"
#include "wezterm.h"

QList<TerminalAdapter *> terminalAdapters()
{
    static petterm::WezTermAdapter wezterm;
    static petterm::UiaTerminalAdapter uia;
    return {&wezterm, &uia};
}

QStringList knownUnsupportedTerminals()
{
    // Lower-case app names (exe without .exe) of terminals we can't read.
    QStringList l = {QStringLiteral("alacritty"), QStringLiteral("mintty"), QStringLiteral("hyper"),
                     QStringLiteral("tabby"), QStringLiteral("conemu"), QStringLiteral("conemu64"),
                     QStringLiteral("putty"), QStringLiteral("kitty"), QStringLiteral("ghostty"),
                     QStringLiteral("rio"), QStringLiteral("warp"), QStringLiteral("fluentterminal.app")};
#ifdef Q_OS_MACOS
    // executable names inside the .app bundles; Warp's is called "stable"
    l << QStringLiteral("terminal") << QStringLiteral("iterm2") << QStringLiteral("stable")
      << QStringLiteral("cmux");
#endif
#ifdef Q_OS_WIN
    const bool uiaOff = petterm::uiaDisabled();
#else
    const bool uiaOff = true;
#endif
    if (uiaOff)
        l << QStringLiteral("windowsterminal") << QStringLiteral("openconsole") << QStringLiteral("conhost")
          << QStringLiteral("cmd") << QStringLiteral("powershell") << QStringLiteral("pwsh");
    return l;
}
