# The drawn fold over each upper lid taken out by the rig as the lid comes down (docs/face.md, part F3; no network), and
# with the spec's "wrinkles" the MetaHuman's own wrinkles of the three sets in the same whole maps (part F7):
#   powershell -ExecutionPolicy Bypass -File Tools\face-fold.ps1                      the spec Specs\face\fold_follow.json
#   ... -Steps textures,apply                                                          without the export (the mask on disk)
#   ... -Steps restore                                                                 the skin materials as the build leaves them
#   ... -Spec <file.json>                                                              another spec (default Specs\face\fold_follow.json)
#   ... -TimeoutSec <s>                                                                each step's process's time limit (default 1800)
# Steps: export (the editor: Epic's masks of the first set's wrinkle maps and the face's six difference textures as the
# build made them, written to the folder of the spec's "mask"; skipped when every picture the spec names is there, -Force
# exports again: after a build of the face, which makes the difference textures again), textures (Python with numpy, scipy and Pillow,
# Tools\python\face_fold.py: the fold's opposite over the mask as the textures the material adds through the blink's map),
# apply (the editor, Tools\python\face_fold_editor.py: the textures imported under the spec's "assets" and set on the skin
# materials of the spec's "character", which take whole maps with a difference worked out from then on; with "wrinkles"
# also the first set's masks brought to 0 over the fold, put into Epic's array of the masks, T_head_wm_msk_Array, which
# every MetaHuman of the project reads; -Steps restore makes it of Epic's slices again). The fold shows
# through the rig only with face.wrinkle_maps over 0 in the body's tuning. Run it again after every build of the face
# (the build writes the materials again). Prints FACE FOLD OK or FACE FOLD ERROR.
param(
    [string]$Spec = 'Specs\face\fold_follow.json',
    [string]$Steps = 'export,textures,apply',
    [switch]$Force,
    [int]$TimeoutSec = 1800
)
. "$PSScriptRoot\common.ps1"
$stepList = @($Steps.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ })
foreach ($s in $stepList) { if ($s -notin 'export', 'textures', 'apply', 'restore') { Write-Output "FACE FOLD ERROR: unknown step '$s' (export, textures, apply, restore)"; exit 1 } }
$specPath = if ([System.IO.Path]::IsPathRooted($Spec)) { $Spec } else { Join-Path $RepoRoot $Spec }
if (-not (Test-Path $specPath)) { Write-Output "FACE FOLD ERROR: no spec $specPath"; exit 1 }
$specData = Get-Content $specPath -Raw -Encoding UTF8 | ConvertFrom-Json
function Resolve-SpecPath([string]$Path) { if ([System.IO.Path]::IsPathRooted($Path)) { $Path } else { Join-Path $RepoRoot $Path } }
$maskPath = Resolve-SpecPath $specData.mask
$texturesDir = Resolve-SpecPath $specData.out
$outDir = Join-Path $ToolsOut 'face_fold'
New-Item -ItemType Directory -Force $outDir | Out-Null

function Invoke-FoldEditor([string]$Step) {
    $editor = Join-Path (Get-EngineRoot) 'Engine\Binaries\Win64\UnrealEditor.exe'
    $result = Join-Path $outDir "$Step.json"
    $log = Join-Path $outDir "$Step.log"
    if (Test-Path $result) { Remove-Item $result -Force }
    $env:SANDBOX_FOLD_STEP = $Step
    $env:SANDBOX_FOLD_NAME = $specData.character
    $env:SANDBOX_FOLD_DIR = Split-Path $maskPath -Parent
    $env:SANDBOX_FOLD_TEXTURES = $texturesDir
    $env:SANDBOX_FOLD_ASSETS = $specData.assets
    $env:SANDBOX_RESULT = $result
    $arguments = "`"$ProjectFile`" -ExecutePythonScript=`"$(Join-Path $PSScriptRoot 'python\face_fold_editor.py')`" -nohmd -DisablePlugins=OpenXR -nosplash -nopause -unattended -abslog=`"$log`""
    $null = Invoke-Process -FilePath $editor -ArgumentString $arguments -TimeoutSec $TimeoutSec
    $done = Read-JsonFile $result
    if (-not $done -or -not $done.ok) {
        Write-Output "FACE FOLD ERROR: the $Step step failed: $(if ($done) { $done.error } else { "no result; see $log" })"
        exit 1
    }
    return $done
}

$pictures = @($maskPath)
if ($specData.wrinkles) {
    $pictures += @($specData.wrinkles.normal) + @($specData.wrinkles.colour)
    if ($specData.wrinkles.masks) { $pictures += @($specData.wrinkles.masks.slices) }
    $pictures = @($pictures | ForEach-Object { Resolve-SpecPath $_ })
}
$missing = @($pictures | Where-Object { -not (Test-Path $_) })
if ('export' -in $stepList -and ($Force -or $missing.Count -gt 0)) { $null = Invoke-FoldEditor 'export' }
$said = ''
if ('textures' -in $stepList) {
    $missing = @($pictures | Where-Object { -not (Test-Path $_) })
    if ($missing.Count -gt 0) { Write-Output "FACE FOLD ERROR: no $($missing[0]) (the export step writes it)"; exit 1 }
    $report = Join-Path $texturesDir 'fold.json'
    if (Test-Path $report) { Remove-Item $report -Force }
    $script = Join-Path $PSScriptRoot 'python\face_fold.py'
    $run = Invoke-Process -FilePath 'python' -ArgumentString "`"$script`" `"$specPath`"" -CaptureOutput
    $run.Output | Set-Content -Path (Join-Path $outDir 'textures.log') -Encoding UTF8
    if (-not (Test-Path $report)) { Write-Output "FACE FOLD ERROR: the textures were not made (numpy, scipy and Pillow installed?); see $(Join-Path $outDir 'textures.log')"; exit 1 }
    $said = (@($run.Output | Where-Object { $_ -like 'FACE FOLD OK:*' }) | Select-Object -Last 1) -replace '^FACE FOLD OK: ', '' -replace '; [^;]*$', ''
}
$applied = $null
# apply and restore write the face's materials and Epic's mask array; export only reads
if ('apply' -in $stepList -or 'restore' -in $stepList) { Stop-PoolForContent 'FACE FOLD' }
if ('apply' -in $stepList) { $applied = Invoke-FoldEditor 'apply' }
if ('restore' -in $stepList) { $applied = Invoke-FoldEditor 'restore' }
$materials = if ($applied) { " $(@($applied.instances).Count) skin material(s) of $($specData.character) set." } else { '' }
Write-Output "FACE FOLD OK: $($stepList -join ',').$materials $said Results: $outDir"
exit 0
