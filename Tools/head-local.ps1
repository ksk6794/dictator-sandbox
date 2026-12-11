# Local changes to the wrapped face, one feature at a time (the rules after decision 279), from the base wrap to a new wrap
# for the template step:
#   powershell -ExecutionPolicy Bypass -File Tools\head-local.ps1
# (-Spec Specs\face\local_edits.json, -Out Saved\Tools\head_local, -WrapOut Saved\Reference\Head_Stage02\work\wrap_local).
# The base wrap (the spec's base_wrap) is read out of Blender (Tools\python\head_mesh_io.py dump), the spec's edits move its
# points (Tools\python\head_local.py: a point no edit reaches keeps its place to the bit), head_mesh_io.py apply writes the
# wrap, and head_photo_render.py draws the base and the new wrap from the front and both sides (-NoPictures leaves that out).
# Then, as after any wrap:
#   Tools\metahuman-head.ps1 -Name SandboxNPC70W -From SandboxNPC70 -Steps template,unrig,export,skin -WrapDir <WrapOut> -SkinDir <bake>
#   Tools\metahuman.ps1 -Name SandboxNPC70W -Steps rig,build -Quality HIGH; metahuman-outfit.ps1 -ColorOnly; hair-style.ps1 (both specs)
# Blender: SANDBOX_BLENDER, else the newest under C:\Program Files\Blender Foundation. Prints HEAD LOCAL OK or HEAD LOCAL ERROR.
# -TimeoutSec <s>: each Blender or Python process's time limit (default 900).
param(
    [string]$Spec = 'Specs\face\local_edits.json',
    [string]$Out = 'Saved\Tools\head_local',
    [string]$WrapOut = 'Saved\Reference\Head_Stage02\work\wrap_local',
    [switch]$NoPictures,
    [int]$TimeoutSec = 900
)
. "$PSScriptRoot\common.ps1"
function Stop-Local([string]$why) { Write-Output "HEAD LOCAL ERROR: $why"; exit 1 }
$specPath = if ([System.IO.Path]::IsPathRooted($Spec)) { $Spec } else { Join-Path $RepoRoot $Spec }
if (-not (Test-Path $specPath)) { Stop-Local "no spec $specPath" }
$specData = Get-Content $specPath -Raw -Encoding UTF8 | ConvertFrom-Json
$outDir = if ([System.IO.Path]::IsPathRooted($Out)) { $Out } else { Join-Path $RepoRoot $Out }
$wrapOut = if ([System.IO.Path]::IsPathRooted($WrapOut)) { $WrapOut } else { Join-Path $RepoRoot $WrapOut }
New-Item -ItemType Directory -Force $outDir, $wrapOut | Out-Null
$base = Join-Path $RepoRoot $specData.base_wrap
$colour = Join-Path $RepoRoot $specData.face_colour
foreach ($p in @($base, $colour)) { if (-not (Test-Path $p)) { Stop-Local "missing $p" } }

$blender = $env:SANDBOX_BLENDER
if (-not $blender) {
    $blender = Get-ChildItem 'C:\Program Files\Blender Foundation' -Directory -ErrorAction SilentlyContinue | Sort-Object Name -Descending |
        ForEach-Object { Join-Path $_.FullName 'blender.exe' } | Where-Object { Test-Path $_ } | Select-Object -First 1
}
if (-not $blender -or -not (Test-Path $blender)) { Stop-Local 'Blender not found (SANDBOX_BLENDER)' }

function Invoke-Blender([string]$script, [string]$arguments, [string]$log, [string]$okLine) {
    $run = Invoke-Process -FilePath $blender -ArgumentString "-b --python `"$(Join-Path $PSScriptRoot "python\$script")`" -- $arguments" -TimeoutSec $TimeoutSec -CaptureOutput
    $run.Output | Set-Content -Path $log -Encoding UTF8
    if (@($run.Output | Where-Object { $_ -like "$okLine*" }).Count -eq 0) { Stop-Local "$script failed; see $log" }
}

$mesh = Join-Path $outDir 'base.npz'
$moved = Join-Path $outDir 'moved.npz'
$report = Join-Path $outDir 'report.json'
Remove-Item $moved, $report -Force -ErrorAction SilentlyContinue
Invoke-Blender 'head_mesh_io.py' "dump `"$base`" `"$mesh`"" (Join-Path $outDir 'dump.log') 'HEAD MESH DUMP OK'
$run = Invoke-Process -FilePath 'python' -ArgumentString "-I `"$(Join-Path $PSScriptRoot 'python\head_local.py')`" `"$specPath`" `"$mesh`" `"$moved`" `"$report`"" -TimeoutSec $TimeoutSec -CaptureOutput
$run.Output | Set-Content -Path (Join-Path $outDir 'local.log') -Encoding UTF8
$said = Read-JsonFile $report
if (-not $said -or -not (Test-Path $moved)) { Stop-Local "the edits failed; see $(Join-Path $outDir 'local.log')" }
if ($said.triangles_turned_over -gt 0) { Stop-Local "$($said.triangles_turned_over) triangle(s) turned over by the edits; see $report" }
Invoke-Blender 'head_mesh_io.py' "apply `"$base`" `"$moved`" `"$wrapOut`"" (Join-Path $outDir 'apply.log') 'HEAD MESH APPLY OK'
Copy-Item $report (Join-Path $wrapOut 'local_edits_report.json') -Force
if (-not $NoPictures) {
    Invoke-Blender 'head_photo_render.py' "`"$base`" `"$colour`" `"$(Join-Path $outDir 'render_base')`" 1024" (Join-Path $outDir 'render_base.log') 'HEAD PHOTO RENDER OK'
    Invoke-Blender 'head_photo_render.py' "`"$wrapOut`" `"$colour`" `"$(Join-Path $outDir 'render')`" 1024" (Join-Path $outDir 'render.log') 'HEAD PHOTO RENDER OK'
}
$names = @($said.edits | ForEach-Object { "$($_.kind) ($($_.moved_nodes) points, $($_.moved_max_cm) cm at most)" }) -join '; '
Write-Output ("HEAD LOCAL OK: {0} edit(s): {1}; {2} of {3} points keep their place to the bit. Wrap: {4}; pictures and report: {5}" -f `
    @($said.edits).Count, $names, $said.kept_to_the_bit_nodes, $said.nodes, $wrapOut, $outDir)
