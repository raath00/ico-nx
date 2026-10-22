$ErrorActionPreference='Stop'
$projectDir=Split-Path -Parent $PSScriptRoot
Push-Location -LiteralPath $projectDir
try {
    $env:ICONX_PYTHON = (& python -c 'import sys; print(sys.executable)').Trim().Replace('\','/')
    & python tools/prepare_game_project.py --gpu
    if($LASTEXITCODE -ne 0){throw 'Preparing Vulkan game overlay failed'}
    & C:\devkitPro\msys2\usr\bin\bash.exe -l ($PSScriptRoot.Replace('\','/')+'/build-gpu-game.sh')
    if($LASTEXITCODE -ne 0){throw 'Vulkan game build failed'}
} finally { Remove-Item Env:ICONX_PYTHON -ErrorAction SilentlyContinue; Pop-Location }
