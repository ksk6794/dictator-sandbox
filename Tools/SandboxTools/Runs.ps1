# A run's results: verdict lines, hashes, CSV rows, a median, the errors of a log.
# Part of the module Tools\SandboxTools (AQ-30); Tools\common.ps1 loads it.

function Get-ShoveEvents {
    # Two fists side by side that go from 70 cm before the chest through where it was, along the way given by the angle
    # (0: +x, 90: +y), wait, and go back over it: the events of a scenario.
    param([double]$Radians, [double]$At = 3.0, [double]$Mps = 4.0, [double]$Cm = 320.0)
    $way = @([Math]::Cos($Radians), [Math]::Sin($Radians))
    $took = [Math]::Round($Cm / 100.0 / $Mps, 3)
    $events = @()
    foreach ($hand in @(@('hand_left', 12.0), @('hand_right', -12.0))) {
        $side = @((-$way[1] * $hand[1]), ($way[0] * $hand[1]))
        $place = { param([double]$along, [double]$height) return @([Math]::Round($way[0] * $along + $side[0], 3), [Math]::Round($way[1] * $along + $side[1], 3), $height) }
        $events += [ordered]@{ t = $At; type = 'effector'; effector = $hand[0]; path = @(
            [ordered]@{ t = 0.0; location_cm = (& $place -70 128) }, [ordered]@{ t = $took; location_cm = (& $place ($Cm - 70) 128) },
            [ordered]@{ t = ($took + 1.0); location_cm = (& $place ($Cm - 70) 158) }, [ordered]@{ t = ($took + 2.0); location_cm = (& $place -70 198) }) }
    }
    return $events
}

function Format-ScenarioVerdict {
    # The one-line verdict of a run from its metrics.json, as Tools\scenario.ps1 prints it.
    param([string]$Name, $Metrics, [string]$Out)
    if (-not $Metrics) { return "SCENARIO ERROR: $Name wrote no metrics.json. Log: $(Join-Path $Out 'run.log')" }
    if (-not $Metrics.ok) { return "SCENARIO ERROR: $Name could not run: $($Metrics.error)" }
    $verdict = 'FAIL'
    if ($Metrics.pass) { $verdict = 'PASS' }
    $mode = 'headless'
    if ($Metrics.rendered) { $mode = 'rendered' }
    return ("SCENARIO {0}: {1} ({2}, {3} frames, {4:N1} s simulated in {5:N1} s, hashes bodies={6} bones={7})" -f `
        $verdict, $Name, $mode, $Metrics.timing.frames, $Metrics.timing.sim_time_s, $Metrics.timing.wall_time_s, $Metrics.hashes.bodies, $Metrics.hashes.bones)
}

function Get-JsonPath {
    # A value of a parsed JSON object by a dotted path, "control.assist_load.force_share_mean"; $null if absent.
    param($Object, [string]$Path)
    $value = $Object
    foreach ($part in $Path.Split('.')) {
        if ($null -eq $value) { return $null }
        $property = $value.PSObject.Properties[$part]
        if (-not $property) { return $null }
        $value = $property.Value
    }
    return $value
}

function Get-RunHashes {
    # Both hashes of every run under a folder: every metrics.json found below it, by the path of its folder relative to
    # the one given ('.' for a metrics.json in the folder itself). A run that could not run has no hashes and keeps its
    # verdict, so that "no result" is never read as "the same". Returns an ordered table: path -> { bodies, bones, ok, pass }.
    param([string]$Folder)
    $root = [System.IO.Path]::GetFullPath($Folder).TrimEnd('\')
    $set = [ordered]@{}
    if (-not (Test-Path $root)) { return $set }
    $files = @(Get-ChildItem $root -Recurse -Filter 'metrics.json' -File -ErrorAction SilentlyContinue | Sort-Object FullName)
    foreach ($file in $files) {
        $relative = $file.DirectoryName.Substring($root.Length).TrimStart('\')
        if (-not $relative) { $relative = '.' }
        $run = $null
        try { $run = Read-JsonFile $file.FullName } catch { $run = $null }
        $entry = [ordered]@{ bodies = $null; bones = $null; ok = $false; pass = $false }
        if ($run) {
            $entry.ok = [bool]$run.ok
            $entry.pass = [bool]$run.pass
            if ($run.hashes) { $entry.bodies = [string]$run.hashes.bodies; $entry.bones = [string]$run.hashes.bones }
        }
        $set[$relative] = $entry
    }
    return $set
}

function Compare-RunHashes {
    # Two sets of Get-RunHashes, run by run by both hashes: the paths with the same hashes, those that differ (or whose
    # run gave no hashes in either), those of the first set the second lacks, and those only the second has.
    param($Before, $After)
    $same = @()
    $changed = @()
    $missing = @()
    $added = @()
    foreach ($key in @($Before.Keys)) {
        $was = $Before[$key]
        if (-not $After.Contains($key)) { $missing += $key; continue }
        $is = $After[$key]
        if ($was.bodies -and $was.bones -and $was.bodies -eq $is.bodies -and $was.bones -eq $is.bones) { $same += $key; continue }
        $changed += [ordered]@{ run = $key; before = "$($was.bodies) $($was.bones)"; after = "$($is.bodies) $($is.bones)"; pass_before = $was.pass; pass_after = $is.pass }
    }
    foreach ($key in @($After.Keys)) { if (-not $Before.Contains($key)) { $added += $key } }
    return [ordered]@{ same = $same; changed = $changed; missing = $missing; added = $added }
}

function ConvertTo-RunHashSet {
    # A set of Get-RunHashes read back from JSON (a PSCustomObject) as the ordered table Compare-RunHashes takes.
    param($Object)
    $set = [ordered]@{}
    if ($null -eq $Object) { return $set }
    foreach ($property in $Object.PSObject.Properties) {
        $value = $property.Value
        $set[$property.Name] = [ordered]@{ bodies = [string]$value.bodies; bones = [string]$value.bones; ok = [bool]$value.ok; pass = [bool]$value.pass }
    }
    return $set
}

function Read-CsvRows([string]$File) {
    # A run's CSV (hands.csv, series.csv) as rows of doubles by column name; $null without the file.
    if (-not (Test-Path $File)) { return $null }
    $inv = [System.Globalization.CultureInfo]::InvariantCulture
    $lines = [System.IO.File]::ReadAllLines($File)
    $names = $lines[0].Split(',')
    $rows = New-Object System.Collections.ArrayList
    for ($i = 1; $i -lt $lines.Length; $i++) {
        if (-not $lines[$i]) { continue }
        $cells = $lines[$i].Split(',')
        $row = @{}
        for ($c = 0; $c -lt $names.Length; $c++) { $row[$names[$c]] = [double]::Parse($cells[$c], $inv) }
        [void]$rows.Add($row)
    }
    return $rows
}

function Get-Median($Values) {
    # The middle value, or the mean of the two middle ones of an even count; $null for none (a $null among them is left out).
    $sorted = @($Values | Where-Object { $null -ne $_ } | ForEach-Object { [double]$_ } | Sort-Object)
    if ($sorted.Count -eq 0) { return $null }
    $middle = [int][Math]::Floor(($sorted.Count - 1) / 2)
    if ($sorted.Count % 2 -eq 1) { return $sorted[$middle] }
    return ($sorted[$middle] + $sorted[$middle + 1]) / 2.0
}

function Get-LogErrors {
    # Error lines from an engine log, for a short failure report.
    param([string]$LogFile, [int]$Max = 20)
    if (-not (Test-Path $LogFile)) { return @() }
    return @(Select-String -Path $LogFile -Pattern 'Error:|Fatal error|Assertion failed|Unhandled Exception' |
        Select-Object -First $Max | ForEach-Object { $_.Line.Trim() })
}
