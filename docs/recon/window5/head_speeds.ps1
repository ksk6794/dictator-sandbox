# The fifth window: head speeds at the floor over every run of a folder of scenario runs (control.fall.head_impact_speed_mps),
# with the median, the 90th percentile, how many over 2.0 and 3.2 m/s, and how many runs met the floor with the head.
param([Parameter(Mandatory = $true)][string]$Folder)
$speeds = @()
$runs = 0
foreach ($m in Get-ChildItem $Folder -Recurse -Filter metrics.json) {
    $j = Get-Content $m.FullName -Raw | ConvertFrom-Json
    $runs++
    $v = $j.control.fall.head_impact_speed_mps
    if ($null -ne $v) { $speeds += [double]$v }
}
$s = @($speeds | Sort-Object)
if ($s.Count -eq 0) { "{0}: {1} runs, no head met the floor" -f $Folder, $runs; return }
$med = $s[[int][Math]::Floor(($s.Count - 1) / 2)]
$p90 = $s[[int][Math]::Ceiling(0.9 * $s.Count) - 1]
$over2 = @($s | Where-Object { $_ -gt 2.0 }).Count
$over32 = @($s | Where-Object { $_ -gt 3.2 }).Count
"{0}: {1} runs, the head met the floor in {2}; median {3:N2}, 90th percentile {4:N2}, max {5:N2} m/s; over 2.0: {6}, over 3.2: {7}" -f (Split-Path $Folder -Leaf), $runs, $s.Count, $med, $p90, $s[-1], $over2, $over32
