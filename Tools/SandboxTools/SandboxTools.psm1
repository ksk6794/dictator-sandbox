# The helpers of the Tools scripts as one module (AQ-30), in parts by what they are about. Tools\common.ps1 imports it; a tool
# dot-sources that as before:  . "$PSScriptRoot\common.ps1"
# Strict mode is on for the module's own code at version 1: a variable read before it was ever set is an error. Version 2's rule on
# a property an object lacks is not taken: the helpers read optional fields of JSON (a job's Trace, a scenario's fixed_fps, a
# manifest's character) as nothing by design. Written for Windows PowerShell 5.1 (no &&, no ternary, no null-coalescing).

Set-StrictMode -Version 1
$ErrorActionPreference = 'Stop'

$script:ToolsDir = Split-Path -Parent $PSScriptRoot
$script:RepoRoot = Split-Path -Parent $script:ToolsDir
$script:ProjectFile = Join-Path $RepoRoot 'DictatorSandbox.uproject'
$script:ToolsOut = Join-Path $RepoRoot 'Saved\Tools'

foreach ($part in @('Engine', 'Headset', 'Queue', 'Room', 'CheckSet', 'Pool', 'Runs', 'Matrix', 'Staged', 'Insights')) {
    . (Join-Path $PSScriptRoot "$part.ps1")
}

Export-ModuleMember -Function * -Variable RepoRoot, ProjectFile, ToolsOut, LastBatchLost
