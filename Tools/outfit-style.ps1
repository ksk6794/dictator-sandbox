# A bought outfit's look set by a spec (FR-68): its garments' colour textures painted with a pixel camouflage and put on the
# dressed character's clothes.
#   powershell -ExecutionPolicy Bypass -File Tools\outfit-style.ps1 -Name SandboxNPC70W
#   ... -Spec Specs\clothes\uniform_emr.json     the cloth (pixel, blots, colours, seed) and each garment: the texture it is painted
#                                                from, the mesh its UVs are measured on, what is set on its material
#   ... -Steps export,paint,apply                export: the editor writes the garments' own textures and meshes to the work
#                                                directory (once; again only after another outfit); paint: Tools\python\outfit_paint.py
#                                                (numpy, scipy, Pillow; no editor); apply: the editor imports the painted textures
#                                                and sets them on the character's clothing material instances
# A build of the character makes its clothing material instances again: -Steps apply after every build, as the colour of the
# engine's own garment is set again (Tools\metahuman-outfit.ps1 -ColorOnly). The outfit is dressed and built first
# (Tools\metahuman-outfit.ps1 -Package). Prints OUTFIT STYLE OK or ERROR; the work directory is Saved\Tools\outfit_style\<spec>.
# -TimeoutSec <s>: each step's process's time limit, the editor's or Python's (default 1800).
param(
    [string]$Name = 'SandboxNPC70W',
    [string]$Spec = 'Specs\clothes\uniform_emr.json',
    [string]$Steps = 'export,paint,apply',
    [int]$TimeoutSec = 1800
)
. "$PSScriptRoot\common.ps1"
$editor = Join-Path (Get-EngineRoot) 'Engine\Binaries\Win64\UnrealEditor.exe'
$specPath = (Resolve-Path (Join-Path $RepoRoot $Spec) -ErrorAction SilentlyContinue).Path
if (-not $specPath) { $specPath = (Resolve-Path $Spec -ErrorAction SilentlyContinue).Path }
if (-not $specPath) { Write-Output "OUTFIT STYLE ERROR: no spec $Spec"; exit 1 }
$work = Join-Path $ToolsOut ("outfit_style\" + [System.IO.Path]::GetFileNameWithoutExtension($specPath))
New-Item -ItemType Directory -Force $work | Out-Null
$wanted = @($Steps.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ })
foreach ($step in $wanted) {
    if (@('export', 'paint', 'apply') -notcontains $step) { Write-Output "OUTFIT STYLE ERROR: no step '$step' (export, paint, apply)"; exit 1 }
}

function Invoke-EditorStep([string]$Step) {
    $result = Join-Path $work "$Step.json"
    $log = Join-Path $work "$Step.log"
    if (Test-Path $result) { Remove-Item $result -Force }
    $env:SANDBOX_RESULT = $result
    $env:SANDBOX_OUTFIT_SPEC = $specPath
    $env:SANDBOX_OUTFIT_WORK = $work
    $env:SANDBOX_OUTFIT_STEPS = $Step
    $env:SANDBOX_MH_NAME = $Name
    $arguments = "`"$ProjectFile`" -ExecutePythonScript=`"$(Join-Path $PSScriptRoot 'python\outfit_style.py')`" -nohmd -DisablePlugins=OpenXR -nosplash -nopause -unattended -abslog=`"$log`""
    $null = Invoke-Process -FilePath $editor -ArgumentString $arguments -TimeoutSec $TimeoutSec
    $read = Read-JsonFile $result
    if (-not $read -or -not $read.ok) {
        Write-Output "OUTFIT STYLE ERROR: the $Step step failed: $(if ($read) { $read.error } else { "no result ($log)" })"
        exit 1
    }
    return $read
}

foreach ($step in $wanted) {
    if ($step -eq 'paint') {
        # judged by a report this run wrote, not by an earlier run's
        $report = Join-Path $work 'paint.json'
        if (Test-Path $report) { Remove-Item $report -Force }
        $run = Invoke-Process -FilePath 'python' -ArgumentString "`"$(Join-Path $PSScriptRoot 'python\outfit_paint.py')`" `"$specPath`" `"$work`"" -TimeoutSec $TimeoutSec -CaptureOutput
        if ($run.ExitCode -ne 0 -or -not (Test-Path (Join-Path $work 'paint.json'))) {
            Write-Output "OUTFIT STYLE ERROR: the paint step failed: $(@($run.Output | Select-Object -Last 3) -join ' | ')"
            exit 1
        }
    } else {
        # apply writes the character's materials and meshes; export only reads them
        if ($step -eq 'apply') { Stop-PoolForContent 'OUTFIT STYLE' }
        $null = Invoke-EditorStep $step
    }
}
Write-Output "OUTFIT STYLE OK: $Name, steps $($wanted -join ', '). Work: $work"
exit 0
