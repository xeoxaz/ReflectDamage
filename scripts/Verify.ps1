[CmdletBinding()]
param([datetime]$Since = (Get-Date).AddMinutes(-15), [switch]$SaveEvidence)
$ErrorActionPreference = 'Stop'
$project = Split-Path $PSScriptRoot -Parent
$workspace = Split-Path (Split-Path $project -Parent) -Parent
$logs = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games\Fallout4\F4SE'
$loaderLog = Join-Path $logs 'f4se.log'
$pluginLog = Join-Path $logs 'ReflectDamage.log'
foreach ($file in @($loaderLog, $pluginLog)) {
    if (!(Test-Path -LiteralPath $file)) { throw "Runtime log missing: $file" }
    if ((Get-Item -LiteralPath $file).LastWriteTime -lt $Since) { throw "Runtime log is stale: $file" }
}
$loaderText = Get-Content -LiteralPath $loaderLog -Raw
$pluginText = Get-Content -LiteralPath $pluginLog -Raw
if ($loaderText -match '(?im)checking plugin (ReflectDamageTests|ProtectionTests|TerminalCaptureTest|LiveFPSBench|GPUSceneBench|LoadingBench)\.dll') {
    throw 'Temporary engine test plugin is still installed. Remove it before production verification.'
}
if ($loaderText -notmatch '(?im)plugin .*ReflectDamage\.dll.*loaded correctly') {
    throw 'F4SE did not report successful ReflectDamage loading.'
}
foreach ($marker in @('LOAD_OK:', 'ADDRESS_LIBRARY_OK:', 'LISTENER_OK:', 'GAME_DATA_READY:', 'HOOK_OK:', 'PROTECTION_OK:', 'POWER_ARMOR_OK:')) {
    if (!$pluginText.Contains($marker)) { throw "Plugin marker missing: $marker" }
}
if ($pluginText -match 'HOOK_REJECTED|SHIELD_INACTIVE') { throw 'The damage shield is inactive.' }
$buildDll = Join-Path $workspace 'work\build-2026\RelWithDebInfo\ReflectDamage.dll'
$modDll = 'G:\Modding\MO2\mods\ReflectDamage - Development\F4SE\Plugins\ReflectDamage.dll'
if ((Get-FileHash $buildDll).Hash -ne (Get-FileHash $modDll).Hash) { throw 'Build and deployment hashes differ.' }
if ($SaveEvidence) {
    $evidence = Join-Path $project ('verification\' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
    New-Item -ItemType Directory -Force $evidence | Out-Null
    Copy-Item -LiteralPath $loaderLog, $pluginLog -Destination $evidence
    Get-FileHash -LiteralPath $buildDll, $modDll | Format-List | Out-File "$evidence\hashes.txt"
    Write-Host "Evidence saved to $evidence"
}
Write-Host 'PASS: F4SE loaded ReflectDamage; the verified damage hook is active; deployed DLL matches build. This check does not replace behavioral engine tests.'
