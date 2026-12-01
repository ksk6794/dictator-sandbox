"""For the scenarios that fail with getup.rate 0.5: duration, events, the get-up's states in the last run (python -X utf8 -I)."""
import json
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))


def main():
    suite = json.load(open(os.path.join(REPO, 'Saved', 'Tools', 'suite.json'), encoding='utf-8'))
    for r in suite['results']:
        if r['pass'] or r.get('known_failure'):
            continue
        name = r['scenario']
        d = json.load(open(os.path.join(REPO, 'Scenarios', name + '.json'), encoding='utf-8'))
        m = json.load(open(os.path.join(REPO, 'Saved', 'Scenarios', name, 'metrics.json'), encoding='utf-8'))
        ev = [(round(e['t'], 2), e['state'], e.get('reason', '')[:38]) for e in m['control']['events'] if e.get('type') == 'state']
        evs = [(e.get('t'), e.get('type'), (e.get('command') or e.get('body') or '')[:28]) for e in d.get('events', [])]
        print('==', name, 'dur', d.get('duration_s'), 'ews', d.get('end_when_standing_s'), 'failed', r['failed_checks'])
        print('   events', [x for x in evs if x[1] != 'effector'][:8], 'effectors', len([x for x in evs if x[1] == 'effector']))
        print('   states', [x for x in ev if x[1] in ('get_up', 'standing', 'falling', 'lying')][:10])


if __name__ == '__main__':
    main()
