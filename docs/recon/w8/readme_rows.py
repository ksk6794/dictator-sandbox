"""Config/Tuning/README.md, one step a call: the rows of the values the owner's answers of 1 December 2026 changed."""
import os
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
PATH = os.path.join(REPO, 'Config', 'Tuning', 'README.md')

EDITS = {
    'ontable_off': [(
        'gets up by the part of a clip from `over_from_s` to `over_to_s` (short of `getup.end_s`) that fits its feet and knees, laid on the floor under its feet, lost at `over_lost_cm`.',
        'gets up by the part of a clip from `over_from_s` to `over_to_s` (short of `getup.end_s`) that fits its feet and knees, laid on the floor under its feet, lost at `over_lost_cm`. `over_feet_cm` 20 (decision 180\'s 95, a body lying on the tabletop that gets off it, turned back by the owner\'s no on its film, decision 185).')],
    'over_off': [(
        'FR-63 (the seventh window; on since 1 December 2026, decision 178): 1:',
        'FR-63 (the seventh window; at 0: on by decision 178, turned back on 1 December 2026 by the owner\'s no on its film, decision 185: the body has to lean on the tabletop with its hands): 1:'), (
        'Measured from the floor under the pelvis (the floor past a table\'s edge), on since 1 December 2026 (decision 178): on',
        'Measured from the floor under the pelvis (the floor past a table\'s edge); while it was on (decision 178): on')],
    'guard_off': [(
        'L7 (30 November 2026, decision 176, on):',
        'L7 (30 November 2026, decision 176; at 0 since 1 December 2026, the owner\'s no on its film, decision 187: a guard graded by the threat\'s distance is wanted):')],
    'lift_on': [(
        'R7\'s question (1 December 2026, the seventh window, at 0): above 0,',
        'R7\'s question (1 December 2026, the seventh window; 0.9 since the owner\'s yes on its film, decision 188): above 0,')],
    'hitfree_on': [(
        'left at 0 for the owner\'s film |',
        'on since the owner\'s yes on its film (1 December 2026, decision 190) |')],
    'thing_on': [(
        'the far arm does not catch: a small change, left at 0 |',
        'the far arm does not catch: a small change; on since the owner\'s yes on its film (1 December 2026, decision 191) |')],
}


def main():
    with open(PATH, encoding='utf-8', newline='') as f:
        text = f.read()
    out = text
    for old, new in EDITS[sys.argv[1]]:
        n = out.count(old)
        assert n == 1, (old[:60], n)
        out = out.replace(old, new)
    assert len(out) >= len(text) - 200
    with open(PATH, 'w', encoding='utf-8', newline='') as f:
        f.write(out)
    print('README', sys.argv[1])


if __name__ == '__main__':
    main()
