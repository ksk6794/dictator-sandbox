"""Decisions 195 and 196 in docs/decisions.md and the README row of the staged roll, 1 December 2026. Usage: row_195.py 195|196"""
import os
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
CR, LF = chr(13), chr(10)

ROWS = {
    '195': ("| 195 | The second page of films (https://claude.ai/artifact/PdsXbMRrw4ano6xE9dA7ZM), pair 1: a body on its side, its front to the"
            " floor, rolls onto its back by the staged roll instead of onto its front, then gets up from its back |"
            " **Said by the owner on 1 December 2026: \"годится\"**. On by me (`getup.roll_staged` 1, `getup.roll_way` 2, `getup.roll_s` 4.5"
            " for 2.0; the roll onto the front stays in the code at 0, `getup_roll_left_front` and `_right_front` switch it on for themselves):"
            " a roll 2.5 s for 0.6 to 0.8, the target first where the body lies so the muscles coming up pull it nowhere; 29 scenarios moved,"
            " every one a get-up with a roll; `palm_kick_lying_belly`'s bound of a target's step 115 degrees for 94.1 (the arm the palm's cover"
            " had placed: the target goes to where the arm lies; the command 152 N·m), `struggle_phase_hold` 18 s for 15 (timed to the get-up"
            " before). The suite 301 of 302, every table passes (the stand on seeds 1 to 3 149 of 150 and 141 at the first attempt, on 4 to 6"
            " 150 and 140), C25 341 N·m for 400. Baseline `d195_roll` |"),
    '196': ("| 196 | The second page of films, pairs 2 and 3: the get-up's pace 0.5 (1.5 times slower) and 0.4 (nearly twice) for 0.75 |"
            " **Said by the owner on 1 December 2026:** \"подъём с живота 1.5 раза медленнее - ок\", \"слишком медленно, лучше взять 1.5\""
            " (\"the get-up from the front 1.5 times slower: ok\"; \"too slow, better take 1.5\"). On by me: `getup.rate` 0.5; 19 scenarios timed to the get-up given room or their blows and commands moved to the same moment of the clip (`docs/recon/w8/rate_on_scenarios.py`, `rate_on_scenarios2.py`; `grab_throw_rising`'s hands go away after the throw, `command_give_hand_lying`'s bound 9 s, 4.5 / 0.5; `getup_one_foot_stands`, decision 181's own case by the table, switches the roll and the pace before 195 and 196 on for itself); a roll given up no longer turns the next one onto the front when `getup.roll_way` is set (decision 195's intent). The suite 301 of 302, every table passes (the stand 149 of 150 and 142 at the first attempt, on seeds 4 to 6 150 and 142), C25 388 N·m, C21 6.4 s. **Worse, written for the owner:** held by one hand 134 of 150 end standing for 149 (the stand's 90% is 135), pressed by 300 N 122 stood while pressed for 138: the stand's hand stays where it held the chest, the slower rise passes it longer and the head runs into it, which is taken for a hit on the head (about 10 N·s) and the attempt is given up to cover. Baseline `d196_rate` |"),
}

README = (
    ('| 0 or 1, s, s | L6 again (1 December 2026, decision 193, at 0): 1: the roll in two',
     '| 0 or 1, s, s | L6 again (1 December 2026, decision 193; on since the owner\'s yes, decision 195, with `getup.roll_way` 2, every roll onto the back, and `getup.roll_s` 4.5): 1: the roll in two'),
)


def main():
    key = sys.argv[1]
    path = os.path.join(REPO, 'docs', 'decisions.md')
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    nl = CR + LF if CR + LF in text else LF
    lines = text.split(nl)
    before = str(int(key) - 1)
    at = [i for i, l in enumerate(lines) if l.startswith('| %s |' % before)]
    assert len(at) == 1 and not any(l.startswith('| %s |' % key) for l in lines)
    lines[at[0] + 1:at[0] + 1] = [ROWS[key]]
    out = nl.join(lines)
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(out)
    if key == '195':
        path = os.path.join(REPO, 'Config', 'Tuning', 'README.md')
        with open(path, encoding='utf-8', newline='') as f:
            text = f.read()
        for old, new in README:
            assert text.count(old) == 1
            text = text.replace(old, new)
        with open(path, 'w', encoding='utf-8', newline='') as f:
            f.write(text)
    print('row', key, 'written')


if __name__ == '__main__':
    main()
