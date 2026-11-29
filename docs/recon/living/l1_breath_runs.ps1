# L1, step 2: everything a written claim about the breath rests on, for one setting: the check set (the suite, the knockdowns, the
# push matrix, the scorecard, the stand on three seeds), then the stands with a viewer at 70 cm, pressed by 300 N, held by one hand
# and by two (docs\recon\window5\stands.ps1), one tool after another: each fills the machine by itself.
#   powershell -ExecutionPolicy Bypass -File docs\recon\living\l1_breath_runs.ps1 -Settings "l1_b00=;l1_b10=behaviour.breath=1,behaviour.breath_after_s=1.0"
# A setting is <label>=<tuning>, an empty tuning the files as they are. What each printed: Saved\Recon\living\<label>_*.log.
param([Parameter(Mandatory = $true)][string]$Settings, [string]$What = 'suite,knockdowns,matrix,natural,seeds', [string]$Stands = 'near,press,hold1,hold2')
$root = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$logs = Join-Path $root 'Saved\Recon\living'
New-Item -ItemType Directory -Force $logs | Out-Null
foreach ($setting in $Settings.Split(';')) {
    $at = $setting.IndexOf('=')
    $label = $setting.Substring(0, $at).Trim()
    $tune = $setting.Substring($at + 1).Trim()
    Write-Output "=== $label ($tune) $(Get-Date -Format 'HH:mm:ss')"
    if ($What) {
        $arguments = @('-What', $What, '-Label', $label)
        if ($tune) { $arguments += @('-Tune', $tune) }
        & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $root 'Tools\checks.ps1') @arguments *> (Join-Path $logs "${label}_checks.log")
        Get-Content (Join-Path $logs "${label}_checks.log") | Where-Object { $_ -match '^(CHECKS|SUITE|MATRIX|KNOCKDOWNS|GETUP|NATURAL|  \w+:)' } | Select-Object -First 14 | ForEach-Object { Write-Output "    $_" }
    }
    if ($Stands) {
        $arguments = @('-Label', $label, '-Only', $Stands)
        if ($tune) { $arguments += @('-Tune', $tune) }
        & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $root 'docs\recon\window5\stands.ps1') @arguments
    }
}
Write-Output "=== done $(Get-Date -Format 'HH:mm:ss')"
