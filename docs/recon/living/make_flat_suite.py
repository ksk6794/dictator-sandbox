# The suite's scenarios on the flat hands, for a look at the whole suite on them without making them the body:
#   python -I docs\recon\living\make_flat_suite.py          writes Saved\Recon\living\l3\suite_flat
#   Tools\sweep.ps1 -Name l3_suite_flat -Files Saved\Recon\living\l3\suite_flat -Sets "|behaviour.palm_hold=1,..."
#   python -I docs\recon\living\l3_suite_read.py sweep l3_suite_flat <baseline>
# Every scenario that names the default body (PA_SandboxNPC) and runs in the suite (60 s at most), with the body's physics
# asset PA_SandboxNPCPalm (Specs\physics\npc_body_palm.json). With "switch" as an argument the three scripts of
# flat_hands_switch.py are changed as that script changes them (the offered hand's point, one hit in the two struggles).
import glob, json, os, re, shutil, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
PALM = '/Game/Generated/Physics/PA_SandboxNPCPalm.PA_SandboxNPCPalm'
out = os.path.join(REPO, 'Saved', 'Recon', 'living', 'l3', 'suite_flat')
switch = len(sys.argv) > 1 and sys.argv[1] == 'switch'
shutil.rmtree(out, ignore_errors=True)
os.makedirs(out)
written = 0
for path in sorted(glob.glob(os.path.join(REPO, 'Scenarios', '*.json'))):
    name = os.path.basename(path)
    d = json.load(open(path, encoding='utf-8-sig'))
    body = d.get('body')
    if not isinstance(body, dict) or d.get('duration_s', 0) > 60:
        continue
    asset = body.get('physics_asset')
    if asset and 'PA_SandboxNPC.' not in asset:
        continue
    body['physics_asset'] = PALM
    if switch and name == 'command_give_hand_rising.json':
        for event in d['events']:
            for point in event.get('path', []) if event.get('at_bone') else []:
                if point['location_cm'] == [0, 0, 0]:
                    point['location_cm'] = [0, -6, 0]
    if switch and name in ('struggle_phase_hit.json', 'struggle_phase_push.json'):
        d['expect']['measures']['control.behaviour.fear_hits'] = {'min': 1}
    json.dump(d, open(os.path.join(out, name), 'w', encoding='utf-8'), indent=1)
    written += 1
print(written, 'scenarios on the flat hands in', out, '(the switch\'s three scripts changed)' if switch else '')
