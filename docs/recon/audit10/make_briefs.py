# Audit 10: for each group of films, a brief for a reader: each film's sheet and what is done to the body in it, and when.
# python docs/recon/audit10/make_briefs.py <label>
import json, os, sys
here = os.path.dirname(os.path.abspath(__file__)); root = os.path.dirname(os.path.dirname(os.path.dirname(here)))
label = sys.argv[1]
films = json.load(open(os.path.join(here, 'films_%s.json' % label)))
def way(d):
    x, y, z = d; parts = []
    if y < -0.3: parts.append('from the front (drives the body backward)')
    if y > 0.3: parts.append('from behind (drives the body forward)')
    if x > 0.3: parts.append('toward the body\'s left')
    if x < -0.3: parts.append('toward the body\'s right')
    if z < -0.3: parts.append('downward')
    if z > 0.3: parts.append('upward')
    return ' and '.join(parts)
def told(e):
    k = e.get('type'); t = e.get('t')
    if k == 'impulse':
        s = 'an impulse of %g N*s on %s %s' % (e['impulse_ns'], e['body'], way(e['direction']))
        if e.get('duration_s'): s = 'a steady push on %s for %g s (%g N) %s' % (e['body'], e['duration_s'], e['impulse_ns'] / e['duration_s'], way(e['direction']))
        return 't=%g: %s' % (t, s)
    if k == 'effector':
        if len(e.get('path', [])) <= 1: return None
        grips = [key.get('grip') for key in e['path'] if 'grip' in key]
        what = {'hand_right': "the player's right hand (a sphere, a fist; an open hand is a plate)", 'hand_left': "the player's left hand", 'foot_right': "the player's foot (a kick)"}.get(e['effector'], e['effector'])
        s = 't=%g to %g: %s moves along a path' % (t, t + e['path'][-1]['t'], what)
        if e.get('at_bone'): s += ' aimed at the body\'s %s' % e['at_bone']
        if any(grips): s += '; its grip closes (it takes hold) and opens during the path'
        return s
    if k == 'console':
        c = e['command']
        if c.startswith('Sandbox.Command'): return 't=%g: the body is told "%s"' % (t, c.split()[-1])
        return None
    if k == 'viewer': return 't=%g to %g: a viewer (the player\'s head, not drawn) walks along a path near the body' % (t, t + e['path'][-1]['t'])
    if k == 'clip_pose': return 't=%g: the body is led through the recorded clip %s (a walk, a run or a step)' % (t, e['clip'].split('/')[-1])
    return 't=%s: %s' % (t, k)
groups = {}
for f in films:
    src = f.get('file') or os.path.join(root, 'Scenarios', f['name'] + '.json')
    s = json.load(open(src, encoding='utf-8-sig'))
    lines = [x for x in (told(e) for e in s.get('events', [])) if x]
    b = s.get('body', {})
    if 'laid_deg' in b: lines.insert(0, 'the body starts laid on the floor (%s) and may get up by itself' % {0: 'on its back', 180: 'on its chest'}.get(b['laid_deg'], 'on a side, turned %g degrees from its back' % b['laid_deg']))
    elif b.get('get_up'): lines.append('the body may get up by itself after a fall')
    if b.get('perception'): lines.append('the body can see the hands and the viewer in this film')
    if s.get('map'): lines.append('room: %s' % s['map'].split('/')[-1])
    group = f['tag'].split('_')[1]
    series = os.path.join(root, 'Saved', 'Films', f['tag'], 'series.csv')
    if os.path.exists(series):
        import csv
        last = None; changes = []
        for row in csv.DictReader(open(series)):
            if row['state'] != last: changes.append('%s at %.2f' % (row['state'], float(row['t']))); last = row['state']
        lines.append("the controller's own state by time (for orientation only; judge the picture, not this): " + ', '.join(changes[:24]))
    groups.setdefault(group, []).append('### %s\n\n- sheet: `%s`\n- pictures at t = %s s (the caption on each picture is its time; a frame is 1/90 s)\n- what is done: %s\n' % (f['tag'], os.path.join(root, 'Saved', 'Films', f['tag'], 'sheet_g.png'), f['times'], '; '.join(lines) if lines else 'nothing: the body only stands'))
for group, entries in groups.items():
    open(os.path.join(here, 'brief_%s_%s.md' % (label, group)), 'w').write('# Films of the group "%s" (%s)\n\nThe body faces +Y; "front" is its chest side. The floor is even. The grey spheres or plates are the player\'s hands or foot.\n\n' % (group, label) + '\n'.join(entries))
    print(group, len(entries))
