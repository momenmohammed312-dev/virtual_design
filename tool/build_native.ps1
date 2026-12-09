#Requires -Version 5.1
<#
.SYNOPSIS
    Builds the PrepressCore native library and runs the ABI selftest.

.DESCRIPTION
    Locates CMake (PATH or the copy bundled with Visual Studio 2022+),
    configures native/prepress_core, builds the requested configuration,
    runs prepress_cli --selftest, and copies prepress_core.dll next to an
    existing Flutter Windows runner when one is present.

    This script never downloads dependencies and never touches the network.

.PARAMETER Config
    Build configuration: Debug, Release, RelWithDebInfo, or MinSizeRel.

.PARAMETER Clean
    Deletes native/prepress_core/build before configuring.

.PARAMETER SkipSelftest
    Build only; do not run prepress_cli --selftest.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File tool/build_native.ps1
#>
[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release', 'RelWithDebInfo', 'MinSizeRel')]
    [string]$Config = 'Release',

    [switch]$Clean,

    [switch]$SkipSelftest,

    [string]$VcpkgTriplet = 'x64-windows-static-md'
)

$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent $PSScriptRoot
$sourceDir = Join-Path $repoRoot 'native\prepress_core'
$buildDir = Join-Path $sourceDir 'build'

function Find-CMake {
    $command = Get-Command cmake -ErrorAction SilentlyContinue
    if ($command) {
        return $command.Source
    }

    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path $vswhere) {
        $installation = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -property installationPath
        if ($installation) {
            $candidate = Join-Path $installation 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
            if (Test-Path $candidate) {
                return $candidate
            }
        }
    }

    $fallbacks = @(
        'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe',
        'C:\Program Files\Microsoft Visual Studio\2022\Professional\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe',
        'C:\Program Files\Microsoft Visual Studio\2022\Enterprise\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
    )
    foreach ($candidate in $fallbacks) {
        if (Test-Path $candidate) {
            return $candidate
        }
    }

    throw 'CMake was not found. Install Visual Studio 2022+ with the C++ workload, or add cmake to PATH.'
}

function Find-VisualStudioGenerator {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) {
        return $null
    }

    $installation = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -property installationPath
    $version = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -property installationVersion
    if (-not $installation -or -not $version) {
        return $null
    }

    $major = [int]($version.Split('.')[0])
    $generator = switch ($major) {
        16 { 'Visual Studio 16 2019' }
        17 { 'Visual Studio 17 2022' }
        18 { 'Visual Studio 18 2026' }
        default { $null }
    }
    if (-not $generator) {
        return $null
    }

    return @{ Generator = $generator; Arch = 'x64' }
}

function Find-VcpkgRoot {
    if ($env:VCPKG_ROOT -and (Test-Path (Join-Path $env:VCPKG_ROOT 'vcpkg.exe'))) {
        return $env:VCPKG_ROOT
    }

    $local = Join-Path $repoRoot '.tooling\vcpkg'
    if (Test-Path (Join-Path $local 'vcpkg.exe')) {
        return $local
    }

    throw 'vcpkg was not found. Run tool/setup_vcpkg.ps1 first, or set VCPKG_ROOT.'
}

if ($Clean -and (Test-Path $buildDir)) {
    Write-Host "Removing $buildDir"
    Remove-Item -Recurse -Force $buildDir
}

$cmake = Find-CMake
Write-Host "CMake: $cmake"

$vcpkgRoot = $null
$manifest = Join-Path $sourceDir 'vcpkg.json'
if (Test-Path $manifest) {
    $vcpkgRoot = Find-VcpkgRoot
    Write-Host "vcpkg: $vcpkgRoot (triplet: $VcpkgTriplet)"
}

$cacheFile = Join-Path $buildDir 'CMakeCache.txt'
if ((Test-Path $cacheFile) -and $vcpkgRoot) {
    $cacheText = Get-Content $cacheFile -Raw
    if ($cacheText -notmatch 'VCPKG_TARGET_TRIPLET') {
        Write-Host 'Existing build directory predates vcpkg; reconfiguring from scratch.'
        Remove-Item -Recurse -Force $buildDir
    }
}

if (-not (Test-Path $cacheFile)) {
    $configureArgs = @('-S', $sourceDir, '-B', $buildDir)
    if ($vcpkgRoot) {
        $toolchain = Join-Path $vcpkgRoot 'scripts\buildsystems\vcpkg.cmake'
        $configureArgs += "-DCMAKE_TOOLCHAIN_FILE=$toolchain"
        $configureArgs += "-DVCPKG_TARGET_TRIPLET=$VcpkgTriplet"
        Write-Host 'vcpkg manifest mode will install native dependencies on first configure.'
    }

    $vs = Find-VisualStudioGenerator
    if ($vs) {
        $configureArgs += @('-G', $vs.Generator, '-A', $vs.Arch)
    }

    & $cmake @configureArgs
    if ($LASTEXITCODE -ne 0) {
        throw "CMake configure failed with exit code $LASTEXITCODE"
    }
}

& $cmake --build $buildDir --config $Config --parallel
if ($LASTEXITCODE -ne 0) {
    throw "CMake build failed with exit code $LASTEXITCODE"
}

$cliCandidates = @(
    (Join-Path $buildDir "bin\$Config\prepress_cli.exe"),
    (Join-Path $buildDir 'bin\prepress_cli.exe')
)
$dllCandidates = @(
    (Join-Path $buildDir "bin\$Config\prepress_core.dll"),
    (Join-Path $buildDir 'bin\prepress_core.dll')
)

$cli = $cliCandidates | Where-Object { Test-Path $_ } | Select-Object -First 1
$dll = $dllCandidates | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $cli -or -not $dll) {
    throw "Build finished but the expected outputs were not found. Looked for:`n  $($cliCandidates -join "`n  ")`n  $($dllCandidates -join "`n  ")"
}

Write-Host "Library: $dll"
Write-Host "CLI:     $cli"

if (-not $SkipSelftest) {
    & $cli --selftest
    if ($LASTEXITCODE -ne 0) {
        throw "prepress_cli --selftest failed with exit code $LASTEXITCODE"
    }

    # Internal module tests link the static modules and never cross the C ABI.
    # Run whichever module test executables the build produced.
    $moduleTestNames = @('prepress_color_tests', 'prepress_separation_tests', 'prepress_optimizer_tests', 'prepress_mask_tests', 'prepress_raster_tests', 'prepress_print_tests', 'prepress_pdf_tests')
    foreach ($testName in $moduleTestNames) {
        $testCandidates = @(
            (Join-Path $buildDir "bin\$Config\$testName.exe"),
            (Join-Path $buildDir "bin\$testName.exe")
        )
        $moduleTest = $testCandidates | Where-Object { Test-Path $_ } | Select-Object -First 1
        if ($moduleTest) {
            & $moduleTest
            if ($LASTEXITCODE -ne 0) {
                throw "$testName failed with exit code $LASTEXITCODE"
            }
        }
    }
}

# The Flutter runner directory only exists after a Windows build. Copy the
# DLL when present so `flutter run -d windows` loads the fresh core.
$runnerDir = Join-Path $repoRoot "build\windows\x64\runner\$Config"
if (Test-Path $runnerDir) {
    Copy-Item -Force $dll $runnerDir
    Write-Host "Copied DLL -> $runnerDir"
} else {
    Write-Host "Flutter runner directory not found; skipped DLL copy (run 'flutter build windows' first)."
}

Write-Host 'Native build complete.'
