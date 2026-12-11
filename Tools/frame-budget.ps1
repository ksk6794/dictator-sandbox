# The headset's frame against its budget, on the desktop (docs/headset-performance.md, D1): the engine's made-up stereo
# device draws both eyes at the headset's target into one offscreen window, with the console variables a run in the
# headset starts with (Config\HeadsetCVars.txt), and the GPU's time a frame and the memory the process takes on the
# card are held to the limits of Tools\frame_budget.json. To be run after a change to the character, the room or the
# renderer: the hair's 4.6 ms came in unseen between M1 and December.
#   powershell -ExecutionPolicy Bypass -File Tools\frame-budget.ps1
#   ... -Label <name>               the run's folder under Saved\Tools\frame_budget (default "last")
#   ... -CVars "a=1,b=2"            console variables on top of the headset's list, to try a step
#   ... -NoHeadsetList              without Config\HeadsetCVars.txt: the desktop's values
#   ... -Views "far,near"           some of the spec's views
#   ... -Shot                       keeps a picture of each view (final.png)
#   ... -Spec <file.json>           another spec
#   ... -NoLimits                   measures and judges nothing
#   ... -Cooked                     in the cooked Development game (Tools\stage.ps1) instead of the editor's binary
#   ... -Insights                   also a trace of Unreal Insights (<out>\trace.utrace) and each view's render thread, RHI thread
#                                   and game thread by their longest scopes (<out>\timers\<region>.csv): what the times are made of
#
# A view is a scenario of the spec, with a camera of its own if the spec gives one; every view runs in one engine process,
# so that the values hold from the process's start (a variable switched between the jobs of one process leaves the
# renderer in another state). What the stand cannot see: SteamVR's compositor, the lenses' hidden area, reprojection;
# the headset's own figure is `Tools\scenario.ps1 -Name vr_room_perf -VR`.
#
# Prints the verdict line (`FRAME BUDGET OK`, `FRAME BUDGET FAIL: ...`), then a row a view (the GPU, the render thread, and the
# game thread beside them with the body's, the face's and the hands' parts of it, AQ-1, judged by no limit); writes
# Saved\Tools\frame_budget\<label>\result.json. Exit code 1 over a limit, 2 when a view gave no result. Another engine
# process that works at the same time makes the figures larger: the verdict says how many there were.
# -TimeoutSec <s>: the engine process's time limit (default 300).
param(
    [string]$Label = 'last',
    [string]$CVars,
    [switch]$NoHeadsetList,
    [string]$Views,
    [switch]$Shot,
    [string]$Spec,
    [switch]$NoLimits,
    [switch]$Cooked,
    [switch]$Insights,
    [int]$TimeoutSec = 300
)
. "$PSScriptRoot\common.ps1"

if (-not $Spec) { $Spec = Join-Path $PSScriptRoot 'frame_budget.json' }
$budget = Read-JsonFile $Spec
$out = Join-Path $RepoRoot "Saved\Tools\frame_budget\$Label"
if (Test-Path $out) { Remove-Item $out -Recurse -Force }
New-Item -ItemType Directory -Force $out | Out-Null

$viewList = @($budget.views)
if ($Views) {
    $asked = @($Views.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ })
    $unknown = @($asked | Where-Object { $name = $_; -not ($viewList | Where-Object { $_.name -eq $name }) })
    if ($unknown.Count -gt 0) { Write-Output "FRAME BUDGET ERROR: the spec has no view '$($unknown -join "', '")'"; exit 2 }
    $viewList = @($viewList | Where-Object { $asked -contains $_.name })
}

# The values of the run: the headset's list first, the call's own after it, as a run in the headset has them.
$list = ''
if (-not $NoHeadsetList) { $list = Get-HeadsetCVars }
if ($CVars) { if ($list) { $list = "$list,$CVars" } else { $list = $CVars } }

$jobs = @()
foreach ($view in $viewList) {
    $scenario = Read-JsonFile (Join-Path $RepoRoot "Scenarios\$($view.scenario).json")
    $scenario.PSObject.Properties.Remove('expect')
    $scenario.name = "frame_budget_$($view.name)"
    $scenario.duration_s = [double]$budget.seconds
    if ($view.camera) { $scenario | Add-Member -Force camera $view.camera }
    $file = Join-Path $out "$($view.name).json"
    [System.IO.File]::WriteAllText($file, ($scenario | ConvertTo-Json -Depth 20), (New-Object System.Text.UTF8Encoding($false)))
    $job = @{ File = $file; Out = (Join-Path $out $view.name) }
    if ($Shot) { $job.Shot = Join-Path $job.Out 'final.png' }
    $jobs += $job
}

# The card's memory: what the whole card holds, read twice a second while the process lives, less what it held before.
$smi = Get-Command nvidia-smi -ErrorAction SilentlyContinue
$before = $null
$sampler = $null
if ($smi) {
    $before = [int](& nvidia-smi --query-gpu=memory.used --format=csv,noheader,nounits | Select-Object -First 1)
    $sampler = Start-Job {
        $peak = 0
        while ($true) {
            $used = [int](& nvidia-smi --query-gpu=memory.used --format=csv,noheader,nounits | Select-Object -First 1)
            if ($used -gt $peak) { $peak = $used; Set-Content -Path $using:out\card_peak.txt -Value $peak }
            Start-Sleep -Milliseconds 500
        }
    }
}
$others = @(Get-EngineProcesses).Count

$game = ''
if ($Cooked) {
    $cookedGame = Get-CookedGameForRun
    if (-not $cookedGame.Exe) { Write-Output "FRAME BUDGET ERROR: $($cookedGame.Why)"; exit 2 }
    $game = $cookedGame.Exe
}

$queue = New-ScenarioQueue -Jobs $jobs
$arguments = Get-QueueArguments -Queue $queue -Fps 90
# -ForceRes: a -ResX wider than the desktop is dropped without a word otherwise, and the run draws a small window.
$arguments += " -RenderOffscreen -windowed -ForceRes -ResX=$([int]$budget.width) -ResY=$([int]$budget.height) -emulatestereo"
if ($list) { $arguments += " -dpcvars=`"$list`"" }
$trace = Join-Path $out 'trace.utrace'
if ($Insights) { $arguments += (Get-InsightsArguments -Trace $trace) }
$log = Join-Path $out 'process.log'
$run = Invoke-Editor -ArgumentString $arguments -LogFile $log -TimeoutSec $TimeoutSec -FastStart -Game $game
Remove-Item $queue -Recurse -Force -ErrorAction SilentlyContinue
# Another engine process that came while this one ran counts as well (this one has ended by now).
$others = [math]::Max($others, @(Get-EngineProcesses).Count)

# The threads' scopes of each view (-Insights), from the trace by Unreal Insights without a window.
$insightsWhy = $null
if ($Insights) { $insightsWhy = Export-InsightsTimers -Trace $trace -OutDir (Join-Path $out 'timers') -Region 'Scenario_frame_budget_*' }

$memoryGB = $null
if ($sampler) {
    Stop-Job $sampler; Remove-Job $sampler -Force
    $peakFile = Join-Path $out 'card_peak.txt'
    if (Test-Path $peakFile) { $memoryGB = [math]::Round(([int](Get-Content $peakFile | Select-Object -First 1) - $before) / 1024.0, 2) }
}

$rows = @()
$over = @()
$missing = @()
foreach ($view in $viewList) {
    $metricsFile = Join-Path $out "$($view.name)\metrics.json"
    if (-not (Test-Path $metricsFile)) { $missing += $view.name; continue }
    $metrics = Read-JsonFile $metricsFile
    if (-not $metrics.performance) { $missing += $view.name; continue }
    $ms = [math]::Round([double]$metrics.performance.gpu_ms.mean, 2)
    $row = [ordered]@{
        view = $view.name; scenario = $view.scenario; gpu_ms = $ms; gpu_p99_ms = [math]::Round([double]$metrics.performance.gpu_ms.p99, 2)
        render_thread_ms = [math]::Round([double]$metrics.performance.render_thread_ms.mean, 2); limit_ms = $view.limit_ms
        # The game thread beside the GPU (AQ-1): the engine's whole and the project's parts of it (game_ms), null where a view has none.
        game_thread_ms = [math]::Round([double]$metrics.performance.game_thread_ms.mean, 2)
        body_tick_ms = $(if ($metrics.game_ms.body_tick) { [math]::Round([double]$metrics.game_ms.body_tick.mean, 3) } else { $null })
        face_ms = $(if ($metrics.game_ms.face) { [math]::Round([double]$metrics.game_ms.face.mean, 3) } else { $null })
        hands_ms = $(if ($metrics.game_ms.hands) { [math]::Round([double]$metrics.game_ms.hands.mean, 3) } else { $null })
    }
    $rows += [pscustomobject]$row
    if (-not $NoLimits -and $null -ne $view.limit_ms -and $ms -gt [double]$view.limit_ms) { $over += ("{0} {1:N2} ms over {2:N2}" -f $view.name, $ms, [double]$view.limit_ms) }
}
# The memory is the whole card's: with another engine process about, it is another process's too, and is not judged.
if (-not $NoLimits -and $others -eq 0 -and $null -ne $memoryGB -and $null -ne $budget.memory_limit_gb -and $memoryGB -gt [double]$budget.memory_limit_gb) {
    $over += ("the card's memory {0:N2} GB over {1:N2}" -f $memoryGB, [double]$budget.memory_limit_gb)
}

# A name the engine does not know is accepted in silence; the project's own variables are made after the command line is read.
$unknownNames = @()
if ($list -and (Test-Path $log)) {
    foreach ($assignment in $list.Split(',')) {
        $variable = $assignment.Split('=')[0].Trim()
        if (-not $variable -or $variable.StartsWith('sandbox.')) { continue }
        if (Select-String -Path $log -SimpleMatch "CVar [[${variable}:" | Where-Object { $_.Line -match 'dummy variable created' }) { $unknownNames += $variable }
    }
}

$result = [ordered]@{
    label = $Label; binary = $(if ($Cooked) { 'cooked Development game' } else { 'editor' }); cvars = $list; width = [int]$budget.width; height = [int]$budget.height
    views = $rows; memory_gb = $memoryGB; memory_limit_gb = $budget.memory_limit_gb
    other_engine_processes = $others; over = $over; missing = $missing; unknown_cvars = $unknownNames
}
Write-JsonFile (Join-Path $out 'result.json') $result

$figures = @($rows | ForEach-Object { "{0} {1:N2} ms" -f $_.view, $_.gpu_ms }) -join ', '
if ($null -ne $memoryGB -and $others -eq 0) { $figures += (", the card's memory {0:N2} GB" -f $memoryGB) }
$beside = ''
if ($others -gt 0) { $beside = " (measured beside $others other engine process(es): the times may be larger than alone, the card's memory is not judged)" }
$more = @()
foreach ($row in $rows) {
    $limit = 'no limit'
    if ($null -ne $row.limit_ms) { $limit = "limit {0:N2}" -f [double]$row.limit_ms }
    $parts = @()
    foreach ($part in @(@('body', $row.body_tick_ms), @('face', $row.face_ms), @('hands', $row.hands_ms))) {
        if ($null -ne $part[1]) { $parts += ('{0} {1:N3}' -f $part[0], $part[1]) }
    }
    $ours = ''
    if ($parts.Count -gt 0) { $ours = " (of it $($parts -join ', '))" }
    $more += ("  {0,-8} gpu {1,6:N2} ms (p99 {2:N2}), render thread {3:N2} ms, game thread {4:N2} ms{5}, {6}; {7}" -f $row.view, $row.gpu_ms, $row.gpu_p99_ms, $row.render_thread_ms, $row.game_thread_ms, $ours, $limit, $row.scenario)
}
if ($Insights) {
    if ($insightsWhy) { $more += "  Insights: $insightsWhy" }
    foreach ($row in $rows) {
        $metrics = Read-JsonFile (Join-Path $out "$($row.view)\metrics.json")
        $csv = Join-Path $out "timers\Scenario_frame_budget_$($row.view).csv"
        $more += "  $($row.view): the longest scopes (ms a frame inclusive / own; render, RHI and game thread together), $csv"
        foreach ($scope in @(Read-InsightsTop -Csv $csv -Frames ([double]$metrics.game_ms.frames) -Top 12)) {
            $more += ("    {0,-60} {1,7:N3} / {2,7:N3}, longest {3,7:N3} ms" -f $scope.Name, $scope.MsAFrame, $scope.OwnMsAFrame, $scope.MaxMs)
        }
    }
}
$more += "  values: $list"
$more += "  binary: $(if ($Cooked) { "the cooked Development game ($game)" } else { 'the editor' })"
foreach ($name in $unknownNames) { $more += "  WARNING: the engine knows no console variable '$name'; nothing was set by that name" }
$more += "  result: $(Join-Path $out 'result.json')"

if ($missing.Count -gt 0) {
    Write-Output "FRAME BUDGET ERROR: no result for $($missing -join ', ') (exit code $($run.ExitCode)). Log: $log"
    $more | ForEach-Object { Write-Output $_ }
    exit 2
}
if ($NoLimits) { Write-Output "FRAME BUDGET MEASURED: $figures$beside" }
elseif ($over.Count -gt 0) { Write-Output "FRAME BUDGET FAIL: $($over -join '; ')$beside" }
else { Write-Output "FRAME BUDGET OK: $figures$beside" }
$more | ForEach-Object { Write-Output $_ }
if (-not $NoLimits -and $over.Count -gt 0) { exit 1 }
exit 0
