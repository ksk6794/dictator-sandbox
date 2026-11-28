# Holds the runs under a folder against the runs one tool made in a bench battery (Tools\bench.ps1 -Hashes), by the run's folder
# name and both hashes; prints how many are the same and names the rest (the fifth window of 28 November).
#   powershell -ExecutionPolicy Bypass -File docs\recon\window5\compare_bench_runs.ps1 -Bench w4 -Tool push-matrix -Folder Saved\Checks\w5_s7983\matrix
param([string]$Bench, [string]$Tool, [string]$Folder, [int]$Show = 12)
$root = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$h = Get-Content (Join-Path $root "Saved\Bench\$Bench\hashes.json") -Raw | ConvertFrom-Json
$entry = @($h.tools | Where-Object { $_.name -eq $Tool })[0]
if (-not $entry) { Write-Output "COMPARE ERROR: no tool '$Tool' in bench '$Bench'"; exit 2 }
$known = @{}
foreach ($set in $entry.run_sets) {
    foreach ($p in $set.runs.PSObject.Properties) { $known[$p.Name] = $p.Value }
}
$dir = if ([System.IO.Path]::IsPathRooted($Folder)) { $Folder } else { Join-Path $root $Folder }
$same = 0; $changed = @(); $new = @()
foreach ($m in Get-ChildItem $dir -Recurse -Filter metrics.json) {
    $name = $m.Directory.Name
    $j = Get-Content $m.FullName -Raw | ConvertFrom-Json
    $bodies = $j.hashes.bodies; $bones = $j.hashes.bones
    if (-not $bodies) { $bodies = $j.hash_bodies; $bones = $j.hash_bones }
    if (-not $known.ContainsKey($name)) { $new += $name; continue }
    $k = $known[$name]
    if ($k.bodies -eq $bodies -and $k.bones -eq $bones) { $same++ } else { $changed += $name }
}
Write-Output ("{0} against bench {1}: {2} run(s) the same, {3} changed, {4} not in the bench" -f $Tool, $Bench, $same, $changed.Count, $new.Count)
$changed | Select-Object -First $Show | ForEach-Object { Write-Output "  changed: $_" }
$new | Select-Object -First $Show | ForEach-Object { Write-Output "  new: $_" }
