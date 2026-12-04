# Audit 10: several films of two halves, "before | after", rendered through one call of Tools\film.ps1 and joined side by side
# as Tools\film-pair.ps1 joins one.
#   powershell -ExecutionPolicy Bypass -File docs\recon\audit10\pairs.ps1 -Pairs <pairs.json>
# The list: a JSON array of { "tag": <the pair's folder under Saved\Films>, "name": <a scenario of Scenarios\> or "file": <a path>,
# "file_a": <another scenario file for the left half, for a before no tuning value gives>, "tune_a": "a=1", "tune_b": "a=2",
# "around": 3, "span": 5, "every": 0.066, "camera": "420,0,105;0,0,90;50", "duration": 10 }.
param([Parameter(Mandatory = $true)][string]$Pairs, [string]$LabelA = '', [string]$LabelB = '')
. "$PSScriptRoot\..\..\..\Tools\common.ps1"
# Windows PowerShell reads a script without a byte order mark in the machine's code page: the labels by their code points.
if (-not $LabelA) { $LabelA = -join [char[]](0x0414, 0x041E) }
if (-not $LabelB) { $LabelB = -join [char[]](0x041F, 0x041E, 0x0421, 0x041B, 0x0415) }
$ffmpeg = Get-Command ffmpeg -ErrorAction SilentlyContinue
if (-not $ffmpeg) { Write-Output 'PAIRS ERROR: ffmpeg is not installed'; exit 1 }
# ConvertFrom-Json of Windows PowerShell hands a JSON array on as one object: the pipe takes it apart.
$asked = @((Get-Content $Pairs -Raw -Encoding UTF8 | ConvertFrom-Json) | ForEach-Object { $_ })
$films = @()
$made = @()
foreach ($one in $asked) {
    $tag = [string]$one.tag
    $outDir = Join-Path $RepoRoot "Saved\Films\$tag"
    New-Item -ItemType Directory -Force $outDir | Out-Null
    $sides = @()
    foreach ($suffix in 'a', 'b') {
        $path = if ($suffix -eq 'a' -and $one.file_a) { [string]$one.file_a } elseif ($one.file) { [string]$one.file } else { Join-Path $RepoRoot "Scenarios\$($one.name).json" }
        $scenario = Read-JsonFile ([System.IO.Path]::GetFullPath($path))
        if (-not $scenario) { Write-Output "PAIRS ERROR: $path does not exist"; exit 1 }
        # A film is for looking at the whole of its time.
        if ($scenario.PSObject.Properties['end_when_standing_s']) { $scenario.PSObject.Properties.Remove('end_when_standing_s') }
        $source = Join-Path $outDir "side_$suffix.json"
        [System.IO.File]::WriteAllText($source, ($scenario | ConvertTo-Json -Depth 12))
        $sideTag = "${tag}_$suffix"
        $video = Join-Path $RepoRoot "Saved\Films\$sideTag\film.mp4"
        if (Test-Path $video) { Remove-Item $video -Force }
        $entry = [ordered]@{ file = $source; tag = $sideTag; around = [double]$one.around; span = [double]$one.span; every = $(if ($one.every) { [double]$one.every } else { 0.066 }); camera = $(if ($one.camera) { [string]$one.camera } else { 'side' }); video = $true }
        $tune = if ($suffix -eq 'a') { [string]$one.tune_a } else { [string]$one.tune_b }
        if ($tune) { $entry.tune = $tune }
        if ($one.duration) { $entry.duration = [double]$one.duration }
        $films += $entry
        $sides += $video
    }
    $made += @{ Tag = $tag; Dir = $outDir; Videos = $sides }
}
$listFile = Join-Path $RepoRoot 'Saved\Films\a10_pairs_list.json'
[System.IO.File]::WriteAllText($listFile, (ConvertTo-Json @($films) -Depth 6))
$printed = @(& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $RepoRoot 'Tools\film.ps1') -Films $listFile)
$printed | Where-Object { $_ -match '^(FILM WARNING|FILM ERROR|FILMS|SCENARIO FAIL)' } | Select-Object -Unique | ForEach-Object { Write-Output ("  " + $_.Substring(0, [Math]::Min(220, $_.Length))) }
$font = 'C\:/Windows/Fonts/arial.ttf'
$draw = "drawtext=fontfile='$font':x=14:y=14:fontsize=30:fontcolor=yellow:box=1:boxcolor=black@0.6:boxborderw=6"
$bad = 0
foreach ($pair in $made) {
    if (-not ((Test-Path $pair.Videos[0]) -and (Test-Path $pair.Videos[1]))) { Write-Output "PAIR ERROR: $($pair.Tag): a side made no video"; $bad++; continue }
    $out = Join-Path $pair.Dir 'pair.mp4'
    if (Test-Path $out) { Remove-Item $out -Force }
    $filter = "[0:v]$draw`:text='$LabelA'[a];[1:v]$draw`:text='$LabelB'[b];[a][b]hstack=inputs=2"
    $null = Invoke-Process -FilePath $ffmpeg.Source -TimeoutSec 300 -ArgumentString "-y -loglevel error -i `"$($pair.Videos[0])`" -i `"$($pair.Videos[1])`" -filter_complex `"$filter`" -pix_fmt yuv420p `"$out`""
    if (Test-Path $out) { Write-Output "PAIR OK: $out" } else { Write-Output "PAIR ERROR: $($pair.Tag): ffmpeg made no pair"; $bad++ }
}
if ($bad) { exit 1 }
