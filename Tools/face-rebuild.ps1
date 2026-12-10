# The six steps that every build of the face asks for again, in their order (AQ-31, decision 556): a build of the character makes
# the lash materials, the clothing materials, the grooms' colours, the styled grooms' bindings and the skin's materials and wrinkle
# maps anew, and each of these steps puts its part back.
#   powershell -ExecutionPolicy Bypass -File Tools\face-rebuild.ps1                 all six, after `metahuman.ps1 -Name SandboxNPC70W -Steps build -Quality HIGH`
#   ... -Steps "hair,brows"      some of them, in the order below whatever the order given
#   ... -Name <character>        another character for the lashes, the clothes' look and the colours (default SandboxNPC70W); the hair,
#                                the brows and the wrinkle maps are SandboxNPC70W's whatever -Name says (their specs name it)
#   ... -DryRun                  prints the commands and runs none
#
# The steps:
#   lashes  Tools\metahuman-head.ps1 -Steps lashes -LashesSpec Specs\face\lashes.json   the lashes' colour and opacity (decision 310)
#   outfit  Tools\outfit-style.ps1 -Steps apply                                      the uniform's look on the clothing materials (FR-68)
#   colors  Tools\metahuman-outfit.ps1 -ColorOnly                                    the grooms' colours (decisions 276, 397, 429)
#   hair    Tools\hair-style.ps1                                                     the styled hair (Specs\hair\hairloss_combed.json)
#   brows   Tools\hair-style.ps1 -Spec Specs\hair\brows_soft.json                    the styled brows
#   fold    Tools\face-fold.ps1 -Force                                               the wrinkle maps and the fold that follows the lid (F3, F7, F14)
#
# Not a step: after a change of the face's shape or its rig, Specs\face\lid_close.json is put back from git (decisions 422 and 451),
# and the head's import under Content\HeadImport is removed after the part (decision 303). The build itself is metahuman.ps1's.
#
# Prints FACE REBUILD OK or FACE REBUILD FAIL: <step> and that step's first line; stops at the first step that fails. Exit code 0 or 1.
param(
    [string]$Name = 'SandboxNPC70W',
    [string]$Steps = 'lashes,outfit,colors,hair,brows,fold',
    [switch]$DryRun
)
. "$PSScriptRoot\common.ps1"

$all = [ordered]@{
    lashes = @('metahuman-head.ps1', '-Name', $Name, '-Steps', 'lashes', '-LashesSpec', 'Specs\face\lashes.json')
    outfit = @('outfit-style.ps1', '-Name', $Name, '-Steps', 'apply')
    colors = @('metahuman-outfit.ps1', '-Name', $Name, '-ColorOnly')
    hair   = @('hair-style.ps1')
    brows  = @('hair-style.ps1', '-Spec', 'Specs\hair\brows_soft.json')
    fold   = @('face-fold.ps1', '-Force')
}
$asked = @($Steps.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ })
foreach ($step in $asked) {
    if (-not $all.Contains($step)) { Write-Output "FACE REBUILD ERROR: unknown step '$step' ($($all.Keys -join ', '))"; exit 2 }
}

$started = Get-Date
$done = @()
foreach ($step in $all.Keys) {
    if ($asked -notcontains $step) { continue }
    $command = $all[$step]
    $script = Join-Path $PSScriptRoot $command[0]
    $arguments = @($command | Select-Object -Skip 1)
    if ($DryRun) { Write-Output ("  {0,-7} Tools\{1} {2}" -f $step, $command[0], ($arguments -join ' ')); continue }
    Push-Location $RepoRoot
    try { $lines = @(& powershell -NoProfile -ExecutionPolicy Bypass -File $script @arguments | ForEach-Object { "$_" }); $code = $LASTEXITCODE }
    finally { Pop-Location }
    $first = @($lines | Where-Object { $_.Trim() })[0]
    if ($code -ne 0) {
        Write-Output "FACE REBUILD FAIL: $step (exit $code): $first"
        $lines | Select-Object -Last 20 | ForEach-Object { Write-Output "  $_" }
        exit 1
    }
    $done += [ordered]@{ step = $step; verdict = $first }
}
if ($DryRun) { exit 0 }
$seconds = [Math]::Round(((Get-Date) - $started).TotalSeconds, 0)
$whose = if ($Name -eq 'SandboxNPC70W') { $Name } else { "$Name (hair, brows and wrinkle maps: SandboxNPC70W's)" }
Write-Output "FACE REBUILD OK: $($done.Count) step(s) on $whose in $seconds s"
foreach ($d in $done) { Write-Output ("  {0,-7} {1}" -f $d.step, $d.verdict) }
exit 0
