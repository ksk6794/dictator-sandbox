# A haircut grown as strands on a face by a spec and put into the project as a groom bound to that face (no network):
#   powershell -ExecutionPolicy Bypass -File Tools\hair.ps1 -Name SandboxNPC70W -Spec Specs\hair\balding_short.json -Preview
# Steps: grow (Blender, Tools\python\hair_groom.py: the strands on the face mesh that metahuman-head.ps1 -Steps texout wrote,
# -FaceFbx for another; Saved\Tools\hair\<Name>_<spec>\hair.abc, hair_report.json with the density reached by zone, and with
# -Preview Cycles pictures of the head from five sides), import (the editor, Tools\python\hair_import.py: the groom
# /Game/HeadImport/<Name>/Hair/Hair_<spec>, its material M_Hair_<spec> (the spec's "material"; -Material, JSON, instead: roughness, specular, scatter,
# tint) and its binding to the face, Hair_<spec>_Binding). Run the import again after every build of the face. Then
# Tools\character-manifest.ps1 -Name <Name> puts the grooms of Content\HeadImport\<Name>\Hair into its manifest, Specs\characters\<Name>.json,
# which every scenario run with SANDBOX_NPC=<Name> runs on (AQ-25).
# Blender: SANDBOX_BLENDER, else the newest under C:\Program Files\Blender Foundation. Prints HAIR OK or HAIR ERROR.
# -TimeoutSec <s>: each step's process's time limit, Blender's or the editor's (default 1800).
param(
    [string]$Name = 'SandboxNPC70W',
    [string]$Spec = 'Specs\hair\balding_short.json',
    [string]$Steps = 'grow,import',
    [string]$FaceFbx = '',
    [string]$Material = '',
    [switch]$Preview,
    [int]$TimeoutSec = 1800
)
. "$PSScriptRoot\common.ps1"
$stepList = @($Steps.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ })
foreach ($s in $stepList) { if ($s -notin 'grow', 'import') { Write-Output "HAIR ERROR: unknown step '$s' (grow, import)"; exit 1 } }
$specPath = if ([System.IO.Path]::IsPathRooted($Spec)) { $Spec } else { Join-Path $RepoRoot $Spec }
if (-not (Test-Path $specPath)) { Write-Output "HAIR ERROR: no spec $specPath"; exit 1 }
$specName = [System.IO.Path]::GetFileNameWithoutExtension($specPath)
$groomName = "Hair_$specName"
$outDir = Join-Path $ToolsOut "hair\$($Name)_$specName"
New-Item -ItemType Directory -Force $outDir | Out-Null
$abc = Join-Path $outDir 'hair.abc'

if ('grow' -in $stepList) {
    if (-not $FaceFbx) {
        $found = Get-ChildItem (Join-Path $ToolsOut 'metahuman_head') -Recurse -Filter "built_$($Name)_FaceMesh.fbx" -ErrorAction SilentlyContinue |
            Sort-Object LastWriteTime -Descending | Select-Object -First 1
        if (-not $found) { Write-Output "HAIR ERROR: no face mesh of $Name on disk: Tools\metahuman-head.ps1 -Name $Name -Steps texout first, or -FaceFbx"; exit 1 }
        $FaceFbx = $found.FullName
    }
    $blender = $env:SANDBOX_BLENDER
    if (-not $blender) {
        $blender = Get-ChildItem 'C:\Program Files\Blender Foundation' -Directory -ErrorAction SilentlyContinue | Sort-Object Name -Descending |
            ForEach-Object { Join-Path $_.FullName 'blender.exe' } | Where-Object { Test-Path $_ } | Select-Object -First 1
    }
    if (-not $blender -or -not (Test-Path $blender)) { Write-Output "HAIR ERROR: Blender not found (SANDBOX_BLENDER)"; exit 1 }
    if (Test-Path $abc) { Remove-Item $abc -Force }
    $script = Join-Path $PSScriptRoot 'python\hair_groom.py'
    $arguments = "-b --python `"$script`" -- `"$FaceFbx`" `"$specPath`" `"$outDir`"" + $(if ($Preview) { ' preview' } else { '' })
    $run = Invoke-Process -FilePath $blender -ArgumentString $arguments -TimeoutSec $TimeoutSec -CaptureOutput
    $run.Output | Set-Content -Path (Join-Path $outDir 'blender.log') -Encoding UTF8
    $verdict = @($run.Output | Where-Object { $_ -like 'HAIR GROOM OK*' })
    if ($verdict.Count -eq 0 -or -not (Test-Path $abc)) {
        Write-Output "HAIR ERROR: growing failed; see $(Join-Path $outDir 'blender.log')"
        exit 1
    }
}

if ('import' -in $stepList) {
    if (-not (Test-Path $abc)) { Write-Output "HAIR ERROR: no ${abc}: the grow step first"; exit 1 }
    Stop-PoolForContent 'HAIR'
    $editor = Join-Path (Get-EngineRoot) 'Engine\Binaries\Win64\UnrealEditor.exe'
    $result = Join-Path $outDir 'import.json'
    $log = Join-Path $outDir 'import.log'
    if (Test-Path $result) { Remove-Item $result -Force }
    $env:SANDBOX_HAIR_ABC = $abc
    $env:SANDBOX_HAIR_DEST = "/Game/HeadImport/$Name/Hair"
    $env:SANDBOX_HAIR_NAME = $groomName
    $env:SANDBOX_HAIR_FACE = "/Game/MetaHumans/$Name/Face/SKM_$($Name)_FaceMesh"
    $env:SANDBOX_HAIR_MATERIAL = if ($Material) { $Material } else {
        $fromSpec = (Get-Content $specPath -Raw -Encoding UTF8 | ConvertFrom-Json).material
        if ($fromSpec) { $fromSpec | ConvertTo-Json -Compress } else { '{}' }
    }
    $env:SANDBOX_RESULT = $result
    $arguments = "`"$ProjectFile`" -ExecutePythonScript=`"$(Join-Path $PSScriptRoot 'python\hair_import.py')`" -nohmd -DisablePlugins=OpenXR -nosplash -nopause -unattended -abslog=`"$log`""
    $null = Invoke-Process -FilePath $editor -ArgumentString $arguments -TimeoutSec $TimeoutSec
    $imported = Read-JsonFile $result
    if (-not $imported -or -not $imported.ok) {
        Write-Output "HAIR ERROR: the import failed: $(if ($imported) { $imported.error } else { "no result; see $log" })"
        exit 1
    }
}

$report = Read-JsonFile (Join-Path $outDir 'hair_report.json')
$line = if ($report) {
    $zones = ($report.reached.PSObject.Properties | ForEach-Object { "$($_.Name) $([math]::Round(100 * $_.Value.share))%" }) -join ', '
    "$($report.strands_grown) strands, $($report.points) points; reached: $zones"
} else { '' }
Write-Output "HAIR OK: $Name, $groomName ($($stepList -join ',')). $line Results: $outDir"
exit 0
