ReflectDamage 0.3.1

Incoming damage reflection, limb protection and power armor protection.
Windows x64 only. Fallout 4 1.11.240.0, F4SE 0.7.9, Address Library.
Binary identity: ReflectDamage.dll. Existing MO2 names and plugin versions are preserved.

Independent build
This repository builds without any sibling mod source or CMake project.
Use standalone Visual Studio 2026 Build Tools, CMake 4.5.1, and the pinned
CommonLibF4/vcpkg revisions in dependencies.lock.json. A local CommonLib CMake
adapter is included; no generated shim in an external checkout is required.

From this repository:
.\Build.ps1
.\Build.ps1 -DependenciesRoot <directory> -Tests -NativeTests -RunTests

On a separate checkout, restore source dependencies first:
.\RestoreDependencies.ps1
.\Build.ps1 -DependenciesRoot .\.deps
Install CMake 4.5.1 on PATH or put the bundled CMake under
<DependenciesRoot>\tools\cmake-4.5.1-windows-x86_64\bin.
CMake presets use the FALLOUT4_DEPS environment variable instead of fixed paths.

Tests
-Tests builds offline tests; -RunTests runs CTest. -NativeTests compiles
optional game test DLLs. Neither option launches Fallout 4 or installs tests.
Only production DLLs are included by CMake install and Deploy.ps1.
Legacy game-test sequences, where retained, are disabled by default.
Test fault records use a mod-specific folder under the Windows temp directory.

Deployment
Close Fallout 4 and run:
.\Deploy.ps1 -ModDirectory '<existing MO2 mod directory>'
Only ReflectDamage.dll is replaced. Default INI files are copied only if missing.
Build artifacts are in build\RelWithDebInfo. Never deploy test DLLs for play.
For repeatable packaging: cmake --install build --config RelWithDebInfo --prefix stage

Repository content
Source, tests, default configuration, build files and licenses are tracked.
Build outputs, downloaded dependencies, packages, game saves and large raw
verification data are ignored. Existing evidence remains locally available
under verification. Old aggregate-build scripts are preserved under ignored
archive/legacy-scripts; they are retired and are not supported entry points.
