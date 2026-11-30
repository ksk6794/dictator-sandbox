# L5, step 1: the sign of a fall as the controller measures it (control.fall.sign of every run), summed by tool:
#   python -I docs\recon\living\l5_sign_read.py <folder of runs> [<folder> ...]
# For the suite (Saved\Scenarios) only the folders of scenarios that exist are read.
import glob, json, os, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))


def group(path):
    name = os.path.basename(os.path.dirname(path))
    where = path.replace(os.sep, '/')
    # The suite first: it has scenarios named push_* of its own (they were counted as the matrix's until a reader saw it).
    if 'Saved/Scenarios/' in where:
        return 'the suite'
    if name.startswith('push_'):
        return 'the push matrix, %s N*s' % name.split('_')[-1].lstrip('0')
    if '/knockdowns/' in where:
        return 'the knockdowns'
    if name.startswith('getup_stand'):
        return 'the stand'
    return 'the suite'


total = {}
stood = []
for root in sys.argv[1:]:
    suite = os.path.normpath(root).endswith(os.path.join('Saved', 'Scenarios'))
    for path in glob.glob(os.path.join(root, '**', 'metrics.json'), recursive=True):
        name = os.path.basename(os.path.dirname(path))
        if suite and not os.path.exists(os.path.join(REPO, 'Scenarios', name + '.json')):
            continue
        try:
            metrics = json.load(open(path, encoding='utf-8-sig'))
        except Exception:
            continue
        sign = ((metrics.get('control') or {}).get('fall') or {}).get('sign')
        if not sign:
            continue
        g = total.setdefault(group(path), dict(runs=0, leads=[], without=0, stood=0))
        g['runs'] += 1
        g['leads'] += sign['lead_s']
        g['without'] += sign['falls_without']
        g['stood'] += sign['stood']
        if sign['stood']:
            stood.append(name)
for key in sorted(total):
    g = total[key]
    leads = sorted(g['leads'])
    pick = lambda share: leads[min(int(len(leads) * share), len(leads) - 1)] if leads else float('nan')
    print('%-28s %4d runs | falls from upright %3d: %3d with the sign before (lead median %.2f s, 10th pct %.2f, 90th %.2f), %3d without | the sign, and it stood: %d' % (
        key, g['runs'], len(leads) + g['without'], len(leads), pick(0.5), pick(0.1), pick(0.9), g['without'], g['stood']))
print('stood after the sign:', ', '.join(sorted(stood)))
