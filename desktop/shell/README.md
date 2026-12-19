# Build buddy for PowerShell (optional)

`desktop-pet-buddy.ps1` lets the pet react to your terminal: it cheers when tests
pass (`cargo test`, `npm test`, ...), celebrates `git push`, and winces when a
command fails. It records **only** the command name (plus `push`/`test`), the exit
code and the duration, in
`%LOCALAPPDATA%\desktop-pet\run\desktop-pet\buddy.json`. No arguments, paths or
output, and nothing leaves your PC. The pet works fine without it.

## Install

```powershell
New-Item -ItemType Directory -Force "$env:LOCALAPPDATA\desktop-pet" | Out-Null
Copy-Item .\desktop-pet-buddy.ps1 "$env:LOCALAPPDATA\desktop-pet\"
Unblock-File "$env:LOCALAPPDATA\desktop-pet\desktop-pet-buddy.ps1"
if (!(Test-Path $PROFILE)) { New-Item -ItemType File -Force $PROFILE | Out-Null }
Add-Content $PROFILE '. "$env:LOCALAPPDATA\desktop-pet\desktop-pet-buddy.ps1"'
```

Open a new PowerShell window. If you use starship or oh-my-posh, keep the
desktop-pet line *after* their init line. If PowerShell says scripts are disabled,
skip the buddy: it is optional. (Changing your execution policy would make it work, but that is a Windows security setting, so only do it if you already understand the trade-off.)
Works in Windows PowerShell 5.1 and PowerShell 7 (Windows Terminal, WezTerm, VS Code).

## Uninstall

Remove the `desktop-pet-buddy.ps1` line from your profile (`notepad $PROFILE`) and
open a new window. `Disable-DesktopPetBuddy` turns it off in the current window.

## Test

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File desktop\shell\tests\test-desktop-pet-buddy.ps1
```
