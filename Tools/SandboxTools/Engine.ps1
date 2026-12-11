# The engine and files: where the engine is, a process run with its output, the editor run with a script, JSON files read and written.
# Part of the module Tools\SandboxTools (AQ-30); Tools\common.ps1 loads it.

function Get-EngineRoot {
    # UE_ROOT wins; otherwise the Launcher install that matches the project's EngineAssociation.
    if ($env:UE_ROOT) {
        if (Test-Path (Join-Path $env:UE_ROOT 'Engine\Build\BatchFiles\Build.bat')) { return $env:UE_ROOT }
        throw "UE_ROOT is set to '$($env:UE_ROOT)' but no engine was found there."
    }
    $association = (Get-Content $ProjectFile -Raw | ConvertFrom-Json).EngineAssociation
    $dat = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
    if (Test-Path $dat) {
        $entry = (Get-Content $dat -Raw | ConvertFrom-Json).InstallationList |
            Where-Object { $_.AppName -eq "UE_$association" } | Select-Object -First 1
        if ($entry -and (Test-Path (Join-Path $entry.InstallLocation 'Engine\Build\BatchFiles\Build.bat'))) {
            return $entry.InstallLocation
        }
    }
    throw "Unreal Engine $association not found. Install it with the Epic Games Launcher or set UE_ROOT."
}

function Get-EditorCmd {
    return (Join-Path (Get-EngineRoot) 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe')
}

function Write-JsonFile {
    param([string]$Path, $Object)
    New-Item -ItemType Directory -Force (Split-Path -Parent $Path) | Out-Null
    $json = $Object | ConvertTo-Json -Depth 10
    [System.IO.File]::WriteAllText($Path, $json, (New-Object System.Text.UTF8Encoding $false))
}

function Read-JsonFile {
    param([string]$Path)
    if (-not (Test-Path $Path)) { return $null }
    return (Get-Content $Path -Raw -Encoding UTF8 | ConvertFrom-Json)
}

# The engine processes of runs, of sessions without the headset and of the tests start without two things they do not need
# (docs/fast-checks.md, SP-2; the owner's decision 6): the DDC's Zen server, which every start otherwise waits 2.3 to 2.7 s
# for (it ends with the last process that uses it): the cache graph without it, InstalledNoZenLocalFallback; and
# UnrealBuildTool's check of the platforms at the start, which engine processes started together wait for one at a time
# (UE_SKIP_UBT_SDK_SETUP=1; TargetPlatformManagerModule.cpp). Not the generator, the lighting bake, the MetaHuman or a run in
# the headset; Config\DefaultEngine.ini stays as it is.
$script:FastStartDdc = '-ddc=InstalledNoZenLocalFallback'
function Set-FastStartEnvironment {
    # The platform check left out, for this process to start only.
    param([System.Diagnostics.ProcessStartInfo]$Info)
    $Info.EnvironmentVariables['UE_SKIP_UBT_SDK_SETUP'] = '1'
}

function Invoke-Process {
    # Runs a process to completion with an exact argument string.
    # Returns @{ ExitCode; Output (stdout + stderr lines); TimedOut }.
    # -FastStart: an engine process of a run, a test or a session without the headset (Set-FastStartEnvironment).
    param(
        [string]$FilePath,
        [string]$ArgumentString,
        [int]$TimeoutSec = 900,
        [switch]$CaptureOutput,
        [switch]$FastStart
    )
    $info = New-Object System.Diagnostics.ProcessStartInfo
    $info.FileName = $FilePath
    $info.Arguments = $ArgumentString
    $info.WorkingDirectory = $RepoRoot
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    if ($FastStart) { Set-FastStartEnvironment $info }
    $info.RedirectStandardOutput = [bool]$CaptureOutput
    $info.RedirectStandardError = [bool]$CaptureOutput

    $process = [System.Diagnostics.Process]::Start($info)
    $stdoutTask = $null
    $stderrTask = $null
    if ($CaptureOutput) {
        # Read both streams asynchronously so a full pipe can never block the child.
        $stdoutTask = $process.StandardOutput.ReadToEndAsync()
        $stderrTask = $process.StandardError.ReadToEndAsync()
    }

    $timedOut = -not $process.WaitForExit($TimeoutSec * 1000)
    if ($timedOut) {
        try { $process.Kill() } catch {}
        $process.WaitForExit()
    }

    $lines = @()
    if ($CaptureOutput) {
        $text = $stdoutTask.Result + "`n" + $stderrTask.Result
        $lines = $text -split "`r?`n" | Where-Object { $_ -ne '' }
    }
    $exitCode = $process.ExitCode
    if ($timedOut) { $exitCode = -1 }
    return @{ ExitCode = $exitCode; Output = $lines; TimedOut = $timedOut }
}

function Invoke-Editor {
    # Runs UnrealEditor-Cmd.exe on the project, unattended, logging to $LogFile.
    # Flat by default: the OpenXR plugin is switched off for the run. -nohmd alone is not enough, because the
    # plugin still creates an OpenXR instance at start-up, which takes about 26 s on SteamVR with no headset.
    # Pass -VR to leave the plugin on.
    # -FastStart: a run, a test or a session without the headset, which starts without the Zen server and the platform check
    # (Set-FastStartEnvironment; the cache graph is added unless the arguments name one). Never with -VR.
    # -Game <exe>: the cooked game's executable in place of the editor (Get-CookedGameForRun): no project file, no cache graph (a
    # cooked game reads no derived data), "-game" dropped, its Saved the repository's; the rest as for the editor, the headset's guard
    # and values among it.
    param(
        [string]$ArgumentString,
        [string]$LogFile,
        [int]$TimeoutSec = 900,
        [switch]$VR,
        [switch]$FastStart,
        [string]$Game
    )
    if ($VR -and $FastStart) { throw 'A run in the headset starts as it always has: -FastStart is not for -VR.' }
    New-Item -ItemType Directory -Force (Split-Path -Parent $LogFile) | Out-Null
    if (Test-Path $LogFile) { Remove-Item $LogFile -Force }
    if ($Game) {
        $ArgumentString = ([regex]'(^|\s)-(game|ddc=\S+)(?=\s|$)').Replace($ArgumentString, '')
        $FastStart = $false
    }
    if ($FastStart -and $ArgumentString -notmatch '(^|\s)-ddc=') { $ArgumentString += " $script:FastStartDdc" }
    # Within the machine's room: nine engine processes at most, 1.5 GB left free (Test-EngineRoom).
    $need = 2.6
    if ($ArgumentString -match '(^|\s)-nullrhi(\s|$)') { $need = 1.8 }
    Wait-EngineRoom -NeedGB $need -What 'an engine process'
    $hmd = '-nohmd -DisablePlugins=OpenXR'
    if ($VR) {
        # The scripts that take -VR have asked already and said why in their own words; this is the last guard.
        $blocker = Get-HeadsetBlocker
        if ($blocker) { throw "A run in the headset was not started: $blocker." }
        $hmd = ''
        # OpenXR Toolkit, an API layer that hooks every OpenXR application on the machine, crashed the session
        # 7 s after its start (an access violation in XR_APILAYER_MBUCCHIA_toolkit.dll, called from the D3D12
        # RHI). Its manifest names this variable as the way to leave it out; it is set for this process and its
        # children only, and the installation stays as it is.
        $env:DISABLE_XR_APILAYER_MBUCCHIA_toolkit = '1'
        $ArgumentString = Add-HeadsetCVars -ArgumentString $ArgumentString -Defaults (Get-HeadsetCVars)
    }
    if ($Game) {
        # -UserDir: the game's Saved is the repository's, as the editor's is, so that what a session writes there (its recordings,
        # its seed's counter, Saved\Play) is where the tools read it, not under the stage.
        $all = "$ArgumentString $hmd -UserDir=`"$RepoRoot`" -unattended -nopause -nosplash -nosound -abslog=`"$LogFile`""
        return (Invoke-Process -FilePath $Game -ArgumentString $all -TimeoutSec $TimeoutSec)
    }
    $all = "`"$ProjectFile`" $ArgumentString $hmd -unattended -nopause -nosplash -nosound -abslog=`"$LogFile`""
    return (Invoke-Process -FilePath (Get-EditorCmd) -ArgumentString $all -TimeoutSec $TimeoutSec -FastStart:$FastStart)
}
