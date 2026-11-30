# Dresses a MetaHuman in a wardrobe item and colours it (FR-68; no network, the build is local):
#   powershell -ExecutionPolicy Bypass -File Tools\metahuman-outfit.ps1 -Name SandboxNPC70 -DressDefault
#   ... -Name SandboxNPC70U -From SandboxNPC70 -Steps copy,dress,build     a trial on a copy, the default left alone
#   ... -Name SandboxNPC70 -ColorOnly                                       set the clothes' colour again (after any build)
# Steps of Tools\python\metahuman_outfit.py: copy, dress, build. Then Tools\python\metahuman_outfit_color.py sets the clothing
# material instances' colour (-Colors, JSON of linear colours; army olive #4B5320 by default). The clothes are a skeletal mesh
# of their own, /Game/MetaHumans/<Name>/Clothing/<Name>_Outfits, that the scenarios name in attached_meshes
# (docs/recon/body70/uniform_on.py). One editor process; prints METAHUMAN OUTFIT OK or ERROR; results in Saved\Tools.
param(
    [string]$Name = 'SandboxNPC70',
    [string]$From = 'SandboxNPC70',
    [string]$Steps = 'dress,build',
    [string]$Item = '/MetaHumanCharacter/Optional/Clothing/WI_DefaultGarment.WI_DefaultGarment',
    [string]$Colors = '{"diffuse_color_1":[0.070,0.086,0.014],"diffuse_color_2":[0.070,0.086,0.014],"B_diffuse_color_1":[0.070,0.086,0.014]}',
    [switch]$DressDefault,
    [switch]$ColorOnly,
    [int]$TimeoutSec = 1800
)
. "$PSScriptRoot\common.ps1"
$editor = Join-Path (Get-EngineRoot) 'Engine\Binaries\Win64\UnrealEditor.exe'
New-Item -ItemType Directory -Force $ToolsOut | Out-Null

function Invoke-EditorScript([string]$Script, [string]$ResultName) {
    $result = Join-Path $ToolsOut $ResultName
    $log = [System.IO.Path]::ChangeExtension($result, '.log')
    if (Test-Path $result) { Remove-Item $result -Force }
    $env:SANDBOX_RESULT = $result
    $arguments = "`"$ProjectFile`" -ExecutePythonScript=`"$(Join-Path $PSScriptRoot "python\$Script")`" -nohmd -DisablePlugins=OpenXR -nosplash -nopause -unattended -abslog=`"$log`""
    $null = Invoke-Process -FilePath $editor -ArgumentString $arguments -TimeoutSec $TimeoutSec
    return Read-JsonFile $result
}

$env:SANDBOX_MH_NAME = $Name
$env:SANDBOX_MH_FROM = $From
$env:SANDBOX_MH_ITEM = $Item
$env:SANDBOX_MH_STEPS = $Steps
$env:SANDBOX_MH_DRESS_DEFAULT = $(if ($DressDefault) { $Name } else { '' })
if (-not $ColorOnly) {
    $dressed = Invoke-EditorScript 'metahuman_outfit.py' 'metahuman_outfit.json'
    if (-not $dressed -or -not $dressed.ok) {
        Write-Output "METAHUMAN OUTFIT ERROR: dressing $Name failed: $(if ($dressed) { $dressed.error } else { 'no result' })"
        exit 1
    }
}
$env:SANDBOX_MH_COLORS = $Colors
$coloured = Invoke-EditorScript 'metahuman_outfit_color.py' 'metahuman_outfit_color.json'
if (-not $coloured -or -not $coloured.ok) {
    Write-Output "METAHUMAN OUTFIT ERROR: colouring $Name failed: $(if ($coloured) { $coloured.error } else { 'no result' })"
    exit 1
}
$set = @($coloured.materials.PSObject.Properties | Where-Object { @($_.Value.set).Count -gt 0 }).Count
Write-Output "METAHUMAN OUTFIT OK: $Name, $set clothing material(s) coloured. Results: $ToolsOut"
exit 0
