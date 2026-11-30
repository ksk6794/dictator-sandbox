# The seventh window: with the independent reading's fix to fall.ready (the aim is not held in the tick a run begins at the sign), a
# body struck sideways with 200 N*s toward the wall braces on it with its arm and stays up. FR-62's scenario of a hard fall at that
# wall is given a blow that still fells the body (280 N*s); the blow of 200 N*s becomes a scenario of its own, the brace at the wall.
#   python -I docs\recon\w7\wall_side_scenarios.py
import json, os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
path = os.path.join(REPO, 'Scenarios', 'fall_hurt_wall_side.json')
with open(path, encoding='utf-8-sig') as f:
    hurt = json.load(f)
brace = json.loads(json.dumps(hurt))
for e in hurt['events']:
    if e['type'] == 'impulse':
        e['impulse_ns'] = 280
with open(path, 'w', encoding='utf-8', newline='\n') as f:
    json.dump(hurt, f, indent=2, ensure_ascii=False)
    f.write('\n')
brace['name'] = 'fall_wall_side_braces'
brace['expect'] = {"fell": False, "end_state": "standing", "max_joint_stretch_cm": 2.0,
                   "measures": {"control.pose.command_jump_max_nm": {"max": 439.0}, "control.fall.r3.arms_caught": {"min": 1}}}
with open(os.path.join(REPO, 'Scenarios', 'fall_wall_side_braces.json'), 'w', encoding='utf-8', newline='\n') as f:
    json.dump(brace, f, indent=2, ensure_ascii=False)
    f.write('\n')
print('ok')
