# R4's legs (window 8): half the upright assist from the legs instead of the world, two ways of giving it (assist.internal_hips 0 and 1).
$sets = [ordered]@{ w8_i5 = 'assist.internal_share=0.5'; w8_i5h = 'assist.internal_share=0.5,assist.internal_hips=1' }
foreach ($k in $sets.Keys) {
  & powershell -ExecutionPolicy Bypass -File Tools\checks.ps1 -What suite,matrix,knockdowns -Tune $sets[$k] -Label $k *> "$env:TEMP\$k.txt"
  Write-Output "== $k"; Get-Content "$env:TEMP\$k.txt" | Select-Object -First 5 | ForEach-Object { $_.Substring(0, [Math]::Min(200, $_.Length)) }
}
Get-Date -Format "HH:mm:ss"
