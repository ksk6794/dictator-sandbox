"""Two more scenarios put right for the get-up's pace 0.5 (decision 196), 1 December 2026. Text edits, each exactly once."""
import json
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
CR, LF = chr(13), chr(10)


def key(x, z):
    return ('        {\n          "t": 1.2,\n          "location_cm": [\n            %d,\n            0,\n            110\n          ],\n          "grip": 0\n        }\n' % x,
            '        {\n          "t": 1.2,\n          "location_cm": [\n            %d,\n            0,\n            110\n          ],\n          "grip": 0\n        },\n'
            '        {\n          "t": 2.5,\n          "location_cm": [\n            %d,\n            0,\n            %d\n          ],\n          "grip": 0\n        }\n' % (x, x, z))


EDITS = {
    # The hands that threw the rising body stayed in the air where, at the slower get-up, the body stands up (it then stepped in
    # place under them to the run's end): they go up and away after the throw.
    'grab_throw_rising': [key(42, 300), key(58, 300)],
    # The get-up an offered hand helps takes as long again as its pace is slower (decision 163's 4.5 s at pace 1: 4.5 / 0.5).
    'command_give_hand_lying': [('"control.get_up.duration_s":  {\n                                                                      "max":  6\n',
                                 '"control.get_up.duration_s":  {\n                                                                      "max":  9\n')],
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
            assert n == 1, (name, old[:60], n)
            out = out.replace(old, new)
        json.loads(out)
        with open(path, 'w', encoding='utf-8', newline='') as f:
            f.write(out)
    print('two scenarios put right')


if __name__ == '__main__':
    main()
