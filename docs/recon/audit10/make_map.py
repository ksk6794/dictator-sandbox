# Audit 10: the behaviour map, docs/recon/audit10/map.md, made from the list of films and the readers' grade tables.
# A row a film: the cell (the state the stimulus arrives in, the stimulus), the grade before and the reader's line, and, once
# read_after_<group>.md are there, the grade after. python docs/recon/audit10/make_map.py
import glob
import json
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
STATES = {'stand': 'standing', 'step': 'standing, then a stagger', 'push': 'standing, pushed or held', 'fall': 'standing, then a fall', 'lying': 'lying',
          'getup': 'getting up', 'clip': 'led by a clip'}
ORDER = ['stand', 'step', 'push', 'fall', 'lying', 'getup', 'clip']
# What each fix of the night touches, by group: for the column "fixes that reach it".
FIXES = {'stand': '1 (the stir), 3 (idle), 4 (command), 5 (variation), 8 (neck), 21 (hand to the chest)',
         'step': '1, 5, 8, 9 (the stance closed), 16 (hurt leg), 20 (open hands), 21',
         'push': '1, 4 (hold), 5, 8, 12 (press look), 14 (hand to the hold), 19 (held arm pulls), 20, 22 (the release, after the films)',
         'fall': '1, 7 (rest pose), 8, 20', 'lying': '6 (cover), 7 (rest pose)',
         'getup': '1 (after the rise), 7, 11 (a struck rise stops)', 'clip': '1, 17 and 18 (the jerks of a lead)'}


def stimulus(name):
    rules = [(('command',), 'a command'), (('near', 'viewer'), 'a viewer near'), (('wall',), 'a wall'), (('room', 'table', 'movable'), 'furniture'),
             (('kick',), 'a kick'), (('drag', 'pull', 'yank', 'grab'), 'a grab, a pull'), (('hold', 'press'), 'a hold, a press'),
             (('shove',), 'a shove by hand'), (('push_side', 'effector_push', 'push_hold'), 'a push'),
             (('hit', 'strike', 'punch', 'blow', 'legs_', 'push_', 'fall_', 'stagger', 'flinch', 'protect_hit'), 'a blow')]
    for words, label in rules:
        if any(word in name for word in words):
            return label
    return 'none'


def grades(kind):
    found = {}
    for path in glob.glob(os.path.join(HERE, 'read_%s_*.md' % kind)):
        group = re.match(r'read_%s_(\w+)\.md' % kind, os.path.basename(path)).group(1)
        for line in open(path, encoding='utf-8'):
            row = re.match(r'\|\s*`?([a-z0-9_]+)`?\s*\|\s*([0-9.]+)\s*\|\s*(.*?)\s*\|\s*$', line)
            if row:
                name = re.sub(r'^a10[ba]_%s_' % group, '', row.group(1))
                found[(group, name)] = (float(row.group(2)), row.group(3))
    return found


def main():
    films = json.load(open(os.path.join(HERE, 'films_before.json')))
    before, after = grades('before'), grades('after')
    out = ['# Audit 10: the behaviour map', '',
           'Made by `make_map.py` from the 80 films of `films_before.json` and the readers\' grade tables (`read_before_<group>.md`, and',
           '`read_after_<group>.md` once the films were made and read again at the end of the night). A row a film; the cell is the state',
           'the stimulus arrives in and the stimulus. Grades: 5 taken for a filmed person, 3 believable in passing, 1 plainly a doll; "-" a',
           'film that could not be graded (black, or out of the picture). The readers saw the pictures and `human.md`, not the code.', '']
    sums = {}
    rows = []
    for film in films:
        match = re.match(r'a10b_(%s)_(.+)' % '|'.join(ORDER), film['tag'])
        group, name = match.group(1), match.group(2)
        b = before.get((group, name))
        a = after.get((group, name))
        rows.append((ORDER.index(group), group, name, b, a))
        for key, grade in (('before', b), ('after', a)):
            if grade:
                sums.setdefault((group, key), []).append(grade[0])
    out += ['## By group', '', '| State | films | graded before | mean before | graded after | mean after | fixes that reach it |', '| --- | --- | --- | --- | --- | --- | --- |']
    for group in ORDER:
        b, a = sums.get((group, 'before'), []), sums.get((group, 'after'), [])
        count = sum(1 for row in rows if row[1] == group)
        out.append('| %s | %d | %d | %s | %d | %s | %s |' % (STATES[group], count, len(b), '%.2f' % (sum(b) / len(b)) if b else '-', len(a),
                                                          '%.2f' % (sum(a) / len(a)) if a else '-', FIXES[group]))
    allb = [g for (group, key), values in sums.items() if key == 'before' for g in values]
    alla = [g for (group, key), values in sums.items() if key == 'after' for g in values]
    out.append('| all | %d | %d | %s | %d | %s | |' % (len(rows), len(allb), '%.2f' % (sum(allb) / len(allb)) if allb else '-', len(alla),
                                                      '%.2f' % (sum(alla) / len(alla)) if alla else '-'))
    out += ['', '## By film', '', '| State | Stimulus | Film | Before | After | The reader before | The reader after |', '| --- | --- | --- | --- | --- | --- | --- |']
    for _, group, name, b, a in sorted(rows, key=lambda row: (row[0], stimulus(row[2]), row[2])):
        out.append('| %s | %s | `%s` | %s | %s | %s | %s |' % (STATES[group], stimulus(name), name, ('%g' % b[0]) if b else '-', ('%g' % a[0]) if a else '-',
                                                              b[1] if b else 'not graded', a[1] if a else ''))
    open(os.path.join(HERE, 'map.md'), 'w', encoding='utf-8', newline='\n').write('\n'.join(out) + '\n')
    print('map.md: %d films, %d graded before, %d after' % (len(rows), len(allb), len(alla)))


main()
