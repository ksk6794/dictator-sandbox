# The gate on every commit (AQ-28 of docs/architecture-audit.md; decision 543): the commit the working tree is at, checked, its
# verdict written beside its id, and each night the whole of the checks.
#   powershell -ExecutionPolicy Bypass -File Tools\gate.ps1             the commit check of HEAD now: the build, the unit tests,
#                                                                       the smoke tier, the documents' check, the Python
#                                                                       scripts' (Tools\check-python.ps1) and the scenarios'
#                                                                       tunes (Tools\check-scenarios.ps1)
#   ... -Night                                                          the night's check: the build, the unit tests, the check
#                                                                       set (the whole suite, the push matrix, the knockdowns,
#                                                                       the stand and its three seeds, the compliance table, the
#                                                                       grab's pulls, the documents) and the cleaning of Saved
#   ... -Queue                                                          what the scheduler's task calls every 10 minutes: the
#                                                                       night's check between 04:00 and 08:00 once a night, or
#                                                                       else HEAD's check if HEAD has no verdict yet; each only
#                                                                       when the machine is quiet (below), else nothing
#   ... -Status                                                         the task, the latest verdict and what waits
#   ... -Install / -Uninstall                                           the scheduler's task of the user's own (no administrator)
# Quiet: no engine process, no build (UnrealBuildTool, cl, link, MSBuild), no SteamVR (vrserver, vrcompositor), no Unreal
# Insights, Blender or ffmpeg, for -QuietS (60 s) on end; for the night's check also none for 30 minutes before, as the task's
# earlier calls saw (a session at work pauses between its runs). A commit check also waits while tracked files differ from HEAD
# (a session in the middle of a change, whose half-made code would fail the build), unless that commit has waited 3 hours: it is
# then checked with the files named in its verdict.
# While a gate runs, the tools that start an engine process or a build wait for it (Wait-Gate in Tools\common.ps1); the gate's
# own runs do not (SANDBOX_GATE), and go to no pool a person started (SANDBOX_NO_POOL): to pools of their own (AQ-30). The smoke tier and the check set write into folders of
# their own (Saved\Suites\gate_smoke, Saved\Checks\gate_night), never into the latest suite a baseline is made of.
# Writes Saved\Gate\commits\<id>.json (and every commit since the last checked one, which the check of the newest covers),
# Saved\Gate\nights\<date>.json, Saved\Gate\latest.json, one line a run in Saved\Gate\gate.log, what each step printed under
# Saved\Gate\runs. Prints GATE OK, GATE FAIL or GATE ERROR first (with -Queue, GATE WAITING or GATE IDLE when it ran nothing).
# Exit code: 0 passed (or nothing to do), 1 a step failed, 2 the gate could not run.
param(
    [switch]$Night,
    [switch]$Queue,
    [switch]$Status,
    [switch]$Install,
    [switch]$Uninstall,
    [int]$QuietS = 60
)
. "$PSScriptRoot\common.ps1"

$gateRoot = Join-Path $RepoRoot 'Saved\Gate'
$commitRoot = Join-Path $gateRoot 'commits'
$nightRoot = Join-Path $gateRoot 'nights'
$seenFile = Join-Path $gateRoot 'seen.json'
$logFile = Join-Path $gateRoot 'gate.log'
$taskName = 'DictatorSandbox gate'
# Fixed by decision 543: the task's period, the night's window and how long a session's pause must be before the night's check.
$periodMinutes = 10
$nightFromHour = 4
$nightToHour = 8
$nightQuietMinutes = 30
# A commit whose tree has stayed changed this long is checked with its changes named (a second session may keep files open for hours).
$dirtyWaitHours = 3
New-Item -ItemType Directory -Force $commitRoot, $nightRoot | Out-Null

function Add-GateLog([string]$Text) {
    [System.IO.File]::AppendAllText($logFile, ('{0:yyyy-MM-dd HH:mm:ss} {1}' -f (Get-Date), $Text) + [Environment]::NewLine)
}

function Get-Busy {
    # What on the machine says a person or a session is at work, as names; nothing when it is quiet.
    $names = @('UnrealEditor*', 'UnrealBuildTool', 'UnrealInsights', 'cl', 'link', 'MSBuild', 'vrserver', 'vrcompositor', 'blender', 'ffmpeg')
    $busy = @()
    foreach ($name in $names) {
        $found = @(Get-Process -Name $name -ErrorAction SilentlyContinue)
        if ($found.Count -gt 0) { $busy += "$($found[0].ProcessName) ($($found.Count))" }
    }
    # UnrealBuildTool runs as a dotnet process.
    $dotnet = @(Get-CimInstance Win32_Process -Filter "Name = 'dotnet.exe'" -ErrorAction SilentlyContinue | Where-Object { $_.CommandLine -like '*UnrealBuildTool*' })
    if ($dotnet.Count -gt 0) { $busy += 'UnrealBuildTool (dotnet)' }
    return $busy
}

function Read-Seen {
    $seen = Read-JsonFile $seenFile
    $state = [ordered]@{ last_busy = $null; last_reason = ''; waiting = [ordered]@{} }
    if ($seen) {
        $state.last_busy = $seen.last_busy
        $state.last_reason = [string]$seen.last_reason
        if ($seen.waiting) { foreach ($p in $seen.waiting.PSObject.Properties) { $state.waiting[$p.Name] = $p.Value } }
    }
    return $state
}

function Invoke-Git {
    # git's lines of output; its warnings (the line endings' "LF will be replaced") are not errors of the gate.
    $previous = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try { return @(& git -c core.safecrlf=false -C $RepoRoot @args 2>$null | ForEach-Object { "$_" } | Where-Object { $_ }) }
    finally { $ErrorActionPreference = $previous }
}

function Get-TreeChanges {
    # Tracked files whose content differs from HEAD, and new files where code and data live (git diff by content: a file whose
    # stat alone changed is not named).
    $changed = @(Invoke-Git diff --name-only HEAD)
    $new = @(Invoke-Git ls-files --others --exclude-standard -- Source Tools Config Scenarios Specs)
    return @($changed + $new)
}

function Write-Verdict([string]$File, $Verdict) { Write-JsonFile $File $Verdict }

if ($Install) {
    # One task of the user's own, run only while the user is logged on (no password kept, no administrator); every 10 minutes
    # from now on, a second call while one runs is not started. conhost --headless: no window comes up every 10 minutes.
    $script = Join-Path $PSScriptRoot 'gate.ps1'
    $arguments = "--headless powershell.exe -NoProfile -ExecutionPolicy Bypass -File `"$script`" -Queue"
    $action = New-ScheduledTaskAction -Execute 'conhost.exe' -Argument $arguments -WorkingDirectory $RepoRoot
    $trigger = New-ScheduledTaskTrigger -Once -At (Get-Date).AddMinutes(1) -RepetitionInterval (New-TimeSpan -Minutes $periodMinutes)
    $settings = New-ScheduledTaskSettingsSet -MultipleInstances IgnoreNew -StartWhenAvailable -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -ExecutionTimeLimit (New-TimeSpan -Hours 3)
    $principal = New-ScheduledTaskPrincipal -UserId ([System.Security.Principal.WindowsIdentity]::GetCurrent().Name) -LogonType Interactive -RunLevel Limited
    try {
        Register-ScheduledTask -TaskName $taskName -Action $action -Trigger $trigger -Settings $settings -Principal $principal -Description 'Checks each commit of the repository (Tools\gate.ps1 -Queue; AQ-28, decision 543)' -Force -ErrorAction Stop | Out-Null
    } catch {
        Write-Output "GATE ERROR: the task was not registered: $($_.Exception.Message)"
        exit 2
    }
    Add-GateLog "task '$taskName' registered, every $periodMinutes minutes"
    Write-Output "GATE OK: the task '$taskName' is registered, every $periodMinutes minutes while the user is logged on; Tools\gate.ps1 -Uninstall removes it"
    exit 0
}
if ($Uninstall) {
    $task = Get-ScheduledTask -TaskName $taskName -ErrorAction SilentlyContinue
    if (-not $task) { Write-Output "GATE OK: there is no task '$taskName'"; exit 0 }
    Unregister-ScheduledTask -TaskName $taskName -Confirm:$false
    Add-GateLog "task '$taskName' removed"
    Write-Output "GATE OK: the task '$taskName' is removed"
    exit 0
}

$head = [string]((Invoke-Git rev-parse HEAD) | Select-Object -First 1)
$branch = [string]((Invoke-Git rev-parse --abbrev-ref HEAD) | Select-Object -First 1)

if ($Status) {
    $task = Get-ScheduledTask -TaskName $taskName -ErrorAction SilentlyContinue
    $taskLine = 'no task registered (Tools\gate.ps1 -Install)'
    if ($task) {
        $info = Get-ScheduledTaskInfo -TaskName $taskName
        $taskLine = "task '$taskName' $($task.State), last run $($info.LastRunTime) (result $($info.LastTaskResult)), next $($info.NextRunTime)"
    }
    $latest = Read-JsonFile (Join-Path $gateRoot 'latest.json')
    $headVerdict = Read-JsonFile (Join-Path $commitRoot "$head.json")
    $running = Get-RunningGate
    Write-Output "GATE STATUS: $taskLine"
    if ($running) { Write-Output "  running: $($running.mode) of $($running.commit), since $($running.start)" }
    if ($latest) { Write-Output "  latest: $($latest.verdict_line)" }
    if ($headVerdict) { Write-Output "  HEAD $($head.Substring(0, 7)): $($headVerdict.verdict) (checked at $($headVerdict.checked_at.Substring(0, 7)), $($headVerdict.mode))" }
    else { Write-Output "  HEAD $($head.Substring(0, 7)): no verdict yet" }
    $seen = Read-Seen
    if ($seen.last_reason) { Write-Output "  the task's last word: $($seen.last_reason)" }
    exit 0
}

if ($Queue) {
    # The task's call: decide whether there is anything to do and whether the machine is quiet enough to do it.
    $seen = Read-Seen
    $now = Get-Date
    $busy = @(Get-Busy)
    if ($busy.Count -gt 0) { $seen.last_busy = $now.ToString('o') }
    $tonight = $now.ToString('yyyy-MM-dd')
    $nightDue = $now.Hour -ge $nightFromHour -and $now.Hour -lt $nightToHour -and -not (Test-Path (Join-Path $nightRoot "$tonight.json"))
    $headDue = -not (Test-Path (Join-Path $commitRoot "$head.json"))
    $reason = ''
    $mode = $null
    if (Get-RunningGate) { $reason = 'a gate is running' }
    elseif ($branch -ne 'main') { $reason = "the working tree is on '$branch', not main" }
    elseif (-not $nightDue -and -not $headDue) { $reason = '' }
    elseif ($busy.Count -gt 0) { $reason = "busy: $($busy -join ', ')" }
    elseif ($nightDue -and $seen.last_busy -and ($now - [datetime]$seen.last_busy).TotalMinutes -lt $nightQuietMinutes -and -not $headDue) {
        $reason = "the night's check waits for $nightQuietMinutes quiet minutes (busy last at $(([datetime]$seen.last_busy).ToString('HH:mm')))"
    } elseif ($nightDue -and (-not $seen.last_busy -or ($now - [datetime]$seen.last_busy).TotalMinutes -ge $nightQuietMinutes)) {
        $mode = 'night'
    } else {
        $changes = @(Get-TreeChanges)
        if (-not $seen.waiting.Contains($head)) { $seen.waiting[$head] = $now.ToString('o') }
        $waited = ($now - [datetime]$seen.waiting[$head]).TotalHours
        if ($changes.Count -gt 0 -and $waited -lt $dirtyWaitHours) { $reason = "the tree differs from HEAD in $($changes.Count) file(s): $(@($changes | Select-Object -First 3) -join ', ')" }
        else { $mode = 'commit' }
    }
    if ($mode) {
        # Quiet for QuietS on end before it starts: a gap between two runs of a session is not quiet.
        $until = (Get-Date).AddSeconds($QuietS)
        while ((Get-Date) -lt $until) {
            Start-Sleep -Seconds 5
            $busy = @(Get-Busy)
            if ($busy.Count -gt 0) { $seen.last_busy = (Get-Date).ToString('o'); $reason = "busy: $($busy -join ', ')"; $mode = $null; break }
        }
    }
    # Keep only the commits still waiting (the head's).
    foreach ($key in @($seen.waiting.Keys)) { if ($key -ne $head) { $seen.waiting.Remove($key) } }
    if ($reason -ne $seen.last_reason) {
        if ($reason) { Add-GateLog "waiting: $reason" }
        $seen.last_reason = $reason
    }
    Write-JsonFile $seenFile $seen
    if (-not $mode) {
        if ($reason) { Write-Output "GATE WAITING: $reason"; exit 0 }
        Write-Output "GATE IDLE: HEAD $($head.Substring(0, 7)) has its verdict"
        exit 0
    }
    if ($mode -eq 'night') { $Night = [switch]$true }
}

# --- The check itself ---------------------------------------------------------------------------------------------------
$running = Get-RunningGate
if ($running) { Write-Output "GATE ERROR: a gate is running ($($running.mode) of $($running.commit), process $($running.pid))"; exit 2 }
$mode = 'commit'
if ($Night) { $mode = 'night' }
$self = Get-Process -Id $PID
$runningFile = Join-Path $gateRoot 'running.json'
Write-JsonFile $runningFile ([ordered]@{ pid = $PID; start = $self.StartTime.ToString('o'); commit = $head; mode = $mode })

$subject = [string]((Invoke-Git log -1 --format=%s HEAD) | Select-Object -First 1)
$changes = @(Get-TreeChanges)
$started = Get-Date
$stamp = $started.ToString('yyyyMMdd_HHmmss')
$printedRoot = Join-Path $gateRoot "runs\${stamp}_$($head.Substring(0, 7))_$mode"
New-Item -ItemType Directory -Force $printedRoot | Out-Null

$steps = @(
    @{ name = 'build'; script = 'build.ps1'; arguments = @(); verdict = '^BUILD '; stopOnFail = $true },
    @{ name = 'test'; script = 'test.ps1'; arguments = @(); verdict = '^TESTS ' }
)
if ($Night) {
    $steps += @{ name = 'checks'; script = 'checks.ps1'; arguments = @('-What', 'suite,matrix,knockdowns,stand,seeds,compliance,grabs,links', '-Label', 'gate_night'); verdict = '^CHECKS ' }
    # Once a week, on Sunday's night: the cooked Development game against the editor on the smoke tier (AQ-23, decision 562).
    if ($started.DayOfWeek -eq [System.DayOfWeek]::Sunday) {
        $steps += @{ name = 'pack'; script = 'pack-check.ps1'; arguments = @('-Label', 'gate_week'); verdict = '^PACK ' }
    }
    # Three days kept, not one: films that wait for the owner's look stay; no network from a task without a window (-NoLfs).
    $steps += @{ name = 'clean'; script = 'clean-saved.ps1'; arguments = @('-Hours', '72', '-NoLfs'); verdict = '^CLEAN '; warnOnly = $true }
} else {
    $steps += @{ name = 'smoke'; script = 'suite.ps1'; arguments = @('-Tier', 'smoke', '-Label', 'gate_smoke', '-Parallel', '4'); verdict = '^SUITE ' }
    $steps += @{ name = 'links'; script = 'check-links.ps1'; arguments = @(); verdict = '^LINKS ' }
    $steps += @{ name = 'python'; script = 'check-python.ps1'; arguments = @(); verdict = '^PYTHON ' }
    $steps += @{ name = 'scenarios'; script = 'check-scenarios.ps1'; arguments = @(); verdict = '^SCENARIOS ' }
}

$results = @()
$failed = @()
$warned = @()
$env:SANDBOX_GATE = '1'
$env:SANDBOX_NO_POOL = '1'
try {
    foreach ($step in $steps) {
        $stepStart = Get-Date
        # A step's notes on its error stream (QUEUE NOTE and the like) are kept with what it printed, not taken for the gate's errors.
        $ErrorActionPreference = 'Continue'
        $lines = @(& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot $step.script) @($step.arguments) 2>&1 | ForEach-Object { "$_" })
        $code = $LASTEXITCODE
        $ErrorActionPreference = 'Stop'
        $seconds = [Math]::Round(((Get-Date) - $stepStart).TotalSeconds, 1)
        [System.IO.File]::WriteAllLines((Join-Path $printedRoot "$($step.name).txt"), [string[]]$lines)
        $verdictLine = @($lines | Where-Object { $_ -match $step.verdict } | Select-Object -First 1)
        if ($verdictLine.Count -eq 0) { $verdictLine = @($lines | Select-Object -First 1) }
        $line = ''
        if ($verdictLine.Count -gt 0) { $line = [string]$verdictLine[0] }
        $results += [ordered]@{ name = $step.name; exit_code = $code; seconds = $seconds; verdict_line = $line }
        if ($code -ne 0) {
            if ($step.warnOnly) { $warned += $step.name } else { $failed += $step.name }
            if ($step.stopOnFail) { break }
        }
    }
} finally {
    Remove-Item Env:\SANDBOX_GATE -ErrorAction SilentlyContinue
    Remove-Item Env:\SANDBOX_NO_POOL -ErrorAction SilentlyContinue
    Remove-Item $runningFile -Force -ErrorAction SilentlyContinue
}

$seconds = [Math]::Round(((Get-Date) - $started).TotalSeconds, 0)
$verdict = 'ok'
if ($failed.Count -gt 0) { $verdict = 'fail' }
$short = $head.Substring(0, 7)
$parts = @($results | ForEach-Object { "$($_.name) $(if ($_.exit_code -eq 0) { 'ok' } else { "exit $($_.exit_code)" })" }) -join ', '
$dirtyNote = ''
if ($changes.Count -gt 0) { $dirtyNote = "; checked with $($changes.Count) file(s) differing from it" }
$warnNote = ''
if ($warned.Count -gt 0) { $warnNote = "; warning: $($warned -join ', ')" }
$verdictLine = if ($verdict -eq 'ok') { "GATE OK: $mode check of $short in $seconds s ($parts)$dirtyNote$warnNote" } else { "GATE FAIL: $mode check of $short, $($failed -join ', ') failed ($parts)$dirtyNote$warnNote" }

# The commits this check stands for: HEAD and every commit after the last one with a verdict (none of them was built alone).
$covers = @($head)
$lastChecked = Read-JsonFile (Join-Path $gateRoot 'latest.json')
if ($lastChecked -and $lastChecked.checked_at -and $lastChecked.checked_at -ne $head) {
    $between = @(Invoke-Git rev-list "$($lastChecked.checked_at)..$head")
    if ($between.Count -gt 0 -and $between.Count -le 200) { $covers = $between }
}
$record = [ordered]@{
    verdict = $verdict; verdict_line = $verdictLine; mode = $mode; checked_at = $head; subject = $subject; branch = $branch
    date = $started.ToString('yyyy-MM-dd HH:mm:ss'); seconds = $seconds; differs_from_head = $changes; covers = $covers
    steps = $results; printed = $printedRoot
}
foreach ($commit in $covers) {
    $file = Join-Path $commitRoot "$commit.json"
    # A later check of the same commit (the night's after the commit's) replaces the earlier: its mode is in the record.
    Write-Verdict $file $record
}
if ($Night) { Write-Verdict (Join-Path $nightRoot "$($started.ToString('yyyy-MM-dd')).json") $record }
Write-Verdict (Join-Path $gateRoot 'latest.json') $record
Add-GateLog $verdictLine

Write-Output $verdictLine
foreach ($result in $results) { Write-Output ("  {0,-7} exit {1}  {2,6:N1} s  {3}" -f $result.name, $result.exit_code, $result.seconds, $result.verdict_line) }
if ($changes.Count -gt 0) { Write-Output "  differing from HEAD: $(@($changes | Select-Object -First 10) -join ', ')" }
Write-Output "  verdict: $(Join-Path $commitRoot "$head.json")"
if ($verdict -ne 'ok') { exit 1 }
exit 0
