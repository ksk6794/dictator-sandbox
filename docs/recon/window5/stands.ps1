# The stands a decision's written claims rest on beyond the check set (the fifth window of 28 November): the stand on three seeds with
# a viewer at 70 cm, pressed by 300 N, held by one hand and by two, and the knockdowns by hand, each with the tuning given, one after
# another (each tool fills the machine by itself). Logs in Saved\Recon\window5\<label>_*.log.
#   powershell -ExecutionPolicy Bypass -File docs\recon\window5\stands.ps1 -Label w5_s7983 -Tune "getup.strict_release=1,fall.crouch=1"
param([string]$Label, [string]$Tune = '', [string]$Only = 'near,press,hold1,hold2,byhand')
$root = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$tools = Join-Path $root 'Tools'
$logs = Join-Path $root 'Saved\Recon\window5'
New-Item -ItemType Directory -Force $logs | Out-Null
$runs = [ordered]@{
    near   = @('getup-seeds.ps1', @('-Label', "${Label}_near", '-Near', '70'))
    press  = @('getup-seeds.ps1', @('-Label', "${Label}_press", '-PressN', '300'))
    hold1  = @('getup-seeds.ps1', @('-Label', "${Label}_hold1", '-HoldHands', '1'))
    hold2  = @('getup-seeds.ps1', @('-Label', "${Label}_hold2", '-HoldHands', '2'))
    byhand = @('knockdowns.ps1', @('-ByHand'))
}
$wanted = $Only -split ','
foreach ($key in $runs.Keys) {
    if ($wanted -notcontains $key) { continue }
    $script = Join-Path $tools $runs[$key][0]
    $arguments = @($runs[$key][1])
    if ($Tune) { $arguments += @('-Tune', $Tune) }
    $log = Join-Path $logs "${Label}_$key.log"
    & powershell -NoProfile -ExecutionPolicy Bypass -File $script @arguments *> $log
    $first = Get-Content $log | Where-Object { $_ -match '^(GETUP|KNOCKDOWNS)' } | Select-Object -First 1
    Write-Output "${key}: $first"
    Get-Content $log | Where-Object { $_ -match '^\s*(seed|C1[69]|C2[07]|C3[39]|near|press|held|hold|grips|pulled|R2|stood|head)' } | Select-Object -First 14 | ForEach-Object { Write-Output "    $_" }
}
