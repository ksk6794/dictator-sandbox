# What share of each eye's picture the headset's lenses hide, asked of SteamVR itself (docs/headset-performance.md, D2):
# the engine's OpenXR plugin was given no mask by SteamVR, so every pass shades the corners no lens shows. This reads the
# mask from SteamVR's own interface, without the engine: how much a mask would save, before anything is built.
#   powershell -ExecutionPolicy Bypass -File Tools\lens-mask.ps1
#   ... -Out <dir>                  output directory (default Saved\Tools\lens_mask)
#
# SteamVR has to be running with the headset connected; nothing is started and nothing is drawn (a background
# application of OpenVR, in a venv of its own, Saved\Tools\venv_openvr, made the first time: the package `openvr`).
# Prints `LENS MASK OK: ...` with each eye's hidden share, `LENS MASK NONE` when SteamVR has no mask for the headset;
# writes <Out>\lens_mask.json with the triangles.
param(
    [string]$Out
)
. "$PSScriptRoot\common.ps1"

if (-not $Out) { $Out = Join-Path $ToolsOut 'lens_mask' }
New-Item -ItemType Directory -Force $Out | Out-Null
if (-not (Get-Process -Name 'vrserver' -ErrorAction SilentlyContinue)) {
    Write-Output 'LENS MASK ERROR: SteamVR is not running (no vrserver); start it with the headset connected.'
    exit 2
}
$venv = Join-Path $ToolsOut 'venv_openvr'
$venvPython = Join-Path $venv 'Scripts\python.exe'
if (-not (Test-Path $venvPython)) {
    & python -m venv $venv
    & $venvPython -m pip install -q -r (Join-Path $PSScriptRoot 'python\requirements-openvr.txt')
}
if (-not (Test-Path $venvPython)) { Write-Output "LENS MASK ERROR: could not make the venv $venv"; exit 2 }
& $venvPython (Join-Path $PSScriptRoot 'python\lens_mask.py') (Join-Path $Out 'lens_mask.json')
exit $LASTEXITCODE
