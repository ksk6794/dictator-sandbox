# Window 8: R4's kit for the owner's hand in the headset: a person's relaxed arms, wrist and neck while upright, and a real braced level
# (a hit of 10 N*s or a threat seen braces the body for 1 s). Prints the kit's -Tune; with -Run measures it: the suite, and the compliance
# of the chest, the head and the forearm relaxed (the standing levels) and braced (every group asked braced as its standing level).
param([switch]$Run)
$relaxed = 'tone.upright_only=1,tone.standing.neck=1,tone.standing.arms=1,tone.relaxed.neck.stiffness=0.6,tone.relaxed.arms.stiffness=0.5,tone.relaxed_joints.hand.stiffness=0.27,tone.relaxed_joints.hand.damping=0.27,tone.relaxed_joints.hand.max_torque=0.33,tone.relaxed_joints.lowerarm.max_torque=0.68'
$braced = 'tone.braced.arms.stiffness=2.5,tone.braced.neck.stiffness=1.5,tone.braced.spine.stiffness=1.3,tone.brace_from_ns=10'
$kit = "$relaxed,$braced"
Write-Output "KIT: $kit"
if ($Run) {
  & powershell -ExecutionPolicy Bypass -File Tools\suite.ps1 -Tune $kit -Label w8_kit *> "$env:TEMP\w8_kit_suite.txt"
  Get-Content "$env:TEMP\w8_kit_suite.txt" | Where-Object { $_ -match '^SUITE|^SCENARIO FAIL' } | ForEach-Object { $_.Substring(0, [Math]::Min(110, $_.Length)) }
  & powershell -ExecutionPolicy Bypass -File Tools\compliance.ps1 -Bodies "spine_04,head,lowerarm_l" -Forces "20" -Ways "front" -Tune $kit -Out Saved\Matrix\compliance_w8_relaxed *> "$env:TEMP\w8_kit_c1.txt"
  Get-Content "$env:TEMP\w8_kit_c1.txt" | Select-Object -First 6
  $all = 'tone.standing.spine=3,tone.standing.neck=3,tone.standing.arms=3,tone.standing.legs=3'
  & powershell -ExecutionPolicy Bypass -File Tools\compliance.ps1 -Bodies "spine_04,head,lowerarm_l" -Forces "20" -Ways "front" -Tune "$kit,$all" -Out Saved\Matrix\compliance_w8_braced *> "$env:TEMP\w8_kit_c2.txt"
  Get-Content "$env:TEMP\w8_kit_c2.txt" | Select-Object -First 6
  & powershell -ExecutionPolicy Bypass -File Tools\compliance.ps1 -Bodies "spine_04,head,lowerarm_l" -Forces "20" -Ways "front" -Out Saved\Matrix\compliance_w8_today *> "$env:TEMP\w8_kit_c0.txt"
  Get-Content "$env:TEMP\w8_kit_c0.txt" | Select-Object -First 6
}
