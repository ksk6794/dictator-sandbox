"""Scenarios put right when the get-up's pace goes to 0.5 (decision 196), 1 December 2026. Text edits, each exactly once.

A moment of the get-up at the slower pace: the clip waits through the gathering (getup.start_order_s 1.2 s, not paced), then runs
0.75 / 0.5 = 1.5 times as long.
"""
import json
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
CR, LF = chr(13), chr(10)
GATHER_S = 1.2
SLOWER = 0.75 / 0.5


def in_getup(start, t):
    d = t - start
    return round(start + d if d <= GATHER_S else start + GATHER_S + (d - GATHER_S) * SLOWER, 3)


def dur(old, new):
    return [('"duration_s": %s,' % old, '"duration_s": %s,' % new)]


EDITS = {
    'command_give_hand_falling': dur(18, 22),
    'command_give_hand_rolling': dur(16, 22),
    'drag_lying_wrists_still': [('"duration_s":  15,', '"duration_s":  19,')],
    'drag_lying_wrists_struggles': [('"duration_s":  15,', '"duration_s":  19,')],
    'struggle_phase_hit': [('"duration_s":  15,', '"duration_s":  19,')],
    'struggle_phase_push': [('"duration_s":  15,', '"duration_s":  19,')],
    'legs_knee_hard_falls': dur('13.0', '16.0'),
    'lying_flinch_head_side': dur('14.0', '17.0'),
    'lying_flinch_not_without_switch': dur('14.0', '17.0'),
    'offer_wait_cover_hit': dur(16, 19),
    'palm_knockdown_face': dur('14.0', '17.0'),
    'grab_throw_rising': dur(22, 26),
    # The hit at the same moment of the clip (the get-up begins at 5.42 s), and room to stand after the second attempt.
    'getup_phase_crouch_hit': dur('20.0', '24.0') + [('"t": 7.6,', '"t": %g,' % in_getup(5.42, 7.6))],
    'getup_phase_rise_hit': dur('20.0', '24.0') + [('"t": 8.1,', '"t": %g,' % in_getup(5.42, 8.1))],
    'getup_phase_sit_hit': dur('20.0', '24.0') + [('"t": 6.8,', '"t": %g,' % in_getup(5.42, 6.8))],
    # The command when the body has risen (the get-up begins at 2.011 s).
    'command_give_hand_risen_refused': dur(10, 13) + [('"t": 5.663,', '"t": %g,' % in_getup(2.011, 5.663))],
}


def edit(name, edits):
    path = os.path.join(REPO, 'Scenarios', name + '.json')
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    nl = CR + LF if CR + LF in text else LF
    out = text
    for old, new in edits:
        n = out.count(old)
        assert n == 1, (name, old, n)
        out = out.replace(old, new)
    json.loads(out)
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(out)


def main():
    for name, edits in EDITS.items():
        edit(name, edits)
    # Decision 181's own case (the body upright on one foot by the table) is reached by the roll and the pace before 195 and 196.
    path = os.path.join(REPO, 'Scenarios', 'getup_one_foot_stands.json')
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    nl = CR + LF if CR + LF in text else LF
    old = '"events": [' + nl
    assert text.count(old) == 1
    line = ('    {' + nl + '      "t": 0,' + nl + '      "type": "console",' + nl +
            '      "command": "Sandbox.Tune getup.roll_way=0,getup.roll_staged=0,getup.roll_s=2.0,getup.rate=0.75"' + nl + '    },' + nl)
    text = text.replace(old, old + line)
    json.loads(text)
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(text)
    print('scenarios put right:', len(EDITS) + 1)


if __name__ == '__main__':
    main()
