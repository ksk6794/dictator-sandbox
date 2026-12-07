# Takes hold of the standing NPC by one body after another and pulls, in several directions and at several
# speeds, and judges every pull by the criteria of M4's grab (docs/PRD.md): the grab's joint and the body's
# own joints are not pulled apart, the hand pulls with no more than its spring can give, and the body gains no
# energy that nobody put in.
#   powershell -ExecutionPolicy Bypass -File Tools\grab-pulls.ps1
#   ... -Bodies "lowerarm_l,hand_l"     bones of the bodies taken hold of
#   ... -Speeds "1,2,4"                 how fast the hand's target leaves, m/s
#   ... -Directions "left,front,up"     where it goes: left (+x), right, front (+y), back, up, down
#   ... -DistanceCm 60 -HoldS 1.5       how far, and how long the hand then stays there before it lets go
#   ... -Tune "name=value,..."          tuning overrides for every run
#   ... -CVars "name=value,..."         console variables for every run
#   ... -Out <dir>                      output directory (default Saved\Matrix\grab_pulls)
#
# Where a body's surface is, is measured, not assumed: a standing run gives each body's place, and a run with
# a hand of 20 N that is sent to the body's middle shows where that hand comes to rest against it. The pulls
# then press the open hand -PressCm into that place, close the grip and leave. An arm on the character's left
# (+x) is come to from the left, one on its right from the right, the trunk, the head and the legs from the front
# (beside a thigh hangs a hand, and the hand would be what is taken); a pull straight back into the body is left
# out, being a push. A pull that took hold of another body than the one it was sent to fails.
#
# Limits (each a parameter): the two points a grab holds together come no further apart than -MaxGrabStretchCm,
# no joint of the body stretches more than -MaxJointStretchCm, the grab's joint carries no more than
# -MaxMeanGrabForceN over the frames it holds (the hand's spring has a cap, and that is what a hand pulls with;
# the limit is for the spring's 300 N and does not follow a -Tune of effectors.hand.max_force_n) and no more than
# -MaxGrabForceN at the end of any one frame (a jolt: the spring's force and the hand's own mass thrown about;
# the engine keeps the force of a frame's last substep only), the body's energy rises by no more than
# -MaxEnergyGainJ. What the body did (stood, stepped, fell) and what the grip did (held, slipped, torn) are
# printed and not judged.
#
# The pull table (C28, C29; docs/PRD.md, M4's rest; the fourth window of 28 November 2026, decision 85): every pull's outcome is named
# as the push matrix names a push's (stood; held, a step was needed and none taken; stepped, a foot that left the floor and stood again
# -StepMinCm or more away, the controller's own steps whatever their length and its regroups not; fell), the shorter hops counted as
# shuffles, and the first foot's lift after the pull began (C29's step_lift_s, the grip closes 1 s into the hand's path). A line after
# the verdict gives the table: the outcomes by speed; C29's rule, no fall in a pull along the floor (left, right, front, back) at
# -AlongMaxMps or less, with the lifts' times against its 0.20 to 0.45 s; C28's fast row (the fastest speed asked for), what fell, by
# body and direction (the owner sets which directions it is to fell in). The rule fails the run only with -Enforce; otherwise it is
# printed, as the table is a measure until R4's body (decision 4).
#
#   ... -StepMinCm 10 -AlongMaxMps 1 -Enforce   the table's step length, C29's speed, and the rule made part of the verdict
#
# Prints one row per pull, writes <Out>\grab_pulls.json. Exit code: 0 every pull passes, 1 one does not,
# 2 a run produced no result.
param(
    [string]$Bodies = 'lowerarm_l,hand_l,upperarm_l,head,spine_04,thigh_l,calf_l',
    [string]$Speeds = '1,2,4',
    [string]$Directions = 'left,front,back,up,down',
    [double]$DistanceCm = 60.0,
    [double]$HoldS = 1.5,
    [double]$PressCm = 1.5,
    [int]$Parallel = 8,
    [string]$Tune,
    [string]$CVars,
    [string]$Out,
    [double]$MaxGrabStretchCm = 3.0,
    [double]$MaxJointStretchCm = 3.0,
    [double]$MaxGrabForceN = 600.0,
    [double]$MaxMeanGrabForceN = 315.0,
    [double]$MaxEnergyGainJ = 40.0,
    [double]$StepMinCm = 10.0,
    [double]$AlongMaxMps = 1.0,
    [switch]$Enforce
)
. "$PSScriptRoot\common.ps1"

if (-not $Out) { $Out = Join-Path $RepoRoot 'Saved\Matrix\grab_pulls' }
$Out = [System.IO.Path]::GetFullPath($Out)
if (Test-Path $Out) { Remove-Item $Out -Recurse -Force }
$scenarioDir = Join-Path $Out 'scenarios'
New-Item -ItemType Directory -Force $scenarioDir | Out-Null

$culture = [System.Globalization.CultureInfo]::InvariantCulture
$speedList = @($Speeds.Split(',') | ForEach-Object { [double]::Parse($_.Trim(), $culture) } | Sort-Object)
$bodyList = @($Bodies.Split(',') | ForEach-Object { $_.Trim() } | Select-Object -Unique)
$ways = [ordered]@{ left = @(1.0, 0.0, 0.0); right = @(-1.0, 0.0, 0.0); front = @(0.0, 1.0, 0.0); back = @(0.0, -1.0, 0.0); up = @(0.0, 0.0, 1.0); down = @(0.0, 0.0, -1.0) }
$wayList = @($Directions.Split(',') | ForEach-Object { $_.Trim() } | Select-Object -Unique)
foreach ($way in $wayList) {
    if (-not $ways.Contains($way)) { Write-Output "GRAB PULLS ERROR: '$way' is no direction (left, right, front, back, up, down)"; exit 2 }
}
if ($HoldS -lt 0.1) { Write-Output 'GRAB PULLS ERROR: -HoldS has to be 0.1 s or more (a path needs keys at increasing times)'; exit 2 }
if (@($speedList | Where-Object { $_ -lt 0.1 }).Count -gt 0) { Write-Output 'GRAB PULLS ERROR: a speed has to be 0.1 m/s or more'; exit 2 }
# A run is named by its speed in tenths of a metre a second: two speeds that round to the same tenth would be one run.
$tenths = @($speedList | ForEach-Object { [int][Math]::Round($_ * 10.0) })
if (@($tenths | Select-Object -Unique).Count -ne $tenths.Count) { Write-Output 'GRAB PULLS ERROR: the speeds have to differ by 0.1 m/s or more'; exit 2 }
if ($DistanceCm -lt 1.0) { Write-Output 'GRAB PULLS ERROR: -DistanceCm has to be 1 cm or more'; exit 2 }
$base = Read-JsonFile (Join-Path $RepoRoot 'Scenarios\stand_npc.json')
$startTime = 3.0
# The grip closes 1 s into the hand's path (its keys below) and the pull begins.
$pullStartS = $startTime + 1.0
# C29's lift (decision 464): a foot off the floor this many frames running, 0.044 s, not a single frame's unloading (a fixed share of
# the measure, not a tuning value).
$FootOffFrames = 4
$started = Get-Date

function Add-Vector($a, $b, $scale) { return @(($a[0] + $b[0] * $scale), ($a[1] + $b[1] * $scale), ($a[2] + $b[2] * $scale)) }
function Format-Point($p) { return @([Math]::Round($p[0], 2), [Math]::Round($p[1], 2), [Math]::Round($p[2], 2)) }
function Join-Tune($first, $second) {
    if ($first -and $second) { return "$first,$second" }
    if ($first) { return $first }
    return $second
}
function New-HandEvent($keys) {
    return [ordered]@{ t = $startTime; type = 'effector'; effector = 'hand_right'; path = $keys }
}
function New-Key($time, $point, $grip) {
    return [ordered]@{ t = [Math]::Round($time, 4); location_cm = (Format-Point $point); grip = $grip }
}

# Where every body is while the character stands.
$standDir = Join-Path $Out 'runs\stand'
$standFile = Join-Path $scenarioDir 'grab_stand.json'
Write-JsonFile $standFile ([ordered]@{ name = 'grab_stand'; duration_s = 4.0; body = $base.body; events = @(); expect = [ordered]@{ fell = $false } })
$standJob = @{ File = $standFile; Out = $standDir }
if ($Tune) { $standJob.Tune = $Tune }
if ($CVars) { $standJob.CVars = $CVars }
Invoke-ScenarioBatch -Jobs @($standJob) -Parallel 1
$stand = Read-JsonFile (Join-Path $standDir 'metrics.json')
if (-not $stand -or -not $stand.ok) { Write-Output 'GRAB PULLS ERROR: the standing run produced no result'; exit 2 }
$spawn = @(0.0, 0.0, 0.0)
if ($base.body.location_cm) { $spawn = @([double]$base.body.location_cm[0], [double]$base.body.location_cm[1], [double]$base.body.location_cm[2]) }
$places = @{}
foreach ($entry in $stand.body.bodies) {
    $places[[string]$entry.bone] = @(($spawn[0] + [double]$entry.final_location_cm[0]), ($spawn[1] + [double]$entry.final_location_cm[1]), ($spawn[2] + [double]$entry.final_location_cm[2]))
}
foreach ($body in $bodyList) {
    if (-not $places.ContainsKey($body)) { Write-Output "GRAB PULLS ERROR: the character has no body '$body'"; exit 2 }
}

# Where a hand comes to rest against each body: a hand of 20 N sent to the body's middle.
$probes = @()
foreach ($body in $bodyList) {
    $middle = $places[$body]
    $side = 'front'
    if ($body -match '(arm|hand|clavicle)_l$') { $side = 'left' } elseif ($body -match '(arm|hand|clavicle)_r$') { $side = 'right' }
    $from = $ways[$side]
    $name = "grab_probe_$body"
    $file = Join-Path $scenarioDir "$name.json"
    $keys = @((New-Key 0.0 (Add-Vector $middle $from 45.0) 0), (New-Key 0.8 $middle 0))
    Write-JsonFile $file ([ordered]@{ name = $name; duration_s = 6.0; body = $base.body; events = @((New-HandEvent $keys)); expect = [ordered]@{ fell = $false } })
    $probes += [ordered]@{ body = $body; side = $side; from = $from; file = $file; dir = (Join-Path $Out "runs\$name") }
}
$probeJobs = @()
foreach ($probe in $probes) {
    $job = @{ File = $probe.file; Out = $probe.dir; Tune = (Join-Tune $Tune 'effectors.hand.max_force_n=20') }
    if ($CVars) { $job.CVars = $CVars }
    $probeJobs += $job
}
Invoke-ScenarioBatch -Jobs $probeJobs -Parallel $Parallel
foreach ($probe in $probes) {
    $run = Read-JsonFile (Join-Path $probe.dir 'metrics.json')
    $hand = $null
    if ($run -and $run.ok) { $hand = $run.effectors.list.hand_right }
    if (-not $hand -or [double]$hand.contact_frames -le 0) { Write-Output "GRAB PULLS ERROR: the probing hand did not come to rest against '$($probe.body)'"; exit 2 }
    $probe.surface = @([double]$hand.final_location_cm[0], [double]$hand.final_location_cm[1], [double]$hand.final_location_cm[2])
}

$trials = @()
foreach ($probe in $probes) {
    foreach ($way in $wayList) {
        $toward = $ways[$way]
        # A pull straight back into the body is a push.
        if (($toward[0] * $probe.from[0] + $toward[1] * $probe.from[1] + $toward[2] * $probe.from[2]) -lt -0.5) { continue }
        foreach ($speed in $speedList) {
            # The speed in tenths of a metre a second: 0.5 and 1 m/s must not share a name.
            $name = ('grab_{0}_{1}_{2:000}' -f $probe.body, $way, [int][Math]::Round($speed * 10.0))
            $touch = Add-Vector $probe.surface $probe.from (-$PressCm)
            $away = Add-Vector $touch $toward $DistanceCm
            $travelS = $DistanceCm / ($speed * 100.0)
            $keys = @(
                (New-Key 0.0 (Add-Vector $probe.surface $probe.from 45.0) 0),
                (New-Key 0.5 $touch 0),
                (New-Key 0.9 $touch 0),
                (New-Key 1.0 $touch 1),
                (New-Key (1.0 + $travelS) $away 1),
                (New-Key (1.0 + $travelS + $HoldS) $away 1),
                (New-Key (1.1 + $travelS + $HoldS) $away 0),
                (New-Key (1.6 + $travelS + $HoldS) (Add-Vector $away $probe.from 40.0) 0))
            $scenario = [ordered]@{
                name       = $name
                duration_s = [Math]::Round($startTime + 1.6 + $travelS + $HoldS + 3.0, 2)
                body       = $base.body
                events     = @([ordered]@{ t = 0.0; type = 'console'; command = 'Sandbox.Tune effectors.hand.grab=1' }, (New-HandEvent $keys))
                expect     = [ordered]@{
                    effector_grabs       = 1
                    max_grab_stretch_cm  = $MaxGrabStretchCm
                    max_joint_stretch_cm = $MaxJointStretchCm
                    max_grab_force_n     = $MaxGrabForceN
                    max_energy_gain_j    = $MaxEnergyGainJ
                }
            }
            $file = Join-Path $scenarioDir "$name.json"
            Write-JsonFile $file $scenario
            $trials += [ordered]@{ name = $name; body = $probe.body; way = $way; speed = $speed; file = $file; dir = (Join-Path $Out "runs\$name") }
        }
    }
}

if ($trials.Count -eq 0) { Write-Output 'GRAB PULLS ERROR: no pull is left: every direction asked for is a push for the bodies asked for'; exit 2 }
# The rule judges the pulls along the floor at -AlongMaxMps or less: with none left it would pass on nothing.
if ($Enforce -and @($trials | Where-Object { @('left', 'right', 'front', 'back') -contains $_.way -and $_.speed -le $AlongMaxMps + 1e-9 }).Count -eq 0) {
    Write-Output "GRAB PULLS ERROR: -Enforce judges the pulls along the floor (left, right, front, back) at $AlongMaxMps m/s or less, and none is left (a pull back into a body is a push)"; exit 2
}
$jobs = @()
foreach ($trial in $trials) {
    $job = @{ File = $trial.file; Out = $trial.dir }
    if ($Tune) { $job.Tune = $Tune }
    if ($CVars) { $job.CVars = $CVars }
    $jobs += $job
}
Invoke-ScenarioBatch -Jobs $jobs -Parallel $Parallel
$seconds = [Math]::Round(((Get-Date) - $started).TotalSeconds, 1)

$results = @()
$missing = @()
foreach ($trial in $trials) {
    $run = Read-JsonFile (Join-Path $trial.dir 'metrics.json')
    if (-not $run -or -not $run.ok) { $missing += $trial.name; continue }
    $hand = $run.effectors.list.hand_right
    $failed = @($run.checks | Where-Object { -not $_.pass } | ForEach-Object { $_.name })
    if ([double]$hand.grabs -ge 1 -and [string]$hand.last_grabbed -ne $trial.body) { $failed += "took_$($hand.last_grabbed)" }
    if ($null -ne $hand.mean_grab_force_n -and [double]$hand.mean_grab_force_n -gt $MaxMeanGrabForceN) { $failed += 'mean_grab_force_n' }
    $bodyDid = 'stood'
    if ([bool]$run.metrics.fell) { $bodyDid = 'fell' } elseif ([double]$run.control.step_count -gt 0) { $bodyDid = "stepped $($run.control.step_count)" }
    # The pull table: the outcome as the push matrix names it (Tools\push-matrix.ps1, "Steps, measured from outside").
    $flights = @($run.control.steps | Where-Object { $null -ne $_ })
    $stepCount = @($flights | Where-Object { [double]$_.length_cm -ge $StepMinCm }).Count
    $shuffleCount = $flights.Count - $stepCount
    $own = @($run.control.recovery_steps | Where-Object { $null -ne $_ })
    $regroupLong = @($own | Where-Object { $_.regroup -and [double]$_.landed_length_cm -ge $StepMinCm }).Count
    $ownCount = @($own | Where-Object { -not $_.regroup }).Count
    $stepCount = [Math]::Max([Math]::Max($stepCount - $regroupLong, 0), $ownCount)
    $stepNeeded = 0
    if ($null -ne $run.control.balance.step_needed_frames) { $stepNeeded = [int]$run.control.balance.step_needed_frames }
    $outcome = 'stood'
    if ([bool]$run.metrics.fell) { $outcome = 'fell' } elseif ($stepCount -gt 0) { $outcome = 'stepped' } elseif ($stepNeeded -gt 0) { $outcome = 'held' }
    # C29: the first foot that leaves the floor after the grip closed and the pull began.
    $lifts = @($flights | Where-Object { [double]$_.lift_t -ge $pullStartS } | ForEach-Object { [double]$_.lift_t - $pullStartS } | Sort-Object)
    $liftS = if ($lifts.Count -gt 0) { [Math]::Round($lifts[0], 3) } else { $null }
    # C29 (decision 464): the first foot off the floor for FootOffFrames frames or more after the pull began, read from the run's
    # series.csv (a foot that carries nothing): a short step the steps from outside do not count (under 0.1 s in the air) is a lift.
    $footOffS = $null
    $seriesPath = Join-Path $trial.dir 'series.csv'
    if (Test-Path $seriesPath) {
        $offRun = @(0, 0)
        foreach ($row in (Import-Csv $seriesPath)) {
            $rowT = [double]$row.t
            if ($rowT -lt $pullStartS - 1e-6) { continue }
            $offRun[0] = if ([double]$row.foot_left_n -le 0) { $offRun[0] + 1 } else { 0 }
            $offRun[1] = if ([double]$row.foot_right_n -le 0) { $offRun[1] + 1 } else { 0 }
            if ($offRun[0] -ge $FootOffFrames -or $offRun[1] -ge $FootOffFrames) { $footOffS = [Math]::Round($rowT - $pullStartS - ($FootOffFrames - 1) / 90.0, 3); break }
        }
    }
    $gripDid = 'held'
    if ([double]$hand.grabs -lt 1) { $gripDid = 'no grab' }
    elseif ([double]$hand.grab_overloads -gt 0) { $gripDid = 'torn' }
    elseif ([double]$hand.grab_slips -gt 0) { $gripDid = 'slipped' }
    elseif ([double]$hand.grabs_lost -gt 0) { $gripDid = 'lost' }
    $results += [ordered]@{
        name                = $trial.name
        body                = $trial.body
        way                 = $trial.way
        speed_mps           = $trial.speed
        grabbed             = [string]$hand.last_grabbed
        body_did            = $bodyDid
        outcome             = $outcome
        steps               = $stepCount
        shuffles            = $shuffleCount
        step_lift_s         = $liftS
        foot_off_s          = $footOffS
        # C28: the held body went 10 cm the hand's way this long before the chest went 5 cm (null where either never went that far).
        arm_lead_s          = $(if ($hand.grab_lead -and $null -ne $hand.grab_lead.arm_lead_s) { [Math]::Round([double]$hand.grab_lead.arm_lead_s, 3) } else { $null })
        com_margin_min_cm   = $run.control.balance.com_margin_min_cm
        end_state           = $run.control.end_state
        grip_did            = $gripDid
        grab_frames         = $hand.grab_frames
        grab_force_n        = $hand.max_grab_force_n
        grab_force_mean_n   = $hand.mean_grab_force_n
        grab_stretch_cm     = $hand.max_grab_stretch_cm
        joint_stretch_cm    = $run.metrics.max_joint_stretch_cm
        worst_joint         = $run.metrics.worst_joint
        joint_speed_rads    = $run.metrics.max_joint_speed_rads
        fastest_joint       = $run.metrics.fastest_joint
        limit_violation_deg = $run.metrics.max_joint_limit_violation_deg
        limit_joint         = $run.metrics.worst_limit_joint
        body_speed_mps      = $run.metrics.max_body_speed_mps
        energy_gain_j       = $run.energy.max_gain_j
        pelvis_drift_cm     = $run.metrics.max_pelvis_drift_cm
        hash                = $run.hashes.bodies
        failed_checks       = $failed
        pass                = ($failed.Count -eq 0)
    }
}
if ($missing.Count -gt 0) {
    Write-Output "GRAB PULLS ERROR: $($missing.Count) of $($trials.Count) run(s) produced no result, first: $($missing[0])"
    exit 2
}

$notPassed = @($results | Where-Object { -not $_.pass })
function Get-Largest($field) {
    return [double](($results | Sort-Object { [double]$_[$field] } -Descending | Select-Object -First 1)[$field])
}
$verdict = 'OK'
if ($notPassed.Count -gt 0) { $verdict = 'FAILED' }
$fellCount = @($results | Where-Object { $_.body_did -eq 'fell' }).Count
$slipCount = @($results | Where-Object { $_.grip_did -eq 'slipped' }).Count
$tornCount = @($results | Where-Object { $_.grip_did -eq 'torn' }).Count
Write-Output ("GRAB PULLS {0}: {1} of {2} pull(s) pass in {3} s; the grab's joint stretched {4:N3} cm at most and carried {5:N0} N on average at most ({6:N0} N in one frame), the body's joints {7:N2} cm, most energy gained {8:N1} J; {9} fell, {10} grip(s) slipped, {11} torn" -f `
    $verdict, ($results.Count - $notPassed.Count), $results.Count, $seconds, (Get-Largest 'grab_stretch_cm'), (Get-Largest 'grab_force_mean_n'), (Get-Largest 'grab_force_n'),
    (Get-Largest 'joint_stretch_cm'), (Get-Largest 'energy_gain_j'), $fellCount, $slipCount, $tornCount)

# The pull table (decision 85): the outcomes by speed, C29's rule on the pulls along the floor, C28's fast row.
$bySpeed = foreach ($speed in $speedList) {
    $row = @($results | Where-Object { [double]$_.speed_mps -eq $speed })
    '{0:0.#} m/s: {1} stood, {2} held, {3} stepped, {4} fell' -f $speed, @($row | Where-Object { $_.outcome -eq 'stood' }).Count, @($row | Where-Object { $_.outcome -eq 'held' }).Count,
        @($row | Where-Object { $_.outcome -eq 'stepped' }).Count, @($row | Where-Object { $_.outcome -eq 'fell' }).Count
}
$along = @($results | Where-Object { @('left', 'right', 'front', 'back') -contains $_.way -and [double]$_.speed_mps -le $AlongMaxMps + 1e-9 })
$alongFell = @($along | Where-Object { $_.outcome -eq 'fell' })
$alongLifts = [double[]]@($along | Where-Object { $null -ne $_.step_lift_s } | ForEach-Object { [double]$_.step_lift_s })
$alongMedian = Get-Median $alongLifts
$fastest = ($speedList | Measure-Object -Maximum).Maximum
$fastFell = @($results | Where-Object { [double]$_.speed_mps -eq $fastest -and $_.outcome -eq 'fell' } | ForEach-Object { "$($_.body) $($_.way)" })
# C28: in the fast row, by how much the held body went 10 cm the hand's way before the chest went 5 cm, for the limbs (not the chest).
$fastLimbs = @($results | Where-Object { [double]$_.speed_mps -eq $fastest -and $_.body -ne 'spine_04' -and $null -ne $_.arm_lead_s })
$fastLeads = [double[]]@($fastLimbs | ForEach-Object { [double]$_.arm_lead_s })
$fastLeadMedian = Get-Median $fastLeads
$tablePass = $alongFell.Count -eq 0
Write-Output ("PULL TABLE {0}: {1}; C29, along the floor at {2:0.#} m/s or less: {3} of {4} fell (none allowed), a foot lifted in {5} at {6} s in the median ({7} within 0.20 to 0.45 s); C28, the {8:0.#} m/s row: {9} fell{10}, the held limb ahead of the chest by {11} s in the median of {12} (it led in {13})" -f `
    $(if ($tablePass) { 'OK' } else { 'FAILED' }), ($bySpeed -join '; '), $AlongMaxMps, $alongFell.Count, $along.Count, $alongLifts.Count,
    $(if ($null -ne $alongMedian) { '{0:N2}' -f $alongMedian } else { '-' }), @($alongLifts | Where-Object { $_ -ge 0.20 -and $_ -le 0.45 }).Count,
    $fastest, $fastFell.Count, $(if ($fastFell.Count -gt 0) { ' (' + ($fastFell -join ', ') + ')' } else { '' }),
    $(if ($null -ne $fastLeadMedian) { '{0:N3}' -f $fastLeadMedian } else { '-' }), $fastLeads.Count, @($fastLeads | Where-Object { $_ -gt 0 }).Count)
if (-not $tablePass) { Write-Output ('  fell along the floor: ' + (($alongFell | ForEach-Object { $_.name }) -join ', ')) }
Write-Output ('  {0,-11} {1,-6} {2,4}  {3,-10} {4,-8} {5,-9} {6,8} {7,-16} {8,-20} {9,-18} {10,6} {11,6}  {12}' -f `
    'body', 'way', 'm/s', 'body', 'grip', 'N mean/max', 'grab cm', 'joints cm', 'fastest rad/s', 'past limit deg', 'm/s', 'gain J', 'verdict')
foreach ($r in $results) {
    $verdictText = 'pass'
    if (-not $r.pass) { $verdictText = 'FAIL: ' + ($r.failed_checks -join ', ') }
    Write-Output ('  {0,-11} {1,-6} {2,4:0.#}  {3,-10} {4,-8} {5,-9} {6,8:N3} {7,-16} {8,-20} {9,-18} {10,6:N1} {11,6:N1}  {12}' -f `
        $r.body, $r.way, $r.speed_mps, $(if ($r.outcome -eq 'stepped') { "stepped $($r.steps)" } else { $r.outcome }), $r.grip_did, ('{0:N0}/{1:N0}' -f [double]$r.grab_force_mean_n, [double]$r.grab_force_n), [double]$r.grab_stretch_cm,
        ('{0:N2} {1}' -f [double]$r.joint_stretch_cm, $r.worst_joint),
        ('{0:N1} {1}' -f [double]$r.joint_speed_rads, $r.fastest_joint),
        ('{0:N1} {1}' -f [double]$r.limit_violation_deg, $r.limit_joint),
        [double]$r.body_speed_mps, [double]$r.energy_gain_j, $verdictText)
}

$summary = [ordered]@{
    ok          = ($notPassed.Count -eq 0) -and (-not $Enforce -or $tablePass)
    runs        = $results.Count
    seconds     = $seconds
    bodies      = $bodyList
    speeds_mps  = $speedList
    directions  = $wayList
    distance_cm = $DistanceCm
    hold_s      = $HoldS
    press_cm    = $PressCm
    tune        = $Tune
    cvars       = $CVars
    limits      = [ordered]@{
        max_grab_stretch_cm = $MaxGrabStretchCm; max_joint_stretch_cm = $MaxJointStretchCm
        max_grab_force_n = $MaxGrabForceN; max_mean_grab_force_n = $MaxMeanGrabForceN; max_energy_gain_j = $MaxEnergyGainJ
    }
    surfaces    = @($probes | ForEach-Object { [ordered]@{ body = $_.body; from = $_.side; hand_rests_at_cm = (Format-Point $_.surface) } })
    table       = [ordered]@{
        ok = $tablePass; enforced = [bool]$Enforce; step_min_cm = $StepMinCm; along_max_mps = $AlongMaxMps; by_speed = @($bySpeed)
        along_runs = $along.Count; along_fell = @($alongFell | ForEach-Object { $_.name }); along_lifts = $alongLifts.Count; along_lift_median_s = $alongMedian
        fastest_mps = $fastest; fastest_fell = @($fastFell)
    }
    results     = $results
}
$resultFile = Join-Path $Out 'grab_pulls.json'
Write-JsonFile $resultFile $summary
Write-Output "  result: $resultFile"

if ($notPassed.Count -gt 0) { exit 1 }
if ($Enforce -and -not $tablePass) { exit 1 }
exit 0
