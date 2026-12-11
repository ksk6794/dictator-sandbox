# Shared helpers for the Tools scripts. Dot-source it:  . "$PSScriptRoot\common.ps1"
# It sets the script's error preference to Stop and imports the module Tools\SandboxTools (AQ-30), whose parts hold the helpers by
# what they are about: Engine, Headset, Queue, Room, CheckSet, Pool, Runs, Matrix, Insights, Staged. $RepoRoot, $ProjectFile and $ToolsOut come with it.
# Written for Windows PowerShell 5.1 (no &&, no ternary, no null-coalescing).

$ErrorActionPreference = 'Stop'
Import-Module (Join-Path $PSScriptRoot 'SandboxTools\SandboxTools.psm1') -Force -DisableNameChecking
