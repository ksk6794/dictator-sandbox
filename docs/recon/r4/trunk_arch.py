"""R4 after decision 272: the trunk's parts over time in a traced run of the struck step (the steps face +y), read from its trace.json.
   python -I docs/recon/r4/trunk_arch.py <run dir> [from_s] [to_s] [every]
Per checkpoint: the lean back (+) and to the left (+) of the hips to spine_02, of spine_02 to the neck and of the neck to the head, in
degrees from upright; the pelvis's height; each knee's bend. Read only."""
import json
import math
import os
import sys


def tilt(a, b):
    d = [b[i] - a[i] for i in range(3)]
    size = math.sqrt(sum(x * x for x in d)) or 1.0
    return math.degrees(math.asin(-d[1] / size)), math.degrees(math.asin(d[0] / size))


def knee(p, s):
    a = [p['thigh_' + s][i] - p['calf_' + s][i] for i in range(3)]
    b = [p['foot_' + s][i] - p['calf_' + s][i] for i in range(3)]
    cos = sum(a[i] * b[i] for i in range(3)) / (math.sqrt(sum(x * x for x in a)) * math.sqrt(sum(x * x for x in b)) or 1.0)
    return 180.0 - math.degrees(math.acos(max(-1.0, min(1.0, cos))))


def main():
    run = sys.argv[1]
    t0 = float(sys.argv[2]) if len(sys.argv) > 2 else 0.0
    t1 = float(sys.argv[3]) if len(sys.argv) > 3 else 1e9
    every = int(sys.argv[4]) if len(sys.argv) > 4 else 3
    trace = json.load(open(os.path.join(run, 'trace.json'), encoding='utf-8-sig'))
    print('   t   hips-spine02 back left | spine02-neck | neck-head | pelvis z | knee l  r')
    for c in trace['checkpoints']:
        if t0 <= c['t'] <= t1 and round(c['t'] * 30) % every == 0:
            p = {x['bone']: x['p'] for x in c['bodies']}
            hips = [(p['thigh_l'][i] + p['thigh_r'][i]) / 2 for i in range(3)]
            print('%5.2f  %5.1f %5.1f | %5.1f %5.1f | %5.1f %5.1f | %5.1f | %4.0f %4.0f' % ((c['t'],) + tilt(hips, p['spine_02']) +
                  tilt(p['spine_02'], p['neck_01']) + tilt(p['neck_01'], p['head']) + (p['pelvis'][2], knee(p, 'l'), knee(p, 'r'))))


if __name__ == '__main__':
    main()
