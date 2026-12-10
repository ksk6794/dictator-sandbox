# What to measure after a change (AQ-31, decision 556): the files changed since a revision, against the rules of
# Tools\after_change.json ("after X, measure Y"), each rule's commands once, in the rules' order. It runs nothing.
#   powershell -ExecutionPolicy Bypass -File Tools\after-change.ps1                    the files changed since HEAD (the working tree and the index)
#   ... -Since <rev>             the files changed since that revision, committed or not (a part's first commit's parent, a baseline's)
#   ... -Paths "a,b"             these files instead of git's
#
# Prints AFTER CHANGE: <n> command(s) for <m> file(s), then each command with the rules that ask for it and why; AFTER CHANGE
# NOTHING when no rule takes a file. Exit code 0 (2 for an error).
param(
    [string]$Since = 'HEAD',
    [string]$Paths
)
. "$PSScriptRoot\common.ps1"

function ConvertTo-PathRegex([string]$Glob) {
    # git's path with * for any characters within a folder and ** for any folders.
    $re = [regex]::Escape($Glob) -replace '\\\*\\\*', '.*' -replace '\\\*', '[^/]*'
    return "^$re$"
}

$changed = @()
if ($Paths) { $changed = @($Paths.Split(',') | ForEach-Object { ($_.Trim() -replace '\\', '/') } | Where-Object { $_ }) }
else {
    # git's warnings on stderr (line endings) are no error: under 'Stop' Windows PowerShell would make them one.
    $ErrorActionPreference = 'Continue'
    $names = @(git -C $RepoRoot -c core.safecrlf=false diff --name-only $Since 2>$null)
    $known = $LASTEXITCODE -eq 0
    $untracked = @(git -C $RepoRoot ls-files --others --exclude-standard 2>$null)
    $ErrorActionPreference = 'Stop'
    if (-not $known) { Write-Output "AFTER CHANGE ERROR: git does not know the revision '$Since'"; exit 2 }
    $changed = @($names + $untracked | Where-Object { $_ } | Sort-Object -Unique)
}
$rules = @((Read-JsonFile (Join-Path $PSScriptRoot 'after_change.json')).rules)

$commands = [ordered]@{}
foreach ($rule in $rules) {
    $regexes = @($rule.paths | ForEach-Object { ConvertTo-PathRegex $_ })
    $hits = @($changed | Where-Object { $file = $_; @($regexes | Where-Object { $file -match $_ }).Count -gt 0 })
    if ($hits.Count -eq 0) { continue }
    foreach ($command in @($rule.run)) {
        if (-not $commands.Contains($command)) { $commands[$command] = New-Object System.Collections.ArrayList }
        [void]$commands[$command].Add([ordered]@{ why = $rule.why; files = $hits })
    }
}

if ($commands.Count -eq 0) { Write-Output "AFTER CHANGE NOTHING: no rule of Tools\after_change.json takes the $($changed.Count) file(s) changed since $Since"; exit 0 }
Write-Output "AFTER CHANGE: $($commands.Count) command(s) for $($changed.Count) file(s) changed since $Since"
foreach ($command in $commands.Keys) {
    Write-Output "  $command"
    foreach ($asker in $commands[$command]) {
        $shown = @($asker.files | Select-Object -First 3) -join ', '
        if ($asker.files.Count -gt 3) { $shown += ", and $($asker.files.Count - 3) more" }
        Write-Output "      for $shown`: $($asker.why)"
    }
}
exit 0
