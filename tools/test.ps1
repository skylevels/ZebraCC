<#
.SYNOPSIS
  Builds and runs the self-tests of ZebraTray.

.DESCRIPTION
  Always (offline):
    soapreply_test  - the parser of Zimbra answers on canned samples
    authguard_test  - the counter of rejected sign-ins, restarts included
    appsettings_test - first-run defaults, the move of the old filter to two lists, the
                      server and domain set for the PC by the installers
    secret_test     - the DPAPI protection of the stored password
    browsertabs_test - which browser tab titles count as the web client
    setup_test      - the parameters of setup.exe and the msiexec command line made of them
    i18n_test       - every message of the main window has a Russian translation
  With -Render:
    screens         - draws every window, light and dark, into build\screens\*.png
                      (the mail list includes a message full of markup)
  With -Server <host>:
    probe           - one anonymous request to that server through the notifier's own
                      transport settings (TLS, HTTP, SOAP). No login is attempted.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File tools\test.ps1 -Render -Server mail.example.com
#>
[CmdletBinding()]
param(
    [string]$Server,
    [switch]$Render,
    [string]$QtRoot = 'C:\Qt',
    [string]$QtVersion = '6.12.1'
)

$ErrorActionPreference = 'Stop'

$Project  = Split-Path -Parent $PSScriptRoot
$QtDir    = Join-Path $QtRoot "$QtVersion\mingw_64"
$MingwDir = Join-Path $QtRoot 'Tools\mingw1510_64'
if (-not (Test-Path -LiteralPath (Join-Path $QtDir 'bin\qmake.exe'))) { throw "Qt not found in $QtDir. Run tools\setup-qt6.ps1 first." }

$env:PATH = (Join-Path $QtDir 'bin') + ';' + (Join-Path $MingwDir 'bin') + ';' + $env:PATH
# Qt prints qInfo/qWarning to the debugger when there is no console window; force stderr.
$env:QT_FORCE_STDERR_LOGGING = '1'

function Build-Test([string]$Name) {
    $dir = Join-Path $Project "build\tests\$Name"
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
    Push-Location $dir
    try {
        # Out-Null: tool output must not leak into the function result (the path of the exe).
        & qmake.exe (Join-Path $Project "tests\$Name.pro") -spec win32-g++ 'CONFIG+=release' 'CONFIG-=debug_and_release' | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "qmake failed for $Name" }
        & mingw32-make.exe "-j$([Environment]::ProcessorCount)" | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "build failed for $Name" }
    } finally {
        Pop-Location
    }
    $exe = Get-ChildItem -LiteralPath $dir -Recurse -Filter "$Name.exe" | Select-Object -First 1
    if (-not $exe) { throw "$Name.exe was not produced" }
    return $exe.FullName
}

$worst = 0

foreach ($name in @('soapreply_test', 'authguard_test', 'appsettings_test', 'secret_test', 'browsertabs_test')) {
    Write-Host "==> $name" -ForegroundColor Cyan
    $exe = Build-Test $name
    & $exe
    if ($LASTEXITCODE -ne 0) {
        Write-Host "${name}: $LASTEXITCODE check(s) failed" -ForegroundColor Red
        $worst = [Math]::Max($worst, $LASTEXITCODE)
    }
}

Write-Host "==> setup_test" -ForegroundColor Cyan
# Plain C++ with Windows calls, no Qt: built with g++ directly.
$setupDir = Join-Path $Project 'build\tests\setup_test'
New-Item -ItemType Directory -Force -Path $setupDir | Out-Null
& g++.exe -std=c++17 -O1 -Wall -Wextra -DUNICODE -D_UNICODE -o (Join-Path $setupDir 'setup_test.exe') `
    (Join-Path $Project 'tests\setup_test.cpp') (Join-Path $Project 'installer\setup\setupargs.cpp') -luser32
if ($LASTEXITCODE -ne 0) { throw 'build failed for setup_test' }
& (Join-Path $setupDir 'setup_test.exe')
if ($LASTEXITCODE -ne 0) {
    Write-Host "setup_test: $LASTEXITCODE check(s) failed" -ForegroundColor Red
    $worst = [Math]::Max($worst, $LASTEXITCODE)
}

Write-Host "==> i18n_test" -ForegroundColor Cyan
# The translation has to be current: rebuild the .qm from the .ts, then check every text
# of the code and of the forms (uic turns the forms into C++ for the check).
& lrelease.exe -silent (Join-Path $Project 'zebra_ru_RU.ts') -qm (Join-Path $Project 'zebra_ru_RU.qm')
if ($LASTEXITCODE -ne 0) { throw 'lrelease failed' }
$exe = Build-Test 'i18n_test'
$uiDir = Join-Path $Project 'build\tests\i18n_test\forms'
New-Item -ItemType Directory -Force -Path $uiDir | Out-Null
$sources = @()
foreach ($form in @('zebra', 'messages', 'alarm')) {
    $generated = Join-Path $uiDir "ui_$form.h"
    & uic.exe (Join-Path $Project "$form.ui") -o $generated
    if ($LASTEXITCODE -ne 0) { throw "uic failed on $form.ui" }
    $sources += $generated
}
$classes = [ordered]@{
    'zebra.cpp' = 'Zebra'; 'messages.cpp' = 'Messages'; 'alarm.cpp' = 'Alarm'; 'apptmodel.cpp' = 'ApptModel'
    'messmodel.cpp' = 'Messmodel'; 'tabledelegate.cpp' = 'MailDelegate'; 'main.cpp' = 'QObject'; 'settingsui.cpp' = 'Zebra'
    'notificationpopup.cpp' = 'NotificationPopup'
}
foreach ($file in $classes.Keys) { $sources += (Join-Path $Project $file) + '=' + $classes[$file] }
& $exe (Join-Path $Project 'zebra_ru_RU.qm') @sources
if ($LASTEXITCODE -ne 0) { $worst = [Math]::Max($worst, $LASTEXITCODE) }

if ($Render) {
    Write-Host "`n==> screens" -ForegroundColor Cyan
    $out = Join-Path $Project 'build\screens'
    New-Item -ItemType Directory -Force -Path $out | Out-Null
    $exe = Build-Test 'screens'
    & $exe $out
    if ($LASTEXITCODE -ne 0) { $worst = [Math]::Max($worst, $LASTEXITCODE) }
    Write-Host "pictures: $out"
}

if ($Server) {
    Write-Host "`n==> anonymous transport check against $Server" -ForegroundColor Cyan
    $exe = Build-Test 'probe'
    & $exe $Server
    $probeExit = $LASTEXITCODE
    Write-Host "probe exit code: $probeExit (0 = transport works, 2 = certificate rejected, 1 = other failure)"
    $worst = [Math]::Max($worst, $probeExit)
}

exit $worst
