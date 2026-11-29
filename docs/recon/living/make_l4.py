# L4's trials on the floor (C47: a struck part moves with the blow in every state): the same blow on a body that stands, lies and
# lies covered: 15 N*s on the head and 50 N*s into the trunk, from a side, each from the body's right and its left.
#   python -I docs\recon\living\make_l4.py        writes Saved\Recon\living\l4\scenarios\l4_*.json
#   Tools\sweep.ps1 -Name l4 -Files Saved\Recon\living\l4\scenarios -Sets "|reactions.lying_flinch=1"
#   python -I docs\recon\living\make_l4.py read l4      the table: the struck body's travel in the 0.2 s after the blow
# A body laid on its back lies along the world's y, its left toward +x as when it stands: "from a side" is along x for both.
import glob, json, os, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'living', 'l4', 'scenarios')
BODY = {
    "mesh": "/Game/MetaHumans/SandboxNPC/Body/SKM_SandboxNPC_BodyMesh.SKM_SandboxNPC_BodyMesh",
    "physics_asset": "/Game/Generated/Physics/PA_SandboxNPC.PA_SandboxNPC",
    "attached_meshes": ["/Game/MetaHumans/SandboxNPC/Face/SKM_SandboxNPC_FaceMesh.SKM_SandboxNPC_FaceMesh"],
    "control": "active",
}
STAND = dict(BODY, location_cm=[0, 0, 0])
LAID = dict(BODY, location_cm=[0, 90, 0], laid_deg=0, get_up=True)
WAYS = {'right': [1, 0, 0], 'left': [-1, 0, 0]}
BLOWS = {'head': ('head', 15), 'trunk': ('spine_04', 50)}


def impulse(t, bone, direction, ns):
    return {"t": t, "type": "impulse", "body": bone, "impulse_ns": ns, "direction": direction}


def write(name, duration, events, body):
    os.makedirs(OUT, exist_ok=True)
    spec = {"name": name, "duration_s": duration, "checkpoint_interval_s": 0.0222, "body": body, "events": events}
    with open(os.path.join(OUT, name + '.json'), 'w', encoding='utf-8') as f:
        json.dump(spec, f, indent=2)


def make():
    for part, (bone, ns) in BLOWS.items():
        for way, direction in WAYS.items():
            write('l4_stand_%s_%s' % (part, way), 6.0, [impulse(3.0, bone, direction, ns)], STAND)
            # Lying: struck 0.7 s after it has come to rest, before its get-up (1.5 s of lying still).
            write('l4_lie_%s_%s' % (part, way), 9.0, [impulse(1.2, bone, direction, ns)], LAID)
            # Covered: 50 N*s into the pelvis first (the trunk's cover), the blow 0.8 s into the cover.
            write('l4_cover_%s_%s' % (part, way), 10.0, [impulse(1.0, 'pelvis', [0, 0, -1], 50), impulse(1.8, bone, direction, ns)], LAID)
    print(len(os.listdir(OUT)), 'scenarios in', OUT)


def read(sweep):
    runs = os.path.join(REPO, 'Saved', 'Sweeps', sweep, 'runs')
    sets = sorted(os.listdir(runs))
    table = {}
    for index, each in enumerate(sets):
        for path in glob.glob(os.path.join(runs, each, '*', 'metrics.json')):
            name = os.path.basename(os.path.dirname(path))
            m = json.load(open(path, encoding='utf-8-sig'))
            if 'control' not in m:
                continue
            control = m['control']
            blow = control['blows'][-1]
            pose = control['pose']
            table.setdefault(name, {})[index] = (blow['travel_cm'], blow['state'], control.get('lying_flinches', 0), pose['command_jump_max_nm'],
                                                 pose['target_step_max_deg'], control['state_sequence'], control['behaviour'].get('protects', []))
    print('%-22s' % 'blow', ' | '.join('set %d: travel cm (of standing), state at the blow, flinches, jump, step' % (i + 1) for i in range(len(sets))))
    for name in sorted(table):
        part_way = name.split('_', 2)[2]
        cells = []
        for index in range(len(sets)):
            travel, state, flinches, jump, step, _, _ = table[name][index]
            standing = table['l4_stand_' + part_way][index][0]
            cells.append('%5.1f (%.2f) %-8s %d  %3.0f N*m %3.0f deg' % (travel, travel / standing if standing else 0.0, state, flinches, jump, step))
        print('%-22s' % name, ' | '.join(cells))


if len(sys.argv) > 2 and sys.argv[1] == 'read':
    read(sys.argv[2])
else:
    make()
