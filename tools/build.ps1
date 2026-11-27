<#
.SYNOPSIS
  Builds ZebraTray with the toolchain installed by tools\setup-qt6.ps1.

.DESCRIPTION
  Out-of-source build in build\<config>. With -Deploy the program and the Qt files it
  needs are collected in dist\ZebraTray (copy that folder to the user's PC).

  The deployed set is deliberately small: only the Schannel TLS plugin is shipped
  (TLS is done by Windows), no OpenSSL, no network-information or generic plugins.

.PARAMETER Config
  release (default) or debug.

.PARAMETER Deploy
  Collect a redistributable folder in dist\ZebraTray (release only).

.PARAMETER Clean
  Remove the build folder first.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File tools\build.ps1 -Deploy
#>
[CmdletBinding()]
param(
    [ValidateSet('release', 'debug')][string]$Config = 'release',
    [string]$QtRoot = 'C:\Qt',
    [string]$QtVersion = '6.12.1',
    [switch]$Deploy,
    [switch]$Clean
)

$ErrorActionPreference = 'Stop'

$Project  = Split-Path -Parent $PSScriptRoot
$QtDir    = Join-Path $QtRoot "$QtVersion\mingw_64"
$MingwDir = Join-Path $QtRoot 'Tools\mingw1510_64'
$BuildDir = Join-Path $Project "build\$Config"
$DistDir  = Join-Path $Project 'dist\ZebraTray'

foreach ($tool in @((Join-Path $QtDir 'bin\qmake.exe'), (Join-Path $MingwDir 'bin\g++.exe'))) {
    if (-not (Test-Path -LiteralPath $tool)) { throw "$tool not found. Run tools\setup-qt6.ps1 first." }
}

# Only for this process; the system PATH is not touched.
$env:PATH = (Join-Path $QtDir 'bin') + ';' + (Join-Path $MingwDir 'bin') + ';' + $env:PATH

function Invoke-Tool([string]$Exe, [string[]]$Arguments) {
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Exe failed with exit code $LASTEXITCODE" }
}

if ($Clean -and (Test-Path -LiteralPath $BuildDir)) { Remove-Item -LiteralPath $BuildDir -Recurse -Force }
New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null

Push-Location $BuildDir
try {
    Write-Host "==> qmake ($Config)" -ForegroundColor Cyan
    Invoke-Tool 'qmake.exe' @((Join-Path $Project 'zebra.pro'), '-spec', 'win32-g++', "CONFIG+=$Config", 'CONFIG-=debug_and_release')
    Write-Host '==> make' -ForegroundColor Cyan
    # The Makefile does not know that zebra.rc includes version.h: compile it every time.
    Get-ChildItem -LiteralPath $BuildDir -Recurse -Filter 'zebra_res.o' | Remove-Item -Force
    Invoke-Tool 'mingw32-make.exe' @("-j$([Environment]::ProcessorCount)")
} finally {
    Pop-Location
}

$Exe = Get-ChildItem -LiteralPath $BuildDir -Recurse -Filter zebra.exe | Select-Object -First 1
if (-not $Exe) { throw "zebra.exe was not produced in $BuildDir" }
Write-Host "`nBuilt: $($Exe.FullName)" -ForegroundColor Green

if ($Deploy) {
    if ($Config -ne 'release') { throw '-Deploy needs -Config release.' }
    Write-Host "==> collecting $DistDir" -ForegroundColor Cyan
    if (Test-Path -LiteralPath $DistDir) { Remove-Item -LiteralPath $DistDir -Recurse -Force }
    New-Item -ItemType Directory -Force -Path $DistDir | Out-Null
    Copy-Item -LiteralPath $Exe.FullName -Destination $DistDir
    # The program is under the GNU GPL v2: its text goes with every copy.
    Copy-Item -LiteralPath (Join-Path $Project 'LICENSE') -Destination (Join-Path $DistDir 'LICENSE.txt')
    Invoke-Tool 'windeployqt.exe' @(
        '--release', '--compiler-runtime',
        '--no-translations', '--no-system-d3d-compiler', '--no-opengl-sw',
        (Join-Path $DistDir 'zebra.exe'))

    # TLS comes from Windows (Schannel). Do not ship the OpenSSL backend: it would go
    # looking for libssl/libcrypto DLLs on the PATH of the user's machine.
    foreach ($plugin in @('tls\qopensslbackend.dll', 'tls\qcertonlybackend.dll')) {
        $p = Join-Path $DistDir $plugin
        if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Force }
    }
    # Not used by the program.
    foreach ($dir in @('networkinformation', 'generic')) {
        $p = Join-Path $DistDir $dir
        if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Recurse -Force }
    }

    $size = (Get-ChildItem -LiteralPath $DistDir -Recurse -File | Measure-Object Length -Sum).Sum
    Write-Host ("Deployed: {0} ({1:N1} MB)" -f $DistDir, ($size / 1MB)) -ForegroundColor Green
}
