# R4 (window 8): the stagger's upright hold on the pelvis capped lower, on the push matrix (decision 96's table) and the knockdowns.
param([string]$Sets = 'w8_cap100=states.stagger.assist.pelvis.max_torque_nm=100;w8_cap75=states.stagger.assist.pelvis.max_torque_nm=75')
foreach ($pair in $Sets.Split(';')) {
  $k, $t = $pair.Split('=', 2)
  & powershell -ExecutionPolicy Bypass -File Tools\checks.ps1 -What matrix,knockdowns -Tune $t -Label $k *> "$env:TEMP\$k.txt"
  Write-Output "== $k ($t)"; Get-Content "$env:TEMP\$k.txt" | Select-Object -Skip 1 -First 2 | ForEach-Object { $_.Substring(0, [Math]::Min(170, $_.Length)) }
  Get-Content "Saved\Checks\$k\matrix.txt" | Where-Object { $_ -match 'N\*s \(judged\)' }
}
Get-Date -Format "HH:mm:ss"
