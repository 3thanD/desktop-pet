# desktop-pet build buddy hook for PowerShell (Windows PowerShell 5.1 and PowerShell 7+).
# OPTIONAL. The PowerShell twin of desktop-pet-buddy.bash / .zsh: after each command
# it records ONLY the command's name (plus "push"/"test" for git/cargo/npm/go/make/
# yarn/pnpm/bun), its exit code and its duration in seconds, overwriting
#   %LOCALAPPDATA%\desktop-pet\run\desktop-pet\buddy.json      {"t":..,"cmd":"git push","code":0,"dur":12}
# (the app maps XDG_RUNTIME_DIR to %LOCALAPPDATA%\desktop-pet\run and PetBuddy.qml
# reads <XDG_RUNTIME_DIR>/desktop-pet/buddy.json). No arguments, paths or output are
# ever written, and nothing leaves your machine. The pet then cheers when tests pass,
# celebrates a push and commiserates when a command fails.
#
# Install (current user only):
#   1. Put this file somewhere permanent, e.g.
#        %LOCALAPPDATA%\desktop-pet\desktop-pet-buddy.ps1
#      If you downloaded it, unblock it:  Unblock-File <path>\desktop-pet-buddy.ps1
#   2. Add one line to your PowerShell profile:
#        if (!(Test-Path $PROFILE)) { New-Item -ItemType File -Force $PROFILE | Out-Null }
#        Add-Content $PROFILE '. "$env:LOCALAPPDATA\desktop-pet\desktop-pet-buddy.ps1"'
#   3. Open a new PowerShell window.
#   If PowerShell says running scripts is disabled, profiles are blocked on your
#   machine; you can allow your own local scripts with
#        Set-ExecutionPolicy -Scope CurrentUser RemoteSigned
#   or simply skip the build buddy (the pet works fine without it).
#
# Uninstall:
#   Remove that line from $PROFILE (notepad $PROFILE) and open a new window.
#   To switch it off in the current window only: Disable-DesktopPetBuddy

if ($global:__dpBuddyLoaded) { return }
$global:__dpBuddyLoaded = $true
$global:__dpLastId = $null
try { $global:__dpLastId = (Get-History -Count 1).Id } catch { }   # ignore what ran before loading

function global:__dp_dir {
    if (-not $env:LOCALAPPDATA) { return $null }
    return (Join-Path (Join-Path (Join-Path $env:LOCALAPPDATA 'desktop-pet') 'run') 'desktop-pet')
}

# full command line -> safe short name ("git push", "cargo test", "npm", "build.ps1")
function global:__dp_name([string]$line) {
    $w = @(($line.Trim() -split '\s+') | Where-Object { $_ -ne '' })
    $i = 0
    while ($i -lt $w.Count -and ($w[$i] -eq '&' -or $w[$i] -eq '.' -or $w[$i] -eq 'sudo' -or $w[$i] -eq 'command')) { $i++ }
    if ($i -ge $w.Count) { return '' }
    $c = ($w[$i].Trim([char[]]@("'", '"')) -split '[\\/]')[-1]
    $c = $c -replace '\.(exe|cmd|bat|com)$', ''
    $s = if ($i + 1 -lt $w.Count) { $w[$i + 1] } else { '' }
    $pair = "${c}:$s"
    if (@('git:push', 'cargo:test', 'npm:test', 'go:test', 'make:test', 'yarn:test', 'pnpm:test', 'bun:test') -ccontains $pair) {
        return "$c $s"
    }
    return ($c -replace '[^A-Za-z0-9._+-]', '')
}

function global:__dp_write([string]$cmd, [int]$code, [int]$dur) {
    $dir = __dp_dir
    if (-not $dir -or -not $cmd) { return }
    if (-not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Force -Path $dir | Out-Null }
    # microseconds since the epoch, like ${EPOCHREALTIME/./} in the bash hook
    $t = [DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds() * 1000
    $json = '{"t":' + $t + ',"cmd":"' + $cmd + '","code":' + $code + ',"dur":' + $dur + '}'
    $dst = Join-Path $dir 'buddy.json'
    $tmp = "$dst.$PID"
    [System.IO.File]::WriteAllText($tmp, $json + "`n")   # UTF-8 without BOM
    Move-Item -LiteralPath $tmp -Destination $dst -Force
}

function global:__dp_record([bool]$ok, $lastExit) {
    $h = Get-History -Count 1
    if (-not $h -or $h.Id -eq $global:__dpLastId) { return }   # empty Enter, or already recorded
    $global:__dpLastId = $h.Id
    $name = __dp_name $h.CommandLine
    if (-not $name) { return }
    $code = 0
    if (-not $ok) {
        $code = 1
        if ($lastExit -is [int] -and $lastExit -ne 0) { $code = $lastExit }
    }
    $dur = [int][Math]::Floor(($h.EndExecutionTime - $h.StartExecutionTime).TotalSeconds)
    __dp_write $name $code $dur
}

# Wrap the existing prompt (load this AFTER starship / oh-my-posh init lines so it
# wraps theirs). Their prompt still sees the real $LASTEXITCODE and, best effort,
# the real $? (re-created below with an ignored error).
$global:__dpOrigPrompt = $function:prompt
function global:prompt {
    $ok = $?                        # must be the first statement
    $lastExit = $global:LASTEXITCODE
    try { __dp_record $ok $lastExit } catch { }
    $global:LASTEXITCODE = $lastExit
    if (-not $global:__dpOrigPrompt) { return "PS $($executionContext.SessionState.Path.CurrentLocation)> " }
    if (-not $ok) { Write-Error -Message 'desktop-pet' -ErrorAction Ignore }   # leaves $? = $false
    & $global:__dpOrigPrompt
}

function global:Disable-DesktopPetBuddy {
    if ($global:__dpOrigPrompt) { Set-Item -Path function:global:prompt -Value $global:__dpOrigPrompt }
    $global:__dpBuddyLoaded = $false
}
