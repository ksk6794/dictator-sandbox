# Reads a run of the whole suite made for L3: which scenarios fail and why, the largest command jump and target step, and,
# for a sweep of two settings, which scenarios end otherwise in the second.
#   python -I docs\recon\living\l3_suite_read.py suite <label>           (Saved\Suites\<label>)
#   python -I docs\recon\living\l3_suite_read.py sweep <name> [baseline] (Saved\Sweeps\<name>\runs\001 and 002; with a
#                                                                         baseline's name, 001 is also held to its hashes)
import json, glob, os, sys


def load(path):
    try:
        return json.load(open(path, encoding='utf-8-sig'))
    except Exception:
        return None


def brief(folder):
    out = {}
    for path in sorted(glob.glob(os.path.join(folder, '*', 'metrics.json'))):
        m = load(path)
        name = os.path.basename(os.path.dirname(path))
        if not m or 'control' not in m:
            out[name] = dict(ok=False, failed=['ERROR ' + str((m or {}).get('error'))[:60]], jump=0, step=0, seq='', hash=None, palms=0)
            continue
        c = m['control']; pose = c.get('pose', {}); b = c.get('behaviour', {})
        out[name] = dict(ok=bool(m.get('pass')), failed=[x['name'] for x in m.get('checks', []) if not x.get('pass', True)],
                         jump=pose.get('command_jump_max_nm') or 0, step=pose.get('target_step_max_deg') or 0, seq=c.get('state_sequence', ''),
                         hash=(m.get('hashes') or {}).get('bodies'), palms=b.get('palm_holds', 0), steps=len(c.get('recovery_steps', [])),
                         stepjoint=pose.get('target_step_joint'), jumpjoint=pose.get('command_jump_joint'))
    return out


def tell(label, runs):
    failed = {n: r for n, r in runs.items() if not r['ok']}
    worst_jump = max(runs.items(), key=lambda e: e[1]['jump'])
    worst_step = max(runs.items(), key=lambda e: e[1]['step'])
    print('%s: %d runs, %d fail; largest command jump %.0f N*m (%s, %s), largest target step %.1f deg (%s, %s); palms laid in %d' % (
        label, len(runs), len(failed), worst_jump[1]['jump'], worst_jump[0], worst_jump[1].get('jumpjoint'), worst_step[1]['step'], worst_step[0],
        worst_step[1].get('stepjoint'), sum(1 for r in runs.values() if r['palms'])))
    for name, r in sorted(failed.items()):
        print('   FAIL %-34s %s | %s' % (name, ', '.join(r['failed'])[:110], r['seq'][:60]))


if sys.argv[1] == 'suite':
    tell(sys.argv[2], brief(os.path.join('Saved', 'Suites', sys.argv[2])))
else:
    a = brief(os.path.join('Saved', 'Sweeps', sys.argv[2], 'runs', '001'))
    b = brief(os.path.join('Saved', 'Sweeps', sys.argv[2], 'runs', '002'))
    tell('first setting', a)
    tell('second setting', b)
    moved = [n for n in a if n in b and a[n]['hash'] != b[n]['hash']]
    print('between the two: %d of %d with other hashes; with another state sequence: %s' % (len(moved), len(a), [n for n in moved if a[n]['seq'] != b[n]['seq']][:40]))
    if len(sys.argv) > 3:
        base = brief(os.path.join('Saved', 'Baselines', sys.argv[3], 'scenarios'))
        other = [n for n in a if n in base and a[n]['hash'] != base[n]['hash']]
        print('first setting against baseline %s: %d of %d with other hashes; pass then fail: %s; other state sequence: %d; steps changed: %d' % (
            sys.argv[3], len(other), len([n for n in a if n in base]), [n for n in other if base[n]['ok'] and not a[n]['ok']],
            sum(1 for n in other if a[n]['seq'] != base[n]['seq']), sum(1 for n in other if a[n].get('steps') != base[n].get('steps'))))
