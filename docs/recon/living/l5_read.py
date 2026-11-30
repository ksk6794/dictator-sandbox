# L5, step 2's first look: what a sweep of falls did, a line a run: when the fall was called, when each hand and the head met
# the floor (s after the fall was called; m/s downward; a hand's place ahead of the chest along the fall, cm), whether the
# hands came first and ahead, whether the head struck, the most energy gained and when, and C25's two figures.
#   python -I docs\recon\living\l5_read.py <sweep name> [<label of set 1> <label of set 2> ...]
import glob, json, os, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
runs = os.path.join(REPO, 'Saved', 'Sweeps', sys.argv[1], 'runs')
labels = sys.argv[2:]
for index, each in enumerate(sorted(os.listdir(runs))):
    label = labels[index] if index < len(labels) else 'set %s' % each
    for path in sorted(glob.glob(os.path.join(runs, each, '*', 'metrics.json'))):
        m = json.load(open(path, encoding='utf-8-sig'))
        if 'control' not in m:
            continue
        fall = m['control']['fall']
        start = fall.get('started_t')
        if start is None:
            print('%-22s %-10s no fall' % (label, os.path.basename(os.path.dirname(path))))
            continue
        touch = {}
        for t in fall.get('touches', []):
            touch.setdefault(t['bone'], t)
        cell = lambda bone: ('%.2f s %.1f m/s %+3.0f cm' % (touch[bone]['t'] - start, touch[bone].get('down_mps') or 0.0, touch[bone].get('ahead_cm') or 0.0)) if bone in touch else '-'.ljust(20)
        head = ('%.2f s %.1f m/s' % (touch['head']['t'] - start, touch['head'].get('down_mps') or 0.0)) if 'head' in touch else 'not'
        energy = m.get('energy', {})
        pose = m['control']['pose']
        print('%-22s %-10s hands %s | %s | head %-14s | hands first and ahead %-5s | gain %3.0f J at %+.2f s | jump %3.0f N*m, step %3.0f deg' % (
            label, os.path.basename(os.path.dirname(path)), cell('hand_l'), cell('hand_r'), head, fall.get('hands_ahead_first'),
            energy.get('max_gain_j') or 0.0, (energy.get('max_gain_t') or start) - start, pose['command_jump_max_nm'], pose['target_step_max_deg']))
