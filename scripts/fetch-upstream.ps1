$ErrorActionPreference = 'Stop'
$projectDir = Split-Path -Parent $PSScriptRoot
$lock = Get-Content -LiteralPath (Join-Path $projectDir 'upstream.lock.json') -Raw | ConvertFrom-Json
foreach ($entry in $lock.PSObject.Properties) {
    $checkoutDir = Join-Path $projectDir ('upstream\' + $entry.Name)
    if (Test-Path -LiteralPath $checkoutDir) {
        $actualCommit = & git -C $checkoutDir rev-parse HEAD
        if ($LASTEXITCODE -ne 0 -or $actualCommit -ne $entry.Value.commit) {
            throw "Unexpected checkout in $checkoutDir. Expected $($entry.Value.commit); no files changed."
        }
        continue
    }
    & git clone --no-checkout $entry.Value.url $checkoutDir
    if ($LASTEXITCODE -ne 0) { throw 'Clone failed' }
    & git -C $checkoutDir checkout --detach $entry.Value.commit
    if ($LASTEXITCODE -ne 0) { throw 'Checkout failed' }
}
