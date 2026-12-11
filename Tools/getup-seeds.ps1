# The stand of falls and get-ups (Tools\getup-stand.ps1) on several seeds side by side, one line a seed: a setting
# is chosen on three seeds, never on one (a figure from one seed is luck).
#   powershell -ExecutionPolicy Bypass -File Tools\getup-seeds.ps1
#   ... -Seeds "1,2,3"          the seeds, each a stand of its own
#   ... -Tune "name=value,..."  tuning overrides for every run
#   ... -TuningDir <dir>        passed on: the tuning files from this directory instead of Config\Tuning
#   ... -Label friction05       names the output: Saved\Matrix\getup_seeds\<Label>\seed_<n> (and seed_<n>.txt, what
#                               the stand printed)
#   ... -Parallel 3             engine processes of each stand; the stands run at the same time (three seeds at 3
#                               are nine processes: an engine process takes 1.75 GB, and fifteen ran out of 32 GB). Inside
#                               a check set (Tools\checks.ps1, Tools\natural.ps1) the stands' runs go to the set's queue
#                               instead. Alone, three queues of their own are faster than one of nine processes (78 s
#                               against 87 s): in one queue a stand's trials drawn again wait for a process the other
#                               stands keep busy (docs/testing.md, "Faster checks, stage 1")
#   ... -PressN 300, -HoldHands 1, -Only "table,chair", -StopStandingS 0     passed on to every stand
#   ... -Near 70                 passed on as well (R10, step 5: a viewer by every fallen body; its line is printed for each seed)
#   ... -CommandAtS 3            passed on with -Near (R10, step 8 in part: get_up told with the viewer near; C39's line for each seed)
#   ... -FurnitureRoom movable_room   passed on: the room whose table and chair the falls are placed by (movable_room: things with mass)
#
# Prints first the sums over all seeds (the verdict line), R2's gate and the start of the attempts, then for each seed:
# the falls that end standing, those at the first attempt, attempts a fall, and the assist's mean share of body weight
# while getting up. Exit code: 0 every stand met its criterion,
# 1 one did not, 2 a stand gave no result.
param(
    [string]$Seeds = '1,2,3',
    [string]$Tune,
    [string]$TuningDir,
    [string]$Label = 'seeds',
    [int]$Parallel = 3,
    [double]$PressN = 0,
    [int]$HoldHands = 0,
    [string]$Only,
    [double]$StopStandingS = -1,
    [double]$Near = 0,
    [double]$CommandAtS = -1,
    [string]$FurnitureRoom
)
. "$PSScriptRoot\common.ps1"

# (The label names a folder that is emptied: nothing that reaches outside Saved.)
if ($Label -notmatch '^[A-Za-z0-9_\-\.]+$') { Write-Output "GETUP SEEDS ERROR: -Label takes letters, digits, '_', '-' and '.', not '$Label'"; exit 2 }
$root = Join-Path $RepoRoot "Saved\Matrix\getup_seeds\$Label"
if (Test-Path $root) { Remove-Item $root -Recurse -Force }
New-Item -ItemType Directory -Force $root | Out-Null
$stand = Join-Path $PSScriptRoot 'getup-stand.ps1'
$started = Get-Date

$seedList = @($Seeds -split ',' | ForEach-Object { $_.Trim() } | Where-Object { $_ })
if ($seedList.Count -eq 0) { Write-Output 'GETUP SEEDS ERROR: -Seeds names no seed (a gate over no stand would pass)'; exit 2 }
$running = @()
foreach ($seedText in $seedList) {
    $seedNumber = [int]$seedText.Trim()
    $outDir = Join-Path $root "seed_$seedNumber"
    $arguments = "-NoProfile -ExecutionPolicy Bypass -File `"$stand`" -Seed $seedNumber -Parallel $Parallel -Out `"$outDir`""
    if ($Tune) { $arguments += " -Tune `"$Tune`"" }
    # Without a trailing backslash, which would escape the closing quote of the argument.
    if ($TuningDir) { $arguments += " -TuningDir `"$([System.IO.Path]::GetFullPath($TuningDir).TrimEnd('\'))`"" }
    if ($PressN -gt 0) { $arguments += " -PressN $PressN" }
    if ($HoldHands -gt 0) { $arguments += " -HoldHands $HoldHands" }
    if ($Only) { $arguments += " -Only `"$Only`"" }
    if ($FurnitureRoom) { $arguments += " -FurnitureRoom `"$FurnitureRoom`"" }
    if ($StopStandingS -ge 0) { $arguments += " -StopStandingS $StopStandingS" }
    if ($Near -gt 0) { $arguments += " -Near $Near" }
    if ($Near -gt 0 -and $CommandAtS -ge 0) { $arguments += " -CommandAtS $CommandAtS" }
    $printed = Join-Path $root "seed_$seedNumber.txt"
    $process = Start-Process powershell -ArgumentList $arguments -RedirectStandardOutput $printed -WindowStyle Hidden -PassThru
    $running += [pscustomobject]@{ seed = $seedNumber; process = $process; dir = $outDir; printed = $printed }
}
# Inside a check set the stands inherit its pool (Invoke-ScenarioBatch); alone each call of each stand makes its own.
Wait-CheckChildren -Children @($running | ForEach-Object { $_.process })
$seconds = [Math]::Round(((Get-Date) - $started).TotalSeconds, 0)

$exit = 0
$sumStand = 0; $sumFalls = 0; $sumFirst = 0; $sumAttempts = 0; $shares = @()
$lines = @()
$allFalls = @()
$choices = @()
foreach ($one in $running) {
    $result = Read-JsonFile (Join-Path $one.dir 'getup-stand.json')
    if (-not $result -or -not $result.ok) {
        $lines += ('  seed {0}: no result (see {1})' -f $one.seed, $one.printed)
        $exit = 2
        continue
    }
    $falls = @($result.results | Where-Object { $_.fell })
    $up = @($falls | Where-Object { $_.got_up })
    $first = @($up | Where-Object { $_.attempts -eq 1 }).Count
    $attempts = ($falls | Measure-Object attempts -Sum).Sum
    $share = ($falls | Where-Object { $_.assist_share_mean -gt 0 } | Measure-Object assist_share_mean -Average).Average
    $pressed = ''
    if ($PressN -gt 0) {
        $line = Get-Content $one.printed | Where-Object { $_ -match 'stood while they were pressed' } | Select-Object -First 1
        if ($line) { $pressed = '; ' + $line.Trim() }
    }
    if ($HoldHands -gt 0) {
        $line = Get-Content $one.printed | Where-Object { $_ -match 'pulled free and stood' } | Select-Object -First 1
        if ($line) { $pressed += '; ' + $line.Trim() }
    }
    if ($Near -gt 0) {
        $line = Get-Content $one.printed | Where-Object { $_ -match 'a viewer .* cm from every fallen pelvis' } | Select-Object -First 1
        if ($line) { $pressed += '; ' + $line.Trim() }
        $line = Get-Content $one.printed | Where-Object { $_ -match 'get_up told .* after the viewer came' } | Select-Object -First 1
        if ($line) { $pressed += '; ' + $line.Trim() }
    }
    $line = Get-Content $one.printed | Where-Object { $_ -match 'from the first attempt to the first standing' } | Select-Object -First 1
    if ($line) { $pressed += '; ' + $line.Trim() }
    # The authority by direction and by body (control.authority), as the stand printed it.
    $line = Get-Content $one.printed | Where-Object { $_ -match 'authority while getting up' } | Select-Object -First 1
    if ($line) { $pressed += '; ' + $line.Trim() }
    $line = Get-Content $one.printed | Where-Object { $_ -match 'were not led' } | Select-Object -First 1
    if ($line) { $pressed += '; ' + $line.Trim() }
    $lines += ('  seed {0}: {1} of {2} stand, {3} at the first attempt, {4:N2} attempts a fall, assist share {5:N2}{6}' -f `
        $one.seed, $up.Count, $falls.Count, $first, ($attempts / [Math]::Max($falls.Count, 1)), $share, $pressed)
    $sumStand += $up.Count; $sumFalls += $falls.Count; $sumFirst += $first; $sumAttempts += $attempts; $shares += $share
    $allFalls += $falls
    # Which clip each fall took and how each attempt ended (docs/active-ragdoll.md, section 9; R2's step 8).
    foreach ($fall in $falls) {
        $choices += [ordered]@{ seed = $one.seed; trial = $fall.number; kind = $fall.kind; got_up = $fall.got_up; attempts = $fall.attempts
            rise_trunk_deg = $fall.rise_trunk_deg; rise_feet_cm = $fall.rise_feet_cm; held_pose_s = $fall.held_pose_s; starts = @($fall.starts) }
    }
    if (-not $result.pass -and $exit -eq 0) { $exit = 1 }
}
# R2's gate over every seed (docs/active-ragdoll.md, decisions 16 and 21): C19, attempts given up and the longest pose held while
# getting up; C27, the trunk from upright and the farther foot from the pelvis as the pelvis passes 70 cm, the median of all and of
# each clip. Read, not judged.
# The median as the scorecard takes it (Tools\natural.ps1): the mean of the two middle values of an even count.
$median = {
    param($values)
    $sorted = @($values | Sort-Object)
    if ($sorted.Count -eq 0) { return [double]::NaN }
    $middle = [int][Math]::Floor(($sorted.Count - 1) / 2)
    if ($sorted.Count % 2 -eq 1) { return [double]$sorted[$middle] }
    return ([double]$sorted[$middle] + [double]$sorted[$middle + 1]) / 2.0
}
$gateLine = $null
if ($allFalls.Count -gt 0) {
    $givenUp = 0
    foreach ($fall in $allFalls) { $givenUp += [Math]::Max([int]$fall.attempts - [int]$fall.successes, 0) }
    $holds = @($allFalls | Where-Object { $null -ne $_.held_pose_s } | ForEach-Object { [double]$_.held_pose_s })
    $longHolds = @($holds | Where-Object { $_ -gt 1.0 }).Count
    # No fall that got up has no pose held to tell of: said as not measured, not as 0.
    $longest = [double]::NaN
    if ($holds.Count -gt 0) { $longest = ($holds | Measure-Object -Maximum).Maximum }
    $shaped = @($allFalls | Where-Object { $null -ne $_.rise_trunk_deg -and [double]$_.rise_trunk_deg -ge 0 -and $null -ne $_.rise_feet_cm -and [double]$_.rise_feet_cm -ge 0 })
    $within = @($shaped | Where-Object { [double]$_.rise_trunk_deg -le 45 -and [double]$_.rise_feet_cm -le 30 }).Count
    $byClip = @()
    foreach ($group in @($shaped | Group-Object clip | Sort-Object Name)) {
        $byClip += ('{0} {1:N0} deg {2:N0} cm ({3} of {4})' -f ([string]$group.Name).Split('_')[-1], (& $median @($group.Group | ForEach-Object { [double]$_.rise_trunk_deg })),
            (& $median @($group.Group | ForEach-Object { [double]$_.rise_feet_cm })),
            @($group.Group | Where-Object { [double]$_.rise_trunk_deg -le 45 -and [double]$_.rise_feet_cm -le 30 }).Count, $group.Count)
    }
    $gateLine = ('  R2''s gate: C19 {0} of {1} attempts given up ({2:N1}%), a pose held over 1.0 s in {3} (longest {4:N2} s); C27 trunk {5:N1} deg, farther foot {6:N1} cm in the median, both within 45 deg and 30 cm in {7} of {8}; by clip: {9}' -f `
        $givenUp, $sumAttempts, (100.0 * $givenUp / [Math]::Max($sumAttempts, 1)), $longHolds, $longest,
        (& $median @($shaped | ForEach-Object { [double]$_.rise_trunk_deg })), (& $median @($shaped | ForEach-Object { [double]$_.rise_feet_cm })),
        $within, $shaped.Count, ($byClip -join ', '))
}
# How the attempts began (R2's step 8; read only, in both modes): the clip as laid against the body as it lay, the first attempt of each
# fall and every attempt; the attempts that lost the pelvis, and those that lost it within a quarter second; the clips the first attempts
# took (a mirror image marked '); the time in the clip they began from.
$startLine = $null
$firstStarts = @($choices | Where-Object { $_.starts.Count -gt 0 } | ForEach-Object { $_.starts[0] })
$everyStart = @($choices | ForEach-Object { $_.starts } | Where-Object { $_ })
if ($firstStarts.Count -gt 0) {
    $measured = { param($values, $field) @($values | Where-Object { $null -ne $_.$field -and [double]$_.$field -ge 0 } | ForEach-Object { [double]$_.$field }) }
    $worst = { param($values) if ($values.Count -gt 0) { ($values | Measure-Object -Maximum).Maximum } else { [double]::NaN } }
    $pelvisOff = & $measured $firstStarts 'pelvis_off_cm'
    $off = & $measured $firstStarts 'off_cm'
    $pose = & $measured $firstStarts 'pose_deg'
    $lostPelvis = @($everyStart | Where-Object { [string]$_.ended -like '*the pelvis is*' })
    $lostAtOnce = @($lostPelvis | Where-Object { [double]$_.ended_s - [double]$_.at_s -le 0.25 })
    $taken = @($firstStarts | Group-Object { ([string]$_.clip).Split('_')[-1] + $(if ($_.mirrored) { "'" } else { '' }) } | Sort-Object Name | ForEach-Object { '{0} {1}' -f $_.Name, $_.Count })
    $startLine = ('  The start (first attempts): the pelvis {0:N1} cm from the clip''s in the median ({1:N1} at most), the compared bones {2:N1} cm ({3:N1}), the pose {4:N1} deg; from {5:N2} s of the clip in the median; of {6} attempts {7} lost the pelvis, {8} within 0.25 s; clips {9}' -f `
        (& $median $pelvisOff), (& $worst $pelvisOff), (& $median $off), (& $worst $off), (& $median $pose),
        (& $median @($firstStarts | ForEach-Object { [double]$_.time_s })), $everyStart.Count, $lostPelvis.Count, $lostAtOnce.Count, ($taken -join ', '))
    Write-JsonFile (Join-Path $root 'choices.json') ([ordered]@{ label = $Label; tune = $Tune; tuning_dir = $TuningDir; falls = $choices })
}
$verdict = 'OK'
if ($exit -ne 0) { $verdict = 'FAILED' }
$meanShare = 0.0
if ($shares.Count -gt 0) { $meanShare = ($shares | Measure-Object -Average).Average }
# The verdict as a file (Tools\checks.ps1 decides by it): every stand gave its result (ok) and met its criterion (pass).
Write-JsonFile (Join-Path $root 'getup-seeds.json') ([ordered]@{ ok = ($exit -ne 2); pass = ($exit -eq 0); label = $Label; seeds = @($seedList); stand = $sumStand; falls = $sumFalls
    first_attempt = $sumFirst; attempts = $sumAttempts; assist_share_mean = $meanShare; seconds = $seconds; tune = $Tune; tuning_dir = $TuningDir })
Write-Output ('GETUP SEEDS {0}: {1} of {2} fall(s) end standing, {3} at the first attempt, {4:N2} attempts a fall, assist share {5:N2}; {6} s; {7}' -f `
    $verdict, $sumStand, $sumFalls, $sumFirst, ($sumAttempts / [Math]::Max($sumFalls, 1)), $meanShare, $seconds, $Label)
if ($gateLine) { Write-Output $gateLine }
if ($startLine) { Write-Output $startLine }
$lines | ForEach-Object { Write-Output $_ }
if ($Tune) { Write-Output "  tune: $Tune" }
if ($TuningDir) { Write-Output "  tuning directory: $TuningDir" }
exit $exit
