$base = 'tone.upright_only=1,tone.brace_from_ns=10,tone.standing.neck=1,tone.relaxed.neck.stiffness=0.6'
$wrist = 'tone.standing.arms=1,tone.relaxed_joints.hand.stiffness=0.27,tone.relaxed_joints.hand.damping=0.27,tone.relaxed_joints.hand.max_torque=0.33,tone.relaxed_joints.lowerarm.max_torque=0.68'
$sets = [ordered]@{ w8_t1 = $base; w8_t2 = "$base,$wrist"; w8_t3 = "$base,$wrist,tone.relaxed.arms.stiffness=0.5" }
foreach ($k in $sets.Keys) {
  & powershell -ExecutionPolicy Bypass -File Tools\checks.ps1 -What suite,grabs,knockdowns,natural_quick -Tune $sets[$k] -Label $k *> "$env:TEMP\$k.txt"
  Get-Content "$env:TEMP\$k.txt" | Select-Object -First 6
}
Get-Date -Format "HH:mm:ss"
