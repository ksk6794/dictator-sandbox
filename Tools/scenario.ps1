# Runs one scenario and reports its metrics.
#   powershell -ExecutionPolicy Bypass -File Tools\scenario.ps1 -Name drop_passive
#   ... -File <path>     run a scenario file from anywhere instead of Scenarios\<Name>.json (generated scenarios)
#   ... -Rendered        render offscreen with the GPU instead of running without a renderer
#   ... -Shot            also save <Out>\final.png (implies -Rendered)
#   ... -ShotAt "3.05,3.2"  with -Shot: also a picture at these simulated times, <Out>\shot_3.050.png and so on
#   ... -Overlay all     debug overlays in the pictures: all, or layers by name, "com,support,capture,joints,
#                        assist,contacts,state,hands". Rendered runs only; a run without a renderer ignores it
#   ... -VR              run in the headset through OpenXR (headset on, runtime running); frames are paced by
#                        the headset, so the run takes its simulated duration in real time
#   ... -Insights        also a trace of Unreal Insights (<Out>\trace.utrace: every thread's scopes, the GPU's passes,
#                        the frames) and the run's longest scopes of the render, RHI and game threads; never in a pool
#   ... -Cooked          in the cooked Development game (Tools\stage.ps1) instead of the editor's binary; never in a pool
#   ... -CVars "a=1,b=2" console variables for this run only (applied at start-up as device-profile overrides)
#   ... -Tune "muscles.legs.stiffness_nm_per_rad=400,solver.position_iterations=32"
#                        tuning values for this run only, on top of the files in Config\Tuning (active control);
#                        the values used are written to metrics.json under control.tuning
#   ... -TuningDir <dir> read the tuning files from this directory instead of Config\Tuning
#   ... -Out <dir>       output directory (default Saved\Scenarios\<name>)
#   ... -Trace           also write <Out>\trace.json, the body's and the bones' transforms at the checkpoints (up to
#                        46 MB a run; only Tools\compare-runs.ps1, getup-stand.ps1 and surface-friction.ps1 read it)
#   ... -TimeoutSec <s>  the engine process's time limit (default 900)
#   ... -Quiet           only the verdict line: no line a check and no metrics path (Tools\pose-prior.ps1)
# Prints a one-line verdict plus the checks and writes <Out>\metrics.json, with -Trace <Out>\trace.json, and, for a
# simulated body, <Out>\series.csv (energy, balance and penetration of every frame); the run's log lines go to
# <Out>\run.log, the engine process's whole log to <Out>\process.log (only for a run that does not go to a pool).
# Exit code: 0 pass, 1 a check failed, 2 the scenario could not run.
param(
    [string]$Name,
    [string]$File,
    [switch]$Rendered,
    [switch]$VR,
    [switch]$Cooked,
    [switch]$Insights,
    [string]$CVars,
    [string]$Tune,
    [string]$TuningDir,
    [switch]$Shot,
    [string]$ShotAt,
    [string]$Overlay,
    [string]$Out,
    [switch]$Trace,
    [int]$TimeoutSec = 900,
    [switch]$Quiet
)
. "$PSScriptRoot\common.ps1"

if ($File) {
    $scenarioFile = [System.IO.Path]::GetFullPath($File)
    $Name = [System.IO.Path]::GetFileNameWithoutExtension($scenarioFile)
} elseif ($Name) {
    $scenarioFile = Join-Path $RepoRoot "Scenarios\$Name.json"
} else {
    Write-Output 'SCENARIO ERROR: give -Name <scenario> or -File <path>'
    exit 2
}
if (-not (Test-Path $scenarioFile)) {
    Write-Output "SCENARIO ERROR: $scenarioFile does not exist"
    exit 2
}
$spec = Read-JsonFile $scenarioFile
$fps = 90
if ($spec.fixed_fps) { $fps = [int]$spec.fixed_fps }

if (-not $Out) { $Out = Join-Path $RepoRoot "Saved\Scenarios\$Name" }
$Out = [System.IO.Path]::GetFullPath($Out)
New-Item -ItemType Directory -Force $Out | Out-Null
$metricsFile = Join-Path $Out 'metrics.json'
$logFile = Join-Path $Out 'run.log'

# The run goes through a queue of one job, as the suite's runs do (Get-QueueArguments): the engine runs a short
# warm-up first, so that this run gives the same hashes as the same scenario in a suite, a matrix or a sweep. The
# queue removes stale results, so an old pass can never be mistaken for this run. The engine's whole log goes to
# process.log next to the job's run.log.
if ($Shot) { $Rendered = $true }
$job = @{ File = $scenarioFile; Out = $Out; Tune = $Tune; TuningDir = $TuningDir }
if ($Shot) { $job.Shot = Join-Path $Out 'final.png' }
if ($Shot -and $ShotAt) { $job.ShotAt = $ShotAt }
if ($Trace) { $job.Trace = $true }
$queue = New-ScenarioQueue -Jobs @($job)
$processLog = Join-Path $Out 'process.log'
$arguments = Get-QueueArguments -Queue $queue -Fps $fps -Headset:$VR
if ($VR) {
    $blocker = Get-HeadsetBlocker
    if ($blocker) {
        Write-Output "SCENARIO ERROR: the run in the headset was not started. $blocker."
        exit 2
    }
    # No pool beside a run in the headset (decision 2 of docs/fast-checks.md).
    $poolWhy = Stop-Pool
    if ($poolWhy) { Write-Output "SCENARIO ERROR: the run in the headset was not started: the pool did not stop: $poolWhy."; exit 2 }
    $arguments += ' -vr -windowed -ResX=1280 -ResY=720'
} elseif ($Rendered) {
    $arguments += ' -RenderOffscreen -windowed -ResX=1280 -ResY=720'
} else {
    $arguments += ' -nullrhi'
}
if ($CVars) { $arguments += " -dpcvars=`"$CVars`"" }
if ($Overlay) { $arguments += " -Overlay=`"$Overlay`"" }
$insightsTrace = Join-Path $Out 'trace.utrace'
if ($Insights) { Remove-Item $insightsTrace -Force -ErrorAction SilentlyContinue; $arguments += (Get-InsightsArguments -Trace $insightsTrace) }

# A headless run goes to a pool (AQ-30): a running one takes it (Tools\pool.ps1; SP-4) with the same warm-up and the same hashes,
# without the engine's start, or else the run gets a pool of its own (Invoke-ScenarioBatch). The pool's processes run at 90 frames
# a second: a scenario at another rate keeps a process of its own, as do a renderer, console variables, overlays, the headset and
# every job in a process of its own (SANDBOX_SEPARATE_PROCESSES=1, whose processes this script is).
$poolDir = $null
$toPool = -not $VR -and -not $Cooked -and -not $Insights -and -not $Rendered -and -not $CVars -and -not $Overlay -and $fps -eq 90 -and $env:SANDBOX_SEPARATE_PROCESSES -ne '1'
if ($toPool) { $poolDir = Get-LivePool }
if ($toPool) {
    Remove-Item $queue -Recurse -Force -ErrorAction SilentlyContinue
    $poolStarted = Get-Date
    $poolNotes = @(Invoke-ScenarioBatch -Jobs @($job) -Parallel 1 -TimeoutSec $TimeoutSec)
    foreach ($note in $poolNotes) { [Console]::Error.WriteLine($note) }
    # The job's own log; a crash of the process itself is in the pool's process logs, which hold every job they ran.
    $processLog = Join-Path $Out 'run.log'
    # Past its time the job is given up and its process ended (Submit-PoolJobs).
    $timedOut = $script:LastBatchLost -gt 0 -and ((Get-Date) - $poolStarted).TotalSeconds -ge $TimeoutSec
    if ($timedOut) { Remove-Item $metricsFile -Force -ErrorAction SilentlyContinue }
    $run = [pscustomobject]@{ TimedOut = $timedOut; ExitCode = 0 }
} else {
    # Without the Zen server and the platform check (SP-2), but in the headset; or the cooked game's executable (-Cooked).
    $game = ''
    if ($Cooked) {
        $cookedGame = Get-CookedGameForRun
        if (-not $cookedGame.Exe) { Write-Output "SCENARIO ERROR: $($cookedGame.Why)"; exit 2 }
        $game = $cookedGame.Exe
    }
    $run = Invoke-Editor -ArgumentString $arguments -LogFile $processLog -TimeoutSec $TimeoutSec -VR:$VR -FastStart:(-not $VR) -Game $game
}
$metrics = Read-JsonFile $metricsFile
if (@(Get-ChildItem $queue -Filter '*.json' -File -ErrorAction SilentlyContinue).Count -eq 0) { Remove-Item $queue -Recurse -Force -ErrorAction SilentlyContinue }

if ($run.TimedOut) {
    Write-Output "SCENARIO ERROR: $Name timed out after $TimeoutSec s. Log: $processLog"
    exit 2
}
if (-not $metrics) {
    Write-Output "SCENARIO ERROR: $Name wrote no metrics.json (process exit code $($run.ExitCode)). Log: $processLog"
    Get-LogErrors $processLog | ForEach-Object { Write-Output "  $_" }
    if ($poolDir) { Write-Output "  It was handed to the pool: a crash of its process is in $(Join-Path $poolDir 'process_*.log') (or, if the pool was ending, under Saved\Queue)" }
    elseif ($toPool) { Write-Output "  It ran in a pool of its own: a crash of its process is in the process_*.log of the pool the QUEUE WARNING names, under Saved\Queue" }
    exit 2
}
if (-not $metrics.ok) {
    Write-Output "SCENARIO ERROR: $Name could not run: $($metrics.error)"
    exit 2
}

# A console variable the engine does not know is accepted without a word and changes nothing: the run then
# looks like proof that the variable makes no difference. The engine's log says so; pass it on.
if ($CVars) {
    foreach ($assignment in $CVars.Split(',')) {
        $variable = $assignment.Split('=')[0].Trim()
        # One of the project's own, made when its module loads, after the command line's values are set: the engine holds the
        # value in a dummy until then, and the run's metrics say what the variable was.
        if ($variable -and $metrics.renderer -and $null -ne $metrics.renderer.$variable) { continue }
        if ($variable -and (Select-String -Path $processLog -SimpleMatch "CVar [[${variable}:" | Where-Object { $_.Line -match 'dummy variable created' })) {
            Write-Output "SCENARIO WARNING: the engine knows no console variable '$variable'; -CVars set nothing by that name"
        }
    }
}

$verdict = 'FAIL'
if ($metrics.pass) { $verdict = 'PASS' }
$mode = 'headless'
if ($metrics.rendered) { $mode = 'rendered' }
if ($metrics.xr -and $metrics.xr.stereo) { $mode = 'VR' }
Write-Output ("SCENARIO {0}: {1} ({2}, {3} frames, {4:N1} s simulated in {5:N1} s, hashes bodies={6} bones={7})" -f `
    $verdict, $Name, $mode, $metrics.timing.frames, $metrics.timing.sim_time_s, $metrics.timing.wall_time_s, $metrics.hashes.bodies, $metrics.hashes.bones)
if ($metrics.game_ms) {
    # AQ-1: the game thread's parts a frame (mean / largest), each only if the run reached it.
    $parts = @()
    foreach ($part in @('body_tick', 'body_hit', 'face', 'hands', 'runner_sample')) {
        $figure = $metrics.game_ms.$part
        if ($figure) { $parts += ('{0} {1:N3} / {2:N3}' -f $part, [double]$figure.mean, [double]$figure.max) }
    }
    if ($parts.Count -gt 0) { Write-Output ("  game thread over {0} frames, ms (mean / max): {1}" -f $metrics.game_ms.frames, ($parts -join ', ')) }
}
if ($metrics.performance) {
    $perf = $metrics.performance
    Write-Output ("  frame times over {0} frames, ms (mean / p99): gpu {1:N2} / {2:N2}, game thread {3:N2} / {4:N2}, render thread {5:N2} / {6:N2}, interval {7:N2} / {8:N2}" -f `
        $perf.frames, $perf.gpu_ms.mean, $perf.gpu_ms.p99, $perf.game_thread_ms.mean, $perf.game_thread_ms.p99, $perf.render_thread_ms.mean, $perf.render_thread_ms.p99, $perf.frame_interval_ms.mean, $perf.frame_interval_ms.p99)
}
if ($metrics.performance -and $metrics.performance.size_fraction -and [double]$metrics.performance.size_fraction.min -lt 1.0) {
    $size = $metrics.performance.size_fraction
    Write-Output ("  rendered size, share of the full size by its side (mean / smallest): {0:N2} / {1:N2}" -f $size.mean, $size.min)
}
if ($metrics.xr -and $metrics.xr.stereo) {
    $mask = 'not reported'
    if ($null -ne $metrics.xr.hidden_area_mesh) { $mask = if ($metrics.xr.hidden_area_mesh) { 'given by the runtime' } else { 'none: the corners of each eye are shaded' } }
    Write-Output ("  headset: {0} {1}, render target {2} x {3}, the lenses' hidden area: {4}" -f $metrics.xr.system, $metrics.xr.version, $metrics.xr.render_target_width, $metrics.xr.render_target_height, $mask)
    # What the runtime answered for the lenses' mask and what the layer between it and the engine did (Source/SandboxXR, decision 538)
    # (the layer speaks as the engine starts, before the run's own log begins: the process's log has it)
    $xrLogs = @('process.log', 'run.log' | ForEach-Object { Join-Path (Split-Path $metricsFile) $_ } | Where-Object { Test-Path $_ })
    if ($xrLogs.Count -gt 0) { foreach ($said in @(Select-String -Path $xrLogs -Pattern 'LogSandboxXR: (?:Display: )?(.*)$')) { Write-Output "  $($said.Matches[0].Groups[1].Value)" } }
}
if ($metrics.performance -and $metrics.renderer) {
    $r = $metrics.renderer
    Write-Output ("  renderer: forward={0} instanced_stereo={1} hmd_target_percent={2} aa={3} gi={4} reflections={5} vsm={6} screen_percent={7} dlss={8} dlss_preset={9}" -f `
        $r.'r.ForwardShading', $r.'vr.InstancedStereo', $r.'xr.SecondaryScreenPercentage.HMDRenderTarget', $r.'r.AntiAliasingMethod', $r.'r.DynamicGlobalIlluminationMethod', $r.'r.ReflectionMethod', $r.'r.Shadow.Virtual.Enable', `
        $r.'r.ScreenPercentage', $(if ($null -ne $r.'r.NGX.DLSS.Enable') { $r.'r.NGX.DLSS.Enable' } else { 'no plugin' }), $r.'r.NGX.DLSS.Preset')
    Write-Output ("  the headset plan's values: hair_sky_ao={0} ao_max_quality={1} sss_half_res={2} hair_voxelization={3} per_object_shadows={4} character_shadow={6} hidden_area_mask={5}" -f `
        $r.'r.HairStrands.SkyAO', $r.'r.AmbientOcclusionMaxQuality', $r.'r.SSS.HalfRes', $r.'r.HairStrands.Voxelization', $r.'r.Shadow.PerObject', $r.'vr.HiddenAreaMask', $r.'sandbox.CharacterShadow')
}
if ($Insights) {
    # What the frame's times are made of: the run's longest scopes of the render, RHI and game threads, from its trace.
    $timers = Join-Path $Out 'timers'
    $insightsWhy = Export-InsightsTimers -Trace $insightsTrace -OutDir $timers -Region "Scenario_$($metrics.scenario)"
    if (-not $metrics.scenario) { $insightsWhy = Export-InsightsTimers -Trace $insightsTrace -OutDir $timers -Region 'Scenario_*' }
    if ($insightsWhy) { Write-Output "  Insights: $insightsWhy" }
    $csv = @(Get-ChildItem $timers -Filter 'Scenario_*.csv' -ErrorAction SilentlyContinue | Select-Object -First 1)
    if ($csv.Count -gt 0) {
        Write-Output "  the longest scopes, ms a frame inclusive / own (render, RHI and game threads together; trace $insightsTrace):"
        foreach ($scope in @(Read-InsightsTop -Csv $csv[0].FullName -Frames ([double]$metrics.timing.frames) -Top 15)) {
            Write-Output ("    {0,-60} {1,7:N3} / {2,7:N3}, longest {3,7:N3}" -f $scope.Name, $scope.MsAFrame, $scope.OwnMsAFrame, $scope.MaxMs)
        }
    }
}
if (-not $Quiet) {
    foreach ($check in $metrics.checks) {
        $mark = 'ok  '
        if (-not $check.pass) { $mark = 'FAIL' }
        Write-Output ("  [{0}] {1}: value={2} limit={3}" -f $mark, $check.name, $check.value, $check.limit)
    }
    Write-Output "  metrics: $metricsFile"
}

if ($metrics.pass) { exit 0 }
exit 1
