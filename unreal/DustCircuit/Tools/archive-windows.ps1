param([Parameter(Mandatory)][string]$WindowsFolder)
$ErrorActionPreference = 'Stop'
$windows = (Resolve-Path -LiteralPath $WindowsFolder).Path
if (!(Test-Path -LiteralPath (Join-Path $windows 'DustCircuit.exe'))) {
    throw 'The Windows build is missing its launcher.'
}
$release = Split-Path -Parent (Split-Path -Parent $windows)
$releaseName = Split-Path -Leaf (Split-Path -Parent $windows)
$output = Join-Path $release ($releaseName + '-Windows.zip')
$pending = Join-Path $release ("Cinder-Basin-" + [guid]::NewGuid().ToString("N") + ".tmp")
Add-Type -AssemblyName System.IO.Compression.FileSystem
try {
    [IO.Compression.ZipFile]::CreateFromDirectory($windows,$pending,[IO.Compression.CompressionLevel]::Optimal,$false)
    Move-Item -LiteralPath $pending -Destination $output -Force
} finally {
    if (Test-Path -LiteralPath $pending) { Remove-Item -LiteralPath $pending }
}
Write-Output $output
