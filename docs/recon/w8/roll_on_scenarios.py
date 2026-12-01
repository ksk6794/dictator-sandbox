"""Scenarios put right when the staged roll onto the back goes on (decision 195), 1 December 2026. Text edits, each exactly once."""
import json
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
CR, LF = chr(13), chr(10)

OLD_FRONT = '{\n      "t": 0,\n      "type": "console",\n      "command": "Sandbox.Tune getup.roll_way=0,getup.roll_staged=0,getup.roll_s=2.0"\n    }'

EDITS = {
    # The old roll onto the front, now at 0 in the files: these two keep testing it.
    'getup_roll_left_front': [('"events": [],', '"events": [\n    ' + OLD_FRONT + '\n  ],')],
    'getup_roll_right_front': [('"events": [],', '"events": [\n    ' + OLD_FRONT + '\n  ],')],
    # roll_way 2 is the files' value now: the scenario's own console line changes nothing.
    'getup_roll_right_back': [
        ('"events": [\n    {\n      "t": 1.0,\n      "type": "console",\n      "command": "Sandbox.Tune getup.roll_way=2"\n    }\n  ],', '"events": [],'),
        ('    "tuning_changes": 1,\n', '')],
    # The target set where the body lies as the roll begins steps an arm the palm's cover had placed (110 degrees; the command 152 N*m).
    'palm_kick_lying_belly': [('"control.pose.target_step_max_deg": {\n        "max": 94.1\n      },',
                               '"control.pose.target_step_max_deg": {\n        "max": 115.0\n      },')],
    # Timed to the get-up before: it stands at 13.5 s and steps at 14.1 s.
    'struggle_phase_hold': [('"duration_s": 15,', '"duration_s": 18,')],
}


def main():
    for name, edits in EDITS.items():
        path = os.path.join(REPO, 'Scenarios', name + '.json')
        with open(path, encoding='utf-8', newline='') as f:
            text = f.read()
        nl = CR + LF if CR + LF in text else LF
        out = text
        for old, new in edits:
            old, new = old.replace(LF, nl), new.replace(LF, nl)
            n = out.count(old)
            assert n == 1, (name, old[:50], n)
            out = out.replace(old, new)
        json.loads(out)
        with open(path, 'w', encoding='utf-8', newline='') as f:
            f.write(out)
    print('five scenarios put right')


if __name__ == '__main__':
    main()
