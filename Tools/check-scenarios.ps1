# The scenarios against the tuning files (AQ-26): a scenario's Sandbox.Tune that sets a value to what Config\Tuning already holds
# is refused, unless the same scenario changed it before (a live change undone). No engine. Part of the gate's check of a commit.
#   powershell -ExecutionPolicy Bypass -File Tools\check-scenarios.ps1
# SCENARIOS OK or SCENARIOS FAIL with each scenario, time and name; Saved\Tools\scenarios_check.json.
. "$PSScriptRoot\common.ps1"
New-Item -ItemType Directory -Force $ToolsOut | Out-Null
& python -I (Join-Path $PSScriptRoot 'python\check_scenarios.py') (Join-Path $ToolsOut 'scenarios_check.json')
exit $LASTEXITCODE
