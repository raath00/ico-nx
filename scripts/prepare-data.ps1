param([Parameter(Mandatory = $true)][string]$DiscImage, [string]$DevkitPro = 'C:\devkitPro')
$ErrorActionPreference = 'Stop'
$projectDir = Split-Path -Parent $PSScriptRoot
$extractorPath = Join-Path $projectDir 'build\extractor\ico_data.exe'
if (-not (Test-Path -LiteralPath $extractorPath)) { throw 'Run scripts/build-extractor.ps1 first' }
$imagePath = (Resolve-Path -LiteralPath $DiscImage).Path
$dataDir = Join-Path $projectDir 'data'
New-Item -ItemType Directory -Path $dataDir -Force | Out-Null
$archivePath = Join-Path $dataDir 'ico.o2r'
if (Test-Path -LiteralPath $archivePath) { throw "Output already exists: $archivePath" }
$previousPath = $env:PATH
try {
    $env:PATH = (Join-Path $DevkitPro 'msys2\usr\bin') + ';' + $env:PATH
    & $extractorPath extract $imagePath $archivePath
    if ($LASTEXITCODE -ne 0) { throw "Data extraction failed ($LASTEXITCODE)" }
} finally {
    $env:PATH = $previousPath
}
