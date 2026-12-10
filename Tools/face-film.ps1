# The lids filmed close in one call (docs/face.md, part F1 and section 9): a scenario of held states of the face is rendered from
# each view, a sheet a view with a picture a state, and with -TuneB or -CharacterB the same again beside it, before over after.
#   powershell -ExecutionPolicy Bypass -File Tools\face-film.ps1 -Tag lids_now
#   ... -Name face_lids              the scenario (default): open at 1.2 s, blink 0.5 at 2.2, 0.75 at 3.4, shut at 4.8, then the
#                                    brows up at 6.4, the squint at 7.6 and the frown at 8.8
#   ... -File <path.json>            a scenario file from anywhere
#   ... -Views "left,right,quarter,profile,above"   the views (default these five; also both, face), or -Views all
#   ... -Times "1.2,2.2,3.4,4.8" -Labels "open,blink 0.5,blink 0.75,shut"   the states (default these four; -States all the
#                                    scenario's seven)
#   ... -Tune "name=value,..."       tuning values of the first row (none: the files as they are)
#   ... -TuneB "name=value,..."      a second row with these values added
#   ... -CharacterB SandboxNPC70     a second row on another MetaHuman of Content\MetaHumans (without grooms and clothes)
#   ... -Before <tag>                the first row is not filmed: it is an earlier call's (its first row, Saved\Films\<tag>_<view>_a),
#                                    and this call's film is the second. For a change that takes a build of the face: film
#                                    before the build, build, film again with -Before
#   ... -LabelA, -LabelB             the rows' names on the sheets (default "a" and "b")
#   ... -Diff                        with a second row: how far each picture of it differs from the first row's, pixel by pixel
#   ... -TileH 400                   the height of one picture on a sheet
# Every film goes through one call of Tools\film.ps1 (one queue, up to four rendered processes side by side). Writes
# Saved\Films\<Tag>\<view>.png, a sheet a view; each film's own pictures are in Saved\Films\<Tag>_<view>_a and _b
# (shot_<time>.png). Prints FACE FILM OK with the sheets. Exit code: 0 every sheet was written, 1 not.
param(
    [string]$Tag,
    [string]$Name = 'face_lids',
    [string]$File,
    [string]$Views = 'left,right,quarter,profile,above',
    [string]$Times = '1.2,2.2,3.4,4.8',
    [string]$Labels = 'open,blink 0.5,blink 0.75,shut',
    [string]$States,
    [string]$Tune,
    [string]$TuneB,
    [string]$CharacterB,
    [string]$Before,
    [string]$LabelA = 'a',
    [string]$LabelB = 'b',
    [switch]$Diff,
    [int]$TileH = 400
)
. "$PSScriptRoot\common.ps1"
$culture = [System.Globalization.CultureInfo]::InvariantCulture

# The cameras of docs/face.md, section 9 (place; aim; field of view): the body stands at the origin and faces +y, its left eye at +x.
$cameras = [ordered]@{
    both    = '0,45,159.3;0,8,159.3;18'
    left    = '3.2,38,157.7;3.2,8,157.7;10'
    right   = '-3.2,38,157.7;-3.2,8,157.7;10'
    quarter = '24,34,158.5;3.2,8,157.7;10'
    profile = '40,10,158;3.2,8.5,157.7;10'
    above   = '0,36,174;0,8,157.7;14'
    face    = '0,50,156;0,0,154;30'
}
if (-not $Tag) { Write-Output 'FACE FILM ERROR: give -Tag <name> (the output is Saved\Films\<Tag>)'; exit 1 }
if ($Tag -notmatch '^[A-Za-z0-9_\-\.]+$') { Write-Output "FACE FILM ERROR: -Tag takes letters, digits, '_', '-' and '.', not '$Tag'"; exit 1 }
if ($States -eq 'all') { $Times = '1.2,2.2,3.4,4.8,6.4,7.6,8.8'; $Labels = 'open,blink 0.5,blink 0.75,shut,brows up,squint,frown' }
elseif ($States) { Write-Output "FACE FILM ERROR: -States takes 'all', not '$States' (other states: -Times and -Labels)"; exit 1 }
$viewNames = @($Views -split ',' | ForEach-Object { $_.Trim() } | Where-Object { $_ })
if ($Views -eq 'all') { $viewNames = @($cameras.Keys) }
foreach ($view in $viewNames) {
    if (-not $cameras.Contains($view)) { Write-Output "FACE FILM ERROR: no view '$view' (there are: $(@($cameras.Keys) -join ', '))"; exit 1 }
}
$timeList = @($Times -split ',' | ForEach-Object { [double]::Parse($_.Trim(), $culture) })
$labelList = @($Labels -split ',' | ForEach-Object { $_.Trim() })
if ($labelList.Count -ne $timeList.Count) { Write-Output "FACE FILM ERROR: $($timeList.Count) times and $($labelList.Count) labels"; exit 1 }

$sourceFile = Join-Path $RepoRoot "Scenarios\$Name.json"
if ($File) { $sourceFile = [System.IO.Path]::GetFullPath($File); $Name = [System.IO.Path]::GetFileNameWithoutExtension($File) }
if (-not (Test-Path $sourceFile)) { Write-Output "FACE FILM ERROR: $sourceFile does not exist"; exit 1 }
$outDir = Join-Path $RepoRoot "Saved\Films\$Tag"
if (Test-Path $outDir) { Remove-Item $outDir -Recurse -Force }
New-Item -ItemType Directory -Force $outDir | Out-Null

# The face's own life (its blinks, its eyes' look and their small moves, its answers to the body) is off in these films, each
# unless the call names its value: a picture is of the state its moment keys, and a blink or a look of the face's own would
# change it (decisions 318 and 324 to 326).
$lifeOff = (@('face.blink', 'face.gaze', 'face.darts', 'face.react') | Where-Object { "$Tune,$TuneB" -notmatch ([regex]::Escape($_) + '=') } | ForEach-Object { "$_=0" }) -join ','
if ($lifeOff) { $Tune = (@($lifeOff, $Tune) | Where-Object { $_ }) -join ',' }

# The rows: the scenario as it is, and the second row's with other values or another character.
$rows = @(@{ Suffix = 'a'; Label = $LabelA; Tune = $Tune; File = $sourceFile; Tag = $Tag; Filmed = $true })
if ($Before) {
    if ($TuneB -or $CharacterB) { Write-Output 'FACE FILM ERROR: -Before is the first row itself; it does not go with -TuneB or -CharacterB'; exit 1 }
    foreach ($view in $viewNames) {
        if (-not (Test-Path (Join-Path $RepoRoot "Saved\Films\${Before}_${view}_a\sheet.png"))) { Write-Output "FACE FILM ERROR: no film Saved\Films\${Before}_${view}_a to be the first row"; exit 1 }
    }
    $rows = @(@{ Suffix = 'a'; Label = $LabelA; Tune = ''; File = $sourceFile; Tag = $Before; Filmed = $false },
        @{ Suffix = 'b'; Label = $LabelB; Tune = $Tune; File = $sourceFile; Tag = $Tag; Filmed = $true })
}
elseif ($TuneB -or $CharacterB) {
    $second = @{ Suffix = 'b'; Label = $LabelB; Tune = (@($Tune, $TuneB) | Where-Object { $_ }) -join ','; File = $sourceFile; Tag = $Tag; Filmed = $true }
    if ($CharacterB) {
        $text = ConvertTo-CharacterScenario -Text ([System.IO.File]::ReadAllText($sourceFile)) -Character $CharacterB
        if (-not $text) { Write-Output "FACE FILM ERROR: $CharacterB cannot be put in its scenario (the CHARACTER NOTE above says why)"; exit 1 }
        $second.File = Join-Path $outDir "$Name.json"
        [System.IO.File]::WriteAllText($second.File, $text)
    }
    $rows += $second
}
elseif ($Diff) { Write-Output 'FACE FILM ERROR: -Diff needs a second row (-TuneB, -CharacterB or -Before)'; exit 1 }

# A film ends a little after its last picture: the scenario's later states are not rendered for nothing.
$duration = [Math]::Round((($timeList | Measure-Object -Maximum).Maximum + 0.4), 2)
$filmList = @()
foreach ($view in $viewNames) {
    foreach ($row in ($rows | Where-Object { $_.Filmed })) {
        $entry = [ordered]@{ file = $row.File; tag = "$($row.Tag)_${view}_$($row.Suffix)"; camera = $cameras[$view]; times = $Times; labels = $Labels
            crop_w = 1.0; cols = $timeList.Count; tile_h = $TileH; duration = $duration }
        if ($row.Tune) { $entry.tune = $row.Tune }
        $filmList += $entry
    }
}
$listFile = Join-Path $outDir 'films.json'
[System.IO.File]::WriteAllText($listFile, (ConvertTo-Json @($filmList) -Depth 6))
$started = Get-Date
$printed = @(& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'film.ps1') -Films $listFile)
$seconds = [Math]::Round(((Get-Date) - $started).TotalSeconds, 0)
$printed | Where-Object { $_ -match '^(FILMS|FILM ERROR|FILM WARNING|SCENARIO (FAIL|ERROR|WARNING))' } | ForEach-Object { Write-Output "  $_" }

# A sheet a view: each row's sheet under its name, the first row on top.
Add-Type -AssemblyName System.Drawing
$sheets = @()
$missing = @()
foreach ($view in $viewNames) {
    $parts = @()
    foreach ($row in $rows) {
        $sheet = Join-Path $RepoRoot "Saved\Films\$($row.Tag)_${view}_$($row.Suffix)\sheet.png"
        if (-not (Test-Path $sheet)) { $missing += "${view}_$($row.Suffix)"; continue }
        $parts += @{ Row = $row; Image = [System.Drawing.Image]::FromFile($sheet) }
    }
    if ($parts.Count -ne $rows.Count) { $parts | ForEach-Object { $_.Image.Dispose() }; continue }
    $band = 30
    $width = ($parts | ForEach-Object { $_.Image.Width } | Measure-Object -Maximum).Maximum
    $height = ($parts | ForEach-Object { $_.Image.Height + $band } | Measure-Object -Sum).Sum
    $bitmap = New-Object System.Drawing.Bitmap ([int]$width), ([int]$height)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    $graphics.Clear([System.Drawing.Color]::Black)
    $font = New-Object System.Drawing.Font 'Consolas', 14
    $y = 0
    foreach ($part in $parts) {
        $text = "$view, $($part.Row.Label)"
        $said = "$($part.Row.Tune)"
        if ($lifeOff -and $said.StartsWith($lifeOff)) { $said = $said.Substring($lifeOff.Length).TrimStart(',') }
        if ($said) { $text += "  ($said)" }
        $graphics.DrawString($text, $font, [System.Drawing.Brushes]::Yellow, 6, $y + 4)
        $graphics.DrawImage($part.Image, 0, $y + $band, $part.Image.Width, $part.Image.Height)
        $y += $part.Image.Height + $band
        $part.Image.Dispose()
    }
    $graphics.Dispose(); $font.Dispose()
    $target = Join-Path $outDir "$view.png"
    $bitmap.Save($target, [System.Drawing.Imaging.ImageFormat]::Png)
    $bitmap.Dispose()
    $sheets += $target
}

# How far the second row's pictures are from the first row's.
$differences = @()
if ($Diff -and $missing.Count -eq 0) {
    $pairs = @()
    foreach ($view in $viewNames) {
        foreach ($time in $timeList) {
            $shot = 'shot_{0}.png' -f $time.ToString('F3', $culture)
            $pairs += "`"$(Join-Path $RepoRoot "Saved\Films\$($rows[0].Tag)_${view}_a\$shot")`" `"$(Join-Path $RepoRoot "Saved\Films\$($rows[1].Tag)_${view}_b\$shot")`""
        }
    }
    $measured = Invoke-Process -FilePath 'python' -ArgumentString "`"$(Join-Path $PSScriptRoot 'python\picture_diff.py')`" $($pairs -join ' ')" -TimeoutSec 300 -CaptureOutput
    $index = 0
    foreach ($line in $measured.Output) {
        $one = $null
        try { $one = $line | ConvertFrom-Json } catch { }
        if (-not $one) { continue }
        $view = $viewNames[[Math]::Floor($index / $timeList.Count)]
        $label = $labelList[$index % $timeList.Count]
        $index++
        $entry = [ordered]@{ view = $view; state = $label; ok = [bool]$one.ok }
        if ($one.ok) { $entry.differ_share = $one.differ_share; $entry.differ_over_2_share = $one.differ_over_2_share; $entry.largest = $one.largest; $entry.mean = $one.mean }
        else { $entry.error = $one.error }
        $differences += $entry
    }
    if ($differences.Count -ne $viewNames.Count * $timeList.Count) { Write-Output "  FACE FILM WARNING: $($differences.Count) of $($viewNames.Count * $timeList.Count) pairs of pictures were compared" }
    $same = @($differences | Where-Object { $_.ok -and $_.largest -eq 0 }).Count
    Write-Output ("  pictures of '{0}' against '{1}': {2} of {3} the same to the pixel" -f $LabelB, $LabelA, $same, $differences.Count)
    foreach ($entry in ($differences | Where-Object { -not $_.ok -or $_.largest -gt 0 })) {
        if ($entry.ok) { Write-Output ("    {0,-8} {1,-11} {2:P2} of the pixels differ ({3:P2} by more than 2 of 255), the largest difference {4}, the mean {5}" -f $entry.view, $entry.state, $entry.differ_share, $entry.differ_over_2_share, $entry.largest, $entry.mean) }
        else { Write-Output "    $($entry.view) $($entry.state): $($entry.error)" }
    }
}
Write-JsonFile -Path (Join-Path $outDir 'face-film.json') -Object ([ordered]@{ ok = ($missing.Count -eq 0); tag = $Tag; scenario = $Name; views = $viewNames; times = $timeList; labels = $labelList
        rows = @($rows | ForEach-Object { [ordered]@{ label = $_.Label; tune = "$($_.Tune)"; file = $_.File } }); sheets = $sheets; missing = $missing; differences = $differences; seconds = $seconds })
if ($missing.Count -gt 0) {
    Write-Output "FACE FILM ERROR: $($missing.Count) of $($viewNames.Count * $rows.Count) films have no sheet: $($missing -join ', ')"
    exit 1
}
Write-Output "FACE FILM OK: $($sheets.Count) sheets, $($rows.Count) row(s) of $($timeList.Count) states, in $outDir ($seconds s)"
$sheets | ForEach-Object { Write-Output "  $_" }
exit 0
