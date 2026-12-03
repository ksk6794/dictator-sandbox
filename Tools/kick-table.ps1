# The sweep table (C30, FR-46; docs/active-ragdoll.md, section 9): kicks of the player's foot at the standing NPC's left leg,
# at the lower leg and at the knee, from the front, from behind, from outside and from inside, at three speeds; what each did
# (stood, stepped, fell) and the impulse the foot brought, judged by the limits every run is held to.
#   powershell -ExecutionPolicy Bypass -File Tools\kick-table.ps1
#   ... -Speeds "4,7,10"            how fast the foot goes as it comes to the leg, m/s
#   ... -Heights "28,47"            centimetres over the floor: the lower leg (shin and calf) and the knee
#   ... -Ways "front,back,outside,inside"
#   ... -ThroughCm 10               how far past the leg's middle the foot's target goes (a kick goes through, it does not stop)
#   ... -Tune "name=value,..."      tuning overrides for every run
#   ... -Out <dir>                  output directory (default Saved\Matrix\kick_table)
#   ... -StepMinCm 10               a step is one of the body's own steps that landed this far or more from where its foot stood
#                                   (control.recovery_steps; a foot the kick itself knocks aside is no step)
#
# The left leg stands at x 12, y 0 of the body's frame (+x the character's left, +y forward). A kick comes along its way from
# 100 cm off at the height asked: from the front it moves backward through the shin, from behind forward through the calf,
# from outside toward the right through the outside of the leg, from inside (from the front and the right, at 45 degrees, so
# that it does not pass the right leg first) toward the left and back. The foot is the effector `foot_right`.
#
# Prints the verdict line (`SWEEP TABLE`: by speed, how many stood, stepped and fell), then one row a kick (with the speed the foot
# met the left lower leg at, `control.leg_comes_left_mps`, read with reactions.hit_by_speed); writes
# <Out>\kick_table.json. Judges nothing of the outcomes (the owner's table is to be set from them, decision 43); exit code 1 when a
# run breaks a limit every run is held to (energy, joint stretch, penetration), 2 when a run produced no result.
param(
    [string]$Speeds = '4,7,10',
    [string]$Heights = '28,47',
    [string]$Ways = 'front,back,outside,inside',
    [double]$ThroughCm = 10.0,
    [int]$Parallel = 8,
    [string]$Tune,
    [string]$Out,
    [double]$StepMinCm = 10.0,
    [double]$MaxEnergyGainJ = 40.0,
    [double]$MaxJointStretchCm = 2.0,
    [double]$MaxPenetrationCm = 2.0
)
. "$PSScriptRoot\common.ps1"

if (-not $Out) { $Out = Join-Path $RepoRoot 'Saved\Matrix\kick_table' }
$Out = [System.IO.Path]::GetFullPath($Out)
if (Test-Path $Out) { Remove-Item $Out -Recurse -Force }
$scenarioDir = Join-Path $Out 'scenarios'
New-Item -ItemType Directory -Force $scenarioDir | Out-Null

$culture = [System.Globalization.CultureInfo]::InvariantCulture
$speedList = @($Speeds.Split(',') | ForEach-Object { [double]::Parse($_.Trim(), $culture) } | Sort-Object)
$heightList = @($Heights.Split(',') | ForEach-Object { [double]::Parse($_.Trim(), $culture) })
$wayList = @($Ways.Split(',') | ForEach-Object { $_.Trim() })
# A run is named by its height in whole cm and its speed in tenths of m/s: two values that round to the same would be one run.
$named = @($speedList | ForEach-Object { '{0:00}' -f ($_ * 10) })
if (@($named | Select-Object -Unique).Count -ne $named.Count) { Write-Output 'SWEEP TABLE ERROR: the speeds have to differ by 0.1 m/s or more (a run is named by it)'; exit 2 }
$named = @($heightList | ForEach-Object { '{0:00}' -f $_ })
if (@($named | Select-Object -Unique).Count -ne $named.Count) { Write-Output 'SWEEP TABLE ERROR: the heights have to round to different whole cm (a run is named by it)'; exit 2 }
$base = Read-JsonFile (Join-Path $RepoRoot 'Scenarios\stand_npc.json')
$kickAt = 3.0
$leg = @(12.0, 0.0)
# The way the foot moves as it strikes (x, y), unit.
$wayVectors = @{
    front   = @(0.0, -1.0)
    back    = @(0.0, 1.0)
    outside = @(-1.0, 0.0)
    inside  = @([Math]::Sqrt(0.5), -[Math]::Sqrt(0.5))
}

$trials = @()
foreach ($height in $heightList) {
    foreach ($way in $wayList) {
        if (-not $wayVectors.ContainsKey($way)) { Write-Output "SWEEP TABLE ERROR: unknown way '$way' (front, back, outside, inside)"; exit 2 }
        $v = $wayVectors[$way]
        foreach ($speed in $speedList) {
            $name = ('kick_{0:00}_{1}_{2:00}' -f $height, $way, ($speed * 10))
            $from = @([Math]::Round($leg[0] - 100.0 * $v[0], 2), [Math]::Round($leg[1] - 100.0 * $v[1], 2), $height)
            $to = @([Math]::Round($leg[0] + $ThroughCm * $v[0], 2), [Math]::Round($leg[1] + $ThroughCm * $v[1], 2), $height)
            $strikeS = [Math]::Round((100.0 + $ThroughCm) / 100.0 / $speed, 4)
            $kick = @([ordered]@{
                t        = $kickAt
                type     = 'effector'
                effector = 'foot_right'
                path     = @(
                    [ordered]@{ t = 0.0; location_cm = $from },
                    [ordered]@{ t = $strikeS; location_cm = $to },
                    [ordered]@{ t = [Math]::Round($strikeS + 0.4, 4); location_cm = $from }
                )
            })
            $scenario = [ordered]@{
                name       = $name
                duration_s = 9.0
                body       = $base.body
                events     = $kick
                expect     = [ordered]@{
                    max_energy_gain_j       = $MaxEnergyGainJ
                    max_joint_stretch_cm    = $MaxJointStretchCm
                    max_body_penetration_cm = $MaxPenetrationCm
                }
            }
            $file = Join-Path $scenarioDir "$name.json"
            Write-JsonFile $file $scenario
            $trials += [ordered]@{ name = $name; height = $height; way = $way; speed = $speed; file = $file; dir = (Join-Path $Out "runs\$name") }
        }
    }
}

$started = Get-Date
$jobs = @()
foreach ($trial in $trials) {
    $job = @{ File = $trial.file; Out = $trial.dir }
    if ($Tune) { $job.Tune = $Tune }
    $jobs += $job
}
Invoke-ScenarioBatch -Jobs $jobs -Parallel $Parallel
$seconds = [Math]::Round(((Get-Date) - $started).TotalSeconds, 1)

$results = @()
$missing = @()
foreach ($trial in $trials) {
    $run = Read-JsonFile (Join-Path $trial.dir 'metrics.json')
    if (-not $run -or -not $run.ok) { $missing += $trial.name; continue }
    $failed = @($run.checks | Where-Object { -not $_.pass } | ForEach-Object { $_.name })
    $steps = @($run.control.recovery_steps | Where-Object { $null -ne $_.landed_length_cm -and [double]$_.landed_length_cm -ge $StepMinCm })
    $fell = [bool]$run.metrics.fell
    $outcome = 'stood'
    if ($fell) { $outcome = 'fell' } elseif ($steps.Count -gt 0) { $outcome = 'stepped' }
    $results += [ordered]@{
        name          = $trial.name
        height_cm     = $trial.height
        way           = $trial.way
        speed_mps     = $trial.speed
        outcome       = $outcome
        steps         = $steps.Count
        knee_gives    = [int]$run.control.knee_gives
        knee_fells    = [int]$run.control.knee_fells
        sweep_fells   = [int]$run.control.sweep_fells
        foot_mps      = [double]$run.control.leg_comes_left_mps
        foot_impulse_ns = $run.effectors.contact_impulse_ns
        end_state     = $run.control.end_state
        energy_gain_j = $run.energy.max_gain_j
        joint_stretch_cm = $run.metrics.max_joint_stretch_cm
        command_jump_max_nm = Get-JsonPath $run 'control.pose.command_jump_max_nm'
        hash          = $run.hashes.bodies
        failed_checks = $failed
        pass          = ($failed.Count -eq 0)
    }
}
if ($missing.Count -gt 0) {
    Write-Output "SWEEP TABLE ERROR: $($missing.Count) of $($trials.Count) run(s) produced no result, first: $($missing[0])"
    exit 2
}
$notPassed = @($results | Where-Object { -not $_.pass })
$verdict = 'OK'
if ($notPassed.Count -gt 0) { $verdict = 'FAILED' }
$bySpeed = @()
foreach ($speed in $speedList) {
    $row = @($results | Where-Object { $_.speed_mps -eq $speed })
    $bySpeed += ('{0:0.#} m/s: {1} stood, {2} stepped, {3} fell' -f $speed, @($row | Where-Object { $_.outcome -eq 'stood' }).Count,
        @($row | Where-Object { $_.outcome -eq 'stepped' }).Count, @($row | Where-Object { $_.outcome -eq 'fell' }).Count)
}
$jumpMax = ($results | ForEach-Object { [double]$_.command_jump_max_nm } | Measure-Object -Maximum).Maximum
Write-Output ("SWEEP TABLE {0}: {1} kick(s) in {2} s; {3}; {4} break a limit; the largest command jump {5:N0} N*m" -f `
    $verdict, $results.Count, $seconds, ($bySpeed -join '; '), $notPassed.Count, $jumpMax)
Write-Output ('  {0,-22} {1,-8} {2,5} {3,7} {4,8} {5,-8} {6,9} {7,7} {8,7}  {9}' -f 'kick', 'way', 'cm', 'm/s', 'met m/s', 'outcome', 'foot N*s', 'steps', 'jump', 'verdict')
foreach ($r in $results) {
    $verdictText = 'pass'
    if (-not $r.pass) { $verdictText = 'FAIL: ' + ($r.failed_checks -join ', ') }
    Write-Output ('  {0,-22} {1,-8} {2,5:N0} {3,7:N1} {4,8:N1} {5,-8} {6,9:N1} {7,7} {8,7:N0}  {9}' -f $r.name, $r.way, $r.height_cm, $r.speed_mps, $r.foot_mps, $r.outcome,
        [double]$r.foot_impulse_ns, $r.steps, [double]$r.command_jump_max_nm, $verdictText)
}
$summary = [ordered]@{
    ok = ($notPassed.Count -eq 0); runs = $results.Count; seconds = $seconds; speeds_mps = $speedList; heights_cm = $heightList
    ways = $wayList; through_cm = $ThroughCm; tune = $Tune; step_min_cm = $StepMinCm; by_speed = $bySpeed; results = $results
}
$resultFile = Join-Path $Out 'kick_table.json'
Write-JsonFile $resultFile $summary
Write-Output "  result: $resultFile"
if ($notPassed.Count -gt 0) { exit 1 }
exit 0
