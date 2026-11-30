# The seventh window: each scenario of a suite's folder that did not pass, with the checks that failed (value against limit).
#   python -I docs\recon\w7\failed_checks.py <suite folder, e.g. Saved\Suites\checks_w7_l5v1> [<another folder to set beside>]
import glob, json, os, sys


def failed(folder):
    out = {}
    for path in sorted(glob.glob(os.path.join(folder, '*', 'metrics.json'))):
        m = json.load(open(path, encoding='utf-8-sig'))
        if m.get('pass'):
            continue
        bad = [c for c in m.get('checks') or [] if not c.get('pass')]
        out[os.path.basename(os.path.dirname(path))] = bad
    return out


a = failed(sys.argv[1])
b = failed(sys.argv[2]) if len(sys.argv) > 2 else {}
for name, bad in a.items():
    print(name + (' (fails there too)' if name in b else ''))
    for c in bad:
        print('   %-48s %-14s limit %s' % (c['name'], json.dumps(c.get('value'))[:14], json.dumps(c.get('limit'))[:60]))
