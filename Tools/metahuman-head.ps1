# Head replacement: a copy of the MetaHuman with its face fitted to a head mesh of any topology (no network).
#   powershell -ExecutionPolicy Bypass -File Tools\metahuman-head.ps1 -Name SandboxNPC70H -From SandboxNPC70
#       -Steps copy,template,unrig,export -WrapDir Saved\Reference\Head_Stage02\work\wrap
#   ... -Steps copy,import,track,conform,unrig,export     the plugin's own conform instead (it folds this head's nose)
# Without -Steps: copy,import,track,conform,export. HeadDir holds head_target.fbx made by Tools\python\head_prepare.py
# (Blender) and, for track, tracking.bgra and tracking_camera.json by Tools\python\head_track_render.py; WrapDir the
# MetaHuman's skin wrapped onto it by Tools\python\head_wrap.py. The steps are those of Tools\python\metahuman_head.py
# (copy, import, track, conform, template, unrig, export); the tracker's contours and the exported meshes as FBX go to
# -OutDir.
# The template step keeps the head apart from the body (-IsolateHead 1, the default since decision 298): the neck follows the
# wrap. With -IsolateHead 0 the engine adapts the head's neck to the body's, and a change to the wrap's neck arrives by a
# quarter (the head as it was built before that decision).
#   ... -Steps skin -SkinDir Saved\Reference\Head_Stage02\work\bake   the face's textures baked by head_bake.py as its
#                                                                     texture overrides (then Tools\metahuman.ps1 -Steps build)
#   ... -Steps eyes [-EyesSpec Specs\face\eyes.json]   the eyes' settings into the result; with a spec, its values set for
#                                      both eyes (then Tools\metahuman.ps1 -Steps build bakes the eyes' textures)
#   ... -Steps lashes [-LashesSpec Specs\face\lashes.json]   the character's own choice of lashes and what the built face's
#                                      lash materials hold, into the result; with a spec, its values set: the type on the
#                                      character (then Tools\metahuman.ps1 -Steps build: the lash cards' shape and their mask
#                                      follow the type; a character made by script has the type NONE, no lashes), the colour
#                                      and the spec's "built" scalars on the built materials at once. A build sets "built"
#                                      back: the step runs again after every build of the face
#   ... -Steps texout                  the built character's textures as PNG to -OutDir\textures (what head_bake.py matches)
# The rig after a conform is the cloud's: Tools\metahuman.ps1 -Name <copy> -Steps unrig,rig,build. Prints METAHUMAN HEAD OK.
param(
    [string]$Name = 'SandboxNPC70H',
    [string]$From = 'SandboxNPC70',
    [string]$Steps = 'copy,import,track,conform,export',
    [string]$HeadDir = 'Saved\Reference\Head_Stage02\work',
    [string]$OutDir = '',
    [string]$WrapDir = '',
    [string]$SkinDir = '',
    [string]$EyesSpec = '',
    [string]$LashesSpec = '',
    [int]$IsolateHead = 1,
    [int]$FaceIterations = 7,
    [int]$Seam = 1,
    [int]$TimeoutSec = 3600
)
. "$PSScriptRoot\common.ps1"
Stop-PoolForContent 'METAHUMAN HEAD'
$editor = Join-Path (Get-EngineRoot) 'Engine\Binaries\Win64\UnrealEditor.exe'
New-Item -ItemType Directory -Force $ToolsOut | Out-Null
if (-not $OutDir) { $OutDir = Join-Path $ToolsOut "metahuman_head\$Name" }
New-Item -ItemType Directory -Force $OutDir | Out-Null
$result = Join-Path $ToolsOut 'metahuman_head.json'
$log = Join-Path $ToolsOut 'metahuman_head.log'
if (Test-Path $result) { Remove-Item $result -Force }
$env:SANDBOX_RESULT = $result
$env:SANDBOX_MH_NAME = $Name
$env:SANDBOX_MH_FROM = $From
$env:SANDBOX_MH_STEPS = $Steps
$env:SANDBOX_MH_HEAD_DIR = (Resolve-Path (Join-Path $RepoRoot $HeadDir)).Path
$env:SANDBOX_MH_EXPORT_DIR = (Resolve-Path $OutDir).Path
$env:SANDBOX_MH_WRAP_DIR = if ($WrapDir) { (Resolve-Path (Join-Path $RepoRoot $WrapDir)).Path } else { '' }
$env:SANDBOX_MH_SKIN_DIR = if ($SkinDir) { (Resolve-Path (Join-Path $RepoRoot $SkinDir)).Path } else { '' }
$env:SANDBOX_MH_EYES = if ($EyesSpec) { (Resolve-Path (Join-Path $RepoRoot $EyesSpec)).Path } else { '' }
$env:SANDBOX_MH_LASHES = if ($LashesSpec) { (Resolve-Path (Join-Path $RepoRoot $LashesSpec)).Path } else { '' }
$env:SANDBOX_MH_ISOLATE = "$IsolateHead"
$env:SANDBOX_MH_FACE_ITERATIONS = "$FaceIterations"
$env:SANDBOX_MH_SEAM = "$Seam"
$arguments = "`"$ProjectFile`" -ExecutePythonScript=`"$(Join-Path $PSScriptRoot 'python\metahuman_head.py')`" -nohmd -DisablePlugins=OpenXR -nosplash -nopause -unattended -abslog=`"$log`""
$run = Invoke-Process -FilePath $editor -ArgumentString $arguments -TimeoutSec $TimeoutSec
$out = Read-JsonFile $result
if (-not $out) {
    Write-Output "METAHUMAN HEAD ERROR: no result (exit $($run.ExitCode), timed out: $($run.TimedOut)). Log: $log"
    exit 2
}
foreach ($step in $out.steps) {
    if ($step.ok) { Write-Output ("  [ok  ] {0}: {1} ({2} s)" -f $step.step, $step.detail, $step.seconds) }
    else { Write-Output ("  [FAIL] {0}: {1} ({2} s)" -f $step.step, $step.error, $step.seconds) }
}
if ($out.ok) { Write-Output "METAHUMAN HEAD OK: $Name ($Steps). Out: $OutDir"; exit 0 }
Write-Output "METAHUMAN HEAD FAILED: $Name. Result: $result  Log: $log"
exit 1
