# Creates, rigs and assembles the project's MetaHuman by script.
#   powershell -ExecutionPolicy Bypass -File Tools\metahuman.ps1
#   ... -Steps create                 run only some steps (create, rig, textures, build, inspect; or preset, skin, bare, body, unrig:
#                                     Tools\python\metahuman_build.py says what each does; -Skin "BodyTextureIndex=3" for skin)
#   ... -Name SandboxNPC70 -Steps preset,body,rig,textures,build,inspect -Preset Walter -Body "Height=168,Waist=90"
#                                     a copy of one of the engine's presets, its body set by the model's measurements in cm
#   ... -Name SandboxNPC -Quality MEDIUM
#   ... -Recreate                     delete the character and its assembled assets first, then run
#
# The 'rig' and 'textures' steps call Epic's MetaHuman cloud. On the first run a browser window opens
# for an Epic Games sign-in; after that the sign-in is remembered and the script runs unattended.
# create, preset, rig and textures are skipped when their result exists; body, skin, bare, unrig, build and inspect run every time.
# Success is read from Saved\Tools\metahuman.json. Exit code: 0 ok, 1 a step failed, 2 no result.
# -TimeoutSec <s>: the editor's time limit (default 3600).
param(
    [string]$Name = 'SandboxNPC',
    [string]$Steps = 'create,rig,textures,build,inspect',
    [string]$Quality = 'MEDIUM',
    [string]$Preset = '',
    [string]$Body = '',
    [string]$Skin = '',
    [switch]$Recreate,
    [int]$TimeoutSec = 3600
)
. "$PSScriptRoot\common.ps1"
Stop-PoolForContent 'METAHUMAN'

if ($Recreate) {
    # Start from nothing: remove the character asset and its assembled output (both made by this script).
    $targets = @(
        (Join-Path $RepoRoot "Content\Characters\MetaHumans\$Name.uasset"),
        (Join-Path $RepoRoot "Content\MetaHumans\$Name")
    )
    foreach ($target in $targets) {
        if (Test-Path $target) { Remove-Item $target -Recurse -Force }
    }
}

$resultFile = Join-Path $ToolsOut 'metahuman.json'
$logFile = Join-Path $ToolsOut 'metahuman.log'
$script = Join-Path $PSScriptRoot 'python\metahuman_build.py'
if (Test-Path $resultFile) { Remove-Item $resultFile -Force }

# The Python script reads its inputs from the environment; the child process inherits these.
$env:SANDBOX_RESULT = $resultFile
$env:SANDBOX_MH_NAME = $Name
$env:SANDBOX_MH_STEPS = $Steps
$env:SANDBOX_MH_QUALITY = $Quality
$env:SANDBOX_MH_PRESET = $Preset
$env:SANDBOX_MH_BODY = $Body
$env:SANDBOX_MH_SKIN = $Skin

# Full editor (not a commandlet): the cloud requests and the sign-in need the editor's main loop.
$editor = Join-Path (Get-EngineRoot) 'Engine\Binaries\Win64\UnrealEditor.exe'
$arguments = "`"$ProjectFile`" -ExecutePythonScript=`"$script`" -nohmd -DisablePlugins=OpenXR -nosplash -nopause -abslog=`"$logFile`""
New-Item -ItemType Directory -Force $ToolsOut | Out-Null
if (Test-Path $logFile) { Remove-Item $logFile -Force }
$run = Invoke-Process -FilePath $editor -ArgumentString $arguments -TimeoutSec $TimeoutSec

$result = Read-JsonFile $resultFile
if (-not $result) {
    Write-Output "METAHUMAN ERROR: no result file (exit code $($run.ExitCode), timed out: $($run.TimedOut)). Log: $logFile"
    Get-LogErrors $logFile | ForEach-Object { Write-Output "  $_" }
    exit 2
}

foreach ($step in $result.steps) {
    if ($step.ok) {
        Write-Output ("  [ok  ] {0}: {1} ({2} s)" -f $step.step, $step.detail, $step.seconds)
    } else {
        Write-Output ("  [FAIL] {0}: {1} ({2} s)" -f $step.step, $step.error, $step.seconds)
    }
}
foreach ($warning in @($result.warnings)) {
    if ($warning) { Write-Output ("  [warn] {0}" -f $warning) }
}
if ($result.ok) {
    Write-Output "METAHUMAN OK: $Name ($Steps). Result: $resultFile"
    exit 0
}
if ($result.error) { Write-Output "  $($result.error)" }
Write-Output "METAHUMAN FAILED: $Name. Result: $resultFile  Log: $logFile"
exit 1
