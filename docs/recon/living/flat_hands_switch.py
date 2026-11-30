# The flat hands as the body: every edit of the switch in one place, for the day the owner says yes (docs/recon/window6_plan.md,
# "For the owner's look", the row of the flat hands; docs/testing.md, "A flat hand that weighs as today's hand").
#   python -I docs\recon\living\flat_hands_switch.py          makes the edits in the working tree
#   then: Tools\gen-assets.ps1, Tools\build.ps1 (nothing to build, it stops the pool), Tools\test.ps1, Tools\suite.ps1 -Baseline <last>,
#   the tables (Tools\checks.ps1 -What matrix,knockdowns,stand,seeds,grabs,natural_quick), a new baseline.
#   To take it back before a commit: git checkout Specs Scenarios, then Tools\gen-assets.ps1.
# What it changes:
#   1. Specs\physics\npc_body.json: each hand takes the flat hand of npc_body_palm.json (three capsules that collide, the
#      template's box for the weight alone: "weighs_as").
#   2. Scenarios\command_give_hand_rising.json: the scripted hand comes to the offered hand 6 cm toward the body's feet (at the
#      bone itself it is nearer to the thigh than to a hand 1.3 cm thick, and takes the thigh).
#   3. Scenarios\struggle_phase_hit.json, struggle_phase_push.json: one hit felt as fear is expected, not two (the second was the
#      scripted hand coming down on the box of the hand it was about to take).
#   4. The scenarios that name the body with flat hands (the nine Scenarios\palm_*.json and fall_hurt_back_reaches_for_face.json):
#      they run on the default body, which is theirs now.
# What it does not change and the owner decides with it: C25's largest command jump is 457 N*m on this body (439 on today's, the
# same jump in the same two scenarios); decision 15 lets no part raise it without the owner's exception.
import glob, json, os, re

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))


def read(path):
    return open(os.path.join(REPO, path), encoding='utf-8', newline='').read()


def write(path, text):
    open(os.path.join(REPO, path), 'w', encoding='utf-8', newline='').write(text)


def replace_once(text, old, new, what):
    assert text.count(old) == 1, '%s: %d matches of %r' % (what, text.count(old), old[:60])
    return text.replace(old, new)


# 1. the hands
body = read('Specs/physics/npc_body.json')
palm = read('Specs/physics/npc_body_palm.json')
for side in ('l', 'r'):
    old = '{"bone": "hand_%s", "mass_fraction": 0.0061, "inertia_scale": 3, "shapes_from": ["hand_%s"]}' % (side, side)
    found = re.search(r'\{"bone": "hand_%s", [^\n]*"weighs_as": \["hand_%s"\][^\n]*\]\}' % (side, side), palm)
    assert found, 'the flat hand_%s is not in npc_body_palm.json' % side
    body = replace_once(body, old, found.group(0), 'npc_body.json hand_' + side)
write('Specs/physics/npc_body.json', body)

# 2. the offered hand
path = 'Scenarios/command_give_hand_rising.json'
text = read(path)
at = re.compile(r'("location_cm":\s*\[\s*)0(,\s*)0(,\s*)0(\s*\])')
assert len(at.findall(text)) == 3, '%s: %d points at the bone itself' % (path, len(at.findall(text)))
write(path, at.sub(r'\g<1>0\g<2>-6\g<3>0\g<4>', text))

# 3. the struggles
for name in ('struggle_phase_hit', 'struggle_phase_push'):
    path = 'Scenarios/%s.json' % name
    text = read(path)
    hits = re.compile(r'("control\.behaviour\.fear_hits":\s*\{\s*"min":\s*)2(\s*\})')
    assert len(hits.findall(text)) == 1, path
    write(path, hits.sub(r'\g<1>1\g<2>', text))

# 4. the palm's scenarios on the default body
count = 0
for full in sorted(glob.glob(os.path.join(REPO, 'Scenarios', '*.json'))):
    path = os.path.relpath(full, REPO)
    text = read(path)
    if 'PA_SandboxNPCPalm' not in text:
        continue
    text = replace_once(text, 'PA_SandboxNPCPalm.PA_SandboxNPCPalm', 'PA_SandboxNPC.PA_SandboxNPC', path)
    write(path, text)
    assert json.loads(text)
    count += 1
assert count == 10, count
print('the flat hands are the body in the working tree: the spec, three scenarios, the ten scenarios that named the flat hands; now Tools\\gen-assets.ps1')
