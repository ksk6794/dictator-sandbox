# fall.crouch on the stands a press or a hold reaches (a press's rising force and a grip that closes are hits: the suite's getup_pressed,
# getup_pressed_two_hands moved with it on): three seeds pressed by 300 N, held by one hand, held by two, each off and on.
#   powershell -ExecutionPolicy Bypass -File docs\recon\window4\crouch_held.ps1
$repo = Resolve-Path (Join-Path $PSScriptRoot '..\..\..')
Set-Location $repo
$log = Join-Path $repo 'Saved\Recon\window4\crouch_held.txt'
'' | Set-Content $log -Encoding utf8
foreach ($run in @(@('w4_press_off', @('-PressN', '300'), ''), @('w4_press_on', @('-PressN', '300'), 'fall.crouch=1'),
        @('w4_hold1_off', @('-HoldHands', '1'), ''), @('w4_hold1_on', @('-HoldHands', '1'), 'fall.crouch=1'),
        @('w4_hold2_off', @('-HoldHands', '2'), ''), @('w4_hold2_on', @('-HoldHands', '2'), 'fall.crouch=1'))) {
    $arguments = @('-ExecutionPolicy', 'Bypass', '-File', 'Tools\getup-seeds.ps1', '-Label', $run[0]) + $run[1]
    if ($run[2]) { $arguments += @('-Tune', $run[2]) }
    "== $($run[0]) $(Get-Date -Format 'HH:mm:ss')" | Add-Content $log -Encoding utf8
    & powershell @arguments 2>&1 | Where-Object { $_ -match 'GETUP SEEDS|seed \d' } | ForEach-Object { "$_" } | Add-Content $log -Encoding utf8
}
"== done $(Get-Date -Format 'HH:mm:ss')" | Add-Content $log -Encoding utf8
