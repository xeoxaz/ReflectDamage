[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
$project = Split-Path $PSScriptRoot -Parent
$workspace = Split-Path (Split-Path $project -Parent) -Parent
$work = Join-Path $workspace 'work'
$lock = Get-Content "$project\dependencies.lock.json" -Raw | ConvertFrom-Json
New-Item -ItemType Directory -Force $work | Out-Null
foreach ($dependency in @(
    @{Name='F4SEMenuFramework'; Url=$lock.commonLibF4Repository; Commit=$lock.commonLibF4Commit},
    @{Name='vcpkg'; Url=$lock.vcpkgRepository; Commit=$lock.vcpkgCommit}
)) {
    $path = Join-Path $work $dependency.Name
    if (!(Test-Path -LiteralPath $path)) {
        & git clone $dependency.Url $path
        if ($LASTEXITCODE) { throw "Clone failed: $($dependency.Name)" }
    }
    $head = & git -C $path rev-parse HEAD
    if ($head -ne $dependency.Commit) {
        if (& git -C $path status --porcelain) { throw "Preserve local changes in $path before restoring dependencies." }
        & git -C $path fetch origin $dependency.Commit
        if ($LASTEXITCODE) { throw "Fetch failed: $($dependency.Name)" }
        & git -C $path checkout --detach $dependency.Commit
        if ($LASTEXITCODE) { throw "Checkout failed: $($dependency.Name)" }
    }
}
if (!(Test-Path "$work\vcpkg\vcpkg.exe")) {
    & "$work\vcpkg\bootstrap-vcpkg.bat" -disableMetrics
    if ($LASTEXITCODE) { throw 'vcpkg bootstrap failed.' }
}
$cmakeDirectory = Join-Path $work "tools\cmake-$($lock.cmake)-windows-x86_64"
if (!(Test-Path "$cmakeDirectory\bin\cmake.exe")) {
    $name = "cmake-$($lock.cmake)-windows-x86_64.zip"
    $release = "https://github.com/Kitware/CMake/releases/download/v$($lock.cmake)"
    $archive = Join-Path $work $name
    Invoke-WebRequest "$release/$name" -OutFile $archive
    $response = Invoke-WebRequest "$release/cmake-$($lock.cmake)-SHA-256.txt"
    $checksums = if ($response.Content -is [byte[]]) {
        [Text.Encoding]::UTF8.GetString($response.Content)
    } else { [string]$response.Content }
    $checksumLine = $checksums -split "`n" | Where-Object { $_ -match ([regex]::Escape($name) + '\s*$') }
    if (!$checksumLine) { throw 'CMake archive not found in official checksums.' }
    $expected = ($checksumLine.Trim() -split '\s+')[0]
    if (!$expected -or (Get-FileHash $archive).Hash -ne $expected) { throw 'CMake archive checksum mismatch.' }
    Expand-Archive $archive -DestinationPath "$work\tools" -Force
}
Write-Host 'Pinned CommonLibF4, vcpkg and CMake dependencies are ready.'
