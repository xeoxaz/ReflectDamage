[CmdletBinding()]
param([switch]$Deploy)
$ErrorActionPreference = 'Stop'
$project = Split-Path $PSScriptRoot -Parent
$workspace = Split-Path (Split-Path $project -Parent) -Parent
$cmake = Join-Path $workspace 'work\tools\cmake-4.5.1-windows-x86_64\bin\cmake.exe'
if (!(Test-Path -LiteralPath $cmake)) { throw "CMake is missing: $cmake" }
Push-Location $project
try {
    & $cmake --preset windows
    if ($LASTEXITCODE) { throw 'CMake configuration failed.' }
    & $cmake --build --preset windows
    if ($LASTEXITCODE) { throw 'Plugin build failed.' }
    if ($Deploy) { & "$PSScriptRoot\Deploy.ps1" }
} finally { Pop-Location }
