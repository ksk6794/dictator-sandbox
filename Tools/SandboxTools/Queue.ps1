# Scenario runs: a batch of jobs (Invoke-ScenarioBatch), a queue's files and its engine processes, another character in a scenario.
# Part of the module Tools\SandboxTools (AQ-30); Tools\common.ps1 loads it.

# The jobs the last batch lost (a process that ended or was ended without their results); exported: Tools\scenario.ps1 reads it.
$script:LastBatchLost = 0

function Invoke-ScenarioBatch {
    # Runs the jobs, $Parallel engine processes at a time, and returns when all have ended.
    # A job is a hashtable: Name or File, Out, and optionally Tune, TuningDir and CVars; a rendered one (Tools\film.ps1)
    # also Rendered, Shot (<Out>\final.png), ShotAt, Overlay and Fps. Results are read by the caller from each job's
    # <Out>\metrics.json (and <Out>\run.log).
    # Each engine process works through a shared queue of jobs (-ScenarioQueue=, UScenarioBatchSubsystem): engine
    # start-up, about 90% of a single headless run, is paid once per process, and every job still runs in a world
    # of its own with its own tuning. Jobs that differ in what belongs to a process (console variables, rendering,
    # overlays, the frame rate) go to a queue of their own. Set SANDBOX_SEPARATE_PROCESSES=1 to run every job in a
    # process of its own instead (Tools\scenario.ps1).
    # Runs side by side change no result, as every run uses a fixed timestep. They do change the wall-clock
    # figures: a physics step measured while other runs compete for the processor reads longer than it is.
    # Inside a check set (Tools\checks.ps1, SANDBOX_CHECK_QUEUE; SP-3) the jobs go to the set's queue and $Parallel is the
    # set's; jobs with console variables or a renderer still run in processes of their own. -Alone: a run that has to be
    # alone for its timing (the suite's second run of a scenario over the step limit): inside a set it waits until every
    # process of the set has ended.
    # -TimeoutSec: the processes of a queue are ended after that long and their jobs reported lost (0: no limit); in a
    # check set or the pool, the process that holds a job past it is ended and the job reported lost.
    param([array]$Jobs, [int]$Parallel = 8, [switch]$Alone, [int]$TimeoutSec = 0)
    # A scenario at a frame rate of its own (`fixed_fps`) is a job at that rate: it goes to a queue of its own, never to the set's
    # or the pool's processes, which run at 90.
    foreach ($job in $Jobs) {
        if ($job.Fps) { continue }
        $file = $job.File
        if (-not $file -and $job.Name) { $file = Join-Path $RepoRoot "Scenarios\$($job.Name).json" }
        if (-not $file -or -not (Test-Path $file)) { continue }
        $rate = $null
        try { $rate = (Get-Content $file -Raw | ConvertFrom-Json).fixed_fps } catch {}
        if ($rate -and [int]$rate -ne 90) { $job.Fps = [int]$rate }
    }
    if ($env:SANDBOX_SEPARATE_PROCESSES -ne '1') {
        if ($env:SANDBOX_CHECK_QUEUE -and (Test-Path (Join-Path $env:SANDBOX_CHECK_QUEUE 'owner.pid'))) {
            if ($Alone) { Invoke-AloneInCheckQueue -Jobs $Jobs; return }
            # The set's processes and the pool's run at 90 frames a second: a job at another rate keeps processes of its own.
            $inSet = @($Jobs | Where-Object { -not $_.CVars -and -not $_.Rendered -and -not $_.Shot -and (-not $_.Fps -or [int]$_.Fps -eq 90) })
            $ofTheirOwn = @($Jobs | Where-Object { $_.CVars -or $_.Rendered -or $_.Shot -or ($_.Fps -and [int]$_.Fps -ne 90) })
            if ($inSet.Count -gt 0) { Submit-CheckJobs -Jobs $inSet -TimeoutSec $TimeoutSec }
            if ($ofTheirOwn.Count -gt 0) { Invoke-ScenarioQueue -Jobs $ofTheirOwn -Parallel $Parallel -TimeoutSec $TimeoutSec }
            return
        }
        # A running pool with today's fingerprint takes the headless jobs (SP-4); a run that must be alone, several jobs asked for one
        # at a time (suite.ps1 -Parallel 1, for physics step times nothing disturbs), a renderer and console variables keep processes
        # of their own.
        $poolDir = $null
        if (-not $Alone -and -not ($Parallel -le 1 -and @($Jobs).Count -gt 1)) { $poolDir = Get-LivePool }
        if ($poolDir) {
            $inPool = @($Jobs | Where-Object { -not $_.CVars -and -not $_.Rendered -and -not $_.Shot -and (-not $_.Fps -or [int]$_.Fps -eq 90) })
            $ofTheirOwn = @($Jobs | Where-Object { $_.CVars -or $_.Rendered -or $_.Shot -or ($_.Fps -and [int]$_.Fps -ne 90) })
            if ($inPool.Count -gt 0) {
                $env:SANDBOX_CHECK_QUEUE = $poolDir
                $script:PoolMode = $true
                try { Submit-CheckJobs -Jobs $inPool -TimeoutSec $TimeoutSec } finally { $env:SANDBOX_CHECK_QUEUE = $null; $script:PoolMode = $false }
            }
            if ($ofTheirOwn.Count -gt 0) { Invoke-ScenarioQueue -Jobs $ofTheirOwn -Parallel $Parallel -TimeoutSec $TimeoutSec }
            return
        }
        Invoke-ScenarioQueue -Jobs $Jobs -Parallel $Parallel -TimeoutSec $TimeoutSec
        return
    }
    $scenarioScript = Join-Path $script:ToolsDir 'scenario.ps1'
    $queue = New-Object System.Collections.Queue
    foreach ($job in $Jobs) { $queue.Enqueue($job) }
    $running = @()
    while ($queue.Count -gt 0 -or $running.Count -gt 0) {
        while ($queue.Count -gt 0 -and $running.Count -lt [Math]::Max($Parallel, 1)) {
            $job = $queue.Dequeue()
            $arguments = "-NoProfile -ExecutionPolicy Bypass -File `"$scenarioScript`" -Quiet -Out `"$($job.Out)`""
            if ($job.File) { $arguments += " -File `"$($job.File)`"" } else { $arguments += " -Name `"$($job.Name)`"" }
            if ($job.Tune) { $arguments += " -Tune `"$($job.Tune)`"" }
            if ($job.TuningDir) { $arguments += " -TuningDir `"$($job.TuningDir)`"" }
            if ($job.CVars) { $arguments += " -CVars `"$($job.CVars)`"" }
            # A rendered job's pictures: scenario.ps1 -Shot saves <Out>\final.png, which is where a job's Shot is.
            if ($job.Shot) { $arguments += ' -Shot'; if ($job.ShotAt) { $arguments += " -ShotAt `"$($job.ShotAt)`"" } } elseif ($job.Rendered) { $arguments += ' -Rendered' }
            if ($job.Overlay) { $arguments += " -Overlay `"$($job.Overlay)`"" }
            if ($job.Trace) { $arguments += ' -Trace' }
            $running += Start-Process powershell -ArgumentList $arguments -PassThru -WindowStyle Hidden
        }
        Start-Sleep -Milliseconds 200
        $running = @($running | Where-Object { -not $_.HasExited })
    }
}

function New-ScenarioQueue {
    # Writes the jobs as a queue directory under Saved\Queue (format in UScenarioBatchSubsystem) and returns its path.
    # Each job's stale results are removed first, so that they can never be mistaken for this run's.
    # A job: Name or File, Out, and optionally Tune, TuningDir, Shot, ShotAt.
    param([array]$Jobs)
    $queueRoot = Join-Path $RepoRoot 'Saved\Queue'
    $queue = Join-Path $queueRoot ([guid]::NewGuid().ToString('N').Substring(0, 12))
    New-Item -ItemType Directory -Force (Join-Path $queue 'taken') | Out-Null
    # The longest runs first, so that a long one does not start last and keep every other process waiting for it.
    $ordered = @($Jobs | ForEach-Object {
        if ($_.File) { $file = $_.File } else { $file = Join-Path $RepoRoot "Scenarios\$($_.Name).json" }
        $seconds = 0.0
        try { $seconds = [double](Get-Content $file -Raw | ConvertFrom-Json).duration_s } catch {}
        [pscustomobject]@{ Job = $_; Seconds = $seconds }
    } | Sort-Object -Property Seconds -Descending | ForEach-Object { $_.Job })
    $number = 0
    foreach ($job in $ordered) {
        if ($env:SANDBOX_PHYSICS_ASSET -and $number -eq 0) { Write-Host "QUEUE NOTE: SANDBOX_PHYSICS_ASSET is set: every scenario of this queue runs on $($env:SANDBOX_PHYSICS_ASSET)" }
        $entry = New-ScenarioJobEntry -Job $job -Queue $queue -Number ('{0:D5}' -f $number)
        $text = $entry | ConvertTo-Json -Compress
        [System.IO.File]::WriteAllText((Join-Path $queue ('{0:D5}.json' -f $number)), $text, (New-Object System.Text.UTF8Encoding($false)))
        $number++
    }
    return $queue
}

function New-ScenarioJobEntry {
    # One job as a queue's file holds it (format in UScenarioBatchSubsystem). The job's stale results are removed first, so
    # that they can never be mistaken for this run's. $Number names the copy of the scenario that SANDBOX_PHYSICS_ASSET makes.
    param($Job, [string]$Queue, [string]$Number)
    $out = [System.IO.Path]::GetFullPath($Job.Out)
    New-Item -ItemType Directory -Force $out | Out-Null
    foreach ($stale in @('metrics.json', 'trace.json', 'series.csv', 'hands.csv', 'run.log', 'final.png')) {
        $path = Join-Path $out $stale
        if (Test-Path $path) { Remove-Item $path -Force }
    }
    Get-ChildItem $out -Filter 'shot_*.png' -ErrorAction SilentlyContinue | Remove-Item -Force
    if ($Job.File) { $scenario = [System.IO.Path]::GetFullPath($Job.File) } else { $scenario = Join-Path $RepoRoot "Scenarios\$($Job.Name).json" }
    # Another body for every run of a tool, without touching a scenario (AQ-25). SANDBOX_NPC=<name> puts the character of
    # Specs\characters\<name>.json (Tools\character-manifest.ps1 writes it) in the place of the default one, "character": "default", in a
    # copy of each scenario: its body, face, physics asset PA_<name> and grooms, without clothes unless its manifest has them; a scenario
    # whose body names its own meshes keeps them. SANDBOX_PHYSICS_ASSET=PA_SandboxNPCNeck puts that generated asset under every body that
    # names its character and no physics asset of its own, and where its head is part of another body (SANDBOX_HEAD_BODY=neck_01, in
    # today's PA_SandboxNPCNeck and PA_SandboxNPCToes) what a scenario does to the head it does to that. The body before FR-66's switch
    # (decision 160): SANDBOX_NPC=SandboxNPC, SANDBOX_PHYSICS_ASSET=PA_SandboxNPCOld and -Tune of docs/recon/body70/tuning70.py --old.
    # The face before the head's switch (docs/recon/head/switch.py): SANDBOX_NPC=SandboxNPC70 SANDBOX_PHYSICS_ASSET=PA_SandboxNPC.
    if ($env:SANDBOX_PHYSICS_ASSET -or $env:SANDBOX_NPC) {
        $copy = Join-Path $Queue "scenario_$Number"
        New-Item -ItemType Directory -Force $copy | Out-Null
        $copyFile = Join-Path $copy ([System.IO.Path]::GetFileName($scenario))
        $scenarioText = [System.IO.File]::ReadAllText($scenario)
        if ($env:SANDBOX_NPC) {
            if (-not (Test-Path (Join-Path $RepoRoot "Specs\characters\$($env:SANDBOX_NPC).json"))) {
                throw "SANDBOX_NPC=$($env:SANDBOX_NPC) has no manifest: Tools\character-manifest.ps1 -Name $($env:SANDBOX_NPC) writes Specs\characters\$($env:SANDBOX_NPC).json"
            }
            $scenarioText = $scenarioText -creplace '("character"\s*:\s*)"default"', "`$1`"$($env:SANDBOX_NPC)`""
        }
        if ($env:SANDBOX_PHYSICS_ASSET) {
            $asset = "/Game/Generated/Physics/$($env:SANDBOX_PHYSICS_ASSET).$($env:SANDBOX_PHYSICS_ASSET)"
            if ($scenarioText -match '"character"' -and $scenarioText -notmatch '"physics_asset"') {
                $scenarioText = ([regex]'("character"\s*:\s*"[^"]*")').Replace($scenarioText, "`$1, `"physics_asset`": `"$asset`"", 1)
            }
        }
        if ($env:SANDBOX_HEAD_BODY) {
            $scenarioText = $scenarioText -creplace '("(?:body|at_bone|bone|equals)"\s*:\s*)"head"', "`$1`"$($env:SANDBOX_HEAD_BODY)`""
        }
        [System.IO.File]::WriteAllText($copyFile, $scenarioText, (New-Object System.Text.UTF8Encoding($false)))
        $scenario = $copyFile
    }
    $entry = [ordered]@{ scenario = $scenario; out = $out }
    if ($Job.Tune) { $entry.tune = [string]$Job.Tune }
    if ($Job.TuningDir) { $entry.tuning_dir = [System.IO.Path]::GetFullPath($Job.TuningDir) }
    if ($Job.Shot) { $entry.shot = [System.IO.Path]::GetFullPath($Job.Shot) }
    if ($Job.ShotAt) { $entry.shot_at = [string]$Job.ShotAt }
    # trace.json only for a tool that reads it (up to 46 MB a run; it made 181 GB of Saved\ by 6 December 2026).
    if ($Job.Trace) { $entry.trace = $true }
    return $entry
}

function Get-ScenarioCharacter {
    # The MetaHuman of Content\MetaHumans whose face a scenario's text puts on its body: the one its "body.character" names, through
    # Specs\characters\default.json for "default" (AQ-25), or the one whose face mesh it names itself; '' for none.
    param([string]$Text)
    if ($Text -match '"character"\s*:\s*"([^"]+)"') {
        $name = $Matches[1]
        $file = Join-Path $RepoRoot "Specs\characters\$name.json"
        if (-not (Test-Path $file)) { return '' }
        $manifest = Read-JsonFile $file
        if ($manifest.character) { return [string]$manifest.character }
        return $name
    }
    if ($Text -match '/Game/MetaHumans/(\w+)/Face/SKM_') { return $Matches[1] }
    return ''
}

function ConvertTo-CharacterScenario {
    # A scenario's text with another MetaHuman in the place of the default character, bare: its body and face meshes from its manifest
    # (Specs\characters\<name>.json, AQ-25), on the default's physics asset (SANDBOX_PHYSICS_ASSET's when that is set), without
    # clothes and grooms. For a tool that runs two characters side by side in one queue (Tools\face-probe.ps1, Tools\face-film.ps1);
    # SANDBOX_NPC, in New-ScenarioJobEntry, does it for every run of a call and puts the other character's physics asset and grooms on.
    # Returns nothing, with the reason on the error stream, when the character has no face mesh or no manifest, or the scenario's
    # body names no "character": "default" (its own meshes stay, so the second row would be the first character's).
    param([string]$Text, [string]$Character)
    $why = ''
    if (-not (Test-Path (Join-Path $RepoRoot "Content\MetaHumans\$Character\Face\SKM_${Character}_FaceMesh.uasset"))) { $why = "Content\MetaHumans\$Character has no face mesh" }
    elseif (-not (Test-Path (Join-Path $RepoRoot "Specs\characters\$Character.json"))) { $why = "$Character has no manifest (Tools\character-manifest.ps1 -Name $Character)" }
    elseif ($Text -notmatch '"character"\s*:\s*"default"') { $why = "the scenario's body names no `"character`": `"default`"" }
    if ($why) { Write-Host "CHARACTER NOTE: $why"; return $null }
    $physics = if ($env:SANDBOX_PHYSICS_ASSET) { "/Game/Generated/Physics/$($env:SANDBOX_PHYSICS_ASSET).$($env:SANDBOX_PHYSICS_ASSET)" }
               else { (Read-JsonFile (Join-Path $RepoRoot 'Specs\characters\default.json')).physics_asset }
    $own = if ($Text -match '"physics_asset"') { '' } else { ", `"physics_asset`": `"$physics`"" }
    # The body's own switches out, wherever they stand among its members (with the comma after them, or before them as the last).
    $Text = $Text -creplace '("clothes"|"grooms")\s*:\s*(true|false)\s*,\s*', ''
    $Text = $Text -creplace '\s*,\s*("clothes"|"grooms")\s*:\s*(true|false)', ''
    return ([regex]'"character"\s*:\s*"default"').Replace($Text, "`"character`": `"$Character`", `"clothes`": false, `"grooms`": false$own", 1)
}

function Get-QueueArguments {
    # Engine arguments of a process that works through a queue. The first run of a process differs bit for bit from
    # every later one (UScenarioBatchSubsystem), so every process runs a short warm-up first: every job then starts
    # from the same state, alone or in a batch, in any process and any order.
    # The cache graph without the Zen server (SP-2), but in the headset (-Headset).
    param([string]$Queue, [int]$Fps = 90, [switch]$Headset)
    $warmup = Join-Path $script:ToolsDir 'batch_warmup.json'
    $arguments = "-game -ScenarioQueue=`"$Queue`" -ScenarioWarmup=`"$warmup`" -UseFixedTimeStep -FPS=$Fps"
    # SP-6: the NPC's meshes and physics asset loaded once after the warm-up and kept (Tools\batch_keep.json); SANDBOX_KEEP_ASSETS=0 not.
    if ($env:SANDBOX_KEEP_ASSETS -ne '0') { $arguments += " -ScenarioKeep=`"$(Join-Path $script:ToolsDir 'batch_keep.json')`"" }
    if (-not $Headset) { $arguments += " $script:FastStartDdc" }
    return $arguments
}

function Get-RenderedParallel {
    # How many rendered engine processes may run side by side (Tools\film.ps1): one takes 2.5 GB of the machine's memory at its
    # peak, against 1.7 GB without a renderer (docs/testing.md, "Faster checks, stage 1"), every start leaves 1.5 GB free, and
    # they share one GPU: four at most.
    $room = [Math]::Floor(((Get-FreeMemoryGB) - 1.5) / 2.6)
    return [int][Math]::Max(1, [Math]::Min(4, $room))
}

function Invoke-ScenarioQueue {
    # The jobs of Invoke-ScenarioBatch through job queues: one queue directory for each set of what belongs to a process
    # (console variables, rendering, overlays, the frame rate), and up to $Parallel engine processes on each, which take
    # jobs from it until it is empty. -TimeoutSec: after that long the processes still running are ended (0: no limit).
    param([array]$Jobs, [int]$Parallel = 8, [int]$TimeoutSec = 0)
    $queueRoot = Join-Path $RepoRoot 'Saved\Queue'
    New-Item -ItemType Directory -Force $queueRoot | Out-Null
    # Queues of earlier calls that are an hour old are left-overs, but a check set's whose owner still runs. Several tools may
    # clean at the same time (the seeds of the stand do): a folder another one has just taken away ends the removal, and must
    # not end the run.
    try {
        Get-ChildItem $queueRoot -Directory -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTime -lt (Get-Date).AddHours(-1) } | Where-Object {
            $ownerFile = Join-Path $_.FullName 'owner.pid'
            $owner = 0
            if (Test-Path $ownerFile) { try { $owner = [int]([System.IO.File]::ReadAllText($ownerFile).Trim()) } catch { } }
            -not ($owner -gt 0 -and (Get-Process -Id $owner -ErrorAction SilentlyContinue))
        } | Remove-Item -Recurse -Force -ErrorAction SilentlyContinue
    } catch { }
    $groups = [ordered]@{}
    foreach ($job in $Jobs) {
        $fps = 90
        if ($job.Fps) { $fps = [int]$job.Fps }
        $key = '{0}|{1}|{2}|{3}' -f [string]$job.CVars, [bool]$job.Rendered, [string]$job.Overlay, $fps
        if (-not $groups.Contains($key)) { $groups[$key] = New-Object System.Collections.ArrayList }
        [void]$groups[$key].Add($job)
    }
    $processes = @()
    $queues = @()
    $groupIndex = 0
    foreach ($key in $groups.Keys) {
        $groupJobs = $groups[$key]
        $first = $groupJobs[0]
        $fps = 90
        if ($first.Fps) { $fps = [int]$first.Fps }
        # Rendered offscreen as a single run with -Shot is (Tools\scenario.ps1), or without a renderer.
        $display = '-nullrhi'
        if ($first.Rendered) { $display = '-RenderOffscreen -windowed -ResX=1280 -ResY=720' }
        $queue = New-ScenarioQueue -Jobs $groupJobs
        $queues += $queue
        $count = [Math]::Min([Math]::Max($Parallel, 1), $groupJobs.Count)
        # Within the machine's room (Test-EngineRoom): the first process of a queue waits for it, the others are left out
        # when there is none, and the queue's jobs go to fewer processes.
        $need = 1.8
        if ($first.Rendered) { $need = 2.6 }
        for ($i = 0; $i -lt $count; $i++) {
            if ($i -eq 0) { Wait-EngineRoom -NeedGB $need -What 'a queue of runs' }
            else {
                # The processes just started have not taken their memory yet: it is counted as taken. A pool's idle process asked to
                # give way (Test-EngineRoom) is waited for, 5 s at most.
                $why = Test-EngineRoom -NeedGB $need -PendingGB ($need * $i)
                if ($why -and (Test-Path (Get-PoolFile)) -and (Request-PoolYield) -gt 0) {
                    $until = (Get-Date).AddSeconds(5)
                    while ($why -and (Get-Date) -lt $until) {
                        Start-Sleep -Milliseconds 250
                        $why = Test-EngineRoom -NeedGB $need -PendingGB ($need * $i)
                    }
                }
                if ($why) { [Console]::Error.WriteLine("QUEUE NOTE: $i engine process(es) for $($groupJobs.Count) job(s), no room for more ($why)"); break }
            }
            $arguments = "`"$ProjectFile`" $(Get-QueueArguments $queue -Fps $fps) $display -nohmd -DisablePlugins=OpenXR -unattended -nopause -nosplash -nosound -abslog=`"$(Join-Path $queue "process_$i.log")`""
            if ($first.CVars) { $arguments += " -dpcvars=`"$($first.CVars)`"" }
            if ($first.Overlay) { $arguments += " -Overlay=`"$($first.Overlay)`"" }
            $info = New-Object System.Diagnostics.ProcessStartInfo
            $info.FileName = Get-EditorCmd
            $info.Arguments = $arguments
            $info.WorkingDirectory = $RepoRoot
            $info.UseShellExecute = $false
            $info.CreateNoWindow = $true
            Set-FastStartEnvironment $info
            $processes += [System.Diagnostics.Process]::Start($info)
        }
    }
    if ($TimeoutSec -gt 0) {
        $deadline = (Get-Date).AddSeconds($TimeoutSec)
        $ended = $false
        foreach ($process in $processes) {
            $left = [int][Math]::Max(0, ($deadline - (Get-Date)).TotalMilliseconds)
            if (-not $process.WaitForExit($left)) { try { $process.Kill() } catch { }; $process.WaitForExit(); $ended = $true }
        }
        if ($ended) { Write-Output "QUEUE WARNING: the queue ran longer than $TimeoutSec s; its engine processes still running were ended" }
    } else {
        foreach ($process in $processes) { $process.WaitForExit() }
    }
    # A job without a result was lost: its process took it and ended before writing one. The queue's logs are kept
    # for a look (Saved\Queue\<id>\process_<n>.log), and so are those of a queue that still holds jobs.
    $lost = @($Jobs | Where-Object { -not (Test-Path (Join-Path ([System.IO.Path]::GetFullPath($_.Out)) 'metrics.json')) })
    # What the call lost, for a caller that has to tell a time limit from a crash (Tools\scenario.ps1), as Submit-CheckJobs says it.
    $script:LastBatchLost = $lost.Count
    foreach ($queue in $queues) {
        if ($lost.Count -eq 0 -and @(Get-ChildItem $queue -Filter '*.json' -File).Count -eq 0) { Remove-Item $queue -Recurse -Force -ErrorAction SilentlyContinue }
    }
    if ($lost.Count -gt 0) {
        Write-Output ("QUEUE WARNING: {0} job(s) of {1} ended without a result; logs kept in {2}" -f $lost.Count, @($Jobs).Count, ($queues -join ', '))
    }
}
