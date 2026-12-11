# Room on the machine: memory, other engine processes, the gate that holds every tool while it runs.
# Part of the module Tools\SandboxTools (AQ-30); Tools\common.ps1 loads it.

function Test-EngineRoom {
    # Why one more engine process may not start now, or nothing if it may: at most 9 on the machine, and every start leaves
    # 1.5 GB free (a process takes 1.7 GB at its peak, 2.5 GB rendered: docs/testing.md, "Faster checks, stage 1"). Every
    # launcher of runs, tests and sessions asks it (Invoke-Editor, Invoke-ScenarioQueue, a pool's top-up).
    # -PendingGB: memory that processes the caller has just started will still take. The count is not shared between launchers
    # that start at the same instant; each counts what it has started itself.
    # A pool's idle processes give way to a start that has no room (Request-PoolYield), but not to the pool's own (-NoYield).
    param([double]$NeedGB = 1.8, [double]$PendingGB = 0, [switch]$NoYield)
    $engines = @(Get-EngineProcesses).Count
    if ($engines -ge 9) {
        if (-not $NoYield) { [void](Request-PoolYield) }
        return "$engines engine processes run on the machine, 9 at most"
    }
    $free = Get-FreeMemoryGB
    if ($free - $PendingGB - $NeedGB -lt 1.5) {
        if (-not $NoYield) { [void](Request-PoolYield) }
        return ('{0:N1} GB of memory free, {1:N1} GB of it still to be taken by processes just started, {2:N1} GB needed' -f $free, $PendingGB, ($NeedGB + 1.5))
    }
    return $null
}

function Get-RunningGate {
    # The gate that runs now (Tools\gate.ps1; AQ-28), as its Saved\Gate\running.json says ({ pid, start, commit, mode }), or nothing:
    # a file whose process has ended, or whose id is another process's by now, is no gate.
    $file = Join-Path $RepoRoot 'Saved\Gate\running.json'
    if (-not (Test-Path $file)) { return $null }
    $gate = $null
    try { $gate = Get-Content $file -Raw | ConvertFrom-Json } catch { return $null }
    if (-not $gate -or -not $gate.pid) { return $null }
    $process = Get-Process -Id ([int]$gate.pid) -ErrorAction SilentlyContinue
    if (-not $process) { return $null }
    $start = $null
    try { $start = $process.StartTime } catch { }
    if ($start -and $gate.start -and [Math]::Abs(($start - [datetime]$gate.start).TotalSeconds) -gt 1.0) { return $null }
    return $gate
}

function Wait-Gate {
    # Waits while a gate runs (a minute for a commit's check, about ten for the night's), and says so once, on the error stream; the
    # gate's own runs do not wait (SANDBOX_GATE). Its runs would otherwise share the machine with this one, its build hold the
    # module DLLs this one's engine has open, and timed figures read longer.
    param([string]$What = 'this run')
    if ($env:SANDBOX_GATE -eq '1') { return }
    $said = $false
    while ($true) {
        $gate = Get-RunningGate
        if (-not $gate) { return }
        if (-not $said) { [Console]::Error.WriteLine("GATE NOTE: $What waits for the gate's $($gate.mode) check of $(([string]$gate.commit).Substring(0, 7)) to end (Tools\gate.ps1 -Status)"); $said = $true }
        Start-Sleep -Seconds 2
    }
}

function Wait-EngineRoom {
    # Waits until one more engine process may start, and says so once if it has to wait (on the error stream, so that a tool's
    # first line stays its verdict). A gate that runs is waited for first (Wait-Gate).
    param([double]$NeedGB = 1.8, [string]$What = 'an engine process')
    Wait-Gate -What $What
    $said = $null
    while ($true) {
        $why = Test-EngineRoom -NeedGB $NeedGB
        if (-not $why) { return }
        if ($said -ne $why) { [Console]::Error.WriteLine("QUEUE NOTE: $What waits for room ($why)"); $said = $why }
        Start-Sleep -Milliseconds 500
    }
}

function Get-EngineProcesses {
    # The engine processes running on this machine (the project's runs, tests and sessions, another session's, the owner's
    # editor, the cooked game's: DictatorSandbox*): Id, name and start time.
    return @(Get-Process -Name 'UnrealEditor*', 'DictatorSandbox*' -ErrorAction SilentlyContinue | ForEach-Object {
        $start = $null
        try { $start = $_.StartTime } catch { }
        [pscustomobject]@{ Id = $_.Id; Name = $_.ProcessName; StartTime = $start }
    })
}

function Get-FreeMemoryGB {
    # The machine's available physical memory, GB (GlobalMemoryStatusEx; a tenth of a second faster than asking CIM, which every
    # start of an engine process pays: Test-EngineRoom).
    Add-Type -AssemblyName Microsoft.VisualBasic
    return [Math]::Round([double](New-Object Microsoft.VisualBasic.Devices.ComputerInfo).AvailablePhysicalMemory / 1GB, 2)
}
