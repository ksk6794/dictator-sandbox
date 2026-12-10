# A check set (Tools\checks.ps1, SP-3): several tools whose jobs go through one queue that one owner keeps processes for.
# Part of the module Tools\SandboxTools (AQ-30); Tools\common.ps1 loads it.

# The set this process owns, if any (Enter-CheckQueue); none until then.
$script:CheckQueue = $null

# --- One queue for several tools (Tools\checks.ps1; docs/fast-checks.md, SP-3) ---------------------------------------------
# A tool that runs inside a check set starts no engine processes of its own: Invoke-ScenarioBatch hands its jobs to the set's
# queue (SANDBOX_CHECK_QUEUE, a folder under Saved\Queue) and waits for their results; the process that made the queue
# (checks.ps1, or natural.ps1 run alone) keeps up to its number of engine processes on it while its tools
# run. A tool's plan, run and judgement meet at Invoke-ScenarioBatch: what comes before a call is the plan, the call is the
# run, what follows is the judgement, and a tool that calls it again with what it read (the stand's draws again, the grab's
# probes and pulls) asks for another round. A job's file name begins with its simulated length, so that the processes take
# the longest first, whichever tool planned it and when. Alone, outside a set, each tool runs as it always has.

function Enter-CheckQueue {
    # Joins the check set this process runs in (its parent's), or makes one that this process keeps, its owner, with up to
    # $Parallel engine processes (9 at most). Returns the queue's folder.
    param([int]$Parallel = 8)
    if ($env:SANDBOX_CHECK_QUEUE -and (Test-Path (Join-Path $env:SANDBOX_CHECK_QUEUE 'owner.pid'))) {
        return $env:SANDBOX_CHECK_QUEUE
    }
    $queue = Join-Path $RepoRoot ('Saved\Queue\check_' + [guid]::NewGuid().ToString('N').Substring(0, 12))
    New-Item -ItemType Directory -Force (Join-Path $queue 'taken') | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $queue 'owner.pid'), "$PID")
    $env:SANDBOX_CHECK_QUEUE = $queue
    $script:CheckQueue = @{ dir = $queue; parallel = [Math]::Max([Math]::Min($Parallel, 9), 1); processes = (New-Object System.Collections.ArrayList); started = 0; most = 0; note = $null }
    return $queue
}

function Test-CheckQueueOwner {
    return [bool]($script:CheckQueue -and $env:SANDBOX_CHECK_QUEUE -and $script:CheckQueue.dir -eq $env:SANDBOX_CHECK_QUEUE)
}

function Update-CheckQueue {
    # The owner's duty, done every quarter second by whatever loop it waits in: an engine process for every job waiting, up to
    # its number and within the room of the machine (Test-EngineRoom). A process ends when it finds the queue empty; a job
    # that comes later gets a new one. While a tool asks to run a job alone (the suite's second run of a scenario over the step
    # limit, for its timing), no process is started, and the request is granted once every process of the queue has ended.
    if (-not (Test-CheckQueueOwner)) { return }
    $q = $script:CheckQueue
    $alive = @($q.processes | Where-Object { -not $_.HasExited })
    # A request whose process has ended (killed before its own clean-up) is taken away, or the set would wait for good.
    foreach ($stale in @(Get-ChildItem $q.dir -Filter 'alone_*.request' -File -ErrorAction SilentlyContinue)) {
        $asker = 0
        try { $asker = [int]([System.IO.File]::ReadAllText($stale.FullName).Trim()) } catch { }
        if ($asker -gt 0 -and -not (Get-Process -Id $asker -ErrorAction SilentlyContinue)) { Remove-Item $stale.FullName -Force -ErrorAction SilentlyContinue }
    }
    $requests = @(Get-ChildItem $q.dir -Filter 'alone_*.request' -File -ErrorAction SilentlyContinue | Sort-Object Name)
    $grantFile = Join-Path $q.dir 'alone.granted'
    if ($requests.Count -gt 0) {
        $granted = $null
        if (Test-Path $grantFile) { try { $granted = [System.IO.File]::ReadAllText($grantFile).Trim() } catch { } }
        if ($alive.Count -eq 0 -and @($requests | ForEach-Object { $_.BaseName }) -notcontains $granted) {
            # Alone on the machine: no other run either (the bootstrap's sessions beside the set wait for it to end), for two
            # minutes at most, so that another session's long batch cannot hold the set.
            if (-not $q.aloneSince) { $q.aloneSince = Get-Date }
            $others = @(Get-Process -Name 'UnrealEditor-Cmd' -ErrorAction SilentlyContinue).Count
            # A pool's idle processes are asked to give way, or the run waits the whole two minutes beside them.
            if ($others -gt 0 -and (Test-Path (Get-PoolFile))) { [void](Request-PoolYield -Count 9) }
            if ($others -eq 0 -or ((Get-Date) - $q.aloneSince).TotalSeconds -gt 120) {
                [System.IO.File]::WriteAllText($grantFile, $requests[0].BaseName)
                $q.aloneSince = $null
            }
        }
        return
    }
    $q.aloneSince = $null
    if (Test-Path $grantFile) { Remove-Item $grantFile -Force -ErrorAction SilentlyContinue }
    $waiting = @(Get-ChildItem $q.dir -Filter '*.json' -File -ErrorAction SilentlyContinue).Count
    $more = [Math]::Min($q.parallel - $alive.Count, $waiting)
    for ($i = 0; $i -lt $more; $i++) {
        # The processes started in the last 20 s have not taken their memory yet: it is counted as taken.
        $young = @($q.processes | Where-Object { -not $_.HasExited -and ((Get-Date) - $_.StartTime).TotalSeconds -lt 20 }).Count
        $why = Test-EngineRoom -PendingGB (1.7 * $young)
        if ($why) {
            if ($q.note -ne $why) { $q.note = $why; [Console]::Error.WriteLine("QUEUE NOTE: a job of the check set waits for room ($why)") }
            break
        }
        $number = $q.started
        $q.started++
        $arguments = "`"$ProjectFile`" $(Get-QueueArguments $q.dir) -nullrhi -nohmd -DisablePlugins=OpenXR -unattended -nopause -nosplash -nosound -abslog=`"$(Join-Path $q.dir "process_$number.log")`""
        $info = New-Object System.Diagnostics.ProcessStartInfo
        $info.FileName = Get-EditorCmd
        $info.Arguments = $arguments
        $info.WorkingDirectory = $RepoRoot
        $info.UseShellExecute = $false
        $info.CreateNoWindow = $true
        Set-FastStartEnvironment $info
        [void]$q.processes.Add([System.Diagnostics.Process]::Start($info))
        $count = @($q.processes | Where-Object { -not $_.HasExited }).Count
        if ($count -gt $q.most) { $q.most = $count }
    }
}

function Get-CheckQueueFirstJobs {
    # When each tool's first job was taken, by the tool's name in its jobs' names (SANDBOX_CHECK_TOOL): tool -> time. The owner's.
    $first = [ordered]@{}
    if (-not (Test-CheckQueueOwner)) { return $first }
    foreach ($marker in @(Get-ChildItem (Join-Path $script:CheckQueue.dir 'taken') -Filter '*.taken' -File -ErrorAction SilentlyContinue)) {
        if ($marker.Name -match '^\d{6}_\d{4}_(.+)-\d+x\d+\.json\.taken$') {
            $tool = $Matches[1]
            if (-not $first.Contains($tool) -or $marker.CreationTime -lt $first[$tool]) { $first[$tool] = $marker.CreationTime }
        }
    }
    return $first
}

function Wait-CheckChildren {
    # The owner waits for its tools (processes started with Start-Process -PassThru), doing its duty meanwhile.
    param([array]$Children)
    while (@($Children | Where-Object { $_ -and -not $_.HasExited }).Count -gt 0) {
        Update-CheckQueue
        Start-Sleep -Milliseconds 250
    }
}

function Exit-CheckQueue {
    # The owner, when every tool of the set has ended: waits for the processes, keeps the queue's logs if a job was lost or
    # one is left, and leaves the set. Returns what the queue did, or nothing for a process that does not own the queue.
    if (-not (Test-CheckQueueOwner)) { return $null }
    $q = $script:CheckQueue
    foreach ($process in $q.processes) { $process.WaitForExit() }
    $left = @(Get-ChildItem $q.dir -Filter '*.json' -File -ErrorAction SilentlyContinue).Count
    $lost = @(Get-ChildItem $q.dir -Filter 'lost_*.txt' -File -ErrorAction SilentlyContinue).Count
    if ($left -eq 0 -and $lost -eq 0) { Remove-Item $q.dir -Recurse -Force -ErrorAction SilentlyContinue }
    $env:SANDBOX_CHECK_QUEUE = $null
    $script:CheckQueue = $null
    return [ordered]@{ processes = $q.started; most = $q.most; left = $left; lost = $lost; dir = $q.dir }
}

$script:CheckBatch = 0
function Submit-CheckJobs {
    # Invoke-ScenarioBatch inside a check set: the jobs into the set's queue, each file written whole before it can be taken and
    # named by its length (the longest first) and its batch; then waits for every result. A job that its process took and ended
    # without a result is lost (QUEUE WARNING), and never run again in silence. -TimeoutSec: a job with no result after that long is
    # given up as lost, its process left to the set or the pool (0: no limit).
    param([array]$Jobs, [int]$TimeoutSec = 0)
    $script:LastBatchLost = 0
    $deadline = $null
    if ($TimeoutSec -gt 0) { $deadline = (Get-Date).AddSeconds($TimeoutSec) }
    $queue = $env:SANDBOX_CHECK_QUEUE
    $script:CheckBatch++
    $tool = 'tool'
    if ($env:SANDBOX_CHECK_TOOL) { $tool = $env:SANDBOX_CHECK_TOOL -replace '[^A-Za-z0-9_\-]', '' }
    $batch = '{0}-{1}x{2}' -f $tool, $PID, $script:CheckBatch
    # The pool's queue outlives every submitter, and an id comes back: a name of its own for every batch in it.
    if ($script:PoolMode) { $batch += '-' + [guid]::NewGuid().ToString('N').Substring(0, 8) }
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
    $ownerPid = 0
    try { $ownerPid = [int]([System.IO.File]::ReadAllText((Join-Path $queue 'owner.pid')).Trim()) } catch {}
    while (@($mine | Where-Object { -not $_.done -and -not $_.lost }).Count -gt 0) {
        Update-CheckQueue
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
        if (-not (Test-CheckQueueOwner) -and $ownerPid -gt 0 -and -not (Get-Process -Id $ownerPid -ErrorAction SilentlyContinue)) {
            foreach ($item in @($mine | Where-Object { -not $_.done -and -not $_.lost })) { $item.lost = $true }
            Write-Output "QUEUE WARNING: the process that keeps the check set's queue ($ownerPid) has ended"
            break
        }
        # The time is the call's, counted from its start (a job that waited in the shared queue waited within it).
        if ($deadline -and (Get-Date) -gt $deadline) {
            foreach ($item in @($mine | Where-Object { -not $_.done -and -not $_.lost })) {
                $doneMarker = Join-Path $queue "taken\$($item.name).done"
                if (Test-Path $doneMarker) { $item.done = $true; continue }
                # One nobody has taken is taken back, so that no process runs it after its caller has gone; the process of one that
                # was taken is ended, as a queue's processes are past their time (the set or the pool starts another). A process
                # writes the marker after it takes the job's lock: an empty or missing marker of a job whose file is gone is read
                # again for a moment.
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
        if ($script:PoolMode -and (Test-PoolEnding) -and @(Get-PoolAlive (Read-Pool)).Count -eq 0) {
            foreach ($item in @($mine | Where-Object { -not $_.done -and -not $_.lost })) {
                if (Receive-PoolJobBack -Queue $queue -Name $item.name) { $item.back = $true; $item.done = $true }
            }
        }
        # A job whose file is gone with no marker was never taken (a process writes the marker before it moves the file): the queue's
        # folder was removed under it (pool.ps1 -Start). It runs in a process of its own.
        if ($script:PoolMode) {
            foreach ($item in @($mine | Where-Object { -not $_.done -and -not $_.lost })) {
                $marker = Join-Path $queue "taken\$($item.name).taken"
                $file = Join-Path $queue $item.name
                if (-not (Test-Path $file) -and -not (Test-Path $marker)) {
                    Start-Sleep -Milliseconds 100
                    if (-not (Test-Path $file) -and -not (Test-Path $marker)) { $item.back = $true; $item.done = $true }
                }
            }
        }
        Start-Sleep -Milliseconds 250
    }
    $back = @($mine | Where-Object { $_.back })
    if ($back.Count -gt 0) {
        [Console]::Error.WriteLine(("QUEUE NOTE: the pool ended with {0} job(s) of this batch not taken; they run in processes of their own" -f $back.Count))
        $inPool = $env:SANDBOX_CHECK_QUEUE
        $wasPool = $script:PoolMode
        $env:SANDBOX_CHECK_QUEUE = $null
        $script:PoolMode = $false
        # Within what is left of the call's time; what they lose is the call's loss too.
        $left = 0
        if ($deadline) { $left = [int][Math]::Max(1, ($deadline - (Get-Date)).TotalSeconds) }
        $lostBefore = $script:LastBatchLost
        try { Invoke-ScenarioQueue -Jobs @($back | ForEach-Object { $_.job }) -Parallel 8 -TimeoutSec $left } finally { $env:SANDBOX_CHECK_QUEUE = $inPool; $script:PoolMode = $wasPool }
        $script:LastBatchLost = $lostBefore + [int]$script:LastBatchLost
    }
    $lost = @($mine | Where-Object { $_.lost })
    if ($lost.Count -gt 0) {
        Write-Output ("QUEUE WARNING: {0} job(s) of {1} ended without a result; logs kept in {2}" -f $lost.Count, $mine.Count, $queue)
    }
}

$script:AloneCount = 0
function Invoke-AloneInCheckQueue {
    # A run that has to be alone for its timing, inside a check set: asks the owner, waits until every engine process of the
    # set has ended (and every other run of the machine, two minutes at most), runs in a process of its own, and lets the set
    # go on. Each request has a name of its own, so that the grant of an earlier one is never taken for it.
    param([array]$Jobs)
    $queue = $env:SANDBOX_CHECK_QUEUE
    $script:AloneCount++
    $request = Join-Path $queue ('alone_{0}_{1}.request' -f $PID, $script:AloneCount)
    [System.IO.File]::WriteAllText($request, "$PID")
    try {
        $grantFile = Join-Path $queue 'alone.granted'
        while ($true) {
            Update-CheckQueue
            $granted = $null
            if (Test-Path $grantFile) { try { $granted = [System.IO.File]::ReadAllText($grantFile).Trim() } catch { } }
            if ($granted -eq [System.IO.Path]::GetFileNameWithoutExtension($request)) { break }
            Start-Sleep -Milliseconds 250
        }
        $inSet = $env:SANDBOX_CHECK_QUEUE
        $env:SANDBOX_CHECK_QUEUE = $null
        try { Invoke-ScenarioQueue -Jobs $Jobs -Parallel 1 } finally { $env:SANDBOX_CHECK_QUEUE = $inSet }
    } finally {
        Remove-Item $request -Force -ErrorAction SilentlyContinue
    }
}
