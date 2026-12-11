# The corrective that makes the shut lids meet (docs/face.md, part F4): fitted from the lids' probe and written as a spec.
#   powershell -ExecutionPolicy Bypass -File Tools\lid-close.ps1                 probe, fit, check; the spec Specs\face\lid_close.json
#   ... -Steps check                                                             only measure what the spec on disk gives
#   ... -CrossingMm 0.8  -Keys "shut"  -Fit "--skin 1.0"                         what the fit aims at, and more for the fit
#   ... -Spec <file.json>                                                        another spec (default Specs\face\lid_close.json)
#   ... -Out <dir>                                                               output directory (default Saved\Tools\lid_close)
# Steps: probe (Tools\face-probe.ps1 on scenario face_lids with face.lid_close at 0: every vertex of the face, its bones and
# weights, every bone's place, at each moment), fit (Tools\python\lid_close.py: translations for the lids' joints of each eye
# so that the upper edge lies -CrossingMm under the lower along a smooth line, as the MetaHuman's own head shuts, the skin round
# the eye moved little; the spec's
# entry for this face mesh is written again, other faces' entries are kept), check (the probe again with face.lid_close at 0
# and at 1 side by side: what the engine really gives). The corrective is laid on by face.lid_close of the body's tuning, 1 in
# the files since the owner's yes (decision 309). The fit's weights are lid_close.py's defaults since decision 420 (the smoothness
# 10, the skin 3), kept by his yes (421). After a change of the face's shape or its rig the fit is made again only for a sheet he
# chooses on: a build of the face puts Specs\face\lid_close.json back from git (decision 422; a new fit was worse on the right eye).
# Prints LID CLOSE OK or LID CLOSE ERROR; results in Saved\Tools\lid_close.
param(
    [string]$Spec = 'Specs\face\lid_close.json',
    [string]$Steps = 'probe,fit,check',
    [double]$CrossingMm = 0.8,
    [string]$Keys = 'shut',
    [string]$Fit = '',
    [string]$Out
)
. "$PSScriptRoot\common.ps1"
$stepList = @($Steps.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ })
foreach ($s in $stepList) { if ($s -notin 'probe', 'fit', 'check') { Write-Output "LID CLOSE ERROR: unknown step '$s' (probe, fit, check)"; exit 1 } }
$specPath = if ([System.IO.Path]::IsPathRooted($Spec)) { $Spec } else { Join-Path $RepoRoot $Spec }
if (-not $Out) { $Out = Join-Path $ToolsOut 'lid_close' }
$Out = [System.IO.Path]::GetFullPath($Out)
New-Item -ItemType Directory -Force $Out | Out-Null
$probeTool = Join-Path $PSScriptRoot 'face-probe.ps1'
$culture = [System.Globalization.CultureInfo]::InvariantCulture

$fitLine = ''
if ('probe' -in $stepList) {
    $lines = & powershell -ExecutionPolicy Bypass -File $probeTool -Tune 'face.lid_close=0' -Out (Join-Path $Out 'probe') 2>&1 | ForEach-Object { "$_" }
    $lines | Set-Content -Path (Join-Path $Out 'probe.log') -Encoding UTF8
    if (-not (@($lines | Where-Object { $_ -like 'FACE PROBE OK*' }))) { Write-Output "LID CLOSE ERROR: the probe gave nothing; see $(Join-Path $Out 'probe.log')"; exit 1 }
}
if ('fit' -in $stepList) {
    $runDir = @(Get-ChildItem (Join-Path $Out 'probe') -Directory -ErrorAction SilentlyContinue | Where-Object { Test-Path (Join-Path $_.FullName 'face_probe_skin.bin') }) | Select-Object -First 1
    if (-not $runDir) { Write-Output "LID CLOSE ERROR: no probe run under $(Join-Path $Out 'probe') (the probe step makes it)"; exit 1 }
    $script = Join-Path $PSScriptRoot 'python\lid_close.py'
    $arguments = "`"$script`" `"$($runDir.FullName)`" --out `"$specPath`" --report `"$(Join-Path $Out 'fit.json')`" --crossing-mm $($CrossingMm.ToString($culture)) --keys `"$Keys`" $Fit"
    $run = Invoke-Process -FilePath 'python' -ArgumentString $arguments -TimeoutSec 600 -CaptureOutput
    $run.Output | Set-Content -Path (Join-Path $Out 'fit.log') -Encoding UTF8
    $fitLine = @($run.Output | Where-Object { $_ -like 'LID CLOSE OK*' }) | Select-Object -Last 1
    if (-not $fitLine) { Write-Output "LID CLOSE ERROR: the fit failed: $(@($run.Output | Select-Object -Last 2) -join ' | ')"; exit 1 }
    Write-Output "  fit: $($fitLine -replace '^LID CLOSE OK: ', '')"
}
if ('check' -in $stepList) {
    if (-not (Test-Path $specPath)) { Write-Output "LID CLOSE ERROR: no spec $specPath"; exit 1 }
    $lines = & powershell -ExecutionPolicy Bypass -File $probeTool -Tune 'face.lid_close=0' -TuneB 'face.lid_close=1' -LabelA 'off' -LabelB 'on' -Out (Join-Path $Out 'check') 2>&1 | ForEach-Object { "$_" }
    $lines | Set-Content -Path (Join-Path $Out 'check.log') -Encoding UTF8
    $verdicts = @($lines | Where-Object { $_ -like 'FACE PROBE OK*' })
    if ($verdicts.Count -lt 2) { Write-Output "LID CLOSE ERROR: the check gave nothing; see $(Join-Path $Out 'check.log')"; exit 1 }
    $lines | Where-Object { $_ -like 'FACE PROBE OK*' -or $_ -match '^\s+(right|left)\s+(blink|shut)' } | ForEach-Object { Write-Output "  $_" }
}
Write-Output "LID CLOSE OK: $($stepList -join ','); spec $specPath; results $Out"
exit 0
