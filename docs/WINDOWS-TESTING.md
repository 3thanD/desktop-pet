# Windows preview: 20-minute test checklist

Thanks for testing! Work through what you can; skip anything that doesn't apply to your PC
(e.g. only one monitor). You don't need to be technical. For each item, note ✅ / ❌ / "weird".
When something goes wrong, [file a bug](#filing-a-bug) — one issue per problem is ideal.

Before you start: install the newest build (see [WINDOWS.md](WINDOWS.md)) and note the
**commit** from the file name, e.g. `DesktopPet-windows-x64-`**`1a2b3c4`**`-setup.exe`.

Commands below are typed in PowerShell from the install folder:

```powershell
cd $env:LOCALAPPDATA\Programs\DesktopPet   # or wherever you unzipped it
```

## 1. Install and first launch (3 min)

- [ ] SmartScreen shows *More info → Run anyway* (expected) and nothing else blocks the install.
      Antivirus warnings: note the product and detection name.
- [ ] The installer did **not** ask for administrator rights.
- [ ] *Start Menu → Desktop Pet* exists and starts the pet.
- [ ] An egg appears within a few seconds, on your main monitor, above other windows.
- [ ] The pet has **no taskbar button** and doesn't steal focus: keep typing in another app while
      it moves around. Clicks on empty space next to the pet reach the window underneath.
- [ ] A tray icon appears (check the `^` overflow next to the clock).
- [ ] Hatch it quickly for testing: `.\DesktopPet.exe evolveSet 1 classic` (or wait).

## 2. Basic play (4 min)

- [ ] **Right-click** the pet: the menu opens next to it, is readable, and closes when you click
      elsewhere or press Esc.
- [ ] Menu → feed: a treat drops and the pet eats it.
- [ ] Menu → throw ball (or `.\DesktopPet.exe fetch`): the pet chases and returns the ball. Grab
      the ball with the mouse and flick it; it flies and bounces off the screen edges.
- [ ] `.\DesktopPet.exe menu` opens the menu; `.\DesktopPet.exe feed` feeds it;
      `.\DesktopPet.exe status` prints JSON stats.
- [ ] `.\DesktopPet.exe bubble "hello from Windows"` shows a speech bubble.
- [ ] Evolution shortcuts: `.\DesktopPet.exe evolveSet 2 classic`, then `evolveSet 3 cyber`,
      `evolveSet 3 chonk`, `evolveSet 4 classic`. The pet changes look each time with no
      glitches. Try each pet from the menu (slime, cat, dragon, goblin) at a couple of stages.
- [ ] Dragon: `.\DesktopPet.exe fire`. Goblin: `.\DesktopPet.exe heist` — the heist must be
      **visual only**: your real taskbar icons never move or disappear.

## 3. Displays (5 min) — the most important part

- [ ] **Multi-monitor:** the pet can walk/be carried onto every monitor and never ends up stuck
      off-screen. Unplugging a monitor while the pet is on it brings the pet back to a visible one.
- [ ] **Mixed scaling:** if your monitors use different *Display → Scale* values (e.g. laptop
      150 % + external 100 %), check the pet is the same apparent size on each, stands on window
      tops/the taskbar edge (not floating or sunk), and the menu opens in the right place.
- [ ] Change the scale of one monitor while the pet runs; it should re-settle within a few seconds.
- [ ] **Full-screen:** start a full-screen game or a full-screen video (YouTube in F11 / Netflix
      / VLC). The pet must **hide** and must not cover it or cause stutter. It returns when you
      leave full-screen. (Borderless-windowed games count too, please note which game.)
- [ ] Taskbar on another edge (top/left) or auto-hide, if you use that: the pet still behaves.

## 4. System events (4 min)

- [ ] **Dark/light switch:** *Settings → Personalization → Colors → Choose your mode*. Switch
      between Light and Dark; the pet's colours/menu follow (or note that they don't).
- [ ] **Sleep/resume:** put the PC to sleep (or close the lid) for a minute, wake it. The pet is
      still there, responsive, and on a visible monitor. Same after locking with Win+L.
- [ ] Remote Desktop / switching user, if you use those: note anything odd.
- [ ] Quit from the tray icon, start again from the Start Menu: same pet, same name and stage.

## 5. Optional features (3 min)

- [ ] **Letter-eating (WezTerm):** open WezTerm with some text (e.g. `dir`), wait for the pet to
      get hungry or run `.\DesktopPet.exe hungry`. It walks to WezTerm and letters vanish; they
      come back after a few minutes or with `.\DesktopPet.exe heal`. Windows Terminal / others: it
      should just visit, never break anything.
- [ ] **Brain:** if Claude Code is installed and logged in, menu → "say something" produces a
      short in-character line. With brain off (menu), it only uses canned lines.
- [ ] "Start with Windows": if you ticked it, the pet starts after signing out and back in.

## 6. Uninstall (1 min)

- [ ] *Settings → Apps → Desktop Pet → Uninstall*: the pet closes, the uninstaller asks whether to
      delete your pet's data. Answer **No**, reinstall, and your pet is back. Then uninstall again
      answering **Yes** and check `%USERPROFILE%\.config\desktop-pet` and
      `%USERPROFILE%\.local\state\desktop-pet` are gone and the Start Menu entry is removed.

## Filing a bug

1. Open **[New issue → Windows preview bug](https://github.com/3thanD/desktop-pet/issues/new?template=windows_bug.yml)**
   (a free GitHub account is needed).
2. Fill in the build commit, your Windows version (*Win+R* → `winver`), your monitors and their
   scale, and what you expected vs what happened.
3. Attach a screenshot (Win+Shift+S) or a short recording (Snipping Tool's video mode, or
   Win+Alt+R in Game Bar).
4. If it's about the pet's behaviour, paste the output of `.\DesktopPet.exe status`.
5. Don't paste anything private: the status output contains only the pet's own stats, but check
   screenshots for personal windows before uploading.

Can't use GitHub? Send the same details to Ethan directly.
