# Runs every scenario in Scenarios\ headless, several at a time, and prints one line per scenario.
#   powershell -ExecutionPolicy Bypass -File Tools\suite.ps1 [-Filter drop*]
#   ... -Tier smoke            only the scenarios whose file says "tier": "smoke" (SP-11, decision 262): every state of the
#                              body with a hit, a push and a grab in it, and every kind of interaction once; the inner loop's
#                              check. The whole suite with its baseline comparison closes a step
#   ... -Parallel 8            scenario processes at a time. 1 runs them one after another, which is the way
#                              to get physics step times that nothing else disturbed
#   ... -SaveBaseline <name>   afterwards keep the results as Saved\Baselines\<name> (Tools\baseline.ps1 -Save)
#   ... -Force                 with -SaveBaseline: write over a baseline of that name (refused before the runs without it;
#                              decision 251)
#   ... -Baseline <name>       afterwards say which scenarios differ from that baseline (Tools\baseline.ps1 -Compare: the outcomes
#                              beyond their tolerances first, then the hashes; -Moves "a*,b" the scenarios the change is to move)
#   ... -Long                  also the scenarios that simulate more than a minute (stand_npc_10min: drift over ten
#                              minutes of standing). Left out by default: one of them took 60 of the suite's 80 s.
#                              Run them at the end of a part and at a milestone's gate
#   ... -Tune "name=value,..." tuning overrides for every run: the whole suite against other values. Its runs
#                              and its result file then go to Saved\Suites\<Label> (-Label, "tuned" by default)
#                              and leave Saved\Scenarios and Saved\Tools\suite.json, which baselines are made
#                              of, as they were; -SaveBaseline and -Baseline are refused with it
#   ... -Label <name>          without -Tune: the files as they are, into Saved\Suites\<name> in the same way (the
#                              benchmark's suite, Tools\bench.ps1); -SaveBaseline and -Baseline are refused with it
# Besides each scenario's own expectations it holds the whole set to the limits that are stated for "any
# scenario": no simulated body's joints stretch by more than -MaxJointStretchCm, no commanded body's muscle command jumps by more
# than -MaxCommandJumpNm in a frame (C25, decision 443). The worst scenario of each is printed. So is, as a figure and not a
# limit ("[fig ]"), the longest mean physics step and the worst of the game thread's parts that every run writes (game_ms: the
# body's tick, its longest frame, the face, the hands, the run's own measurements; AQ-1 of docs/architecture-audit.md), into
# suite.json's "figures" as well. The whole set's limit of 1.5 ms on the physics step's mean is Tools\bench.ps1's, which runs alone
# (AQ-29): eight processes side by side read longer than one.
#
# The physics step is timed by the clock, and runs that share the processor read longer than they are. So a
# scenario that is over its own step limit after the parallel pass (its file's max_physics_step_mean_ms)
# is run once more by itself, and that run is the one that counts. Sharing the processor never
# makes a step read shorter, so nothing over the limit can slip through.
# A scenario whose file names a "known_failure" (the reason, and until when) fails on purpose: it is run and printed
# as SCENARIO KNOWN FAILURE and does not fail the suite, as long as the checks it fails are among those its file names in
# "known_failure_checks" (any other failed check fails the suite); if it passes, the suite says so (KNOWN FAILURE PASSES),
# so that the mark is taken away. The limits for the whole set still hold for it.
# Writes Saved\Tools\suite.json. Exit code: 0 all pass, 1 at least one failed, broke a limit or could not run.
param(
    [string]$Filter = '*',
    [string]$Tier,
    [int]$Parallel = 8,
    [double]$MaxJointStretchCm = 2.0,
    # C25 (T15, decision 443): no command of the muscles jumps by more than this in a frame, in any scenario whose body is commanded.
    [double]$MaxCommandJumpNm = 439,
    [string]$SaveBaseline,
    # With -SaveBaseline: write over a baseline of that name (refused before the runs without it; decision 251).
    [switch]$Force,
    [string]$Baseline,
    # With -Baseline: the scenarios the change is to move (Tools\baseline.ps1 -Moves): what moves outside them is marked.
    [string]$Moves,
    [switch]$Long,
    [string]$Tune,
    [string]$Label = 'tuned'
)
. "$PSScriptRoot\common.ps1"

if ($SaveBaseline -and -not $Force -and (Test-Path (Join-Path $RepoRoot "Saved\Baselines\$SaveBaseline"))) {
    Write-Output "SUITE ERROR: a baseline '$SaveBaseline' is already kept (Saved\Baselines\$SaveBaseline); another name, or -Force to write over it"
    exit 1
}
if ($Tier -and $SaveBaseline) {
    # a baseline is the whole suite's: one of a tier's scenarios would hold no other scenario's hashes (decision 262)
    Write-Output 'SUITE ERROR: a baseline is made of the whole suite, not of a tier; -Baseline compares a tier with one'
    exit 1
}
if ($Tune -and ($SaveBaseline -or $Baseline)) {
    Write-Output 'SUITE ERROR: a suite run with -Tune is not what a baseline is made of or compared with'
    exit 1
}
# A label of its own, with or without -Tune, keeps the run out of Saved\Scenarios and Saved\Tools\suite.json.
$ownFolder = [bool]$Tune -or $PSBoundParameters.ContainsKey('Label')
if ($ownFolder -and ($SaveBaseline -or $Baseline)) {
    Write-Output 'SUITE ERROR: a suite run with -Label goes to Saved\Suites\<Label>, which a baseline is not made of or compared with'
    exit 1
}
if ($ownFolder -and $Label -notmatch '^[A-Za-z0-9_\-\.]+$') {
    Write-Output "SUITE ERROR: -Label takes letters, digits, '_', '-' and '.', not '$Label'"
    exit 1
}
$runRoot = Join-Path $RepoRoot 'Saved\Scenarios'
$resultDir = $ToolsOut
if ($ownFolder) {
    $runRoot = Join-Path $RepoRoot "Saved\Suites\$Label"
    if (Test-Path $runRoot) { Remove-Item $runRoot -Recurse -Force }
    New-Item -ItemType Directory -Force $runRoot | Out-Null
    $resultDir = $runRoot
}

$files = @(Get-ChildItem (Join-Path $RepoRoot 'Scenarios') -Filter '*.json' | Where-Object { $_.BaseName -like $Filter } | Sort-Object Name)
if ($Tier) {
    $files = @($files | Where-Object { [string](Read-JsonFile $_.FullName).tier -eq $Tier })
}
if (-not $Long) {
    $longFiles = @($files | Where-Object { [double](Read-JsonFile $_.FullName).duration_s -gt 60 })
    foreach ($file in $longFiles) { Write-Output ("SCENARIO SKIPPED: {0} ({1} s simulated; -Long runs it)" -f $file.BaseName, (Read-JsonFile $file.FullName).duration_s) }
    $files = @($files | Where-Object { $longFiles.FullName -notcontains $_.FullName })
}
if ($files.Count -eq 0) {
    Write-Output "SUITE FAILED: no scenario matches '$Filter'$(if ($Tier) { " in tier '$Tier'" })"
    exit 1
}

$started = Get-Date
$jobs = @()
foreach ($file in $files) {
    $job = @{ Name = $file.BaseName; Out = (Join-Path $runRoot $file.BaseName) }
    $scenarioFile = Read-JsonFile $file.FullName
    if ($scenarioFile.known_failure) {
        $job.KnownFailure = [string]$scenarioFile.known_failure
        $job.KnownChecks = @($scenarioFile.known_failure_checks | Where-Object { $_ } | ForEach-Object { [string]$_ })
    }
    if ($Tune) { $job.Tune = $Tune }
    $jobs += $job
}
Invoke-ScenarioBatch -Jobs $jobs -Parallel $Parallel

function Read-SuiteResult($job) {
    $metrics = Read-JsonFile (Join-Path $job.Out 'metrics.json')
    $failedChecks = @()
    if ($metrics -and $metrics.checks) { $failedChecks = @($metrics.checks | Where-Object { -not $_.pass } | ForEach-Object { $_.name }) }
    # What the limits for the whole set are judged by. Stretch is null for a body that is not simulated.
    $stretch = $null
    $stepMs = $null
    if ($metrics -and $metrics.metrics -and $null -ne $metrics.metrics.max_joint_stretch_cm) { $stretch = [double]$metrics.metrics.max_joint_stretch_cm }
    if ($metrics -and $metrics.physics_step_ms) { $stepMs = [double]$metrics.physics_step_ms.mean }
    # (A body under active control has control.pose; a passive drop and a picture scene have none and owe no jump.)
    $jumpNm = $null
    $commanded = [bool]($metrics -and $metrics.ok -and $metrics.control -and $metrics.control.pose)
    if ($commanded -and $null -ne $metrics.control.pose.command_jump_max_nm) { $jumpNm = [double]$metrics.control.pose.command_jump_max_nm }
    $bodies = $null
    $bones = $null
    if ($metrics -and $metrics.hashes) { $bodies = $metrics.hashes.bodies; $bones = $metrics.hashes.bones }
    # AQ-1: the game thread's parts a frame (game_ms of the metrics; a part the run did not reach is absent and stays null).
    $game = $null
    if ($metrics -and $metrics.ok) { $game = $metrics.game_ms }
    $gameFigure = { param($part, $field) if ($game -and $game.$part -and $null -ne $game.$part.$field) { return [double]$game.$part.$field }; return $null }
    return [ordered]@{
        scenario = $job.Name; pass = [bool]($metrics -and $metrics.ok -and $metrics.pass); failed_checks = $failedChecks
        # (A known failure is one that ran and failed only the checks its file names, known_failure_checks: a run that gave no
        # result, or failed any other check, is a failure whatever its mark; decision 250.)
        known_failure = $(if ($metrics -and $metrics.ok -and @($failedChecks | Where-Object { $job.KnownChecks -notcontains $_ }).Count -eq 0) { $job.KnownFailure } else { $null })
        max_joint_stretch_cm = $stretch; physics_step_mean_ms = $stepMs; command_jump_max_nm = $jumpNm; timed_alone = ($Parallel -le 1)
        # What each limit of the whole set is owed by: a run that gave a result owes its step time, one whose body simulates
        # (the runner writes "energy" for it alone) its joint stretch as well; a picture scene owes no stretch.
        ran = [bool]($metrics -and $metrics.ok); simulated = [bool]($metrics -and $metrics.ok -and $metrics.energy); commanded = $commanded
        hash_bodies = $bodies; hash_bones = $bones
        body_tick_ms_mean = (& $gameFigure 'body_tick' 'mean'); body_tick_ms_max = (& $gameFigure 'body_tick' 'max')
        face_ms_mean = (& $gameFigure 'face' 'mean'); hands_ms_mean = (& $gameFigure 'hands' 'mean'); runner_sample_ms_mean = (& $gameFigure 'runner_sample' 'mean')
        verdict = (Format-ScenarioVerdict $job.Name $metrics $job.Out)
    }
}

$results = @()
foreach ($job in $jobs) {
    $result = Read-SuiteResult $job
    # Over a step limit while sharing the processor, and nothing else wrong: measured again, alone.
    $overOwnLimit = ($result.failed_checks.Count -gt 0) -and (@($result.failed_checks | Where-Object { $_ -ne 'max_physics_step_mean_ms' }).Count -eq 0)
    if ($Parallel -gt 1 -and $overOwnLimit) {
        $shared = $result.physics_step_mean_ms
        Invoke-ScenarioBatch -Jobs @($job) -Parallel 1 -Alone
        $result = Read-SuiteResult $job
        $result.timed_alone = $true
        $result.verdict += (" [physics step {0:N3} ms alone, {1:N3} ms while sharing the processor]" -f $result.physics_step_mean_ms, $shared)
    }
    if ($result.known_failure -and -not $result.pass) {
        Write-Output ("SCENARIO KNOWN FAILURE: {0} ({1}); {2}" -f $result.scenario, $result.known_failure, $result.verdict)
    } else {
        Write-Output $result.verdict
        if ($result.known_failure) { Write-Output ("KNOWN FAILURE PASSES: {0} is marked as failing on purpose ({1}); take the mark away" -f $result.scenario, $result.known_failure) }
    }
    $results += $result
}
$seconds = [math]::Round(((Get-Date) - $started).TotalSeconds, 1)

# The limits that hold for every scenario, whatever its own expectations say.
$limits = @()
foreach ($limit in @(
        @{ name = 'max_joint_stretch_cm'; field = 'max_joint_stretch_cm'; owed = 'simulated'; limit = $MaxJointStretchCm; unit = 'cm'; what = 'largest joint stretch of a simulated body' },
        @{ name = 'max_command_jump_nm'; field = 'command_jump_max_nm'; owed = 'commanded'; limit = $MaxCommandJumpNm; unit = 'N*m'; what = 'largest jump of a command (C25)' })) {
    $measured = @($results | Where-Object { $null -ne $_[$limit.field] } | Sort-Object { $_[$limit.field] } -Descending)
    # A run that owes the figure and has none (a field the runner no longer writes) breaks the limit: not measured is not within
    # it (decision 250). A set with no run that owes it (the picture scenes alone) has no such limit.
    $unmeasured = @($results | Where-Object { $_[$limit.owed] -and $null -eq $_[$limit.field] } | ForEach-Object { $_.scenario })
    if ($measured.Count -eq 0 -and $unmeasured.Count -eq 0) { continue }
    $worstValue = $null
    $worstScenario = '-'
    if ($measured.Count -gt 0) { $worstValue = [math]::Round($measured[0][$limit.field], 4); $worstScenario = $measured[0].scenario }
    $over = @($measured | Where-Object { $_[$limit.field] -gt $limit.limit } | ForEach-Object { $_.scenario })
    $limits += [ordered]@{
        name = $limit.name; pass = ($over.Count -eq 0 -and $unmeasured.Count -eq 0); limit = $limit.limit; worst = $worstValue
        worst_scenario = $worstScenario; measured_in = $measured.Count; over = $over; not_measured = $unmeasured; what = $limit.what; unit = $limit.unit
    }
}

# AQ-1: the game thread's worst scenario of each part, as figures and not limits, and the physics step's (AQ-29: its limit is the
# bench's); each timed by the clock.
$figures = @()
foreach ($figure in @(
        @{ field = 'physics_step_mean_ms'; what = 'longest mean physics step' },
        @{ field = 'body_tick_ms_mean'; what = "longest mean of the body's tick" },
        @{ field = 'body_tick_ms_max'; what = "longest frame of the body's tick" },
        @{ field = 'face_ms_mean'; what = "longest mean of the face's tick" },
        @{ field = 'hands_ms_mean'; what = 'longest mean of the hands' },
        @{ field = 'runner_sample_ms_mean'; what = "longest mean of the run's measurements" })) {
    $measured = @($results | Where-Object { $null -ne $_[$figure.field] } | Sort-Object { $_[$figure.field] } -Descending)
    if ($measured.Count -eq 0) { continue }
    $figures += [ordered]@{ name = $figure.field; worst = [math]::Round($measured[0][$figure.field], 4); worst_scenario = $measured[0].scenario; measured_in = $measured.Count; what = $figure.what; unit = 'ms' }
}

$failed = @($results | Where-Object { -not $_.pass -and -not $_.known_failure })
$knownFailed = @($results | Where-Object { -not $_.pass -and $_.known_failure })
$brokenLimits = @($limits | Where-Object { -not $_.pass })
$ok = ($failed.Count -eq 0) -and ($brokenLimits.Count -eq 0)
Write-JsonFile (Join-Path $resultDir 'suite.json') ([ordered]@{
    ok       = $ok
    total    = $results.Count
    passed   = $results.Count - $failed.Count - $knownFailed.Count
    known_failures = @($knownFailed | ForEach-Object { $_.scenario })
    # a tier's run says so: the scorecard and a baseline read the whole suite only (decision 262)
    tier     = $(if ($Tier) { $Tier } else { $null })
    parallel = $Parallel
    seconds  = $seconds
    limits   = $limits
    figures  = $figures
    results  = $results
})

$knownNote = ''
if ($knownFailed.Count -gt 0) { $knownNote = "; $($knownFailed.Count) known failure(s), failing on purpose: $(($knownFailed | ForEach-Object { $_.scenario }) -join ', ')" }
if ($ok) {
    Write-Output "SUITE OK: $($results.Count - $knownFailed.Count) of $($results.Count) scenario(s) passed in $seconds s, $Parallel at a time$knownNote"
} else {
    Write-Output "SUITE FAILED: $($failed.Count) of $($results.Count) scenario(s) did not pass, $($brokenLimits.Count) limit(s) of the whole set broken$knownNote"
    foreach ($entry in $failed) {
        Write-Output "  $($entry.scenario): $($entry.failed_checks -join ', ')"
    }
}
foreach ($limit in $limits) {
    $mark = 'ok  '
    if (-not $limit.pass) { $mark = 'FAIL' }
    $note = ''
    Write-Output ("  [{0}] {1}: {2} {3} in {4} (limit {5} {3}, {6} scenario(s) measured{7})" -f $mark, $limit.what, $limit.worst, $limit.unit, $limit.worst_scenario, $limit.limit, $limit.measured_in, $note)
    if ($limit.over.Count -gt 0) { Write-Output "         over the limit: $($limit.over -join ', ')" }
    if ($limit.not_measured.Count -gt 0) { Write-Output "         not measured in: $($limit.not_measured -join ', ')" }
}
foreach ($figure in $figures) {
    $note = ''
    if ($Parallel -gt 1) { $note = '; timed while sharing the processor' }
    Write-Output ("  [fig ] {0}: {1} ms in {2} ({3} scenario(s) measured; a figure, not a limit{4})" -f $figure.what, $figure.worst, $figure.worst_scenario, $figure.measured_in, $note)
}

$baselineScript = Join-Path $PSScriptRoot 'baseline.ps1'
if ($SaveBaseline) {
    & powershell -NoProfile -ExecutionPolicy Bypass -File $baselineScript -Save $SaveBaseline @(if ($Force) { '-Force' }) | ForEach-Object { Write-Output $_ }
}
if ($Baseline) {
    $moveArguments = @()
    if ($Moves) { $moveArguments = @('-Moves', $Moves) }
    & powershell -NoProfile -ExecutionPolicy Bypass -File $baselineScript -Compare $Baseline @moveArguments | ForEach-Object { Write-Output $_ }
}
if ($ok) { exit 0 }
exit 1
