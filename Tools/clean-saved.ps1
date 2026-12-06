# Removes the runs under Saved\ older than 12 hours: the folders the tools write a run, a label or a film into, which grew to 505 GB
# by 1 December 2026 (Saved\Matrix\getup_seeds alone 210 GB: 709 labels of 0.3 to 0.4 GB).
#   powershell -ExecutionPolicy Bypass -File Tools\clean-saved.ps1 [-Hours 12] [-DryRun] [-Keep "Films\l7_*,Sweeps\w8_lift"]
# Prints CLEAN OK or CLEAN FAIL first, then how much went and how much is free; writes Saved\Tools\clean.json.
# Exit code: 0 done (or the dry run listed), 1 something could not be removed, 2 refused (the pool did not stop or an engine process runs).
#
# What goes: every entry directly under Saved\Matrix, Films, Sweeps, Suites, Checks, Recon and Natural, and every label under
# Saved\Matrix\getup_seeds, written last more than -Hours ago. What stays whatever its age: Saved\Natural\before_track (natural.ps1
# -Baseline reads it), anything -Keep names (paths relative to Saved\, a * matches), and every other folder of Saved\: Baselines
# (what baseline.ps1 compares against), Recordings (a person's hands, made once), PosePrior, Backups, Bench (bench.ps1 -Against),
# Scenarios and Tools (the latest runs, which baselines and natural.ps1 read), Pool, Queue.
# A published page of films keeps working without its local films; only making it again needs them.
# The pool is stopped first (Stop-Pool, as a build does); with any other engine process running it refuses, since a run may be
# writing into the folders it clears.
param(
    [double]$Hours = 12,
    [switch]$DryRun,
    [string]$Keep = ''
)
. "$PSScriptRoot\common.ps1"

$resultFile = Join-Path $ToolsOut 'clean.json'
$saved = Join-Path $RepoRoot 'Saved'
$folders = @('Matrix', 'Films', 'Sweeps', 'Suites', 'Checks', 'Recon', 'Natural')
$keepPatterns = @('Natural\before_track') + @($Keep -split ',' | ForEach-Object { $_.Trim().TrimEnd('\') } | Where-Object { $_ })

function Test-Kept {
    param([string]$Relative)
    foreach ($pattern in $keepPatterns) { if ($Relative -like $pattern) { return $true } }
    return $false
}

if (-not $DryRun) {
    $poolWhy = Stop-Pool
    $engines = @(Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.ProcessName -like 'UnrealEditor*' })
    if ($poolWhy -or $engines.Count -gt 0) {
        $why = if ($poolWhy) { "the pool did not stop: $poolWhy" } else { "$($engines.Count) engine processes run" }
        Write-Host "CLEAN FAIL: refused, $why; nothing removed"
        Write-JsonFile $resultFile @{ verdict = 'refused'; why = $why }
        exit 2
    }
}

$cut = (Get-Date).AddHours(-$Hours)
$targets = New-Object System.Collections.Generic.List[object]
foreach ($folder in $folders) {
    $path = Join-Path $saved $folder
    if (-not (Test-Path $path)) { continue }
    foreach ($item in Get-ChildItem $path -Force) {
        $relative = "$folder\$($item.Name)"
        if ($folder -eq 'Matrix' -and $item.Name -eq 'getup_seeds' -and $item.PSIsContainer) {
            foreach ($label in Get-ChildItem $item.FullName -Force) {
                $labelRelative = "$relative\$($label.Name)"
                if ($label.LastWriteTime -lt $cut -and -not (Test-Kept $labelRelative)) { $targets.Add($label) }
            }
            continue
        }
        if ($item.LastWriteTime -lt $cut -and -not (Test-Kept $relative)) { $targets.Add($item) }
    }
}

$drive = Get-PSDrive ((Split-Path -Qualifier $saved).TrimEnd(':'))
$freeBefore = $drive.Free

if ($DryRun) {
    $rows = foreach ($target in $targets) {
        $bytes = if ($target.PSIsContainer) {
            (Get-ChildItem $target.FullName -Recurse -File -Force -ErrorAction SilentlyContinue | Measure-Object Length -Sum).Sum
        } else { $target.Length }
        [pscustomobject]@{ path = $target.FullName.Substring($saved.Length + 1); gb = [math]::Round([double]$bytes / 1GB, 2) }
    }
    $total = [math]::Round((@($rows) | Measure-Object gb -Sum).Sum, 1)
    Write-Host "CLEAN OK: dry run, $($targets.Count) entries older than $Hours h, $total GB would go; nothing removed"
    @($rows) | Sort-Object gb -Descending | Select-Object -First 20 | Format-Table -AutoSize | Out-String | Write-Host
    Write-JsonFile $resultFile @{ verdict = 'dry_run'; hours = $Hours; entries = $targets.Count; gb = $total; rows = @($rows) }
    exit 0
}

$failed = New-Object System.Collections.Generic.List[string]
foreach ($target in $targets) {
    # rd is several times faster than Remove-Item on folders of tens of thousands of small files.
    # rd's complaint of a file in use is an error record under common.ps1's Stop; what stays is counted below instead.
    if ($target.PSIsContainer) {
        $ErrorActionPreference = 'Continue'
        cmd /c rd /s /q "`"$($target.FullName)`"" 2>$null | Out-Null
        $ErrorActionPreference = 'Stop'
    }
    else { Remove-Item -LiteralPath $target.FullName -Force -ErrorAction SilentlyContinue }
    if (Test-Path -LiteralPath $target.FullName) { $failed.Add($target.FullName.Substring($saved.Length + 1)) }
}

$drive = Get-PSDrive ((Split-Path -Qualifier $saved).TrimEnd(':'))
$freedGb = [math]::Round(($drive.Free - $freeBefore) / 1GB, 1)
$freeGb = [math]::Round($drive.Free / 1GB, 1)
$removed = $targets.Count - $failed.Count
if ($failed.Count -gt 0) {
    Write-Host "CLEAN FAIL: $($failed.Count) of $($targets.Count) entries could not be removed; $freedGb GB freed, $freeGb GB free"
    $failed | Select-Object -First 20 | ForEach-Object { Write-Host "  $_" }
} else {
    Write-Host "CLEAN OK: $removed entries older than $Hours h removed, $freedGb GB freed, $freeGb GB free"
}
Write-JsonFile $resultFile @{
    verdict = $(if ($failed.Count -gt 0) { 'fail' } else { 'ok' }); hours = $Hours; removed = $removed
    failed = @($failed); freed_gb = $freedGb; free_gb = $freeGb; kept = $keepPatterns
}
exit $(if ($failed.Count -gt 0) { 1 } else { 0 })
