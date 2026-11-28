# After the independent reader's fixes (the fourth window, 20:24): build, the 90 hits again, the suite at 0 against audit_before, the suite
# with fall.crouch 1, the made-up headset's walk with the kick, M4's verb scenarios, the throw's film. Logs in Saved\Recon\window4\after_*.txt.
#   powershell -ExecutionPolicy Bypass -File docs\recon\window4\after_review.ps1
$repo = Resolve-Path (Join-Path $PSScriptRoot '..\..\..')
Set-Location $repo
$dir = Join-Path $repo 'Saved\Recon\window4'
& powershell -ExecutionPolicy Bypass -File Tools\build.ps1 *> (Join-Path $dir 'after_build.txt')
& powershell -ExecutionPolicy Bypass -File Tools\pool.ps1 -Start *> (Join-Path $dir 'after_pool.txt')
& powershell -ExecutionPolicy Bypass -File docs\recon\window4\crouch_hits.ps1 *> (Join-Path $dir 'after_hits.txt')
& powershell -ExecutionPolicy Bypass -File Tools\suite.ps1 -Baseline audit_before *> (Join-Path $dir 'after_suite_off.txt')
& powershell -ExecutionPolicy Bypass -File Tools\suite.ps1 -Tune "fall.crouch=1" -Label w4_crouch_on *> (Join-Path $dir 'after_suite_on.txt')
$moved = foreach ($d in Get-ChildItem (Join-Path $repo 'Saved\Suites\w4_crouch_on') -Directory) {
    $a = Join-Path $d.FullName 'metrics.json'; $b = Join-Path $repo "Saved\Scenarios\$($d.Name)\metrics.json"
    if ((Test-Path $a) -and (Test-Path $b) -and ((Get-Content $a -Raw | ConvertFrom-Json).hashes.bodies -ne (Get-Content $b -Raw | ConvertFrom-Json).hashes.bodies)) { $d.Name }
}
"$(@($moved).Count) moved: $($moved -join ', ')" | Set-Content (Join-Path $dir 'after_suite_moved.txt') -Encoding utf8
& powershell -ExecutionPolicy Bypass -File Tools\record-replay.ps1 -Walk -Tune "tools.headset.kick=1" *> (Join-Path $dir 'after_walk.txt')
& powershell -ExecutionPolicy Bypass -File docs\recon\window4\m4_verbs.ps1 *> (Join-Path $dir 'after_verbs.txt')
& powershell -ExecutionPolicy Bypass -File Tools\film.ps1 -Films docs\recon\window4\m4_films.json *> (Join-Path $dir 'after_films.txt')
"done $(Get-Date -Format 'HH:mm:ss')" | Add-Content (Join-Path $dir 'after_suite_moved.txt') -Encoding utf8
