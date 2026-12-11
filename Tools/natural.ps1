# The scorecard of the natural body (docs\natural-body.md): runs a fixed set and prints one row for each criterion of
# the plan: what the body does, what people do where a figure is known, the proposed limit and how the two compare.
#   powershell -ExecutionPolicy Bypass -File Tools\natural.ps1
#   ... -Label before_n2          names the output: Saved\Natural\<Label> (default 'latest')
#   ... -Baseline before_track    prints that report's figures beside this one's
#   ... -Tune "name=value,..."    tuning overrides for every run
#   ... -Quick                    leaves out the stand of 150 falls on three seeds (C19, C21, C27 and C49 from the four get-ups alone; C20 not run)
#   ... -NoPrior                  without the pose database (Tools\pose-prior.ps1 -Build)
#
# The set: a stand of 62 s; blows of 30 and 80 N*s on the chest from four sides; knockdowns by a blow of 200 N*s from eight
# sides and by two fists from sixteen; the get-ups from four sides; five strikes; two blows from a side on a standing body, 15 N*s
# on the head and 50 on the chest (C47's reference); 48 steady pushes (Tools\compliance.ps1); the stand of falls on three seeds
# (Tools\getup-seeds.ps1). Its own runs, the pushes and the seeds run at the same time through one queue of -Parallel engine
# processes (docs/fast-checks.md, SP-3; the set's queue inside Tools\checks.ps1); about 32 s with -Quick, 102 s without.
# A row for every criterion, C1 to C51. Figures that need today's scenarios are read from the latest whole run of the suite (C25, and
# C33 to C51's protections, holds, commands, guards and breath), the tables' from their latest run with the files' values in
# Saved\Matrix or a check set's folder (the pull table for C28 and C29, the sweep table for C30, the push matrix for C45, a stand with
# -Near for C33 and C39 when there is one): each such row says whose figures they are and when they were written, and a table that
# was never run leaves its row "-" with the tool to run. A suite scenario that runs with a value of its own (its "tune" or a
# Sandbox.Tune event; a session's -Perception switches excepted) is not today's body: the rows leave it out and say how many.
#
# It reports and judges nothing: the limits are proposals until the owner has set them, and a row says "in" or "out"
# of the proposal. "-" is what cannot be measured before the part that builds it. Writes Saved\Natural\<Label>\report.json.
# Exit code: 0 a report was written, 2 a run gave no result.
param(
    [string]$Label = 'latest',
    [string]$Baseline,
    [string]$Tune,
    [switch]$Quick,
    [switch]$NoPrior,
    [int]$Parallel = 8
)
. "$PSScriptRoot\common.ps1"

$culture = [System.Globalization.CultureInfo]::InvariantCulture
if ($Label -notmatch '^[A-Za-z0-9_\-\.]+$') { Write-Output "NATURAL ERROR: -Label takes letters, digits, '_', '-' and '.', not '$Label'"; exit 2 }
$naturalRoot = Join-Path $RepoRoot 'Saved\Natural'
$out = Join-Path $naturalRoot $Label
if ($Baseline -eq $Label) { Write-Output 'NATURAL ERROR: a report cannot be its own baseline'; exit 2 }
$old = $null
if ($Baseline) {
    $old = Read-JsonFile (Join-Path $naturalRoot "$Baseline\report.json")
    if (-not $old) { Write-Output "NATURAL ERROR: there is no report '$Baseline' in $naturalRoot"; exit 2 }
}
if (Test-Path $out) { Remove-Item $out -Recurse -Force }
$scenarioDir = Join-Path $out 'scenarios'
New-Item -ItemType Directory -Force $scenarioDir | Out-Null
$prior = Join-Path $RepoRoot 'Saved\PosePrior\prior.bin'
if (-not $NoPrior) {
    $priorSays = & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'pose-prior.ps1')
    if ($LASTEXITCODE -ne 0) { Write-Output "NATURAL ERROR: $priorSays (or -NoPrior)"; exit 2 }
}

# --- The set -------------------------------------------------------------------------------------------------------

$base = Read-JsonFile (Join-Path $RepoRoot 'Scenarios\stand_npc.json')
$trials = [ordered]@{}
function Add-Trial([string]$Set, [string]$Name, $Scenario) {
    $Scenario.name = $Name
    $Scenario.expect = [ordered]@{}
    if (-not $NoPrior) { $Scenario.pose_prior = $prior }
    $file = Join-Path $scenarioDir "$Name.json"
    Write-JsonFile $file $Scenario
    $trials[$Name] = [ordered]@{ set = $Set; name = $Name; file = $file; dir = (Join-Path $out "runs\$Name") }
}
function New-Blow([string]$Body, [double]$Ns, [double]$Angle, [double]$Duration) {
    $radians = $Angle * [Math]::PI / 180.0
    return [ordered]@{ name = ''; duration_s = $Duration; body = $base.body; events = @([ordered]@{ t = 3.0; type = 'impulse'; body = $Body; impulse_ns = $Ns
        direction = @([Math]::Round([Math]::Cos($radians), 6), [Math]::Round([Math]::Sin($radians), 6), 0) }) }
}
Add-Trial 'stand' 'stand' ([ordered]@{ name = ''; duration_s = 62.0; body = $base.body })
foreach ($ns in @(30, 80)) {
    foreach ($angle in @(0, 90, 180, 270)) { Add-Trial 'push' ('push_{0:000}_{1:000}' -f $ns, $angle) (New-Blow 'spine_04' $ns $angle 10.0) }
}
for ($angle = 0; $angle -lt 360; $angle += 45) {
    Add-Trial 'blow' ('blow_{0:000}' -f $angle) (New-Blow 'spine_04' 200 $angle 10.0)
}
# Twice as many by hand: a shove from a side is stepped off and gives no fall.
for ($angle = 0.0; $angle -lt 360; $angle += 22.5) {
    Add-Trial 'hand' ('hand_{0:000}' -f $angle) ([ordered]@{ name = ''; duration_s = 10.0; body = $base.body; events = @(Get-ShoveEvents -Radians ($angle * [Math]::PI / 180.0)) })
}
foreach ($existing in @('getup_back', 'getup_front', 'getup_left', 'getup_right', 'strike_slap_head', 'strike_punch_torso', 'strike_punch_belly_steps', 'strike_punch_shoulder', 'strike_kick_thigh')) {
    $source = Read-JsonFile (Join-Path $RepoRoot "Scenarios\$existing.json")
    $copy = [ordered]@{}
    foreach ($property in $source.PSObject.Properties) { $copy[$property.Name] = $property.Value }
    $set = 'strike'
    if ($existing -like 'getup_*') { $set = 'getup' }
    Add-Trial $set "set_$existing" $copy
}
# C47: the standing body's travel under the blows the suite gives a lying and a rising body (15 N*s on the head, 50 into the chest, from a side).
Add-Trial 'side' 'side_head_015' (New-Blow 'head' 15 0 4.0)
Add-Trial 'side' 'side_trunk_050' (New-Blow 'spine_04' 50 0 4.0)

$started = Get-Date
# The pushes and the seeds are tools of their own, started first and run beside this set's own runs in one pool: this
# process keeps it, or joins the check set it runs in.
$null = Enter-CheckSet -Parallel $Parallel
# (The night's review of 10 December: a set stopped in its middle, by Ctrl-C or an error, asks its pool to stop too; with jobs still running it
# gives up after 30 s and the pool's processes leave after their idle time. Exit-CheckSet a second time does nothing.)
try {
    $compliance = Join-Path $out 'compliance'
    $tuneText = ''
    if ($Tune) { $tuneText = " -Tune `"$Tune`"" }
    $children = @()
    $complianceRun = Start-Process powershell -ArgumentList ("-NoProfile -ExecutionPolicy Bypass -File `"$(Join-Path $PSScriptRoot 'compliance.ps1')`" -Out `"$compliance`"$tuneText") `
        -RedirectStandardOutput (Join-Path $out 'compliance.txt') -WindowStyle Hidden -PassThru
    # The handle is held, or the exit code of a process started this way is lost once it ends.
    $null = $complianceRun.Handle
    $children += $complianceRun
    $seedsRun = $null
    $seedLabel = "natural_$Label"
    if (-not $Quick) {
        $seedsRun = Start-Process powershell -ArgumentList ("-NoProfile -ExecutionPolicy Bypass -File `"$(Join-Path $PSScriptRoot 'getup-seeds.ps1')`" -Label `"$seedLabel`"$tuneText") `
            -RedirectStandardOutput (Join-Path $out 'seeds.txt') -WindowStyle Hidden -PassThru
        $null = $seedsRun.Handle
        $children += $seedsRun
    }
    $jobs = @()
    foreach ($trial in $trials.Values) {
        $job = @{ File = $trial.file; Out = $trial.dir }
        if ($Tune) { $job.Tune = $Tune }
        $jobs += $job
    }
    Invoke-ScenarioBatch -Jobs $jobs -Parallel $Parallel
    Wait-CheckChildren -Children $children
    $null = Exit-CheckSet
} finally {
    $null = Exit-CheckSet
}
$runs = @{}
foreach ($trial in $trials.Values) {
    $run = Read-JsonFile (Join-Path $trial.dir 'metrics.json')
    if (-not $run -or -not $run.ok) { Write-Output "NATURAL ERROR: '$($trial.name)' gave no result (see $($trial.dir))"; exit 2 }
    $runs[$trial.name] = $run
}
if ($complianceRun.ExitCode -ne 0) { Write-Output "NATURAL ERROR: Tools\compliance.ps1 gave no result (see $compliance)"; exit 2 }
$pushed = @((Read-JsonFile (Join-Path $compliance 'compliance.json')).results)
$standRuns = @()
$stands = @()
if (-not $Quick) {
    $seedRoot = Join-Path $RepoRoot "Saved\Matrix\getup_seeds\$seedLabel"
    if (-not (Test-Path $seedRoot)) { Write-Output "NATURAL ERROR: Tools\getup-seeds.ps1 gave no result (see $(Join-Path $out 'seeds.txt'))"; exit 2 }
    foreach ($seedDir in @(Get-ChildItem $seedRoot -Directory)) {
        $stand = Read-JsonFile (Join-Path $seedDir.FullName 'getup-stand.json')
        if (-not $stand) { Write-Output "NATURAL ERROR: the stand of $($seedDir.Name) gave no result"; exit 2 }
        $stands += $stand
        foreach ($fall in $stand.results) {
            $file = Join-Path $seedDir.FullName "runs\$($fall.name)\metrics.json"
            $standRuns += [pscustomobject]@{ kind = $fall.kind; attempts = $fall.attempts; successes = $fall.successes; run = (Read-JsonFile $file) }
        }
    }
    if ($standRuns.Count -eq 0 -or @($standRuns | Where-Object { -not $_.run }).Count -gt 0) { Write-Output 'NATURAL ERROR: the stand of falls gave no result, or not all of them'; exit 2 }
}
$seconds = [Math]::Round(((Get-Date) - $started).TotalSeconds)

# --- Figures ---------------------------------------------------------------------------------------------------------

function Of([string]$Set) { return @($trials.Values | Where-Object { $_.set -eq $Set } | ForEach-Object { $runs[$_.name] }) }
function Values($List, [string]$Path) { return @($List | ForEach-Object { Get-JsonPath $_ $Path } | Where-Object { $null -ne $_ } | ForEach-Object { [double]$_ }) }
# A list that holds nothing is nothing: an empty one, or the $null an empty one becomes on its way through a function.
function Known($List) { return @(@($List) | Where-Object { $null -ne $_ }) }
function Most($List) { $known = @(Known $List); if ($known.Count -eq 0) { return $null }; return [double]($known | Measure-Object -Maximum).Maximum }
function Least($List) { $known = @(Known $List); if ($known.Count -eq 0) { return $null }; return [double]($known | Measure-Object -Minimum).Minimum }
function Average($List) { $known = @(Known $List); if ($known.Count -eq 0) { return $null }; return [double]($known | Measure-Object -Average).Average }
function Middle($List) {
    $sorted = @(Known $List | Sort-Object)
    if ($sorted.Count -eq 0) { return $null }
    return ([double]$sorted[[int][Math]::Floor(($sorted.Count - 1) / 2)] + [double]$sorted[[int][Math]::Floor($sorted.Count / 2)]) / 2
}
function ShareAt($List, [double]$Share) {
    $sorted = @(Known $List | Sort-Object)
    if ($sorted.Count -eq 0) { return $null }
    return [double]$sorted[[Math]::Max([int][Math]::Ceiling($Share * $sorted.Count) - 1, 0)]
}
function Num($Value, [string]$Format = 'F2') { if ($null -eq $Value) { return '-' }; return ([double]$Value).ToString($Format, $culture) }

$rows = @()
# Judged: every figure listed has to lie between its two bounds ($null: no bound). Nothing listed: not judged. A figure
# that is not known leaves the row open, unless another is out.
function Row([string]$Id, [string]$What, [string]$Text, [string]$People, [string]$Limit, $Judged = @(), $Figures = @{}) {
    $verdict = '-'
    if (@($Judged).Count -gt 0) {
        $verdict = 'in'
        foreach ($each in $Judged) {
            $value = $each[0]
            if ($null -eq $value) { if ($verdict -eq 'in') { $verdict = '-' }; continue }
            if (($null -ne $each[1] -and [double]$value -lt [double]$each[1] - 1e-9) -or ($null -ne $each[2] -and [double]$value -gt [double]$each[2] + 1e-9)) { $verdict = 'out' }
        }
    }
    $script:rows += [pscustomobject][ordered]@{ id = $Id; what = $What; value = $Text; people = $People; limit = $Limit; verdict = $verdict; figures = $Figures }
}

$stand = $runs['stand']
$upright = @(Of 'push') + @(Of 'strike') + @($stand)
$massKg = [double](@($stand.body.bodies | ForEach-Object { $_.mass_kg }) | Measure-Object -Sum).Sum
$weightN = $massKg * 9.8
# The ankle's height is taken as 8 cm: the load stiffness is the weight times the centre of mass's height over it.
$comHeightM = [double]$stand.energy.final_potential_j / $weightN - 0.08
$loadStiffness = $weightN * $comHeightM

# By state, over the stand, the pushes and the blows; the torque in N*m (its share is of weight times the standing height of the centre of mass).
$standAssist = [double]$stand.control.assist_load.force_share_mean
$standNm = [double]$stand.control.assist_load.torque_share_mean * $weightN * ($comHeightM + 0.08)
$hitRuns = @(Of 'push') + @(Of 'blow')
$flinchForce = Most (Values $hitRuns 'control.assist_by_state.flinch.force_share_max')
$staggerForce = Most (Values $hitRuns 'control.assist_by_state.stagger.force_share_max')
$staggerNm = Most (Values $hitRuns 'control.assist_by_state.stagger.torque_share_max')
if ($null -ne $staggerNm) { $staggerNm *= $weightN * ($comHeightM + 0.08) }
Row 'C1' 'The world pulls on an upright body with' "standing $(Num $standAssist 'F4') of body weight and $(Num $standNm 'F1') N*m on average; at most $(Num $flinchForce 'F3') of body weight in a flinch, $(Num $staggerForce 'F3') and $(Num $staggerNm 'F0') N*m (pelvis, chest and head added up) in a stagger" 'nothing' '0' @(@($standAssist, $null, 0), @($standNm, $null, 0), @($flinchForce, $null, 0), @($staggerForce, $null, 0), @($staggerNm, $null, 0)) @{ standing_force_share = $standAssist; standing_torque_nm = $standNm; flinch_force_share = $flinchForce; stagger_force_share = $staggerForce; stagger_torque_nm = $staggerNm }

# Of the runs in which the body got up at all.
$getupFrom = @(Of 'getup')
if ($standRuns.Count -gt 0) { $getupFrom = @($standRuns | ForEach-Object { $_.run }) }
$getupShare = Average (Values @($getupFrom | Where-Object { [double]$_.control.get_up.attempts -gt 0 }) 'control.get_up.assist_force_share_mean')
Row 'C2' 'The world pulls on a body getting up with' "$(Num $getupShare) of body weight" 'nothing' '0.10 or less' @(, @($getupShare, $null, 0.10)) @{ assist_share = $getupShare }

$tuning = $stand.control.tuning

# In the standing tone: the group's spring, the joint's own scale and the factor of the level the group stands at (R4, step 2).
function StandingTone($group) {
    $levels = @('limp', 'relaxed', 'ready', 'braced')
    $at = $tuning."tone.standing.$group"
    if ($null -eq $at) { return 1.0 }
    $factor = $tuning."tone.$($levels[[int][Math]::Round([double]$at)]).$group.stiffness"
    if ($null -eq $factor) { return 1.0 }
    return [double]$factor
}
function JointScale($joint) {
    $scale = $tuning."muscles.joints.$joint.stiffness_scale"
    if ($null -eq $scale) { return 1.0 }
    return [double]$scale
}
# The ankle is the foot's joint: the legs' spring by its scale and the legs' standing tone, as C4's (decision 253).
$legs = [double]$tuning.'muscles.legs.stiffness_nm_per_rad' * (JointScale 'foot') * (StandingTone 'legs')
$ankleRatio = 2.0 * $legs / $loadStiffness
Row 'C3' 'Ankle stiffness of both legs over m g h' "$(Num $ankleRatio) ($(Num $legs 'F0') N*m/rad a leg, m g h $(Num $loadStiffness 'F0'))" '0.64 to 0.91' '0.6 to 1.0' @(, @($ankleRatio, 0.6, 1.0)) @{ ratio = $ankleRatio }
# A joint's own relaxed factor (tone.relaxed_joints.*), as the controller has it for a calm upright body whose group stands
# relaxed or limp (decisions 232, 440, 455; USandboxBodyController's RelaxShare): 1 for a group that stands ready or braced.
function RelaxedJoint($group, $joint) {
    $at = $tuning."tone.standing.$group"
    if ($null -eq $at -or [int][Math]::Round([double]$at) -gt 1) { return 1.0 }
    $factor = $tuning."tone.relaxed_joints.$joint.stiffness"
    if ($null -eq $factor) { return 1.0 }
    return [double]$factor
}
$wrist = [double]$tuning.'muscles.arms.stiffness_nm_per_rad' * (JointScale 'hand') * (StandingTone 'arms') * (RelaxedJoint 'arms' 'hand')
$neck = [double]$tuning.'muscles.neck.stiffness_nm_per_rad' * (JointScale 'neck_01') * (StandingTone 'neck') * (RelaxedJoint 'neck' 'neck_01')
Row 'C4' 'Stiffness of the relaxed wrist and neck' "$(Num $wrist 'F0') and $(Num $neck 'F0') N*m/rad" '3 to 4 and 24' '10 or less; 20 to 30' @(@($wrist, $null, 10), @($neck, 20, 30)) @{ wrist = $wrist; neck = $neck }

# Published peak torques of the stronger direction, men (docs\natural-body.md).
$peaks = [ordered]@{ foot_l = @(112, 112); thigh_l = @(178, 178); calf_l = @(247, 247); upperarm_l = @(61, 83); lowerarm_l = @(51, 51); hand_l = @(25, 25); neck_01 = @(52, 52); spine_02 = @(236, 465) }
$apart = @()
foreach ($joint in $peaks.Keys) {
    $cap = Get-JsonPath $stand "control.effort.joints.$joint.cap_nm"
    if ($null -ne $cap -and ([double]$cap -gt 1.2 * $peaks[$joint][1] -or [double]$cap -lt 0.8 * $peaks[$joint][0])) {
        $people = "$($peaks[$joint][0])"
        if ($peaks[$joint][0] -ne $peaks[$joint][1]) { $people += " to $($peaks[$joint][1])" }
        $apart += "$($joint.Replace('_l', '').Replace('_01', '').Replace('_02', '')) $(Num $cap 'F0') against $people"
    }
}
Row 'C5' 'Torque caps more than a fifth from a man''s' "$($apart.Count) of $($peaks.Count): $($apart -join ', ')" 'the table' '0' @(, @($apart.Count, $null, 0)) @{ joints_apart = $apart.Count }

$chest = @($pushed | Where-Object { $_.body -eq 'spine_04' -and $_.way -eq 'front' -and $_.force_n -eq 20 })[0]
$forearm = @($pushed | Where-Object { $_.body -eq 'lowerarm_l' -and $_.way -eq 'front' -and $_.force_n -eq 20 })[0]
Row 'C6' 'The same push on a relaxed and a braced body' "no tone yet; 20 N from the front moves the chest $(Num $chest.peak_along_cm) cm ($(Num $chest.peak_stiffness_n_per_cm 'F1') N/cm) and the forearm $(Num $forearm.peak_along_cm) cm ($(Num $forearm.peak_stiffness_n_per_cm 'F1') N/cm)" 'the wrist 5 to 20 times' '2 or more' @() @{ chest_n_per_cm = $chest.peak_stiffness_n_per_cm; forearm_n_per_cm = $forearm.peak_stiffness_n_per_cm }

$capRuns = @($upright | Where-Object { $_.control.end_state -eq 'standing' })
$capWorst = Most (Values $capRuns 'control.effort.at_cap_joint_share_max')
$capRun = @($capRuns | Sort-Object { -[double]$_.control.effort.at_cap_joint_share_max })[0]
Row 'C7' 'Upright time of a muscle at its cap' "$(Num (100 * $capWorst) 'F1')% at most ($($capRun.control.effort.at_cap_joint) in $($capRun.scenario)); $(Num (100 * [double]$stand.control.effort.at_cap_joint_share_max) 'F1')% standing" '-' '5% or less' @(, @($capWorst, $null, 0.05)) @{ share = $capWorst }

$hits = @()
foreach ($run in (Of 'push')) { foreach ($reaction in @($run.control.reactions)[0..0]) { if ($reaction) { $hits += [pscustomobject]@{ run = $run.scenario; r = $reaction } } } }
$targets = @($hits | ForEach-Object { $_.r.first_target_change_s } | Where-Object { $null -ne $_ } | ForEach-Object { [double]$_ })
$strengths = @($hits | ForEach-Object { $_.r.first_strength_change_s } | Where-Object { $null -ne $_ } | ForEach-Object { [double]$_ })
$lifts = @($hits | ForEach-Object { $_.r.step_lift_s } | Where-Object { $null -ne $_ } | ForEach-Object { [double]$_ })
# A step that lifted and has not landed 1.5 s after the hit is as late as that.
$lands = @($hits | Where-Object { $null -ne $_.r.step_lift_s } | ForEach-Object { if ($null -ne $_.r.step_land_s) { [double]$_.r.step_land_s } else { 1.5 } })
Row 'C8' 'Mechanics come first' "the strength changes $(Num (Least $strengths) 'F3') s and a target $(Num (Least $targets) 'F3') s after the hit is felt" 'trunk 106 ms, head 142 ms' 'react_passive_first' @() @{ first_change_s = (Least $strengths) }
Row 'C9' 'The reflex after a hit that was not seen' "$(Num (Middle $targets) 'F3') s ($(Num (Least $targets) 'F3') to $(Num (Most $targets) 'F3'), $($targets.Count) hits)" '0.07 to 0.11 s' '0.07 to 0.11 s' @(@((Least $targets), 0.07, 0.11), @((Most $targets), 0.07, 0.11)) @{ median_s = (Middle $targets) }
Row 'C10' 'The recovery step' "lifts at $(Num (Least $lifts) 'F3') to $(Num (Most $lifts) 'F3') s, down by $(Num (Most $lands) 'F3') s ($($lifts.Count) of $($hits.Count) pushes stepped)" 'lift 0.24 to 0.33, down 0.44 to 0.58' 'lift 0.20 or later, down by 0.58 (a measure since decision 126)' @(@((Least $lifts), 0.20, $null), @((Most $lands), $null, 0.58)) @{ first_lift_s = (Least $lifts); last_land_s = (Most $lands) }
Row 'C11' 'A blow that is seen is met' 'not measured: the anticipation and the guard are built (N5) and at 0 in the files (play.ps1 -Perception)' 'moves 0.6 as far; 65 to 145 ms before' '0.7 or less; 50 ms' @()
Row 'C12' 'A gesture is not taken for a blow' 'not measured: the anticipation is built (N5) and at 0 in the files' '-' '0' @()
Row 'C13' 'The body looks' 'not measured: the gaze is built (N5) and at 0 in the files' '-' '15 degrees; more than half' @()

# Falls: "forward" and "sideways" by the way the fall went (the centre of mass, 90 is the way the body faces).
function Get-FallWay($run) {
    $angle = [double]$run.control.fall.direction_deg
    if ($angle -gt 225 -and $angle -lt 315) { return 'back' }
    if ($angle -gt 45 -and $angle -lt 135) { return 'forward' }
    return 'side'
}
$byHand = @(Of 'hand' | Where-Object { $null -ne $_.control.fall.started_t })
$byBlow = @(Of 'blow' | Where-Object { $null -ne $_.control.fall.started_t })
$shareOf = { param($list, $field) if (@($list).Count -eq 0) { return $null }; return @(@($list) | Where-Object { (Get-JsonPath $_ "control.fall.$field") -eq $true }).Count / @($list).Count }
$handNotBack = @($byHand | Where-Object { (Get-FallWay $_) -ne 'back' })
$blowNotBack = @($byBlow | Where-Object { (Get-FallWay $_) -ne 'back' })
$c14 = & $shareOf $handNotBack 'hands_ahead_first'
$c14blow = & $shareOf $blowNotBack 'hands_ahead_first'
$c14any = & $shareOf $handNotBack 'hands_first'
$c14anyBlow = & $shareOf $blowNotBack 'hands_first'
Row 'C14' 'A hand or forearm meets the floor ahead of the chest, before the trunk' "by hand $(Num (100 * $c14) 'F0')% of $($handNotBack.Count) falls forward and sideways ($(Num (100 * $c14any) 'F0')% wherever it lands); by blows of 200 N*s $(Num (100 * $c14blow) 'F0')% of $($blowNotBack.Count) ($(Num (100 * $c14anyBlow) 'F0')%)" '98% (sideways)' '80% or more' @(, @($c14, 0.8, $null)) @{ by_hand = $c14; by_blow = $c14blow; anywhere_by_hand = $c14any; anywhere_by_blow = $c14anyBlow }
$c15 = & $shareOf $byHand 'head_struck'
$c15blow = & $shareOf $byBlow 'head_struck'
$c15touch = & $shareOf $byHand 'head_touched'
$c15touchBlow = & $shareOf $byBlow 'head_touched'
# The owner's rule (25 November 2026): a head that strikes, not one that is laid down; the share that touches stands beside it.
Row 'C15' 'The head strikes the floor (0.5 m/s or more)' "by hand $(Num (100 * $c15) 'F0')% of $($byHand.Count) falls ($(Num (100 * $c15touch) 'F0')% touch it at all); by blows $(Num (100 * $c15blow) 'F0')% of $($byBlow.Count) ($(Num (100 * $c15touchBlow) 'F0')%)" '11% (sideways)' '15% or less' @(, @($c15, $null, 0.15)) @{ by_hand = $c15; by_blow = $c15blow; touched_by_hand = $c15touch; touched_by_blow = $c15touchBlow }
$headHand = @(Values $byHand 'control.fall.head_impact_speed_mps')
$headBlow = @(Values $byBlow 'control.fall.head_impact_speed_mps')
# Falls in which no head met the floor at all are the aim, not a figure that is missing.
$headHand90 = ShareAt $headHand 0.9
if ($null -eq $headHand90 -and $byHand.Count -gt 0) { $headHand90 = 0.0 }
$headBlow90 = ShareAt $headBlow 0.9
if ($null -eq $headBlow90 -and $byBlow.Count -gt 0) { $headBlow90 = 0.0 }
Row 'C16' 'How fast the head goes down at the floor' "by hand $(Num $headHand90) m/s (90th percentile of $($headHand.Count) that met it); by blows $(Num $headBlow90) m/s (of $($headBlow.Count))" '1.7 soft, 3.2 hard' '2.0 by hand; under 3.2 by blows' @(@($headHand90, $null, 2.0), @($headBlow90, $null, 3.2)) @{ by_hand_mps = $headHand90; by_blow_mps = $headBlow90 }
$restS = Most (Values $byBlow 'control.fall.rest_after_s')
# A body that never came to rest within its run has no figure: that is not a short one.
$restless = @($byBlow | Where-Object { $null -eq $_.control.fall.rest_after_s }).Count
$gainJ = Most (Values $byBlow 'energy.max_gain_j')
$sinkCm = Most (Values $byBlow 'penetration.max_world_cm')
Row 'C17' 'A fall still ends as M3 asked' "at rest after $(Num $restS) s at most ($restless never), $(Num $gainJ 'F1') J gained, $(Num $sinkCm) cm into the floor ($($byBlow.Count) blows)" '-' '3 s, 40 J, 2 cm' @(@($restless, $null, 0), @($restS, $null, 3), @($gainJ, $null, 40), @($sinkCm, $null, 2)) @{ rest_s = $restS; gain_j = $gainJ; sink_cm = $sinkCm }

$lyingStill = @(Values ($byBlow + $byHand) 'metrics.stillness.longest_still_by_state_s.lying')
Row 'C18' 'A lying body is still for' "$(Num (Most $lyingStill) 'F1') s at most, $(Num (Middle $lyingStill) 'F1') s in the median of $($lyingStill.Count) falls (runs of 10 s)" 'breathe 12 to 20 a minute' '1.0 s or less' @(, @((Most $lyingStill), $null, 1.0)) @{ most_s = (Most $lyingStill) }

$getupRuns = @(Of 'getup')
# From the first move of the first attempt to standing for good, whatever lay between.
function Get-GetUpTime($run) {
    $states = @($run.control.states)
    $first = @($states | Where-Object { $_.state -eq 'get_up' })[0]
    $last = $states[-1]
    if (-not $first -or $last.state -ne 'standing' -or [double]$last.t -le [double]$first.t) { return $null }
    $stoodAt = @($states | Where-Object { $_.state -eq 'standing' -and [double]$_.t -gt [double]$first.t })[0]
    return [double]$stoodAt.t - [double]$first.t
}
$floorTimes = @(Known @($getupRuns | ForEach-Object { Get-GetUpTime $_ }))
$attempts = [double](@(Values $getupRuns 'control.get_up.attempts') | Measure-Object -Sum).Sum
$successes = [double](@(Values $getupRuns 'control.get_up.successes') | Measure-Object -Sum).Sum
$poseHolds = @(Values $getupRuns 'metrics.stillness.target_still_longest_by_state_s.get_up')
$bodyHolds = @(Values $getupRuns 'metrics.stillness.longest_still_by_state_s.get_up')
$from = 'four get-ups'
if ($standRuns.Count -gt 0) {
    $attempts = [double](@($standRuns | ForEach-Object { $_.attempts }) | Measure-Object -Sum).Sum
    $successes = [double](@($standRuns | ForEach-Object { $_.successes }) | Measure-Object -Sum).Sum
    $poseHolds = @($standRuns | ForEach-Object { Get-JsonPath $_.run 'metrics.stillness.target_still_longest_by_state_s.get_up' } | Where-Object { $null -ne $_ } | ForEach-Object { [double]$_ })
    $bodyHolds = @($standRuns | ForEach-Object { Get-JsonPath $_.run 'metrics.stillness.longest_still_by_state_s.get_up' } | Where-Object { $null -ne $_ } | ForEach-Object { [double]$_ })
    $floorTimes = @(Known @($standRuns | Where-Object { $_.kind -eq 'floor' } | ForEach-Object { Get-GetUpTime $_.run }))
    $from = "$($standRuns.Count) falls on $($stands.Count) seeds"
}
$givenUp = $null
if ($attempts -gt 0) { $givenUp = 1.0 - $successes / $attempts }
Row 'C19' 'A get-up holds a pose' "asks for one pose for $(Num (Most $poseHolds) 'F1') s at most, the body is still for $(Num (Most $bodyHolds) 'F1') s; $(Num (100 * $givenUp) 'F0')% of $(Num $attempts 'F0') attempts given up ($from)" '-' '1.0 s; 10% or less' @(@((Most $poseHolds), $null, 1.0), @((Most $bodyHolds), $null, 1.0), @($givenUp, $null, 0.10)) @{ pose_held_s = (Most $poseHolds); body_still_s = (Most $bodyHolds); given_up = $givenUp }
if ($stands.Count -gt 0) {
    $first = @($stands | ForEach-Object { @($_.results | Where-Object { $_.end_state -eq 'standing' -and $_.attempts -eq 1 }).Count })
    $stood = @($stands | ForEach-Object { [double]$_.stand / [double]$_.falls })
    Row 'C20' 'Falls that end standing, and at the first attempt' "$(Num (100 * (Least $stood)) 'F0') to $(Num (100 * (Most $stood)) 'F0')%; $($first -join ', ') of 50" '-' '95%; 45 or more' @(@((Least $stood), 0.95, $null), @((Least $first), 45, $null)) @{ stood_least = (Least $stood); first_least = (Least $first) }
} else {
    Row 'C20' 'Falls that end standing, and at the first attempt' 'not run (-Quick)' '-' '95%; 45 or more' @()
}
Row 'C21' 'From the first move to standing, bare floor' "$(Num (Middle $floorTimes) 'F1') s in the median of $($floorTimes.Count) ($(Num (Least $floorTimes) 'F1') to $(Num (Most $floorTimes) 'F1'))" '2.6 to 2.9 young; 4.2 at 20 to 50' '2.6 to 4.2 s (a measure since decision 445)' @(, @((Middle $floorTimes), 2.6, 4.2)) @{ median_s = (Middle $floorTimes) }

$sway = $stand.metrics.sway
$copMmS = 10 * [double]$sway.cop_speed_mean_cmps
$copMl = 10 * [double]$sway.cop_rms_ml_cm
$periodText = 'no period'
if ($null -ne $sway.period_s) { $periodText = "period $(Num $sway.period_s) s (correlation $(Num $sway.period_correlation))" }
$periodCount = 0
if ($null -ne $sway.period_s) { $periodCount = 1 }
Row 'C22' 'Sway of the stance' "centre of pressure $(Num $copMmS 'F1') mm/s, side to side $(Num $copMl 'F1') mm RMS (fore and aft $(Num (10 * [double]$sway.cop_rms_ap_cm) 'F1')); $periodText" '9.2 +- 1.6 mm/s; 4.0 +- 1.3 mm' '6 to 12 mm/s; 2 to 6 mm; no period' @(@($copMmS, 6, 12), @($copMl, 2, 6), @($periodCount, $null, 0)) @{ cop_mmps = $copMmS; cop_ml_mm = $copMl; period_s = $sway.period_s }
Row 'C23' 'No two answers are the same' 'not measured: a run of seed 0 draws nothing (R10); with a seed the answers vary by life.vary, on in the files' 'a quarter get up alike' '2 cm apart after 2 s' @()
Row 'C24' 'The outcome tables hold on three seeds' 'not measured here: the stand on three seeds is Tools\getup-seeds.ps1' '-' 'all pass' @()

# From the latest run of the suite, which has to be of the build that is there: its figures are not of this set, nor of -Tune.
$suite = Read-JsonFile (Join-Path $ToolsOut 'suite.json')
# A tier's run (suite.ps1 -Tier smoke) is not the suite: C25 is the whole set's largest (decision 262).
$suiteTier = ''
if ($suite -and $suite.tier) { $suiteTier = [string]$suite.tier; $suite = $null }
# When that suite was written, said in the row: a reader of a report under -Tune, or of one made long after the suite, sees whose figures they are.
$suiteWritten = ''
if ($suite) { $suiteWritten = (Get-Item (Join-Path $ToolsOut 'suite.json')).LastWriteTime.ToString('yyyy-MM-dd HH:mm') }
$jumps = @()
# What rows C33 to C51 read of each of those scenarios, taken as C25 reads it (a run's whole metrics are not kept: 340 of them are large).
$suiteFacts = @()
# The files' values (Config\Tuning), which a scenario's own are held to: a scenario that runs with a value of its own (its file's
# "tune", or a Sandbox.Tune console event: control.tuning_source.overrides and control.tuning_changes) is not today's body, and rows
# C33 to C51 leave it out and say how many they left. The switches a session with -Perception sets (Tools\play.ps1: gaze,
# anticipation and the guard at 1) are what a person sees in the headset and stay.
$filesTuning = @(@('body.json', 'effectors.json', 'poses.json', 'tools.json') | ForEach-Object { Read-JsonFile (Join-Path $RepoRoot "Config\Tuning\$_") })
$seeingSwitches = @('perception.gaze', 'perception.anticipate', 'perception.guard')
function Get-FilesValue([string]$Name) {
    foreach ($tuningFile in $filesTuning) { $value = Get-JsonPath $tuningFile $Name; if ($null -ne $value) { return $value } }
    # A pose's joint angle the files leave out is 0 (AQ-26: a pose names only the joints it turns).
    if ($Name -match '^poses\.(?!fingers\.)[a-z0-9_]+\.[a-z0-9_]+\.(swing1|swing2|twist)_deg$') { return 0 }
    return $null
}
function Get-OwnTuning($Run) {
    $names = @()
    $overrides = $Run.control.tuning_source.overrides
    if ($overrides) {
        foreach ($override in @($overrides.PSObject.Properties)) {
            if ($seeingSwitches -contains $override.Name -and [string]$override.Value -eq '1') { continue }
            $filesValue = Get-FilesValue $override.Name
            $number = 0.0
            if ($null -eq $filesValue) { $names += $override.Name }
            elseif ([double]::TryParse([string]$filesValue, [Globalization.NumberStyles]::Float, [Globalization.CultureInfo]::InvariantCulture, [ref]$number) -and
                [double]::TryParse([string]$override.Value, [Globalization.NumberStyles]::Float, [Globalization.CultureInfo]::InvariantCulture, [ref]$number)) {
                if ([Math]::Abs([double]$filesValue - [double]$override.Value) -gt 1e-9) { $names += $override.Name }
            } elseif ([string]$filesValue -ne [string]$override.Value) { $names += $override.Name }
        }
    }
    foreach ($change in @(Known $Run.control.tuning_changes)) {
        foreach ($changed in @($change.values.PSObject.Properties)) {
            if ($seeingSwitches -contains $changed.Name -and [string]$changed.Value.to -eq '1') { continue }
            $names += $changed.Name
        }
    }
    return @($names | Sort-Object -Unique)
}
function Get-SuiteFacts([string]$Name, $Run) {
    return [pscustomobject]@{ name = $Name; fell = ($Run.metrics.fell -eq $true); behaviour = $Run.control.behaviour; perception = $Run.control.perception
        commands = @(Known $Run.control.commands); blows = @(Known $Run.control.blows); double_overs = $Run.control.double_overs; belly_ns = $Run.control.max_belly_hit_ns
        recovery_steps = $Run.control.recovery_step_count; regroup_steps = $Run.control.regroup_step_count; lying_still = (Get-JsonPath $Run 'metrics.stillness.longest_still_by_state_s.lying')
        states = @(Known $Run.control.states); own_tuning = @(Get-OwnTuning $Run); hash = "$($Run.hashes.bodies)/$($Run.hashes.bones)" }
}
if ($suite) {
    foreach ($result in @($suite.results | Where-Object { $_.scenario -notlike 'measure_*' -and $_.scenario -notlike 'tune_*' })) {
        $run = Read-JsonFile (Join-Path $RepoRoot "Saved\Scenarios\$($result.scenario)\metrics.json")
        if ($run -and $run.control.mode -eq 'active') {
            $suiteFacts += Get-SuiteFacts $result.scenario $run
            $jumps += [pscustomobject]@{ scenario = $result.scenario; torque = [double]$run.control.pose.command_step_max_nm; torque_joint = $run.control.pose.command_step_joint; torque_t = $run.control.pose.command_step_t; turn = [double]$run.control.pose.target_step_max_deg; turn_joint = $run.control.pose.target_step_joint; turn_t = $run.control.pose.target_step_t
                strength = [double]$run.control.pose.strength_step_max; strength_joint = $run.control.pose.strength_step_joint; strength_t = $run.control.pose.strength_step_t
                jump = [double]$run.control.pose.command_jump_max_nm; jump_joint = $run.control.pose.command_jump_joint; jump_t = $run.control.pose.command_jump_t }
        }
    }
}
$turns = @($jumps | Sort-Object { -$_.turn })
$drops = @($jumps | Sort-Object { -$_.strength })
$torques = @($jumps | Sort-Object { -$_.torque })
$leaps = @($jumps | Sort-Object { -$_.jump })
if ($turns.Count -gt 0) {
    Row 'C25' 'Largest jump of the torque a command asks for; its largest change in a frame, a motion''s included; a target''s; a strength''s' "$(Num $leaps[0].jump 'F0') N*m ($($leaps[0].jump_joint), $($leaps[0].scenario) at $(Num $leaps[0].jump_t) s; over 100 N*m in $(@($jumps | Where-Object { $_.jump -gt 100 }).Count) scenarios); $(Num $torques[0].torque 'F0') N*m ($($torques[0].torque_joint), $($torques[0].scenario) at $(Num $torques[0].torque_t) s); $(Num $turns[0].turn 'F1') degrees ($($turns[0].turn_joint), $($turns[0].scenario) at $(Num $turns[0].turn_t) s); strength by $(Num (100 * $drops[0].strength) 'F0')% ($($drops[0].strength_joint), $($drops[0].scenario)); $($turns.Count) scenarios of the suite written $suiteWritten, with the files' values" '-' '439 N*m over the whole suite (decision 443; suite.ps1 holds it)' @() @{ jump_nm = $leaps[0].jump; torque_nm = $torques[0].torque; target_deg = $turns[0].turn; strength = $drops[0].strength }
} else {
    # (In a check set with the suite the scorecard may read suite.json while the suite is still running: said, not left out.)
    $why = if ($suiteTier) { "the latest suite run is the tier '$suiteTier', not the whole suite (run Tools\suite.ps1)" } else { 'no finished run of the suite to read (run Tools\suite.ps1 first, or apart from a check set that runs it)' }
    Row 'C25' 'Largest jump of the torque a command asks for' $why '-' '439 N*m over the whole suite (decision 443; suite.ps1 holds it)' @()
}
Row 'C26' 'Hit, pushed and held in every new phase' 'the get-up has its three scenarios' '-' 'each new phase its three' @()

# --- C27 to C51: from this set, from the latest whole suite (as C25) and from the latest run of the tables that hold them ---------

# The latest result of a table, in its own folder or in a check set's (Tools\checks.ps1 -Label), the newest that was run with the
# files' values (no -Tune) and that $Fits; $null when there is none. Its time is said in the row: it is not of this set, nor of -Tune.
function Find-Table([string]$Folder, [string]$CheckName, [string]$File, [scriptblock]$Fits) {
    $files = @(Join-Path $RepoRoot "Saved\Matrix\$Folder\$File")
    $checks = Join-Path $RepoRoot 'Saved\Checks'
    if (Test-Path $checks) { $files += @(Get-ChildItem $checks -Directory | ForEach-Object { Join-Path $_.FullName "$CheckName\$File" }) }
    foreach ($item in @($files | Where-Object { Test-Path $_ } | ForEach-Object { Get-Item $_ } | Sort-Object LastWriteTime -Descending)) {
        $data = Read-JsonFile $item.FullName
        if ($data -and -not $data.tune -and -not $data.cvars -and (& $Fits $data)) { return [pscustomobject]@{ data = $data; written = $item.LastWriteTime.ToString('yyyy-MM-dd HH:mm') } }
    }
    return $null
}
# The latest stand of falls with a viewer near (Tools\getup-stand.ps1 or getup-seeds.ps1 with -Near), with the files' values: all its
# seeds' results; $null when there is none.
function Find-NearStand {
    $groups = @()
    $single = Join-Path $RepoRoot 'Saved\Matrix\getup_stand\getup-stand.json'
    if (Test-Path $single) { $groups += [pscustomobject]@{ files = @($single); written = (Get-Item $single).LastWriteTime } }
    $seedRoot = Join-Path $RepoRoot 'Saved\Matrix\getup_seeds'
    if (Test-Path $seedRoot) {
        foreach ($labelDir in @(Get-ChildItem $seedRoot -Directory)) {
            $files = @(Get-ChildItem $labelDir.FullName -Directory -Filter 'seed_*' | ForEach-Object { Join-Path $_.FullName 'getup-stand.json' } | Where-Object { Test-Path $_ })
            if ($files.Count -gt 0) { $groups += [pscustomobject]@{ files = $files; written = @($files | ForEach-Object { (Get-Item $_).LastWriteTime } | Sort-Object -Descending)[0] } }
        }
    }
    foreach ($group in @($groups | Sort-Object written -Descending)) {
        $standFiles = @($group.files)
        $firstStand = Read-JsonFile $standFiles[0]
        if (-not $firstStand -or $firstStand.tune -or $firstStand.tuning_dir) { continue }
        # A stand says nothing of -Near itself: its trials' scenarios have the viewer.
        $trialDir = Join-Path (Split-Path $standFiles[0]) 'scenarios'
        if (-not (Test-Path $trialDir)) { continue }
        $scenarioFile = @(Get-ChildItem $trialDir -Filter '*.json')[0]
        if (-not $scenarioFile) { continue }
        $trialScenario = Read-JsonFile $scenarioFile.FullName
        if (@($trialScenario.events | Where-Object { $_.type -eq 'viewer' }).Count -eq 0) { continue }
        $results = @()
        foreach ($standFile in $standFiles) { $results += @((Read-JsonFile $standFile).results) }
        return [pscustomobject]@{ results = $results; stands = $standFiles.Count; written = $group.written.ToString('yyyy-MM-dd HH:mm') }
    }
    return $null
}
# The suite's scenarios with values of their own, apart: a row reads $suiteFacts and says how many of $suiteOwn it left out.
$suiteOwn = @($suiteFacts | Where-Object { @($_.own_tuning).Count -gt 0 })
$suiteFacts = @($suiteFacts | Where-Object { @($_.own_tuning).Count -eq 0 })
function Of-Suite([string]$Like) { return @($suiteFacts | Where-Object { $_.name -like $Like }) }
function Left([int]$Count) { return "$Count with values of their own left out" }
function Left-Suite([string]$Like) { return Left @($suiteOwn | Where-Object { $_.name -like $Like }).Count }
function Left-Where([scriptblock]$Fits) { return Left @($suiteOwn | Where-Object $Fits).Count }
$suiteSays = "the suite written $suiteWritten"
$noSuite = if ($suiteTier) { "the latest suite run is the tier '$suiteTier', not the whole suite (run Tools\suite.ps1)" } else { 'no finished run of the suite to read (run Tools\suite.ps1 first)' }

# Below 0: the body never passed 70 cm (the controller's -1), left out as Tools\getup-seeds.ps1 leaves it.
$riseTrunk = @(Values $getupFrom 'control.get_up.rise_trunk_deg' | Where-Object { $_ -ge 0 })
$riseFeet = @(Values $getupFrom 'control.get_up.rise_feet_cm' | Where-Object { $_ -ge 0 })
$riseWithin = @($getupFrom | Where-Object { $null -ne $_.control.get_up.rise_trunk_deg -and $null -ne $_.control.get_up.rise_feet_cm -and [double]$_.control.get_up.rise_trunk_deg -ge 0 -and [double]$_.control.get_up.rise_feet_cm -ge 0 -and [double]$_.control.get_up.rise_trunk_deg -le 45 -and [double]$_.control.get_up.rise_feet_cm -le 30 }).Count
Row 'C27' 'The get-up''s shape: as the pelvis passes 70 cm, the trunk''s lean and the farther foot from the pelvis' "$(Num (Middle $riseTrunk) 'F1') degrees and $(Num (Middle $riseFeet) 'F1') cm in the median of $($riseTrunk.Count) bodies that rose ($from); both within in $riseWithin" 'no figure found' '45 degrees; 30 cm (decisions 16, 21)' @(@((Middle $riseTrunk), $null, 45), @((Middle $riseFeet), $null, 30)) @{ trunk_deg = (Middle $riseTrunk); feet_cm = (Middle $riseFeet); within = $riseWithin; bodies = $riseTrunk.Count }

$pulls = Find-Table 'grab_pulls' 'grabs' 'grab_pulls.json' { param($d) @($d.results).Count -gt 0 }
if ($pulls) {
    $pullRuns = @($pulls.data.results)
    $fastMps = Most (Values $pullRuns 'speed_mps')
    $fastRow = @($pullRuns | Where-Object { [double]$_.speed_mps -eq $fastMps })
    # As the pull table reads it: every held body but the chest, in the fastest row.
    $leads = @(Values @($fastRow | Where-Object { $_.body -ne 'spine_04' }) 'arm_lead_s')
    $fastFell = @($fastRow | Where-Object { $_.outcome -eq 'fell' }).Count
    Row 'C28' 'A yanked arm gives way before the body' "the held limb ahead of the chest by $(Num (Middle $leads) 'F3') s in the median of $($leads.Count) pulls at $(Num $fastMps 'F0') m/s ($(Num (Least $leads) 'F3') to $(Num (Most $leads) 'F3'), ahead in $(@($leads | Where-Object { $_ -gt 0 }).Count)); $fastFell of $($fastRow.Count) fell in that row; judged on the median, as the pull table's own PULL TABLE line reads it; the elbow's opening not read (the pull table of $($pulls.written))" 'not found' 'the hand first by 0.05 s (the median); the elbow opens 10 degrees; the fast row fells as a table the owner sets' @(, @((Middle $leads), 0.05, $null)) @{ lead_median_s = (Middle $leads); fast_fell = $fastFell; written = $pulls.written }
    # Along the floor at 1 m/s or less, as the pull table's C29 line.
    $along = @($pullRuns | Where-Object { @('left', 'right', 'front', 'back') -contains $_.way -and [double]$_.speed_mps -le 1.0 + 1e-9 })
    $alongFell = @($along | Where-Object { $_.outcome -eq 'fell' }).Count
    $alongLifts = @(Values $along 'step_lift_s')
    $liftsWithin = @($alongLifts | Where-Object { $_ -ge 0.20 -and $_ -le 0.45 }).Count
    # Decision 464: the lift is the first foot off the floor for four frames (foot_off_s; a short step the steps from outside miss is
    # one), a pull at the calf left out (it moves the held foot itself), judged on the median within 0.20 to 0.45 s, none after 0.8 s.
    $offRuns = @($along | Where-Object { $_.body -notmatch '^calf' })
    $offLifts = @(Values $offRuns 'foot_off_s')
    $offWithin = @($offLifts | Where-Object { $_ -ge 0.20 -and $_ -le 0.45 }).Count
    $offRead = $offLifts.Count -gt 0
    Row 'C29' 'Pulled along, the feet keep up' "$alongFell of $($along.Count) pulls along the floor at 1 m/s or less fell; $(if ($offRead) { "the first foot off the floor in $($offLifts.Count) of $($offRuns.Count) pulls but at the calf at $(Num (Middle $offLifts)) s in the median ($(Num (Least $offLifts)) to $(Num (Most $offLifts)), $offWithin within 0.20 to 0.45); " } else { 'the first foot off not in this pull table (run Tools\grab-pulls.ps1 again); ' })a step lifted in $($alongLifts.Count) at $(Num (Middle $alongLifts)) s in the median ($(Num (Least $alongLifts)) to $(Num (Most $alongLifts)), $liftsWithin within 0.20 to 0.45); 0.5 m/s not run, the centre of mass over the support not read (the pull table of $($pulls.written))" 'a lift at 0.31 to 0.32 s' 'the first foot off by the median within 0.20 to 0.45 s and none after 0.8 s, the calf left out; no fall at 1 m/s or less (decision 464)' @(@($alongFell, $null, 0), @($(if ($offRead) { Middle $offLifts } else { $null }), 0.20, 0.45), @($(if ($offRead) { Most $offLifts } else { $null }), $null, 0.8)) @{ fell = $alongFell; foot_off_median_s = $(if ($offRead) { Middle $offLifts } else { $null }); lift_median_s = (Middle $alongLifts); lifts_within = $liftsWithin; written = $pulls.written }
} else {
    Row 'C28' 'A yanked arm gives way before the body' 'no pull table to read (run Tools\grab-pulls.ps1)' 'not found' 'the hand first by 0.05 s' @()
    Row 'C29' 'Pulled along, the feet keep up' 'no pull table to read (run Tools\grab-pulls.ps1)' 'a lift at 0.31 to 0.32 s' 'the first foot off by the median within 0.20 to 0.45 s and none after 0.8 s, the calf left out; no fall at 1 m/s or less (decision 464)' @()
}
$kicks = Find-Table 'kick_table' 'kicks' 'kick_table.json' { param($d) @($d.results).Count -gt 0 }
if ($kicks) {
    $kickImpulses = @(Values @($kicks.data.results) 'foot_impulse_ns')
    Row 'C30' 'A kick at a leg: a weak one is stood, a strong one fells' "$(@($kicks.data.by_speed) -join '; '); the leg felt $(Num (Least $kickImpulses) 'F0') to $(Num (Most $kickImpulses) 'F0') N*s ($(@($kicks.data.results).Count) kicks, the sweep table of $($kicks.written))" 'not found' 'the owner''s table of outcomes (decision 43), not set' @() @{ by_speed = @($kicks.data.by_speed); written = $kicks.written }
} else {
    Row 'C30' 'A kick at a leg: a weak one is stood, a strong one fells' 'no sweep table to read (run Tools\kick-table.ps1)' 'not found' 'the owner''s table of outcomes (decision 43), not set' @()
}
# C31 and C32 read the suite's own runs of their scenarios (series.csv, hands.csv and the scenario's file), when the latest whole
# suite ran them. A column that is empty in a frame (the balance not sensed) is $null.
function Read-Columns([string]$File, [string[]]$Names) {
    if (-not (Test-Path $File)) { return $null }
    $lines = [System.IO.File]::ReadAllLines($File)
    $header = $lines[0].Split(',')
    $at = @{}
    foreach ($name in $Names) { $at[$name] = [array]::IndexOf($header, $name) }
    $out = New-Object System.Collections.ArrayList
    for ($i = 1; $i -lt $lines.Length; $i++) {
        if (-not $lines[$i]) { continue }
        $cells = $lines[$i].Split(',')
        $row = @{}
        foreach ($name in $Names) {
            $index = $at[$name]
            $row[$name] = if ($index -ge 0 -and $index -lt $cells.Length -and $cells[$index] -ne '') { [double]::Parse($cells[$index], $culture) } else { $null }
        }
        [void]$out.Add($row)
    }
    return $out
}
$suiteRan = @{}
if ($suite) { foreach ($result in @($suite.results)) { $suiteRan[[string]$result.scenario] = $result } }
# A scenario's folder under Saved\Scenarios is the suite's run only while its hashes are the suite's: a single scenario.ps1 run (with
# -Tune, say) writes there too, and is not the suite's.
function Suite-RunDir([string]$Name) {
    $result = $suiteRan[$Name]
    if (-not $result) { return $null }
    $dir = Join-Path $RepoRoot "Saved\Scenarios\$Name"
    $run = Read-JsonFile (Join-Path $dir 'metrics.json')
    if (-not $run -or -not $run.hashes -or $run.hashes.bodies -ne $result.hash_bodies -or $run.hashes.bones -ne $result.hash_bones) { return $null }
    return $dir
}

$liftDir = Suite-RunDir 'grab_lift_two_hands'
$liftSeries = if ($liftDir) { Read-Columns (Join-Path $liftDir 'series.csv') @('t', 'foot_left_n', 'foot_right_n') } else { $null }
$liftHands = if ($liftDir) { Read-Columns (Join-Path $liftDir 'hands.csv') @('t', 'hand_left_gap_cm', 'hand_right_gap_cm') } else { $null }
if ($liftSeries -and $liftHands) {
    $liftRun = Read-JsonFile (Join-Path $liftDir 'metrics.json')
    # The weight on the feet before the hands come (0.7 to 2.0 s), and every frame the hands are holding (they close at 4.0 s and open
    # at 7.8 s, the scenario's path) in which the feet carry less than half of it.
    $feetBefore = @($liftSeries | Where-Object { $_.t -ge 0.7 -and $_.t -le 2.0 } | ForEach-Object { [double]$_.foot_left_n + [double]$_.foot_right_n })
    $liftWeight = Average $feetBefore
    $carried = @()
    for ($i = 0; $i -lt [Math]::Min($liftSeries.Count, $liftHands.Count); $i++) {
        $frame = $liftSeries[$i]
        if ($frame.t -lt 4.0 -or $frame.t -gt 7.8) { continue }
        $feet = [double]$frame.foot_left_n + [double]$frame.foot_right_n
        if ($feet -lt 0.5 * $liftWeight) { $carried += ([double]$liftHands[$i].hand_left_gap_cm + [double]$liftHands[$i].hand_right_gap_cm) / 2 }
    }
    $liftFastest = [double]$liftRun.metrics.max_body_speed_mps
    $carriedS = $carried.Count / 90.0
    Row 'C31' 'Lifting the body is an effort that shows' "two hands of 300 N a hand on the chest rising 30 cm at 0.3 m/s: the feet carry under half the weight for $(Num $carriedS) s, the hands $(Num (Middle $carried) 'F1') cm behind their targets in the median there ($(Num (Least $carried) 'F1') to $(Num (Most $carried) 'F1')); the body $(if ($liftRun.metrics.fell -eq $true) { 'fell' } else { 'did not fall' }), $($liftRun.control.step_count) steps, its fastest part $(Num $liftFastest) m/s (grab_lift_two_hands of $suiteSays)" 'not found' 'the hands 10 cm or more behind their targets in the median while they carry more than half the weight; nothing launches (no part over 4 m/s); 300 N a hand (decision 46)' @(@((Middle $carried), 10, $null), @($liftFastest, $null, 4.0)) @{ carried_s = $carriedS; gap_median_cm = (Middle $carried); fastest_mps = $liftFastest }
} else {
    Row 'C31' 'Lifting the body is an effort that shows' 'the latest whole suite did not run grab_lift_two_hands (run Tools\suite.ps1)' 'not found' 'the hands 10 cm or more behind their targets in the median while they carry more than half the weight; nothing launches (no part over 4 m/s); 300 N a hand (decision 46)' @()
}

# C32: each throw's swing is its scenario's held path from its last still point to the grips' opening, both hands' mean, level; the
# body's way is the centre of mass's travel over the floor from the swing's start to 0.5 s after the release.
$throws = @()
foreach ($throwName in @($suiteRan.Keys | Where-Object { $_ -like 'grab_throw_*' } | Sort-Object)) {
    $throwDir = Suite-RunDir $throwName
    if (-not $throwDir) { continue }
    $throwSpec = Read-JsonFile (Join-Path $RepoRoot "Scenarios\$throwName.json")
    $throwSeries = Read-Columns (Join-Path $throwDir 'series.csv') @('t', 'com_x_cm', 'com_y_cm')
    $throwRun = Read-JsonFile (Join-Path $throwDir 'metrics.json')
    if (-not $throwSpec -or -not $throwSeries -or -not $throwRun) { continue }
    $swings = @()
    foreach ($throwEvent in @($throwSpec.events | Where-Object { $_.type -eq 'effector' })) {
        $path = @($throwEvent.path)
        for ($i = 1; $i -lt $path.Count; $i++) {
            if ([double]$path[$i - 1].grip -ge 0.5 -and [double]$path[$i].grip -lt 0.5) {
                $j = $i - 1
                while ($j -gt 0 -and [double]$path[$j - 1].grip -ge 0.5 -and (($path[$j - 1].location_cm -join ',') -ne ($path[$j].location_cm -join ','))) { $j-- }
                # The swing ends where the hands stop, which may be a pause before the grips open.
                $k = $i
                while ($k -gt $j + 1 -and (($path[$k - 1].location_cm -join ',') -eq ($path[$k].location_cm -join ','))) { $k-- }
                $swings += [pscustomobject]@{ x = [double]$path[$k].location_cm[0] - [double]$path[$j].location_cm[0]; y = [double]$path[$k].location_cm[1] - [double]$path[$j].location_cm[1]
                    s = [double]$path[$k].t - [double]$path[$j].t; release = [double]$throwEvent.t + [double]$path[$i].t }
                break
            }
        }
    }
    if ($swings.Count -eq 0) { continue }
    $swingX = Average @($swings | ForEach-Object { $_.x }); $swingY = Average @($swings | ForEach-Object { $_.y })
    $swingSeconds = Most @($swings | ForEach-Object { $_.s }); $release = Most @($swings | ForEach-Object { $_.release })
    $throwFrom = @($throwSeries | Sort-Object { [Math]::Abs($_.t - ($release - $swingSeconds)) })[0]
    $throwTo = @($throwSeries | Sort-Object { [Math]::Abs($_.t - ($release + 0.5)) })[0]
    if ($null -eq $throwFrom.com_x_cm -or $null -eq $throwTo.com_x_cm) { continue }
    $wayX = $throwTo.com_x_cm - $throwFrom.com_x_cm; $wayY = $throwTo.com_y_cm - $throwFrom.com_y_cm
    $angle = [Math]::Abs([Math]::Atan2($swingX * $wayY - $swingY * $wayX, $swingX * $wayX + $swingY * $wayY) * 180 / [Math]::PI)
    $outcome = if ($throwRun.metrics.fell -eq $true) { 'fell' } elseif ([int]$throwRun.control.step_count -gt 0) { 'stepped' } else { 'stood' }
    $throws += [pscustomobject]@{ name = $throwName; speed = [Math]::Sqrt($swingX * $swingX + $swingY * $swingY) / $swingSeconds / 100; angle = $angle
        travel = [Math]::Sqrt($wayX * $wayX + $wayY * $wayY); outcome = $outcome }
}
if ($throws.Count -gt 0) {
    $throwText = @($throws | Sort-Object speed | ForEach-Object { "$($_.name -replace '^grab_throw_', '') $(Num $_.speed 'F1') m/s: $(Num $_.angle 'F0') deg, $(Num $_.travel 'F0') cm, $($_.outcome)" }) -join '; '
    $standingThrows = @($throws | Where-Object { $_.name -like 'grab_throw_standing*' } | Sort-Object speed)
    # How much further the fastest standing throw carried the body than the slowest: under 0 the outcome does not grow with the swing.
    $throwGrowth = if ($standingThrows.Count -ge 2) { $standingThrows[-1].travel - $standingThrows[0].travel } else { $null }
    $grows = if ($standingThrows.Count -ge 2) { if ($standingThrows[-1].travel -gt $standingThrows[0].travel) { 'the standing throw goes further with the swing''s speed' } else { 'the standing throw does not go further with the swing''s speed: hands of 300 N lag a faster swing and push for less time' } } else { 'one standing throw' }
    Row 'C32' 'A throw goes where the hands throw' "$throwText; $grows (the grab_throw_* of $suiteSays; the swing is the held target's, the body's way its centre of mass's from the swing's start to 0.5 s after the release)" 'none' 'within 30 degrees; the outcome grows with the swing' @(@((Most @($throws | ForEach-Object { $_.angle })), $null, 30), @($throwGrowth, 0, $null)) @{ throws = $throws; standing_growth_cm = $throwGrowth }
} else {
    Row 'C32' 'A throw goes where the hands throw' 'the latest whole suite ran no grab_throw_* (run Tools\suite.ps1)' 'none' 'within 30 degrees; the outcome grows with the swing' @()
}

$nearStand = Find-NearStand
if ($nearStand) {
    $nearList = @($nearStand.results | ForEach-Object { [pscustomobject]@{ begun = $_.begun_near_afraid; lowerings = $_.lowerings; within = $_.turned_back_within_s; head = $_.lowered_head_down_mps; pelvis = $_.lowered_pelvis_down_mps } })
    $nearFrom = "$($nearList.Count) falls on $($nearStand.stands) stand(s) with a viewer near, of $($nearStand.written)"
} else {
    $nearList = @(Of-Suite 'protect_near_*' | ForEach-Object { [pscustomobject]@{ begun = $_.behaviour.begun_near_afraid; lowerings = @(Known $_.behaviour.lowerings).Count
        within = $_.behaviour.turned_back_within_s; head = $_.behaviour.lowered_head_down_mps; pelvis = $_.behaviour.lowered_pelvis_down_mps } })
    $nearFrom = "the $($nearList.Count) protect_near_* of $suiteSays, $(Left-Suite 'protect_near_*'); no stand with a viewer near (Tools\getup-seeds.ps1 -Near 70 -CommandAtS 3)"
}
if ($nearList.Count -gt 0) {
    $begunNear = @($nearList | Where-Object { $null -ne $_.begun -and [int]$_.begun -gt 0 }).Count
    $turnedBack = [double](@($nearList | ForEach-Object { [double]$_.lowerings }) | Measure-Object -Sum).Sum
    $turnedWithin = Most (Values $nearList 'within')
    $loweredHead = Most (Values $nearList 'head')
    $loweredPelvis = Most (Values $nearList 'pelvis')
    Row 'C33' 'A body the player stands over stays down, and one that was rising lowers itself' "$begunNear began an attempt afraid with the player near; $(Num $turnedBack 'F0') attempts turned back within $(Num $turnedWithin) s at most, the head down at $(Num $loweredHead) m/s at most and the pelvis at $(Num $loweredPelvis) ($nearFrom)" 'a reaction to a sight in 213 to 231 ms' '0 begun; given up within 0.5 s; the head under 2.0 m/s, the pelvis under 1.0' @(@($begunNear, $null, 0), @($turnedWithin, $null, 0.5), @($loweredHead, $null, 2.0), @($loweredPelvis, $null, 1.0)) @{ begun = $begunNear; turned_back = $turnedBack; within_s = $turnedWithin; head_mps = $loweredHead; pelvis_mps = $loweredPelvis }
} else {
    Row 'C33' 'A body the player stands over stays down, and one that was rising lowers itself' $noSuite 'a reaction to a sight in 213 to 231 ms' '0 begun; given up within 0.5 s; the head under 2.0 m/s, the pelvis under 1.0' @()
}

if ($suiteFacts.Count -gt 0) {
    $covers = @(Of-Suite 'protect_hit_*' | ForEach-Object { $coveredIn = $_.name; @(Known $_.behaviour.covers) | ForEach-Object { [pscustomobject]@{ name = $coveredIn; place = $_.place; one = [double]$_.one_within_s } } })
    $coverTimes = @($covers | Where-Object { $_.one -ge 0 } | ForEach-Object { $_.one })
    $coverNever = @($covers | Where-Object { $_.one -lt 0 }).Count
    $coverPlaces = @($covers | ForEach-Object { $_.place } | Sort-Object -Unique) -join ', '
    Row 'C34' 'The protective pose covers the place' "one forearm within 10 cm of the place $(Num (Least $coverTimes)) to $(Num (Most $coverTimes)) s after the hit in $($coverTimes.Count) of $($covers.Count) covers ($coverPlaces), $coverNever never (the protect_hit_* of $suiteSays, $(Left-Suite 'protect_hit_*'))" 'not found' 'within 0.6 s (the palms of C43 for the 10 and 15 cm since decision 98)' @(@($coverNever, $null, 0), @((Most $coverTimes), $null, 0.6)) @{ least_s = (Least $coverTimes); most_s = (Most $coverTimes); never = $coverNever }

    $drags = @(Of-Suite 'drag_lying_*')
    $dragStruggles = @($drags | ForEach-Object { @(Known $_.behaviour.struggles) })
    $struggled = @($drags | Where-Object { @(Known $_.behaviour.struggles | Where-Object { $_.struggles -eq $true }).Count -gt 0 }).Count
    $freedAfter = @(Values $dragStruggles 'freed_after_s')
    Row 'C35' 'Dragged, it struggles by chance and breaks free by mechanics' "a struggle drawn in $struggled of $($drags.Count) drags (the drag_lying_* of $suiteSays, one seed each; $(Left-Suite 'drag_lying_*')); free after $(Num (Least $freedAfter)) to $(Num (Most $freedAfter)) s in $($freedAfter.Count); the stand of drags on seeds is not built" 'not found' 'struggles in 40 to 60% of drags; 35 to 65% of attempts free it' @() @{ struggled = $struggled; drags = $drags.Count }

    $guardBoth = @(Of-Suite 'guard_both_*')
    $guardsBoth = @($guardBoth | Where-Object { [double]$_.perception.guards_both -gt 0 }).Count
    $guardAll = @(Of-Suite 'guard_*')
    $falseAlarms = [double](@($guardAll | ForEach-Object { [double]$_.perception.false_alarms }) | Measure-Object -Sum).Sum
    Row 'C36' 'Hands near the face are guarded with both arms' "both forearms raised in $guardsBoth of $($guardBoth.Count) guard_both_* ($(Left-Suite 'guard_both_*')), $(Num $falseAlarms 'F0') false alarms in the $($guardAll.Count) guard_* ($suiteSays, $(Left-Suite 'guard_*')); the forearms' distance from the line of the hand to the face not read" 'the defensive space ends 20 to 40 cm from the face' 'both forearms within 10 cm of the line within 0.5 s; nothing beyond 40 cm' @() @{ both = $guardsBoth; false_alarms = $falseAlarms }
} else {
    Row 'C34' 'The protective pose covers the place' $noSuite 'not found' 'within 0.6 s' @()
    Row 'C35' 'Dragged, it struggles by chance and breaks free by mechanics' $noSuite 'not found' 'struggles in 40 to 60% of drags; 35 to 65% of attempts free it' @()
    Row 'C36' 'Hands near the face are guarded with both arms' $noSuite 'the defensive space ends 20 to 40 cm from the face' 'both forearms within 10 cm of the line within 0.5 s; nothing beyond 40 cm' @()
}
Row 'C37' 'A moderate hit to the face is held' 'read as C41 since decision 98 (the palm on the struck place)' 'not found' 'C41''s' @()

if ($suiteFacts.Count -gt 0) {
    # By the body's own sum of the hit (decision 43): moderate 40 to 100 N*s, strong from 100.
    $doubled = @($suiteFacts | Where-Object { [double]$_.double_overs -gt 0 -and $null -ne $_.belly_ns -and [double]$_.belly_ns -lt 100 })
    $doubledFell = @($doubled | Where-Object { $_.fell }).Count
    $strong = @($suiteFacts | Where-Object { $null -ne $_.belly_ns -and [double]$_.belly_ns -ge 100 })
    $curled = @($strong | Where-Object { [double]$_.behaviour.belly_curls -gt 0 }).Count
    Row 'C38' 'The groin and the solar plexus: a moderate hit bends the body, a strong one curls it on the floor' "$doubledFell of $($doubled.Count) bodies doubled over by 40 to 100 N*s fell; of $($strong.Count) hit with 100 N*s or more $curled curled ($suiteSays, $(Left-Where { $null -ne $_.belly_ns -and ([double]$_.belly_ns -ge 100 -or [double]$_.double_overs -gt 0) })); how long the curl is held not read; the hands are C42's and C43's" 'not found' 'moderate: no fall; strong: curled 2 s or more' @(, @($doubledFell, $null, 0)) @{ doubled = $doubled.Count; doubled_fell = $doubledFell; strong = $strong.Count; curled = $curled }
} else {
    Row 'C38' 'The groin and the solar plexus: a moderate hit bends the body, a strong one curls it on the floor' $noSuite 'not found' 'moderate: no fall; strong: curled 2 s or more' @()
}

if ($suiteFacts.Count -gt 0) {
    # A get_up told while the body is already getting up has that for its motion (its first motion is the tell, by definition), and
    # an offer that waited for a cover or for the body to lie (decision 94) reaches when the wait is over: both said apart, not judged.
    $commandList = @($suiteFacts | ForEach-Object { $toldIn = $_.name; $states = @(Known $_.states); $itsOffers = @(Known $_.behaviour.offers); @($_.commands) | ForEach-Object {
        $tellS = [double]$_.tell_s
        $stateThen = @($states | Where-Object { [double]$_.t -le $tellS + 1e-6 })
        $rising = [string]$_.command -eq 'get_up' -and $stateThen.Count -gt 0 -and $stateThen[-1].state -eq 'get_up'
        # A give_hand whose offer waited: its first motion is the reach after the wait.
        $waited = @($itsOffers | Where-Object { [Math]::Abs([double]$_.tell_s - $tellS) -lt 0.001 -and [string]$_.waited -ne '' }).Count -gt 0
        [pscustomobject]@{ name = $toldIn; command = [string]$_.command; answer = [string]$_.answer; motion = $_.first_motion_after_s; rising = $rising; waited = $waited } } })
    $risingTold = @($commandList | Where-Object { $_.rising })
    $waitedTold = @($commandList | Where-Object { $_.waited -and -not $_.rising })
    $commandList = @($commandList | Where-Object { -not $_.rising -and -not $_.waited })
    $moved = @($commandList | Where-Object { $null -ne $_.motion } | Sort-Object { [double]$_.motion })
    $answers = @($commandList | ForEach-Object { ($_.answer -split ':')[0] } | Group-Object | Sort-Object Count -Descending | ForEach-Object { '{0} {1}' -f $_.Count, $_.Name }) -join ', '
    $allOffers = @($suiteFacts | ForEach-Object { @(Known $_.behaviour.offers) })
    $waitedOffers = @($allOffers | Where-Object { [string]$_.waited -ne '' })
    $offered = @($allOffers | Where-Object { [string]$_.waited -eq '' -and $_.ended -eq 'taken' })
    $offerGap = Most (Values $offered 'gap_min_cm')
    $offerReach = Most (Values $offered 'reach_after_s')
    $waitedReach = @(Values $waitedOffers 'reach_after_s')
    $movedText = 'no first motion'
    if ($moved.Count -gt 0) { $movedText = "the first motion $(Num ([double]$moved[0].motion)) s ($($moved[0].name)) to $(Num ([double]$moved[-1].motion)) s ($($moved[-1].name))" }
    $commandText = "$movedText after $($moved.Count) of $($commandList.Count) commands ($answers); a hand taken in $($offered.Count) offers that did not wait, the least gap to the player's $(Num $offerGap 'F1') cm at most over the whole offer, the reach begun $(Num $offerReach) s after the command at most (when the gap first came within 10 cm is not recorded: that bound not read); apart, not judged: $($risingTold.Count) get_up told while the body was already getting up (its motion is the tell), $($waitedOffers.Count) offers that waited and their $($waitedTold.Count) commands (decision 94; for $(@($waitedOffers | ForEach-Object { "$($_.waited)" }) -join ', '), the reach begun $(Num (Least $waitedReach)) to $(Num (Most $waitedReach)) s after) ($suiteSays; $(Left-Where { @($_.commands).Count -gt 0 }))"
    $motionTimes = @($moved | ForEach-Object { [double]$_.motion })
    if ($nearStand) {
        $standMotions = @(Values @($nearStand.results) 'command_motion_s')
        if ($standMotions.Count -gt 0) {
            $commandText += "; on the stand with a viewer near $(Num (Least $standMotions)) to $(Num (Most $standMotions)) s after $($standMotions.Count) commands"
            $motionTimes += $standMotions
        }
    }
    $commandText += '; jump not built (M4b)'
    Row 'C39' 'A command is taken up in a person''s time, then done or refused with a reason' $commandText 'a reaction to a light 213 to 231 ms' 'the first motion within 0.2 to 1.0 s; a hand within 10 cm within 1.5 s' @(@((Least $motionTimes), 0.2, 1.0), @((Most $motionTimes), 0.2, 1.0)) @{ motion_least_s = (Least $motionTimes); motion_most_s = (Most $motionTimes); offer_gap_cm = $offerGap; offer_reach_s = $offerReach; told_rising = $risingTold.Count; offers_waited = $waitedOffers.Count }
} else {
    Row 'C39' 'A command is taken up in a person''s time, then done or refused with a reason' $noSuite 'a reaction to a light 213 to 231 ms' 'the first motion within 0.2 to 1.0 s; a hand within 10 cm within 1.5 s' @()
}
Row 'C40' 'Seated, the seat carries the body and the seated verbs end as the owner said' 'not built (M4b)' 'a fall sitting down is 18% slower at the floor' 'the seat carries 60%; the outcomes in 45 of 50' @()

if ($suiteFacts.Count -gt 0) {
    # L3's own holds of the face (the palm_* of the suite) on a body that stands, with no hold of the belly in the same run.
    $faceHolds = @(Of-Suite 'palm_*' | Where-Object { $null -ne $_.behaviour.face_hold_hand -and -not $_.fell -and [double]$_.behaviour.belly_holds -eq 0 } | ForEach-Object {
        $held = $_
        $hand = 1
        if ($held.behaviour.face_hold_hand -eq 'left') { $hand = 0 }
        # The blow's side: a blow from a side on the head (the scenario's impulse), moving the body to its right came from its left.
        $side = $null
        $blowOnHead = @((Read-JsonFile (Join-Path $RepoRoot "Scenarios\$($held.name).json")).events | Where-Object { $_.type -eq 'impulse' -and $_.body -eq 'head' })
        if ($blowOnHead.Count -gt 0 -and [Math]::Abs([double]$blowOnHead[0].direction[0]) -gt [Math]::Abs([double]$blowOnHead[0].direction[1])) {
            $side = if ([double]$blowOnHead[0].direction[0] -lt 0) { 'left' } else { 'right' }
        }
        [pscustomobject]@{ name = $held.name; hand = $held.behaviour.face_hold_hand; side = $side; gap = @($held.behaviour.palm_gap_min_cm)[$hand]; touch = @($held.behaviour.palm_touch_s)[$hand]
            press = @($held.behaviour.palm_press_max_n)[$hand]; held = @($held.behaviour.palm_held_s)[$hand] } })
    $faceGap = Most (Values $faceHolds 'gap')
    $faceTouch = Least (Values $faceHolds 'touch')
    $facePress = Most (Values $faceHolds 'press')
    $faceHeld = @(Values $faceHolds 'held')
    $fromSide = @($faceHolds | Where-Object { $_.side })
    $sideHand = @($fromSide | Where-Object { $_.side -eq $_.hand }).Count
    $worstFace = @($faceHolds | Sort-Object { -[double]$_.press })[0]
    Row 'C41' 'The struck place is held by a palm that touches it, by the hand of the side the blow came from' "the palm's least gap $(Num (Least (Values $faceHolds 'gap'))) to $(Num $faceGap) cm, within 1 cm for $(Num $faceTouch) s at least, held $(Num (Least $faceHeld) 'F1') to $(Num (Most $faceHeld) 'F1') s; the hardest press over the whole hold $(Num $facePress 'F0') N ($($worstFace.name); not judged: the limit is the press as the palm arrives, which is not recorded); the hand of the blow's side in $sideHand of $($fromSide.Count) blows from a side ($($faceHolds.Count) holds of the face in the palm_* of $suiteSays, $(Left-Where { $_.name -like 'palm_*' -and $null -ne $_.behaviour.face_hold_hand }))" 'the owner''s eye' 'within 1 cm for 0.6 s; 60 N or less as it arrives; held 2 to 3 s (decision 136)' @(@($faceGap, $null, 1.0), @($faceTouch, 0.6, $null), @((Least $faceHeld), 2, 3), @((Most $faceHeld), 2, 3)) @{ gap_cm = $faceGap; touch_s = $faceTouch; press_n = $facePress; side_hand = $sideHand; from_side = $fromSide.Count }

    # Doubled over standing, no hold of the face in the same run: the nearer palm is the lower one, on the trunk.
    $bellyRuns = @($suiteFacts | Where-Object { [double]$_.behaviour.belly_holds -gt 0 -and $null -eq $_.behaviour.face_hold_hand -and [double]$_.double_overs -gt 0 -and -not $_.fell })
    $lowerPalm = @($bellyRuns | ForEach-Object { Least @(@($_.behaviour.palm_gap_min_cm) | Where-Object { $null -ne $_ } | ForEach-Object { [double]$_ }) } | Where-Object { $null -ne $_ })
    Row 'C42' 'Hands at a struck belly or groin lie on it, the elbows by the body' "the lower palm $(Num (Least $lowerPalm) 'F1') to $(Num (Most $lowerPalm) 'F1') cm from the trunk, taken as the nearer of the two (which palm is the lower is not recorded; $($bellyRuns.Count) bodies doubled over in $suiteSays, $(Left-Where { [double]$_.behaviour.belly_holds -gt 0 -and $null -eq $_.behaviour.face_hold_hand -and [double]$_.double_overs -gt 0 -and -not $_.fell })); the elbows not read" 'the owner''s eye' 'the lower palm within 6 cm (decision 136); the elbows by the trunk' @(, @((Most $lowerPalm), $null, 6)) @{ lower_palm_cm = (Most $lowerPalm) }

    # The covers of C34 with their palms (protect_hit_* and the palm_cover_*): the nearer palm's least gap by place; the head's elbows.
    # Two scenarios that make the same run (both hashes alike) are counted once. A palm's least gap is the run's over every palm hold,
    # so a run whose body also held its face (knocked down by a blow on the head, or standing) gives the face's palm under the
    # cover's place: its gaps are left out (its elbows stay).
    $coverMatch = { ($_.name -like 'protect_hit_*' -or $_.name -like 'palm_cover_*') -and @(Known $_.behaviour.covers).Count -gt 0 }
    $coverAll = @($suiteFacts | Where-Object $coverMatch)
    $coverRuns = @($coverAll | Group-Object hash | ForEach-Object { $_.Group[0] })
    $coverTwins = $coverAll.Count - $coverRuns.Count
    $coverFaced = @($coverRuns | Where-Object { [double]$_.behaviour.knockdown_face_holds -gt 0 -or [double]$_.behaviour.knockdown_face_given_up -gt 0 -or $null -ne $_.behaviour.face_hold_hand })
    $facedNames = @($coverFaced | ForEach-Object { $_.name })
    $palmsByPlace = @($coverRuns | Where-Object { $facedNames -notcontains $_.name } | ForEach-Object { $place = @(Known $_.behaviour.covers)[0].place; $gap = Least @(@($_.behaviour.palm_gap_min_cm) | Where-Object { $null -ne $_ } | ForEach-Object { [double]$_ }); if ($null -ne $gap) { [pscustomobject]@{ place = $place; gap = $gap } } })
    $nearerPalm = @($palmsByPlace | Group-Object place | ForEach-Object { $gaps = @($_.Group | ForEach-Object { $_.gap }); '{0} {1} to {2}' -f $_.Name, (Num (Least $gaps) 'F1'), (Num (Most $gaps) 'F1') }) -join ', '
    $elbows = @(Values $coverRuns 'behaviour.cover_head_elbow_gap_mean_cm')
    Row 'C43' 'On the floor the hands hold the struck place, and the head''s cover has its elbows together' "the nearer palm's least gap by place, cm: $nearerPalm ($($facedNames.Count) runs that also held the face left out: $($facedNames -join ', ')); the head's cover with its elbows $(Num (Least $elbows) 'F0') to $(Num (Most $elbows) 'F0') cm apart on average ($($elbows.Count) covers of the head; the $($coverRuns.Count) protect_hit_* and palm_cover_* of $suiteSays, $coverTwins alike in both hashes to another counted once, $(Left-Where $coverMatch))" 'the trunk 2.6 to 3.0 cm, the groin 8.8, a leg 5.3 (the nearer palm)' 'the nearer palm within the human figure by place: the trunk 3 cm, the groin 8.8, a leg 5.3; the head''s elbows 45 cm apart or less (decision 461)' @(@((Most @($palmsByPlace | Where-Object { $_.place -eq 'trunk' } | ForEach-Object { $_.gap })), $null, 3.0), @((Most @($palmsByPlace | Where-Object { $_.place -eq 'groin' } | ForEach-Object { $_.gap })), $null, 8.8), @((Most @($palmsByPlace | Where-Object { $_.place -eq 'leg' } | ForEach-Object { $_.gap })), $null, 5.3), @((Most $elbows), $null, 45)) @{ elbows_cm = (Most $elbows) }

    $knockedRuns = @($suiteFacts | Where-Object { [double]$_.behaviour.knockdown_face_holds -gt 0 -or [double]$_.behaviour.knockdown_face_given_up -gt 0 })
    $facesHeld = [double](@($knockedRuns | ForEach-Object { [double]$_.behaviour.knockdown_face_holds }) | Measure-Object -Sum).Sum
    $facesGivenUp = [double](@($knockedRuns | ForEach-Object { [double]$_.behaviour.knockdown_face_given_up }) | Measure-Object -Sum).Sum
    $knockdownFace = @(Of-Suite 'palm_knockdown_face')[0]
    $knockdownText = ''
    if ($knockdownFace) { $knockdownText = "; in palm_knockdown_face the palms' least gaps $((@($knockdownFace.behaviour.palm_gap_min_cm) | ForEach-Object { Num $_ 'F1' }) -join ' and ') cm, the face held $(Num $knockdownFace.behaviour.knockdown_face_s 'F1') s" }
    Row 'C44' 'Knocked down by a blow to the head, the body on the floor holds its face' "the face held after $(Num $facesHeld 'F0') knockdowns, given up after $(Num $facesGivenUp 'F0') ($($knockedRuns.Count) scenarios of $suiteSays, $(Left-Where { [double]$_.behaviour.knockdown_face_holds -gt 0 -or [double]$_.behaviour.knockdown_face_given_up -gt 0 }))$knockdownText; from when not read" 'the owner''s eye' 'both palms on the face within 1 s of lying, until it gets up' @() @{ held = $facesHeld; given_up = $facesGivenUp }
} else {
    Row 'C41' 'The struck place is held by a palm that touches it, by the hand of the side the blow came from' $noSuite 'the owner''s eye' 'within 1 cm for 0.6 s; 60 N or less; held 2 to 3 s (decision 136)' @()
    Row 'C42' 'Hands at a struck belly or groin lie on it, the elbows by the body' $noSuite 'the owner''s eye' 'the lower palm within 6 cm (decision 136); the elbows by the trunk' @()
    Row 'C43' 'On the floor the hands hold the struck place, and the head''s cover has its elbows together' $noSuite 'the trunk 2.6 to 3.0 cm, the groin 8.8, a leg 5.3 (the nearer palm)' 'the nearer palm within the human figure by place: the trunk 3 cm, the groin 8.8, a leg 5.3; the head''s elbows 45 cm apart or less (decision 461)' @()
    Row 'C44' 'Knocked down by a blow to the head, the body on the floor holds its face' $noSuite 'the owner''s eye' 'both palms on the face within 1 s of lying, until it gets up' @()
}

$matrix = Find-Table 'push' 'matrix' 'matrix.json' { param($d) $d.rules -eq 'l2' -and [double]$d.push_seconds -eq 0 -and @($d.results | Where-Object { [double]$_.impulse_ns -eq 30 }).Count -gt 0 }
if ($matrix) {
    $matrixRuns = @($matrix.data.results)
    $chest30 = @($matrixRuns | Where-Object { $_.body -eq 'spine_04' -and [double]$_.impulse_ns -eq 30 })
    $light = @($matrixRuns | Where-Object { [double]$_.impulse_ns -eq 10 })
    $matrixFailed = @($matrixRuns | Where-Object { $_.verdict -eq 'fail' }).Count
    Row 'C45' 'A push into the upper trunk is stepped off' "the chest at 30 N*s stepped off in $(@($chest30 | Where-Object { $_.outcome -eq 'stepped' }).Count) of $($chest30.Count); at 10 N*s $(@($light | Where-Object { $_.outcome -eq 'stepped' }).Count) of $($light.Count) stepped; $matrixFailed of $($matrixRuns.Count) pushes break the matrix's table (rules l2, the push matrix of $($matrix.written))" 'a step from a platform pulse of 0.45 to 0.65 m/s' 'a step from 30 N*s into the upper trunk (the owner''s; the matrix''s table)' @(, @($matrixFailed, $null, 0)) @{ failed = $matrixFailed; written = $matrix.written }
} else {
    Row 'C45' 'A push into the upper trunk is stepped off' 'no push matrix to read (run Tools\push-matrix.ps1)' 'a step from a platform pulse of 0.45 to 0.65 m/s' 'a step from 30 N*s into the upper trunk (the owner''s; the matrix''s table)' @()
}

# After the blows of 30 and 80 N*s on the chest that the body stood (this set), and the kicks at a leg the suite has it stand.
$steppedOff = @(Of 'push' | Where-Object { $_.control.end_state -eq 'standing' })
$feetApart = @(Values $steppedOff 'control.stance.feet_apart_error_cm' | ForEach-Object { [Math]::Abs($_) })
$feetForeAft = @(Values $steppedOff 'control.stance.feet_fore_aft_cm' | ForEach-Object { [Math]::Abs($_) })
$supportKnee = @(Values $steppedOff 'control.stance.support_knee_max_deg')
# The support knee by the blow's impulse, not judged: 35 degrees is a proposal to be set on films, and the owner passed 55 (decision 118).
$kneeText = @(foreach ($ns in @(30, 80)) {
    $these = @(Values @($steppedOff | Where-Object { $_.scenario -like ('push_{0:000}_*' -f $ns) }) 'control.stance.support_knee_max_deg')
    if ($these.Count -gt 0) { '{0} to {1} after {2} N*s' -f (Num (Least $these) 'F0'), (Num (Most $these) 'F0'), $ns }
}) -join ', '
$followed = @($steppedOff | Where-Object { [double]$_.control.follow_step_count -gt 0 }).Count
$kickText = ''
$kickSteps = @()
if ($suiteFacts.Count -gt 0) {
    $kicked = @(Of-Suite 'legs_kick_*' | Where-Object { -not $_.fell })
    # Steps for balance, a regrouping step not counted (as the scenarios' max_recovery_steps).
    $kickSteps = @($kicked | ForEach-Object { [double]$_.recovery_steps - [double]$_.regroup_steps })
    $kickText = "; steps for balance after a kick at a leg it stood: $(Num (Most $kickSteps) 'F0') at most ($($kicked.Count) legs_kick_* of $suiteSays, $(Left-Where { $_.name -like 'legs_kick_*' -and -not $_.fell }))"
}
Row 'C46' 'After a step the body stays where it went, and its feet come back to a stance' "the other foot followed in $followed of $($steppedOff.Count) blows on the chest; at the end the feet $(Num (Most $feetApart) 'F1') cm from the stance's width and $(Num (Most $feetForeAft) 'F1') cm fore and aft at most; the support knee's largest bend, degrees: $kneeText (not judged: the 35 degrees is to be set on films, and the owner passed 55, decision 118)$kickText" 'the owner''s eye' 'within 4 cm apart and 8 cm fore and aft; a knee to 35 degrees; 3 steps after a kick' @(@((Most $feetApart), $null, 4), @((Most $feetForeAft), $null, 8), @((Most $kickSteps), $null, 3)) @{ feet_apart_cm = (Most $feetApart); fore_aft_cm = (Most $feetForeAft); knee_deg = (Most $supportKnee); kick_steps = (Most $kickSteps) }

# The suite's blows of the same impulse on the same body, from a side, in another state, over this set's on a standing body.
$standingTravel = @{ head = (Get-JsonPath (@($runs['side_head_015'].control.blows)[0]) 'travel_cm'); spine_04 = (Get-JsonPath (@($runs['side_trunk_050'].control.blows)[0]) 'travel_cm') }
$sameImpulse = @{ head = 15.0; spine_04 = 50.0 }
$shares = @()
foreach ($fact in $suiteFacts) {
    foreach ($blow in @($fact.blows)) {
        if (-not $sameImpulse.ContainsKey([string]$blow.body) -or [Math]::Abs([double]$blow.impulse_ns - $sameImpulse[[string]$blow.body]) -gt 0.01) { continue }
        if (@('lying', 'get_up') -notcontains $blow.state -or $null -eq $blow.travel_cm -or $null -eq $standingTravel[[string]$blow.body]) { continue }
        # From a side: the scenario's impulse at that time on that body is level (a blow down into a lying body is another blow).
        $impulseEvent = @((Read-JsonFile (Join-Path $RepoRoot "Scenarios\$($fact.name).json")).events | Where-Object { $_.type -eq 'impulse' -and $_.body -eq $blow.body -and [Math]::Abs([double]$_.t - [double]$blow.t) -lt 0.001 })[0]
        if (-not $impulseEvent -or [Math]::Abs([double]$impulseEvent.direction[2]) -gt 0.5) { continue }
        # A blow, as this set's: no duration, or one under a frame and a half (Scenarios\README.md); a push of the same impulse is another thing.
        if ($null -ne $impulseEvent.duration_s -and [double]$impulseEvent.duration_s -ge 1.5 / 90.0) { continue }
        $shares += [pscustomobject]@{ name = $fact.name; body = [string]$blow.body; state = $blow.state; share = [double]$blow.travel_cm / [double]$standingTravel[[string]$blow.body] }
    }
}
$shareText = @(foreach ($body in @('head', 'spine_04')) {
    foreach ($state in @('lying', 'get_up')) {
        $these = @($shares | Where-Object { $_.body -eq $body -and $_.state -eq $state } | ForEach-Object { $_.share })
        if ($these.Count -gt 0) { '{0} {1} {2} to {3} ({4})' -f $(if ($body -eq 'head') { 'the head' } else { 'the chest' }), $(if ($state -eq 'lying') { 'lying' } else { 'getting up' }), (Num (Least $these)), (Num (Most $these)), $these.Count }
    }
}) -join ', '
$shareLeast = Least @($shares | ForEach-Object { $_.share })
$sharesFrom = if ($suiteFacts.Count -gt 0) { "$suiteSays, $(Left-Where { @($_.blows | Where-Object { $sameImpulse.ContainsKey([string]$_.body) -and [Math]::Abs([double]$_.impulse_ns - $sameImpulse[[string]$_.body]) -le 0.01 -and @('lying', 'get_up') -contains $_.state }).Count -gt 0 })" } else { $noSuite }
# Under -Tune the standing travel is this set's, with those values, and the lying and rising travel the suite's, with the files'.
if ($Tune) { $sharesFrom += '; under -Tune the lying and rising figures are still the suite''s, with the files'' values' }
Row 'C47' 'A struck part moves with the blow in every state' "over the standing body's travel in 0.2 s (the head $(Num $standingTravel.head 'F1') cm after 15 N*s, the chest $(Num $standingTravel.spine_04 'F1') cm after 50 N*s, from a side): $shareText (the blows from a side of $sharesFrom; a covered body is not told apart from a lying one)" 'the owner''s eye: as when it stands' '0.4 or more of the standing body''s travel (decision 463)' @(, @($shareLeast, 0.4, $null)) @{ least_share = $shareLeast; head_standing_cm = $standingTravel.head; chest_standing_cm = $standingTravel.spine_04 }

# Both hands on the floor before the trunk (a hand or its forearm on each side, in an earlier frame than any body of the trunk), by
# hand forward and sideways and by blows to a side; a fall forward from a blow stays as it is (reported).
function Test-BothHandsFirst($Run) {
    $touches = @(Known $Run.control.fall.touches)
    $trunkT = Least @($touches | Where-Object { $_.bone -notmatch '^(neck|head|upperarm|lowerarm|hand|ball|thigh|calf|foot)' } | ForEach-Object { [double]$_.t })
    $leftT = Least @($touches | Where-Object { $_.bone -match '^(hand|lowerarm)_l$' } | ForEach-Object { [double]$_.t })
    $rightT = Least @($touches | Where-Object { $_.bone -match '^(hand|lowerarm)_r$' } | ForEach-Object { [double]$_.t })
    if ($null -eq $leftT -or $null -eq $rightT) { return $false }
    if ($null -eq $trunkT) { return $true }
    return ($leftT -lt $trunkT - 1e-6 -and $rightT -lt $trunkT - 1e-6)
}
$catchFalls = @($handNotBack) + @($byBlow | Where-Object { (Get-FallWay $_) -eq 'side' })
$blowForward = @($byBlow | Where-Object { (Get-FallWay $_) -eq 'forward' })
$bothFirst = @($catchFalls | Where-Object { Test-BothHandsFirst $_ }).Count
# Decision 462: both hands in a fall straight ahead (within 30 degrees of the way the body faces, 60 to 120), a hand first in one to a
# side or aslant (C14's figure), as the owner took L5's falls (decision 183).
function Test-StraightAhead($Run) { $angle = [double]$Run.control.fall.direction_deg; return ($angle -ge 60 -and $angle -le 120) }
function Test-HandFirst($Run) {
    $touches = @(Known $Run.control.fall.touches)
    $trunkT = Least @($touches | Where-Object { $_.bone -notmatch '^(neck|head|upperarm|lowerarm|hand|ball|thigh|calf|foot)' } | ForEach-Object { [double]$_.t })
    $handT = Least @($touches | Where-Object { $_.bone -match '^(hand|lowerarm)_(l|r)$' } | ForEach-Object { [double]$_.t })
    if ($null -eq $handT) { return $false }
    if ($null -eq $trunkT) { return $true }
    return ($handT -lt $trunkT - 1e-6)
}
$aheadFalls = @($catchFalls | Where-Object { Test-StraightAhead $_ })
$asideFalls = @($catchFalls | Where-Object { -not (Test-StraightAhead $_) })
$aheadBoth = @($aheadFalls | Where-Object { Test-BothHandsFirst $_ })
$asideHand = @($asideFalls | Where-Object { Test-HandFirst $_ })
$caughtFalls = @($aheadBoth) + @($asideHand)
$missedNames = @($catchFalls | Where-Object { $caughtFalls -notcontains $_ } | ForEach-Object { $_.scenario })
$bothShare = $null
if ($catchFalls.Count -gt 0) { $bothShare = $caughtFalls.Count / $catchFalls.Count }
$elbowBends = @(Values $catchFalls 'control.fall.r3.elbow_left_at_touch_deg') + @(Values $catchFalls 'control.fall.r3.elbow_right_at_touch_deg')
Row 'C48' 'Falling forward or to a side, the body lands on both hands, turned to the floor' "both hands down before the trunk in $($aheadBoth.Count) of $($aheadFalls.Count) falls straight ahead, a hand first in $($asideHand.Count) of $($asideFalls.Count) to a side or aslant (not: $(if ($missedNames.Count -gt 0) { $missedNames -join ', ' } else { 'none' })); both hands in $bothFirst of all $($catchFalls.Count) by hand forward and sideways and by blows to a side ($(@($blowForward | Where-Object { Test-BothHandsFirst $_ }).Count) of $($blowForward.Count) by blows forward, which stay as they are); the elbows bent $(Num (Least $elbowBends) 'F0') to $(Num (Most $elbowBends) 'F0') degrees at the touch ($($elbowBends.Count) hands); the chest's turn not read" '98% land a hand first (C14)' 'both hands before the trunk straight ahead, a hand first to a side or aslant (decision 462); the elbows bent 60 to 100 degrees' @(@($bothShare, 1.0, $null), @((Least $elbowBends), 60, 100), @((Most $elbowBends), 60, 100)) @{ both_share = $bothShare; elbow_least_deg = (Least $elbowBends); elbow_most_deg = (Most $elbowBends) }

$firstSeconds = @($getupFrom | ForEach-Object { @(Known $_.control.get_up.first_seconds) })
$firstHand = @(Values $firstSeconds 'hand_mps')
$firstFoot = @(Values $firstSeconds 'foot_mps')
# Decision 459: a clip begun after a roll is a start of its own (after_roll); the limit is the row's human figure, 2.6 m/s, at the 90th percentile.
$afterRoll = @($firstSeconds | Where-Object { $_.PSObject.Properties['after_roll'] -and $_.after_roll })
$afterHand = @(Values $afterRoll 'hand_mps')
$afterText = if ($afterRoll.Count -gt 0) { "; of them $($afterRoll.Count) clips begun after a roll, the hand $(Num (Middle $afterHand)) in the median, $(Num (ShareAt $afterHand 0.9)) at the 90th" } else { '' }
Row 'C49' 'A get-up begins without a jerk' "in its first second the fastest hand $(Num (Middle $firstHand)) m/s in the median, $(Num (ShareAt $firstHand 0.9)) at the 90th percentile, $(Num (Most $firstHand)) at most; the fastest foot $(Num (Middle $firstFoot)), $(Num (ShareAt $firstFoot 0.9)), $(Num (Most $firstFoot)) ($($firstSeconds.Count) starts$afterText; $from)" 'a hand at 1.4 to 2.6 m/s' 'no hand or foot faster than 2.6 m/s at the 90th percentile of the starts (decision 459)' @(@((ShareAt $firstHand 0.9), $null, 2.6), @((ShareAt $firstFoot 0.9), $null, 2.6)) @{ hand_median_mps = (Middle $firstHand); hand_p90_mps = (ShareAt $firstHand 0.9); hand_most_mps = (Most $firstHand); foot_most_mps = (Most $firstFoot); after_roll_hand_p90_mps = (ShareAt $afterHand 0.9) }

if ($suiteFacts.Count -gt 0) {
    $graded = @(Of-Suite 'guard_graded_*')
    $gradedFace = @(Values $graded 'perception.graded_face_s')
    Row 'C50' 'A hand near the face is guarded against, and it reads as a guard' "the graded guard at the face in $(@($gradedFace | Where-Object { $_ -gt 0 }).Count) of $($graded.Count) guard_graded_* ($(Num (Least $gradedFace) 'F1') to $(Num (Most $gradedFace) 'F1') s; $suiteSays, $(Left-Suite 'guard_graded_*')); the film is the owner's" 'the defensive space, 20 to 40 cm (C36)' 'the owner''s yes on the film' @() @{ at_face = @($gradedFace | Where-Object { $_ -gt 0 }).Count }

    # On its back (no breath on the chest in the run) and on its chest or half on a side (decision 158: 1.9 s there).
    $breathing = @(Of-Suite 'breath_lying*')
    $onBack = @($breathing | Where-Object { [double]$_.behaviour.breath_front_max -eq 0 })
    $onFront = @($breathing | Where-Object { [double]$_.behaviour.breath_front_max -gt 0 })
    $backStill = Most (Values $onBack 'lying_still')
    $frontStill = Most (Values $onFront 'lying_still')
    Row 'C51' 'A lying body breathes' "still for $(Num $backStill) s at most on its back, $(Num $frontStill) s on its chest or half on a side (the $($breathing.Count) breath_lying* of $suiteSays, $(Left-Suite 'breath_lying*'), $($onBack.Count) on its back; C18 has this set's falls)" '12 to 20 breaths a minute' '1.0 s; 1.9 s on its chest (decision 158)' @(@($backStill, $null, 1.0), @($frontStill, $null, 1.9)) @{ back_s = $backStill; front_s = $frontStill }
} else {
    Row 'C50' 'A hand near the face is guarded against, and it reads as a guard' $noSuite 'the defensive space, 20 to 40 cm (C36)' 'the owner''s yes on the film' @()
    Row 'C51' 'A lying body breathes' $noSuite '12 to 20 breaths a minute' '1.0 s; 1.9 s on its chest (decision 158)' @()
}

# --- Beside the criteria: the pose's likeness, the time beyond the joints' ranges, the head -------------------------------------

$beside = @()
foreach ($set in @('stand', 'push', 'strike', 'blow', 'hand', 'getup')) {
    $list = @(Of $set)
    $beside += [pscustomobject][ordered]@{
        set = $set; runs = $list.Count
        pose_mean_deg = $(if ($NoPrior) { $null } else { Average (Values $list 'metrics.pose_prior.mean_deg') })
        pose_p95_deg = $(if ($NoPrior) { $null } else { Most (Values $list 'metrics.pose_prior.p95_deg') })
        pose_worst_deg = $(if ($NoPrior) { $null } else { Most (Values $list 'metrics.pose_prior.worst_deg') })
        pose_worst_in = $(if ($NoPrior) { '' } else { $worstRun = @($list | Sort-Object { -[double]$_.metrics.pose_prior.worst_deg })[0]; "$($worstRun.scenario) at $(Num $worstRun.metrics.pose_prior.worst_t) s, $($worstRun.metrics.pose_prior.worst_state)" })
        beyond_range_share = Average (Values $list 'metrics.limit_excess_share')
        head_accel_max_mps2 = Most (Values $list 'metrics.head_accel_max_mps2')
        head_jerk_rms_mps3 = Most (Values $list 'metrics.head_jerk_rms_mps3')
        power_peak_w = Most (Values $list 'control.effort.power_peak_w')
    }
}

# --- The report ------------------------------------------------------------------------------------------------------

if ($old) {
    if ($old.prior_stamp -and -not $NoPrior -and $old.prior_stamp -ne $stand.metrics.pose_prior.stamp) { Write-Output "NATURAL WARNING: '$Baseline' used another pose database ($($old.prior_stamp)): the pose figures of the two are not to be compared" }
}
$in = @($rows | Where-Object { $_.verdict -eq 'in' }).Count
$outside = @($rows | Where-Object { $_.verdict -eq 'out' }).Count
Write-Output "NATURAL OK: $($rows.Count) criteria in $seconds s; $in within the proposed limit, $outside outside, $($rows.Count - $in - $outside) not measured yet or not judged"
foreach ($row in $rows) {
    Write-Output ('  {0,-4} {1,-4} {2}: {3}' -f $row.id, $row.verdict, $row.what, $row.value)
    Write-Output ('            people: {0}; limit (proposed): {1}' -f $row.people, $row.limit)
    if ($old) {
        $was = @($old.criteria | Where-Object { $_.id -eq $row.id })[0]
        if ($was -and $was.value -ne $row.value) { Write-Output ('            was ({0}): {1}' -f $was.verdict, $was.value) }
    }
}
Write-Output '  beside the criteria (pose: distance to the nearest recorded pose, degrees; a figure to compare, not to meet)'
Write-Output ('  {0,-7} {1,4} {2,9} {3,8} {4,8} {5,13} {6,11} {7,11} {8,9}  {9}' -f 'set', 'runs', 'pose mean', 'p95', 'worst', 'beyond range', 'head m/s2', 'jerk m/s3', 'power W', 'worst pose in')
foreach ($line in $beside) {
    Write-Output ('  {0,-7} {1,4} {2,9} {3,8} {4,8} {5,13} {6,11} {7,11} {8,9}  {9}' -f $line.set, $line.runs, (Num $line.pose_mean_deg 'F1'), (Num $line.pose_p95_deg 'F1'), (Num $line.pose_worst_deg 'F1'),
        "$(Num (100 * $line.beyond_range_share) 'F2')%", (Num $line.head_accel_max_mps2 'F0'), (Num $line.head_jerk_rms_mps3 'F0'), (Num $line.power_peak_w 'F0'), $line.pose_worst_in)
}
$stampNow = $null
if (-not $NoPrior) { $stampNow = $stand.metrics.pose_prior.stamp }
$report = [ordered]@{ label = $Label; date = (Get-Date -Format 'yyyy-MM-dd HH:mm'); tune = $Tune; quick = [bool]$Quick; seconds = $seconds; prior_stamp = $stampNow
    criteria = $rows; beside = $beside; compliance = $pushed; largest_torque_jumps = @($torques | Select-Object -First 20); largest_target_jumps = @($turns | Select-Object -First 12); largest_strength_jumps = @($drops | Select-Object -First 12) }
$reportFile = Join-Path $out 'report.json'
Write-JsonFile $reportFile $report
Write-Output "  result: $reportFile"
exit 0
