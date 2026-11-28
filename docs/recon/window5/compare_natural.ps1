# Prints the scorecard's rows of two reports side by side, only the rows whose text differs (the fifth window of 28 November).
#   powershell -ExecutionPolicy Bypass -File docs\recon\window5\compare_natural.ps1 -A <label> -B <label>
param([string]$A, [string]$B)
$root = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$ra = Get-Content (Join-Path $root "Saved\Natural\$A\report.json") -Raw | ConvertFrom-Json
$rb = Get-Content (Join-Path $root "Saved\Natural\$B\report.json") -Raw | ConvertFrom-Json
$same = 0
foreach ($row in $ra.criteria) {
    $other = @($rb.criteria | Where-Object { $_.id -eq $row.id })[0]
    if (-not $other) { Write-Output "$($row.id): only in $A"; continue }
    if ($row.value -eq $other.value -and $row.verdict -eq $other.verdict) { $same++; continue }
    Write-Output "$($row.id) [$($row.verdict) -> $($other.verdict)]"
    Write-Output "  $A : $($row.value)"
    Write-Output "  $B : $($other.value)"
}
Write-Output "$same row(s) the same"
$ja = $ra.largest_torque_jumps | Select-Object -First 1
$jb = $rb.largest_torque_jumps | Select-Object -First 1
Write-Output ("largest torque jump: {0} against {1}" -f ($ja | ConvertTo-Json -Compress), ($jb | ConvertTo-Json -Compress))
