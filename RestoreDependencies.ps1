[CmdletBinding()]
param([string]$DependenciesRoot=(Join-Path $PSScriptRoot '.deps'))
$ErrorActionPreference='Stop'
$lock=Get-Content (Join-Path $PSScriptRoot 'dependencies.lock.json') -Raw|ConvertFrom-Json
New-Item -ItemType Directory -Path $DependenciesRoot -Force|Out-Null
foreach($dep in @(@{name='F4SEMenuFramework';url=$lock.commonLibF4Repository;commit=$lock.commonLibF4Commit},@{name='vcpkg';url=$lock.vcpkgRepository;commit=$lock.vcpkgCommit})){
 $path=Join-Path $DependenciesRoot $dep.name
 if(!(Test-Path $path)){& git init $path;if($LASTEXITCODE){throw 'git init failed'};& git -C $path remote add origin $dep.url;& git -C $path fetch --depth 1 origin $dep.commit;if($LASTEXITCODE){throw 'Pinned fetch failed'};& git -C $path checkout --detach FETCH_HEAD;if($LASTEXITCODE){throw 'Pinned checkout failed'}}
 $head=& git -C $path rev-parse HEAD
 if($head -ne $dep.commit){throw "Dependency revision differs: $path. Preserve local changes before selecting another dependency root."}
 & git -C $path submodule update --init --recursive
 if($LASTEXITCODE){throw 'Submodule restore failed'}
}
$vcpkg=Join-Path $DependenciesRoot 'vcpkg\vcpkg.exe'
if(!(Test-Path $vcpkg)){& (Join-Path $DependenciesRoot 'vcpkg\bootstrap-vcpkg.bat') -disableMetrics;if($LASTEXITCODE){throw 'vcpkg bootstrap failed'}}
Write-Output 'Pinned dependencies restored. Use CMake 4.5.1 or the workspace bundled CMake.'
