# The player's hands as a person's bare hands, cut from a MetaHuman's body (decision 494; no network):
#   powershell -ExecutionPolicy Bypass -File Tools\player-hands.ps1
# The editor (Tools\python\player_hands.py) duplicates the body mesh once a side as /Game/PlayerHands/SKM_HumanHand_l and _r, keeps of
# its LOD 0 the hand and -ForearmCm of the forearm behind the wrist (each corner's largest bone weight), closes the cut, and keeps the
# body's skeleton and skin material. effectors.hand.mesh_human 1 shows them instead of the XR mannequin's hands. Run again after a build
# of the -Source body. Prints PLAYER HANDS OK or PLAYER HANDS ERROR; Saved\Tools\player_hands\result.json.
# -TimeoutSec <s>: the editor's time limit (default 1200).
param(
    [string]$Source = '/Game/MetaHumans/SandboxNPC/Body/SKM_SandboxNPC_BodyMesh',
    [double]$ForearmCm = 6,
    [int]$TimeoutSec = 1200
)
. "$PSScriptRoot\common.ps1"
$outDir = Join-Path $ToolsOut 'player_hands'
New-Item -ItemType Directory -Force $outDir | Out-Null
Stop-PoolForContent 'PLAYER HANDS'
$editor = Join-Path (Get-EngineRoot) 'Engine\Binaries\Win64\UnrealEditor.exe'
$result = Join-Path $outDir 'result.json'
$log = Join-Path $outDir 'editor.log'
if (Test-Path $result) { Remove-Item $result -Force }
$env:SANDBOX_HANDS_SOURCE = $Source
$env:SANDBOX_HANDS_DEST = '/Game/PlayerHands'
$env:SANDBOX_HANDS_FOREARM_CM = [string]$ForearmCm
$env:SANDBOX_RESULT = $result
$arguments = "`"$ProjectFile`" -ExecutePythonScript=`"$(Join-Path $PSScriptRoot 'python\player_hands.py')`" -nohmd -DisablePlugins=OpenXR -nosplash -nopause -unattended -abslog=`"$log`""
$null = Invoke-Process -FilePath $editor -ArgumentString $arguments -TimeoutSec $TimeoutSec
$done = Read-JsonFile $result
if (-not $done -or -not $done.ok) {
    Write-Output "PLAYER HANDS ERROR: $(if ($done) { $done.error } else { "no result; see $log" })"
    exit 1
}
$sides = @(foreach ($s in 'l', 'r') { $side = $done.sides.$s; "$s $($side.triangles_left) triangles, $($side.holes_filled) hole(s) closed" }) -join '; '
Write-Output "PLAYER HANDS OK: $sides; /Game/PlayerHands. Results: $outDir"
exit 0
