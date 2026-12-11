# The stand against the photos (docs/face.md, part F8): a reference photo, today's face at rest and a trial of the face's
# controls side by side, the face seen from where the photo's camera stood.
#   powershell -ExecutionPolicy Bypass -File Tools\face-match.ps1                          every photo of the spec, the first guess
#   ... -Photos "e1_laugh,e4_frown"                                                        some of them (a file's name without its extension)
#   ... -Controls Saved\Tools\face\e1_try.json                                             the trial: raw controls of the rig by name;
#                                                                                          or several, {"trials": [{"name": "a",
#                                                                                          "controls": {...}}, ...]}, side by side on
#                                                                                          the sheet from one film; either under a
#                                                                                          photo's name for that photo alone
#   ... -Expression smile                                                                  the trial: a name of Specs\face\expressions.json
#   ... -Tune "face.wrinkle_brows=1,face.wrinkle_cheeks=1"                                 the trial's body with other tuning
#   ... -Spec <file.json>                                                                  another spec (default Specs\face\match.json)
#   ... -TimeoutSec <s>                                                                    each Python step's time limit (default 900)
# Without -Controls and -Expression the trial is the first guess: what the face finder (MediaPipe's face landmarker, run on
# this machine; the venv and the model of Tools\head-photo-fit.ps1) reads in the photo over what it reads in the spec's
# neutral photo, through the spec's map to the rig's controls. A guess is where a person starts: it is no result.
# Steps: the finder reads the photos; Tools\python\face_match.py plans a film a photo (the camera, the scenario: the face at
# rest, then held in each trial in turn); one call of Tools\film.ps1 renders them; the finder reads the rendered pictures;
# face_match.py draws a sheet a photo: the photo, today's face at rest and each trial, every picture turned and scaled by its
# own eyes to the photo's, and what the finder reads in each as an expression. A sheet holds the photo: it stays under the
# spec's "out", on this disk; renders.png beside it is the same without the photo.
# Judges nothing. Prints FACE MATCH OK and a line a photo, or FACE MATCH ERROR; <out>\<photo>\sheet.png, renders.png,
# match.json, trial.json.
param(
    [string]$Spec = 'Specs\face\match.json',
    [string]$Photos,
    [string]$Controls,
    [string]$Expression,
    [string]$Tune,
    [int]$TimeoutSec = 900
)
. "$PSScriptRoot\common.ps1"
function Stop-Match([string]$why) { Write-Output "FACE MATCH ERROR: $why"; exit 1 }
$specPath = if ([System.IO.Path]::IsPathRooted($Spec)) { $Spec } else { Join-Path $RepoRoot $Spec }
if (-not (Test-Path $specPath)) { Stop-Match "no spec $specPath" }
$specData = Get-Content $specPath -Raw -Encoding UTF8 | ConvertFrom-Json
if ($Controls -and $Expression) { Stop-Match 'give -Controls or -Expression, not both' }
if ($Controls) {
    if (-not [System.IO.Path]::IsPathRooted($Controls)) { $Controls = Join-Path $RepoRoot $Controls }
    if (-not (Test-Path $Controls)) { Stop-Match "no file $Controls" }
}
$outDir = Join-Path $RepoRoot $specData.out
New-Item -ItemType Directory -Force $outDir | Out-Null
$photoDir = Join-Path $RepoRoot $specData.photos
if (-not (Test-Path $photoDir)) { Stop-Match "no photos under $photoDir" }

# The photos by name: a file's name without its extension; the neutral photo is always read.
$all = @(Get-ChildItem $photoDir -File | Where-Object { $_.Extension -in '.png', '.jpg', '.jpeg', '.webp' -and $_.BaseName -notlike '*_lm' })
$names = @($Photos -split ',' | ForEach-Object { $_.Trim() } | Where-Object { $_ })
if ($names.Count -eq 0) { $names = @($all | ForEach-Object { $_.BaseName }) }
if (@($names | Select-Object -Unique).Count -ne $names.Count) { Stop-Match "a photo is named twice in -Photos '$Photos'" }
foreach ($name in @($names) + @($specData.neutral)) {
    if (@($all | Where-Object { $_.BaseName -eq $name }).Count -ne 1) { Stop-Match "no photo '$name' under $photoDir (there are: $(@($all | ForEach-Object { $_.BaseName }) -join ', '))" }
}
$read = @($all | Where-Object { $_.BaseName -in $names -or $_.BaseName -eq $specData.neutral })

# The face finder: the venv and the model Tools\head-photo-fit.ps1 uses, made here the same way when they are not there yet.
$venv = Join-Path $ToolsOut 'venv_face'
$venvPython = Join-Path $venv 'Scripts\python.exe'
if (-not (Test-Path $venvPython)) {
    & python -m venv $venv
    & $venvPython -m pip install -q -r (Join-Path $PSScriptRoot 'python\requirements-face.txt')
    if (-not (Test-Path $venvPython)) { Stop-Match "could not make the venv $venv" }
}
$model = Join-Path $ToolsOut 'face_fit\face_landmarker.task'
if (-not (Test-Path $model)) {
    New-Item -ItemType Directory -Force (Split-Path $model) | Out-Null
    Invoke-WebRequest -UseBasicParsing -Uri 'https://storage.googleapis.com/mediapipe-models/face_landmarker/face_landmarker/float16/latest/face_landmarker.task' -OutFile $model
}
function Invoke-Finder([string]$json, [string[]]$pictures) {
    Remove-Item $json -ErrorAction SilentlyContinue
    $quoted = ($pictures | ForEach-Object { "`"$_`"" }) -join ' '
    $null = Invoke-Process -FilePath $venvPython -ArgumentString "`"$(Join-Path $PSScriptRoot 'python\head_photo_landmarks.py')`" `"$model`" `"$json`" --plain $quoted" -TimeoutSec $TimeoutSec -CaptureOutput
    if (-not (Test-Path $json)) { Stop-Match "the face finder wrote nothing to $json" }
}
function Invoke-Match([string]$mode, [string]$arguments) {
    # What face_match.py printed; the caller looks for its verdict (an exit inside a function whose output is being kept
    # would drop the line that says why).
    $run = Invoke-Process -FilePath 'python' -ArgumentString "`"$(Join-Path $PSScriptRoot 'python\face_match.py')`" $mode `"$specPath`" $arguments" -TimeoutSec $TimeoutSec -CaptureOutput
    $run.Output | Set-Content -Path (Join-Path $outDir "$mode.log") -Encoding UTF8
    return @($run.Output)
}
function Stop-Unless([string[]]$lines, [string]$mode, [string]$okLine) {
    if (@($lines | Where-Object { $_ -like "$okLine*" }).Count -gt 0) { return }
    $said = @($lines | Where-Object { $_ -like 'FACE MATCH ERROR*' }) | Select-Object -Last 1
    if ($said) { Write-Output $said; exit 1 }
    Stop-Match "face_match.py $mode failed; see $(Join-Path $outDir "$mode.log")"
}

$started = Get-Date
$findFile = Join-Path $outDir 'find.json'
Invoke-Finder $findFile @($read | ForEach-Object { $_.FullName })

$filmsFile = Join-Path $outDir 'films.json'
$more = "--photos `"$($names -join ',')`""
if ($Controls) { $more += " --controls `"$Controls`"" }
if ($Expression) { $more += " --expression `"$Expression`"" }
if ($Tune) { $more += " --tune `"$Tune`"" }
Remove-Item $filmsFile -ErrorAction SilentlyContinue
$planned = Invoke-Match 'plan' "`"$findFile`" `"$filmsFile`" $more"
Stop-Unless $planned 'plan' 'MATCH PLAN OK'
# No picture of an earlier call may be read as this one's, whatever the film tool does.
foreach ($name in $names) {
    Get-ChildItem (Join-Path $RepoRoot "Saved\Films\match_$name") -Filter 'shot_*.png' -ErrorAction SilentlyContinue | Remove-Item -Force
}

$printed = @(& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'film.ps1') -Films $filmsFile)
$printed | Set-Content -Path (Join-Path $outDir 'films.log') -Encoding UTF8
$printed | Where-Object { $_ -match '^(FILM ERROR|FILM WARNING|SCENARIO (FAIL|ERROR|WARNING))' } | ForEach-Object { Write-Output "  $_" }
$shots = @()
foreach ($name in $names) {
    $found = @(Get-ChildItem (Join-Path $RepoRoot "Saved\Films\match_$name") -Filter 'shot_*.png' -ErrorAction SilentlyContinue)
    if ($found.Count -lt 2) { Stop-Match "the film of '$name' gave no pictures; see $(Join-Path $outDir 'films.log')" }
    $shots += @($found | ForEach-Object { $_.FullName })
}
$shotsFile = Join-Path $outDir 'shots.json'
Invoke-Finder $shotsFile $shots

$lines = Invoke-Match 'sheet' "`"$findFile`" `"$shotsFile`" --photos `"$($names -join ',')`""
Stop-Unless $lines 'sheet' 'FACE MATCH OK'
$seconds = [Math]::Round(((Get-Date) - $started).TotalSeconds, 0)
$lines | Where-Object { $_ -like 'FACE MATCH OK*' } | ForEach-Object { Write-Output "$_ ($seconds s)" }
$lines | Where-Object { $_ -match '^\s+\S' } | ForEach-Object { Write-Output $_ }
exit 0
