#Requires -Version 5.1
<#
.SYNOPSIS
Builds an Xbox UWP sideload package on Windows. Unsigned by default.
.DESCRIPTION
This script must run on Windows with Visual Studio C++ UWP tools and the Windows SDK.
It cannot produce a deployable package on Linux/macOS. If -CertificateThumbprint is
supplied, it signs the generated package with SignTool using a certificate already
present in a Windows certificate store. The certificate publisher must match the
manifest publisher (currently CN=JSRF-Dev).
#>
[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Release',
    [string]$OutputDir = 'AppPackages',
    [string]$CertificateThumbprint
)
$ErrorActionPreference = 'Stop'
if ($env:OS -ne 'Windows_NT') { throw 'UWP packaging requires Windows.' }
$root = Split-Path -Parent $PSScriptRoot
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) { throw 'Visual Studio Installer/vswhere was not found. Install VS 2022 with C++ UWP tools.' }
$vsInstall = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1
if (-not $vsInstall) { throw 'No Visual Studio instance with C++ tools was found.' }
$msbuild = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) { throw 'MSBuild was not found.' }

$packageDirFull = [IO.Path]::GetFullPath((Join-Path $root $OutputDir))
New-Item -ItemType Directory -Force -Path $packageDirFull | Out-Null
$packageDirArg = $packageDirFull.Replace([IO.Path]::DirectorySeparatorChar, [IO.Path]::AltDirectorySeparatorChar)
if (-not $packageDirArg.EndsWith('/')) { $packageDirArg += '/' }

$arguments = @(
    (Join-Path $root 'JsrfUwp.sln'), '/m', '/nologo',
    "/p:Configuration=$Configuration", '/p:Platform=x64',
    '/p:AppxBundle=Never', '/p:AppxBundlePlatforms=x64',
    '/p:UapAppxPackageBuildMode=SideloadOnly',
    '/p:GenerateAppxPackageOnBuild=true',
    "/p:AppxPackageDir=$packageDirArg",
    '/p:AppxPackageSigningEnabled=false'
)
Write-Host "Building $Configuration x64 UWP package layout..."
Write-Host 'If this fails with missing UWP targets, install Universal Windows Platform tools and C++ (v143) Universal Windows Platform tools.'
& $msbuild @arguments
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$packages = @(Get-ChildItem -Path $packageDirFull -Recurse -File -Include @('*.msix', '*.appx'))
if ($packages.Count -eq 0) { throw "No .appx/.msix was produced under $packageDirFull. Check the MSBuild output." }
Write-Host "Package output: $packageDirFull"
$packages | ForEach-Object { Write-Host " - $($_.FullName)" }

if ($CertificateThumbprint) {
    $sdkBin = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\bin'
    if (-not (Test-Path $sdkBin)) { throw 'Windows SDK bin directory not found; cannot sign.' }
    $signtool = Get-ChildItem -Path $sdkBin -Directory |
        Where-Object { $_.Name -match '^10\.' } |
        Sort-Object { try { [version]$_.Name } catch { [version]'0.0' } } -Descending |
        ForEach-Object { Join-Path $_.FullName 'x64\signtool.exe' } |
        Where-Object { Test-Path $_ } |
        Select-Object -First 1
    if (-not $signtool) { throw 'SignTool.exe was not found in the Windows SDK.' }
    foreach ($package in $packages) {
        Write-Host "Signing $($package.Name) with certificate $CertificateThumbprint"
        & $signtool sign /fd SHA256 /sha1 $CertificateThumbprint /tr http://timestamp.digicert.com /td SHA256 $package.FullName
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
    Write-Host 'Signing completed. The certificate must be trusted by the target console.'
} else {
    Write-Host 'Package is UNSIGNED. Sign it with a trusted development certificate before Xbox deployment.'
}
