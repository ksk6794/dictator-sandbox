# R4 (window 8): the suite with the stagger's upright hold on the pelvis capped lower.
foreach ($cap in @(75, 50)) {
  & powershell -ExecutionPolicy Bypass -File Tools\suite.ps1 -Tune "states.stagger.assist.pelvis.max_torque_nm=$cap" -Label "w8_cap${cap}s" *> "$env:TEMP\w8_cap${cap}s.txt"
  Write-Output "== cap $cap"; Get-Content "$env:TEMP\w8_cap${cap}s.txt" | Where-Object { $_ -match '^SUITE|^SCENARIO FAIL' } | ForEach-Object { $_.Substring(0, [Math]::Min(100, $_.Length)) }
}
& powershell -ExecutionPolicy Bypass -File Tools\checks.ps1 -What matrix,knockdowns -Tune "states.stagger.assist.pelvis.max_torque_nm=50" -Label w8_cap50 *> "$env:TEMP\w8_cap50.txt"
Get-Content "Saved\Checks\w8_cap50\matrix.txt" | Where-Object { $_ -match 'N\*s \(judged\)|^PUSH' }
Get-Content "$env:TEMP\w8_cap50.txt" | Select-Object -Skip 2 -First 1
Get-Date -Format "HH:mm:ss"
