# The headset: what keeps a run in it from starting (Get-HeadsetBlocker, the reboot of 24 November 2026), and its console variables.
# Part of the module Tools\SandboxTools (AQ-30); Tools\common.ps1 loads it.

function Get-HeadsetBlocker {
    # Why a run in the headset must not be started now, or nothing if it may be.
    # A -VR launch with SteamVR not running starts SteamVR itself (the OpenXR instance does), and the engine then
    # creates its graphics device while SteamVR's compositor is taking the headset's display. On 24 November 2026
    # that ended in a blue screen in the NVIDIA driver (nvlddmkm.sys, bugcheck 0x3B) and a reboot of the machine
    # with every uncommitted change open. So SteamVR has to be up, with its compositor, before the engine starts.
    # SANDBOX_VR_UNCHECKED=1 skips the check.
    if ($env:SANDBOX_VR_UNCHECKED -eq '1') { return $null }
    $missing = @()
    foreach ($name in @('vrserver', 'vrcompositor')) {
        if (-not (Get-Process -Name $name -ErrorAction SilentlyContinue)) { $missing += $name }
    }
    if ($missing.Count -gt 0) {
        return "SteamVR is not running ($($missing -join ', ') missing). Start SteamVR, put the headset on and wake the controllers first; a launch that has to start SteamVR itself crashed the graphics driver and rebooted the machine"
    }
    # Running is not ready: the crash was the engine's graphics device made while the compositor was coming up.
    # So the compositor has to have been there for a while, and SteamVR must not say that it is starting or going.
    $compositor = @(Get-Process -Name 'vrcompositor' -ErrorAction SilentlyContinue | Sort-Object StartTime | Select-Object -First 1)
    if ($compositor.Count -gt 0 -and $compositor[0].StartTime) {
        $upFor = ((Get-Date) - $compositor[0].StartTime).TotalSeconds
        if ($upFor -lt 30) {
            return ("SteamVR's compositor started {0:N0} s ago and may still be taking the headset's display. Wait half a minute and start again" -f $upFor)
        }
    }
    $state = Get-HeadsetState
    if ($state -and $state -notin @('Ready', 'Standby')) {
        return "SteamVR reports '$state', neither ready nor standing by. Start SteamVR again and wait until it is ready"
    }
    return $null
}

function Get-HeadsetState {
    # 'Ready', 'Standby' or another state SteamVR last reported in its monitor's log, or nothing if that is not
    # known. Standby is a headset nobody is wearing.
    $steam = (Get-ItemProperty 'HKCU:\Software\Valve\Steam' -ErrorAction SilentlyContinue).SteamPath
    if (-not $steam) { return $null }
    $log = Join-Path $steam 'logs\vrmonitor.txt'
    if (-not (Test-Path $log)) { return $null }
    $last = Get-Content $log -Tail 400 -ErrorAction SilentlyContinue | Select-String -Pattern "to 'SteamVRSystemState_(\w+)'" | Select-Object -Last 1
    if ($last) { return $last.Matches[0].Groups[1].Value }
    return $null
}

function Get-HeadsetCVars {
    # The console variables every run in the headset starts with: Config\HeadsetCVars.txt, "name=value" a line, as one
    # list for -dpcvars; empty when the file has none.
    param([string]$File = (Join-Path $RepoRoot 'Config\HeadsetCVars.txt'))
    if (-not (Test-Path $File)) { return '' }
    $values = @()
    foreach ($line in (Get-Content $File)) {
        $text = $line.Trim()
        if (-not $text -or $text.StartsWith(';')) { continue }
        if ($text -notmatch '^[A-Za-z0-9_.]+=[^,\s"]+$') { throw "Config\HeadsetCVars.txt: '$text' is not name=value." }
        $values += $text
    }
    return ($values -join ',')
}

function Add-HeadsetCVars {
    # The arguments of a run in the headset with the headset's own values put before the run's: in one -dpcvars list
    # the engine sets the values in order, so the run's own win.
    param([string]$ArgumentString, [string]$Defaults)
    if (-not $Defaults) { return $ArgumentString }
    $pattern = '(^|\s)-dpcvars="([^"]*)"'
    if ($ArgumentString -match $pattern) {
        return ([regex]$pattern).Replace($ArgumentString, { param($m) ('{0}-dpcvars="{1},{2}"' -f $m.Groups[1].Value, $Defaults, $m.Groups[2].Value) }, 1)
    }
    return ($ArgumentString + " -dpcvars=`"$Defaults`"")
}
