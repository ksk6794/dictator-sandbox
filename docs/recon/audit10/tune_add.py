# Audit 10: adds a pose to Config/Tuning/poses.json and values to a group of Config/Tuning/body.json as text, in the files'
# own layout (a json.dump would lay the whole file out anew). Used by the night's edit scripts; python, no arguments.
import io
import json
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
POSES = os.path.join(ROOT, 'Config', 'Tuning', 'poses.json')
BODY = os.path.join(ROOT, 'Config', 'Tuning', 'body.json')
JOINTS = ['spine_02', 'spine_04', 'neck_01', 'clavicle_l', 'upperarm_l', 'lowerarm_l', 'hand_l', 'clavicle_r', 'upperarm_r',
          'lowerarm_r', 'hand_r', 'thigh_l', 'calf_l', 'foot_l', 'thigh_r', 'calf_r', 'foot_r']


def _read(path):
    return io.open(path, encoding='utf-8', newline='').read()


def _write(path, text):
    json.loads(text)
    io.open(path, 'w', encoding='utf-8', newline='').write(text)


def add_pose(name, turns):
    """turns: {joint: (swing1, swing2, twist)}; a joint left out is 0."""
    text = _read(POSES)
    eol = '\r\n' if '\r\n' in text else '\n'
    assert '"%s"' % name not in text, name
    lines = ['    "%s": {' % name]
    for index, joint in enumerate(JOINTS):
        s1, s2, tw = turns.get(joint, (0, 0, 0))
        lines.append('      "%s": { "swing1_deg": %g, "swing2_deg": %g, "twist_deg": %g }%s' % (joint, s1, s2, tw, '' if index == len(JOINTS) - 1 else ','))
    lines.append('    }')
    # After the last pose: the file ends "    }<eol>  }<eol>}".
    tail = '    }' + eol + '  }' + eol + '}'
    at = text.rindex(tail)
    text = text[:at] + '    },' + eol + eol.join(lines) + eol + '  }' + eol + '}' + text[at + len(tail):]
    _write(POSES, text)


def add_values(group, values, before='fall'):
    """values: [(name, number)]. The group is made before the top group `before` if the file has none; else added to its end."""
    text = _read(BODY)
    eol = '\r\n' if '\r\n' in text else '\n'
    head = '  "%s": {' % group
    body = (',' + eol).join('    "%s": %s' % (name, json.dumps(value)) for name, value in values)
    if head not in text:
        mark = '  "%s": {' % before
        at = text.index(mark)
        text = text[:at] + head + eol + body + eol + '  },' + eol + text[at:]
    else:
        start = text.index(head)
        end = text.index(eol + '  }', start)
        text = text[:end] + ',' + eol + body + text[end:]
    _write(BODY, text)


def set_value(group_path, name, value):
    """Sets an existing value of body.json, found by its line `"name": <number>` after the group's head line."""
    text = _read(BODY)
    at = 0
    for part in group_path.split('.'):
        at = text.index('"%s": {' % part, at)
    found = re.compile(r'("%s": )(-?[0-9.eE+-]+)' % re.escape(name)).search(text, at)
    assert found, name
    text = text[:found.start(2)] + json.dumps(value) + text[found.end(2):]
    _write(BODY, text)
