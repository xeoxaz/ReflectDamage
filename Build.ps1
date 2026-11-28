[CmdletBinding()]
param([string]$DependenciesRoot=$env:FALLOUT4_DEPS,[switch]$Tests,[switch]$NativeTests,[switch]$RunTests,[string[]]$Target=@(),[int]$Jobs=3)
$ErrorActionPreference='Stop'
if(!$DependenciesRoot){$candidate=Join-Path (Split-Path $PSScriptRoot -Parent) 'work';if(Test-Path "$candidate\F4SEMenuFramework"){$DependenciesRoot=$candidate}else{$DependenciesRoot=Join-Path $PSScriptRoot '.deps'}}
$DependenciesRoot=[IO.Path]::GetFullPath($DependenciesRoot)
$cmake=Join-Path $DependenciesRoot 'tools\cmake-4.5.1-windows-x86_64\bin\cmake.exe'
if(!(Test-Path $cmake)){$cmake=(Get-Command cmake -ErrorAction Stop).Source}
$toolchain=Join-Path $DependenciesRoot 'vcpkg\scripts\buildsystems\vcpkg.cmake'
$commonlib=Join-Path $DependenciesRoot 'F4SEMenuFramework\extern\commonlibf4'
if(!(Test-Path $toolchain) -or !(Test-Path "$commonlib\include\F4SE\F4SE.h")){throw 'Restore dependencies first with RestoreDependencies.ps1.'}
$build=Join-Path $PSScriptRoot 'build'
$testValue=if($Tests -or $RunTests){'ON'}else{'OFF'}
$nativeValue=if($NativeTests){'ON'}else{'OFF'}
& $cmake -S $PSScriptRoot -B $build -G 'Visual Studio 18 2026' -A x64 "-DCMAKE_TOOLCHAIN_FILE=$toolchain" '-DVCPKG_TARGET_TRIPLET=x64-windows-static-md' "-DVCPKG_INSTALLED_DIR=$DependenciesRoot\vcpkg_installed" "-DCOMMONLIBF4_ROOT=$commonlib" "-DBUILD_TESTING=$testValue" "-DBUILD_NATIVE_TESTS=$nativeValue"
if($LASTEXITCODE){throw 'CMake configuration failed'}
$argsBuild=@('--build',$build,'--config','RelWithDebInfo','--parallel',"$Jobs")
if($Target.Count){$argsBuild+=@('--target')+$Target}
& $cmake @argsBuild
if($LASTEXITCODE){throw 'Build failed'}
if($RunTests){$ctest=Join-Path (Split-Path $cmake -Parent) 'ctest.exe';& $ctest --test-dir $build -C RelWithDebInfo --output-on-failure;if($LASTEXITCODE){throw 'Offline tests failed'}}
