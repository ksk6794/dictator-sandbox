# R4's arms and neck (window 8), the second round: each piece alone on the suite, so that what flips the suite's edges is told apart.
$up = 'tone.upright_only=1'
$sets = [ordered]@{
  w8_t4 = "$up,tone.standing.arms=1,tone.relaxed_joints.hand.stiffness=0.27,tone.relaxed_joints.hand.damping=0.27,tone.relaxed_joints.hand.max_torque=0.33,tone.relaxed_joints.lowerarm.max_torque=0.68"
  w8_t5 = "$up,tone.standing.neck=1,tone.relaxed.neck.stiffness=0.6"
  w8_t6 = "$up,tone.standing.arms=1,tone.relaxed.arms.stiffness=0.5"
}
foreach ($k in $sets.Keys) {
  & powershell -ExecutionPolicy Bypass -File Tools\suite.ps1 -Tune $sets[$k] -Label $k *> "$env:TEMP\$k.txt"
  Write-Output "== $k"; Get-Content "$env:TEMP\$k.txt" | Where-Object { $_ -match '^SUITE|^SCENARIO FAIL' }
}
Get-Date -Format "HH:mm:ss"
