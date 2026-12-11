# Removes the runs under Saved\ older than a day: the folders the tools write a run, a label or a film into, which grew to 505 GB
# by 1 December 2026 (Saved\Matrix\getup_seeds alone 210 GB: 709 labels of 0.3 to 0.4 GB).
#   powershell -ExecutionPolicy Bypass -File Tools\clean-saved.ps1 [-Hours 24] [-DryRun] [-Keep "Films\l7_*,Sweeps\w8_lift"]
# Prints CLEAN OK or CLEAN FAIL first, then how much went, how much Saved\ still holds (AQ-32's measure, read from the gate's
# nights) and how much is free; writes Saved\Tools\clean.json.
# Exit code: 0 done (or the dry run listed), 1 something could not be removed, 2 refused (the pool did not stop or an engine process runs).
#
# What goes: every entry directly under Saved\Matrix, Films, Sweeps, Suites, Checks, Recon and Natural, and every label under
# Saved\Matrix\getup_seeds, written last more than -Hours ago. Of Saved\Baselines, the folders of Saved\Bench and the stamped
# copies of Saved\Backups, also written last more than -Hours ago, all but the newest -KeepBaselines, -KeepBench and -KeepBackups
# of each, and but those whose name CLAUDE.md or a tool names (the suite's baseline, w8_bench, Natural's before_track);
# a bench's small <name>.json, which bench.ps1 -Against reads, and the scripts and patches of Backups stay. These three grew to 30 GB
# by 7 December 2026 (235 baselines of 60 MB, 33 benches of 0.5 GB, 359 copies). What stays whatever its age:
# Saved\Natural\before_track (natural.ps1 -Baseline reads it), anything -Keep names (paths relative to Saved\, a * matches), and
# every other folder of Saved\: Recordings (a person's hands, made once), PosePrior, Scenarios and Tools (the latest runs, which
# baselines and natural.ps1 read), Pool, Queue.
# Then the old versions of Git LFS files in .git\lfs that no recent commit needs (git lfs prune --verify-remote: only those the
# server is asked and holds; 33 GB of past builds of the MetaHuman by 7 December 2026); -NoLfs leaves them. A failed prune (no
# network) is a warning, not a failure of the cleaning.
# A published page of films keeps working without its local films; only making it again needs them.
# The pool is stopped first (Stop-Pool, as a build does); with any other engine process running it refuses, since a run may be
# writing into the folders it clears.
param(
    [double]$Hours = 24,
    [switch]$DryRun,
    [string]$Keep = '',
    [int]$KeepBaselines = 5,
    [int]$KeepBench = 3,
    [int]$KeepBackups = 5,
    [switch]$NoLfs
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

# Every word of CLAUDE.md, docs\commands.md (its commands in full since AQ-31) and the tools: a baseline or a bench they name stays. Not docs\: its journal names nearly every baseline
# ever taken (209 of 235 on 7 December 2026), as history; a suite of weeks ago differs from today's in every scenario anyway.
$namedWords = New-Object 'System.Collections.Generic.HashSet[string]'
$textFiles = @(Get-Item (Join-Path $RepoRoot 'CLAUDE.md'), (Join-Path $RepoRoot 'docs\commands.md')) +
    @(Get-ChildItem (Join-Path $RepoRoot 'Tools') -File | Where-Object { $_.Extension -in '.ps1', '.json', '.md' })
foreach ($file in $textFiles) {
    foreach ($match in [regex]::Matches([IO.File]::ReadAllText($file.FullName), '[A-Za-z0-9_\-]+')) { [void]$namedWords.Add($match.Value) }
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

# Baselines, benches and backups: the newest few of each and every one a document or a tool names stay.
$kept = @{ Baselines = $KeepBaselines; Bench = $KeepBench; Backups = $KeepBackups }
foreach ($folder in 'Baselines', 'Bench', 'Backups') {
    $path = Join-Path $saved $folder
    if (-not (Test-Path $path)) { continue }
    $entries = @(Get-ChildItem $path -Directory -Force | Sort-Object LastWriteTime -Descending)
    foreach ($item in ($entries | Select-Object -Skip $kept[$folder])) {
        $relative = "$folder\$($item.Name)"
        if ($item.LastWriteTime -ge $cut -or (Test-Kept $relative)) { continue }
        if ($folder -ne 'Backups' -and $namedWords.Contains($item.Name)) { continue }
        $targets.Add($item)
    }
}

# Git LFS's old versions; git's progress on stderr is merged by cmd, which common.ps1's Stop would take for an error.
function Invoke-LfsPrune {
    param([switch]$Preview)
    $arguments = if ($Preview) { '--dry-run' } else { '--verify-remote' }
    $ErrorActionPreference = 'Continue'
    $lines = @(cmd /c "git -C `"$RepoRoot`" lfs prune $arguments 2>&1")
    $code = $LASTEXITCODE
    $ErrorActionPreference = 'Stop'
    $text = ($lines | ForEach-Object { "$_" }) -join "`n"
    $gb = 0.0
    if ($text -match '\(([\d\.]+)\s*(KB|MB|GB|TB|B)\)') {
        $gb = [math]::Round([double]$matches[1] * @{ B = 1; KB = 1KB; MB = 1MB; GB = 1GB; TB = 1TB }[$matches[2]] / 1GB, 1)
    }
    # The preview says "6393 files would be pruned (33 GB)", the prune itself "Deleting objects: 100% (6393/6393)".
    $files = if ($text -match '(\d+) files? would be pruned') { [int]$matches[1] }
        elseif ($text -match 'Deleting objects:[^\(]*\((\d+)/') { [int]$matches[1] } else { 0 }
    return [pscustomobject]@{ ok = ($code -eq 0); files = $files; gb = $gb; tail = (@($lines) | Select-Object -Last 3) -join ' | ' }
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
    $lfs = if ($NoLfs) { $null } else { Invoke-LfsPrune -Preview }
    $lfsText = if (-not $lfs) { '' } elseif ($lfs.ok) { "; Git LFS: $($lfs.files) old files, $($lfs.gb) GB would go" } else { "; Git LFS: the preview failed ($($lfs.tail))" }
    Write-Host "CLEAN OK: dry run, $($targets.Count) entries older than $Hours h, $total GB would go$lfsText; nothing removed"
    @($rows) | Sort-Object gb -Descending | Select-Object -First 20 | Format-Table -AutoSize | Out-String | Write-Host
    Write-JsonFile $resultFile @{ verdict = 'dry_run'; hours = $Hours; entries = $targets.Count; gb = $total; rows = @($rows); lfs = $lfs }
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

$lfs = if ($NoLfs) { $null } else { Invoke-LfsPrune }
$lfsText = if (-not $lfs) { '' } elseif ($lfs.ok) { "; Git LFS: $($lfs.files) old files pruned" } else { "; WARNING: Git LFS's prune failed ($($lfs.tail))" }

$drive = Get-PSDrive ((Split-Path -Qualifier $saved).TrimEnd(':'))
$freedGb = [math]::Round(($drive.Free - $freeBefore) / 1GB, 1)
$freeGb = [math]::Round($drive.Free / 1GB, 1)
$removed = $targets.Count - $failed.Count
# What Saved\ holds after the cleaning (about 25 s for half a million files).
$savedBytes = 0L
foreach ($file in ([IO.DirectoryInfo]$saved).EnumerateFiles('*', [IO.SearchOption]::AllDirectories)) { $savedBytes += $file.Length }
$savedGb = [math]::Round($savedBytes / 1GB, 1)
if ($failed.Count -gt 0) {
    Write-Host "CLEAN FAIL: $($failed.Count) of $($targets.Count) entries could not be removed$lfsText; $freedGb GB freed, Saved $savedGb GB, $freeGb GB free"
    $failed | Select-Object -First 20 | ForEach-Object { Write-Host "  $_" }
} else {
    Write-Host "CLEAN OK: $removed entries older than $Hours h removed$lfsText; $freedGb GB freed, Saved $savedGb GB, $freeGb GB free"
}
Write-JsonFile $resultFile @{
    verdict = $(if ($failed.Count -gt 0) { 'fail' } else { 'ok' }); hours = $Hours; removed = $removed
    failed = @($failed); freed_gb = $freedGb; saved_gb = $savedGb; free_gb = $freeGb; kept = $keepPatterns; lfs = $lfs
}
exit $(if ($failed.Count -gt 0) { 1 } else { 0 })
