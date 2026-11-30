# The seventh window, L5's C48 to a side: blows of several strengths into the chest from a side (and between side and front), with
# the files as they are; a line a run: the first touch of each hand or forearm and of the trunk after the fall is called, whether
# both hands came before the trunk, the head's speed at the floor.
#   python -I docs\recon\w7\side_hands.py make         writes Saved\Recon\w7\side\*.json (from the scorecard's blow_000.json)
#   python -I docs\recon\w7\side_hands.py read <sweep>
import glob, json, os, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'w7', 'side')
if sys.argv[1] == 'make':
    os.makedirs(OUT, exist_ok=True)
    base = json.load(open(os.path.join(REPO, 'Saved', 'Recon', 'w7', 'falls', 'blow_000.json'), encoding='utf-8-sig'))
    for angle in (0, 30):
        for ns in (90, 110, 130, 160, 200):
            d = json.loads(json.dumps(base))
            import math
            d['events'][0]['impulse_ns'] = ns
            d['events'][0]['direction'] = [round(math.cos(math.radians(angle)), 3), round(math.sin(math.radians(angle)), 3), 0]
            d['name'] = 'side_%02d_%03d' % (angle, ns)
            json.dump(d, open(os.path.join(OUT, d['name'] + '.json'), 'w', encoding='utf-8'), indent=1)
    print('written')
else:
    runs = os.path.join(REPO, 'Saved', 'Sweeps', sys.argv[2], 'runs')
    for each in sorted(os.listdir(runs)):
        print('setting', each)
        for path in sorted(glob.glob(os.path.join(runs, each, '*', 'metrics.json'))):
            m = json.load(open(path, encoding='utf-8-sig'))
            fall = (m.get('control') or {}).get('fall') or {}
            name = os.path.basename(os.path.dirname(path))
            if fall.get('started_t') is None:
                print('  %-14s stood' % name)
                continue
            first = {}
            for touch in fall.get('touches') or []:
                bone = touch['bone']
                key = 'L' if bone.endswith('_l') and ('hand' in bone or 'lowerarm' in bone) else 'R' if bone.endswith('_r') and ('hand' in bone or 'lowerarm' in bone) else 'T' if bone in ('pelvis', 'spine_02', 'spine_03', 'spine_04', 'spine_05', 'clavicle_l', 'clavicle_r', 'head', 'neck_01') else None
                if key and key not in first:
                    first[key] = touch['t'] - fall['started_t']
            both = 'L' in first and 'R' in first and 'T' in first and max(first['L'], first['R']) <= first['T']
            print('  %-14s left %5s right %5s trunk %5s  both first %-3s head %.1f m/s' % (
                name, '%.2f' % first['L'] if 'L' in first else '-', '%.2f' % first['R'] if 'R' in first else '-',
                '%.2f' % first['T'] if 'T' in first else '-', 'yes' if both else 'no', fall.get('head_impact_speed_mps') or 0))
