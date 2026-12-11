# The game thread's parts as Unreal Insights sees them (AQ-1 of docs/architecture-audit.md; it replaces SP-7 of
# docs/fast-checks.md): the scenarios run one after another in one engine process with the CPU trace on, each in a region of
# its own ("Scenario_<name>"), and Unreal Insights, without a window, writes each region's timer statistics; the script
# prints the project's scopes (Sandbox_*) a scenario, and each run's own figures of the game thread ("game_ms" of its
# metrics), which every later saving of the architecture plan is held to (docs/testing.md).
#   powershell -ExecutionPolicy Bypass -File Tools\profile.ps1
#   ... -Name "a,b"      the scenarios (default stand_npc, hit_chest_200_falls and vr_room_perf, AQ-1's acceptance)
#   ... -Headless        without a renderer: no face (a headless run rigs it only when its scenario poses it) and no hand
#                        meshes drawn. By default each run renders offscreen, as a session draws it
#   ... -Label <name>    the folder under Saved\Tools\profile (default "last")
#   ... -Top 12          the scopes of each scenario printed, the longest first by their time a frame
#   ... -TimeoutSec 900  the time limit of the engine process and of Unreal Insights' reading, each (default 900)
#
# It times on an idle machine: it refuses while another engine process runs (the pool is stopped first). The trace is the
# process's, `Saved\Tools\profile\<label>\trace.utrace`, and opens in Unreal Insights (UnrealInsights.exe -OpenTraceFile=...).
# Verdict line first: PROFILE OK, PROFILE FAIL (a run failed or gave no result, no region or no scope of the project in the
# trace, or a part a run's metrics timed is missing from its region) or PROFILE ERROR. Writes
# Saved\Tools\profile\<label>\profile.json. Exit code 0 OK, 1 FAIL, 2 ERROR.
param(
    [string]$Name = 'stand_npc,hit_chest_200_falls,vr_room_perf',
    [switch]$Headless,
    [string]$Label = 'last',
    [int]$Top = 12,
    [int]$TimeoutSec = 900
)
. "$PSScriptRoot\common.ps1"

if ($Label -notmatch '^[A-Za-z0-9_\-\.]+$') { Write-Output "PROFILE ERROR: -Label takes letters, digits, '_', '-' and '.', not '$Label'"; exit 2 }
$names = @($Name.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ })
if ($names.Count -eq 0) { Write-Output 'PROFILE ERROR: -Name names no scenario'; exit 2 }
foreach ($scenario in $names) {
    if (-not (Test-Path (Join-Path $RepoRoot "Scenarios\$scenario.json"))) { Write-Output "PROFILE ERROR: no scenario '$scenario' under Scenarios"; exit 2 }
    $fps = (Read-JsonFile (Join-Path $RepoRoot "Scenarios\$scenario.json")).fixed_fps
    if ($fps -and [int]$fps -ne 90) { Write-Output "PROFILE ERROR: '$scenario' runs at $fps frames a second; one process runs at 90"; exit 2 }
}
$insights = Join-Path (Split-Path (Get-EditorCmd)) 'UnrealInsights.exe'
if (-not (Test-Path $insights)) { Write-Output "PROFILE ERROR: no UnrealInsights.exe beside $(Get-EditorCmd)"; exit 2 }

# Alone on the machine: another engine process's work would be timed with ours.
$poolWhy = Stop-Pool
if ($poolWhy) { Write-Output "PROFILE ERROR: the pool did not stop: $poolWhy"; exit 2 }
$others = @(Get-EngineProcesses)
if ($others.Count -gt 0) { Write-Output "PROFILE ERROR: another engine process runs ($(($others | ForEach-Object { $_.Id }) -join ', ')): its work would be timed with this one's"; exit 2 }

$out = Join-Path $RepoRoot "Saved\Tools\profile\$Label"
if (Test-Path $out) { Remove-Item $out -Recurse -Force }
New-Item -ItemType Directory -Force $out | Out-Null
$trace = Join-Path $out 'trace.utrace'
$jobs = @($names | ForEach-Object { @{ File = (Join-Path $RepoRoot "Scenarios\$_.json"); Out = (Join-Path $out "runs\$_") } })
$queue = New-ScenarioQueue -Jobs $jobs
$arguments = Get-QueueArguments -Queue $queue
if ($Headless) { $arguments += ' -nullrhi' } else { $arguments += ' -RenderOffscreen -windowed -ResX=1280 -ResY=720' }
$arguments += " -trace=cpu,frame,region -tracefile=`"$trace`""
$run = Invoke-Editor -ArgumentString $arguments -LogFile (Join-Path $out 'process.log') -TimeoutSec $TimeoutSec -FastStart
Remove-Item $queue -Recurse -Force -ErrorAction SilentlyContinue
if ($run.TimedOut) { Write-Output "PROFILE ERROR: the engine process ran past $TimeoutSec s; log $(Join-Path $out 'process.log')"; exit 2 }
if (-not (Test-Path $trace)) { Write-Output "PROFILE ERROR: the process wrote no trace (exit code $($run.ExitCode)); log $(Join-Path $out 'process.log')"; exit 2 }

# Unreal Insights reads the trace without a window and writes one table a region (Epic's ExportTimerStatisticsFromUtrace.cs).
$tables = Join-Path $out 'timers'
New-Item -ItemType Directory -Force $tables | Out-Null
$pattern = Join-Path $tables '{region}.csv'
# (The command is one quoted argument of Insights' command line: the file's path inside it takes no quotes of its own.)
if ($pattern.Contains(' ')) { Write-Output "PROFILE ERROR: the tables' path has a space, which Insights' command cannot take: $pattern"; exit 2 }
$command = "TimingInsights.ExportTimerStatistics $pattern -region=Scenario_* -threads=GameThread -sortby=totalinclusivetime -sortorder=descending"
$insightsArgs = "-OpenTraceFile=`"$trace`" -unattended -autoquit -noui -nullrhi -abslog=`"$(Join-Path $out 'insights.log')`" -ExecOnAnalysisCompleteCmd=`"$command`""
$read = Invoke-Process -FilePath $insights -ArgumentString $insightsArgs -TimeoutSec $TimeoutSec
if ($read.TimedOut) { Write-Output "PROFILE ERROR: Unreal Insights ran past $TimeoutSec s; log $(Join-Path $out 'insights.log')"; exit 2 }

# The project's scopes, as the source names them: what a trace may hold.
$sourceScopes = @(Get-ChildItem (Join-Path $RepoRoot 'Source') -Recurse -Include '*.cpp', '*.h' | Select-String -Pattern 'SANDBOX_(?:TIMED_)?SCOPE\((\w+)' -AllMatches |
    ForEach-Object { $_.Matches } | ForEach-Object { "Sandbox_$($_.Groups[1].Value)" } | Where-Object { $_ -ne 'Sandbox_Name' } | Sort-Object -Unique)
# Which scope each timed slot of the runner's metrics is (SANDBOX_TIMED_SCOPE in the source).
$slotScopes = [ordered]@{
    body_tick = 'Sandbox_BodyTick'; body_hit = 'Sandbox_OnBodyHit'; body_enter_state = 'Sandbox_EnterState'; body_push_tuning = 'Sandbox_PushTuningToControls'
    face = 'Sandbox_FaceTick'; hands = 'Sandbox_HandsUpdate'; hand_wrap = 'Sandbox_HandWrap'; runner_sample = 'Sandbox_RunnerSample'
}

function Get-Column($row, [string[]]$Options) {
    foreach ($option in $Options) { if ($row.PSObject.Properties[$option]) { return $row.$option } }
    return $null
}

$problems = @()
$seen = @{}
$results = @()
foreach ($scenario in $names) {
    $metrics = Read-JsonFile (Join-Path $out "runs\$scenario\metrics.json")
    if (-not $metrics -or -not $metrics.ok) { $problems += "$scenario gave no result"; continue }
    if (-not $metrics.pass) { $problems += "$scenario failed its checks" }
    $csv = Join-Path $tables "Scenario_$scenario.csv"
    $rows = @()
    if (Test-Path $csv) { $rows = @(Import-Csv $csv) } else { $problems += "the trace has no region of $scenario" }
    $frames = [double]$metrics.game_ms.frames
    $scopes = @()
    foreach ($row in $rows) {
        $timer = [string](Get-Column $row @('Name', 'TimerName', 'Timer'))
        if (-not $timer.StartsWith('Sandbox_')) { continue }
        $seen[$timer] = $true
        $count = [double](Get-Column $row @('Count'))
        $inclusive = [double](Get-Column $row @('Incl', 'TotalInclusiveTime', 'Inclusive'))
        $largest = [double](Get-Column $row @('I.Max', 'MaxInclusiveTime'))
        # Insights' times are seconds; a frame's share is the scope's whole time over the run's frames.
        $scopes += [ordered]@{ scope = $timer; calls = $count; ms_a_frame = $(if ($frames -gt 0) { 1000.0 * $inclusive / $frames } else { $null }); max_ms = 1000.0 * $largest }
    }
    if ($rows.Count -gt 0 -and $scopes.Count -eq 0) { $problems += "the region of $scenario holds no scope of the project" }
    foreach ($slot in $slotScopes.Keys) {
        $part = $metrics.game_ms.$slot
        if ($part -and [double]$part.calls -gt 0 -and $rows.Count -gt 0 -and -not ($scopes | Where-Object { $_.scope -eq $slotScopes[$slot] })) {
            $problems += "$scenario timed $slot, and its region has no $($slotScopes[$slot])"
        }
    }
    $results += [ordered]@{ scenario = $scenario; pass = [bool]$metrics.pass; hashes = $metrics.hashes; game_ms = $metrics.game_ms; scopes = @($scopes | Sort-Object { $_.ms_a_frame } -Descending) }
}
if ($seen.Count -eq 0) { $problems += 'the trace holds no scope of the project' }
$unseen = @($sourceScopes | Where-Object { -not $seen.ContainsKey($_) })

Write-JsonFile (Join-Path $out 'profile.json') ([ordered]@{
    ok = ($problems.Count -eq 0); label = $Label; rendered = (-not $Headless); trace = $trace; problems = $problems
    scopes_in_source = $sourceScopes.Count; scopes_seen = $seen.Count; scopes_not_reached = $unseen; results = $results
})
if ($problems.Count -eq 0) {
    Write-Output ("PROFILE OK: {0} scenario(s), {1} of the source's {2} scopes in the trace ({3}); trace {4}" -f $names.Count, $seen.Count, $sourceScopes.Count, $(if ($Headless) { 'headless' } else { 'rendered' }), $trace)
} else {
    Write-Output "PROFILE FAIL: $($problems -join '; ')"
}
foreach ($result in $results) {
    $game = $result.game_ms
    Write-Output ("{0}: {1} frames, hashes bodies={2} bones={3}" -f $result.scenario, $game.frames, $result.hashes.bodies, $result.hashes.bones)
    foreach ($slot in @('body_tick', 'body_hit', 'body_enter_state', 'body_push_tuning', 'body_controls', 'face', 'hands', 'hand_wrap', 'runner_sample', 'natural_pressure')) {
        $part = $game.$slot
        if ($part) { Write-Output ("  {0,-17} mean {1,7:N3} ms, p99 {2,7:N3} ms, max {3,8:N3} ms at {4:N2} s" -f $slot, [double]$part.mean, [double]$part.p99, [double]$part.max, [double]$part.max_t) }
    }
    foreach ($scope in @($result.scopes | Select-Object -First $Top)) {
        Write-Output ("    {0,-36} {1,7:N3} ms a frame, {2,7} calls, longest {3,8:N3} ms" -f $scope.scope, $scope.ms_a_frame, $scope.calls, $scope.max_ms)
    }
}
if ($unseen.Count -gt 0) { Write-Output "  not on these runs' game thread (not reached, or another thread's): $($unseen -join ', ')" }
if ($problems.Count -eq 0) { exit 0 }
exit 1
