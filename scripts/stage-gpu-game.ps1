param([string]$Version)
$ErrorActionPreference='Stop'
$projectDir=Split-Path -Parent $PSScriptRoot
if(-not $Version){$Version=(Get-Content -LiteralPath (Join-Path $projectDir 'VERSION') -Raw).Trim()}
$stageDir=Join-Path $projectDir 'dist\current\switch\ico-nx'
$licenseDir=Join-Path $stageDir 'licenses-vulkan'
New-Item -ItemType Directory -Path $licenseDir -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $projectDir 'build\gpu-game-switch\ico-nx.nro') -Destination (Join-Path $stageDir 'ico-nx.nro') -Force
Copy-Item -LiteralPath (Join-Path $projectDir "docs\INSTALL-$Version.txt") -Destination (Join-Path $stageDir 'README.txt') -Force
$oldScript=Join-Path $stageDir 'ico-boot-test.txt'
if(Test-Path -LiteralPath $oldScript){Remove-Item -LiteralPath $oldScript}
Set-Content -LiteralPath (Join-Path $stageDir 'ico-nx-video.txt') -Value "540p`n# 16:9 profiles: 540p, 720p" -Encoding ascii
foreach($source in @('LICENSES','LICENSES\vulkan')){
    Get-ChildItem -LiteralPath (Join-Path $projectDir $source) -File |
        Copy-Item -Destination $licenseDir -Force
}
Write-Output "GPU package: $stageDir"
Write-Output '540p/16:9 profile included. No game archive, saves or shared config in this update.'
