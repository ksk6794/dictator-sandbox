# Pushes the standing NPC with every combination of impulse, body and direction, several runs at a time,
# names the outcome of each push and judges it against the owner's outcome table: M3's (docs/PRD.md) with decision
# 96's row of 30 N*s, a push into the upper trunk stepped off (the living body's legs, L2; since 29 November 2026).
#   powershell -ExecutionPolicy Bypass -File Tools\push-matrix.ps1
#   ... -Impulses "10,30,80,200"                             newton-seconds
#   ... -Bodies "head,spine_04,pelvis,thigh_l,thigh_r"    bones of the bodies to push
#   ... -Directions 8                                        evenly spaced horizontal directions
#   ... -PushSeconds 0.1                                     time over which each impulse is delivered; 0 is a single blow
#   ... -Enforce "10,30,80,200"                                impulses whose rows are judged; the others are reported only
#   ... -Rules m2                                            the M2 gate instead: who fell, nothing else
#   ... -Rules m3                                            M3's own table, as it was until L2: 30 N*s into the chest
#                                                            is stood, but backward (for the body before L2's switches)
#   ... -Parallel 8                                          scenario processes at a time
#   ... -Tune "name=value,..."                               tuning overrides for every run
#   ... -StepMinCm 10                                        how far a foot has to travel in the air to count as a step
#   ... -Out <dir>                                           output directory (default Saved\Matrix\push)
#   ... -MaxJointStretchCm 2                                 the joint stretch every run is held to (default 2 cm)
#
# A direction is the way the push moves the body, as an angle in the floor plane: 0 is toward the
# character's left (+x), 90 forward (+y), 180 to its right, 270 backward. "Backward" in the table is 225, 270
# and 315; the other five directions are forward and sideways.
#
# The outcome of a push, from the run's own result:
#   fell     the body fell (metrics.fell)
#   stepped  it stayed up and made at least one step: a foot that left the floor and stood again -StepMinCm (10 cm)
#            or more away (control.steps), less the steps that only brought the feet back together afterwards
#            (control.recovery_steps[].regroup); a step the controller made counts whatever its length. A foot that
#            hops less than that is a shuffle: counted for each row, judged by nothing. With 5 cm, the run's own
#            least, one recovery step read as two wherever the other foot hopped 5 or 6 cm as the first landed
#   held     it stayed up without a step although its capture point needed one (control.balance.step_needed_frames):
#            the balance assist held it. A failure in every cell (below; -Rules m2 judges falls only).
#   stood    it stayed up without a step and never needed one
#
# The table (owner's decision after M3 part 1), with the M2 rules for the smallest and the largest impulse:
#   10 N*s   stood
#   30 N*s   never a fall; forward and sideways: stood; backward, and any push on the head: stood or one step
#   80 N*s   trunk (spine_04, pelvis): stepped, and backward also fell; head and thighs: stepped or fell; anywhere
#            stood if a step was never needed (the capture point stayed within reach of the ankles)
#   200 N*s  chest and head: fell; pelvis and thighs: fell or stepped (the body runs the push off)
# -Rules l2, the default since L2 (decision 96, 29 November 2026), changes the row of 30 N*s alone: the chest and the upper
# back, struck from the front, from behind or on a diagonal, must be stepped off with one step for balance (the foot that
# follows is a regrouping step and is not counted); struck from a side, and the head, stand or step with two at most
# (reported, not judged by the decision); the rest as above. The row of 80 N*s is judged as above, by outcome and not by
# the count of steps (C45's "one or two steps" is a proposal and is not judged). -Rules m3 is the table above as it is.
# "held" is a failure in every cell: the assist held a body that needed a step.
# Mirror-image pushes (left thigh from the left against right thigh from the right) that end differently are listed
# and counted, not judged (owner's decision during part 4): where the table allows one outcome a difference breaks the
# table anyway, and where it allows a step or a fall, or a capture point lands at the threshold of a step, the outcome
# is chaotic and a mirror rule judged luck. Every run must pass its own checks (no NaN, joint stretch within the limit).
# R4's step bound (decisions 127, 128, 150, 451, 573) is counted and listed, not judged: at 80 N*s into the chest or the pelvis two
# steps at most, at 30 N*s on the head one; a fall is over it (matrix.json, r4_step_bound).
#
# Prints one row per body and direction, writes <Out>\matrix.json. Exit code: 0 no judged rule is broken,
# 1 a rule is broken, 2 a run produced no result.
param(
    [string]$Impulses = '10,30,80,200',
    [string]$Bodies = 'head,spine_04,pelvis,thigh_l,thigh_r',
    [int]$Directions = 8,
    [double]$PushSeconds = 0,
    [string]$Enforce = '10,30,80,200',
    [ValidateSet('l2', 'm3', 'm2')][string]$Rules = 'l2',
    [int]$Parallel = 8,
    [string]$Tune,
    [string]$Out,
    [double]$MaxJointStretchCm = 2.0,
    [double]$StepMinCm = 10.0
)
. "$PSScriptRoot\common.ps1"

if (-not $Out) { $Out = Join-Path $RepoRoot 'Saved\Matrix\push' }
$Out = Initialize-MatrixFolder $Out

$culture = [System.Globalization.CultureInfo]::InvariantCulture
$impulseList = @($Impulses.Split(',') | ForEach-Object { [double]::Parse($_.Trim(), $culture) } | Sort-Object)
# A run is named by its impulse in whole N*s: two impulses that round to the same would be one run.
$named = @($impulseList | ForEach-Object { '{0:000}' -f $_ })
if (@($named | Select-Object -Unique).Count -ne $named.Count) { Write-Output 'PUSH MATRIX ERROR: the impulses have to round to different whole N*s (a run is named by it)'; exit 2 }
$enforced = @($Enforce.Split(',') | Where-Object { $_.Trim() } | ForEach-Object { [double]::Parse($_.Trim(), $culture) })
$bodyList = @($Bodies.Split(',') | ForEach-Object { $_.Trim() })
$base = Read-JsonFile (Join-Path $RepoRoot 'Scenarios\stand_npc.json')
$pushTime = 2.0

function Get-MirrorBody([string]$Body) {
    if ($Body.EndsWith('_l')) { return $Body.Substring(0, $Body.Length - 2) + '_r' }
    if ($Body.EndsWith('_r')) { return $Body.Substring(0, $Body.Length - 2) + '_l' }
    return $Body
}

function Test-Backward([double]$Angle) { return ($Angle -gt 200.0 -and $Angle -lt 340.0) }

# The outcomes the table allows for one push, and whether a "held" there stands for a step to come.
function Get-Allowed([string]$Body, [double]$Angle, [double]$Impulse) {
    $isHead = ($Body -eq 'neck_01' -or $Body -eq 'head')
    $isTrunk = ($Body -eq 'spine_04' -or $Body -eq 'pelvis' -or $Body -like 'spine_*')
    $backward = Test-Backward $Angle
    if ($Impulse -le 10) { return @{ classes = @('stood'); max_steps = 0 } }
    if ($Rules -eq 'l2' -and $Impulse -ge 25 -and $Impulse -le 30) {
        # Decision 96 (29 November 2026), the row of 30 N*s (from balance.chosen_step_from_ns, 25, up). The owner's own:
        # a push into the upper trunk is stepped off with one step for balance (the foot that follows it, decision 97, is
        # a regrouping step and is not counted here, as no regrouping step is). Judged so for the chest and the upper
        # back struck from the front, from behind and on the diagonals. Reported and not judged, by the plan: the upper
        # trunk struck straight from a side, and the head (FR-64: a half-step back after 20 N*s into the face can be
        # made): whatever they do short of a fall passes, with two steps at most. The pelvis is not stepped off; a thigh
        # is as M3 had it.
        $isUpper = ($Body -eq 'spine_04' -or $Body -eq 'spine_05' -or $Body -like 'clavicle_*')
        $fromSide = ([Math]::Abs([Math]::Cos($Angle * [Math]::PI / 180.0)) -gt 0.9)
        if ($isUpper -and -not $fromSide) { return @{ classes = @('stepped'); max_steps = 1 } }
        if ($isUpper -or $isHead) { return @{ classes = @('stood', 'stepped'); max_steps = 2 } }
        if ($backward) { return @{ classes = @('stood', 'stepped'); max_steps = 1 } }
        return @{ classes = @('stood'); max_steps = 0 }
    }
    if ($Impulse -le 30) {
        if ($backward -or $isHead) { return @{ classes = @('stood', 'stepped'); max_steps = 1 } }
        return @{ classes = @('stood'); max_steps = 0 }
    }
    if ($Impulse -le 80) {
        # Standing without a step is allowed only if a step was never needed ("stood"): a body that needed one and
        # stood all the same ("held") was held by the assist (owner's decision during part 4).
        if ($isTrunk -and -not $backward) { return @{ classes = @('stood', 'stepped'); max_steps = 99 } }
        return @{ classes = @('stood', 'stepped', 'fell'); max_steps = 99 }
    }
    # A push near the centre of mass sends the body off without turning it over: it may run the push off (owner's
    # go-ahead for the audit of November 2026: the body always tries to step). On the chest or the head it falls.
    if ($Body -eq 'pelvis' -or $Body -like 'thigh_*') { return @{ classes = @('stepped', 'fell'); max_steps = 99 } }
    return @{ classes = @('fell'); max_steps = 0 }
}

# The table's axes: the body, the direction, the impulse (AQ-33); one trial a cell.
$angleList = @(for ($d = 0; $d -lt $Directions; $d++) { 360.0 * $d / $Directions })
$trials = @()
foreach ($cell in (Get-MatrixCells @(@{ name = 'body'; values = $bodyList }, @{ name = 'angle'; values = $angleList }, @{ name = 'impulse'; values = $impulseList }))) {
    $radians = $cell.angle * [Math]::PI / 180.0
    $event = [ordered]@{
        t          = $pushTime
        type       = 'impulse'
        body       = $cell.body
        impulse_ns = $cell.impulse
        direction  = @([Math]::Round([Math]::Cos($radians), 6), [Math]::Round([Math]::Sin($radians), 6), 0)
    }
    if ($PushSeconds -gt 0) { $event.duration_s = $PushSeconds }
    $trials += Add-MatrixTrial -Out $Out -Fields $cell -Scenario ([ordered]@{
        name       = ('push_{0}_{1:000}_{2:000}' -f $cell.body, $cell.angle, $cell.impulse)
        duration_s = 8.0
        body       = $base.body
        events     = @($event)
        expect     = [ordered]@{ max_joint_stretch_cm = $MaxJointStretchCm }
    })
}

# Run them, $Parallel at a time. Every scenario process is independent and uses a fixed timestep, so
# running side by side does not change any result.
$seconds = Invoke-MatrixTrials -Trials $trials -Tune $Tune -Parallel $Parallel

# Collect.
$results = @()
$missing = @()
foreach ($trial in $trials) {
    $runMetrics = Read-JsonFile (Join-Path $trial.dir 'metrics.json')
    if (-not $runMetrics -or -not $runMetrics.ok) { $missing += $trial.name; continue }
    $failedChecks = @($runMetrics.checks | Where-Object { -not $_.pass } | ForEach-Object { $_.name })
    $fell = [bool]$runMetrics.metrics.fell
    # Steps, measured from outside: a foot that left the floor and stood again -StepMinCm or more away. The run's
    # own record starts at 5 cm, and a foot that hops 5 or 6 cm as the other one lands is a shuffle, not a step
    # (owner's decision, 24 November 2026): shuffles are counted beside the steps and judged by nothing.
    $flights = @($runMetrics.control.steps | Where-Object { $null -ne $_ })
    $stepCount = @($flights | Where-Object { [double]$_.length_cm -ge $StepMinCm }).Count
    $shuffleCount = $flights.Count - $stepCount
    # A step that only brought the feet back together after the body had its balance again is not a step the push
    # cost: the controller's own record names those (control.recovery_steps[].regroup).
    $own = @($runMetrics.control.recovery_steps | Where-Object { $null -ne $_ })
    $regroupLong = @($own | Where-Object { $_.regroup -and [double]$_.landed_length_cm -ge $StepMinCm }).Count
    $ownCount = @($own | Where-Object { -not $_.regroup }).Count
    # A step the controller made counts whatever its length: a body that answered with a short step was not held.
    $stepCount = [Math]::Max([Math]::Max($stepCount - $regroupLong, 0), $ownCount)
    $stepNeeded = 0
    if ($null -ne $runMetrics.control.balance.step_needed_frames) { $stepNeeded = [int]$runMetrics.control.balance.step_needed_frames }
    $outcome = 'stood'
    if ($fell) { $outcome = 'fell' }
    elseif ($stepCount -gt 0) { $outcome = 'stepped' }
    elseif ($stepNeeded -gt 0) { $outcome = 'held' }
    $results += [ordered]@{
        name                  = $trial.name
        body                  = $trial.body
        angle                 = $trial.angle
        impulse_ns            = $trial.impulse
        outcome               = $outcome
        fell                  = $fell
        steps                 = $stepCount
        shuffles              = $shuffleCount
        step_needed_frames    = $stepNeeded
        fall_time_s           = $runMetrics.metrics.fall_time_s
        end_state             = $runMetrics.control.end_state
        state_sequence        = $runMetrics.control.state_sequence
        fall_reason           = (@($runMetrics.control.states | Where-Object { $_.state -eq 'falling' } | ForEach-Object { $_.reason }) | Select-Object -First 1)
        capture_margin_min_cm = $runMetrics.control.balance.capture_margin_min_cm
        assist_force_share_max = $runMetrics.control.assist_load.force_share_max
        recovery_steps        = $runMetrics.control.recovery_step_count
        stagger_s             = $runMetrics.control.stagger.seconds
        stagger_torque_share_max = $runMetrics.control.stagger.assist_torque_share_max
        max_joint_stretch_cm  = [Math]::Round($runMetrics.metrics.max_joint_stretch_cm, 3)
        max_joint_speed_rads  = [Math]::Round($runMetrics.metrics.max_joint_speed_rads, 1)
        max_pelvis_drift_cm   = [Math]::Round($runMetrics.metrics.max_pelvis_drift_cm, 1)
        failed_checks         = $failedChecks
    }
}
Assert-MatrixComplete -Tool 'PUSH MATRIX' -Missing $missing -Total $trials.Count

# Judge.
$byKey = @{}
foreach ($result in $results) { $byKey["$($result.body)|$($result.angle)|$($result.impulse_ns)"] = $result }
$smallest = $impulseList[0]
$largest = $impulseList[$impulseList.Count - 1]
$broken = @()
$notes = @()
$mirrors = @()
foreach ($result in $results) {
    $judged = $enforced -contains $result.impulse_ns
    $verdict = 'pass'
    if ($Rules -eq 'm2') {
        if (($result.impulse_ns -eq $smallest -and $result.fell) -or ($result.impulse_ns -eq $largest -and -not $result.fell)) { $verdict = 'fail' }
    }
    else {
        $allowed = Get-Allowed $result.body $result.angle $result.impulse_ns
        if ($result.outcome -eq 'held') {
            $verdict = 'fail'
        }
        elseif ($allowed.classes -notcontains $result.outcome) { $verdict = 'fail' }
        elseif ($result.outcome -eq 'stepped' -and $result.steps -gt $allowed.max_steps) { $verdict = 'fail' }
        $result.allowed = ($allowed.classes -join '|')
    }
    $result.verdict = $verdict
    $result.judged = $judged
    if ($verdict -eq 'fail') {
        $line = "$($result.name): $($result.outcome) (steps $($result.steps)), the table allows $($result.allowed)"
        if ($judged) { $broken += $line } else { $notes += $line }
    }
    if ($result.failed_checks.Count -gt 0) { $broken += "$($result.name): failed $($result.failed_checks -join ', ')" }

    # The mirror image of a push: the other side's body, the direction reflected in the body's midplane.
    $mirrorAngle = (540.0 - $result.angle) % 360.0
    $mirror = $byKey["$(Get-MirrorBody $result.body)|$mirrorAngle|$($result.impulse_ns)"]
    if ($mirror -and $mirror.name -gt $result.name -and $mirror.outcome -ne $result.outcome) {
        $mirrors += "$($result.name) and $($mirror.name): mirror-image pushes end differently ($($result.outcome) and $($mirror.outcome))"
    }
}

$counts = [ordered]@{}
foreach ($impulse in $impulseList) {
    $row = @($results | Where-Object { $_.impulse_ns -eq $impulse })
    $counts["$impulse"] = [ordered]@{
        judged  = ($enforced -contains $impulse)
        stood   = @($row | Where-Object { $_.outcome -eq 'stood' }).Count
        held    = @($row | Where-Object { $_.outcome -eq 'held' }).Count
        stepped = @($row | Where-Object { $_.outcome -eq 'stepped' }).Count
        fell    = @($row | Where-Object { $_.outcome -eq 'fell' }).Count
        pass    = @($row | Where-Object { $_.verdict -eq 'pass' }).Count
        pending = @($row | Where-Object { $_.verdict -eq 'pending' }).Count
        fail    = @($row | Where-Object { $_.verdict -eq 'fail' }).Count
        shuffles = ($row | ForEach-Object { [int]$_.shuffles } | Measure-Object -Sum).Sum
    }
}

# R4's bound (decisions 127, 128, 150, 451; decision 573), reported and not judged: one or two steps at 80 N*s into the chest or the
# pelvis, one step (and the follow, a regrouping step, which is not counted) at 30 N*s on the head. A fall is over the bound.
$bound = @()
foreach ($result in $results) {
    $most = -1
    if ($result.impulse_ns -eq 80 -and ($result.body -eq 'spine_04' -or $result.body -eq 'pelvis')) { $most = 2 }
    elseif ($result.impulse_ns -eq 30 -and $result.body -eq 'head') { $most = 1 }
    if ($most -ge 0 -and ($result.fell -or $result.steps -gt $most)) { $bound += "$($result.name): $($result.outcome) (steps $($result.steps)), the bound $most" }
}
$boundCells = @($results | Where-Object { ($_.impulse_ns -eq 80 -and ($_.body -eq 'spine_04' -or $_.body -eq 'pelvis')) -or ($_.impulse_ns -eq 30 -and $_.body -eq 'head') }).Count

Write-MatrixSummary -File (Join-Path $Out 'matrix.json') -Tool 'push-matrix' -Ok ($broken.Count -eq 0) -Results $results -Seconds $seconds -Tune $Tune -Fields ([ordered]@{
    rules        = $Rules
    enforced_ns  = $enforced
    impulses_ns  = $impulseList
    bodies       = $bodyList
    directions   = $Directions
    push_seconds = $PushSeconds
    step_min_cm  = $StepMinCm
    counts       = $counts
    broken_rules = $broken
    notes        = $notes
    mirror_differences = $mirrors
    r4_step_bound = [ordered]@{ cells = $boundCells; over = $bound }
}) | Out-Null

# Table: one row per body and direction, one column per impulse. s stood, h held, S stepped (with the count),
# F fell; ! a cell the table does not allow (the "pending" count is always 0 since the recovery step).
$worstStretch = ($results | ForEach-Object { $_.max_joint_stretch_cm } | Measure-Object -Maximum).Maximum
$worstSpeed = ($results | ForEach-Object { $_.max_joint_speed_rads } | Measure-Object -Maximum).Maximum
$verdictText = 'OK'
if ($broken.Count -gt 0) { $verdictText = 'FAILED' }
# No impulse of -Enforce among those run: the rows are reported, none judged, and the verdict says so (decision 250).
elseif (@($impulseList | Where-Object { $enforced -contains $_ }).Count -eq 0) { $verdictText = 'REPORTED, NOTHING JUDGED' }
Write-Output ("PUSH MATRIX {0}: {1} runs in {2} s, rules {3} judged at {4} N*s, push over {5} s, worst joint stretch {6} cm, fastest joint {7} rad/s" -f $verdictText, $results.Count, $seconds, $Rules, ($enforced -join '/'), $PushSeconds, $worstStretch, $worstSpeed)
Write-Output ('  {0,-12} {1,5}   {2}' -f 'body', 'angle', (($impulseList | ForEach-Object { '{0,6}' -f $_ }) -join ' '))
foreach ($body in $bodyList) {
    for ($d = 0; $d -lt $Directions; $d++) {
        $angle = 360.0 * $d / $Directions
        $cells = @()
        foreach ($impulse in $impulseList) {
            $cell = $byKey["$body|$angle|$impulse"]
            $mark = switch ($cell.outcome) { 'fell' { 'F' } 'stepped' { "S$($cell.steps)" } 'held' { 'h' } default { 's' } }
            if ($cell.verdict -eq 'fail') { $mark += '!' } elseif ($cell.verdict -eq 'pending') { $mark += '?' }
            $cells += ('{0,6}' -f $mark)
        }
        Write-Output ('  {0,-12} {1,5}   {2}' -f $body, $angle, ($cells -join ' '))
    }
}
foreach ($impulse in $impulseList) {
    $c = $counts["$impulse"]
    $judgedText = 'reported only'
    if ($c.judged) { $judgedText = 'judged' }
    Write-Output ("  {0,5} N*s ({1}): stood {2}, held {3}, stepped {4}, fell {5}; pass {6}, pending {7}, fail {8}; shuffles under {10:N0} cm {9}" -f $impulse, $judgedText, $c.stood, $c.held, $c.stepped, $c.fell, $c.pass, $c.pending, $c.fail, $c.shuffles, $StepMinCm)
}
foreach ($line in $broken) { Write-Output "  BROKEN: $line" }
Write-Output ("  R4's step bound (80 N*s chest and pelvis two steps, 30 N*s head one): {0} of {1} cells over (reported, not judged)" -f $bound.Count, $boundCells)
foreach ($line in $bound) { Write-Output "  OVER: $line" }
Write-Output ("  mirror-image pairs that end differently: {0} (reported, not judged)" -f $mirrors.Count)
foreach ($line in $mirrors) { Write-Output "  MIRROR: $line" }
Write-Output "  result: $(Join-Path $Out 'matrix.json')"

if ($broken.Count -eq 0) { exit 0 }
exit 1
