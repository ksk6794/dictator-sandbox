# Window 8's close: every table on the files as they are, the stand on seeds 4 to 6, held by one hand and pressed by 300 N, and the baseline.
& powershell -ExecutionPolicy Bypass -File Tools\pool.ps1 -Stop *> $null
& powershell -ExecutionPolicy Bypass -File Tools\checks.ps1 -What suite,matrix,knockdowns,seeds,grabs,natural_quick,kicks *> "$env:TEMP\w8_final_checks.txt"
Get-Content "$env:TEMP\w8_final_checks.txt" | Select-Object -First 10
& powershell -ExecutionPolicy Bypass -File Tools\baseline.ps1 -Save w8_final *> "$env:TEMP\w8_final_base.txt"
Get-Content "$env:TEMP\w8_final_base.txt" | Select-Object -First 3
& powershell -ExecutionPolicy Bypass -File Tools\getup-seeds.ps1 -Label w8_final_s456 -Seeds "4,5,6" *> "$env:TEMP\w8_final_s456.txt"
Get-Content "$env:TEMP\w8_final_s456.txt" | Select-Object -First 1
& powershell -ExecutionPolicy Bypass -File Tools\getup-seeds.ps1 -Label w8_final_hold1 -HoldHands 1 *> "$env:TEMP\w8_final_hold1.txt"
Get-Content "$env:TEMP\w8_final_hold1.txt" | Select-Object -First 1
& powershell -ExecutionPolicy Bypass -File Tools\getup-seeds.ps1 -Label w8_final_press -PressN 300 *> "$env:TEMP\w8_final_press.txt"
Get-Content "$env:TEMP\w8_final_press.txt" | Where-Object { $_ -match '^GETUP|stood while' } | ForEach-Object { $_.Substring(0, [Math]::Min(160, $_.Length)) }
Get-Date -Format "HH:mm:ss"
