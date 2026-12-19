# Self-test for desktop-pet-buddy.ps1 (no Pester needed). Run on Windows:
#   powershell -NoProfile -ExecutionPolicy Bypass -File desktop\shell\tests\test-desktop-pet-buddy.ps1
#   pwsh -NoProfile -File desktop/shell/tests/test-desktop-pet-buddy.ps1
# Exits 1 on failure. Uses a temporary LOCALAPPDATA; touches nothing else.
$ErrorActionPreference = 'Stop'
$tmp = Join-Path ([System.IO.Path]::GetTempPath()) ('dp-buddy-' + [guid]::NewGuid())
New-Item -ItemType Directory -Path $tmp | Out-Null
$realLocal = $env:LOCALAPPDATA
$env:LOCALAPPDATA = $tmp
$fail = 0
function Check($what, $got, $want) {
    if ($got -ceq $want) { Write-Host "PASS  $what" }
    else { Write-Host "FAIL  $what : got '$got' want '$want'"; $script:fail++ }
}
try {
    . (Join-Path $PSScriptRoot '..\desktop-pet-buddy.ps1')

    $cases = [ordered]@{
        'git push origin main'          = 'git push'
        'git commit -m "secret message"' = 'git'
        'C:\tools\cargo.exe test --all' = 'cargo test'
        '& npm test'                    = 'npm test'
        'npm.cmd test'                  = 'npm test'
        'sudo make test'                = 'make test'
        'go test ./...'                 = 'go test'
        '.\build.ps1 -Release'          = 'build.ps1'
        '. .\env.ps1'                   = 'env.ps1'
        'Get-ChildItem C:\secret\dir'   = 'Get-ChildItem'
        'python -m pytest'              = 'python'
        'git status | Out-Host'         = 'git'
        '"C:\x\node.exe" app.js'        = 'node'
        'ls;rm x'                       = 'lsrm'
        '   '                           = ''
    }
    foreach ($k in $cases.Keys) { Check "name [$k]" (__dp_name $k) $cases[$k] }

    __dp_write 'git push' 1 42
    $file = Join-Path $tmp 'desktop-pet\run\desktop-pet\buddy.json'   # <XDG_RUNTIME_DIR>/desktop-pet/buddy.json
    Check 'file exists' (Test-Path -LiteralPath $file) $true
    $raw = [System.IO.File]::ReadAllText($file)
    Check 'no BOM' ([int][char]$raw[0]) ([int][char]'{')
    $e = $raw | ConvertFrom-Json
    Check 'cmd' $e.cmd 'git push'
    Check 'code' $e.code 1
    Check 'dur' $e.dur 42
    Check 't is a number' ($e.t -is [long] -or $e.t -is [int] -or $e.t -is [double] -or $e.t -is [decimal]) $true
    $t1 = $e.t
    Start-Sleep -Milliseconds 20
    __dp_write 'cargo test' 0 3
    $e2 = [System.IO.File]::ReadAllText($file) | ConvertFrom-Json
    Check 't increases' ($e2.t -gt $t1) $true
    Check 'only buddy.json left' (@(Get-ChildItem -LiteralPath (Split-Path $file)).Count) 1
    __dp_write '' 0 0   # empty name: nothing written
    Check 'empty name ignored' (([System.IO.File]::ReadAllText($file) | ConvertFrom-Json).cmd) 'cargo test'

    Check 'prompt wrapped' ([bool](Get-Command prompt).ScriptBlock.ToString().Contains('__dp_record')) $true
    Disable-DesktopPetBuddy
    Check 'prompt restored' ([bool](Get-Command prompt).ScriptBlock.ToString().Contains('__dp_record')) $false
}
finally {
    $env:LOCALAPPDATA = $realLocal
    Remove-Item -LiteralPath $tmp -Recurse -Force -ErrorAction SilentlyContinue
}
if ($fail) { Write-Host "$fail failure(s)"; exit 1 }
Write-Host 'all passed'
