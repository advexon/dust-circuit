param(
    [Parameter(Mandatory)][ValidateRange(1,2147483647)][int]$AppId,
    [Parameter(Mandatory)][ValidateRange(1,2147483647)][int]$DepotId,
    [string]$WindowsFolder,
    [string]$OutputDirectory
)
$ErrorActionPreference = 'Stop'
$project = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$inProject = Test-Path -LiteralPath (Join-Path $project 'DustCircuit.uproject') -PathType Leaf
if (!$WindowsFolder) {
    if (!$inProject) { throw 'Pass -WindowsFolder with the extracted game directory containing DustCircuit.exe.' }
    $WindowsFolder = Join-Path $project '../../release/Dust-Circuit-Online/Windows'
}
$content = (Resolve-Path -LiteralPath $WindowsFolder -ErrorAction Stop).Path.TrimEnd('\','/')
foreach ($entry in @('DustCircuit.exe','DustCircuit-UE.exe','DustCircuit/Binaries/Win64/DustCircuit-Win64-Shipping.exe','Credits/Environment.txt','Credits/CREDITS.txt','Credits/Kenney-LICENSE.md','QUICKSTART.txt')) {
    if (!(Test-Path -LiteralPath (Join-Path $content $entry) -PathType Leaf)) { throw "Missing release file $entry" }
}
$paks = Join-Path $content 'DustCircuit/Content/Paks'
$containers = @(Get-ChildItem -LiteralPath $paks -Filter '*.ucas' -File)
if (!$containers.Count) { throw 'Build the Windows Shipping content before preparing the depot.' }
foreach ($container in $containers) {
    $index = [IO.Path]::ChangeExtension($container.FullName, '.utoc')
    if (!(Test-Path -LiteralPath $index -PathType Leaf)) { throw "Missing package index $index" }
}
if (!$OutputDirectory) {
    $OutputDirectory = if ($inProject) { Join-Path $project 'Saved/SteamPipe' } else { Join-Path $PSScriptRoot 'SteamPipe' }
}
# SteamPipe maps the content tree recursively. Keep its own scripts and build cache outside that tree.
$folder = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputDirectory).TrimEnd('\','/')
if ($folder.Equals($content,[StringComparison]::OrdinalIgnoreCase) -or
    $folder.StartsWith($content + [IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)) {
    throw 'Choose an output directory outside the Windows game folder.'
}
$null = New-Item -ItemType Directory -Force -Path $folder
$cache = (New-Item -ItemType Directory -Force -Path (Join-Path $folder 'build-output')).FullName
$sourceVdf = $content.Replace('\','/')
$cacheVdf = $cache.Replace('\','/')
$depotFile = "depot_$DepotId.vdf"
$depot = @"
"DepotBuildConfig"
{
    "DepotID" "$DepotId"
    "ContentRoot" "$sourceVdf"
    "FileMapping"
    {
        "LocalPath" "*"
        "DepotPath" "."
        "recursive" "1"
    }
    "FileExclusion" "*.pdb"
    "FileExclusion" "Manifest_*Files_Win64.txt"
}
"@
$app = @"
"AppBuild"
{
    "AppID" "$AppId"
    "Desc" "Dust Circuit Windows Shipping"
    "BuildOutput" "$cacheVdf"
    "ContentRoot" "$sourceVdf"
    "Depots"
    {
        "$DepotId" "$depotFile"
    }
}
"@
$utf8 = New-Object System.Text.UTF8Encoding($false)
[IO.File]::WriteAllText((Join-Path $folder $depotFile),$depot,$utf8)
$path = Join-Path $folder "app_$AppId.vdf"
[IO.File]::WriteAllText($path,$app,$utf8)
Write-Output $path
