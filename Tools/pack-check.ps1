# A packaged build held to the editor's (AQ-23, decision 562): a Development build of the game, its content cooked and staged as
# Tools\ship-check.ps1 stages the Shipping one, runs a tier of scenarios (the smoke tier's 31 by default) through the same queue of
# jobs as the editor's runs, and the same scenarios are run in the editor beside it; each scenario's verdict, outcomes (AQ-29) and
# hashes are compared. It answers finding M10: every measurement is made on the editor's binary, where the clips are read by their
# raw keys (WITH_EDITOR), and the game's build reads them otherwise. A Shipping game has no harness to run scenarios; it has the
# same WITH_EDITOR, 0, as the Development game, so what this finds of the clips holds for both.
#   powershell -ExecutionPolicy Bypass -File Tools\pack-check.ps1                  build, cook, stage, run, compare; about 10 minutes
#   ... -SkipBuild        the Development game's executable as it is
#   ... -SkipCook         the staged build as it is (the content unchanged since its cook); the loose files are copied again
#   ... -Tier smoke       the scenarios of a tier (default smoke); -Names "a,b" some by name instead
#   ... -Label <name>     the run's folder, Saved\Pack\<label> (default last); its sides are also kept as the baselines
#                         pack_<label>_editor, _game and _nudge_x, _xn, _y, _yn, which Tools\baseline.ps1 -Compare reads
#   ... -Parallel 4       engine processes on each side
#   ... -NudgeCm 0.001    the yardstick's nudge
#
# Every hash differs between the two builds (docs/testing.md, "AQ-23": the game reads its clips from compressed keys and its bodies'
# masses differ in the last bit), so the outcomes are held to a yardstick run beside them: the editor's runs again with the body
# spawned -NudgeCm (0.001) aside, either way along x and y. The game may move outcomes (AQ-29) in no more scenarios than the nudge
# that moves the most, and may fail only a scenario a nudge fails too.
# The gate runs it once a week, on Sunday's night check (Tools\gate.ps1). Prints PACK OK: <n> of <n> scenarios pass in the cooked
# Development game, <k> with the editor's hashes; outcomes moved in <m> scenario(s), a nudge ... moves them in up to <n>; PACK DIFFERS:
# <why> when the game moves outcomes in more scenarios than any nudge, or fails a scenario no nudge fails (exit code 1); PACK ERROR: <why> (exit code 2: a step could not run). Result:
# Saved\Pack\<label>\pack.json with every comparison beside it (compare_<side>.json); the cook's log Saved\Pack\uat.log.
param(
    [switch]$SkipBuild,
    [switch]$SkipCook,
    [string]$Tier = 'smoke',
    [string]$Names,
    [string]$Label = 'last',
    [int]$Parallel = 4,
    # The yardstick's nudge: how far aside the body is spawned in the editor's four nudged runs.
    [double]$NudgeCm = 0.001,
    [int]$TimeoutSec = 1800
)
. "$PSScriptRoot\common.ps1"

$root = Join-Path $RepoRoot 'Saved\Pack'
$staged = Join-Path $root 'Staged'
$out = Join-Path $root $Label
if (Test-Path $out) { Remove-Item -Recurse -Force $out }
New-Item -ItemType Directory -Force $out | Out-Null
$resultFile = Join-Path $out 'pack.json'
$started = Get-Date
$steps = [ordered]@{}

function Stop-Pack {
    param([int]$Code, [string]$Line)
    Write-JsonFile $resultFile ([ordered]@{ ok = $false; verdict = $Line; steps = $steps; seconds = [math]::Round(((Get-Date) - $started).TotalSeconds, 1) })
    Write-Output $Line
    exit $Code
}

# The scenarios.
$files = @(Get-ChildItem (Join-Path $RepoRoot 'Scenarios') -Filter '*.json' | Sort-Object Name)
if ($Names) {
    $asked = @($Names.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ })
    $files = @($files | Where-Object { $asked -contains $_.BaseName })
    if ($files.Count -ne $asked.Count) { Stop-Pack 2 "PACK ERROR: of '$Names' only $($files.Count) are scenarios" }
} else {
    $files = @($files | Where-Object { [string](Read-JsonFile $_.FullName).tier -eq $Tier })
}
if ($files.Count -eq 0) { Stop-Pack 2 "PACK ERROR: no scenario in tier '$Tier'" }

# 1. The Development game's executable (with the harness: a Development game has developer tools, Source\DictatorSandbox.Target.cs).
$exe = Join-Path $RepoRoot 'Binaries\Win64\DictatorSandbox.exe'
if (-not $SkipBuild) {
    $lines = @(& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'build.ps1') -Target DictatorSandbox -Configuration Development | ForEach-Object { "$_" })
    $steps['build'] = @($lines | Where-Object { $_.Trim() })[0]
    if ($LASTEXITCODE -ne 0) { Stop-Pack 2 "PACK ERROR: the Development game's build: $($steps['build'])" }
}
if (-not (Test-Path $exe)) { Stop-Pack 2 "PACK ERROR: no Development game at $exe (run without -SkipBuild)" }

# 2. The content cooked and staged in a pak, as for Shipping (Tools\ship-check.ps1), into a stage of its own.
if (-not $SkipCook) {
    Wait-EngineRoom -NeedGB 4 -What 'the cook'
    $uat = Join-Path (Get-EngineRoot) 'Engine\Build\BatchFiles\RunUAT.bat'
    $uatLog = Join-Path $root 'uat.log'
    $arguments = "BuildCookRun -project=`"$ProjectFile`" -noP4 -platform=Win64 -clientconfig=Development -skipbuild -cook -CookAll -stage -pak -stagingdirectory=`"$staged`" -unattended -utf8output -nocompileeditor"
    $cookStarted = Get-Date
    $run = Invoke-Process -FilePath $env:ComSpec -ArgumentString "/c `"`"$uat`" $arguments > `"$uatLog`" 2>&1`"" -TimeoutSec 10800
    $steps['cook'] = "exit $($run.ExitCode) in $([math]::Round(((Get-Date) - $cookStarted).TotalMinutes, 1)) min"
    if ($run.ExitCode -ne 0) {
        $last = @(Get-Content $uatLog -Tail 400 | Where-Object { $_ -match 'Error|error:' } | Select-Object -Last 3)
        Stop-Pack 2 "PACK ERROR: BuildCookRun (exit $($run.ExitCode)); see Saved\Pack\uat.log: $($last -join ' | ')"
    }
}
# (Not the stage's launcher of the same name at its top, which starts this one.)
$stagedExe = Get-ChildItem -Path $staged -Recurse -Filter 'DictatorSandbox.exe' -ErrorAction SilentlyContinue | Where-Object { $_.Directory.Name -eq 'Win64' } | Select-Object -First 1
if (-not $stagedExe) { Stop-Pack 2 "PACK ERROR: no staged Development game under $staged (run without -SkipCook)" }
$stagedProject = $stagedExe.Directory.Parent.Parent.FullName
if ($stagedExe.LastWriteTimeUtc -ne (Get-Item $exe).LastWriteTimeUtc) { Copy-Item -Force $exe $stagedExe.FullName }
# The game's own modules beside it, as built now (a Development game loads them from the executable's folder when not monolithic).
foreach ($module in @(Get-ChildItem (Split-Path -Parent $exe) -Filter 'DictatorSandbox-*.dll' -ErrorAction SilentlyContinue)) {
    Copy-Item -Force $module.FullName (Join-Path $stagedExe.Directory.FullName $module.Name)
}

# 3. The loose files the game reads, as they are now.
foreach ($folder in 'Specs', 'Config\Tuning', 'Scenarios') {
    $to = Join-Path $stagedProject $folder
    if (Test-Path $to) { Remove-Item -Recurse -Force $to }
    New-Item -ItemType Directory -Force (Split-Path -Parent $to) | Out-Null
    Copy-Item -Recurse -Force (Join-Path $RepoRoot $folder) $to
}
$steps['loose_files'] = 'Specs, Config\Tuning, Scenarios copied'

# 4. The game's side: the staged scenarios through one queue, $Parallel processes of the staged game.
$gameJobs = @($files | ForEach-Object { @{ File = (Join-Path $stagedProject "Scenarios\$($_.Name)"); Out = (Join-Path $out "game\$($_.BaseName)") } })
$queue = New-ScenarioQueue -Jobs $gameJobs
$warmup = Join-Path $PSScriptRoot 'batch_warmup.json'
$keep = Join-Path $PSScriptRoot 'batch_keep.json'
$processes = @()
$count = [Math]::Min([Math]::Max($Parallel, 1), $gameJobs.Count)
$gameStarted = Get-Date
for ($i = 0; $i -lt $count; $i++) {
    Wait-EngineRoom -NeedGB (1.8 * ($i + 1)) -What 'the packaged game'
    $arguments = "-ScenarioQueue=`"$queue`" -ScenarioWarmup=`"$warmup`" -ScenarioKeep=`"$keep`" -UseFixedTimeStep -FPS=90 -nullrhi -nohmd -unattended -nopause -nosplash -nosound -abslog=`"$(Join-Path $queue "process_$i.log")`""
    $info = New-Object System.Diagnostics.ProcessStartInfo
    $info.FileName = $stagedExe.FullName
    $info.Arguments = $arguments
    $info.WorkingDirectory = $stagedExe.Directory.FullName
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $processes += [System.Diagnostics.Process]::Start($info)
}
$deadline = (Get-Date).AddSeconds($TimeoutSec)
foreach ($process in $processes) {
    $left = [int][Math]::Max(0, ($deadline - (Get-Date)).TotalMilliseconds)
    if (-not $process.WaitForExit($left)) { try { $process.Kill() } catch { }; $process.WaitForExit() }
}
$steps['game'] = "$($gameJobs.Count) scenario(s) in $count process(es) of the staged game in $([math]::Round(((Get-Date) - $gameStarted).TotalSeconds, 1)) s"
$lostGame = @($gameJobs | Where-Object { -not (Test-Path (Join-Path $_.Out 'metrics.json')) })
if ($lostGame.Count -gt 0) {
    Stop-Pack 2 "PACK ERROR: $($lostGame.Count) of $($gameJobs.Count) scenario(s) gave no result in the packaged game; logs in $queue"
}
Remove-Item -Recurse -Force $queue -ErrorAction SilentlyContinue

# 5. The editor's side: the same scenarios, as every tool runs them; and the yardstick, the same again with the body spawned
# 0.001 cm aside, either way along x and along y (decision 562): every hash moves in each, and the outcomes they move are those so near a
# threshold that any difference of the size of the game's moves them too (the game reads its clips from compressed keys, to 0.003
# degrees of the editor's raw ones, and its bodies' masses differ in the last bit). Step 6 holds the game to them by count.
$nudgedDir = Join-Path $out 'nudged_specs'
New-Item -ItemType Directory -Force $nudgedDir | Out-Null
$editorJobs = @($files | ForEach-Object { @{ File = $_.FullName; Out = (Join-Path $out "editor\$($_.BaseName)") } })
$nudges = @(@{ Name = 'nudge_x'; Axis = 0; Sign = 1 }, @{ Name = 'nudge_xn'; Axis = 0; Sign = -1 }, @{ Name = 'nudge_y'; Axis = 1; Sign = 1 }, @{ Name = 'nudge_yn'; Axis = 1; Sign = -1 })
foreach ($nudge in $nudges) {
    foreach ($file in $files) {
        $spec = Get-Content $file.FullName -Raw | ConvertFrom-Json
        if (-not $spec.body -or -not $spec.body.location_cm) { Stop-Pack 2 "PACK ERROR: $($file.BaseName) has no body.location_cm to nudge" }
        $spec.body.location_cm[$nudge.Axis] = [double]$spec.body.location_cm[$nudge.Axis] + $nudge.Sign * $NudgeCm
        $nudgedFile = Join-Path $nudgedDir "$($nudge.Name)_$($file.Name)"
        [System.IO.File]::WriteAllText($nudgedFile, ($spec | ConvertTo-Json -Depth 64), (New-Object System.Text.UTF8Encoding($false)))
        $editorJobs += @{ File = $nudgedFile; Out = (Join-Path $out "$($nudge.Name)\$($file.BaseName)") }
    }
}
$editorStarted = Get-Date
Invoke-ScenarioBatch -Jobs $editorJobs -Parallel $Parallel | Out-Null
$steps['editor'] = "$($files.Count) scenario(s) in the editor and nudged four ways, in $([math]::Round(((Get-Date) - $editorStarted).TotalSeconds, 1)) s"
$lostEditor = @($editorJobs | Where-Object { -not (Test-Path (Join-Path $_.Out 'metrics.json')) })
if ($lostEditor.Count -gt 0) { Stop-Pack 2 "PACK ERROR: $($lostEditor.Count) run(s) gave no result in the editor" }

# 6. Every side as a baseline, and the comparisons of outcomes and hashes (Tools\baseline.ps1, AQ-29).
foreach ($side in @('editor', 'game') + @($nudges | ForEach-Object { $_.Name })) {
    $folder = Join-Path $RepoRoot "Saved\Baselines\pack_$($Label)_$side"
    if (Test-Path $folder) { Remove-Item -Recurse -Force $folder }
    New-Item -ItemType Directory -Force (Join-Path $folder 'scenarios') | Out-Null
    $results = @()
    foreach ($file in $files) {
        $to = Join-Path $folder "scenarios\$($file.BaseName)"
        New-Item -ItemType Directory -Force $to | Out-Null
        Copy-Item -Force (Join-Path $out "$side\$($file.BaseName)\metrics.json") (Join-Path $to 'metrics.json')
        $results += [ordered]@{ scenario = $file.BaseName }
    }
    Write-JsonFile (Join-Path $folder 'suite.json') ([ordered]@{ results = $results; label = "pack_$($Label)_$side" })
}
function Get-Moved([string]$Side) {
    # The outcomes the side moved from the editor's, as "scenario: outcome" (the verdict among them), and the comparison's first line.
    $lines = @(& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'baseline.ps1') -Compare "pack_$($Label)_editor" -With "pack_$($Label)_$Side" | ForEach-Object { "$_" })
    Copy-Item -Force (Join-Path $ToolsOut 'baseline-compare.json') (Join-Path $out "compare_$Side.json") -ErrorAction SilentlyContinue
    $compare = Read-JsonFile (Join-Path $out "compare_$Side.json")
    $moved = @()
    if ($compare) { foreach ($entry in @($compare.outcome_changes | Where-Object { $_ })) { foreach ($change in @($entry.changes)) { $moved += "$($entry.scenario): $($change.outcome)" } } }
    return @{ moved = $moved; line = $(if ($lines.Count) { $lines[0] } else { '' }) }
}
$gameMoved = Get-Moved 'game'
# Which outcomes cross their tolerance under a perturbation this small is itself chance: one nudge of twelve moved a stumble's steps
# that four did not (docs/testing.md, "AQ-23"). So the game is held to the nudges by count: it may move outcomes in no more
# scenarios than the nudge that moves the most, and a scenario that fails in the game and passes in the editor must fail under a
# nudge as well. A difference of the build's own (a clip read wrongly, an asset or a value missing) moves many, or fails one.
$nudgeMoved = @()
$nudgeMost = 0
foreach ($nudge in $nudges) {
    $moved = @((Get-Moved $nudge.Name).moved)
    $nudgeMoved += $moved
    $nudgeMost = [Math]::Max($nudgeMost, @($moved | ForEach-Object { ($_ -split ': ')[0] } | Sort-Object -Unique).Count)
}
$nudgeMoved = @($nudgeMoved | Sort-Object -Unique)
$gameScenarios = @($gameMoved.moved | ForEach-Object { ($_ -split ': ')[0] } | Sort-Object -Unique)

$rows = @()
foreach ($file in $files) {
    $editor = Read-JsonFile (Join-Path $out "editor\$($file.BaseName)\metrics.json")
    $game = Read-JsonFile (Join-Path $out "game\$($file.BaseName)\metrics.json")
    $rows += [ordered]@{
        scenario = $file.BaseName
        editor_pass = [bool]$editor.pass
        game_pass = [bool]$game.pass
        same_hashes = ($editor.hashes.bodies -eq $game.hashes.bodies -and $editor.hashes.bones -eq $game.hashes.bones)
        editor_hashes = "$($editor.hashes.bodies)/$($editor.hashes.bones)"
        game_hashes = "$($game.hashes.bodies)/$($game.hashes.bones)"
    }
}
$passed = @($rows | Where-Object { $_.game_pass }).Count
$failsOfItsOwn = @($rows | Where-Object { $_.editor_pass -and -not $_.game_pass -and $nudgeMoved -notcontains "$($_.scenario): verdict" } | ForEach-Object { $_.scenario })
$sameHashes = @($rows | Where-Object { $_.same_hashes }).Count
$minutes = [math]::Round(((Get-Date) - $started).TotalMinutes, 1)
$what = "outcomes moved in $($gameScenarios.Count) scenario(s), a nudge of $NudgeCm cm in the editor moves them in up to $nudgeMost"
if ($gameScenarios.Count -le $nudgeMost -and $failsOfItsOwn.Count -eq 0) {
    $line = "PACK OK: $passed of $($rows.Count) scenarios pass in the cooked Development game, $sameHashes with the editor's hashes; $what ($minutes min)"
} else {
    $why = @()
    if ($gameScenarios.Count -gt $nudgeMost) { $why += $what }
    if ($failsOfItsOwn.Count -gt 0) { $why += "failing in the game only, under no nudge: $($failsOfItsOwn -join ', ')" }
    $line = "PACK DIFFERS: $($why -join '; '); $passed of $($rows.Count) pass, $sameHashes with the editor's hashes ($minutes min)"
}
Write-JsonFile $resultFile ([ordered]@{ ok = ($line -like 'PACK OK*'); verdict = $line; tier = $(if ($Names) { $null } else { $Tier }); steps = $steps; scenarios = $rows
    same_hashes = $sameHashes; game_moved = $gameMoved.moved; nudges_moved = $nudgeMoved; nudge_most_scenarios = $nudgeMost; fails_of_its_own = $failsOfItsOwn; comparison = $gameMoved.line
    seconds = [math]::Round(((Get-Date) - $started).TotalSeconds, 1) })
Write-Output $line
foreach ($row in $rows) {
    if ($row.editor_pass -ne $row.game_pass) {
        Write-Output ("  {0}: editor {1}, game {2}" -f $row.scenario, $(if ($row.editor_pass) { 'pass' } else { 'FAIL' }), $(if ($row.game_pass) { 'pass' } else { 'FAIL' }))
    }
}
foreach ($item in $gameMoved.moved) { Write-Output ("  moved in the game: {0}{1}" -f $item, $(if ($nudgeMoved -contains $item) { ' (a nudge moves it too)' } else { ' (no nudge moved this one)' })) }
Write-Output "  $($gameMoved.line)"
if ($line -like 'PACK OK*') { exit 0 } else { exit 1 }
