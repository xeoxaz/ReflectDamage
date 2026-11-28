[CmdletBinding()]
param([string]$ModPath = 'G:\Modding\MO2\mods\ReflectDamage - Development')
$ErrorActionPreference = 'Stop'
if (Get-Process Fallout4 -ErrorAction SilentlyContinue) {
    throw 'Exit Fallout 4 before replacing its plugin DLL.'
}
$project = Split-Path $PSScriptRoot -Parent
$workspace = Split-Path (Split-Path $project -Parent) -Parent
$build = Join-Path $workspace 'work\build-2026\RelWithDebInfo'
$destination = Join-Path $ModPath 'F4SE\Plugins'
if (!(Test-Path -LiteralPath "$build\ReflectDamage.dll")) { throw 'Build the plugin first.' }
New-Item -ItemType Directory -Force $destination | Out-Null
Copy-Item -LiteralPath "$build\ReflectDamage.dll", "$build\ReflectDamage.pdb" -Destination $destination -Force
if ((Get-FileHash "$build\ReflectDamage.dll").Hash -ne
    (Get-FileHash "$destination\ReflectDamage.dll").Hash) { throw 'Deployment hash mismatch.' }
Write-Host "Deployed and hash-verified: $destination\ReflectDamage.dll"
