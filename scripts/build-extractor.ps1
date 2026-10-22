param([string]$DevkitPro = 'C:\devkitPro')
$ErrorActionPreference = 'Stop'
$projectDir = Split-Path -Parent $PSScriptRoot
$bash = Join-Path $DevkitPro 'msys2\usr\bin\bash.exe'
Push-Location -LiteralPath $projectDir
try {
    & $bash -l ((Join-Path $PSScriptRoot 'build-extractor.sh').Replace('\','/'))
    if($LASTEXITCODE -ne 0){throw 'Extractor build failed'}
} finally { Pop-Location }
