# Audit 10: runs a set of scenario files headless through one queue, each with a trace of every frame and with its own tuning
# values, for the night's measurements that the tools of Tools\ have no table for (the neck's fold, a part's speed).
#   powershell -ExecutionPolicy Bypass -File docs\recon\audit10\run_set.ps1 -Set <set.json> -Label <name>
# The set: a JSON array of { "name": <a scenario of Scenarios\> or "file": <a path>, "tag": <run name>, "tune": "a=1,b=2",
# "seed": 3, "duration": 8 }. Each run lands in Saved\Recon\a10\<label>\<tag> (metrics.json, trace.json, series.csv).
param([Parameter(Mandatory = $true)][string]$Set, [Parameter(Mandatory = $true)][string]$Label, [int]$Parallel = 8, [double]$TraceS = 0.0111)
. "$PSScriptRoot\..\..\..\Tools\common.ps1"
$culture = [System.Globalization.CultureInfo]::InvariantCulture
$out = Join-Path $RepoRoot "Saved\Recon\a10\$Label"
if (Test-Path $out) { Remove-Item $out -Recurse -Force }
New-Item -ItemType Directory -Force $out | Out-Null
# ConvertFrom-Json of Windows PowerShell hands a JSON array on as one object: the pipe takes it apart.
$asked = @((Get-Content $Set -Raw | ConvertFrom-Json) | ForEach-Object { $_ })
$jobs = @()
foreach ($one in $asked) {
    $source = if ($one.file) { [System.IO.Path]::GetFullPath([string]$one.file) } else { Join-Path $RepoRoot "Scenarios\$($one.name).json" }
    $scenario = Read-JsonFile $source
    if (-not $scenario) { Write-Output "SET ERROR: $source does not exist"; exit 1 }
    $tag = [string]$one.tag
    if (-not $tag) { $tag = [System.IO.Path]::GetFileNameWithoutExtension($source) }
    $dir = Join-Path $out $tag
    New-Item -ItemType Directory -Force $dir | Out-Null
    $scenario.name = $tag
    $scenario | Add-Member -NotePropertyName checkpoint_interval_s -NotePropertyValue $TraceS -Force
    $scenario | Add-Member -NotePropertyName expect -NotePropertyValue ([pscustomobject]@{}) -Force
    if ($null -ne $one.seed) { $scenario | Add-Member -NotePropertyName seed -NotePropertyValue ([int]$one.seed) -Force }
    if ($one.duration) { $scenario.duration_s = [double]$one.duration }
    $copy = Join-Path $dir "$tag.json"
    [System.IO.File]::WriteAllText($copy, ($scenario | ConvertTo-Json -Depth 12))
    $job = @{ File = $copy; Out = $dir }
    if ($one.tune) { $job.Tune = [string]$one.tune }
    $jobs += $job
}
$started = Get-Date
Invoke-ScenarioBatch -Jobs $jobs -Parallel ([Math]::Min($Parallel, $jobs.Count)) -TimeoutSec 900
$done = @($jobs | Where-Object { Test-Path (Join-Path $_.Out 'metrics.json') }).Count
Write-Output ("SET {0}: {1} of {2} run(s) in {3:F0} s, {4}" -f $(if ($done -eq $jobs.Count) { 'OK' } else { 'FAILED' }), $done, $jobs.Count, ((Get-Date) - $started).TotalSeconds, $out)
if ($done -ne $jobs.Count) { exit 1 }
