# Writes the manifest of a MetaHuman of Content\MetaHumans that scenarios name as their "body.character" (AQ-25):
# Specs\characters\<Name>.json, with its body mesh, its generated physics asset PA_<Name>, its face, its clothes and its grooms.
#
#   powershell -ExecutionPolicy Bypass -File Tools\character-manifest.ps1 -Name SandboxNPC70
#   ... -Clothes        with its clothes, /Game/MetaHumans/<Name>/Clothing/<Name>_Outfits (the default character's, FR-68)
#   ... -Check          writes nothing: says whether the manifest in Specs\characters is what this would write
#
# The grooms are those its last build wrote with the face (Content\MetaHumans\<Name>\Grooms\*_Binding no older than the face
# mesh by 2 minutes), each with the materials the build made for it; a groom styled by Tools\hair-style.ps1 (<groom>_<style>,
# decision 277) in place of its groom, with that groom's materials; and the hair of Tools\hair.ps1 (Content\HeadImport\<Name>\Hair).
# This is what Tools\common.ps1 worked out for SANDBOX_NPC=<Name> on every run before AQ-25. Again after a build of the character,
# a hair style or an outfit; Specs\characters\default.json names the default character and the physics asset it runs on.
# Exit code: 0 written (or the same, with -Check), 1 differs (with -Check), 2 the character is not there.
param(
    [Parameter(Mandatory = $true)][string]$Name,
    [switch]$Clothes,
    [switch]$Check
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')

$root = Join-Path $RepoRoot "Content\MetaHumans\$Name"
$bodyFile = Join-Path $root "Body\SKM_${Name}_BodyMesh.uasset"
$faceFile = Join-Path $root "Face\SKM_${Name}_FaceMesh.uasset"
if (-not (Test-Path $bodyFile)) { Write-Output "CHARACTER ERROR: $Name has no body mesh ($bodyFile)"; exit 2 }

function Format-Path([string]$Folder, [string]$Asset) { return "$Folder/$Asset.$Asset" }
function Format-List($Items) { return (@($Items | ForEach-Object { '"' + $_ + '"' }) -join ', ') }

$clothesSwitch = if ($Clothes) { ' -Clothes' } else { '' }
$lines = @()
$lines += '{'
$lines += "  `"about`": `"Written by Tools\\character-manifest.ps1 -Name $Name$clothesSwitch`","
$lines += "  `"mesh`": `"$(Format-Path "/Game/MetaHumans/$Name/Body" "SKM_${Name}_BodyMesh")`","
$physics = "PA_$Name"
if (-not (Test-Path (Join-Path $RepoRoot "Content\Generated\Physics\$physics.uasset"))) {
    Write-Output "CHARACTER NOTE: there is no $physics yet (Tools\gen-assets.ps1 makes it from Specs\physics); a scenario on $Name needs it or a physics asset of its own"
}
$lines += "  `"physics_asset`": `"$(Format-Path '/Game/Generated/Physics' $physics)`","
$grooms = @()
if (Test-Path $faceFile) {
    $lines += "  `"face`": `"$(Format-Path "/Game/MetaHumans/$Name/Face" "SKM_${Name}_FaceMesh")`","
    $groomDir = Join-Path $root 'Grooms'
    if (Test-Path $groomDir) {
        $built = (Get-Item $faceFile).LastWriteTime.AddSeconds(-120)
        $base = "/Game/MetaHumans/$Name/Grooms"
        $found = @(Get-ChildItem $groomDir -Filter '*_Binding.uasset' | Where-Object { $_.LastWriteTime -ge $built } | ForEach-Object { $_.BaseName -replace '_Binding$', '' })
        $materialsOf = { param($groom) @('Hair', 'Facial_Hair' | ForEach-Object { "MI_WI_$($groom)_$_" } | Where-Object { Test-Path (Join-Path $groomDir "$_.uasset") } | ForEach-Object { Format-Path $base $_ }) }
        foreach ($groom in $found) {
            # a groom with a styled copy goes on as that copy; a styled copy with its groom's materials
            if (@($found | Where-Object { $_ -like "$($groom)_*" }).Count -gt 0) { continue }
            $source = @($found | Where-Object { $groom -like "$($_)_*" } | Sort-Object Length -Descending | Select-Object -First 1)
            $from = if ($source.Count -gt 0) { $source[0] } else { $groom }
            $grooms += [pscustomobject]@{ binding = (Format-Path $base "$($groom)_Binding"); materials = @(& $materialsOf $from) }
        }
    }
    $hairDir = Join-Path $RepoRoot "Content\HeadImport\$Name\Hair"
    if (Test-Path $hairDir) {
        $base = "/Game/HeadImport/$Name/Hair"
        foreach ($file in @(Get-ChildItem $hairDir -Filter '*_Binding.uasset')) {
            $groom = $file.BaseName -replace '_Binding$', ''
            $grooms += [pscustomobject]@{ binding = (Format-Path $base $file.BaseName); materials = @("M_$groom" | Where-Object { Test-Path (Join-Path $hairDir "$_.uasset") } | ForEach-Object { Format-Path $base $_ }) }
        }
    }
}
$clothesList = @()
if ($Clothes) {
    $outfit = "${Name}_Outfits"
    if (-not (Test-Path (Join-Path $root "Clothing\$outfit.uasset"))) { Write-Output "CHARACTER ERROR: $Name has no clothes (Clothing\$outfit)"; exit 2 }
    $clothesList += Format-Path "/Game/MetaHumans/$Name/Clothing" $outfit
}
$clothesText = Format-List $clothesList
$lines += "  `"clothes`": [$clothesText],"
if ($grooms.Count -eq 0) { $lines += '  "grooms": []' } else {
    $lines += '  "grooms": ['
    for ($i = 0; $i -lt $grooms.Count; $i++) {
        $materials = Format-List $grooms[$i].materials
        $lines += "    {`"binding`": `"$($grooms[$i].binding)`", `"materials`": [$materials]}$(if ($i -lt $grooms.Count - 1) { ',' })"
    }
    $lines += '  ]'
}
$lines += '}'
$text = ($lines -join "`n") + "`n"

$target = Join-Path $RepoRoot "Specs\characters\$Name.json"
if ($Check) {
    $same = (Test-Path $target) -and ([System.IO.File]::ReadAllText($target).Replace("`r`n", "`n") -ceq $text)
    if ($same) { Write-Output "CHARACTER SAME: Specs\characters\$Name.json"; exit 0 }
    Write-Output "CHARACTER DIFFERS: Specs\characters\$Name.json is not what Content\MetaHumans\$Name gives now"
    exit 1
}
New-Item -ItemType Directory -Force (Split-Path $target) | Out-Null
[System.IO.File]::WriteAllText($target, $text, (New-Object System.Text.UTF8Encoding($false)))
Write-Output "CHARACTER OK: Specs\characters\$Name.json, $($grooms.Count) groom(s), $($clothesList.Count) piece(s) of clothing"
exit 0
