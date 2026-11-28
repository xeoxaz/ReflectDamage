[CmdletBinding()]
param([Parameter(Mandatory)][string]$ModDirectory)
$ErrorActionPreference='Stop'
if(Get-Process Fallout4 -ErrorAction SilentlyContinue){throw 'Exit Fallout 4 before replacing a plugin DLL.'}
$mod=[IO.Path]::GetFullPath($ModDirectory)
if(!(Test-Path -LiteralPath $mod -PathType Container)){throw 'The selected MO2 mod directory must already exist.'}
$plugins=Join-Path $mod 'F4SE\Plugins'
New-Item -ItemType Directory -Path $plugins -Force|Out-Null
$binary=Join-Path $PSScriptRoot 'build\RelWithDebInfo\ReflectDamage.dll'
if(!(Test-Path -LiteralPath $binary)){throw 'Build the plugin before deploying.'}
Copy-Item -LiteralPath $binary -Destination $plugins -Force
$config=Join-Path $PSScriptRoot 'config'
if(Test-Path $config){foreach($file in Get-ChildItem $config -File){$destination=Join-Path $plugins $file.Name;if(!(Test-Path -LiteralPath $destination)){Copy-Item -LiteralPath $file.FullName -Destination $destination}}}
Write-Output 'Production plugin deployed. Existing configuration files were preserved.'
