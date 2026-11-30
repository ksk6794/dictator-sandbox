"""The rest of L3 (decision 140): the palms of every run under a sweep, one line a run.

python -I docs/recon/living/l3r_read.py Saved/Sweeps/<name>
"""
import json
import pathlib
import sys


def fmt(v, digits=2):
    if v is None:
        return '-'
    if isinstance(v, float):
        return f'{v:.{digits}f}'
    return str(v)


def main(root):
    rows = []
    for metrics in sorted(pathlib.Path(root).glob('runs/*/*/metrics.json')):
        d = json.loads(metrics.read_text(encoding='utf-8'))
        c = d.get('control', {})
        b = c.get('behaviour', {})
        pose = c.get('pose', {})
        ok = d.get('verdict', {}).get('pass') if isinstance(d.get('verdict'), dict) else d.get('pass')
        failed = [f.get('name', f) if isinstance(f, dict) else f for f in d.get('failures', [])] if isinstance(d.get('failures'), list) else []
        gap = b.get('palm_gap_min_cm', [None, None])
        touch = b.get('palm_touch_s', [0, 0])
        contact = b.get('palm_contact_s', [0, 0])
        held = b.get('palm_held_s', [0, 0])
        press = b.get('palm_press_max_n', [0, 0])
        rows.append([
            metrics.parent.parent.name, metrics.parent.name, fmt(ok),
            str(b.get('palm_holds')), str(b.get('cover_palm_holds')), str(b.get('knockdown_face_holds')),
            '/'.join(fmt(x, 1) for x in gap), '/'.join(fmt(x) for x in touch), '/'.join(fmt(x) for x in contact),
            '/'.join(fmt(x) for x in held), '/'.join(fmt(x, 0) for x in press),
            fmt(c.get('balance', {}).get('recovery_steps')), fmt(pose.get('command_jump_max_nm'), 0), fmt(pose.get('target_step_max_deg'), 1),
            ';'.join(str(x) for x in failed)[:120],
        ])
    head = ['set', 'scenario', 'pass', 'palms', 'cover', 'kface', 'gap cm L/R', 'within1 s', 'contact s', 'held s', 'press N', 'steps', 'jump', 'step deg', 'failed']
    widths = [max(len(str(r[i])) for r in rows + [head]) for i in range(len(head))]
    for r in [head] + rows:
        print('  '.join(str(x).ljust(w) for x, w in zip(r, widths)))


if __name__ == '__main__':
    main(sys.argv[1])
