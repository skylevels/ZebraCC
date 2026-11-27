<#
.SYNOPSIS
  Build toolchain for ZebraTray: Qt 6.12.1 (MinGW 64-bit) + MinGW-w64 15.1.0 compiler.

.DESCRIPTION
  Downloads the official Qt archives from download.qt.io and unpacks them into -Root
  (C:\Qt by default), in the same layout the Qt online installer uses:

      <Root>\6.12.1\mingw_64      Qt
      <Root>\Tools\mingw1510_64   compiler

  Nothing is installed into the system: no registry keys, no PATH changes, no
  services. To uninstall, delete the folder.

  Sources:
    * https://download.qt.io  - Qt 6.12.1 MinGW packages and the MinGW 15.1.0 toolchain
    * https://www.7-zip.org   - 7zr.exe, the console extractor for .7z (Windows 10 has none)

  Every archive is checked against the .sha1 file that download.qt.io itself serves
  (the archives come from mirrors, the checksums do not).

.PARAMETER Root
  Target folder. Must not contain spaces or non-ASCII characters.

.PARAMETER DryRun
  Only check that all files are reachable and print what would be downloaded.

.PARAMETER KeepArchives
  Do not delete the downloaded .7z files after a successful install.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File tools\setup-qt6.ps1
#>
[CmdletBinding()]
param(
    [string]$Root = 'C:\Qt',
    [switch]$DryRun,
    [switch]$KeepArchives
)

$ErrorActionPreference = 'Stop'

$QtVersion  = '6.12.1'
$QtBuild    = '6.12.1-0-202611180427'
$MingwBuild = '15.1.0-202610271023'
$Repo       = 'https://download.qt.io/online/qtsdkrepository/windows_x86/desktop'
$QtRepo     = "$Repo/qt6_6121/qt6_6121_mingw"
$QtPackage  = "$QtRepo/qt.qt6.6121.win64_mingw/$QtBuild"
$Suffix     = 'Windows-Windows_11_24H2-Mingw-Windows-Windows_11_24H2-X86_64.7z'
$SevenZrUrl = 'https://www.7-zip.org/a/7zr.exe'

$Curl = Join-Path $env:SystemRoot 'System32\curl.exe'
if (-not (Test-Path -LiteralPath $Curl)) { throw "curl.exe not found in System32 (needs Windows 10 1803 or newer)." }
if ($Root -match '[^\x21-\x7E]') { throw "Root '$Root' contains spaces or non-ASCII characters; qmake and MinGW do not cope with that." }

$QtDir    = Join-Path $Root "$QtVersion\mingw_64"
$MingwDir = Join-Path $Root 'Tools\mingw1510_64'
$Dl       = Join-Path $Root '_downloads'
$SevenZr  = Join-Path $Dl '7zr.exe'

# What the project needs: QtCore/Gui/Widgets/Network (qtbase), SVG icons (qtsvg),
# QRegExp (qt5compat), lrelease/lconvert for the translation (qttools), the compiler.
# The archives have no top-level folder of their own: each one goes where the Qt
# online installer puts it (the "Extract" operations in the repository's Updates.xml).
$Archives = @(
    @{ Name = 'qtbase';        Dest = $QtDir;                    Url = "${QtPackage}qtbase-$Suffix" },
    @{ Name = 'qtsvg';         Dest = $QtDir;                    Url = "${QtPackage}qtsvg-$Suffix" },
    @{ Name = 'qttools';       Dest = $QtDir;                    Url = "${QtPackage}qttools-$Suffix" },
    @{ Name = 'qt5compat';     Dest = $QtDir;                    Url = "$QtRepo/qt.qt6.6121.addons.qt5compat.win64_mingw/${QtBuild}qt5compat-$Suffix" },
    @{ Name = 'mingw-runtime'; Dest = (Join-Path $QtDir 'bin');  Url = "${QtPackage}x86_64-15.1.0-release-posix-seh-msvcrt-rt_v12-rev0-runtime.7z" },
    @{ Name = 'mingw-15.1.0';  Dest = $MingwDir;                 Url = "$Repo/tools_mingw1510/qt.tools.win64_mingw1510/${MingwBuild}mingw1510.7z" }
)

function Write-Step([string]$Text) { Write-Host "`n==> $Text" -ForegroundColor Cyan }

function Get-RemoteSize([string]$Url) {
    # Follows the redirect to a mirror and returns Content-Length of the final response.
    $head = & $Curl -sIL --max-time 60 $Url
    if ($LASTEXITCODE -ne 0) { throw "Cannot reach $Url (curl exit code $LASTEXITCODE)" }
    $status = 0
    $length = [int64]0
    foreach ($line in $head) {
        if ($line -match '^HTTP/\S+\s+(\d+)') { $status = [int]$Matches[1] }
        elseif ($line -match '^content-length:\s*(\d+)') { $length = [int64]$Matches[1] }
    }
    if ($status -ne 200) { throw "HTTP $status for $Url" }
    return $length
}

function Get-ExpectedSha1([string]$Url) {
    # Checksums must come from download.qt.io itself, so redirects are not followed here.
    $text = & $Curl -sS --fail --max-redirs 0 --max-time 60 "$Url.sha1"
    if ($LASTEXITCODE -ne 0) { throw "Cannot fetch checksum $Url.sha1 (curl exit code $LASTEXITCODE)" }
    $hash = (($text | Out-String).Trim() -split '\s+')[0].ToLower()
    if ($hash -notmatch '^[0-9a-f]{40}$') { throw "Unexpected checksum format for $Url.sha1" }
    return $hash
}

function Test-Sha1([string]$Path, [string]$Expected) {
    if (-not (Test-Path -LiteralPath $Path)) { return $false }
    return ((Get-FileHash -LiteralPath $Path -Algorithm SHA1).Hash.ToLower() -eq $Expected)
}

Write-Step "Plan: Qt $QtVersion (MinGW 64-bit) + MinGW 15.1.0 into $Root"
$total = [int64]0
foreach ($a in $Archives) {
    $a.Size = Get-RemoteSize $a.Url
    $a.Sha1 = Get-ExpectedSha1 $a.Url
    $a.File = Join-Path $Dl ($a.Url.Substring($a.Url.LastIndexOf('/') + 1))
    $total += $a.Size
    Write-Host ("  {0,-14} {1,7:N1} MB  sha1 {2}" -f $a.Name, ($a.Size / 1MB), $a.Sha1)
}
$sevenSize = Get-RemoteSize $SevenZrUrl
Write-Host ("  {0,-14} {1,7:N1} MB  {2}" -f '7zr.exe', ($sevenSize / 1MB), $SevenZrUrl)
Write-Host ("  total download: {0:N0} MB, about 1.2 GB on disk after unpacking" -f (($total + $sevenSize) / 1MB))

if ($DryRun) {
    Write-Host "`nDry run: nothing was downloaded." -ForegroundColor Yellow
    return
}

$free = (Get-PSDrive -Name ([IO.Path]::GetPathRoot($Root).Substring(0, 1))).Free
if ($free -lt 3GB) { throw ("Not enough free space on {0}: {1:N1} GB, need about 3 GB." -f [IO.Path]::GetPathRoot($Root), ($free / 1GB)) }

New-Item -ItemType Directory -Force -Path $Dl | Out-Null

Write-Step 'Downloading 7zr.exe (7-Zip console extractor)'
if (-not (Test-Path -LiteralPath $SevenZr) -or (Get-Item -LiteralPath $SevenZr).Length -ne $sevenSize) {
    & $Curl -L --fail --retry 3 --retry-delay 2 -sS -o $SevenZr $SevenZrUrl
    if ($LASTEXITCODE -ne 0) { throw "Download of 7zr.exe failed (curl exit code $LASTEXITCODE)" }
}
Write-Host ("  7zr.exe sha256 {0}" -f (Get-FileHash -LiteralPath $SevenZr -Algorithm SHA256).Hash.ToLower())

foreach ($a in $Archives) {
    Write-Step ("Downloading {0} ({1:N1} MB)" -f $a.Name, ($a.Size / 1MB))
    if (Test-Sha1 $a.File $a.Sha1) {
        Write-Host '  already downloaded, checksum OK'
    } else {
        & $Curl -L --fail --retry 3 --retry-delay 2 --progress-bar -o $a.File $a.Url
        if ($LASTEXITCODE -ne 0) { throw "Download of $($a.Name) failed (curl exit code $LASTEXITCODE)" }
        if (-not (Test-Sha1 $a.File $a.Sha1)) {
            Remove-Item -LiteralPath $a.File -Force
            throw "SHA-1 mismatch for $($a.Name): the file was removed, run the script again."
        }
        Write-Host '  checksum OK'
    }
}

foreach ($a in $Archives) {
    Write-Step "Unpacking $($a.Name) into $($a.Dest)"
    New-Item -ItemType Directory -Force -Path $a.Dest | Out-Null
    & $SevenZr x -y -bso0 -bsp0 "-o$($a.Dest)" $a.File
    if ($LASTEXITCODE -ne 0) { throw "7zr failed on $($a.Name) (exit code $LASTEXITCODE)" }
}

if (-not (Test-Path -LiteralPath (Join-Path $QtDir 'bin\qmake.exe'))) { throw "qmake.exe is missing in $QtDir\bin after unpacking." }
if (-not (Test-Path -LiteralPath (Join-Path $MingwDir 'bin\g++.exe'))) { throw "g++.exe is missing in $MingwDir\bin after unpacking." }

Write-Step 'Post-install fixes (what the Qt online installer does on its own)'
# 1. Tell qmake where its prefix is, so the tree works from any folder.
$qtConf = Join-Path $QtDir 'bin\qt.conf'
if (-not (Test-Path -LiteralPath $qtConf)) {
    Set-Content -LiteralPath $qtConf -Value "[Paths]`r`nPrefix=..`r`n" -Encoding ASCII -NoNewline
    Write-Host "  wrote $qtConf"
}
# 2. The repository binaries are edition-neutral; mark the tree as open source and
#    switch off the commercial licence checker that is not shipped here.
$qconfig = Join-Path $QtDir 'mkspecs\qconfig.pri'
if (Test-Path -LiteralPath $qconfig) {
    $lines = Get-Content -LiteralPath $qconfig
    $patched = $lines | ForEach-Object {
        if ($_ -match '^QT_EDITION\s*=') { 'QT_EDITION = OpenSource' }
        elseif ($_ -match '^QT_LICHECK\s*=') { 'QT_LICHECK =' }
        else { $_ }
    }
    if (Compare-Object $lines $patched) {
        Set-Content -LiteralPath $qconfig -Value $patched -Encoding ASCII
        Write-Host "  patched $qconfig"
    }
}

Write-Step 'Verifying'
$env:PATH = (Join-Path $QtDir 'bin') + ';' + (Join-Path $MingwDir 'bin') + ';' + $env:PATH
& (Join-Path $QtDir 'bin\qmake.exe') -v
if ($LASTEXITCODE -ne 0) { throw 'qmake does not start.' }
& (Join-Path $MingwDir 'bin\g++.exe') --version | Select-Object -First 1
if ($LASTEXITCODE -ne 0) { throw 'g++ does not start.' }

if (-not $KeepArchives) {
    Get-ChildItem -LiteralPath $Dl -Filter *.7z | Remove-Item -Force
}

Write-Host "`nDone." -ForegroundColor Green
Write-Host "  Qt:    $QtDir"
Write-Host "  MinGW: $MingwDir"
Write-Host '  Build the project with: powershell -NoProfile -ExecutionPolicy Bypass -File tools\build.ps1'
