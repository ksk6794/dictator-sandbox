# The scripts of Tools\python against their pinned requirements (AQ-32): each compiles, each import is pinned by the requirements of
# the place it runs in (the machine's Python, Tools\python\requirements.txt; the face finder's venv, requirements-face.txt; the
# lenses' venv, requirements-openvr.txt; the editor's and Blender's own are theirs), and the machine's Python and every venv made
# hold the pinned versions. No engine. Part of the gate's check of a commit.
#   powershell -ExecutionPolicy Bypass -File Tools\check-python.ps1
# PYTHON OK or PYTHON FAIL with the reasons; Saved\Tools\python_check.json.
. "$PSScriptRoot\common.ps1"
New-Item -ItemType Directory -Force $ToolsOut | Out-Null
& python -I (Join-Path $PSScriptRoot 'python\check_python.py') (Join-Path $ToolsOut 'python_check.json')
exit $LASTEXITCODE
