[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
if (Get-Process Fallout4 -ErrorAction SilentlyContinue) { throw 'Fallout 4 is already running.' }
$game = 'G:\SteamLibrary\steamapps\common\Fallout 4'
$version = (Get-Item -LiteralPath "$game\Fallout4.exe").VersionInfo.FileVersion
if ($version -ne '1.11.240.0') { throw "Runtime changed to $version. Recheck compatibility before launch." }
Start-Process 'G:\Modding\MO2\ModOrganizer.exe' -WorkingDirectory 'G:\Modding\MO2' -ArgumentList '-p','Development','F4SE' -WindowStyle Hidden
