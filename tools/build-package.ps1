[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Split-Path -Parent $PSScriptRoot)).Path
$version = '3.2.0'
$stage = Join-Path $root "build\package\BPR-$version"
$dist = Join-Path $root 'dist'
$archive = Join-Path $dist "Bullet Penetration and Ricochet-$version.zip"
$dll = Join-Path $root 'build\windows\x64\release\BPR.dll'

function Assert-UnderProjectRoot([string]$Path) {
    $prefix = $root.TrimEnd('\') + '\'
    $full = [System.IO.Path]::GetFullPath($Path)
    if (-not $full.StartsWith($prefix, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to package outside the BPR project root: $full"
    }
    return $full
}

$stage = Assert-UnderProjectRoot $stage
$archive = Assert-UnderProjectRoot $archive
if(Test-Path -LiteralPath $archive){throw "Release archive already exists; refusing overwrite: $archive"}
$diagnosticZip=Assert-UnderProjectRoot (Join-Path $dist "BPRDiagnostics-$version.zip")
if(Test-Path -LiteralPath $diagnosticZip){throw "Diagnostics archive already exists; refusing overwrite: $diagnosticZip"}
if (-not (Test-Path -LiteralPath $dll -PathType Leaf)) {
    throw "Build the Release DLL before packaging: $dll"
}
if((Get-Item -LiteralPath $dll).VersionInfo.FileVersion -ne $version){
    throw "DLL version does not match $version; refusing to package a stale binary"
}
$diagnosticDll=Join-Path $root 'build\windows\x64\release\BPRDiagnostics.dll'
if(!(Test-Path -LiteralPath $diagnosticDll) -or (Get-Item -LiteralPath $diagnosticDll).VersionInfo.FileVersion -ne $version){
    throw "Diagnostics DLL version does not match $version; refusing a mismatched companion"
}

if (Test-Path -LiteralPath $stage) {
    Remove-Item -LiteralPath $stage -Recurse -Force
}
New-Item -ItemType Directory -Path $stage | Out-Null
Copy-Item -Path (Join-Path $root 'package\*') -Destination $stage -Recurse -Force
# The custom renderer is removed. Never accidentally ship its old assets.
foreach($relative in @('Meshes\BPR','Materials\BPR','Textures\BPR','F4SE\Plugins\BPR\50-TracerAmmo.ini')){
    $unused=Assert-UnderProjectRoot (Join-Path $stage $relative)
    if(Test-Path -LiteralPath $unused){throw "Removed renderer content unexpectedly present: $relative"}
}
Copy-Item -LiteralPath $dll -Destination (Join-Path $stage 'F4SE\Plugins\BPR.dll') -Force

$licenseDirectory = Join-Path $stage 'Licenses'
New-Item -ItemType Directory -Path $licenseDirectory | Out-Null
Copy-Item -LiteralPath (Join-Path $root 'LICENSE') -Destination (Join-Path $licenseDirectory 'GPL-3.0.txt')
Copy-Item -LiteralPath (Join-Path $root 'EXCEPTIONS') -Destination (Join-Path $licenseDirectory 'GPL-3.0-EXCEPTIONS.txt')
Copy-Item -LiteralPath (Join-Path $root 'licenses\PenetrationSystem-MIT.txt') -Destination $licenseDirectory
Copy-Item -LiteralPath (Join-Path $root 'lib\commonlibf4\LICENSE') -Destination (Join-Path $licenseDirectory 'CommonLibF4-GPL-3.0.txt')
Copy-Item -LiteralPath (Join-Path $root 'lib\commonlibf4\EXCEPTIONS') -Destination (Join-Path $licenseDirectory 'CommonLibF4-EXCEPTIONS.txt')
Copy-Item -LiteralPath (Join-Path $root 'licenses\spdlog-MIT.txt') -Destination (Join-Path $licenseDirectory 'spdlog-MIT.txt')
Copy-Item -LiteralPath (Join-Path $root 'COPYRIGHT.md') -Destination $stage
Copy-Item -LiteralPath (Join-Path $root 'THIRD_PARTY_NOTICES.md') -Destination $stage

New-Item -ItemType Directory -Path $dist -Force | Out-Null
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $archive -CompressionLevel Optimal

$hash = Get-FileHash -LiteralPath $archive -Algorithm SHA256
Write-Host "Created $archive"
Write-Host "SHA256 $($hash.Hash)"

$diagnosticStage=Assert-UnderProjectRoot (Join-Path $root "build\package\BPRDiagnostics-$version")
if(Test-Path -LiteralPath $diagnosticStage){Remove-Item -LiteralPath $diagnosticStage -Recurse -Force}
New-Item -ItemType Directory -Path (Join-Path $diagnosticStage 'F4SE\Plugins') -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $root 'build\windows\x64\release\BPRDiagnostics.dll') -Destination (Join-Path $diagnosticStage 'F4SE\Plugins')
Copy-Item -LiteralPath (Join-Path $root 'diagnostics\BPRDiagnostics.ini') -Destination (Join-Path $diagnosticStage 'F4SE\Plugins')
Copy-Item -LiteralPath (Join-Path $root 'diagnostics\README.txt') -Destination (Join-Path $diagnosticStage 'BPRDiagnostics-README.txt')
Copy-Item -LiteralPath $licenseDirectory -Destination (Join-Path $diagnosticStage 'Licenses') -Recurse
Copy-Item -LiteralPath (Join-Path $root 'THIRD_PARTY_NOTICES.md') -Destination $diagnosticStage
Compress-Archive -Path (Join-Path $diagnosticStage '*') -DestinationPath $diagnosticZip -CompressionLevel Optimal
Get-FileHash -LiteralPath $archive,$diagnosticZip -Algorithm SHA256
