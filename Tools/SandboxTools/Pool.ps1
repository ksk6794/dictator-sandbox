# The pool (Tools\pool.ps1, SP-4): engine processes that wait for jobs, its state file, its fingerprint, stopping it.
# Part of the module Tools\SandboxTools (AQ-30); Tools\common.ps1 loads it.

# --- The pool (Tools\pool.ps1; docs/fast-checks.md, SP-4; docs/recon/sp4_plan.md) --------------------------------------------
# Engine processes that wait for jobs after their queue is empty (-ScenarioPoolIdleS, UScenarioBatchSubsystem), on one queue,
# Saved\Pool\queue, with Saved\Pool\pool.json naming them and the fingerprint they were started with. Invoke-ScenarioBatch hands a
# live pool with today's fingerprint its headless jobs, as a tool in a check set hands the set's queue its jobs (Submit-CheckJobs),
# and tops the pool up while its jobs wait. Nothing of it runs unless Tools\pool.ps1 -Start has started a pool; SANDBOX_NO_POOL=1
# ignores a running one.

$script:PoolMode = $false

function Get-PoolDir { return (Join-Path $RepoRoot 'Saved\Pool\queue') }
function Get-PoolFile { return (Join-Path $RepoRoot 'Saved\Pool\pool.json') }

function Get-PoolPrint {
    # What a pool's process reads once at its start and a job then depends on: the project's DLLs, the engine's settings, the
    # warm-up, the assets kept and the motion library, the pose database. One hash of their names, sizes and times. Not in it: the
    # content's assets (gen-assets.ps1 and bake-lighting.ps1 stop the pool, and so, by Stop-PoolForContent, do the tools that write
    # the character, its face, hair and clothes and the fetch scripts when they copy), the engine's own build and the .uproject.
    $parts = New-Object System.Collections.ArrayList
    $files = @()
    $files += @(Get-ChildItem (Join-Path $RepoRoot 'Binaries\Win64') -Filter '*.dll' -File -ErrorAction SilentlyContinue)
    $files += @(Get-ChildItem (Join-Path $RepoRoot 'Config') -Filter '*.ini' -File -ErrorAction SilentlyContinue)
    foreach ($relative in @('Tools\batch_warmup.json', 'Tools\batch_keep.json', 'Specs\motion_library.json', 'Saved\PosePrior\prior.bin')) {
        $full = Join-Path $RepoRoot $relative
        if (Test-Path $full) { $files += Get-Item $full }
    }
    foreach ($file in @($files | Sort-Object FullName)) { [void]$parts.Add(('{0}|{1}|{2}' -f $file.FullName, $file.Length, $file.LastWriteTimeUtc.Ticks)) }
    $sha = [System.Security.Cryptography.SHA256]::Create()
    $bytes = $sha.ComputeHash([System.Text.Encoding]::UTF8.GetBytes(($parts -join "`n")))
    return (($bytes | Select-Object -First 8 | ForEach-Object { $_.ToString('x2') }) -join '')
}

function Read-Pool {
    # The pool's state, or nothing when there is no pool. A file that cannot be read now (gone since Test-Path: the pool stopping
    # deletes it; or being replaced by Write-Pool) is no pool, as it always was. A file that was read and does not read as the pool's
    # (Write-Pool writes it whole, so the pool did not leave it half written) is an error, not a pool that is not there (AQ-30): the
    # tool stops and says where it is.
    $file = Get-PoolFile
    if (-not (Test-Path $file)) { return $null }
    $text = $null
    try { $text = [System.IO.File]::ReadAllText($file) } catch { return $null }
    $pool = $null
    try { $pool = $text | ConvertFrom-Json } catch { $pool = $null }
    if (-not $pool -or -not ($pool.PSObject.Properties.Name -contains 'processes')) {
        throw "the pool's state file does not read as the pool's: $file (delete it once no engine process of the pool runs: Tools\pool.ps1 -Status lists them)"
    }
    return $pool
}

function Lock-Pool {
    # The pool's file is read, changed and written by several tools at once (pool.ps1, submitters topping the pool up, Stop-Pool):
    # each holds this lock file open alone for that time, 30 s at most. Dispose the returned stream to let go.
    $path = Join-Path $RepoRoot 'Saved\Pool\pool.lock'
    New-Item -ItemType Directory -Force (Split-Path $path) | Out-Null
    $deadline = (Get-Date).AddSeconds(30)
    while ($true) {
        try { return [System.IO.File]::Open($path, [System.IO.FileMode]::OpenOrCreate, [System.IO.FileAccess]::ReadWrite, [System.IO.FileShare]::None) }
        catch {
            if ((Get-Date) -gt $deadline) { throw "the pool's lock ($path) was held for 30 s" }
            Start-Sleep -Milliseconds 50
        }
    }
}

function Write-Pool {
    # Whole: written beside it and put in its place in one step (File.Replace; a move onto it deletes it first), so that a process
    # reading it never finds it missing or half written. A reader holding it open for a moment makes the replace wait. Under Lock-Pool.
    param($Pool)
    $file = Get-PoolFile
    $part = "$file.$PID.part"
    [System.IO.File]::WriteAllText($part, ($Pool | ConvertTo-Json -Depth 4), (New-Object System.Text.UTF8Encoding($false)))
    for ($try = 0; $try -lt 40; $try++) {
        try {
            if (Test-Path $file) { [System.IO.File]::Replace($part, $file, [NullString]::Value) } else { [System.IO.File]::Move($part, $file) }
            return
        } catch { Start-Sleep -Milliseconds 25 }
    }
    throw "the pool's file could not be replaced ($file)"
}

function Get-PoolAlive {
    # The pool's processes that still run, as pool.json names them ({ id, start }): by id, name and start time, since an id can be
    # another program's by now.
    param($Pool)
    if (-not $Pool) { return @() }
    $alive = @()
    foreach ($entry in @($Pool.processes)) {
        if (-not $entry -or -not $entry.id) { continue }
        $process = Get-Process -Id ([int]$entry.id) -ErrorAction SilentlyContinue
        if (-not $process -or $process.ProcessName -notlike 'UnrealEditor*') { continue }
        $start = $null
        try { $start = $process.StartTime } catch { }
        if ($start -and $entry.start -and [Math]::Abs(($start - [datetime]$entry.start).TotalSeconds) -gt 1.0) { continue }
        $alive += $entry
    }
    return $alive
}

function Get-PoolOpenJobs {
    # The ids of the processes that hold a job of the pool not yet done: an engine process that still runs and was started before
    # it wrote the marker (a job whose process ended without it is lost, not open, whatever program has its id by now).
    $open = @()
    foreach ($marker in @(Get-ChildItem (Join-Path (Get-PoolDir) 'taken') -Filter '*.taken' -File -ErrorAction SilentlyContinue)) {
        if (Test-Path ($marker.FullName -replace '\.taken$', '.done')) { continue }
        $holder = 0
        try { $holder = [int]([System.IO.File]::ReadAllText($marker.FullName).Trim()) } catch { }
        if ($holder -le 0) { continue }
        $process = Get-Process -Id $holder -ErrorAction SilentlyContinue
        if (-not $process -or $process.ProcessName -notlike 'UnrealEditor*') { continue }
        $start = $null
        try { $start = $process.StartTime } catch { }
        if ($start -and $start -gt $marker.CreationTime.AddSeconds(1)) { continue }
        $open += $holder
    }
    return $open
}

function Receive-PoolJobBack {
    # Takes a job of the pool back from its queue as a process takes one (UScenarioBatchSubsystem::TakeJob): under the job's lock file,
    # only if no process has written its marker; the marker then names no process (0) and the job's file is removed. True if taken.
    param([string]$Queue, [string]$Name)
    $taken = Join-Path $Queue 'taken'
    $marker = Join-Path $taken "$Name.taken"
    $file = Join-Path $Queue $Name
    if ((Test-Path $marker) -or -not (Test-Path $file)) { return $false }
    $lock = $null
    try { $lock = [System.IO.File]::Open((Join-Path $taken "$Name.lock"), [System.IO.FileMode]::OpenOrCreate, [System.IO.FileAccess]::Write, [System.IO.FileShare]::None) } catch { return $false }
    try {
        if (Test-Path $marker) { return $false }
        [System.IO.File]::WriteAllText($marker, '0')
    } finally { $lock.Dispose() }
    try { Remove-Item $file -Force -ErrorAction Stop } catch { }
    return $true
}

function Test-PoolEnding {
    # The pool takes no new batches: told to stop, draining for a stop, or its file gone.
    $dir = Get-PoolDir
    return [bool]((Test-Path (Join-Path $dir 'stop')) -or (Test-Path (Join-Path $dir 'draining')) -or -not (Test-Path (Get-PoolFile)))
}

function Get-LivePool {
    # The pool's queue when a pool runs with today's fingerprint and takes batches, or nothing. A pool with another fingerprint (the
    # settings or the build changed under it) is told to stop. Not with SANDBOX_NO_POOL=1, nor with SANDBOX_SEPARATE_PROCESSES=1
    # (every job its own process: handed to a pool, scenario.ps1 would hand itself to itself).
    if ($env:SANDBOX_NO_POOL -eq '1' -or $env:SANDBOX_SEPARATE_PROCESSES -eq '1') { return $null }
    $pool = Read-Pool
    if (-not $pool) { return $null }
    $dir = Get-PoolDir
    if (Test-PoolEnding) { return $null }
    if (@(Get-PoolAlive $pool).Count -eq 0) { return $null }
    if ($pool.print -ne (Get-PoolPrint)) {
        [System.IO.File]::WriteAllText((Join-Path $dir 'stop'), 'the fingerprint changed')
        [Console]::Error.WriteLine('QUEUE NOTE: the pool was started on another build or settings and is told to stop')
        return $null
    }
    return $dir
}

function Start-PoolProcess {
    param($Pool)
    $dir = Get-PoolDir
    $number = [int]$Pool.started
    $arguments = "`"$ProjectFile`" $(Get-QueueArguments $dir) -ScenarioPoolIdleS=$([int]$Pool.idle_s) -ScenarioPoolPrint=$($Pool.print) -nullrhi -nohmd -DisablePlugins=OpenXR -unattended -nopause -nosplash -nosound -abslog=`"$(Join-Path $dir "process_$number.log")`""
    # Started through the shell, which hands the process none of this one's handles: started as the queues' processes are, it held
    # the output of whoever started it (a call with its output redirected, `pool.ps1 -Start *> file`) open until it exited, minutes
    # later. Its environment is this one's, with the platform check left out for its start (Set-FastStartEnvironment).
    $previous = $env:UE_SKIP_UBT_SDK_SETUP
    $env:UE_SKIP_UBT_SDK_SETUP = '1'
    try {
        $process = Start-Process -FilePath (Get-EditorCmd) -ArgumentList $arguments -WorkingDirectory $RepoRoot -WindowStyle Hidden -PassThru
    } finally {
        if ($null -eq $previous) { Remove-Item Env:\UE_SKIP_UBT_SDK_SETUP -ErrorAction SilentlyContinue } else { $env:UE_SKIP_UBT_SDK_SETUP = $previous }
    }
    $start = $null
    try { $start = $process.StartTime.ToString('o') } catch { }
    $Pool.started = $number + 1
    $Pool.processes = @(@(Get-PoolAlive $Pool) + [pscustomobject]@{ id = $process.Id; start = $start })
    return $process
}

function Update-Pool {
    # While a batch waits in the pool: a process for every waiting job, up to the pool's number and within the room of the machine;
    # none once the pool is ending.
    if (-not $script:PoolMode -or (Test-PoolEnding)) { return }
    $waiting = @(Get-ChildItem (Get-PoolDir) -Filter '*.json' -File -ErrorAction SilentlyContinue).Count
    if ($waiting -eq 0) { return }
    $pool = Read-Pool
    if (-not $pool -or (@(Get-PoolAlive $pool).Count -ge [int]$pool.parallel)) { return }
    # A failure here (the lock held by a stuck tool, the file not replaced) is said and the batch waits on: it never ends the tool.
    try {
        $lock = Lock-Pool
        try {
            $pool = Read-Pool
            if (-not $pool -or (Test-PoolEnding)) { return }
            $alive = @(Get-PoolAlive $pool)
            $more = [Math]::Min([int]$pool.parallel - $alive.Count, $waiting)
            if ($more -le 0) { return }
            $pool.processes = $alive
            # The pool's processes started in the last 20 s, by this call or an earlier one, have not taken their memory yet: it is
            # counted as taken, as the check set's queue counts its own (Update-CheckQueue).
            $young = @($alive | Where-Object { $_.start -and ((Get-Date) - [datetime]$_.start).TotalSeconds -lt 20 }).Count
            for ($i = 0; $i -lt $more; $i++) {
                # Each start looks again: a stop that began meanwhile (Stop-Pool's draining) gets no new process.
                if ((Test-PoolEnding) -or (Test-EngineRoom -PendingGB (1.7 * ($young + $i)) -NoYield)) { break }
                [void](Start-PoolProcess $pool)
                Write-Pool $pool
            }
        } finally { $lock.Dispose() }
    } catch { [Console]::Error.WriteLine("QUEUE NOTE: the pool could not be topped up ($($_.Exception.Message))") }
}

function Request-PoolYield {
    # Another start needs room: one of the pool's idle processes (no job of it in hand) is asked to exit, unless one already is.
    # Returns how many are asked and still run.
    param([int]$Count = 1)
    $pool = Read-Pool
    if (-not $pool) { return 0 }
    $dir = Get-PoolDir
    $busy = @(Get-PoolOpenJobs)
    $asked = 0
    foreach ($entry in @(Get-PoolAlive $pool)) {
        $id = [int]$entry.id
        if ($busy -contains $id) { continue }
        $yield = Join-Path $dir "yield_$id"
        if (Test-Path $yield) { $asked++; continue }
        if ($asked -ge $Count) { continue }
        try { [System.IO.File]::WriteAllText($yield, "$PID"); $asked++ } catch { }
    }
    return $asked
}

function Stop-Pool {
    # Takes no new batches (draining), waits until the jobs in the pool are done (5 minutes at most, then refuses and lets the pool go
    # on: a batch of another session is not ended), tells the processes to stop and waits for them (30 s, then refuses: they would
    # hold the DLLs). Returns nothing when there is no pool or it stopped, or why it did not.
    param([int]$WaitS = 300)
    $file = Get-PoolFile
    if (-not (Test-Path $file)) { return $null }
    try { return (Stop-PoolNow -WaitS $WaitS) } catch { return "the stop failed: $($_.Exception.Message)" }
}

function Stop-PoolForContent {
    # A tool about to write the content's assets (the character, its face, hair and clothes, a fetched clip) stops the pool first,
    # as gen-assets.ps1 and bake-lighting.ps1 do: a pool's process keeps the assets of Tools\batch_keep.json loaded for its life, and
    # a later run from it would take the character as it was (the documents' audit of 7 December 2026). Ends the script with
    # "<Verdict> ERROR" when the pool does not stop; a second call finds no pool and returns at once.
    param([string]$Verdict)
    $why = Stop-Pool
    if ($why) { Write-Output "$Verdict ERROR: the pool did not stop: $why (Tools\pool.ps1 -Status)"; exit 1 }
}

function Stop-PoolNow {
    # Stop-Pool's work; what it throws, Stop-Pool says.
    param([int]$WaitS)
    $file = Get-PoolFile
    $dir = Get-PoolDir
    New-Item -ItemType Directory -Force $dir | Out-Null
    $draining = Join-Path $dir 'draining'
    [System.IO.File]::WriteAllText($draining, "$PID")
    # A top-up under way (Update-Pool holds the lock while it starts processes) ends before the processes are counted. A lock that
    # cannot be had leaves the pool as it was, taking batches again.
    try { $barrier = Lock-Pool } catch {
        # Taken away only if it is this stop's: another stop under way keeps the pool draining.
        $writer = ''
        try { $writer = [System.IO.File]::ReadAllText($draining).Trim() } catch {}
        if ($writer -eq "$PID") { Remove-Item $draining -Force -ErrorAction SilentlyContinue }
        throw
    }
    $barrier.Dispose()
    $deadline = (Get-Date).AddSeconds($WaitS)
    while ($true) {
        if (@(Get-PoolAlive (Read-Pool)).Count -eq 0) { break }
        $waiting = @(Get-ChildItem $dir -Filter '*.json' -File -ErrorAction SilentlyContinue).Count
        $open = @(Get-PoolOpenJobs).Count
        if ($waiting -eq 0 -and $open -eq 0) { break }
        if ((Get-Date) -gt $deadline) {
            # Taken away only if it is this stop's, as on a failed lock above.
            $writer = ''
            try { $writer = [System.IO.File]::ReadAllText($draining).Trim() } catch {}
            if ($writer -eq "$PID") { Remove-Item $draining -Force -ErrorAction SilentlyContinue }
            return "the pool still has $waiting job(s) waiting and $open running after $WaitS s"
        }
        Start-Sleep -Milliseconds 500
    }
    [System.IO.File]::WriteAllText((Join-Path $dir 'stop'), "$PID")
    $deadline = (Get-Date).AddSeconds(30)
    while (@(Get-PoolAlive (Read-Pool)).Count -gt 0 -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 250 }
    $still = @(Get-PoolAlive (Read-Pool))
    if ($still.Count -gt 0) { return ('its process(es) {0} still run 30 s after the stop' -f (($still | ForEach-Object { $_.id }) -join ', ')) }
    $lock = Lock-Pool
    try {
        # Looked at again under the lock: no process of it may be left to hold the DLLs.
        $still = @(Get-PoolAlive (Read-Pool))
        if ($still.Count -gt 0) { return ('its process(es) {0} still run after the stop' -f (($still | ForEach-Object { $_.id }) -join ', ')) }
        Remove-Item $file -Force -ErrorAction SilentlyContinue
        Remove-Item $draining, (Join-Path $dir 'stop') -Force -ErrorAction SilentlyContinue
    } finally { $lock.Dispose() }
    return $null
}
