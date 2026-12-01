# Window 8: the gate of a switch (decision 219): the check set, the stand on seeds 4 to 6, held by one hand and pressed by 300 N on seeds 1 to 3.
param([Parameter(Mandatory)][string]$Tune, [Parameter(Mandatory)][string]$Label)
& powershell -ExecutionPolicy Bypass -File Tools\checks.ps1 -What suite,matrix,knockdowns,seeds,grabs,natural_quick -Tune $Tune -Label $Label *> "$env:TEMP\$Label.checks.txt"
Get-Content "$env:TEMP\$Label.checks.txt" | Select-Object -First 8
& powershell -ExecutionPolicy Bypass -File Tools\getup-seeds.ps1 -Label "${Label}_s456" -Seeds "4,5,6" -Tune $Tune *> "$env:TEMP\$Label.s456.txt"
Get-Content "$env:TEMP\$Label.s456.txt" | Select-Object -First 1
& powershell -ExecutionPolicy Bypass -File Tools\getup-seeds.ps1 -Label "${Label}_hold1" -HoldHands 1 -Tune $Tune *> "$env:TEMP\$Label.hold1.txt"
Get-Content "$env:TEMP\$Label.hold1.txt" | Where-Object { $_ -match '^GETUP|pulled free' }
& powershell -ExecutionPolicy Bypass -File Tools\getup-seeds.ps1 -Label "${Label}_press" -PressN 300 -Tune $Tune *> "$env:TEMP\$Label.press.txt"
Get-Content "$env:TEMP\$Label.press.txt" | Where-Object { $_ -match '^GETUP|stood while' }
Get-Date -Format "HH:mm:ss"
