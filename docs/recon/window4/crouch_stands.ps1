# fall.crouch on the stand of three seeds with a viewer at 70 cm (C33: attempts begun afraid, turned back and how they came down):
# off, on, and on with getup.strict_release 1. One tool after another (each fills nine processes of the pool).
#   powershell -ExecutionPolicy Bypass -File docs\recon\window4\crouch_stands.ps1
$repo = Resolve-Path (Join-Path $PSScriptRoot '..\..\..')
Set-Location $repo
$log = Join-Path $repo 'Saved\Recon\window4\crouch_stands.txt'
'' | Set-Content $log
foreach ($run in @(@('w4_near_off', ''), @('w4_near_crouch', 'fall.crouch=1'), @('w4_near_crouch_s1', 'fall.crouch=1,getup.strict_release=1'))) {
    $label = $run[0]
    $tune = $run[1]
    $arguments = @('-ExecutionPolicy', 'Bypass', '-File', 'Tools\getup-seeds.ps1', '-Label', $label, '-Near', '70')
    if ($tune) { $arguments += @('-Tune', $tune) }
    "== $label ($tune) $(Get-Date -Format 'HH:mm:ss')" | Add-Content $log
    & powershell @arguments *>> $log
}
"== done $(Get-Date -Format 'HH:mm:ss')" | Add-Content $log
