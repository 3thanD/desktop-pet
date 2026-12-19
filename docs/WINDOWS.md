# Desktop Pet on Windows (preview)

A tiny pixel pet (slime, cat, baby dragon or goblin) that lives on your desktop: it hatches
from an egg, wanders along your windows, gets hungry, plays fetch, sleeps at night and slowly
grows up over real days of care. This is the **Windows preview** of the
[Omarchy desktop pet](../README.md): the same pet code, running in a small Qt app instead of
Omarchy's shell.

> **Preview = rough edges.** It is built automatically from the `windows-port` work in progress,
> it is **not code-signed**, and some features from Linux are missing or limited (see
> [What works](#what-works-and-what-doesnt-yet)). Please report anything odd: that's the point.
> A 20-minute test checklist is in [WINDOWS-TESTING.md](WINDOWS-TESTING.md).

## Requirements

- Windows 10 (version 1809 or newer) or Windows 11, 64-bit (x64). ARM PCs may work through
  emulation but are untested.
- No administrator rights needed. Nothing else to install for the basic pet.
- Optional: [WezTerm](https://wezfurlong.org/wezterm/) for letter-eating, and
  [Claude Code](https://claude.com/claude-code) for the pet's "brain" (see below).

## Download

There are two ways to get a build. Both contain the same files.

1. **Prerelease** (easiest, no GitHub account needed): open the repository's
   [Releases page](https://github.com/3thanD/desktop-pet/releases) and pick the newest
   *Windows preview* entry. Releases are only published by hand after a build passed its checks.
2. **Latest build from CI** (needs a free GitHub account): open
   [Windows builds of the `windows-port` branch](https://github.com/3thanD/desktop-pet/actions/workflows/windows.yml?query=branch%3Awindows-port),
   click the newest green run, and download from *Artifacts* at the bottom. Only use runs from
   the `windows-port` branch: runs from other branches or pull requests are not reviewed builds.

Each build offers:

| File | What it is |
| --- | --- |
| `DesktopPet-windows-x64-<commit>-setup.exe` | Installer. Per-user, no admin prompt. Recommended. |
| `DesktopPet-windows-x64-<commit>.zip` | Portable: unzip anywhere, run `DesktopPet.exe`. Nothing is registered unless you tick *Launch at login* in the tray (untick it before deleting the folder). |
| `SHA256SUMS.txt` | Checksums of the two files above. |

`<commit>` is the short Git commit the build came from, so you (and bug reports) can tell
exactly which code you are running.

### Check the download (optional, recommended)

In PowerShell, in your Downloads folder:

```powershell
Get-FileHash .\DesktopPet-windows-x64-*-setup.exe -Algorithm SHA256
```

Compare the result (case doesn't matter) with the matching line in `SHA256SUMS.txt`. If it
doesn't match, don't run it, and tell us.

### "Windows protected your PC" (SmartScreen)

Because the preview is not code-signed, Windows SmartScreen will show a blue
**"Windows protected your PC"** box the first time. This is expected for unsigned hobby
software and does not mean a virus was found. To continue:

1. Click **More info**.
2. Check that the app name is `DesktopPet-windows-x64-...-setup.exe` (or `DesktopPet.exe`).
3. Click **Run anyway**.

If you downloaded the zip, Windows may also mark the extracted files as "from the internet".
Right-click the zip → *Properties* → tick **Unblock** → OK *before* extracting to avoid repeated
prompts. Your antivirus may also scan it; that's fine. If your antivirus *blocks* it, please file a
bug with the detection name rather than disabling protection.

## Install

**Installer:** run the `-setup.exe`. It installs for your user only, into
`%LOCALAPPDATA%\Programs\DesktopPet`, adds a **Desktop Pet** Start Menu shortcut, and offers
**"Start Desktop Pet when I sign in to Windows"** (off unless you tick it). At the end it can start
the pet straight away. Installing a newer build over an older one keeps your pet.

**Zip:** extract the folder anywhere you like (e.g. `Documents\DesktopPet`) and double-click
`DesktopPet.exe`. Keep all the files together; `pet-helper.exe` must stay next to `DesktopPet.exe`.

An egg appears on your desktop. Give it a minute.

## Playing

- **Right-click the pet** for its menu: pick a pet, name it, feed, throw the ball, heal, stats,
  "say something", settings, turn off.
- **Fetch:** throw a ball from the menu, or grab the ball and flick it with the mouse. Longer
  throws make it happier. (The dragon may toast it; the goblin may run off with it.)
- **Tray icon:** the pet also has an icon in the notification area (click the `^` next to the
  clock if it is hidden). Use it to show/hide the pet, open the menu and quit (exact items may change between preview builds). The pet keeps
  running in the tray when you "turn it off" from its menu.
- **Commands:** `DesktopPet.exe` doubles as a remote control for the running pet. In PowerShell
  (from the install folder, `cd $env:LOCALAPPDATA\Programs\DesktopPet`):

  ```powershell
  .\DesktopPet.exe feed            # toss a berry treat
  .\DesktopPet.exe fetch           # throw the ball
  .\DesktopPet.exe menu            # open the pet's menu
  .\DesktopPet.exe heal            # restore anything eaten/borrowed right now
  .\DesktopPet.exe wake            # wake it up
  .\DesktopPet.exe status          # print the pet's stats as JSON
  .\DesktopPet.exe bubble "hi!"    # make it say something
  .\DesktopPet.exe evolveSet 3 cyber   # testing only: force stage 1-4 (classic|cyber|chonk)
  ```

  If the pet isn't running, any command except `status`, `ping`, `off`, `hide` and `quit` starts it first.

Preferences live in `%USERPROFILE%\.config\desktop-pet\config.json` (the menu edits it for you);
the same keys as on Linux apply.

## What works and what doesn't (yet)

| Feature | Windows preview |
| --- | --- |
| Pet walking, sleeping, hunger, moods, evolution, all four pets | Yes |
| Right-click menu, stats, naming, feed, fetch, heal | Yes |
| Multiple monitors and display scaling | Yes (please test: mixed scaling is the riskiest part) |
| Hiding while a game or video is full-screen | Yes |
| **Eating letters from your terminal** | **Windows Terminal, the classic console (cmd/PowerShell windows) and [WezTerm](https://wezfurlong.org/wezterm/).** Windows Terminal and the console are read through Windows' accessibility interface (UI Automation), read-only. This is the least-tested part of the preview: patches may land slightly off; please report it. Other terminals get berries. To turn terminal reading off completely, set the user environment variable `PET_DISABLE_UIA=1` (WezTerm still works) or untick *eat* in the menu. |
| Dragon fire turning text red | Same terminal requirement as letter-eating |
| **Goblin "heist"** | **Visual only.** The goblin pretends to grab a taskbar icon; your real taskbar, pinned apps and settings are never touched. |
| Theme colours | Built-in palette that should follow Windows light/dark mode (please test); no Omarchy themes on Windows |
| **The brain** (in-character lines) | **Off by default on Windows.** Turn it on in the right-click menu. Needs [Claude Code](https://claude.com/claude-code) installed **and logged in**; it uses your own Claude quota (at most 8 short calls an hour). With it off the pet uses canned lines. |
| Build buddy (reacts to failed/passing commands) | Experimental: needs the PowerShell hook, if included in your build (see release notes) |
| Code signing, auto-update, macOS | Not in the preview |

## Uninstall

- **Installer version:** *Settings → Apps → Installed apps → Desktop Pet → Uninstall* (or
  *Control Panel → Programs*). It closes the pet, removes the program, the Start Menu shortcut and
  the sign-in entry, then **asks whether to delete your pet's save data too**. Answer *No* to keep
  your pet for a later reinstall. (A silent/scripted uninstall always keeps the data.)
- **Zip version:** quit the pet from the tray icon and delete the folder.

To remove the save data by hand, delete the two folders listed below.

## Where your data lives

| What | Where |
| --- | --- |
| Program (installer) | `%LOCALAPPDATA%\Programs\DesktopPet` |
| Settings (`config.json`) | `%USERPROFILE%\.config\desktop-pet` |
| Your pet's life (`state.json`, rolling `state.json.bak`) | `%USERPROFILE%\.local\state\desktop-pet` |
| Temporary runtime files (IPC, build-buddy events) | `%LOCALAPPDATA%\desktop-pet\run` |
| Brain history (`memory.json`: recent pet events and lines the pet said) | `%USERPROFILE%\.local\state\desktop-pet` |
| "Start with Windows" (only if you ticked it) | `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` → `DesktopPet` |

The odd-looking `.config` / `.local` folders are deliberate: they keep the Windows port
identical to the Linux pet's layout. Nothing is written outside your user profile, and nothing
needs administrator rights.

## Privacy

- **No network access.** The app and its helper never connect to the internet. There is no
  telemetry, no analytics and no update check.
- The **only** thing that can use the network is the optional local `claude` CLI (Claude Code)
  for the brain, which you install and log in to yourself. It runs with **all tools disabled**,
  rate-limited, and its reply is shown as text only, never executed. It is sent the pet's
  name/type/stage/stats/mood, the time of day and recent pet events (kept locally in
  `memory.json`), including the few letters the pet ate. It is **not** sent the clipboard or
  your terminal's contents. Window titles are sent **only** if you switch on the menu's
  *share title* option, which sends the focused window's app name and title. The brain is off
  by default; when it is off, zero Claude calls are made.
- To decide where to walk and what to eat, the helper reads the positions of your monitors and
  windows and the names of the programs that own them (for example `wezterm-gui`), locally, in
  memory. When the pet goes to eat, it reads the **visible text** of the chosen terminal window
  (Windows Terminal, console or WezTerm) to find letters. That text is not saved or sent; only
  the handful of letters it eats are noted in `memory.json`.
- **Build buddy** (if you install its hook) records only the **command name**, its **exit code**
  and **duration**, never arguments, paths or output, in the temporary runtime folder above.
- Everything is open source in this repository; the Windows build is produced by the public
  workflow [`.github/workflows/windows.yml`](../.github/workflows/windows.yml), and each
  download's commit is in its file name.

## Reporting a bug

Use **[New issue → Windows preview bug](https://github.com/3thanD/desktop-pet/issues/new?template=windows_bug.yml)**.
It asks for the build's commit (from the file name), your Windows version, monitors/scaling and
what happened. Screenshots or a short screen recording help a lot (Win+Shift+S /
Win+Alt+R). See [WINDOWS-TESTING.md](WINDOWS-TESTING.md) for what to try.

---

## Proposed README snippet (for the lead to merge)

The README is shared, so this section is proposed here rather than edited in place. Suggested
placement: right after the *Install* section.

```markdown
## Windows (preview)

A Windows build of the same pet is in preview for testers: per-user installer or portable zip,
no admin rights, not code-signed yet (SmartScreen: *More info → Run anyway*). Letter-eating
needs WezTerm for now, the goblin's heist is visual only, and the optional brain needs Claude
Code installed and logged in.

Download the newest *Windows preview* from
[Releases](https://github.com/3thanD/desktop-pet/releases) (or the latest
[CI build](https://github.com/3thanD/desktop-pet/actions/workflows/windows.yml)), then read
[docs/WINDOWS.md](docs/WINDOWS.md). Testers: [docs/WINDOWS-TESTING.md](docs/WINDOWS-TESTING.md).
```
