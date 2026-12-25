#Requires -Version 5.1
[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Release',
    [switch]$Package
)
$ErrorActionPreference = 'Stop'
if ($env:OS -ne 'Windows_NT') { throw 'UWP builds require Windows.' }
$root = Split-Path -Parent $PSScriptRoot
if ($Package) {
    & (Join-Path $PSScriptRoot 'Package-Uwp.ps1') -Configuration $Configuration
    exit $LASTEXITCODE
}
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) { throw 'Install Visual Studio 2022 or newer with the C++ UWP workload.' }
$msbuild = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) { throw 'MSBuild with C++ tools was not found. See BUILD_XBOX.md.' }
$arguments = @(
    (Join-Path $root 'JsrfUwp.sln'), '/m', '/nologo',
    "/p:Configuration=$Configuration", '/p:Platform=x64', '/p:AppxBundle=Never',
    '/p:AppxPackageSigningEnabled=false'
)
Write-Host "Building $Configuration x64. This compile-only path does not create a deployable package."
& $msbuild @arguments
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Host "Build completed. Output: out\x64\$Configuration"
