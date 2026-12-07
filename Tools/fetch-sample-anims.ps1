# Copies the ragdoll clips of Epic's Game Animation Sample (get-ups, poses on the floor, flailing, reaching) and
# the skeleton they are made for into Content\Characters\UEFN_Mannequin, at the paths they have in the sample, so
# that they load as they are. The copy is not committed: it is Epic content, and the sample itself (5.4 GB) has
# to be downloaded by a person, from Fab or the Epic Games Launcher, as a project of its own.
#   powershell -ExecutionPolicy Bypass -File Tools\fetch-sample-anims.ps1 [-Source <the sample's project folder>] [-Force]
#   ... -PosePrior      also the clips the pose database is made of (Specs\pose_prior.json, "from_sample"; 240 MB)
#   ... -Locomotion     also the run's starts, stops and loops forward (Animations\Run, M_Neutral_ and M_Relaxed_Run_(Start|Stop|Loop)_F*; decision 247)
#                       and the walk's starts and stops in every direction the sample has, by either foot (Animations\Walk, M_Neutral_ and
#                       M_Relaxed_Walk_(Start|Stop)_<F|FL|FR|LL|LR|RL|RR|B|BL|BR>_<L|R>foot; the relaxed set has F, B, LL and RL only), which the
#                       suite's led walks and steps take, and the stumbles' clips: M_relaxed_ragdoll_shove_stand_<F|B|L|R>_V (Interactions\Shoves)
#                       and M_Neutral_Jump_F_Land_Stumble_<L|R>foot (Animations\Jump) (Tools\bootstrap.ps1 asks for them)
# The sample is looked for in -Source, then in the environment variable GAME_ANIMATION_SAMPLE, then in
# Documents\Unreal Projects\GameAnimationSample. Only animation sequences are taken (M_ragdoll_*, and those -PosePrior and -Locomotion add) and their skeleton: its montages,
# blend spaces and chooser tables pull in the rest of the sample. Safe to re-run (skips when up to date).
# Exit code: 0 the clips are there, 2 the sample was not found or the copy is incomplete. The verdict is written to
# Saved\Tools\fetch-sample-anims.json as well (Tools\bootstrap.ps1 decides by it).
param([string]$Source, [switch]$Force, [switch]$PosePrior, [switch]$Locomotion)
. "$PSScriptRoot\common.ps1"

$resultFile = Join-Path $ToolsOut 'fetch-sample-anims.json'
if (Test-Path $resultFile) { Remove-Item $resultFile -Force }
function Stop-Fetch([int]$Code, [string]$Line, [switch]$Printed) {
    Write-JsonFile $resultFile ([ordered]@{ ok = ($Code -eq 0); exit_code = $Code; verdict = $Line })
    if (-not $Printed) { Write-Output $Line }
    exit $Code
}
# Before a copy into Content: a pool's process holds clips loaded (Tools\batch_keep.json, the motion library), so it is stopped
# first, as Stop-PoolForContent does for the editor's tools; a later call finds no pool and returns at once.
function Stop-PoolBeforeCopy {
    $why = Stop-Pool
    if ($why) { Stop-Fetch 2 "FETCH ERROR: the pool did not stop: $why (Tools\pool.ps1 -Status)" }
}

if (-not $Source) { $Source = $env:GAME_ANIMATION_SAMPLE }
if (-not $Source) { $Source = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Unreal Projects\GameAnimationSample' }
$sampleContent = Join-Path $Source 'Content\Characters\UEFN_Mannequin'
$destination = Join-Path $RepoRoot 'Content\Characters\UEFN_Mannequin'
$skeleton = 'Meshes\SK_UEFN_Mannequin.uasset'
$clipDir = 'Animations\Ragdoll'
$marker = Join-Path $destination "$clipDir\M_ragdoll_getup_stand_B.uasset"

# The clips of the pose database, by the spec's patterns: to where they are in the sample, so that they load as they are.
function Copy-PriorClips {
    $spec = Read-JsonFile (Join-Path $RepoRoot 'Specs\pose_prior.json')
    $copied = 0
    $there = 0
    foreach ($set in $spec.from_sample) {
        $from = Join-Path $sampleContent "Animations\$($set.folder)"
        $to = Join-Path $destination "Animations\$($set.folder)"
        $have = @()
        if (Test-Path $to) { $have = @(Get-ChildItem $to -Recurse -Filter '*.uasset' -File | Where-Object { $_.BaseName -match $set.pattern -and $_.BaseName -notmatch $spec.exclude }) }
        if ($have.Count -eq $set.clips -and -not $Force) { $there += $have.Count; continue }
        if (-not (Test-Path $from)) {
            Stop-Fetch 2 "FETCH ERROR: $from was not found (Epic's Game Animation Sample; see the top of this script)"
        }
        $files = @(Get-ChildItem $from -Recurse -Filter '*.uasset' -File | Where-Object { $_.BaseName -match $set.pattern -and $_.BaseName -notmatch $spec.exclude })
        if ($files.Count -ne $set.clips) {
            Stop-Fetch 2 "FETCH ERROR: the sample has $($files.Count) clips of '$($set.pattern)' in $($set.folder), $($set.clips) were expected (Specs\pose_prior.json)"
        }
        foreach ($file in $files) {
            $target = Join-Path $to $file.FullName.Substring($from.Length + 1)
            New-Item -ItemType Directory -Force (Split-Path -Parent $target) | Out-Null
            Stop-PoolBeforeCopy
            Copy-Item -Path $file.FullName -Destination $target -Force
            $copied++
        }
    }
    Write-Output "FETCH OK: $copied clips of the pose database copied, $there were there"
}

# Decision 247: the run's clips forward, from the sample's Animations\Run, to where they are in it; and since R4's step after decision
# 248 the walk's starts and stops (Animations\Walk) that the led walks of the suite (walk_hit_chest, walk_slow_slap) take, which
# -PosePrior's wider set copied before; since R4's steps every way (decision 245) in all ten directions by either foot (the sample's
# "Reface" starts, which turn the body round as they go, are not taken); and for its stumbles after a shove, the standing body shoved from four
# ways (Interactions\Shoves, the shoved one's, _V, which -PosePrior copies as well) and the landing of a jump that stumbles forward (Animations\Jump).
function Copy-LocomotionClips {
    $sets = @(
        @{ folder = 'Run'; pattern = '^M_(Neutral|Relaxed)_Run_(Start|Stop|Loop)_F(_|$)'; what = 'run' },
        @{ folder = 'Walk'; pattern = '^M_(Neutral|Relaxed)_Walk_(Start|Stop)_(F|FL|FR|LL|LR|RL|RR|B|BL|BR)_(L|R)foot$'; what = 'walk'; expected = 56 },
        @{ folder = 'Interactions\Shoves'; pattern = '^M_relaxed_ragdoll_shove_stand_(F|B|L|R)_V$'; what = 'shove'; expected = 4 },
        @{ folder = 'Jump'; pattern = '^M_Neutral_Jump_F_Land_Stumble_(L|R)foot$'; what = 'stumble'; expected = 2 }
    )
    foreach ($set in $sets) {
        $from = Join-Path $sampleContent "Animations\$($set.folder)"
        $to = Join-Path $destination "Animations\$($set.folder)"
        if (-not (Test-Path $from)) { Stop-Fetch 2 "FETCH ERROR: $from was not found (Epic's Game Animation Sample; see the top of this script)" }
        $files = @(Get-ChildItem $from -Filter '*.uasset' -File | Where-Object { $_.BaseName -match $set.pattern })
        if ($files.Count -eq 0) { Stop-Fetch 2 "FETCH ERROR: no $($set.what) clips in $from" }
        # (The walk's: 40 neutral starts and stops, ten directions by either foot, and 16 relaxed, four directions.)
        if ($set.expected -and $files.Count -ne $set.expected) { Stop-Fetch 2 "FETCH ERROR: $($files.Count) $($set.what) clips in $from, $($set.expected) were expected" }
        New-Item -ItemType Directory -Force $to | Out-Null
        $copied = 0
        foreach ($file in $files) {
            $target = Join-Path $to $file.Name
            if ((Test-Path $target) -and -not $Force) { continue }
            Stop-PoolBeforeCopy
            Copy-Item -Path $file.FullName -Destination $target -Force
            $copied++
        }
        Write-Output "FETCH OK: $copied $($set.what) clips copied, $($files.Count - $copied) were there"
    }
}

if ($Locomotion) { Copy-LocomotionClips }

if ((Test-Path $marker) -and (Test-Path (Join-Path $destination $skeleton)) -and -not $Force) {
    $present = "FETCH OK: the sample's ragdoll clips are already present"
    Write-Output $present
    if ($PosePrior) { Copy-PriorClips }
    Stop-Fetch 0 $present -Printed
}
if (-not (Test-Path (Join-Path $sampleContent $skeleton))) {
    Stop-Fetch 2 "FETCH ERROR: Epic's Game Animation Sample was not found at $Source (download it from Fab or the Epic Games Launcher, create a project from it, and pass its folder with -Source or in GAME_ANIMATION_SAMPLE)"
}

Stop-PoolBeforeCopy
New-Item -ItemType Directory -Force (Join-Path $destination 'Meshes') | Out-Null
New-Item -ItemType Directory -Force (Join-Path $destination $clipDir) | Out-Null
Copy-Item -Path (Join-Path $sampleContent $skeleton) -Destination (Join-Path $destination $skeleton) -Force
$clips = @(Get-ChildItem (Join-Path $sampleContent $clipDir) -Filter 'M_ragdoll_*.uasset' -File)
foreach ($clip in $clips) { Copy-Item -Path $clip.FullName -Destination (Join-Path $destination "$clipDir\$($clip.Name)") -Force }
if (-not (Test-Path $marker)) {
    Stop-Fetch 2 "FETCH ERROR: copy finished but $marker is missing"
}
if ($PosePrior) { Copy-PriorClips }
Stop-Fetch 0 "FETCH OK: copied $($clips.Count) ragdoll clips and their skeleton from $Source to Content\Characters\UEFN_Mannequin"
