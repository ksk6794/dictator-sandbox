"""The owner's answers to the seventh window's films (1 December 2026): one step a call.

    python -I docs/recon/w8/owner_answers.py <step>

Each step changes one value in Config/Tuning/body.json and gives the scenarios that test a value now off a console event that
switches it on for themselves, so the code at 0 stays tested. Every edit asserts what it replaces occurs exactly once and that
no file shrinks by more than the edit.
"""
import json
import os
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
BODY = os.path.join(REPO, 'Config', 'Tuning', 'body.json')

STEPS = {
    # decision 185: film 12 not taken, decision 180 turned back
    'ontable_off': {'set': [('"over_feet_cm": 95,', '"over_feet_cm": 20,')],
                    'scenarios': {'getup_on_table_stands': ['getup.over_feet_cm=95'],
                                  # decision 181's own scenario: its body lands on the tabletop and reached the one foot
                                  # only by decision 180's way off it
                                  'getup_one_foot_stands': ['getup.over_feet_cm=95']}},
    # decision 185: film 11 not taken, decision 178 turned back
    'over_off': {'set': [('"over_surface": 1,', '"over_surface": 0,')],
                 'scenarios': {'getup_on_table_stands': ['getup.over_surface=1'],
                               'getup_over_table_stands': ['getup.over_surface=1'],
                               'getup_one_foot_stands': ['getup.over_surface=1']}},
    # decision 187: film 21 not taken, decision 176 turned back
    'guard_off': {'set': [('"guard_both": 1,', '"guard_both": 0,')],
                  'scenarios': {'guard_both_held': ['perception.guard_both=1'],
                                'guard_both_hit': ['perception.guard_both=1'],
                                'guard_both_raised': ['perception.guard_both=1']}},
    # decision 188: film 22 taken
    'lift_on': {'set': [('"lift_cap_share": 0,', '"lift_cap_share": 0.9,')], 'scenarios': {}},
    # decision 190: film 24 taken
    'hitfree_on': {'set': [('"hit_frees_part": 0,', '"hit_frees_part": 1,')], 'scenarios': {}},
    # decision 191: film 25 taken
    'thing_on': {'set': [('"catch_thing": 0,', '"catch_thing": 1,')], 'scenarios': {}},
}


def replace_once(path, old, new):
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    n = text.count(old)
    assert n == 1, '%s: %r occurs %d times' % (path, old, n)
    out = text.replace(old, new)
    assert len(out) >= len(text) - len(old), path
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(out)


def add_console(name, assignments):
    path = os.path.join(REPO, 'Scenarios', name + '.json')
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    data = json.loads(text)
    nl = '\r\n' if '\r\n' in text else '\n'
    # the files are written with indent 2; check the round trip changes nothing before writing
    again = json.dumps(data, indent=2, ensure_ascii=False).replace('\n', nl)
    assert again.rstrip() == text.rstrip(), '%s does not round-trip; edit it by hand' % path
    for a in assignments:
        cmd = 'Sandbox.Tune ' + a
        assert not any(e.get('command') == cmd for e in data['events']), (path, cmd)
        data['events'].insert(0, {'t': 0, 'type': 'console', 'command': cmd})
    out = json.dumps(data, indent=2, ensure_ascii=False).replace('\n', nl)
    if text.endswith(nl):
        out += nl
    assert len(out) > len(text), path
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(out)


def main():
    step = STEPS[sys.argv[1]]
    for old, new in step['set']:
        replace_once(BODY, old, new)
    for name, assignments in step['scenarios'].items():
        add_console(name, assignments)
    print('done', sys.argv[1])


if __name__ == '__main__':
    main()
