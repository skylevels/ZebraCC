<#
.SYNOPSIS
  Puts WiX Toolset 3.14.1 (the MSI compiler) into C:\Qt\Tools\wix314 for tools\build-msi.ps1.

.DESCRIPTION
  Downloads the official binaries archive from the WiX release on GitHub (41 MB) and
  unpacks it. Nothing is installed into the system. The files in this archive carry no
  Authenticode signature, so the archive is checked against its SHA-256 instead
  (recorded on 27.11.2026 from two downloads that matched).
  WiX 3.14 runs on the .NET Framework 4.x that comes with Windows 10 and 11.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File tools\setup-wix.ps1
#>
[CmdletBinding()]
param(
    [string]$Target = 'C:\Qt\Tools\wix314'
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'   # Invoke-WebRequest is slow with the progress bar

$Url    = 'https://github.com/wixtoolset/wix3/releases/download/wix3141rtm/wix314-binaries.zip'
$Sha256 = '6AC824E1642D6F7277D0ED7EA09411A508F6116BA6FAE0AA5F2C7DAA2FF43D31'

if (Test-Path -LiteralPath (Join-Path $Target 'light.exe')) {
    Write-Host "WiX is already in $Target"
    return
}

$zip = Join-Path ([IO.Path]::GetTempPath()) 'wix314-binaries.zip'
Write-Host "==> downloading $Url" -ForegroundColor Cyan
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
Invoke-WebRequest -Uri $Url -OutFile $zip -UseBasicParsing
$got = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash
if ($got -ne $Sha256) {
    Remove-Item -LiteralPath $zip -Force
    throw "The download does not match the expected SHA-256 ($got)"
}

Write-Host "==> unpacking into $Target" -ForegroundColor Cyan
New-Item -ItemType Directory -Force -Path $Target | Out-Null
Expand-Archive -LiteralPath $zip -DestinationPath $Target -Force
Remove-Item -LiteralPath $zip -Force
Write-Host "WiX 3.14.1 is ready in $Target" -ForegroundColor Green
