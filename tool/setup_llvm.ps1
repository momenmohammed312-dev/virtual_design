#Requires -Version 5.1
<#
.SYNOPSIS
    Provisions libclang for ffigen without installing LLVM system-wide.

.DESCRIPTION
    Downloads the official libclang runtime NuGet package (Apache-2.0 WITH
    LLVM-exception) and extracts libclang.dll into .tooling/llvm/bin, which is
    the path ffigen.yaml points at.

    No administrator rights are required. The package is only a build-time
    tool: it is not shipped with Virtual Design and is ignored by Git.

.PARAMETER Version
    libclang runtime package version. Must match the version in runtime.json
    of the libclang meta-package (18.1.3.2 for LLVM 18.1.3).

.PARAMETER Force
    Re-download even when libclang.dll is already present.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File tool/setup_llvm.ps1
#>
[CmdletBinding()]
param(
    [string]$Version = '18.1.3.2',

    [switch]$Force
)

$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent $PSScriptRoot
$llvmDir = Join-Path $repoRoot '.tooling\llvm'
$binDir = Join-Path $llvmDir 'bin'
$dllPath = Join-Path $binDir 'libclang.dll'
$workDir = Join-Path $env:TEMP 'vd-libclang-setup'

function Test-Libclang {
    param([string]$Path)
    if (-not (Test-Path $Path)) {
        return $false
    }
    # The meta-package is ~33 KB; the real runtime is tens of MB. Guard against
    # accidentally extracting the meta-package in place of the runtime.
    return (Get-Item $Path).Length -gt 20MB
}

if ((Test-Libclang -Path $dllPath) -and -not $Force) {
    Write-Host "libclang already provisioned: $dllPath"
    exit 0
}

$packageName = "libclang.runtime.win-x64.$Version"
$url = "https://api.nuget.org/v3-flatcontainer/libclang.runtime.win-x64/$Version/$packageName.nupkg"

New-Item -ItemType Directory -Force $binDir | Out-Null
if (Test-Path $workDir) {
    Remove-Item -Recurse -Force $workDir
}
New-Item -ItemType Directory -Force $workDir | Out-Null

$nupkg = Join-Path $workDir "$packageName.nupkg"
$zip = Join-Path $workDir "$packageName.zip"

Write-Host "Downloading $url"
$downloaded = $false
$curl = Get-Command curl.exe -ErrorAction SilentlyContinue
if ($curl) {
    & $curl.Source -L --fail --silent --show-error --retry 3 --retry-delay 2 -o $nupkg $url
    $downloaded = ($LASTEXITCODE -eq 0)
}
if (-not $downloaded) {
    try {
        Invoke-WebRequest -Uri $url -OutFile $nupkg -UseBasicParsing
        $downloaded = $true
    } catch {
        throw "Failed to download libclang: $($_.Exception.Message)"
    }
}

Copy-Item -Force $nupkg $zip
Expand-Archive -Path $zip -DestinationPath (Join-Path $workDir 'pkg') -Force

$source = Join-Path $workDir "pkg\runtimes\win-x64\native\libclang.dll"
if (-not (Test-Path $source)) {
    throw "libclang.dll was not found inside $packageName."
}
if (-not (Test-Libclang -Path $source)) {
    throw "Downloaded libclang.dll is unexpectedly small: $((Get-Item $source).Length) bytes."
}

Copy-Item -Force $source $dllPath
Remove-Item -Recurse -Force $workDir

$sizeMb = '{0:N1}' -f ((Get-Item $dllPath).Length / 1MB)
Write-Host "libclang $Version installed -> $dllPath ($sizeMb MB)"
Write-Host 'Run: dart run ffigen --config ffigen.yaml'
