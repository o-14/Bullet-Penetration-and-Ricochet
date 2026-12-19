[CmdletBinding()]
param()

$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$root=(Resolve-Path -LiteralPath (Split-Path -Parent $PSScriptRoot)).Path
$version='3.2.0'
function Assert-UnderProjectRoot([string]$Path){
    $full=[IO.Path]::GetFullPath($Path)
    if(!$full.StartsWith($root.TrimEnd('\')+'\',[StringComparison]::OrdinalIgnoreCase)){
        throw "Refusing a path outside the source project: $full"
    }
    return $full
}
$stage=Assert-UnderProjectRoot (Join-Path $root "build\package\BPR-$version-Source")
$archive=Assert-UnderProjectRoot (Join-Path $root "dist\BPR-$version-Source.zip")
if(Test-Path -LiteralPath $archive){throw "Source archive already exists; refusing overwrite: $archive"}
if(Test-Path -LiteralPath $stage){throw "Source stage already exists; inspect it before repackaging: $stage"}
New-Item -ItemType Directory -Path $stage | Out-Null

foreach($relative in @('src','res','tests','diagnostics','package','compatibility','licenses','lib')){
    $from=Join-Path $root $relative
    $to=Assert-UnderProjectRoot (Join-Path $stage $relative)
    & robocopy $from $to /E /XD '.git' '.github' '.xmake' 'build' 'dist' '__pycache__' /XF '.git' '.gitmodules' /R:1 /W:1 /NFL /NDL /NJH /NJS
    if($LASTEXITCODE -gt 7){throw "Source copy failed for $relative`: $LASTEXITCODE"}
}
foreach($relative in @('xmake.lua','README.md','BUILDING.md','DEPENDENCIES.md','CHANGELOG.md',
    'COPYRIGHT.md','CREDITS.md','THIRD_PARTY_NOTICES.md','LICENSE','EXCEPTIONS','.gitignore')){
    Copy-Item -LiteralPath (Join-Path $root $relative) -Destination $stage
}
$tools=Join-Path $stage 'tools'
New-Item -ItemType Directory -Path $tools | Out-Null
foreach($file in @('build-package.ps1','build-source-package.ps1')){
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot $file) -Destination $tools
}
$files=@(Get-ChildItem -LiteralPath $stage -Recurse -File -Force)
foreach($file in $files){
    if($file.Extension -in @('.dll','.pdb','.lib','.obj','.exe','.zip','.7z','.rar')){
        throw "Unexpected generated/binary file in source stage: $($file.FullName)"
    }
    if($file.Name -eq '.git'){throw 'Git pointer unexpectedly included'}
}
$files | Sort-Object FullName | ForEach-Object {
    [pscustomobject]@{Path=$_.FullName.Substring($stage.Length+1).Replace('\','/');SHA256=(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash}
} | Export-Csv -LiteralPath (Join-Path $stage 'SOURCE-MANIFEST.csv') -NoTypeInformation
New-Item -ItemType Directory -Path (Split-Path -Parent $archive) -Force | Out-Null
[IO.Compression.ZipFile]::CreateFromDirectory($stage,$archive,[IO.Compression.CompressionLevel]::Optimal,$true)
Write-Output "Created $archive ($($files.Count) source/config/license files plus manifest)"
Get-FileHash -LiteralPath $archive -Algorithm SHA256
