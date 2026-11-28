# fall.crouch on decision 79's 90 hits while rising (docs/recon/window3/rising_hits.ps1's files: protect_hit_rising_trunk's body struck
# at five moments of the rise, on the head, the chest and a thigh, from behind and from the front, with 15, 50 and 120 N*s), at
# getup.strict_release 0 and 1, each with fall.crouch 0 and 1, through one sweep. Read: the head's speed down after the cover (C16 and
# C33: under 2.0 m/s by hand, under 3.2 for blows), the cover's first forearm in place (C34: 0.6 s), the largest command jump (C25), the
# world's pull on the falling body, the end state.
#   powershell -ExecutionPolicy Bypass -File docs\recon\window4\crouch_hits.ps1 [-Name w4_crouch_hits] [-Extra "fall.crouch_blend_s=0.1"]
param(
    [string]$Name = 'w4_crouch_hits',
    [string]$Sets = '|getup.strict_release=1|fall.crouch=1|getup.strict_release=1,fall.crouch=1',
    [switch]$ReadOnly
)
$repo = Resolve-Path (Join-Path $PSScriptRoot '..\..\..')
Set-Location $repo
$out = Join-Path $repo 'Saved\Recon\window4\rising_hits'
if (-not $ReadOnly) {
    if (Test-Path $out) { Remove-Item $out -Recurse -Force }
    New-Item -ItemType Directory -Force $out | Out-Null
    $base = Get-Content (Join-Path $repo 'Scenarios\protect_hit_rising_trunk.json') -Raw | ConvertFrom-Json
    $count = 0
    foreach ($t in @(3.3, 3.6, 3.9, 4.2, 4.5)) {
        foreach ($bodyName in @('head', 'spine_04', 'thigh_r')) {
            foreach ($ns in @(15, 50, 120)) {
                foreach ($way in @(@(1, 0, 0), @(-1, 0, 0))) {
                    $s = $base | ConvertTo-Json -Depth 20 | ConvertFrom-Json
                    $tag = '{0}_{1}_{2}_{3}' -f ([int]($t * 10)), $bodyName, $ns, ($(if ($way[0] -gt 0) { 'x' } else { 'mx' }))
                    $s.name = "rising_hit_$tag"
                    $s.events = @([ordered]@{ t = $t; type = 'impulse'; body = $bodyName; impulse_ns = $ns; direction = $way })
                    $s.expect = [ordered]@{ max_joint_stretch_cm = 2.0 }
                    $s | ConvertTo-Json -Depth 20 | Set-Content (Join-Path $out "rising_hit_$tag.json") -Encoding utf8
                    $count++
                }
            }
        }
    }
    "$count scenario files in $out"
    $log = Join-Path $repo "Saved\Recon\window4\${Name}_sweep.txt"
    & powershell -ExecutionPolicy Bypass -File Tools\sweep.ps1 -Name $Name -Files $out -Sets $Sets -Metrics 'control.end_state' *> $log
    Get-Content $log | Select-Object -First 2
}
# The figures, run by run: every metrics.json under the sweep.
$rows = foreach ($m in Get-ChildItem (Join-Path $repo "Saved\Sweeps\$Name") -Recurse -Filter metrics.json) {
    $j = Get-Content $m.FullName -Raw | ConvertFrom-Json
    $cover = @($j.control.behaviour.covers) | Select-Object -First 1
    $fall = $j.control.authority.states.falling
    $runLog = Join-Path $m.Directory.FullName 'run.log'
    $crouched = (Test-Path $runLog) -and [bool](Select-String -Path $runLog -Pattern 'a fall from a crouch' -SimpleMatch -Quiet)
    $parts = $m.Directory.Name -split '_'
    $ns = [int]$parts[$parts.Count - 2]
    [pscustomobject]@{
        run = $m.Directory.Name
        set = $m.Directory.Parent.Name
        ns = $ns
        covered = [bool]$cover
        crouched = $crouched
        head_down_mps = if ($cover -and $null -ne $cover.head_down_mps) { [double]$cover.head_down_mps } else { $null }
        one_within_s = if ($cover -and $null -ne $cover.one_within_s) { [double]$cover.one_within_s } else { $null }
        jump_nm = [double]$j.control.pose.command_jump_max_nm
        falling_peak = if ($fall) { [double]$fall.peak } else { 0.0 }
        end_state = $j.control.end_state
    }
}
$rows | Export-Csv (Join-Path $repo "Saved\Recon\window4\$Name.csv") -NoTypeInformation
function Get-Median([double[]]$v) { if ($v.Count -eq 0) { return $null }; $s = $v | Sort-Object; if ($s.Count % 2) { return $s[[int][math]::Floor($s.Count / 2)] }; return ($s[$s.Count / 2 - 1] + $s[$s.Count / 2]) / 2 }
foreach ($g in ($rows | Group-Object set | Sort-Object Name)) {
    $c = @($g.Group | Where-Object { $_.covered -and $null -ne $_.head_down_mps })
    $h = [double[]]@($c | ForEach-Object { $_.head_down_mps })
    $h120 = [double[]]@($c | Where-Object { $_.ns -eq 120 } | ForEach-Object { $_.head_down_mps })
    $w = [double[]]@($c | Where-Object { $null -ne $_.one_within_s } | ForEach-Object { $_.one_within_s })
    '{0}: runs {1}, covered {2}, crouched {3}; head median {4:N2} m/s, over 2.0 {5}, over 3.2 {6}, max {7:N2}; after 120 N*s median {8:N2}, over 3.2 {9}; cover one within median {10:N2} s, over 0.6 {11}, none {12}; jump max {13:N0} N*m; falling peak median {14:N2}; standing {15}' -f `
        $g.Name, $g.Count, $c.Count, @($g.Group | Where-Object crouched).Count, (Get-Median $h), @($h | Where-Object { $_ -gt 2.0 }).Count,
        @($h | Where-Object { $_ -gt 3.2 }).Count, ($h | Measure-Object -Maximum).Maximum, (Get-Median $h120), @($h120 | Where-Object { $_ -gt 3.2 }).Count,
        (Get-Median $w), @($w | Where-Object { $_ -gt 0.6 }).Count, ($c.Count - $w.Count), ($g.Group | Measure-Object jump_nm -Maximum).Maximum,
        (Get-Median ([double[]]@($c | ForEach-Object { $_.falling_peak }))), @($g.Group | Where-Object { $_.end_state -eq 'Standing' }).Count
}
