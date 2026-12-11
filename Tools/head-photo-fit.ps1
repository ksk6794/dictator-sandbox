# The face's shape brought to photos of the person (decision 279), from the base wrap to a new wrap for the template step:
#   powershell -ExecutionPolicy Bypass -File Tools\head-photo-fit.ps1
# (-Spec Specs\face\photo_fit.json, -Out Saved\Tools\face_fit\run, -WrapOut Saved\Reference\Head_Stage02\work\wrap_photo1).
# The base wrap (the spec's base_wrap: the MetaHuman's skin wrapped on the delivered head, its lids put right) is read out of
# Blender (Tools\python\head_mesh_io.py dump) and drawn from the front and both sides with an orthographic camera
# (head_photo_render.py); MediaPipe's face landmarker (local, in the venv Saved\Tools\venv_face this script makes the first
# time: pip's mediapipe and Google's face_landmarker.task) finds the landmarks of the front photo and of each front picture
# (head_photo_landmarks.py); head_photo_fit.py side fits the profile and the ears to the traced profile photo, front the
# widths to the front photo; head_mesh_io.py apply writes the wrap. Then, by hand, as after any wrap:
#   Tools\metahuman-head.ps1 -Name SandboxNPC70W -From SandboxNPC70 -Steps template,unrig,export,skin -WrapDir <WrapOut> -SkinDir <bake>
#   Tools\metahuman.ps1 -Name SandboxNPC70W -Steps rig,build -Quality HIGH; metahuman-outfit.ps1 -ColorOnly; hair-style.ps1 (both specs)
# The photos are a real person's: kept under Saved\Reference\photos, never committed or published. Blender: SANDBOX_BLENDER,
# else the newest under C:\Program Files\Blender Foundation. Prints HEAD PHOTO FIT OK or HEAD PHOTO FIT ERROR.
# -TimeoutSec <s>: each Blender or Python process's time limit (default 900).
param(
    [string]$Spec = 'Specs\face\photo_fit.json',
    [string]$Out = 'Saved\Tools\face_fit\run',
    [string]$WrapOut = 'Saved\Reference\Head_Stage02\work\wrap_photo1',
    [int]$TimeoutSec = 900
)
. "$PSScriptRoot\common.ps1"
function Stop-Fit([string]$why) { Write-Output "HEAD PHOTO FIT ERROR: $why"; exit 1 }
$specPath = if ([System.IO.Path]::IsPathRooted($Spec)) { $Spec } else { Join-Path $RepoRoot $Spec }
if (-not (Test-Path $specPath)) { Stop-Fit "no spec $specPath" }
$specData = Get-Content $specPath -Raw -Encoding UTF8 | ConvertFrom-Json
$outDir = if ([System.IO.Path]::IsPathRooted($Out)) { $Out } else { Join-Path $RepoRoot $Out }
$wrapOut = if ([System.IO.Path]::IsPathRooted($WrapOut)) { $WrapOut } else { Join-Path $RepoRoot $WrapOut }
New-Item -ItemType Directory -Force $outDir, $wrapOut | Out-Null
$base = Join-Path $RepoRoot $specData.base_wrap
$colour = Join-Path $RepoRoot $specData.face_colour
foreach ($p in @($base, $colour, (Join-Path $RepoRoot $specData.side.photo), (Join-Path $RepoRoot $specData.front.photo))) {
    if (-not (Test-Path $p)) { Stop-Fit "missing $p" }
}

$blender = $env:SANDBOX_BLENDER
if (-not $blender) {
    $blender = Get-ChildItem 'C:\Program Files\Blender Foundation' -Directory -ErrorAction SilentlyContinue | Sort-Object Name -Descending |
        ForEach-Object { Join-Path $_.FullName 'blender.exe' } | Where-Object { Test-Path $_ } | Select-Object -First 1
}
if (-not $blender -or -not (Test-Path $blender)) { Stop-Fit 'Blender not found (SANDBOX_BLENDER)' }

# the face finder: a venv of its own (mediapipe pins its own numpy), and its model
$venv = Join-Path $ToolsOut 'venv_face'
$venvPython = Join-Path $venv 'Scripts\python.exe'
if (-not (Test-Path $venvPython)) {
    & python -m venv $venv
    & $venvPython -m pip install -q -r (Join-Path $PSScriptRoot 'python\requirements-face.txt')
    if (-not (Test-Path $venvPython)) { Stop-Fit "could not make the venv $venv" }
}
$model = Join-Path $ToolsOut 'face_fit\face_landmarker.task'
if (-not (Test-Path $model)) {
    New-Item -ItemType Directory -Force (Split-Path $model) | Out-Null
    Invoke-WebRequest -UseBasicParsing -Uri 'https://storage.googleapis.com/mediapipe-models/face_landmarker/face_landmarker/float16/latest/face_landmarker.task' -OutFile $model
}

function Invoke-Blender([string]$script, [string]$arguments, [string]$log, [string]$okLine) {
    $run = Invoke-Process -FilePath $blender -ArgumentString "-b --python `"$(Join-Path $PSScriptRoot "python\$script")`" -- $arguments" -TimeoutSec $TimeoutSec -CaptureOutput
    $run.Output | Set-Content -Path $log -Encoding UTF8
    if (@($run.Output | Where-Object { $_ -like "$okLine*" }).Count -eq 0) { Stop-Fit "$script failed; see $log" }
}
function Invoke-Landmarks([string]$json, [string[]]$pictures) {
    $quoted = ($pictures | ForEach-Object { "`"$_`"" }) -join ' '
    $null = Invoke-Process -FilePath $venvPython -ArgumentString "`"$(Join-Path $PSScriptRoot 'python\head_photo_landmarks.py')`" `"$model`" `"$json`" $quoted" -TimeoutSec $TimeoutSec -CaptureOutput
    if (-not (Test-Path $json)) { Stop-Fit "no landmarks in $json" }
}
function Invoke-Fit([string]$mode, [string]$mesh, [string]$render, [string]$dir) {
    $run = Invoke-Process -FilePath 'python' -ArgumentString "-I `"$(Join-Path $PSScriptRoot 'python\head_photo_fit.py')`" $mode `"$specPath`" `"$mesh`" `"$render`" `"$dir`"" -TimeoutSec $TimeoutSec -CaptureOutput
    $run.Output | Set-Content -Path "$dir.log" -Encoding UTF8
    if (@($run.Output | Where-Object { $_ -like 'HEAD PHOTO FIT OK*' }).Count -eq 0) { Stop-Fit "the $mode fit failed; see $dir.log" }
}

# the front photo's landmarks, where the spec reads them
$photoLm = Join-Path $RepoRoot $specData.front.landmarks
New-Item -ItemType Directory -Force (Split-Path $photoLm) | Out-Null
Invoke-Landmarks $photoLm @((Join-Path $RepoRoot $specData.front.photo))

$r0 = Join-Path $outDir 'base_render'
Invoke-Blender 'head_mesh_io.py' "dump `"$base`" `"$(Join-Path $outDir 'base.npz')`"" (Join-Path $outDir 'dump.log') 'HEAD MESH DUMP OK'
Invoke-Blender 'head_photo_render.py' "`"$base`" `"$colour`" `"$r0`" 1024" (Join-Path $outDir 'render0.log') 'HEAD PHOTO RENDER OK'

$side = Join-Path $outDir 'side'
Invoke-Fit 'side' (Join-Path $outDir 'base.npz') $r0 $side
Invoke-Blender 'head_mesh_io.py' "apply `"$base`" `"$(Join-Path $side 'moved.npz')`" `"$(Join-Path $side 'wrap')`"" (Join-Path $outDir 'apply1.log') 'HEAD MESH APPLY OK'
Invoke-Blender 'head_photo_render.py' "`"$(Join-Path $side 'wrap')`" `"$colour`" `"$(Join-Path $side 'render')`" 1024" (Join-Path $outDir 'render1.log') 'HEAD PHOTO RENDER OK'
Invoke-Landmarks (Join-Path $side 'render\lm.json') @((Join-Path $side 'render\front.png'))

$front = Join-Path $outDir 'front'
Invoke-Fit 'front' (Join-Path $side 'moved.npz') (Join-Path $side 'render') $front
Invoke-Blender 'head_mesh_io.py' "apply `"$base`" `"$(Join-Path $front 'moved.npz')`" `"$wrapOut`"" (Join-Path $outDir 'apply2.log') 'HEAD MESH APPLY OK'
Invoke-Blender 'head_photo_render.py' "`"$wrapOut`" `"$colour`" `"$(Join-Path $front 'render')`" 1024" (Join-Path $outDir 'render2.log') 'HEAD PHOTO RENDER OK'
Copy-Item (Join-Path $side 'fit.json') (Join-Path $wrapOut 'fit_side.json') -Force
Copy-Item (Join-Path $front 'fit.json') (Join-Path $wrapOut 'fit_front.json') -Force
$null = Invoke-Process -FilePath 'python' -ArgumentString "-I `"$(Join-Path $PSScriptRoot 'python\head_photo_check.py')`" `"$(Join-Path $side 'fit.json')`" `"$(Join-Path $outDir 'check_side.png')`" `"$r0`" `"$(Join-Path $front 'render')`"" -TimeoutSec $TimeoutSec -CaptureOutput

$s = Read-JsonFile (Join-Path $side 'fit.json')
$f = Read-JsonFile (Join-Path $front 'fit.json')
Write-Output ("HEAD PHOTO FIT OK: profile to the photo's {0} cm in the median ({1} at the 90th percentile) before the fit; the ears moved {2} cm (back, up); the widths {3} cm in the median; the points moved at most {4} cm by the profile and {5} by the widths. Wrap: {6}; pictures: {7}" -f `
    $s.side_gap_cm.median, $s.side_gap_cm.p90, ($s.ear.shift_cm -join ', '), $f.front_change_cm.rows_median, $s.moved_cm.max, $f.moved_cm.max, $wrapOut, $outDir)
