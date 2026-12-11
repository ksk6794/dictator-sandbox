# The game as it would ship (AQ-15, decision 558): a Shipping build of the game, without the developer's modules (the measures
# and the harness), its content cooked and staged, and the session's scene started from it and checked by the session's own
# self-test (-PlaySmoke) without a renderer.
#   powershell -ExecutionPolicy Bypass -File Tools\ship-check.ps1                 build, cook, stage, start; about half an hour the first time
#   ... -SkipBuild        the Shipping executable as it is
#   ... -SkipCook         the staged build as it is (the content unchanged since the last cook); the loose files are copied again
#   ... -Scenario <name>  the session's scene (default room_stand_npc)
#   ... -TimeoutSec 600   the shipped session's time limit (default 600; the cook has 3 hours of its own)
#
# What is staged besides the cooked content: the loose files the game reads at run time, Specs\ (the characters' manifest, the
# props, the rooms, the motion library), Config\Tuning\ and Scenarios\, copied into the staged project's folder.
#
# Prints SHIP OK: <n> of <n> checks on '<scenario>' in a Shipping build without the harness, SHIP FAIL: <why> (exit code 1: the
# build, the executable or the session is wrong) or SHIP ERROR: <why> (exit code 2: a step could not run).
# SHIP OK asks for all of it: every check passed, the session ended by itself with exit code 0, in the scenario's map, as Shipping. Result: Saved\Ship\ship.json; the cook's log Saved\Ship\uat.log.
param(
    [string]$Scenario = 'room_stand_npc',
    [switch]$SkipBuild,
    [switch]$SkipCook,
    [int]$TimeoutSec = 600
)
. "$PSScriptRoot\common.ps1"

$out = Join-Path $RepoRoot 'Saved\Ship'
$staged = Join-Path $out 'Staged'
New-Item -ItemType Directory -Force $out | Out-Null
$resultFile = Join-Path $out 'ship.json'
# A result of an earlier run is never read as this one's: an error that stops the script leaves no result at all.
Remove-Item -Force $resultFile -ErrorAction SilentlyContinue
$started = Get-Date
$steps = [ordered]@{}

function Stop-Ship {
    param([int]$Code, [string]$Line)
    Write-JsonFile $resultFile ([ordered]@{ ok = $false; verdict = $Line; scenario = $Scenario; steps = $steps; seconds = [math]::Round(((Get-Date) - $started).TotalSeconds, 1) })
    Write-Output $Line
    exit $Code
}

$scenarioFile = Join-Path $RepoRoot "Scenarios\$Scenario.json"
if (-not (Test-Path $scenarioFile)) { Stop-Ship 2 "SHIP ERROR: no scenario '$Scenario' under Scenarios\" }
$spec = Read-JsonFile $scenarioFile

# 1. The Shipping executable: the game target names the measures and the harness only outside Shipping (Source\DictatorSandbox.Target.cs).
$exe = Join-Path $RepoRoot 'Binaries\Win64\DictatorSandbox-Win64-Shipping.exe'
if (-not $SkipBuild) {
    $lines = @(& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'build.ps1') -Target DictatorSandbox -Configuration Shipping | ForEach-Object { "$_" })
    $steps['build'] = @($lines | Where-Object { $_.Trim() })[0]
    if ($LASTEXITCODE -ne 0) { Stop-Ship 1 "SHIP FAIL: the Shipping build: $($steps['build'])" }
}
if (-not (Test-Path $exe)) { Stop-Ship 2 "SHIP ERROR: no Shipping executable at $exe (run without -SkipBuild)" }
# Nothing of the developer's modules in it: their classes' names would be in the executable's UTF-16 strings (the modules' own
# names are not looked for: the session names the measures' module to ask whether the build has it, the self-test's
# overlays_absent_from_this_build, which passes only where it has not).
$bytes = [System.IO.File]::ReadAllBytes($exe)
$text = [System.Text.Encoding]::Unicode.GetString($bytes)
$foreign = @('ScenarioRunnerSubsystem', 'ScenarioBatchSubsystem', 'SandboxOverlaySubsystem', 'SandboxOverlayActor' | Where-Object { $text.Contains($_) })
$steps['without_harness'] = if ($foreign.Count -eq 0) { 'none of the harness or the measures in the executable' } else { "found: $($foreign -join ', ')" }
if ($foreign.Count -gt 0) { Stop-Ship 1 "SHIP FAIL: the Shipping executable carries $($foreign -join ', ')" }

# 2. The content cooked and staged in a pak by the engine's BuildCookRun (a loose stage of a cook into the Zen store only points at the store).
if (-not $SkipCook) {
    Wait-EngineRoom -NeedGB 4 -What 'the cook'
    $uat = Join-Path (Get-EngineRoot) 'Engine\Build\BatchFiles\RunUAT.bat'
    $uatLog = Join-Path $out 'uat.log'
    $arguments = "BuildCookRun -project=`"$ProjectFile`" -noP4 -platform=Win64 -clientconfig=Shipping -skipbuild -cook -CookAll -stage -pak -stagingdirectory=`"$staged`" -unattended -utf8output -nocompileeditor"
    $cookStarted = Get-Date
    $run = Invoke-Process -FilePath $env:ComSpec -ArgumentString "/c `"`"$uat`" $arguments > `"$uatLog`" 2>&1`"" -TimeoutSec 10800
    $steps['cook'] = "exit $($run.ExitCode) in $([math]::Round(((Get-Date) - $cookStarted).TotalMinutes, 1)) min"
    if ($run.ExitCode -ne 0) {
        $last = @(Get-Content $uatLog -Tail 400 | Where-Object { $_ -match 'Error|error:' } | Select-Object -Last 3)
        Stop-Ship 2 "SHIP ERROR: BuildCookRun (exit $($run.ExitCode)); see Saved\Ship\uat.log: $($last -join ' | ')"
    }
}
$stagedExe = Get-ChildItem -Path $staged -Recurse -Filter 'DictatorSandbox-Win64-Shipping.exe' -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $stagedExe) { Stop-Ship 2 "SHIP ERROR: no staged executable under $staged (run without -SkipCook)" }
$stagedProject = $stagedExe.Directory.Parent.Parent.FullName
# The executable as built now: a stage kept by -SkipCook has the one of its cook.
if ($stagedExe.LastWriteTimeUtc -ne (Get-Item $exe).LastWriteTimeUtc) { Copy-Item -Force $exe $stagedExe.FullName }

# 3. The loose files the game reads, as they are now.
foreach ($folder in 'Specs', 'Config\Tuning', 'Scenarios') {
    $to = Join-Path $stagedProject $folder
    if (Test-Path $to) { Remove-Item -Recurse -Force $to }
    New-Item -ItemType Directory -Force (Split-Path -Parent $to) | Out-Null
    Copy-Item -Recurse -Force (Join-Path $RepoRoot $folder) $to
}
$steps['loose_files'] = 'Specs, Config\Tuning, Scenarios copied'

# 4. The session's scene from the staged game, its self-test without a renderer.
$playOut = Join-Path $out 'play'
if (Test-Path $playOut) { Remove-Item -Recurse -Force $playOut }
$fps = 90
$arguments = "-Play=`"$(Join-Path $stagedProject "Scenarios\$Scenario.json")`" -Out=`"$playOut`" -UseFixedTimeStep -FPS=$fps -PlaySmoke -nullrhi -unattended -nosound"
if ($spec.map) { $arguments = "$($spec.map) $arguments" }
Wait-EngineRoom -What 'the Shipping session'
$playStarted = Get-Date
$run = Invoke-Process -FilePath $stagedExe.FullName -ArgumentString $arguments -TimeoutSec $TimeoutSec
$steps['session'] = "exit $($run.ExitCode) in $([math]::Round(((Get-Date) - $playStarted).TotalSeconds, 1)) s$(if ($run.TimedOut) { ', timed out' })"
$play = $null
try { $play = Read-JsonFile (Join-Path $playOut 'play.json') } catch { $play = $null }
if (-not $play) { Stop-Ship 1 "SHIP FAIL: the session wrote no readable self-test result ($($steps['session']))" }
$checks = @($play.checks | Where-Object { $_ })
$failed = @($checks | Where-Object { -not $_.pass })
$world = if ($play.PSObject.Properties['world']) { $play.world } else { '' }
$configuration = if ($play.PSObject.Properties['configuration']) { $play.configuration } else { '' }
$wrong = @()
if ($play.PSObject.Properties['error'] -and $play.error) { $wrong += "the session failed: $($play.error)" }
if ($run.TimedOut) { $wrong += "the session did not end within $TimeoutSec s" } elseif ($run.ExitCode -ne 0) { $wrong += "the session ended with exit code $($run.ExitCode)" }
if ($spec.map -and $world -ne $spec.map) { $wrong += "it ran in '$world', not the scenario's map '$($spec.map)'" }
if ($configuration -ne 'Shipping') { $wrong += "its configuration is '$configuration'" }
if ($checks.Count -eq 0) { $wrong += 'it made no checks' }
if ($failed.Count -gt 0) { $wrong += "$($failed.Count) of $($checks.Count) checks failed: $(@($failed | ForEach-Object { $_.name }) -join ', ')" }
$line = if ($play.pass -and $wrong.Count -eq 0) {
    "SHIP OK: $($checks.Count) of $($checks.Count) checks on '$Scenario' in a Shipping build without the harness ($([math]::Round(((Get-Date) - $started).TotalMinutes, 1)) min)"
} else {
    "SHIP FAIL: on '$Scenario' in the Shipping build: $(if ($wrong.Count) { $wrong -join '; ' } else { 'the self-test did not pass' })"
}
Write-JsonFile $resultFile ([ordered]@{ ok = ($line -like 'SHIP OK*'); verdict = $line; scenario = $Scenario; world = $world; configuration = $configuration; steps = $steps; checks = $checks; seconds = [math]::Round(((Get-Date) - $started).TotalSeconds, 1) })
Write-Output $line
foreach ($check in $checks) { Write-Output ("  {0} {1}: {2}" -f $(if ($check.pass) { 'ok  ' } else { 'FAIL' }), $check.name, $check.detail) }
if ($line -like 'SHIP OK*') { exit 0 } else { exit 1 }
