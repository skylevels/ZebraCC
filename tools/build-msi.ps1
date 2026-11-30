<#
.SYNOPSIS
  Builds the MSI installer of Zebra for Windows x64: build\msi\ZebraTray-<version>-x64.msi

.DESCRIPTION
  Takes the program from dist\ZebraTray (built by tools\build.ps1 -Deploy, which runs
  first unless -SkipBuild is given) and packs it with WiX Toolset 3.14
  (tools\setup-wix.ps1 puts it into C:\Qt\Tools\wix314). The version comes from
  version.h. See installer\zebra.wxs for what the installer does.

  One package, two languages: it is linked in English and in Russian from the same
  objects (same ProductCode), torch turns the difference into a language transform, and
  the transform goes into the English package as the substorage "1049", listed in the
  package's languages. On a Russian system Windows Installer applies it by itself
  ("Looking for storage transform: 1049" in its log). It must not be named again in
  TRANSFORMS: the second opening of the same substorage fails (error 2203) and the
  installation stops with 1624.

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
foreach ($tool in 'heat.exe', 'candle.exe', 'light.exe', 'torch.exe', 'Microsoft.Deployment.WindowsInstaller.dll') {
    if (-not (Test-Path -LiteralPath (Join-Path $WixDir $tool))) { throw "$tool not found in $WixDir. Run tools\setup-wix.ps1 first." }
}

$Version = (Select-String -LiteralPath (Join-Path $Project 'version.h') -Pattern '#define ZEBRA_VERSION "([0-9.]+)"').Matches[0].Groups[1].Value
if (-not $Version) { throw 'ZEBRA_VERSION not found in version.h' }

if (-not $SkipBuild) {
    & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'build.ps1') -Deploy
    if ($LASTEXITCODE -ne 0) { throw 'tools\build.ps1 -Deploy failed' }
}
if (-not (Test-Path -LiteralPath (Join-Path $Dist 'zebra.exe'))) { throw "No program in $Dist. Run tools\build.ps1 -Deploy first." }
$exeVersion = (Get-Item -LiteralPath (Join-Path $Dist 'zebra.exe')).VersionInfo.ProductVersion
if ($exeVersion -ne $Version) { throw "dist\ZebraTray\zebra.exe is version '$exeVersion', version.h says $Version. Rebuild it." }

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

# A new product for every build; both languages must share it, or the transform would
# turn one product into another.
$ProductCode = [guid]::NewGuid().ToString('B').ToUpperInvariant()

Write-Host "==> harvesting $Dist" -ForegroundColor Cyan
Invoke-Wix 'heat.exe' @('dir', $Dist, '-nologo', '-cg', 'AppFiles', '-dr', 'INSTALLFOLDER', '-srd', '-ag',
    '-sfrag', '-sreg', '-scom', '-var', 'var.SourceDir', '-out', (Join-Path $Out 'files.wxs'))

Write-Host "==> compiling" -ForegroundColor Cyan
# -sw1077: WixShellExecTarget holds "[INSTALLFOLDER]zebra.exe" on purpose (see zebra.wxs).
Invoke-Wix 'candle.exe' @('-nologo', '-arch', 'x64', '-sw1077', '-ext', 'WixUIExtension', '-ext', 'WixUtilExtension',
    "-dVersion=$Version", "-dProductCode=$ProductCode", "-dSourceDir=$Dist", "-dProjectDir=$Project", "-dLicenseRtf=$rtf",
    '-out', "$Out\", (Join-Path $Project 'installer\zebra.wxs'), (Join-Path $Out 'files.wxs'))

$cabs = Join-Path $Out 'cabs'
$linked = @{}
foreach ($culture in 'en-us', 'ru-ru') {
    $msi = Join-Path $Out "$culture\ZebraTray.msi"
    Write-Host "==> linking $culture" -ForegroundColor Cyan
    # The second link reuses the cabinet of the first: the same files.
    $reuse = if ($linked.Count) { @('-reusecab') } else { @() }
    # -sice:ICE61: the package replaces other builds of its own version on purpose (zebra.wxs).
    Invoke-Wix 'light.exe' (@('-nologo', '-ext', 'WixUIExtension', '-ext', 'WixUtilExtension', "-cultures:$culture",
        '-loc', (Join-Path $Project "installer\zebra.$culture.wxl"), '-spdb', '-sice:ICE61', '-cc', $cabs) + $reuse +
        @('-out', $msi, (Join-Path $Out 'zebra.wixobj'), (Join-Path $Out 'files.wixobj')))
    $linked[$culture] = $msi
}

Write-Host "==> Russian as a language transform" -ForegroundColor Cyan
$mst = Join-Path $Out '1049.mst'
# "language": the transform checks only the ProductCode and ignores rows and code pages
# that are already as it wants them. That does not make a second application possible:
# the same substorage cannot be opened twice (see the description at the top).
Invoke-Wix 'torch.exe' @('-nologo', '-t', 'language', $linked['en-us'], $linked['ru-ru'], '-out', $mst)

$final = Join-Path $Out "ZebraTray-$Version-x64.msi"
Copy-Item -LiteralPath $linked['en-us'] -Destination $final
Add-Type -Path (Join-Path $WixDir 'Microsoft.Deployment.WindowsInstaller.dll')
$db = New-Object Microsoft.Deployment.WindowsInstaller.Database($final, [Microsoft.Deployment.WindowsInstaller.DatabaseOpenMode]::Transact)
try {
    $record = New-Object Microsoft.Deployment.WindowsInstaller.Record(2)
    $record.SetString(1, '1049')
    $record.SetStream(2, $mst)
    $db.Execute('INSERT INTO `_Storages` (`Name`, `Data`) VALUES (?, ?)', $record)
    $record.Close()
    # The languages of the package: the transform is applied only to one listed here.
    # (Every read of SummaryInfo opens it anew: keep the one that is changed.)
    $summary = $db.SummaryInfo
    $summary.Template = 'x64;1033,1049'
    $summary.Persist()
    $summary.Close()
    $db.Commit()
} finally {
    $db.Dispose()
}

# Check: the Russian names come out of the package itself, through its own transform.
$embedded = Join-Path $Out 'embedded-1049.mst'
$db = New-Object Microsoft.Deployment.WindowsInstaller.Database($final, [Microsoft.Deployment.WindowsInstaller.DatabaseOpenMode]::ReadOnly)
try {
    $summary = $db.SummaryInfo
    $template = $summary.Template
    $summary.Close()
    $english = $db.ExecuteScalar('SELECT `Value` FROM `Property` WHERE `Property` = ''ProductName''')
    $storages = @($db.ExecuteStringQuery('SELECT `Name` FROM `_Storages`'))
    $view = $db.OpenView('SELECT `Name`, `Data` FROM `_Storages` WHERE `Name` = ''1049''')
    $view.Execute()
    $row = $view.Fetch()
    $row.GetStream(2, $embedded)
    $row.Close(); $view.Close()
} finally {
    $db.Dispose()
}
$check = Join-Path $Out 'check.msi'
Copy-Item -LiteralPath $final -Destination $check
$db = New-Object Microsoft.Deployment.WindowsInstaller.Database($check, [Microsoft.Deployment.WindowsInstaller.DatabaseOpenMode]::Transact)
try {
    $db.ApplyTransform($embedded)
    $russian = $db.ExecuteScalar('SELECT `Value` FROM `Property` WHERE `Property` = ''ProductName''')
    $language = $db.ExecuteScalar('SELECT `Value` FROM `Property` WHERE `Property` = ''ProductLanguage''')
} finally {
    $db.Dispose()
}
Remove-Item -LiteralPath $check, $embedded -Force
Write-Host "template $template, storages: $($storages -join ', '); ProductName '$english', with :1049 '$russian' (language $language)"
$zebraRu = -join [char[]](0x0417, 0x0435, 0x0431, 0x0440, 0x0430)   # the Russian name, kept out of this file's text
if ($template -ne 'x64;1033,1049' -or $storages -notcontains '1049' -or $english -ne 'Zebra' -or $russian -ne $zebraRu -or $language -ne '1049') {
    throw 'The two-language package did not come out right.'
}

$hash = (Get-FileHash -LiteralPath $final -Algorithm SHA256).Hash
Write-Host "`nBuilt: $final ($([math]::Round((Get-Item -LiteralPath $final).Length / 1MB, 1)) MB), ProductCode $ProductCode" -ForegroundColor Green
Write-Host "SHA-256: $hash"
