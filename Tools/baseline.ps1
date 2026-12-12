# Keeps the results of a suite run as a baseline, or says how the latest suite run differs from one.
#   powershell -ExecutionPolicy Bypass -File Tools\baseline.ps1 -Save m3_part2_start
#   powershell -ExecutionPolicy Bypass -File Tools\baseline.ps1 -Compare m3_part2_start [-FailOnChange]
#   powershell -ExecutionPolicy Bypass -File Tools\baseline.ps1 -CompareMatrix m3_part2_start   (the latest push matrix against the baseline's)
#   powershell -ExecutionPolicy Bypass -File Tools\baseline.ps1 -Save rev543 -Commit   (also Baselines\rev543.json, to commit)
#   powershell -ExecutionPolicy Bypass -File Tools\baseline.ps1 -Pack rev587   (Baselines\rev587.json from the kept Saved\Baselines\rev587)
#   powershell -ExecutionPolicy Bypass -File Tools\baseline.ps1 -List
#   powershell -ExecutionPolicy Bypass -File Tools\baseline.ps1 -SaveRuns Saved\Matrix\push\runs -Name matrix_before
#   powershell -ExecutionPolicy Bypass -File Tools\baseline.ps1 -CompareRuns Saved\Matrix\push\runs -Name matrix_before [-FailOnChange]
#   ... -Force   with -Save or -SaveRuns: write over a baseline or kept runs of that name (refused without it; decision 251)
# A baseline is a copy of Saved\Tools\suite.json, of the metrics.json of every scenario in it and, if there
# is one no older than the suite, of the push matrix's result, under Saved\Baselines\<name>. It is taken before a change and compared
# after it: a scenario the change should not touch must come out with the same two hashes.
#
# -Compare reads the latest suite run (Saved\Tools\suite.json and Saved\Scenarios), or with -With <name> another kept baseline,
# and prints first every scenario whose outcome changed beyond its tolerance (AQ-29: the verdict, a fall, the end state, the steps,
# the get-up's time, the energy gained, the pelvis's end drift; Tools\outcome_tolerances.json), then, per scenario whose hashes
# differ, what else changed: verdict, states, drift, stretch, assist load and so on. -Moves "a*,b" names the scenarios the change
# is to move, and what moved outside them is marked NOT EXPECTED. Hashes are compared within one machine and build chain only.
# Writes Saved\Tools\baseline-compare.json. Exit code: 0, or with -FailOnChange 1 if any scenario of the baseline differs or is
# missing, with -FailOnOutcome 1 if an outcome changed outside -Moves; 2 if there is nothing to compare.
#
# -Commit (with -Save) also writes the baseline small, Baselines\<name>.json in the repository (AQ-28 of
# docs/architecture-audit.md): each scenario's verdict, both hashes and the figures -Compare prints, about 300 KB, for a revision a
# decision names; it is committed, so that the baseline of that revision is in git and not only on this disk. -Compare reads it when
# Saved\Baselines has no folder of that name. -Pack <name> writes the same small file from a baseline already kept in
# Saved\Baselines\<name> (its suite.json and metrics), for a revision kept before it was committed; its "commit" is then empty. The hashes hold on this machine and its build chain only (docs/testing.md, policy 3).
#
# -SaveRuns <folder> -Name <name> keeps both hashes of every run under any tool's run folder (every metrics.json below
# it: the push matrix's Saved\Matrix\push\runs, a stand's runs, the three seeds' Saved\Matrix\getup_seeds\<label>, a
# sweep's runs) in Saved\RunHashes\<name>.json; -CompareRuns <folder> -Name <name> names every run whose hashes differ
# from those kept, that is missing, or that is new. The runs are matched by their folder's path below the folder given,
# so a stand of three seeds is compared trial by trial and seed by seed. Writes Saved\Tools\baseline-runs-compare.json.
param(
    [string]$Save,
    [string]$Compare,
    [string]$CompareMatrix,
    [string]$SaveRuns,
    [string]$CompareRuns,
    [string]$Name,
    [switch]$List,
    [switch]$FailOnChange,
    # With -Save: the baseline small in Baselines\<name>.json as well, to be committed (AQ-28).
    [switch]$Commit,
    # The small Baselines\<name>.json from a baseline already kept in Saved\Baselines\<name> (AQ-28).
    [string]$Pack,
    # With -Compare: a kept baseline as the later side instead of the latest suite run (AQ-29: two revisions held against each other).
    [string]$With,
    # With -Compare: the scenarios the change is to move (names, * a wildcard): an outcome or hashes moved elsewhere is marked.
    [string]$Moves,
    # With -Compare: exit 1 if an outcome changed beyond its tolerance outside -Moves (every one, without -Moves).
    [switch]$FailOnOutcome,
    # A name in use is not written over without it (decision 251: the task's "audit_before" wrote over the 28 November audit's).
    [switch]$Force
)
. "$PSScriptRoot\common.ps1"

$baselineRoot = Join-Path $RepoRoot 'Saved\Baselines'
$compactRoot = Join-Path $RepoRoot 'Baselines'
$runHashRoot = Join-Path $RepoRoot 'Saved\RunHashes'
$suiteFile = Join-Path $ToolsOut 'suite.json'
$matrixFile = Join-Path $RepoRoot 'Saved\Matrix\push\matrix.json'

if ($List) {
    if (Test-Path $baselineRoot) {
        Get-ChildItem $baselineRoot -Directory | Sort-Object LastWriteTime | ForEach-Object {
            Write-Output ("{0}  ({1:yyyy-MM-dd HH:mm})" -f $_.Name, $_.LastWriteTime)
        }
    }
    if (Test-Path $runHashRoot) {
        Get-ChildItem $runHashRoot -Filter '*.json' -File | Sort-Object LastWriteTime | ForEach-Object {
            Write-Output ("runs: {0}  ({1:yyyy-MM-dd HH:mm})" -f $_.BaseName, $_.LastWriteTime)
        }
    }
    exit 0
}

if ($SaveRuns -or $CompareRuns) {
    if (-not $Name -or $Name -notmatch '^[A-Za-z0-9_\-\.]+$') { Write-Output 'BASELINE ERROR: -SaveRuns and -CompareRuns take -Name <name> (letters, digits, _ - .)'; exit 2 }
    $folder = $SaveRuns
    if ($CompareRuns) { $folder = $CompareRuns }
    $folder = [System.IO.Path]::GetFullPath($folder)
    $now = Get-RunHashes $folder
    $keptFile = Join-Path $runHashRoot "$Name.json"
    if ($SaveRuns) {
        if ((Test-Path $keptFile) -and -not $Force) { Write-Output "BASELINE ERROR: runs are already kept as '$Name' ($keptFile); another name, or -Force to write over them"; exit 2 }
        if ($now.Count -eq 0) { Write-Output "BASELINE ERROR: no run (metrics.json) under $folder"; exit 2 }
        $withoutHashes = @($now.Keys | Where-Object { -not $now[$_].bodies })
        Write-JsonFile $keptFile ([ordered]@{ name = $Name; folder = $folder; saved = (Get-Date -Format 'yyyy-MM-dd HH:mm:ss'); runs = $now })
        Write-Output ("BASELINE RUNS SAVED: {0}, {1} run(s) of {2}, {3} without hashes" -f $Name, $now.Count, $folder, $withoutHashes.Count)
        foreach ($key in $withoutHashes) { Write-Output "  without hashes: $key" }
        exit 0
    }
    $kept = Read-JsonFile $keptFile
    if (-not $kept) { Write-Output "BASELINE ERROR: no runs kept as '$Name' ($keptFile); -SaveRuns <folder> -Name $Name first"; exit 2 }
    if ($now.Count -eq 0) { Write-Output "BASELINE ERROR: no run (metrics.json) under $folder"; exit 2 }
    $result = Compare-RunHashes (ConvertTo-RunHashSet $kept.runs) $now
    Write-JsonFile (Join-Path $ToolsOut 'baseline-runs-compare.json') ([ordered]@{ name = $Name; kept_from = $kept.folder; folder = $folder
        same = $result.same.Count; changed = $result.changed; missing = $result.missing; added = $result.added })
    Write-Output ("BASELINE RUNS {0}: {1} run(s) with the same hashes, {2} changed, {3} missing, {4} new ({5} against {6})" -f `
        $Name, $result.same.Count, $result.changed.Count, $result.missing.Count, $result.added.Count, $folder, $kept.folder)
    foreach ($entry in $result.changed) { Write-Output "  changed: $($entry.run)  (bodies and bones $($entry.before) -> $($entry.after); pass $($entry.pass_before) -> $($entry.pass_after))" }
    if ($result.missing.Count -gt 0) { Write-Output "  missing: $($result.missing -join ', ')" }
    if ($result.added.Count -gt 0) { Write-Output "  new: $($result.added -join ', ')" }
    if ($FailOnChange -and ($result.changed.Count -gt 0 -or $result.missing.Count -gt 0)) { exit 1 }
    exit 0
}

# What is shown for a scenario whose hashes changed: a name, where it is in metrics.json, digits to print.
$fields = @(
    @{ name = 'pass'; path = 'pass' },
    @{ name = 'states'; path = 'control.state_sequence' },
    @{ name = 'fell'; path = 'metrics.fell' },
    @{ name = 'pelvis drift cm'; path = 'metrics.max_pelvis_drift_cm'; digits = 2 },
    @{ name = 'joint stretch cm'; path = 'metrics.max_joint_stretch_cm'; digits = 3 },
    @{ name = 'fastest joint rad/s'; path = 'metrics.max_joint_speed_rads'; digits = 1 },
    @{ name = 'limit violation deg'; path = 'metrics.max_joint_limit_violation_deg'; digits = 1 },
    @{ name = 'settled angular rad/s'; path = 'metrics.max_settled_angular_speed_rads'; digits = 3 },
    @{ name = 'assist force share'; path = 'control.assist_load.force_share_mean'; digits = 4 },
    @{ name = 'capture margin min cm'; path = 'control.balance.capture_margin_min_cm'; digits = 1 },
    @{ name = 'rest after fall s'; path = 'control.fall.rest_after_s'; digits = 2 },
    @{ name = 'energy gain J'; path = 'energy.max_gain_j'; digits = 1 },
    @{ name = 'penetration cm'; path = 'penetration.max_world_cm'; digits = 2 },
    @{ name = 'hand impulse N*s'; path = 'effectors.contact_impulse_ns'; digits = 2 }
)

function Format-Field($value, $digits) {
    if ($null -eq $value) { return '-' }
    if ($value -is [bool] -or $value -is [string]) { return "$value" }
    if ($null -ne $digits) { return ([math]::Round([double]$value, $digits)).ToString([System.Globalization.CultureInfo]::InvariantCulture) }
    return "$value"
}

function Get-Outcomes($Metrics) {
    # What a run came to (AQ-29), each a key of Tools\outcome_tolerances.json: its verdict, whether it fell, the state it ended in,
    # the steps of a body upright (a foot that left the floor and stood again elsewhere), the way it fell (none if it did not), the time from a get-up's start to standing
    # (none if no get-up began, -1 if one began and never stood), the largest gain of energy, and how far the pelvis ended from its start.
    $getup = $null
    $states = @(Get-JsonPath $Metrics 'control.states')
    $began = $null
    foreach ($state in $states) {
        if (-not $state) { continue }
        if ($null -eq $began -and $state.state -eq 'get_up') { $began = [double]$state.t; $getup = -1 }
        elseif ($null -ne $began -and $state.state -eq 'standing') { $getup = [Math]::Round([double]$state.t - $began, 3); break }
    }
    $drift = Get-JsonPath $Metrics 'metrics.final_pelvis_drift_cm'
    $energy = Get-JsonPath $Metrics 'energy.max_gain_j'
    return [ordered]@{
        pass = (Get-JsonPath $Metrics 'pass'); fell = (Get-JsonPath $Metrics 'metrics.fell'); end_state = (Get-JsonPath $Metrics 'control.end_state')
        steps = (Get-JsonPath $Metrics 'control.step_count'); getup_s = $getup
        fall_direction_deg = $(if ((Get-JsonPath $Metrics 'metrics.fell') -and $null -ne (Get-JsonPath $Metrics 'control.fall.direction_deg')) { [Math]::Round([double](Get-JsonPath $Metrics 'control.fall.direction_deg'), 1) } else { $null })
        energy_gain_j = $(if ($null -ne $energy) { [Math]::Round([double]$energy, 2) } else { $null })
        pelvis_end_drift_cm = $(if ($null -ne $drift) { [Math]::Round([double]$drift, 2) } else { $null })
    }
}

function Write-CompactBaseline([string]$CompactName, $SuiteRun, [string]$MetricsRoot, [string]$FromCommit) {
    # Small: for each scenario its verdict, both hashes and the figures of $fields, by their paths in metrics.json.
    $scenarios = [ordered]@{}
    foreach ($result in $SuiteRun.results) {
        $metrics = Read-JsonFile (Join-Path $MetricsRoot "$($result.scenario)\metrics.json")
        if (-not $metrics) { continue }
        $entry = [ordered]@{ 'hashes.bodies' = (Get-JsonPath $metrics 'hashes.bodies'); 'hashes.bones' = (Get-JsonPath $metrics 'hashes.bones') }
        # A figure the run has not (null) is left out: -Compare reads it as missing, as it reads a metrics.json without it.
        foreach ($field in $fields) { $value = Get-JsonPath $metrics $field.path; if ($null -ne $value) {
            # Kept to the digits -Compare prints it with, which is all it reads of it.
            if ($null -ne $field.digits -and -not ($value -is [bool]) -and -not ($value -is [string])) { $value = [Math]::Round([double]$value, $field.digits) }
            $entry[$field.path] = $value } }
        $entry['outcomes'] = (Get-Outcomes $metrics)
        $scenarios[$result.scenario] = $entry
    }
    New-Item -ItemType Directory -Force $compactRoot | Out-Null
    $compactFile = Join-Path $compactRoot "$CompactName.json"
    # One line a scenario, so that git shows a change of one as one line.
    $head = [ordered]@{ name = $CompactName; commit = $FromCommit; date = (Get-Date -Format 'yyyy-MM-dd HH:mm:ss'); suite = [ordered]@{ count = @($SuiteRun.results).Count; passed = $SuiteRun.passed } }
    $text = New-Object System.Text.StringBuilder
    [void]$text.Append('{').Append([Environment]::NewLine)
    foreach ($key in $head.Keys) { [void]$text.Append(('"{0}": {1},' -f $key, (ConvertTo-Json $head[$key] -Compress -Depth 5))).Append([Environment]::NewLine) }
    [void]$text.Append('"scenarios": {').Append([Environment]::NewLine)
    $names = @($scenarios.Keys)
    for ($i = 0; $i -lt $names.Count; $i++) {
        $comma = if ($i -lt $names.Count - 1) { ',' } else { '' }
        [void]$text.Append(('"{0}": {1}{2}' -f $names[$i], (ConvertTo-Json $scenarios[$names[$i]] -Compress -Depth 5), $comma)).Append([Environment]::NewLine)
    }
    [void]$text.Append('}').Append([Environment]::NewLine).Append('}').Append([Environment]::NewLine)
    [System.IO.File]::WriteAllText($compactFile, $text.ToString(), (New-Object System.Text.UTF8Encoding($false)))
    return $compactFile
}

if ($Pack) {
    $kept = Join-Path $baselineRoot $Pack
    $keptSuite = Read-JsonFile (Join-Path $kept 'suite.json')
    if (-not $keptSuite) { Write-Output "BASELINE ERROR: no baseline '$Pack' kept in $baselineRoot"; exit 2 }
    $file = Write-CompactBaseline $Pack $keptSuite (Join-Path $kept 'scenarios') ''
    Write-Output "BASELINE PACKED: $Pack, $(@($keptSuite.results).Count) scenario(s), small in $file, to commit"
    exit 0
}

if ($Save) {
    $suite = Read-JsonFile $suiteFile
    if (-not $suite) { Write-Output "BASELINE ERROR: no suite run to keep ($suiteFile); run Tools\suite.ps1 first"; exit 2 }
    if ($suite.tier) { Write-Output "BASELINE ERROR: the latest suite run is the tier '$($suite.tier)', not the whole suite; run Tools\suite.ps1 first"; exit 2 }
    $destination = Join-Path $baselineRoot $Save
    if ((Test-Path $destination) -and -not $Force) { Write-Output "BASELINE ERROR: a baseline '$Save' is already kept ($destination); another name, or -Force to write over it"; exit 2 }
    if (Test-Path $destination) { Remove-Item $destination -Recurse -Force }
    New-Item -ItemType Directory -Force $destination | Out-Null
    Copy-Item $suiteFile (Join-Path $destination 'suite.json')
    $kept = 0
    foreach ($result in $suite.results) {
        $metrics = Join-Path $RepoRoot "Saved\Scenarios\$($result.scenario)\metrics.json"
        if (Test-Path $metrics) {
            New-Item -ItemType Directory -Force (Join-Path $destination "scenarios\$($result.scenario)") | Out-Null
            Copy-Item $metrics (Join-Path $destination "scenarios\$($result.scenario)\metrics.json")
            $kept++
        }
    }
    # The push matrix beside the suite, if it is of the same body: one older than the suite it is kept with was run before
    # the change the suite has (twice a baseline held the matrix of the body before; 29 November 2026).
    if (Test-Path $matrixFile) {
        if ((Get-Item $matrixFile).LastWriteTime -lt (Get-Item $suiteFile).LastWriteTime) {
            Write-Output "BASELINE WARNING: the push matrix ($matrixFile) is older than the suite and is not kept; run Tools\push-matrix.ps1 and save again for -CompareMatrix"
        } else {
            Copy-Item $matrixFile (Join-Path $destination 'push-matrix.json')
        }
    }
    $compactNote = ''
    if ($Commit) {
        $headCommit = (& git -C $RepoRoot rev-parse HEAD 2>$null | Select-Object -First 1)
        $compactFile = Write-CompactBaseline $Save $suite (Join-Path $RepoRoot 'Saved\Scenarios') ([string]$headCommit)
        $compactNote = "; small in $compactFile, to commit"
    }
    Write-Output "BASELINE SAVED: $Save, $kept scenario(s), in $destination$compactNote"
    exit 0
}

if ($CompareMatrix) {
    # The latest push matrix against the baseline's, run by run: the outcome (a baseline from before the
    # outcome classes has only "fell"), the steps and the state sequence.
    $oldMatrix = Read-JsonFile (Join-Path (Join-Path $baselineRoot $CompareMatrix) 'push-matrix.json')
    $newMatrix = Read-JsonFile $matrixFile
    if (-not $oldMatrix) { Write-Output "BASELINE ERROR: baseline '$CompareMatrix' has no push matrix"; exit 2 }
    if (-not $newMatrix) { Write-Output "BASELINE ERROR: no push matrix to compare ($matrixFile); run Tools\push-matrix.ps1 first"; exit 2 }
    function Get-Outcome($run) {
        if ($null -ne $run.outcome) { return $run.outcome }
        if ($run.fell) { return 'fell' }
        return 'stood'
    }
    $oldByName = @{}
    foreach ($run in $oldMatrix.results) { $oldByName[$run.name] = $run }
    $sameRuns = 0
    $changedRuns = @()
    $newRuns = 0
    foreach ($run in $newMatrix.results) {
        $old = $oldByName[$run.name]
        if (-not $old) { $newRuns++; continue }
        $was = "$(Get-Outcome $old) [$($old.state_sequence)]"
        $is = "$(Get-Outcome $run) [$($run.state_sequence)]"
        if ($was -eq $is) { $sameRuns++ } else { $changedRuns += [ordered]@{ name = $run.name; before = $was; after = $is } }
    }
    Write-JsonFile (Join-Path $ToolsOut 'baseline-matrix-compare.json') ([ordered]@{ baseline = $CompareMatrix; same = $sameRuns; changed = $changedRuns; new = $newRuns })
    Write-Output ("BASELINE MATRIX {0}: {1} run(s) end the same way, {2} differently, {3} new" -f $CompareMatrix, $sameRuns, $changedRuns.Count, $newRuns)
    foreach ($entry in $changedRuns) { Write-Output "  $($entry.name): $($entry.before) -> $($entry.after)" }
    exit 0
}

if (-not $Compare) {
    Write-Output 'BASELINE ERROR: give -Save <name>, -Compare <name>, -CompareMatrix <name>, -SaveRuns <folder> -Name <name>, -CompareRuns <folder> -Name <name> or -List'
    exit 2
}

$tolerances = @((Read-JsonFile (Join-Path $PSScriptRoot 'outcome_tolerances.json')).outcomes)
if ($tolerances.Count -eq 0) { Write-Output "BASELINE ERROR: no outcomes in $(Join-Path $PSScriptRoot 'outcome_tolerances.json')"; exit 2 }

function Get-Side([string]$Of) {
    # One side of a comparison as { label, names, entries: name -> { bodies, bones, outcomes, values: path -> value } }: the latest
    # suite run when $Of is empty, else the baseline of that name in Saved\Baselines, else the small one in Baselines.
    $entries = [ordered]@{}
    $label = $Of
    if (-not $Of) {
        $suite = Read-JsonFile $suiteFile
        if (-not $suite) { return $null }
        $label = 'the latest suite run'
        foreach ($result in $suite.results) {
            $metrics = Read-JsonFile (Join-Path $RepoRoot "Saved\Scenarios\$($result.scenario)\metrics.json")
            $entries[$result.scenario] = (ConvertTo-SideEntry $metrics)
        }
        return @{ label = $label; entries = $entries; small = $false }
    }
    $folder = Join-Path $baselineRoot $Of
    $suite = Read-JsonFile (Join-Path $folder 'suite.json')
    if ($suite) {
        foreach ($result in $suite.results) {
            $metrics = Read-JsonFile (Join-Path $folder "scenarios\$($result.scenario)\metrics.json")
            $entries[$result.scenario] = (ConvertTo-SideEntry $metrics)
        }
        return @{ label = $Of; entries = $entries; small = $false }
    }
    $small = Read-JsonFile (Join-Path $compactRoot "$Of.json")
    if (-not $small) { return $null }
    foreach ($property in $small.scenarios.PSObject.Properties) {
        $kept = $property.Value
        $values = @{}
        foreach ($field in $fields) { $p = $kept.PSObject.Properties[$field.path]; if ($p) { $values[$field.path] = $p.Value } }
        $outcomes = $null
        if ($kept.outcomes) { $outcomes = @{}; foreach ($p in $kept.outcomes.PSObject.Properties) { $outcomes[$p.Name] = $p.Value } }
        $entries[$property.Name] = @{ bodies = $kept.'hashes.bodies'; bones = $kept.'hashes.bones'; outcomes = $outcomes; values = $values }
    }
    $commitText = [string]$small.commit
    return @{ label = "$Of (small, in Baselines, of commit $($commitText.Substring(0, [Math]::Min(7, $commitText.Length))))"; entries = $entries; small = $true }
}

function ConvertTo-SideEntry($Metrics) {
    if (-not $Metrics) { return $null }
    $values = @{}
    foreach ($field in $fields) { $values[$field.path] = (Get-JsonPath $Metrics $field.path) }
    return @{ bodies = (Get-JsonPath $Metrics 'hashes.bodies'); bones = (Get-JsonPath $Metrics 'hashes.bones'); outcomes = (Get-Outcomes $Metrics); values = $values }
}

function Test-OutcomeMoved($Rule, $Was, $Is) {
    # Whether two values of one outcome are further apart than its tolerance (outcome_tolerances.json).
    if ($null -eq $Was -and $null -eq $Is) { return $false }
    if ($null -eq $Was -or $null -eq $Is) { return $true }
    switch ($Rule.kind) {
        'same' { return ("$Was" -ne "$Is") }
        'count' {
            $a = [double]$Was; $b = [double]$Is
            if (($a -eq 0) -ne ($b -eq 0)) { return $true }
            return ([Math]::Abs($a - $b) -gt [double]$Rule.tolerance)
        }
        'angle' {
            # Two directions, degrees, apart by more than the tolerance the short way round.
            $apart = [Math]::Abs((([double]$Is - [double]$Was) % 360 + 540) % 360 - 180)
            return ($apart -gt [double]$Rule.tolerance)
        }
        'number' {
            $a = [double]$Was; $b = [double]$Is
            $allowed = [Math]::Max([double]$Rule.abs, [double]$Rule.rel * [Math]::Max([Math]::Abs($a), [Math]::Abs($b)))
            return ([Math]::Abs($a - $b) -gt $allowed)
        }
    }
    return ("$Was" -ne "$Is")
}

function Format-Outcome($Value) {
    if ($null -eq $Value) { return 'none' }
    if ($Value -is [double] -or $Value -is [single] -or $Value -is [decimal]) { return ([Math]::Round([double]$Value, 2)).ToString([System.Globalization.CultureInfo]::InvariantCulture) }
    return "$Value"
}

$beforeSide = Get-Side $Compare
if (-not $beforeSide) { Write-Output "BASELINE ERROR: there is no baseline '$Compare' in $baselineRoot or $compactRoot"; exit 2 }
$afterSide = Get-Side $With
if (-not $afterSide) {
    if ($With) { Write-Output "BASELINE ERROR: there is no baseline '$With' in $baselineRoot or $compactRoot"; exit 2 }
    Write-Output "BASELINE ERROR: no suite run to compare ($suiteFile); run Tools\suite.ps1 first"; exit 2
}
$movePatterns = @($Moves -split ',' | ForEach-Object { $_.Trim() } | Where-Object { $_ })
function Test-Expected([string]$Scenario) { foreach ($pattern in $movePatterns) { if ($Scenario -like $pattern) { return $true } }; return $false }

$same = @()
$changed = @()
$added = @()
$outcomeChanges = @()
$noOutcomes = 0
foreach ($name in $afterSide.entries.Keys) {
    if (-not $beforeSide.entries.Contains($name)) { $added += $name; continue }
    $old = $beforeSide.entries[$name]
    $new = $afterSide.entries[$name]
    # Outcomes first, whatever the hashes say.
    if ($old -and $new -and $old.outcomes -and $new.outcomes) {
        $moved = @()
        foreach ($rule in $tolerances) {
            $was = $old.outcomes[$rule.key]; $is = $new.outcomes[$rule.key]
            if (Test-OutcomeMoved $rule $was $is) { $moved += [ordered]@{ outcome = $rule.name; before = (Format-Outcome $was); after = (Format-Outcome $is) } }
        }
        if ($moved.Count -gt 0) { $outcomeChanges += [ordered]@{ scenario = $name; expected = (Test-Expected $name); changes = $moved } }
    } elseif ($old -and $new) { $noOutcomes++ }
    $oldHashes = "$($old.bodies) $($old.bones)"
    $newHashes = "$($new.bodies) $($new.bones)"
    # (Both runs with hashes: two runs that gave none are not "the same".)
    if ($old -and $new -and $oldHashes.Trim() -ne '' -and $oldHashes -eq $newHashes) { $same += $name; continue }
    $differences = @()
    foreach ($field in $fields) {
        $was = Format-Field $(if ($old) { $old.values[$field.path] }) $field.digits
        $is = Format-Field $(if ($new) { $new.values[$field.path] }) $field.digits
        if ($was -ne $is) { $differences += [ordered]@{ field = $field.name; before = $was; after = $is } }
    }
    $changed += [ordered]@{ scenario = $name; hashes_before = $oldHashes; hashes_after = $newHashes; expected = (Test-Expected $name); differences = $differences }
}
$missing = @($beforeSide.entries.Keys | Where-Object { -not $afterSide.entries.Contains($_) } | Sort-Object)
$unexpectedOutcomes = @($outcomeChanges | Where-Object { -not $_.expected })
$unexpectedHashes = @($changed | Where-Object { -not $_.expected })

Write-JsonFile (Join-Path $ToolsOut 'baseline-compare.json') ([ordered]@{
    baseline = $Compare; with = $afterSide.label; moves = $movePatterns; outcome_changes = $outcomeChanges
    same = $same; changed = $changed; added = $added; missing = $missing
})

$expectNote = ''
if ($movePatterns.Count -gt 0) { $expectNote = (", {0} of them outside -Moves" -f $unexpectedOutcomes.Count) }
Write-Output ("BASELINE {0}: {1} scenario(s) with an outcome changed beyond its tolerance{2}; {3} with other hashes, {4} the same, {5} new, {6} no longer run" -f `
    $Compare, $outcomeChanges.Count, $expectNote, $changed.Count, $same.Count, $added.Count, $missing.Count)
Write-Output "  $($beforeSide.label) -> $($afterSide.label); tolerances: Tools\outcome_tolerances.json"
if ($noOutcomes -gt 0) { Write-Output "  $noOutcomes scenario(s) without outcomes on one side (a small baseline written before AQ-29): their hashes only" }
foreach ($entry in $outcomeChanges) {
    $mark = 'outcome'
    if ($movePatterns.Count -gt 0) { if ($entry.expected) { $mark = 'outcome, expected' } else { $mark = 'OUTCOME, NOT EXPECTED' } }
    $text = @($entry.changes | ForEach-Object { "$($_.outcome) $($_.before) -> $($_.after)" }) -join '; '
    Write-Output "  [$mark] $($entry.scenario): $text"
}
if ($changed.Count -gt 0) {
    $hashOnly = @($changed | Where-Object { $name = $_.scenario; @($outcomeChanges | Where-Object { $_.scenario -eq $name }).Count -eq 0 })
    $hashNote = ''
    if ($movePatterns.Count -gt 0) { $hashNote = " ($($unexpectedHashes.Count) of all $($changed.Count) outside -Moves)" }
    Write-Output "  hashes: $($changed.Count) scenario(s) moved$hashNote, $($hashOnly.Count) of them within every outcome's tolerance"
}
foreach ($entry in $changed) {
    $mark = ''
    if ($movePatterns.Count -gt 0 -and -not $entry.expected) { $mark = ' NOT EXPECTED' }
    Write-Output "  changed:$mark $($entry.scenario)  (bodies and bones $($entry.hashes_before) -> $($entry.hashes_after))"
    foreach ($difference in $entry.differences) {
        Write-Output ("      {0}: {1} -> {2}" -f $difference.field, $difference.before, $difference.after)
    }
    if ($entry.differences.Count -eq 0) { Write-Output '      none of the listed figures moved at the printed precision' }
}
if ($added.Count -gt 0) { Write-Output "  new: $($added -join ', ')" }
if ($missing.Count -gt 0) { Write-Output "  no longer run: $($missing -join ', ')" }

if ($FailOnChange -and ($changed.Count -gt 0 -or $missing.Count -gt 0)) { exit 1 }
if ($FailOnOutcome -and $unexpectedOutcomes.Count -gt 0) { exit 1 }
exit 0
