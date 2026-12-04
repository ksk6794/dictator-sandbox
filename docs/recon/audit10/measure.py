# Audit 10: reads the per-frame traces of a set of runs (run_set.ps1) and prints, a line a run, how the body moved:
#   the neck: the largest angle between the head and the chest against their angle at 2 s, and for how long it was over 35 degrees;
#   the head against the vertical: its largest tilt, and for how long over 30 degrees;
#   the hands: the longest time a hand stood still (under 5 cm/s) more than 15 cm from where it hangs, relative to the chest;
#   the largest speed change of any body in one frame with no hit within 0.15 s (a jerk), m/s.
# python docs/recon/audit10/measure.py <label> [from_s]
import glob
import json
import os
import sys

import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))


def quat_mul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return np.array([aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
                     aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz])


def quat_inv(a):
    return np.array([-a[0], -a[1], -a[2], a[3]])


def angle_deg(q):
    return np.degrees(2.0 * np.arccos(min(abs(q[3]), 1.0)))


def rotate(q, v):
    qv = np.array([v[0], v[1], v[2], 0.0])
    return quat_mul(quat_mul(q, qv), quat_inv(q))[:3]


def read(run):
    trace = json.load(open(os.path.join(run, 'trace.json')))
    points = [c for c in trace['checkpoints'] if c['frame'] >= 0]
    times = np.array([c['t'] for c in points])
    bones = [b['bone'] for b in points[0]['bodies']]
    pos = {bone: np.array([[b['p'] for b in c['bodies'] if b['bone'] == bone][0] for c in points]) for bone in bones}
    rot = {bone: np.array([[b['q'] for b in c['bodies'] if b['bone'] == bone][0] for c in points]) for bone in bones}
    return times, pos, rot


def measure(run, from_s):
    times, pos, rot = read(run)
    scenario = json.load(open(glob.glob(os.path.join(run, '*.json'))[0] if not os.path.exists(os.path.join(run, os.path.basename(run) + '.json')) else os.path.join(run, os.path.basename(run) + '.json')))
    hits = [e['t'] for e in scenario.get('events', []) if e.get('type') in ('impulse', 'effector')]
    spans = [(e['t'], e['t'] + (e.get('duration_s') or (e['path'][-1]['t'] if 'path' in e else 0.0))) for e in scenario.get('events', []) if e.get('type') in ('impulse', 'effector')]
    start = int(np.searchsorted(times, 2.0))
    head, chest = rot['head'] if 'head' in rot else rot['neck_01'], rot['spine_04']
    rel0 = quat_mul(quat_inv(chest[start]), head[start])
    up0 = rotate(quat_inv(head[start]), [0, 0, 1])
    sel = np.where(times >= from_s)[0]
    dt = float(np.median(np.diff(times)))
    neck = np.array([angle_deg(quat_mul(quat_inv(rel0), quat_mul(quat_inv(chest[i]), head[i]))) for i in sel])
    tilt = np.array([np.degrees(np.arccos(np.clip(rotate(head[i], up0)[2], -1, 1))) for i in sel])
    # Hands relative to the chest, in the chest's frame.
    still = 0.0
    for hand in ('hand_l', 'hand_r'):
        local = np.array([rotate(quat_inv(chest[i]), pos[hand][i] - pos['spine_04'][i]) for i in range(len(times))])
        speed = np.linalg.norm(np.diff(local, axis=0), axis=1) / dt
        away = np.linalg.norm(local[1:] - local[start], axis=1) > 15.0
        run_len = 0
        for i in range(sel[0], len(speed)):
            run_len = run_len + 1 if (speed[i] < 5.0 and away[i]) else 0
            still = max(still, run_len * dt)
    jerk, jerk_at, jerk_bone = 0.0, 0.0, ''
    for bone, p in pos.items():
        v = np.diff(p, axis=0) / dt / 100.0
        dv = np.linalg.norm(np.diff(v, axis=0), axis=1)
        for i in range(max(sel[0], 1), len(dv)):
            t = times[i + 1]
            if any(a - 0.05 <= t <= b + 0.15 for a, b in spans):
                continue
            if dv[i] > jerk:
                jerk, jerk_at, jerk_bone = dv[i], t, bone
    return {'neck_max': neck.max(), 'neck_over_35_s': float((neck > 35).sum() * dt), 'tilt_max': tilt.max(), 'tilt_over_30_s': float((tilt > 30).sum() * dt),
            'hand_still_s': still, 'jerk_mps': jerk, 'jerk_at': jerk_at, 'jerk_bone': jerk_bone}


if __name__ == '__main__':
    label = sys.argv[1]
    from_s = float(sys.argv[2]) if len(sys.argv) > 2 else 2.5
    print('%-44s %8s %9s %8s %9s %9s  %s' % ('run', 'neck max', 'over 35 s', 'tilt max', 'over 30 s', 'hand held', 'largest speed change in a frame with no hit'))
    for run in sorted(glob.glob(os.path.join(ROOT, 'Saved', 'Recon', 'a10', label, '*'))):
        if not os.path.exists(os.path.join(run, 'trace.json')):
            continue
        m = measure(run, from_s)
        print('%-44s %8.1f %9.2f %8.1f %9.2f %9.2f  %.2f m/s at %.2f s (%s)' % (os.path.basename(run), m['neck_max'], m['neck_over_35_s'], m['tilt_max'], m['tilt_over_30_s'], m['hand_still_s'], m['jerk_mps'], m['jerk_at'], m['jerk_bone']))
