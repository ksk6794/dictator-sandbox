# Puts NVIDIA's DLSS plugin for Unreal Engine 5.8 into the project's Plugins folder from the zip NVIDIA gives
# (developer.nvidia.com/rtx/dlss, "Download UE 5.8 DLSS Plugin"; the owner downloads it, as it is behind NVIDIA's licence).
# Only DLSS Super Resolution and DLAA are taken: the plugin DLSS and the one it needs, StreamlineNGXCommon; Streamline's
# frame generation, Reflex, NIS and the samples stay in the zip. The copies are not committed (third-party binaries, about
# 2.4 GB with their symbols); bootstrap does not need them: without them the project builds and runs as before.
# r.NGX.DLSS.Enable is 0 by default: every run with -VR switches DLSS on through Config\HeadsetCVars.txt (decision 581,
# docs/headset-performance.md, D8); a desktop run asks for it by its own console variables.
#   powershell -ExecutionPolicy Bypass -File Tools\dlss.ps1                       the newest zip of the plugin in Downloads
#   ... -Zip <path>                                                               a zip of its own
#   ... -Remove                                                                   takes the plugin out of the project
# Prints `DLSS OK: ...`, `DLSS REMOVED`, or `DLSS ERROR: ...`; exit code 0 or 1.
param([string]$Zip, [switch]$Remove)
. "$PSScriptRoot\common.ps1"

$plugins = Join-Path $RepoRoot 'Plugins'
$taken = @('DLSS', 'StreamlineNGXCommon')

# A pool's process holds the plugins it started with; it is stopped first, as before any change to what an engine loads.
$why = Stop-Pool
if ($why) { Write-Output "DLSS ERROR: the pool did not stop: $why (Tools\pool.ps1 -Status)"; exit 1 }
$running = @(Get-EngineProcesses).Count
if ($running -gt 0) { Write-Output "DLSS ERROR: $running engine process(es) run; the plugin's files may be held open. Wait for them to end."; exit 1 }

if ($Remove) {
    foreach ($name in $taken) {
        $path = Join-Path $plugins $name
        if (Test-Path $path) { Remove-Item $path -Recurse -Force }
    }
    if ((Test-Path $plugins) -and -not (Get-ChildItem $plugins -Force)) { Remove-Item $plugins -Force }
    Write-Output 'DLSS REMOVED: the project builds and runs without it; build.ps1 next'
    exit 0
}

if (-not $Zip) {
    $downloads = Join-Path $env:USERPROFILE 'Downloads'
    $found = @(Get-ChildItem $downloads -Filter '*UE5.8*DLSS*Plugin*.zip' -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending)
    if ($found.Count -eq 0) { Write-Output "DLSS ERROR: no zip of the plugin for UE 5.8 in $downloads (developer.nvidia.com/rtx/dlss, 'Download UE 5.8 DLSS Plugin')"; exit 1 }
    $Zip = $found[0].FullName
}
if (-not (Test-Path $Zip)) { Write-Output "DLSS ERROR: no file $Zip"; exit 1 }

Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::OpenRead($Zip)
try {
    $descriptor = $archive.Entries | Where-Object { $_.FullName -eq 'Plugins/DLSS/DLSS.uplugin' } | Select-Object -First 1
    if (-not $descriptor) { Write-Output "DLSS ERROR: $Zip holds no Plugins/DLSS/DLSS.uplugin"; exit 1 }
    $reader = New-Object IO.StreamReader($descriptor.Open())
    $text = $reader.ReadToEnd()
    $reader.Dispose()
    $plugin = $text | ConvertFrom-Json
    if (-not ([string]$plugin.EngineVersion).StartsWith('5.8')) { Write-Output "DLSS ERROR: the zip's plugin is for engine $($plugin.EngineVersion), not 5.8"; exit 1 }

    foreach ($name in $taken) {
        $path = Join-Path $plugins $name
        if (Test-Path $path) { Remove-Item $path -Recurse -Force }
    }
    $count = 0
    $bytes = 0
    foreach ($entry in $archive.Entries) {
        $parts = $entry.FullName.Split('/')
        if ($parts.Count -lt 3 -or $parts[0] -ne 'Plugins' -or $taken -notcontains $parts[1]) { continue }
        if (-not $entry.Name) { continue }
        # Windows on Arm is not a platform of this project.
        if ($entry.FullName -match '/WinArm64/|/UnrealEditor-WinArm64') { continue }
        $target = Join-Path $RepoRoot ($entry.FullName -replace '/', '\')
        $folder = Split-Path $target
        if (-not (Test-Path $folder)) { New-Item -ItemType Directory -Force $folder | Out-Null }
        [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, $target, $true)
        $count++
        $bytes += $entry.Length
    }
}
finally { $archive.Dispose() }

Write-Output ("DLSS OK: plugin {0} for engine {1} in Plugins\DLSS and Plugins\StreamlineNGXCommon, {2} files, {3:N2} GB, from {4}; build.ps1 next" -f $plugin.VersionName, $plugin.EngineVersion, $count, ($bytes / 1GB), (Split-Path $Zip -Leaf))
exit 0
