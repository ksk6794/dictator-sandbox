# The lids of the posed face as numbers (docs/face.md, part F1): a scenario with "body.face_probe" is run headless, the face's
# points at each of its moments are written beside the metrics (face_probe.bin, face_probe.json), and Tools\python\face_probe.py
# measures them: across each eye's width how much of the eyeball a viewer in front sees, how far the lids have run over each other,
# how far apart their front edges are and how wavy; how the wet rim faces and how much of it is seen; where the drawn fold of
# Specs\face\skin_detail.json lies over the upper lid's edge and how far it has moved since the open eye.
#   powershell -ExecutionPolicy Bypass -File Tools\face-probe.ps1
#   ... -Name face_lids              the scenario (default; its moments are open, blink 0.5, blink 0.75, shut, brows up, squint, frown)
#   ... -File <path.json>            a scenario file from anywhere
#   ... -Characters "SandboxNPC70W,SandboxNPC70"   the same on other MetaHumans of Content\MetaHumans, a run each (SandboxNPC70 is
#                                    the MetaHuman's own head, which shuts in a smooth line); default the scenario's own
#   ... -Tune "name=value,..."       tuning values for every run
#   ... -TuneB "name=value,..."      a second run of each character with these values beside the first (before and after)
#   ... -LabelA, -LabelB             the two runs' names in the output (default "a" and "b")
#   ... -Folds <spec.json>           the spec whose "folds" are the drawn lines (default Specs\face\skin_detail.json; -Folds "" none);
#                                    measured on the scenario's own character only: another head has other skin
#   ... -Out <dir>                   output directory (default Saved\Matrix\face_probe)
#   ... -Parallel 8                  engine processes side by side (default 8)
# All runs go through one queue. Prints for each run python's FACE PROBE line and a line a moment and an eye; writes
# <Out>\<run>\lids.json and lids.png (the edges drawn from the front) and <Out>\face-probe.json. Judges nothing.
# Exit code: 0 measured, 2 a run gave no result or could not be measured.
param(
    [string]$Name = 'face_lids',
    [string]$File,
    [string]$Characters,
    [string]$Tune,
    [string]$TuneB,
    [string]$LabelA = 'a',
    [string]$LabelB = 'b',
    [string]$Folds = 'Specs\face\skin_detail.json',
    [string]$Out,
    [int]$Parallel = 8
)
. "$PSScriptRoot\common.ps1"

if (-not $Out) { $Out = Join-Path $RepoRoot 'Saved\Matrix\face_probe' }
$Out = [System.IO.Path]::GetFullPath($Out)
if (Test-Path $Out) { Remove-Item $Out -Recurse -Force }
New-Item -ItemType Directory -Force $Out | Out-Null

$sourceFile = Join-Path $RepoRoot "Scenarios\$Name.json"
if ($File) { $sourceFile = [System.IO.Path]::GetFullPath($File); $Name = [System.IO.Path]::GetFileNameWithoutExtension($File) }
if (-not (Test-Path $sourceFile)) { Write-Output "FACE PROBE ERROR: $sourceFile does not exist"; exit 2 }
$sourceText = [System.IO.File]::ReadAllText($sourceFile)
if ($sourceText -notmatch '"face_probe"') { Write-Output "FACE PROBE ERROR: $sourceFile has no `"face_probe`" in its body"; exit 2 }
$foldsFile = ''
if ($Folds) {
    $foldsFile = $Folds
    if (-not [System.IO.Path]::IsPathRooted($foldsFile)) { $foldsFile = Join-Path $RepoRoot $foldsFile }
    if (-not (Test-Path $foldsFile)) { Write-Output "FACE PROBE ERROR: $foldsFile does not exist"; exit 2 }
}

# The face's own life (its blinks, its eyes' look and their small moves, its answers to the body) is off in these runs, each
# unless the call names its value: a moment is measured in the state it keys (decisions 318 and 324 to 326).
$lifeOff = (@('face.blink', 'face.gaze', 'face.darts', 'face.react') | Where-Object { "$Tune,$TuneB" -notmatch ([regex]::Escape($_) + '=') } | ForEach-Object { "$_=0" }) -join ','
if ($lifeOff) { $Tune = (@($lifeOff, $Tune) | Where-Object { $_ }) -join ',' }

# The runs: each character, with -Tune, and with -TuneB beside it.
$own = Get-ScenarioCharacter -Text $sourceText
$people = @($own)
if ($Characters) { $people = @($Characters -split ',' | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
$runs = @()
foreach ($person in $people) {
    $text = $sourceText
    if ($person -ne $own) {
        $text = ConvertTo-CharacterScenario -Text $sourceText -Character $person
        if (-not $text) { Write-Output "FACE PROBE ERROR: $person cannot be put in its scenario (the CHARACTER NOTE above says why)"; exit 2 }
    }
    $sides = @(@{ Label = $LabelA; Tune = $Tune })
    if ($TuneB) { $sides += @{ Label = $LabelB; Tune = (@($Tune, $TuneB) | Where-Object { $_ }) -join ',' } }
    foreach ($side in $sides) {
        $run = "$person"
        if ($TuneB) { $run = "${person}_$($side.Label)" }
        $dir = Join-Path $Out $run
        New-Item -ItemType Directory -Force $dir | Out-Null
        $scenarioFile = Join-Path $dir "$Name.json"
        [System.IO.File]::WriteAllText($scenarioFile, $text)
        $runs += @{ Run = $run; Person = $person; Dir = $dir; File = $scenarioFile; Tune = $side.Tune; Own = ($person -eq $own) }
    }
}

$jobs = @()
foreach ($run in $runs) {
    $job = @{ File = $run.File; Out = $run.Dir }
    if ($run.Tune) { $job.Tune = $run.Tune }
    $jobs += $job
}
Invoke-ScenarioBatch -Jobs $jobs -Parallel $Parallel

$script = Join-Path $PSScriptRoot 'python\face_probe.py'
$results = @()
$failed = @()
foreach ($run in $runs) {
    $metrics = Read-JsonFile (Join-Path $run.Dir 'metrics.json')
    if (-not $metrics -or -not $metrics.ok) {
        $why = 'no result'
        if ($metrics -and $metrics.error) { $why = $metrics.error }
        Write-Output "FACE PROBE ERROR: the run of $($run.Run) gave no result ($why)"
        $failed += $run.Run
        continue
    }
    $arguments = "`"$script`" `"$($run.Dir)`" --label `"$($run.Run)`""
    if ($foldsFile -and $run.Own) { $arguments += " --folds `"$foldsFile`"" }
    $measured = Invoke-Process -FilePath 'python' -ArgumentString $arguments -TimeoutSec 300 -CaptureOutput
    $measured.Output | ForEach-Object { Write-Output $_ }
    $lids = Read-JsonFile (Join-Path $run.Dir 'lids.json')
    if (-not $lids -or -not $lids.ok) { $failed += $run.Run; continue }
    $results += [ordered]@{ run = $run.Run; character = $run.Person; tune = "$($run.Tune)"; hash = $metrics.hashes.bodies; lids = (Join-Path $run.Dir 'lids.json'); picture = (Join-Path $run.Dir 'lids.png') }
}
Write-JsonFile -Path (Join-Path $Out 'face-probe.json') -Object ([ordered]@{ ok = ($failed.Count -eq 0); scenario = $Name; folds = $foldsFile; runs = $results; failed = $failed })
if ($failed.Count -gt 0) { exit 2 }
exit 0
