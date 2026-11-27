<#
.SYNOPSIS
  Builds the MSI installer of Zebra for Windows x64: build\msi\ZebraTray-<version>-x64.msi

.DESCRIPTION
  Takes the program from dist\ZebraTray (built by tools\build.ps1 -Deploy, which runs
  first unless -SkipBuild is given) and packs it with WiX Toolset 3.14
  (tools\setup-wix.ps1 puts it into C:\Qt\Tools\wix314). The version comes from
  kVersion in settingsui.cpp. See installer\zebra.wxs for what the installer does.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File tools\build-msi.ps1
#>
[CmdletBinding()]
param(
    [switch]$SkipBuild,
    [string]$WixDir = 'C:\Qt\Tools\wix314'
)

$ErrorActionPreference = 'Stop'

$Project = Split-Path -Parent $PSScriptRoot
$Dist    = Join-Path $Project 'dist\ZebraTray'
$Out     = Join-Path $Project 'build\msi'
foreach ($tool in 'heat.exe', 'candle.exe', 'light.exe') {
    if (-not (Test-Path -LiteralPath (Join-Path $WixDir $tool))) { throw "$tool not found in $WixDir. Run tools\setup-wix.ps1 first." }
}

$Version = (Select-String -LiteralPath (Join-Path $Project 'settingsui.cpp') -Pattern 'kVersion\[\] = "([0-9.]+)"').Matches[0].Groups[1].Value
if (-not $Version) { throw 'kVersion not found in settingsui.cpp' }

if (-not $SkipBuild) {
    & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'build.ps1') -Deploy
    if ($LASTEXITCODE -ne 0) { throw 'tools\build.ps1 -Deploy failed' }
}
if (-not (Test-Path -LiteralPath (Join-Path $Dist 'zebra.exe'))) { throw "No program in $Dist. Run tools\build.ps1 -Deploy first." }

if (Test-Path -LiteralPath $Out) { Remove-Item -LiteralPath $Out -Recurse -Force }
New-Item -ItemType Directory -Force -Path $Out | Out-Null

# The license page of the installer wants RTF: the GPL text as it is, in a fixed font.
$rtf = Join-Path $Out 'license.rtf'
$lines = Get-Content -LiteralPath (Join-Path $Project 'LICENSE') -Encoding UTF8 | ForEach-Object {
    ($_ -replace '\\', '\\' -replace '\{', '\{' -replace '\}', '\}') + '\par'
}
$body = "{\rtf1\ansi\ansicpg1252\deff0{\fonttbl{\f0\fmodern Consolas;}}\f0\fs16`r`n" + ($lines -join "`r`n") + "`r`n}"
[IO.File]::WriteAllText($rtf, $body, [Text.Encoding]::ASCII)

function Invoke-Wix([string]$Tool, [string[]]$Arguments) {
    & (Join-Path $WixDir $Tool) @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Tool failed ($LASTEXITCODE)" }
}

Write-Host "==> harvesting $Dist" -ForegroundColor Cyan
Invoke-Wix 'heat.exe' @('dir', $Dist, '-nologo', '-cg', 'AppFiles', '-dr', 'INSTALLFOLDER', '-srd', '-ag',
    '-sfrag', '-sreg', '-scom', '-var', 'var.SourceDir', '-out', (Join-Path $Out 'files.wxs'))

Write-Host "==> compiling" -ForegroundColor Cyan
# -sw1077: WixShellExecTarget holds "[INSTALLFOLDER]zebra.exe" on purpose (see zebra.wxs).
Invoke-Wix 'candle.exe' @('-nologo', '-arch', 'x64', '-sw1077', '-ext', 'WixUIExtension', '-ext', 'WixUtilExtension',
    "-dVersion=$Version", "-dSourceDir=$Dist", "-dProjectDir=$Project", "-dLicenseRtf=$rtf",
    '-out', "$Out\", (Join-Path $Project 'installer\zebra.wxs'), (Join-Path $Out 'files.wxs'))

$msi = Join-Path $Out "ZebraTray-$Version-x64.msi"
Write-Host "==> linking $msi" -ForegroundColor Cyan
Invoke-Wix 'light.exe' @('-nologo', '-ext', 'WixUIExtension', '-ext', 'WixUtilExtension', '-cultures:ru-ru',
    '-spdb', '-out', $msi, (Join-Path $Out 'zebra.wixobj'), (Join-Path $Out 'files.wixobj'))

$hash = (Get-FileHash -LiteralPath $msi -Algorithm SHA256).Hash
Write-Host "`nBuilt: $msi ($([math]::Round((Get-Item -LiteralPath $msi).Length / 1MB, 1)) MB)" -ForegroundColor Green
Write-Host "SHA-256: $hash"
