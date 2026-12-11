# The cooked game: a Development build of the game with its content cooked and staged in a pak (Saved\Pack\Staged), for the tools
# that run in it instead of the editor (Tools\stage.ps1 makes it; Tools\pack-check.ps1 holds it to the editor; -Cooked of
# Tools\frame-budget.ps1, Tools\scenario.ps1 and Tools\play.ps1 runs in it). A Development game has the harness and the measures
# (Source\DictatorSandbox.Target.cs), so a scenario's metrics, its frame's times among them, come out of it as out of the editor.
# Part of the module Tools\SandboxTools; Tools\common.ps1 loads it.

function Get-StagedRoot { return (Join-Path $RepoRoot 'Saved\Pack\Staged') }

function Get-StagedGameExe {
    # The staged Development game's executable, or nothing. (Not the stage's launcher of the same name at its top, which starts this one.)
    $staged = Get-StagedRoot
    if (-not (Test-Path $staged)) { return $null }
    $exe = Get-ChildItem -Path $staged -Recurse -Filter 'DictatorSandbox.exe' -ErrorAction SilentlyContinue | Where-Object { $_.Directory.Name -eq 'Win64' } | Select-Object -First 1
    if ($exe) { return $exe.FullName }
    return $null
}

function Update-StagedFiles {
    # What is not cooked, as it is now: the game's executable and modules as built, and the loose files the game reads at run time
    # (Specs\, Config\Tuning\, Scenarios\) copied into the staged project's folder. Returns the staged project's folder.
    param([string]$StagedExe)
    $exe = Join-Path $RepoRoot 'Binaries\Win64\DictatorSandbox.exe'
    $item = Get-Item $StagedExe
    if ((Test-Path $exe) -and $item.LastWriteTimeUtc -ne (Get-Item $exe).LastWriteTimeUtc) { Copy-Item -Force $exe $StagedExe }
    # The game's own modules beside it, as built now (a Development game loads them from the executable's folder when not monolithic).
    foreach ($module in @(Get-ChildItem (Split-Path -Parent $exe) -Filter 'DictatorSandbox-*.dll' -ErrorAction SilentlyContinue)) {
        Copy-Item -Force $module.FullName (Join-Path $item.Directory.FullName $module.Name)
    }
    $stagedProject = $item.Directory.Parent.Parent.FullName
    foreach ($folder in 'Specs', 'Config\Tuning', 'Scenarios') {
        $to = Join-Path $stagedProject $folder
        if (Test-Path $to) { Remove-Item -Recurse -Force $to }
        New-Item -ItemType Directory -Force (Split-Path -Parent $to) | Out-Null
        Copy-Item -Recurse -Force (Join-Path $RepoRoot $folder) $to
    }
    return $stagedProject
}

function Update-StagedGame {
    # Builds the Development game, cooks and stages its content, and copies what is not cooked (Update-StagedFiles).
    # Returns @{ Ok; Line (why, when not Ok); Exe; Project; Steps }. -SkipBuild: the executable as it is; -SkipCook: the stage as it is.
    param([switch]$SkipBuild, [switch]$SkipCook)
    $steps = [ordered]@{}
    $exe = Join-Path $RepoRoot 'Binaries\Win64\DictatorSandbox.exe'
    if (-not $SkipBuild) {
        $lines = @(& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $script:ToolsDir 'build.ps1') -Target DictatorSandbox -Configuration Development | ForEach-Object { "$_" })
        $steps['build'] = @($lines | Where-Object { $_.Trim() })[0]
        if ($LASTEXITCODE -ne 0) { return @{ Ok = $false; Line = "the Development game's build: $($steps['build'])"; Steps = $steps } }
    }
    if (-not (Test-Path $exe)) { return @{ Ok = $false; Line = "no Development game at $exe (build it: no -SkipBuild)"; Steps = $steps } }
    if (-not $SkipCook) {
        Wait-EngineRoom -NeedGB 4 -What 'the cook'
        $uat = Join-Path (Get-EngineRoot) 'Engine\Build\BatchFiles\RunUAT.bat'
        $uatLog = Join-Path $RepoRoot 'Saved\Pack\uat.log'
        New-Item -ItemType Directory -Force (Split-Path -Parent $uatLog) | Out-Null
        $arguments = "BuildCookRun -project=`"$ProjectFile`" -noP4 -platform=Win64 -clientconfig=Development -skipbuild -cook -CookAll -stage -pak -stagingdirectory=`"$(Get-StagedRoot)`" -unattended -utf8output -nocompileeditor"
        $cookStarted = Get-Date
        $run = Invoke-Process -FilePath $env:ComSpec -ArgumentString "/c `"`"$uat`" $arguments > `"$uatLog`" 2>&1`"" -TimeoutSec 10800
        $steps['cook'] = "exit $($run.ExitCode) in $([math]::Round(((Get-Date) - $cookStarted).TotalMinutes, 1)) min"
        if ($run.ExitCode -ne 0) {
            $last = @(Get-Content $uatLog -Tail 400 | Where-Object { $_ -match 'Error|error:' } | Select-Object -Last 3)
            return @{ Ok = $false; Line = "BuildCookRun (exit $($run.ExitCode)); see Saved\Pack\uat.log: $($last -join ' | ')"; Steps = $steps }
        }
    }
    $stagedExe = Get-StagedGameExe
    if (-not $stagedExe) { return @{ Ok = $false; Line = "no staged Development game under $(Get-StagedRoot) (cook it: no -SkipCook)"; Steps = $steps } }
    $project = Update-StagedFiles -StagedExe $stagedExe
    $steps['loose_files'] = 'Specs, Config\Tuning, Scenarios copied'
    return @{ Ok = $true; Line = ''; Exe = $stagedExe; Project = $project; Steps = $steps }
}

function Get-CookedGameForRun {
    # For a tool's -Cooked: the staged game with what is not cooked brought up to date, or a reason it cannot run. The content is the
    # stage's own: after a change to an asset or a map, Tools\stage.ps1 cooks it again. Returns @{ Exe; Why }.
    $stagedExe = Get-StagedGameExe
    if (-not $stagedExe) { return @{ Exe = $null; Why = "no cooked game under $(Get-StagedRoot): make it with Tools\stage.ps1" } }
    $built = Join-Path $RepoRoot 'Binaries\Win64\DictatorSandbox.exe'
    if (-not (Test-Path $built)) { return @{ Exe = $null; Why = "no Development game at ${built}: Tools\stage.ps1 builds it" } }
    Update-StagedFiles -StagedExe $stagedExe | Out-Null
    return @{ Exe = $stagedExe; Why = $null }
}
