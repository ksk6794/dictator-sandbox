"""L6 again (decision 193): the staged roll's two poses in Config/Tuning/poses.json and its three values in body.json, at 0.

Written for a body on its left side (the right arm and leg on top); mirrored by the controller for the right side.
Shoulder: swing1 raises (negative lowers toward the body), swing2 brings forward (negative backward). Hip: swing1 forward.
"""
import json
import os
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
CR, LF = chr(13), chr(10)

JOINTS = ['spine_02', 'spine_04', 'neck_01', 'clavicle_l', 'upperarm_l', 'lowerarm_l', 'hand_l', 'clavicle_r', 'upperarm_r', 'lowerarm_r',
          'hand_r', 'thigh_l', 'calf_l', 'foot_l', 'thigh_r', 'calf_r', 'foot_r']

POSES = {
    # Onto the front: the upper (right) hand's palm on the floor before the chest, the lower (left) forearm brought forward to lie
    # before the face, the upper knee forward and down to the floor, the lower leg a little bent; the trunk turned toward the floor.
    'roll_front_support': {
        'spine_02': (0, 0, 25), 'spine_04': (-10, 0, 30), 'neck_01': (0, 0, 0),
        'upperarm_l': (0, 60, 0), 'lowerarm_l': (90, 0, 0),
        'upperarm_r': (-40, 80, 0), 'lowerarm_r': (70, 0, 0),
        'thigh_l': (20, 0, 0), 'calf_l': (30, 0, 0),
        'thigh_r': (55, 10, 0), 'calf_r': (90, 0, 0),
    },
    # Onto the back: the upper (right) hand goes back and down to the floor behind to lower the body, the lower arm a little forward,
    # both knees bent so that the body ends on its back with its feet on the floor; the trunk turned back.
    'roll_back_support': {
        'spine_02': (0, 0, -25), 'spine_04': (0, 0, -30), 'neck_01': (0, 0, 0),
        'upperarm_l': (0, 20, 0), 'lowerarm_l': (40, 0, 0),
        'upperarm_r': (-20, -40, 0), 'lowerarm_r': (30, 0, 0),
        'thigh_l': (30, 0, 0), 'calf_l': (60, 0, 0),
        'thigh_r': (45, 0, 0), 'calf_r': (80, 0, 0),
    },
}


def pose_text(name, angles, indent):
    pad = ' ' * indent
    lines = ['%s"%s": {' % (pad, name)]
    for i, j in enumerate(JOINTS):
        s1, s2, tw = angles.get(j, (0, 0, 0))
        comma = ',' if i < len(JOINTS) - 1 else ''
        lines.append('%s  "%s": { "swing1_deg": %s, "swing2_deg": %s, "twist_deg": %s }%s' % (pad, j, s1, s2, tw, comma))
    lines.append('%s},' % pad)
    return lines


def main():
    path = os.path.join(REPO, 'Config', 'Tuning', 'poses.json')
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    nl = CR + LF if CR + LF in text else LF
    if '"roll_front_support"' in text and 'redo' not in sys.argv:
        print('poses already there')
    else:
        lines = text.split(nl)
        at = [i for i, l in enumerate(lines) if l.strip() == '"fall_curl": {']
        assert len(at) == 1
        indent = len(lines[at[0]]) - len(lines[at[0]].lstrip())
        new = []
        for name, angles in POSES.items():
            new += pose_text(name, angles, indent)
        lines[at[0]:at[0]] = new
        out = nl.join(lines)
        json.loads(out)
        assert len(out) > len(text)
        with open(path, 'w', encoding='utf-8', newline='') as f:
            f.write(out)
        print('poses written')
    body = os.path.join(REPO, 'Config', 'Tuning', 'body.json')
    with open(body, encoding='utf-8', newline='') as f:
        text = f.read()
    if '"roll_staged"' not in text:
        nl = CR + LF if CR + LF in text else LF
        old = '"roll_push": 1.3,'
        assert text.count(old) == 1
        i = text.index(old)
        line_start = text.rindex(nl, 0, i) + len(nl)
        pad = text[line_start:i]
        out = text.replace(old, old + nl + pad + '"roll_staged": 0,' + nl + pad + '"roll_limbs_s": 1.0,' + nl + pad + '"roll_trunk_s": 1.5,')
        json.loads(out)
        with open(body, 'w', encoding='utf-8', newline='') as f:
            f.write(out)
        print('body values written')


if __name__ == '__main__':
    main()
