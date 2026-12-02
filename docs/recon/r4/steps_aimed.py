"""R4, option 1 (decision 237): the asked step that lands where it was aimed. Steps asked of a standing body (no blow) in 8 ways at 30,
40, 50 and 58 cm, each by the foot on the side it goes to (straight ahead the left, back the right), with a trace every frame.
(Window 8's lunge table, docs/recon/w8/lunges.py, took the body's left for -x: its left foot stands at +x, so six of its eight ways
asked a foot to cross over the other one.)
   python -I docs/recon/r4/steps_aimed.py                 writes Saved/Recon/r4/steps_aimed/*.json (for Tools/sweep.ps1 -Files)
   python -I docs/recon/r4/steps_aimed.py read <sweep>    by setting and way: how far the foot came down from its target, the length
                                                          it landed at, the swing's time, the steps that followed and the falls"""
import collections
import copy
import glob
import json
import math
import os
import re
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'steps_aimed')
LENGTHS = (30, 40, 50, 58)


def make():
    base = json.load(open(os.path.join(REPO, 'Scenarios', 'step_back.json'), encoding='utf-8-sig'))
    os.makedirs(OUT, exist_ok=True)
    count = 0
    for deg in range(0, 360, 45):
        # The body faces +y and its left foot stands at +x: 0 is ahead, 90 to its left (+x), 180 back.
        a = math.radians(deg)
        way = (math.sin(a), math.cos(a))
        foot = 'foot_l' if way[0] > 0.01 else ('foot_r' if way[0] < -0.01 else ('foot_l' if deg == 0 else 'foot_r'))
        for cm in LENGTHS:
            d = copy.deepcopy(base)
            d['name'] = 'aimed_%03d_%d' % (deg, cm)
            d['duration_s'] = 6.0
            d['checkpoint_interval_s'] = 1.0 / 90.0
            for e in d['events']:
                if e['type'] == 'step':
                    e['body'] = foot
                    e['offset_cm'] = [round(way[0] * cm, 1), round(way[1] * cm, 1), 0]
            d['expect'] = {}
            json.dump(d, open(os.path.join(OUT, d['name'] + '.json'), 'w', encoding='utf-8'), indent=1)
            count += 1
    print(count, 'scenarios ->', OUT)


def read(sweep):
    rows = collections.defaultdict(list)
    for log in glob.glob(os.path.join(REPO, 'Saved', 'Sweeps', sweep, 'runs', '*', 'aimed_*', 'run.log')):
        parts = log.replace(os.sep, '/').split('/')
        setting, scen = parts[-3], parts[-2]
        text = open(log, encoding='utf-8', errors='replace').read()
        start = re.search(r'step 1 with \w+ at ([\d.]+) s, ([\d.]+) cm toward', text)
        land = re.search(r'step 1 landed at ([\d.]+) s, ([\d.]+) cm from its target(.*)', text)
        m = json.load(open(os.path.join(os.path.dirname(log), 'metrics.json'), encoding='utf-8-sig'))
        steps = len(re.findall(r'step \d+ with', text))
        fell = bool(m.get('metrics', {}).get('fell'))
        if not (start and land):
            rows[setting].append((scen, None))
            continue
        rows[setting].append((scen, (float(land.group(2)), float(land.group(1)) - float(start.group(1)), steps, fell, 'never' in land.group(3))))
    for setting in sorted(rows):
        print('setting', setting)
        offs = collections.defaultdict(list)
        for scen, r in sorted(rows[setting]):
            if r is None:
                print('  %-16s no step' % scen)
                continue
            off, swing, steps, fell, never = r
            offs[scen.split('_')[2]].append(off)
            print('  %-16s %5.1f cm off, swing %.3f s, %d step(s)%s%s' % (scen, off, swing, steps, ', FELL' if fell else '', ', never touched' if never else ''))
        for cm in sorted(offs, key=int):
            v = sorted(offs[cm])
            print('  %s cm: median %.1f cm off, worst %.1f, within 8 cm %d of %d' % (cm, v[len(v) // 2], v[-1], sum(1 for x in v if x <= 8), len(v)))


if __name__ == '__main__':
    if len(sys.argv) > 2 and sys.argv[1] == 'read':
        read(sys.argv[2])
    else:
        make()
