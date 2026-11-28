# FR-47's "the same with a ragdoll that has fallen and is getting up" (the fifth window of 28 November): the body laid on its back gets
# up as getup_phase_crouch_hold's does; in its crouch both hands come to its chest from above, 8 cm either side of it, take hold, swing it
# 50 cm sideways and 20 cm up in 0.3 s and open at the swing's end. Writes Scenarios\grab_throw_rising.json.
#   powershell -ExecutionPolicy Bypass -File docs\recon\window5\make_throw_rising.ps1
$repo = Resolve-Path (Join-Path $PSScriptRoot '..\..\..')
$utf8 = New-Object Text.UTF8Encoding($false)
function New-Hand([string]$Effector, [double]$Side) {
    $wait = @(($Side * 2.25), 115, 95)
    [ordered]@{
        t = 3.8; type = 'effector'; effector = $Effector; at_bone = 'spine_04'; follow_bone_s = 0.25
        path = @(
            [ordered]@{ t = 0.0; location_cm = $wait; grip = 0 },
            [ordered]@{ t = 0.15; location_cm = @($Side, 0, 4); grip = 0 },
            [ordered]@{ t = 0.2; location_cm = @($Side, 0, -1); grip = 0 },
            [ordered]@{ t = 0.25; location_cm = @($Side, 0, -1); grip = 1 },
            [ordered]@{ t = 0.35; location_cm = @($Side, 0, -1); grip = 1 },
            [ordered]@{ t = 0.5; location_cm = @(($Side + 20), 0, 7); grip = 1 },
            [ordered]@{ t = 0.65; location_cm = @(($Side + 50), 0, 19); grip = 1 },
            [ordered]@{ t = 0.7; location_cm = @(($Side + 50), 0, 19); grip = 0 },
            [ordered]@{ t = 1.2; location_cm = @(($Side + 50), 0, 110); grip = 0 })
    }
}
$events = @(
    [ordered]@{ t = 0.5; type = 'effector'; effector = 'hand_left'; path = @([ordered]@{ t = 0.0; location_cm = @(-18, 115, 95); grip = 0 }) },
    [ordered]@{ t = 0.5; type = 'effector'; effector = 'hand_right'; path = @([ordered]@{ t = 0.0; location_cm = @(18, 115, 95); grip = 0 }) },
    (New-Hand 'hand_left' -8),
    (New-Hand 'hand_right' 8))
$spec = [ordered]@{
    name = 'grab_throw_rising'
    duration_s = 22.0
    body = [ordered]@{
        mesh = '/Game/MetaHumans/SandboxNPC/Body/SKM_SandboxNPC_BodyMesh.SKM_SandboxNPC_BodyMesh'
        physics_asset = '/Game/Generated/Physics/PA_SandboxNPC.PA_SandboxNPC'
        attached_meshes = @('/Game/MetaHumans/SandboxNPC/Face/SKM_SandboxNPC_FaceMesh.SKM_SandboxNPC_FaceMesh')
        control = 'active'
        get_up = $true
        location_cm = @(0, 90, 0)
        laid_deg = 0
    }
    events = $events
    expect = [ordered]@{
        end_state = 'standing'
        min_get_ups = 1
        effector_grabs = 2
        max_grab_stretch_cm = 3.0
        max_joint_stretch_cm = 3.0
        max_grab_force_n = 600
        max_energy_gain_j = 40
    }
}
$path = Join-Path $repo 'Scenarios\grab_throw_rising.json'
[IO.File]::WriteAllText($path, ($spec | ConvertTo-Json -Depth 12), $utf8)
Write-Output "written $path"
