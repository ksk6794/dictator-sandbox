# Dresses a MetaHuman in a wardrobe item and colours it (FR-68; no network, the build is local):
#   powershell -ExecutionPolicy Bypass -File Tools\metahuman-outfit.ps1 -Name SandboxNPC70W -DressDefault -Item /Game/Outfits/MilitaryOutfit2/WI_MilitaryOutfit2.WI_MilitaryOutfit2 -Quality HIGH
#                 (today's character in the bought uniform, decision 307; without -Item the engine's own garment, SandboxNPC70's,
#                 takes its place; then Tools\outfit-style.ps1 -Steps apply and -ColorOnly)
#                 (-DressDefault: dress a character the scenarios use, SandboxNPC, SandboxNPC70 or SandboxNPC70W; refused without it)
#   ... -Name SandboxNPC70U -From SandboxNPC70 -Steps copy,dress,build     a trial on a copy, the default left alone
#   ... -Name SandboxNPC70W -ColorOnly                                      set the clothes' colour again (after any build)
#   ... -Quality HIGH             the build step's quality (MEDIUM by default; SandboxNPC70W, today's character, is built at HIGH)
#   (and the colour of its grooms, the brows and the hair: -GroomScalars, set on the material instances under
#   /Game/MetaHumans/<Name>/Grooms, by a part of their name: the brows a warm brown since decision 296, darker and warmer since decision 429, the hair silver grey after the owner's photo,
#   its back darker and with fewer white strands than its temples since decision 299: the hair's second colour, Ombre, blended in by
#   each strand's tone, which Tools\hair-style.ps1 writes; warmer and lighter since decision 397, after four photos: an ashen sand at
#   the back, nearly white strands mixed with darker ones at the temples)
#   ... -Name SandboxNPC70W -From SandboxNPC70 -Steps dress -DressDefault -Slot Eyebrows -Item '/MetaHumanCharacter/Optional/Grooms/Bindings/Eyebrows/WI_Eyebrows_M_Fine.WI_Eyebrows_M_Fine'
#                                                                           hair brows (then Tools\metahuman.ps1 -Steps build -Quality HIGH and -ColorOnly)
#   ... -DressDefault -Slot Hair -Item '/MetaHumanCharacter/Optional/Grooms/Bindings/Hair/WI_Hair_S_HairLoss.WI_Hair_S_HairLoss'   the hair, the same way
# From Git Bash, set MSYS_NO_PATHCONV=1 first: it turns an -Item that begins with / into a path under Git's folder, and the item is
# then not found (the editor's log says so; the result's item_keys is empty).
# From PowerShell, pass a JSON argument (-Colors, -GroomScalars) to this script through a call in the same process (& or .\):
# a nested powershell.exe -File loses its double quotes.
# Steps of Tools\python\metahuman_outfit.py: copy, dress, build. Then Tools\python\metahuman_outfit_color.py sets the clothing
# material instances' colour (-Colors, JSON of linear colours; none by default since SandboxNPC70W wears the bought uniform, whose
# cloth is painted by Tools\outfit-style.ps1, decision 307; the wardrobe's own garment in army olive #4B5320, SandboxNPC70's, is
# -Colors '{"diffuse_color_1":[0.070,0.086,0.014],"diffuse_color_2":[0.070,0.086,0.014],"B_diffuse_color_1":[0.070,0.086,0.014]}';
# a colour's name that no material of the clothes has is an error). The clothes are a skeletal mesh
# of their own, /Game/MetaHumans/<Name>/Clothing/<Name>_Outfits, that its manifest names among its clothes
# (Specs\characters\<Name>.json, Tools\character-manifest.ps1 -Clothes; AQ-25)
# (docs/recon/body70/uniform_on.py). One editor process; prints METAHUMAN OUTFIT OK or ERROR; results in Saved\Tools
# (metahuman_outfit.json and metahuman_outfit_color.json; for a character other than SandboxNPC70W with its name, as
# metahuman_outfit.<Name>.json, so that a trial on a copy and the default's colouring do not write over each other).
#   ... -Package <file.mhpkg> -Name <copy> -From SandboxNPC70W -Steps copy,dress,build -Item /Game/Outfits/<x>/WI_<x>.WI_<x> -Colors ''
#                 a bought outfit (a MetaHuman package, a zip of assets): its files are put where its manifest says they were
#                 made (Content\Outfits\<x>), which is where its wardrobe item looks for them, before the editor starts; a file
#                 already there with the package's size stays. -Colors '' sets no colour and lists the materials' parameters.
#   ... -TimeoutSec <s>   the editor's time limit (default 1800)
param(
    [string]$Name = 'SandboxNPC70W',
    [string]$From = 'SandboxNPC70',
    [string]$Steps = 'dress,build',
    [string]$Item = '/MetaHumanCharacter/Optional/Clothing/WI_DefaultGarment.WI_DefaultGarment',
    [string]$Slot = 'Outfits',
    [string]$Colors = '',
    [string]$GroomScalars = '{"Eyebrows":{"hairMelanin":0.65,"hairRedness":0.55,"WhiteAmount":0.05,"Desat":0.1},"Hair_":{"hairMelanin":0.45,"hairRedness":0.3,"WhiteAmount":0.35,"Desat":0.25,"MelaninVariationFine":0.3,"MelaninVariationRough":0.2,"WhiteMelaninVariation":0.15,"Scraggle":0.05,"Ombre":1.0,"OmbreShift":0.44,"OmbreContrast":0.0,"OmbreIntensity":1.0,"OmbreMelanin":0.06,"OmbreRedness":0.3,"OmbreMelaninVariationFine":0.3,"OmbreMelaninVariationRough":0.2}}',
    [switch]$DressDefault,
    [switch]$ColorOnly,
    [string]$Quality = 'MEDIUM',
    [string]$Package,
    [int]$TimeoutSec = 1800
)
. "$PSScriptRoot\common.ps1"
Stop-PoolForContent 'METAHUMAN OUTFIT'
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

if ($Package) {
    # The package's assets name each other by the path they were made at (its manifest's dependentPackages): put there, they load
    # as they are, with no redirect and no editor (the engine's own import, UMetaHumanPackageFactory, puts them wherever it is told
    # and redirects, and opens a summary window).
    if (-not (Test-Path $Package)) { Write-Output "METAHUMAN OUTFIT ERROR: no package $Package"; exit 1 }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = [System.IO.Compression.ZipFile]::OpenRead((Resolve-Path $Package).Path)
    try {
        $manifestEntry = $zip.Entries | Where-Object { $_.FullName -eq 'Manifest.json' }
        if (-not $manifestEntry) { Write-Output "METAHUMAN OUTFIT ERROR: $Package has no Manifest.json"; exit 1 }
        $reader = New-Object System.IO.StreamReader($manifestEntry.Open())
        $manifest = $reader.ReadToEnd() | ConvertFrom-Json
        $reader.Close()
        $root = (Split-Path -Parent ([string]$manifest.dependentPackages[0])).Replace('\', '/')
        if ($root -notmatch '^/Game/[\w/]+$') { Write-Output "METAHUMAN OUTFIT ERROR: the package's assets are not under /Game: $root"; exit 1 }
        $target = Join-Path $RepoRoot ('Content' + $root.Substring(5).Replace('/', '\'))
        $written = 0
        foreach ($entry in $zip.Entries) {
            if ($entry.FullName -notmatch '\.(uasset|umap)$' -or $entry.FullName -match '\.\.') { continue }
            $file = Join-Path $target $entry.FullName.Replace('/', '\')
            if ((Test-Path $file) -and (Get-Item $file).Length -eq $entry.Length) { continue }
            New-Item -ItemType Directory -Force (Split-Path -Parent $file) | Out-Null
            [System.IO.Compression.ZipFileExtensions]::ExtractToFile($entry, $file, $true)
            $written++
        }
        Write-Output "The package's assets are under $root ($written file(s) written)."
    } finally { $zip.Dispose() }
}
$suffix = $(if ($Name -ne 'SandboxNPC70W') { ".$Name" } else { '' })
$env:SANDBOX_MH_NAME = $Name
$env:SANDBOX_MH_FROM = $From
$env:SANDBOX_MH_ITEM = $Item
$env:SANDBOX_MH_STEPS = $Steps
$env:SANDBOX_MH_SLOT = $Slot
$env:SANDBOX_MH_QUALITY = $Quality
$env:SANDBOX_MH_DRESS_DEFAULT = $(if ($DressDefault) { $Name } else { '' })
if (-not $ColorOnly) {
    $dressed = Invoke-EditorScript 'metahuman_outfit.py' "metahuman_outfit$suffix.json"
    if (-not $dressed -or -not $dressed.ok) {
        Write-Output "METAHUMAN OUTFIT ERROR: dressing $Name failed: $(if ($dressed) { $dressed.error } else { 'no result' })"
        exit 1
    }
}
$env:SANDBOX_MH_COLORS = $Colors
$env:SANDBOX_MH_GROOM_SCALARS = $GroomScalars
$coloured = Invoke-EditorScript 'metahuman_outfit_color.py' "metahuman_outfit_color$suffix.json"
if (-not $coloured -or -not $coloured.ok) {
    Write-Output "METAHUMAN OUTFIT ERROR: colouring $Name failed: $(if ($coloured) { $coloured.error } else { 'no result' })"
    exit 1
}
$set = @($coloured.materials.PSObject.Properties | Where-Object { @($_.Value.set).Count -gt 0 }).Count
$grooms = @($coloured.grooms.PSObject.Properties | Where-Object { @($_.Value.set.PSObject.Properties).Count -gt 0 }).Count
Write-Output "METAHUMAN OUTFIT OK: $Name, $set clothing material(s) coloured, $grooms groom material(s). Results: $ToolsOut"
exit 0
