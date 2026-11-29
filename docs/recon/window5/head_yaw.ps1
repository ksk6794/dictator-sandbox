# The fifth window: the head's turn about the vertical against the chest's, at every checkpoint of a run's trace.json (half seconds),
# for runs side by side. The mesh faces +y in its reference pose: each body's +y turned by its rotation, level, and the angle between.
param([Parameter(Mandatory = $true)][string]$Runs, [double]$FromS = 2.5, [double]$ToS = 6.0)
# Runs separated by ';' (powershell -File turns a comma into an array, which a [string] joins with a space; and a [string]
# parameter given an array back joins it again, so the list is a variable of its own).
$runList = @($Runs -split ';')
function Forward($q) {
    # Rotate (0,1,0) by the quaternion [x, y, z, w].
    $x = [double]$q[0]; $y = [double]$q[1]; $z = [double]$q[2]; $w = [double]$q[3]
    $fx = 2 * ($x * $y - $w * $z)
    $fy = 1 - 2 * ($x * $x + $z * $z)
    return @($fx, $fy)
}
function Yaw($q) { $f = Forward $q; return [Math]::Atan2($f[0], $f[1]) * 180 / [Math]::PI }
$tables = foreach ($run in $runList) {
    $t = Get-Content (Join-Path $run 'trace.json') -Raw | ConvertFrom-Json
    $row = @{}
    foreach ($c in $t.checkpoints) {
        if ($c.t -lt $FromS -or $c.t -gt $ToS) { continue }
        $head = $c.bodies | Where-Object { $_.bone -eq 'head' }
        $chest = $c.bodies | Where-Object { $_.bone -eq 'spine_04' }
        if (-not $head -or -not $chest) { continue }
        $d = (Yaw $head.q) - (Yaw $chest.q)
        while ($d -gt 180) { $d -= 360 }
        while ($d -lt -180) { $d += 360 }
        $row[[string]$c.t] = $d
    }
    , $row
}
$times = $tables[0].Keys | Sort-Object { [double]$_ }
foreach ($time in $times) {
    $cells = foreach ($tab in $tables) { '{0,7:N1}' -f $tab[$time] }
    '{0,5:N2} s {1}' -f [double]$time, ($cells -join ' ')
}
