# Desktop Pet on macOS

Status: **code written, not yet proven on a real Mac.** The shared parts build and pass
their tests on Linux. Nothing below is confirmed until its box is ticked.

The Mac version reuses the Windows port (see [WINDOWS-PORT.md](WINDOWS-PORT.md)). The
shared files (`PetCore.qml`, `PetMenu.qml`, `PetBall.qml`, `PetStore.qml`, `PetBuddy.qml`,
`Sprites.js`) stay unchanged; only the native edges differ.

## Build it

```sh
xcode-select --install           # once
brew install cmake ninja qt      # once
desktop/build-mac.sh             # build and test
open build-mac/bin/DesktopPet.app
desktop/build-mac.sh package     # dist/DesktopPet-macos.zip
```

## What is where

| Piece | File |
| --- | --- |
| Windows, screens, pointer, full-screen check | `desktop/helper/mac/mac_compositor.mm` |
| Dock app names for the goblin heist (read-only) | `desktop/helper/mac/mac_dock.mm` |
| Floating on every Space, click-through | `desktop/compat/mac/mac_window.mm`, `PanelWindow::updateMacWindow()` |
| Accent color, light and dark mode | `desktop/app/hosts/MacHost.qml` |
| Menu bar icon, launch at login | `desktop/app/petapp.cpp` |
| App bundle and icon | `desktop/app/mac/` |

## Rules

- No privacy prompts. The pet must never need Screen Recording, Accessibility or Input
  Monitoring. Window titles are optional: macOS hides them without Screen Recording.
- Never change the Dock or system settings. The heist only pretends.
- Write outside the pet's own folders only when the user ticks "Launch at login"
  (`~/Library/LaunchAgents/io.github.3thand.desktop-pet.plist`).
- The Claude-powered chat starts turned off.
- Linux and Windows must keep building and passing their tests.
- Nothing personal in commits, screenshots or logs: no user names, home paths, window
  titles or network details.

## Check on a real Mac

- [ ] `desktop/build-mac.sh` builds and every test passes
- [ ] `pet-helper monitor`, `cursor`, `scan` and `dock-info` print sensible JSON
      (in `build-mac/bin/DesktopPet.app/Contents/MacOS/`)
- [ ] The pet appears, moves, and has no box or shadow around it
- [ ] No Dock icon; the slime is in the menu bar and its menu works
- [ ] Clicks beside the pet reach the app underneath; clicks on the pet pet it
- [ ] Dragging the pet works, including fast drags
- [ ] Right-click opens the menu; clicking outside closes it
- [ ] Clicking the pet does not take the keyboard away from the current app
- [ ] The pet follows to other Spaces and hides over a full-screen app
- [ ] A maximized (not full-screen) window does not hide it, including on a notched display
- [ ] Two displays: the pet stays on the right one
- [ ] Changing accent color or dark mode updates the pet live
- [ ] "Launch at login" writes the file when ticked and removes it when unticked
- [ ] WezTerm: burned letters line up with the text (the title bar height is assumed to be 28 pt)
- [ ] `sudo` is never needed and macOS asks for no permission
- [ ] Idle CPU use stays low (Activity Monitor)

## Not done yet

- Eating letters in Ghostty, kitty, iTerm2 and Terminal. Those terminals get berries.
- Developer ID signing and notarization, which need a paid Apple Developer account. Until
  then macOS blocks a downloaded copy on first launch, and people must allow it under
  System Settings > Privacy & Security.
- Two identical displays report the same name, so the pet can't always tell them apart.
