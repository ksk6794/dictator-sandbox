# The headset session's checks without a headset, on the files as they are (the fifth window of 28 November): the suite against a
# baseline, then the walk to the character and its replay, the three takes, the room's route, the self-test and the grab's demo.
#   powershell -ExecutionPolicy Bypass -File docs\recon\window5\session_checks.ps1 -Baseline w5_before -Label files
param([string]$Baseline, [string]$Label = 'files', [switch]$NoSuite)
$root = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$tools = Join-Path $root 'Tools'
$logs = Join-Path $root 'Saved\Recon\window5'
New-Item -ItemType Directory -Force $logs | Out-Null
function Invoke-Logged([string]$Name, [string]$Script, [string[]]$Arguments, [string]$Pattern) {
    $log = Join-Path $logs "${Label}_$Name.log"
    & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $tools $Script) @Arguments *> $log
    $lines = @(Get-Content $log)
    Write-Output ("{0}: {1}" -f $Name, (@($lines | Where-Object { $_ -match $Pattern }) | Select-Object -Last 1))
    @($lines | Where-Object { $_ -match '\[FAIL\]|FAIL|ERROR' }) | Select-Object -First 8 | ForEach-Object { Write-Output "    $_" }
}
if (-not $NoSuite) {
    Invoke-Logged 'suite' 'suite.ps1' @('-Baseline', $Baseline) '^SUITE '
    $compare = Join-Path $logs "${Label}_suite.log"
    @(Get-Content $compare | Where-Object { $_ -match '^BASELINE|^  changed|^  [a-z_0-9]+  ' }) | Select-Object -First 30 | ForEach-Object { Write-Output "    $_" }
}
Invoke-Logged 'walk' 'record-replay.ps1' @('-Walk') '^RECORD REPLAY'
Invoke-Logged 'takes' 'record-replay.ps1' @('-Takes') '^RECORD REPLAY TAKES'
Invoke-Logged 'room' 'play.ps1' @('-Demo', '-Walk', '-Room') '^PLAY WALK'
Invoke-Logged 'smoke' 'play.ps1' @('-Smoke') '^PLAY SMOKE'
Invoke-Logged 'grab' 'play.ps1' @('-Demo', '-Grab') '^PLAY GRAB'
