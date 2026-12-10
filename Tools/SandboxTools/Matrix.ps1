# Part of the module Tools\SandboxTools (AQ-30); Tools\common.ps1 loads it.
#
# The tables of runs (AQ-33): the push matrix, the knockdowns, the sweep table, the compliance table and the pull table. Each tool
# is a spec of its axes (Get-MatrixCells) and its rules over them; they share how a table's folder is made, how a trial's scenario
# is written (Add-MatrixTrial), how the trials run (Invoke-MatrixTrials), the error for runs that left no result
# (Assert-MatrixComplete) and the form of the summary (Write-MatrixSummary).

function Get-MatrixCells {
    # Every combination of the axes, the first axis outermost, as the tools' nested loops gave them: an axis is
    # @{ name = 'body'; values = @(...) }, a cell an ordered table of one value by each axis's name.
    param([array]$Axes)
    $cells = @([ordered]@{})
    foreach ($axis in $Axes) {
        $next = @()
        foreach ($cell in $cells) {
            foreach ($value in @($axis.values)) {
                $copy = [ordered]@{}
                foreach ($key in $cell.Keys) { $copy[$key] = $cell[$key] }
                $copy[$axis.name] = $value
                $next += $copy
            }
        }
        $cells = $next
    }
    return $cells
}

function Initialize-MatrixFolder {
    # The table's folder made anew (a table's runs are always its own), with its scenarios' folder; returns the folder's full path.
    param([string]$Out)
    $Out = [System.IO.Path]::GetFullPath($Out)
    if (Test-Path $Out) { Remove-Item $Out -Recurse -Force }
    New-Item -ItemType Directory -Force (Join-Path $Out 'scenarios') | Out-Null
    return $Out
}

function Add-MatrixTrial {
    # A trial of the table: its scenario written to <Out>\scenarios\<name>.json; returns the trial, the tool's own fields then
    # name, file and dir (the run's folder, <Out>\runs\<name>).
    param([string]$Out, [System.Collections.Specialized.OrderedDictionary]$Scenario, [System.Collections.Specialized.OrderedDictionary]$Fields)
    $name = [string]$Scenario.name
    $file = Join-Path (Join-Path $Out 'scenarios') "$name.json"
    Write-JsonFile $file $Scenario
    $trial = [ordered]@{ name = $name }
    if ($Fields) { foreach ($key in $Fields.Keys) { $trial[$key] = $Fields[$key] } }
    $trial.file = $file
    $trial.dir = Join-Path $Out "runs\$name"
    return $trial
}

function Invoke-MatrixTrials {
    # Every trial through one batch (Invoke-ScenarioBatch), each with the same -Tune and -CVars; returns the seconds it took. Each
    # run's metrics are in <dir>\metrics.json: a tool reads them one at a time, as it judges them. What the batch prints (a
    # QUEUE WARNING) goes to the host, as it went to the tool's output before, so that the return is the seconds alone.
    param([array]$Trials, [string]$Tune, [string]$CVars, [int]$Parallel = 8)
    $started = Get-Date
    $jobs = @()
    foreach ($trial in $Trials) {
        $job = @{ File = $trial.file; Out = $trial.dir }
        if ($Tune) { $job.Tune = $Tune }
        if ($CVars) { $job.CVars = $CVars }
        $jobs += $job
    }
    foreach ($line in @(Invoke-ScenarioBatch -Jobs $jobs -Parallel $Parallel)) { Write-Host $line }
    return [Math]::Round(((Get-Date) - $started).TotalSeconds, 1)
}

function Assert-MatrixComplete {
    # Runs that left no result end the tool with "<TOOL> ERROR" and exit code 2: a table judged on part of its runs says nothing.
    param([string]$Tool, [array]$Missing, [int]$Total, [string]$What = 'run(s) produced no result')
    if (@($Missing).Count -gt 0) {
        Write-Output "$Tool ERROR: $(@($Missing).Count) of $Total $What, first: $(@($Missing)[0])"
        exit 2
    }
}

function Write-MatrixSummary {
    # The table's summary in one form: the tool, whether it passed, its runs, the seconds and the tuning first, then the tool's own
    # fields (its axes, its limits, its rule's counts), then a row a run; returns the file.
    param([string]$File, [string]$Tool, [bool]$Ok, [array]$Results, [double]$Seconds, [string]$Tune,
        [System.Collections.Specialized.OrderedDictionary]$Fields)
    $summary = [ordered]@{ tool = $Tool; ok = $Ok; runs = @($Results).Count; seconds = $Seconds; tune = $Tune }
    if ($Fields) { foreach ($key in $Fields.Keys) { $summary[$key] = $Fields[$key] } }
    $summary.results = @($Results)
    Write-JsonFile $File $summary
    return $File
}
