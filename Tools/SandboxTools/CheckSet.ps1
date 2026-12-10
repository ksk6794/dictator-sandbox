# A check set (Tools\checks.ps1, SP-3) and how a batch's jobs go to a pool: several tools whose jobs go through one pool that the
# set's owner makes for them (AQ-30's second step: the set's own queue and its processes are gone, the pool is the one way).
# Part of the module Tools\SandboxTools (AQ-30); Tools\common.ps1 loads it.

# The pool of the set this process owns, if any (Enter-CheckSet); none until then.
$script:CheckSet = $null

# --- One pool for several tools (Tools\checks.ps1; docs/fast-checks.md, SP-3) -----------------------------------------------
# A tool that runs inside a check set starts no engine processes of its own: Invoke-ScenarioBatch hands its jobs to the set's pool
# (SANDBOX_POOL_ROOT, which the tools inherit from the process that made the set: checks.ps1, or natural.ps1 run alone) and waits
# for their results, topping the pool up meanwhile (Update-Pool) to the set's number of processes. A tool's plan, run and judgement
# meet at Invoke-ScenarioBatch: what comes before a call is the plan, the call is the run, what follows is the judgement, and a tool
# that calls it again with what it read (the stand's draws again, the grab's probes and pulls) asks for another round. A job's file
# name begins with its simulated length, so that the processes take the longest first, whichever tool planned it and when. Alone,
# outside a set, a tool's call hands its jobs to Tools\pool.ps1's pool if one runs, or else to a pool of the call's own.

function Enter-CheckSet {
    # Joins the check set this process runs in (its parent's, SANDBOX_CHECK_SET, whose pool it inherits), or makes one that this
    # process keeps, its owner, with a pool of up to $Parallel engine processes (9 at most). Returns the pool's folder, or nothing
    # when it joined.
    param([int]$Parallel = 8)
    if ($env:SANDBOX_CHECK_SET) { return $null }
    # Its processes wait two minutes between a tool's rounds before they exit; the owner stops them at the end (Exit-CheckSet).
    $script:CheckSet = Enter-RunPool -Parallel $Parallel -IdleS 120
    $env:SANDBOX_CHECK_SET = "$PID"
    return $script:CheckSet.root
}

function Get-CheckSetFirstJobs {
    # When each tool's first job was taken, by the tool's name in its jobs' names (SANDBOX_CHECK_TOOL): tool -> time. The owner's.
    $first = [ordered]@{}
    if (-not $script:CheckSet) { return $first }
    foreach ($marker in @(Get-ChildItem (Join-Path $script:CheckSet.root 'queue\taken') -Filter '*.taken' -File -ErrorAction SilentlyContinue)) {
        if ($marker.Name -match '^\d{6}_\d{4}_(.+)-\d+x\d+-[0-9a-f]{8}\.json\.taken$') {
            $tool = $Matches[1]
            if (-not $first.Contains($tool) -or $marker.CreationTime -lt $first[$tool]) { $first[$tool] = $marker.CreationTime }
        }
    }
    return $first
}

function Wait-CheckChildren {
    # Waits for a set's tools (processes started with Start-Process -PassThru). Whoever has a job in the pool tops it up.
    param([array]$Children)
    while (@($Children | Where-Object { $_ -and -not $_.HasExited }).Count -gt 0) { Start-Sleep -Milliseconds 250 }
}

function Exit-CheckSet {
    # The owner, when every tool of the set has ended: stops the set's pool, keeps its folder if a job was lost or one is left, and
    # leaves the set. Returns what the pool did (Exit-RunPool), or nothing for a process that does not own a set.
    if (-not $script:CheckSet) { return $null }
    $end = Exit-RunPool $script:CheckSet
    $script:CheckSet = $null
    $env:SANDBOX_CHECK_SET = $null
    return $end
}

$script:CheckBatch = 0
function Submit-PoolJobs {
    # Invoke-ScenarioBatch's headless jobs into the pool in use (Get-PoolDir: a set's, a call's own, or Tools\pool.ps1's): each file
    # written whole before it can be taken and named by its length (the longest first) and its batch; then waits for every result,
    # topping the pool up meanwhile (Update-Pool). A job that its process took and ended without a result is lost (QUEUE WARNING), and
    # never run again in silence. -TimeoutSec: a job with no result after that long is given up as lost, its process ended (0: no
    # limit).
    param([array]$Jobs, [int]$TimeoutSec = 0)
    $script:LastBatchLost = 0
    $deadline = $null
    if ($TimeoutSec -gt 0) { $deadline = (Get-Date).AddSeconds($TimeoutSec) }
    $queue = Get-PoolDir
    $script:CheckBatch++
    $tool = 'tool'
    if ($env:SANDBOX_CHECK_TOOL) { $tool = $env:SANDBOX_CHECK_TOOL -replace '[^A-Za-z0-9_\-]', '' }
    # A pool's queue can outlive its submitters, and an id comes back: a name of its own for every batch in it.
    $batch = '{0}-{1}x{2}-{3}' -f $tool, $PID, $script:CheckBatch, [guid]::NewGuid().ToString('N').Substring(0, 8)
    $mine = @()
    $number = 0
    foreach ($job in $Jobs) {
        $entry = New-ScenarioJobEntry -Job $job -Queue $queue -Number ('{0}_{1:D4}' -f $batch, $number)
        $seconds = 0.0
        try { $seconds = [double](Get-Content $entry.scenario -Raw | ConvertFrom-Json).duration_s } catch {}
        # The longest first; of jobs as long, the first of every batch before the second of any, so that the tools' rounds
        # (the three stands of the seeds) go on side by side and none is left alone at the end.
        $key = [Math]::Max(0, 999999 - [int][Math]::Round($seconds * 100.0))
        $name = '{0:D6}_{1:D4}_{2}.json' -f $key, $number, $batch
        $part = Join-Path $queue ($name + '.part')
        [System.IO.File]::WriteAllText($part, ($entry | ConvertTo-Json -Compress), (New-Object System.Text.UTF8Encoding($false)))
        Move-Item $part (Join-Path $queue $name)
        $mine += @{ name = $name; out = $entry.out; done = $false; lost = $false; back = $false; job = $job }
        $number++
    }
    while (@($mine | Where-Object { -not $_.done -and -not $_.lost }).Count -gt 0) {
        Update-Pool
        foreach ($item in @($mine | Where-Object { -not $_.done -and -not $_.lost })) {
            # Done once its process says that every file of it is written and its run.log closed (the job's .done marker,
            # UScenarioBatchSubsystem::JobDone): metrics.json comes before series.csv, hands.csv and the log's close.
            $doneMarker = Join-Path $queue "taken\$($item.name).done"
            if (Test-Path $doneMarker) { $item.done = $true; continue }
            $marker = Join-Path $queue "taken\$($item.name).taken"
            if (-not (Test-Path $marker)) { continue }
            $holder = 0
            try { $holder = [int]([System.IO.File]::ReadAllText($marker).Trim()) } catch {}
            if ($holder -gt 0 -and -not (Get-Process -Id $holder -ErrorAction SilentlyContinue)) {
                if (Test-Path $doneMarker) { $item.done = $true; continue }
                $item.lost = $true
                [System.IO.File]::WriteAllText((Join-Path $queue "lost_$($item.name).txt"), "process $holder ended without a result for $($item.out)")
            }
        }
        # The time is the call's, counted from its start (a job that waited in the shared queue waited within it).
        if ($deadline -and (Get-Date) -gt $deadline) {
            foreach ($item in @($mine | Where-Object { -not $_.done -and -not $_.lost })) {
                $doneMarker = Join-Path $queue "taken\$($item.name).done"
                if (Test-Path $doneMarker) { $item.done = $true; continue }
                # One nobody has taken is taken back, so that no process runs it after its caller has gone; the process of one that
                # was taken is ended, as a queue's processes are past their time (the pool starts another). A process writes the
                # marker after it takes the job's lock: an empty or missing marker of a job whose file is gone is read again for a
                # moment.
                if (-not (Receive-PoolJobBack -Queue $queue -Name $item.name)) {
                    $holder = 0
                    for ($try = 0; $try -lt 10 -and $holder -le 0; $try++) {
                        try { $holder = [int]([System.IO.File]::ReadAllText((Join-Path $queue "taken\$($item.name).taken")).Trim()) } catch {}
                        if ($holder -le 0) { Start-Sleep -Milliseconds 100 }
                    }
                    # Its result may have come meanwhile: then the process is on another job, which is not this call's to end.
                    if (Test-Path $doneMarker) { $item.done = $true; continue }
                    $process = $null
                    if ($holder -gt 0) { $process = Get-Process -Id $holder -ErrorAction SilentlyContinue }
                    if ($process -and $process.ProcessName -like 'UnrealEditor*') { try { $process.Kill(); $process.WaitForExit(10000) | Out-Null } catch {} }
                }
                $item.lost = $true
                $script:LastBatchLost++
                [System.IO.File]::WriteAllText((Join-Path $queue "lost_$($item.name).txt"), "no result within $TimeoutSec s for $($item.out)")
            }
            Write-Output "QUEUE WARNING: the batch had no result within $TimeoutSec s"
            break
        }
        # A pool that ended with jobs of this batch nobody took (stopped, or its file gone, and no process of it left): they are taken
        # back and run in processes of their own. (While a process of it runs, it may still be taking one: not before.)
        if ((Test-PoolEnding) -and @(Get-PoolAlive (Read-Pool)).Count -eq 0) {
            foreach ($item in @($mine | Where-Object { -not $_.done -and -not $_.lost })) {
                if (Receive-PoolJobBack -Queue $queue -Name $item.name) { $item.back = $true; $item.done = $true }
            }
        }
        # A job whose file is gone with no marker was never taken (a process writes the marker before it moves the file): the queue's
        # folder was removed under it (pool.ps1 -Start). It runs in a process of its own.
        foreach ($item in @($mine | Where-Object { -not $_.done -and -not $_.lost })) {
            $marker = Join-Path $queue "taken\$($item.name).taken"
            $file = Join-Path $queue $item.name
            if (-not (Test-Path $file) -and -not (Test-Path $marker)) {
                Start-Sleep -Milliseconds 100
                if (-not (Test-Path $file) -and -not (Test-Path $marker)) { $item.back = $true; $item.done = $true }
            }
        }
        Start-Sleep -Milliseconds 250
    }
    $back = @($mine | Where-Object { $_.back })
    if ($back.Count -gt 0) {
        [Console]::Error.WriteLine(("QUEUE NOTE: the pool ended with {0} job(s) of this batch not taken; they run in processes of their own" -f $back.Count))
        # Within what is left of the call's time; what they lose is the call's loss too.
        $left = 0
        if ($deadline) { $left = [int][Math]::Max(1, ($deadline - (Get-Date)).TotalSeconds) }
        $lostBefore = $script:LastBatchLost
        Invoke-ScenarioQueue -Jobs @($back | ForEach-Object { $_.job }) -Parallel 8 -TimeoutSec $left
        $script:LastBatchLost = $lostBefore + [int]$script:LastBatchLost
    }
    $lost = @($mine | Where-Object { $_.lost })
    if ($lost.Count -gt 0) {
        Write-Output ("QUEUE WARNING: {0} job(s) of {1} ended without a result; logs kept in {2}" -f $lost.Count, $mine.Count, $queue)
    }
}

$script:AloneCount = 0
function Invoke-AloneInPool {
    # A run that has to be alone for its timing, inside a check set (the suite's second run of a scenario over the step limit): asks
    # the set's pool to start no process (Update-Pool) and its idle processes to exit, waits until none of them runs and no other
    # engine process either (two minutes at most after the pool's last has gone, so that another session's long batch cannot hold
    # it), runs in a process of its own, and lets the pool go on. The requests of several tools go in the order they were made.
    param([array]$Jobs)
    $script:AloneCount++
    $request = Join-Path (Get-PoolDir) ('alone_{0:D20}_{1}_{2}.request' -f (Get-Date).Ticks, $PID, $script:AloneCount)
    [System.IO.File]::WriteAllText($request, "$PID")
    try {
        $emptySince = $null
        while ($true) {
            $requests = @(Get-PoolAloneRequests)
            if ($requests.Count -gt 0 -and $requests[0].FullName -eq $request) {
                if (@(Get-PoolAlive (Read-Pool)).Count -gt 0) {
                    # Its processes take the jobs left in its queue first, as the set's processes always did, then give way when idle.
                    $emptySince = $null
                    [void](Request-PoolYield -Count 9 -Root (Get-PoolRoot))
                } else {
                    if (-not $emptySince) { $emptySince = Get-Date }
                    $others = @(Get-EngineProcesses).Count
                    # Tools\pool.ps1's idle processes are asked to give way too, or the run waits the whole two minutes beside them.
                    if ($others -gt 0 -and (Test-Path (Join-Path (Get-SharedPoolRoot) 'pool.json'))) { [void](Request-PoolYield -Count 9 -Root (Get-SharedPoolRoot)) }
                    if ($others -eq 0 -or ((Get-Date) - $emptySince).TotalSeconds -gt 120) { break }
                }
            }
            Start-Sleep -Milliseconds 250
        }
        Invoke-ScenarioQueue -Jobs $Jobs -Parallel 1
    } finally {
        Remove-Item $request -Force -ErrorAction SilentlyContinue
    }
}
