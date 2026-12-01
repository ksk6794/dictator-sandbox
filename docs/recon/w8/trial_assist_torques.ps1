# R4's legs (window 8): N2's step 5, the upright assist given as torques of the standing legs, measured again on today's body.
$sets = [ordered]@{
  w8_a1 = 'assist.internal_share=1'
  w8_a2 = 'assist.internal_share=1,balance.ankle_as_torque=1,muscles.legs.weight_share=1,muscles.weight_legs_by=1'
  w8_a3 = 'muscles.legs.weight_share=1,muscles.weight_legs_by=1'
}
foreach ($k in $sets.Keys) {
  & powershell -ExecutionPolicy Bypass -File Tools\suite.ps1 -Tune $sets[$k] -Label $k *> "$env:TEMP\$k.txt"
  Write-Output "== $k"; Get-Content "$env:TEMP\$k.txt" | Where-Object { $_ -match '^SUITE|^SCENARIO FAIL' } | ForEach-Object { $_.Substring(0, [Math]::Min(120, $_.Length)) }
}
Get-Date -Format "HH:mm:ss"
