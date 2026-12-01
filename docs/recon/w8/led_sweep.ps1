# R4's legs (window 8): the body led by a pull (balance.led_*), first sweep over the grab's scenarios. One sweep, every set.
param([string]$Name = 'w8_led1', [string]$Sets)
$scenarios = 'grab_pull_along_wrist,grab_pull_standing,grab_yank_arm_fast,grab_lift_arm,grab_two_hands_one_arm,grab_throw_standing,grab_overload_tears,hang_npc_hand,prop_lift_heavy_one_hand,prop_lift_heavy_two_hands,palm_held_arm_no_hold,command_refused_held,effector_hold_chest,push_hold_chest'
if (-not $Sets) {
    $Sets = '|balance.led_from_n=120|balance.led_from_n=120,balance.led_lean_share=0.3|balance.led_from_n=200|balance.led_from_n=120,balance.led_step_cm=40|balance.led_from_n=120,balance.led_wait_s=0.15'
}
$metrics = 'control.end_state,metrics.fell,control.led_step_count,control.recovery_step_count,control.chosen_step_count,energy.max_gain_j,metrics.max_joint_stretch_cm,control.pose.command_jump_max_nm'
& powershell -ExecutionPolicy Bypass -File Tools\sweep.ps1 -Name $Name -Scenarios $scenarios -Sets $Sets -Metrics $metrics
