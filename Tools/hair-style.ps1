# A wardrobe groom styled by a spec: its strands laid along the skin, combed, cut and filled (decision 277; no network):
#   powershell -ExecutionPolicy Bypass -File Tools\hair-style.ps1                     the spec Specs\hair\hairloss_combed.json
#   ... -Spec <path.json>                                                              another spec
#   ... -Steps style,import                                                            without the export (its files on disk)
#   ... -TimeoutSec <s>                                                                each step's process's time limit (default 1800)
# Steps: export (the editor: the groom's strands and the face's surface to Saved\Tools\hair_style\<spec>, by
# USandboxGroomStrands), style (Python with numpy and scipy, Tools\python\hair_style.py: styled.sgs and report.json), import
# (the editor, Tools\python\hair_style_editor.py: the spec's "styled" copy of the groom made again from the groom with the
# styled strands, and its binding to the face, <styled>_Binding). Run it again after every build of the face (the binding is
# per face mesh, and the build gives the groom back as the wardrobe has it). Prints HAIR STYLE OK or HAIR STYLE ERROR.
param(
    [string]$Spec = 'Specs\hair\hairloss_combed.json',
    [string]$Steps = 'export,style,import',
    [int]$TimeoutSec = 1800
)
. "$PSScriptRoot\common.ps1"
$stepList = @($Steps.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ })
foreach ($s in $stepList) { if ($s -notin 'export', 'style', 'import') { Write-Output "HAIR STYLE ERROR: unknown step '$s' (export, style, import)"; exit 1 } }
$specPath = if ([System.IO.Path]::IsPathRooted($Spec)) { $Spec } else { Join-Path $RepoRoot $Spec }
if (-not (Test-Path $specPath)) { Write-Output "HAIR STYLE ERROR: no spec $specPath"; exit 1 }
$specData = Get-Content $specPath -Raw -Encoding UTF8 | ConvertFrom-Json
$outDir = Join-Path $ToolsOut "hair_style\$([System.IO.Path]::GetFileNameWithoutExtension($specPath))"
New-Item -ItemType Directory -Force $outDir | Out-Null

function Invoke-StyleEditor([string]$Step) {
    $editor = Join-Path (Get-EngineRoot) 'Engine\Binaries\Win64\UnrealEditor.exe'
    $result = Join-Path $outDir "$Step.json"
    $log = Join-Path $outDir "$Step.log"
    if (Test-Path $result) { Remove-Item $result -Force }
    $env:SANDBOX_STYLE_STEP = $Step
    $env:SANDBOX_STYLE_GROOM = $specData.groom
    $env:SANDBOX_STYLE_FACE = $specData.face
    $env:SANDBOX_STYLE_STYLED = $specData.styled
    $env:SANDBOX_STYLE_DIR = $outDir
    $env:SANDBOX_RESULT = $result
    $arguments = "`"$ProjectFile`" -ExecutePythonScript=`"$(Join-Path $PSScriptRoot 'python\hair_style_editor.py')`" -nohmd -DisablePlugins=OpenXR -nosplash -nopause -unattended -abslog=`"$log`""
    $null = Invoke-Process -FilePath $editor -ArgumentString $arguments -TimeoutSec $TimeoutSec
    $done = Read-JsonFile $result
    if (-not $done -or -not $done.ok) {
        Write-Output "HAIR STYLE ERROR: the $Step step failed: $(if ($done) { $done.error } else { "no result; see $log" })"
        exit 1
    }
    return $done
}

if ('export' -in $stepList) { $null = Invoke-StyleEditor 'export' }
if ('style' -in $stepList) {
    $report = Join-Path $outDir 'report.json'
    if (Test-Path $report) { Remove-Item $report -Force }
    $script = Join-Path $PSScriptRoot 'python\hair_style.py'
    $run = Invoke-Process -FilePath 'python' -ArgumentString "`"$script`" `"$specPath`" `"$(Join-Path $outDir 'original.sgs')`" `"$(Join-Path $outDir 'face.sms')`" `"$(Join-Path $outDir 'styled.sgs')`" `"$report`"" -TimeoutSec $TimeoutSec -CaptureOutput
    $run.Output | Set-Content -Path (Join-Path $outDir 'style.log') -Encoding UTF8
    if (-not (Test-Path $report)) { Write-Output "HAIR STYLE ERROR: styling failed (numpy and scipy installed?); see $(Join-Path $outDir 'style.log')"; exit 1 }
}
if ('import' -in $stepList) {
    # the import writes the styled groom and its binding; export only reads
    Stop-PoolForContent 'HAIR STYLE'
    $imported = Invoke-StyleEditor 'import'
}

$summary = Read-JsonFile (Join-Path $outDir 'report.json')
$line = if ($summary) { "$($summary.strands_before) strands to $($summary.strands_after) ($($summary.added) added, $($summary.cut_at_hairline) cut at the hairline)." } else { '' }
Write-Output "HAIR STYLE OK: $($specData.styled) ($($stepList -join ',')). $line Results: $outDir"
exit 0
