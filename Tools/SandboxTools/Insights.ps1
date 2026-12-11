# Unreal Insights for a tool's run: the trace's channels on the engine's command line, and the timers of some threads written out
# per region by Insights without a window (Epic's TimingInsights.ExportTimerStatistics). Tools\profile.ps1 reads the game thread
# with its own call; -Insights of Tools\frame-budget.ps1, Tools\scenario.ps1 and Tools\play.ps1 takes these.
# Part of the module Tools\SandboxTools; Tools\common.ps1 loads it.

function Get-InsightsArguments {
    # The engine's arguments that write a trace of the CPU's scopes of every thread, the GPU's passes, the frames, the bookmarks and
    # the regions (a scenario is one, Scenario_<name>) into $Trace. -statnamedevents names the engine's own stats as scopes too.
    param([string]$Trace)
    return " -trace=cpu,gpu,frame,bookmark,region -statnamedevents -tracefile=`"$Trace`""
}

function Export-InsightsTimers {
    # Writes the timers of $Threads in each region matching $Region into $OutDir\<region>.csv (one table a region; with no regions in
    # the trace, nothing); -Region '' the whole trace into $OutDir\all.csv. Returns nothing or why it could not. Insights' times are seconds.
    param([string]$Trace, [string]$OutDir, [string]$Threads = 'GameThread,RenderThread,RHIThread', [string]$Region = 'Scenario_*', [int]$TimeoutSec = 900)
    $insights = Join-Path (Split-Path (Get-EditorCmd)) 'UnrealInsights.exe'
    if (-not (Test-Path $insights)) { return "no UnrealInsights.exe beside $(Get-EditorCmd)" }
    if (-not (Test-Path $Trace)) { return "no trace at $Trace" }
    New-Item -ItemType Directory -Force $OutDir | Out-Null
    $pattern = Join-Path $OutDir '{region}.csv'
    if (-not $Region) { $pattern = Join-Path $OutDir 'all.csv' }
    # (The command is one quoted argument of Insights' command line: the file's path inside it takes no quotes of its own.)
    if ($pattern.Contains(' ')) { return "the tables' path has a space, which Insights' command cannot take: $pattern" }
    $command = "TimingInsights.ExportTimerStatistics $pattern -threads=$Threads -sortby=totalinclusivetime -sortorder=descending"
    if ($Region) { $command += " -region=$Region" }
    $log = Join-Path $OutDir 'insights.log'
    $insightsArgs = "-OpenTraceFile=`"$Trace`" -unattended -autoquit -noui -nullrhi -abslog=`"$log`" -ExecOnAnalysisCompleteCmd=`"$command`""
    $read = Invoke-Process -FilePath $insights -ArgumentString $insightsArgs -TimeoutSec $TimeoutSec
    if ($read.TimedOut) { return "Unreal Insights ran past $TimeoutSec s; log $log" }
    return $null
}

function Read-InsightsTop {
    # The longest timers of one exported table: @{ Name; Calls; MsAFrame; MaxMs } of the first $Top by inclusive time, over $Frames.
    # Exclusive times are given too, as a pass's own work (a scope that only waits has a long inclusive and a short exclusive time).
    param([string]$Csv, [double]$Frames, [int]$Top = 15)
    if (-not (Test-Path $Csv) -or $Frames -le 0) { return @() }
    $rows = @(Import-Csv $Csv)
    $pick = {
        param($row, [string[]]$Options)
        foreach ($option in $Options) { if ($row.PSObject.Properties[$option]) { return $row.$option } }
        return $null
    }
    $all = @()
    foreach ($row in $rows) {
        $all += [pscustomobject]@{
            Name = [string](& $pick $row @('Name', 'TimerName', 'Timer'))
            Calls = [double](& $pick $row @('Count'))
            MsAFrame = 1000.0 * [double](& $pick $row @('Incl', 'TotalInclusiveTime', 'Inclusive')) / $Frames
            OwnMsAFrame = 1000.0 * [double](& $pick $row @('Excl', 'TotalExclusiveTime', 'Exclusive')) / $Frames
            MaxMs = 1000.0 * [double](& $pick $row @('I.Max', 'MaxInclusiveTime'))
        }
    }
    return @($all | Sort-Object MsAFrame -Descending | Select-Object -First $Top)
}
