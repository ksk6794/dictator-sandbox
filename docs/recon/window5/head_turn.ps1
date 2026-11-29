# The fifth window: the angle between the head's and the chest's rotations (degrees) at every checkpoint of a run's trace.json, for
# runs side by side ('a;b'): how far the neck has the head turned, whatever way the body lies.
param([Parameter(Mandatory = $true)][string]$Runs, [double]$FromS = 0.0, [double]$ToS = 20.0)
$runList = @($Runs -split ';')
function Angle($p, $q) {
    # The angle of the rotation between two unit quaternions [x, y, z, w].
    $dot = [Math]::Abs([double]$p[0] * $q[0] + [double]$p[1] * $q[1] + [double]$p[2] * $q[2] + [double]$p[3] * $q[3])
    return 2 * [Math]::Acos([Math]::Min(1.0, $dot)) * 180 / [Math]::PI
}
$tables = foreach ($run in $runList) {
    $t = Get-Content (Join-Path $run 'trace.json') -Raw | ConvertFrom-Json
    $row = @{}
    foreach ($c in $t.checkpoints) {
        if ($c.t -lt $FromS -or $c.t -gt $ToS) { continue }
        $head = $c.bodies | Where-Object { $_.bone -eq 'head' }
        $chest = $c.bodies | Where-Object { $_.bone -eq 'spine_04' }
        if ($head -and $chest) { $row[[string]$c.t] = Angle $head.q $chest.q }
    }
    , $row
}
foreach ($time in ($tables[0].Keys | Sort-Object { [double]$_ })) {
    $cells = foreach ($tab in $tables) { '{0,7:N1}' -f $tab[$time] }
    '{0,5:N2} s {1}' -f [double]$time, ($cells -join ' ')
}
