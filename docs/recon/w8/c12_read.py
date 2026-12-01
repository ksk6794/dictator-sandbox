# Window 8: C12 on the owner's recordings replayed with the session's perception (Saved\Sweeps\w8_c12, run 001).
import json, os, glob
REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
rows = []
for f in sorted(glob.glob(os.path.join(REPO, 'Saved', 'Sweeps', 'w8_c12', 'runs', '001', '*_seeing', 'metrics.json'))):
    d = json.load(open(f, encoding='utf-8-sig'))
    p = d['control']['perception']
    hits = d['control'].get('hit_events')
    dur = d['timing'].get('simulated_s') if isinstance(d.get('timing'), dict) else None
    rows.append((os.path.basename(os.path.dirname(f)).replace('_seeing', ''), round(dur or 0), p['threats'], p['false_alarms'], p['anticipations'],
                 round(p['graded_ready_s'], 1), round(p['graded_face_s'], 1), hits))
print('%-14s %5s %7s %6s %6s %7s %6s %5s' % ('take', 's', 'threats', 'false', 'antic', 'ready_s', 'face_s', 'hits'))
for r in rows:
    print('%-14s %5s %7s %6s %6s %7s %6s %5s' % r)
t = [sum(r[i] or 0 for r in rows) for i in range(1, 8)]
print('%-14s %5s %7s %6s %6s %7.1f %6.1f %5s' % ('all', *t))
