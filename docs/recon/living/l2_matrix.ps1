# L2: the push matrix by decision 96's table over several sets of tuning values, one after another (each a matrix of 160
# runs through one queue), a line a set: the verdict, the cells that break the table, the steps in the row of 30 N*s.
#   powershell -ExecutionPolicy Bypass -File docs\recon\living\l2_matrix.ps1 -Sets "a=1|a=1,b=2"
# (A loop over a tool that starts the engine: each matrix is 160 runs of one queue, and the sets cannot share a queue
# because the tool judges one set at a time.)
param([string]$Sets, [string]$Label = 'l2m')
$repo = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
Set-Location $repo
$base = (Get-Content Saved\Recon\living\l2\on.txt).Trim()
$index = 0
foreach ($set in $Sets.Split('|')) {
    $index++
    $tune = if ($set.Trim()) { "$base,$($set.Trim())" } else { $base }
    $out = "Saved\Matrix\${Label}_$index"
    $log = "Saved\Recon\living\l2\${Label}_$index.log"
    powershell -ExecutionPolicy Bypass -File Tools\push-matrix.ps1 -Rules l2 -Tune $tune -Out $out *> $log
    $verdict = (Get-Content $log | Select-String -Pattern '^PUSH MATRIX' | Select-Object -First 1).Line
    Write-Output "[$index] $set"
    Write-Output "    $verdict"
    Get-Content $log | Select-String -Pattern 'the table allows' | ForEach-Object { Write-Output "    $($_.Line.Trim())" }
}
