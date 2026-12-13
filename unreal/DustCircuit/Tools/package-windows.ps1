param([Parameter(Mandatory)][string]$EngineRoot,
    [ValidatePattern('^[A-Za-z0-9-]+$')][string]$ReleaseName,
    [ValidateSet('Shipping','Development')][string]$Configuration = 'Shipping')
$ErrorActionPreference = 'Stop'
if (!$ReleaseName) {
    $ReleaseName = 'Dust-Circuit-PC-0151'
    if ($Configuration -eq 'Development') { $ReleaseName += '-Development' }
}
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$gameRoot = (Resolve-Path (Join-Path $projectRoot '../..')).Path
$projectFile = Join-Path $projectRoot 'DustCircuit.uproject'
$archive = Join-Path (Join-Path $gameRoot 'release') $ReleaseName
$editorCommand = Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$automation = Join-Path $EngineRoot 'Engine/Build/BatchFiles/RunUAT.bat'
if (!(Test-Path -LiteralPath $editorCommand) -or !(Test-Path -LiteralPath $automation)) {
    throw 'Pass the installation directory containing the Unreal Engine 5.5 Engine folder.'
}
$builder = Join-Path $EngineRoot 'Engine/Build/BatchFiles/Build.bat'
$editorArguments = @('-NoHotReloadFromIDE')
$projectEditor = Get-CimInstance Win32_Process -Filter "Name = 'UnrealEditor.exe'" | Where-Object {
    $_.CommandLine -and $_.CommandLine.Replace('/','\').Contains($projectFile)
}
if ($projectEditor) {
    # Build a side-by-side editor DLL when the interactive editor holds the regular binary open.
    $editorArguments = @("-ModuleWithSuffix=DustCircuit,$(Get-Random -Minimum 1000 -Maximum 100000)")
}
& $builder DustCircuitEditor Win64 Development "-Project=$projectFile" @editorArguments -WaitMutex
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& $automation BuildCookRun "-project=$projectFile" -installed -nop4 -utf8output -nocompileeditor "-unrealexe=$editorCommand" -platform=Win64 "-clientconfig=$Configuration" -build -cook -stage -pak -iostore -package -archive "-archivedirectory=$archive" -nodebuginfo -prereqs -unattended
if ($LASTEXITCODE) { exit $LASTEXITCODE }
# The branded launcher validates the Shipping executable; Development uses Unreal's own bootstrapper.
if ($Configuration -eq 'Shipping') {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
    $vsPath = & $vswhere -latest -prerelease -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vsPath) { throw 'The Windows launcher needs the Visual Studio x64 C++ build tools.' }
    $launcherBuild = (New-Item -ItemType Directory -Force -Path (Join-Path $projectRoot 'Intermediate/WindowsLauncher')).FullName
    Copy-Item -Force -LiteralPath (Join-Path $PSScriptRoot 'WindowsLauncher/Launcher.rc'),(Join-Path $gameRoot 'assets/circuit.ico') -Destination $launcherBuild
    & (Join-Path $PSScriptRoot 'WindowsLauncher/build.cmd') (Join-Path $vsPath 'VC/Auxiliary/Build/vcvars64.bat') $launcherBuild
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    Copy-Item -Force -LiteralPath (Join-Path $projectRoot 'Saved/StagedBuilds/Windows/DustCircuit.exe') -Destination (Join-Path $archive 'Windows/DustCircuit-UE.exe')
    Copy-Item -Force -LiteralPath (Join-Path $launcherBuild 'DustCircuit.exe') -Destination (Join-Path $archive 'Windows/DustCircuit.exe')
}
$credits = Join-Path $archive 'Windows/Credits'
New-Item -ItemType Directory -Force -Path $credits | Out-Null
$obsoleteCredit = Join-Path $credits 'Transit.txt'
if (Test-Path -LiteralPath $obsoleteCredit) { Remove-Item -LiteralPath $obsoleteCredit -Force }
Copy-Item -Force -LiteralPath (Join-Path $PSScriptRoot 'LootArt/CREDITS.txt'),(Join-Path $PSScriptRoot 'LootArt/Kenney-LICENSE.md') -Destination $credits
Copy-Item -Force -LiteralPath (Join-Path $gameRoot 'assets/weapon-art/CREDITS.txt') -Destination (Join-Path $credits 'Armory.txt')
Copy-Item -Force -LiteralPath (Join-Path $gameRoot 'assets/rally/CREDITS.txt') -Destination (Join-Path $credits 'Environment.txt')
Copy-Item -Force -LiteralPath (Join-Path $gameRoot 'assets/depot/CREDITS.txt') -Destination (Join-Path $credits 'Depot.txt')
Copy-Item -Force -LiteralPath (Join-Path $gameRoot 'assets/race-audio/CREDITS.txt') -Destination (Join-Path $credits 'RaceAudio.txt')
Copy-Item -Force -LiteralPath (Join-Path $gameRoot 'assets/soundscape/MUSIC-CREDITS.txt') -Destination (Join-Path $credits 'GameplayMusic.txt')
Copy-Item -Force -LiteralPath (Join-Path $gameRoot 'assets/vehicle-art/CREDITS.txt') -Destination (Join-Path $credits 'Fleet.txt')
Copy-Item -Force -LiteralPath (Join-Path $gameRoot 'assets/vehicle-art/Roboto-LICENSE.txt') -Destination $credits
Copy-Item -Force -LiteralPath (Join-Path $PSScriptRoot 'WINDOWS-QUICKSTART.txt') -Destination (Join-Path $archive 'Windows/QUICKSTART.txt')
& (Join-Path $PSScriptRoot 'archive-windows.ps1') -WindowsFolder (Join-Path $archive 'Windows')
