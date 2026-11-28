# One line a run of a sweep (the fifth window of 28 November): its setting, whether it passed and which checks failed, whether it fell,
# its states, its steps and the deepest reason the body gave for falling.
#   powershell -ExecutionPolicy Bypass -File docs\recon\window5\sweep_rows.ps1 -Name w5_r4_tilt [-Match strike_punch]
param([string]$Name, [string]$Match = '')
$root = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$dir = Join-Path $root "Saved\Sweeps\$Name"
foreach ($f in Get-ChildItem $dir -Recurse -Filter metrics.json | Sort-Object FullName) {
    $m = Get-Content $f.FullName -Raw | ConvertFrom-Json
    $run = $f.Directory.Name
    if ($Match -and $run -notmatch $Match -and $f.FullName -notmatch $Match) { continue }
    $set = $f.Directory.Parent.Name
    $failed = @($m.checks | Where-Object { -not $_.pass } | ForEach-Object { "$($_.name)=$($_.value)" }) -join ','
    $falls = @($m.control.events | Where-Object { $_.type -eq 'state' -and $_.to -eq 'falling' } | ForEach-Object { "$([math]::Round($_.t,2))s $($_.why)" }) | Select-Object -First 1
    $steps = $m.control.steps
    if ($steps -is [array]) { $steps = $steps.Count }
    Write-Output ("{0} {1}: pass {2} fell {3} steps {4} [{5}] {6} {7}" -f $set, $m.scenario, $m.pass, $m.metrics.fell, $steps, $m.control.state_sequence, $falls, $failed)
}
