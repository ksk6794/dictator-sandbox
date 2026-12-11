# The cooked game for the tools' -Cooked runs: a Development build of the game, its content cooked and staged in a pak under
# Saved\Pack\Staged (the stage Tools\pack-check.ps1 uses), and the loose files it reads (Specs\, Config\Tuning\, Scenarios\) copied
# beside it. A Development game has the harness, so scenarios, the frame's budget and sessions run in it as in the editor, without
# the editor's binary: Tools\frame-budget.ps1 -Cooked, Tools\scenario.ps1 -Cooked, Tools\play.ps1 -Cooked (docs/headset-performance.md).
#   powershell -ExecutionPolicy Bypass -File Tools\stage.ps1              build, cook, stage; about 10 minutes, a few after a small change
#   ... -SkipCook                                                         the game rebuilt and the loose files copied, the content as cooked
#   ... -SkipBuild                                                        the content cooked again with the executable as it is
# The cooked content is the stage's: after a change to an asset, a map or a generated thing, cook again. A change to C++ or to the
# loose files needs no cook: -Cooked runs take the executable as built and the loose files as they are.
# Prints STAGE OK: <exe> (<steps>) or STAGE ERROR: <why> (exit code 1). Result: Saved\Pack\stage.json; the cook's log Saved\Pack\uat.log.
param([switch]$SkipBuild, [switch]$SkipCook)
. "$PSScriptRoot\common.ps1"

$started = Get-Date
$result = Update-StagedGame -SkipBuild:$SkipBuild -SkipCook:$SkipCook
$resultFile = Join-Path $RepoRoot 'Saved\Pack\stage.json'
$steps = @($result.Steps.GetEnumerator() | ForEach-Object { "$($_.Key): $($_.Value)" }) -join '; '
$minutes = [math]::Round(((Get-Date) - $started).TotalMinutes, 1)
if (-not $result.Ok) {
    Write-JsonFile $resultFile ([ordered]@{ ok = $false; verdict = $result.Line; steps = $result.Steps; minutes = $minutes })
    Write-Output "STAGE ERROR: $($result.Line)"
    exit 1
}
Write-JsonFile $resultFile ([ordered]@{ ok = $true; exe = $result.Exe; project = $result.Project; steps = $result.Steps; minutes = $minutes })
Write-Output "STAGE OK: $($result.Exe) ($steps; $minutes min)"
exit 0
