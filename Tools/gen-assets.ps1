# Regenerates Content\Generated from the text specs by running the GenerateAssets commandlet.
#   powershell -ExecutionPolicy Bypass -File Tools\gen-assets.ps1 [-Force]
# Room maps are regenerated only when their spec is newer than the map, because regenerating discards
# the baked lighting; -Force regenerates them anyway.
#   ... -DumpBones <mesh path> -Out <file>   writes that mesh's reference pose (every bone's place and turn) and generates nothing
#   ... -TimeoutSec <s>                      the editor's time limit (default 1800)
# Success is read from Saved\Tools\gen-assets.json, not from the process exit code.
param([switch]$Force, [string]$DumpBones = '', [string]$Out = '', [int]$TimeoutSec = 1800)
. "$PSScriptRoot\common.ps1"

# The assets the pool's processes keep would be made anew under them (Tools\pool.ps1; SP-5).
$poolWhy = Stop-Pool
if ($poolWhy) { Write-Output "GEN-ASSETS ERROR: the pool did not stop: $poolWhy (Tools\pool.ps1 -Status)"; exit 1 }

$resultFile = Join-Path $ToolsOut 'gen-assets.json'
$logFile = Join-Path $ToolsOut 'gen-assets.log'
if ($DumpBones) {
    if (-not $Out) { $Out = Join-Path $ToolsOut 'bones.json' }
    $Out = [System.IO.Path]::GetFullPath($Out)
    if (Test-Path $Out) { Remove-Item $Out -Force }
    $run = Invoke-Editor -ArgumentString "-run=GenerateAssets -DumpBones=`"$DumpBones`" -Result=`"$Out`"" -LogFile $logFile -TimeoutSec $TimeoutSec
    $dump = Read-JsonFile $Out
    if ($dump -and $dump.ok) { Write-Output "GEN-ASSETS OK: $(@($dump.bones).Count) bones of $DumpBones in $Out"; exit 0 }
    Write-Output "GEN-ASSETS ERROR: no bones of $DumpBones (exit code $($run.ExitCode)). Log: $logFile"
    exit 1
}
if (Test-Path $resultFile) { Remove-Item $resultFile -Force }

$arguments = "-run=GenerateAssets -Result=`"$resultFile`""
if ($Force) { $arguments += ' -Force' }
$run = Invoke-Editor -ArgumentString $arguments -LogFile $logFile -TimeoutSec $TimeoutSec
$result = Read-JsonFile $resultFile

if (-not $result) {
    Write-Output "GEN-ASSETS ERROR: no result file (exit code $($run.ExitCode), timed out: $($run.TimedOut)). Log: $logFile"
    Get-LogErrors $logFile | ForEach-Object { Write-Output "  $_" }
    exit 2
}
if ($result.ok) {
    Write-Output "GEN-ASSETS OK: $(@($result.generated).Count) asset(s) generated, $(@($result.up_to_date).Count) up to date"
    exit 0
}
Write-Output "GEN-ASSETS FAILED:"
@($result.errors) | ForEach-Object { Write-Output "  $_" }
exit 1
