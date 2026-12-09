# Keeps the results of a suite run as a baseline, or says how the latest suite run differs from one.
#   powershell -ExecutionPolicy Bypass -File Tools\baseline.ps1 -Save m3_part2_start
#   powershell -ExecutionPolicy Bypass -File Tools\baseline.ps1 -Compare m3_part2_start [-FailOnChange]
#   powershell -ExecutionPolicy Bypass -File Tools\baseline.ps1 -CompareMatrix m3_part2_start   (the latest push matrix against the baseline's)
#   powershell -ExecutionPolicy Bypass -File Tools\baseline.ps1 -Save rev543 -Commit   (also Baselines\rev543.json, to commit)
#   powershell -ExecutionPolicy Bypass -File Tools\baseline.ps1 -List
#   powershell -ExecutionPolicy Bypass -File Tools\baseline.ps1 -SaveRuns Saved\Matrix\push\runs -Name matrix_before
#   powershell -ExecutionPolicy Bypass -File Tools\baseline.ps1 -CompareRuns Saved\Matrix\push\runs -Name matrix_before [-FailOnChange]
# A baseline is a copy of Saved\Tools\suite.json, of the metrics.json of every scenario in it and, if there
# is one no older than the suite, of the push matrix's result, under Saved\Baselines\<name>. It is taken before a change and compared
# after it: a scenario the change should not touch must come out with the same two hashes.
#
# -Compare reads the latest suite run (Saved\Tools\suite.json and Saved\Scenarios) and prints, per scenario
# whose hashes differ, what else changed: verdict, states, drift, stretch, assist load and so on. Hashes are
# compared within one machine and build chain only; they are not committed (docs/testing.md, policy 3).
# Writes Saved\Tools\baseline-compare.json. Exit code: 0, or with -FailOnChange 1 if any scenario of the
# baseline differs or is missing; 2 if there is nothing to compare.
#
# -Commit (with -Save) also writes the baseline small, Baselines\<name>.json in the repository (AQ-28 of
# docs/architecture-audit.md): each scenario's verdict, both hashes and the figures -Compare prints, about 200 KB, for a revision a
# decision names; it is committed, so that the baseline of that revision is in git and not only on this disk. -Compare reads it when
# Saved\Baselines has no folder of that name. The hashes hold on this machine and its build chain only (docs/testing.md, policy 3).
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
        # Small: for each scenario its verdict, both hashes and the figures of $fields, by their paths in metrics.json.
        $scenarios = [ordered]@{}
        foreach ($result in $suite.results) {
            $metrics = Read-JsonFile (Join-Path $RepoRoot "Saved\Scenarios\$($result.scenario)\metrics.json")
            if (-not $metrics) { continue }
            $entry = [ordered]@{ 'hashes.bodies' = (Get-JsonPath $metrics 'hashes.bodies'); 'hashes.bones' = (Get-JsonPath $metrics 'hashes.bones') }
            # A figure the run has not (null) is left out: -Compare reads it as missing, as it reads a metrics.json without it.
            foreach ($field in $fields) { $value = Get-JsonPath $metrics $field.path; if ($null -ne $value) {
                # Kept to the digits -Compare prints it with, which is all it reads of it.
                if ($null -ne $field.digits -and -not ($value -is [bool]) -and -not ($value -is [string])) { $value = [Math]::Round([double]$value, $field.digits) }
                $entry[$field.path] = $value } }
            $scenarios[$result.scenario] = $entry
        }
        $headCommit = (& git -C $RepoRoot rev-parse HEAD 2>$null | Select-Object -First 1)
        New-Item -ItemType Directory -Force $compactRoot | Out-Null
        $compactFile = Join-Path $compactRoot "$Save.json"
        # One line a scenario, so that git shows a change of one as one line.
        $head = [ordered]@{ name = $Save; commit = [string]$headCommit; date = (Get-Date -Format 'yyyy-MM-dd HH:mm:ss'); suite = [ordered]@{ count = @($suite.results).Count; passed = $suite.passed } }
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

$source = Join-Path $baselineRoot $Compare
$before = Read-JsonFile (Join-Path $source 'suite.json')
$after = Read-JsonFile $suiteFile
# A baseline kept small in the repository (-Commit) when this disk has none of that name: its scenarios stand for the metrics.
$compact = $null
if (-not $before) {
    $compact = Read-JsonFile (Join-Path $compactRoot "$Compare.json")
    if ($compact) { $before = [pscustomobject]@{ results = @($compact.scenarios.PSObject.Properties | ForEach-Object { [pscustomobject]@{ scenario = $_.Name } }) } }
}
if (-not $before) { Write-Output "BASELINE ERROR: there is no baseline '$Compare' in $baselineRoot or $compactRoot"; exit 2 }
function Get-BeforeValue($Old, [string]$Path) {
    # A figure of the baseline's run: from its metrics.json, or from the small baseline's entry, where the path is the key.
    if ($compact) { if ($null -eq $Old) { return $null }; $property = $Old.PSObject.Properties[$Path]; if ($property) { return $property.Value }; return $null }
    return (Get-JsonPath $Old $Path)
}
if (-not $after) { Write-Output "BASELINE ERROR: no suite run to compare ($suiteFile); run Tools\suite.ps1 first"; exit 2 }

function Format-Field($value, $digits) {
    if ($null -eq $value) { return '-' }
    if ($value -is [bool] -or $value -is [string]) { return "$value" }
    if ($null -ne $digits) { return ([math]::Round([double]$value, $digits)).ToString([System.Globalization.CultureInfo]::InvariantCulture) }
    return "$value"
}

$beforeByName = @{}
foreach ($result in $before.results) { $beforeByName[$result.scenario] = $result }
$afterNames = @($after.results | ForEach-Object { $_.scenario })

$same = @()
$changed = @()
$added = @()
foreach ($result in $after.results) {
    $name = $result.scenario
    if (-not $beforeByName.ContainsKey($name)) { $added += $name; continue }
    if ($compact) { $old = $compact.scenarios.$name } else { $old = Read-JsonFile (Join-Path $source "scenarios\$name\metrics.json") }
    $new = Read-JsonFile (Join-Path $RepoRoot "Saved\Scenarios\$name\metrics.json")
    $oldHashes = "$(Get-BeforeValue $old 'hashes.bodies') $(Get-BeforeValue $old 'hashes.bones')"
    $newHashes = "$(Get-JsonPath $new 'hashes.bodies') $(Get-JsonPath $new 'hashes.bones')"
    # (Both runs with hashes: two runs that gave none are not "the same".)
    if ($old -and $new -and $oldHashes.Trim() -ne '' -and $oldHashes -eq $newHashes) { $same += $name; continue }
    $differences = @()
    foreach ($field in $fields) {
        $was = Format-Field (Get-BeforeValue $old $field.path) $field.digits
        $is = Format-Field (Get-JsonPath $new $field.path) $field.digits
        if ($was -ne $is) { $differences += [ordered]@{ field = $field.name; before = $was; after = $is } }
    }
    $changed += [ordered]@{ scenario = $name; hashes_before = $oldHashes; hashes_after = $newHashes; differences = $differences }
}
$missing = @($beforeByName.Keys | Where-Object { $afterNames -notcontains $_ } | Sort-Object)

Write-JsonFile (Join-Path $ToolsOut 'baseline-compare.json') ([ordered]@{
    baseline = $Compare; same = $same; changed = $changed; added = $added; missing = $missing
})

Write-Output ("BASELINE {0}: {1} scenario(s) with the same hashes, {2} changed, {3} new, {4} no longer run" -f $Compare, $same.Count, $changed.Count, $added.Count, $missing.Count)
if ($compact) { Write-Output "  from the small baseline in the repository (Baselines\$Compare.json, of commit $(([string]$compact.commit).Substring(0, [Math]::Min(7, ([string]$compact.commit).Length))), $($compact.date))" }
foreach ($entry in $changed) {
    Write-Output "  changed: $($entry.scenario)  (bodies and bones $($entry.hashes_before) -> $($entry.hashes_after))"
    foreach ($difference in $entry.differences) {
        Write-Output ("      {0}: {1} -> {2}" -f $difference.field, $difference.before, $difference.after)
    }
    if ($entry.differences.Count -eq 0) { Write-Output '      none of the listed figures moved at the printed precision' }
}
if ($added.Count -gt 0) { Write-Output "  new: $($added -join ', ')" }
if ($missing.Count -gt 0) { Write-Output "  no longer run: $($missing -join ', ')" }

if ($FailOnChange -and ($changed.Count -gt 0 -or $missing.Count -gt 0)) { exit 1 }
exit 0
