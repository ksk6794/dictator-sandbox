# M4's verbs of the grab as scenarios (docs/PRD.md, M4's rest: grab_yank_arm_*, grab_pull_along_*, grab_throw_*), proposed and measured
# on today's body; not in the suite (Scenarios\): they join it with the owner's word, their outcomes being R4's to change. The places the
# hands take hold of are where Tools\grab-pulls.ps1's probing hand of 20 N rested (its run of 28 November, late evening): the left forearm
# from the left (33.15, -1.46, 98.97), the left hand from the left (32.47, 4.13, 77.27), the chest from the front (-0.32, 21.63, 121.38).
# The body stands at the origin facing +y; its left is +x.
#   powershell -ExecutionPolicy Bypass -File docs\recon\window4\m4_verbs.ps1 [-Tune "..."]
param([string]$Tune)
$repo = Resolve-Path (Join-Path $PSScriptRoot '..\..\..')
Set-Location $repo
. (Join-Path $repo 'Tools\common.ps1')
$out = Join-Path $repo 'docs\recon\window4\m4'
New-Item -ItemType Directory -Force $out | Out-Null
$base = Read-JsonFile (Join-Path $repo 'Scenarios\stand_npc.json')
function Key($t, $p, $grip) { return [ordered]@{ t = $t; location_cm = @($p[0], $p[1], $p[2]); grip = $grip } }
function Hand($name, $keys) { return [ordered]@{ t = 3.0; type = 'effector'; effector = $name; path = @($keys) } }
function Scenario($name, $duration, $events, $expect) {
    $s = [ordered]@{ name = $name; duration_s = $duration; body = $base.body; events = @(@([ordered]@{ t = 0.0; type = 'console'; command = 'Sandbox.Tune effectors.hand.grab=1' }) + $events); expect = $expect }
    Write-JsonFile (Join-Path $out "$name.json") $s
}
$limits = [ordered]@{ max_grab_stretch_cm = 3.0; max_joint_stretch_cm = 3.0; max_grab_force_n = 600.0; max_energy_gain_j = 40.0 }

# The yank: the left forearm taken from the left and yanked 60 cm outward at 4 m/s (0.15 s), held 0.5 s, let go (C28: a fast yank).
$at = @(33.15, -1.46, 98.97); $touch = @(($at[0] - 1.5), $at[1], $at[2]); $away = @(($touch[0] + 60.0), $touch[1], $touch[2])
Scenario 'grab_yank_arm_fast' 9.0 @((Hand 'hand_right' @((Key 0.0 @(($at[0] + 45.0), $at[1], $at[2]) 0), (Key 0.5 $touch 0), (Key 0.9 $touch 0), (Key 1.0 $touch 1),
    (Key 1.15 $away 1), (Key 1.65 $away 1), (Key 1.75 $away 0), (Key 2.25 @(($away[0] + 40.0), $away[1], $away[2]) 0)))) ([ordered]@{ effector_grabs = 1 } + $limits)

# The pull along: the left hand (the wrist) taken from the left and drawn 200 cm outward at 1 m/s (2 s), let go (C29: walking pace).
$at = @(32.47, 4.13, 77.27); $touch = @(($at[0] - 1.5), $at[1], $at[2]); $away = @(($touch[0] + 200.0), $touch[1], $touch[2])
Scenario 'grab_pull_along_wrist' 11.0 @((Hand 'hand_right' @((Key 0.0 @(($at[0] + 45.0), $at[1], $at[2]) 0), (Key 0.5 $touch 0), (Key 0.9 $touch 0), (Key 1.0 $touch 1),
    (Key 3.0 $away 1), (Key 3.1 $away 0), (Key 3.6 @(($away[0] + 40.0), $away[1], $away[2]) 0)))) ([ordered]@{ effector_grabs = 1; fell = $false } + $limits)

# The throw: both hands take the chest from the front, 10 cm either side of its middle, and swing it to the body's left and toward the
# player (50 cm in 0.25 s, 2 m/s), the grips opened at the swing's end (C32: the strength the hands' own, their caps and their speed).
$mid = @(-0.32, 21.63, 121.38)
$paths = foreach ($side in @(@('hand_left', 10.0), @('hand_right', -10.0))) {
    $at = @(($mid[0] + $side[1]), $mid[1], $mid[2]); $touch = @($at[0], ($at[1] - 1.5), $at[2])
    $mid1 = @(($touch[0] + 20.0), ($touch[1] + 5.0), $touch[2]); $end = @(($touch[0] + 50.0), ($touch[1] + 15.0), $touch[2])
    Hand $side[0] @((Key 0.0 @($at[0], ($at[1] + 45.0), $at[2]) 0), (Key 0.5 $touch 0), (Key 0.9 $touch 0), (Key 1.0 $touch 1), (Key 1.1 $touch 1),
        (Key 1.22 $mid1 1), (Key 1.35 $end 1), (Key 1.4 $end 0), (Key 1.9 @($end[0], ($end[1] + 40.0), $end[2]) 0))
}
Scenario 'grab_throw_standing' 10.0 @($paths) ([ordered]@{ effector_grabs = 2 } + $limits)

# The throw of a lying body: felled backward as grab_drag_fallen_two fells it, both hands take the chest where that scenario's take it, and
# swing it 50 cm to its left and 30 cm up in 0.3 s, the grips opened at the swing's end (C32, lying).
$lying = Read-JsonFile (Join-Path $repo 'Scenarios\grab_drag_fallen_two.json')
$paths = foreach ($side in @(@('hand_left', -14.0), @('hand_right', 6.0))) {
    $touch = @($side[1], -177.0, 27.0); $end = @(($side[1] + 50.0), -177.0, 57.0)
    [ordered]@{ t = 7.0; type = 'effector'; effector = $side[0]; path = @((Key 0.0 @($side[1], -177.0, 90.0) 0), (Key 0.6 $touch 0), (Key 1.0 $touch 0), (Key 1.1 $touch 1),
        (Key 1.3 $touch 1), (Key 1.6 $end 1), (Key 1.65 $end 0), (Key 2.15 @($end[0], $end[1], 100.0) 0)) }
}
$s = [ordered]@{ name = 'grab_throw_lying'; duration_s = 14.0; body = $lying.body; events = @(@($lying.events[0], $lying.events[1]) + @($paths)); expect = ([ordered]@{ effector_grabs = 2 } + $limits) }
Write-JsonFile (Join-Path $out 'grab_throw_lying.json') $s

$files = Get-ChildItem $out -Filter *.json
"$($files.Count) scenario files in $out"
$sets = '|'
if ($Tune) { $sets = "|$Tune" }
& powershell -ExecutionPolicy Bypass -File Tools\sweep.ps1 -Name w4_m4_verbs -Files $out -Sets $sets -Metrics 'control.end_state,control.step_count,metrics.fell' *> (Join-Path $repo 'Saved\Recon\window4\m4_verbs.txt')
Get-Content (Join-Path $repo 'Saved\Recon\window4\m4_verbs.txt') | Where-Object { $_ -match '^(SWEEP|SCENARIO)' }
foreach ($m in Get-ChildItem (Join-Path $repo 'Saved\Sweeps\w4_m4_verbs') -Recurse -Filter metrics.json) {
    $j = Get-Content $m.FullName -Raw | ConvertFrom-Json
    $hands = $j.effectors.list
    $grips = foreach ($h in @('hand_left', 'hand_right')) { if ($hands.$h) { '{0}: grabs {1}, slips {2}, torn {3}, {4:N0} N at most' -f $h, $hands.$h.grabs, $hands.$h.grab_slips, $hands.$h.grab_overloads, [double]$hands.$h.max_grab_force_n } }
    '{0} [{1}]: {2}, fell {3}, steps {4}, energy gained {5:N1} J, pelvis drift {6:N0} cm; {7}' -f $m.Directory.Name, $m.Directory.Parent.Name, $j.control.end_state, $j.metrics.fell,
        $j.control.step_count, [double]$j.energy.max_gain_j, [double]$j.metrics.max_pelvis_drift_cm, ($grips -join '; ')
}

