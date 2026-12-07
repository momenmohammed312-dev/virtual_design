#Requires -Version 5.1
<#
.SYNOPSIS
    Provisions vcpkg for the PrepressCore native dependencies.

.DESCRIPTION
    Clones a pinned vcpkg release, bootstraps vcpkg.exe, and exposes it at
    .tooling/vcpkg (a junction when the clone lives elsewhere).

    The manifest at native/prepress_core/vcpkg.json pins the same baseline.
    No administrator rights are required.

.PARAMETER Root
    Where to clone vcpkg. Defaults to .tooling/vcpkg inside the repository.
    Pass a path on another drive (for example E:\temp\opencode\vcpkg) when the
    repository drive is low on space; a junction keeps the repo-relative path.

.PARAMETER Tag
    vcpkg release tag. Must match the builtin-baseline in vcpkg.json.

.PARAMETER Force
    Re-clone even when vcpkg.exe already exists.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File tool/setup_vcpkg.ps1
#>
[CmdletBinding()]
param(
    [string]$Root = '',

    [string]$Tag = '2026.10.16',

    [switch]$Force
)

$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent $PSScriptRoot
$linkDir = Join-Path $repoRoot '.tooling\vcpkg'
if (-not $Root) {
    $Root = $linkDir
}

function Test-Vcpkg {
    param([string]$Path)
    return (Test-Path (Join-Path $Path 'vcpkg.exe'))
}

if ((Test-Vcpkg -Path $Root) -and -not $Force) {
    Write-Host "vcpkg already provisioned: $Root"
} else {
    if ($Force -and (Test-Path $Root)) {
        Remove-Item -Recurse -Force $Root
    }
    $parent = Split-Path -Parent $Root
    if ($parent) {
        New-Item -ItemType Directory -Force $parent | Out-Null
    }

    Write-Host "Cloning vcpkg $Tag -> $Root"
    git clone --depth 1 --branch $Tag https://github.com/microsoft/vcpkg.git $Root
    if ($LASTEXITCODE -ne 0) {
        throw "git clone failed with exit code $LASTEXITCODE"
    }

    & (Join-Path $Root 'bootstrap-vcpkg.bat') -disableMetrics
    if ($LASTEXITCODE -ne 0) {
        throw "vcpkg bootstrap failed with exit code $LASTEXITCODE"
    }
}

# Keep .tooling/vcpkg as the stable path used by tool/build_native.ps1.
$rootFull = [System.IO.Path]::GetFullPath($Root)
$linkFull = [System.IO.Path]::GetFullPath($linkDir)
if ($rootFull -ne $linkFull) {
    if (Test-Path $linkDir) {
        $item = Get-Item $linkDir -Force
        if ($item.LinkType -eq 'Junction') {
            Remove-Item $linkDir -Force
        } else {
            throw "$linkDir exists and is not a junction. Remove it manually."
        }
    }
    New-Item -ItemType Junction -Path $linkDir -Target $Root | Out-Null
}

$version = & (Join-Path $Root 'vcpkg.exe') version
$baseline = git -C $Root rev-parse HEAD
Write-Host "vcpkg: $version"
Write-Host "baseline: $baseline"
Write-Host "Installed at: $linkDir"
