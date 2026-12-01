# R4's legs (window 8): a person's ankle (C3) and leg caps (C5) while upright, by tone.relaxed_joints, on the suite.
$up = 'tone.upright_only=1,tone.standing.legs=1'
$sets = [ordered]@{
  w8_l1 = "$up,tone.relaxed_joints.foot.stiffness=0.6"
  w8_l2 = "$up,tone.relaxed_joints.foot.stiffness=0.35"
  w8_l3 = "$up,tone.relaxed_joints.foot.max_torque=0.46,tone.relaxed_joints.thigh.max_torque=0.73"
  w8_l4 = "$up,tone.relaxed_joints.foot.stiffness=0.35,muscles.legs.weight_share=1,muscles.weight_legs_by=1"
}
foreach ($k in $sets.Keys) {
  & powershell -ExecutionPolicy Bypass -File Tools\suite.ps1 -Tune $sets[$k] -Label $k *> "$env:TEMP\$k.txt"
  Write-Output "== $k"; Get-Content "$env:TEMP\$k.txt" | Where-Object { $_ -match '^SUITE|^SCENARIO FAIL' } | ForEach-Object { $_.Substring(0, [Math]::Min(110, $_.Length)) }
}
Get-Date -Format "HH:mm:ss"
