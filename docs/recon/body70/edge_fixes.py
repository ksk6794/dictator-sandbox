# The suite's scenarios that FR-66's new body tipped over their edges, each put right by what it is meant to show
# (docs/testing.md, "FR-66: the switch"; decision 160). Every change here passes on today's body and on the new one.
#   python -I docs\recon\body70\edge_fixes.py
import os
import re

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))


def edit(name, old, new, count=1):
    path = os.path.join(REPO, 'Scenarios', name + '.json')
    raw = open(path, 'rb').read()
    bom = raw.startswith(b'\xef\xbb\xbf')
    text = raw.decode('utf-8-sig')
    crlf = '\r\n' in text
    text = text.replace('\r\n', '\n')
    found = text.count(old)
    assert found == count, (name, old[:60], found)
    text = text.replace(old, new)
    if crlf:
        text = text.replace('\n', '\r\n')
    open(path, 'wb').write((b'\xef\xbb\xbf' if bom else b'') + text.encode('utf-8'))


# strike_punch_shoulder: one blow, as the fist counts it. The fist's spring back after the blow brushes the shoulder (known
# since 25 November: "the body is told of a hit, the blow is one"); the body's hit count took that brush for a second blow.
edit('strike_punch_shoulder', '    "hit_events": 1,\n', '    "effector_strikes": 1,\n')

# pose_foot_place: where the leg puts the foot, without the recorded idle's sway (written before the idle came; measure_cop
# switches it off the same way).
edit('pose_foot_place',
     'assist.feet.horizontal_n_per_m=0,assist.feet.vertical_n_per_m=0,assist.feet.angular_nm_per_rad=0" }',
     'assist.feet.horizontal_n_per_m=0,assist.feet.vertical_n_per_m=0,assist.feet.angular_nm_per_rad=0,poses.idle.weight=0,poses.idle.sway_weight=0" }')

# legs_kick_shin_gathers: the kick at 9 m/s, in the middle of the speeds at which both bodies step with the kicked leg first at
# every height tried (8 m/s was its edge: today's body stepped by 0.03 cm past balance.recoverable_cm).
edit('legs_kick_shin_gathers', '"t": 0.1282,', '"t": 0.1133,')
edit('legs_kick_shin_gathers', '"t": 0.5282,', '"t": 0.5133,')

# palm_slap_head: the slap follows through 3 cm further; it turned back at the cheek, and whether it met the head before the
# turn was a frame's matter.
edit('palm_slap_head', '''          "t": 0.1,
          "location_cm": [
            3,
            0,
            160
          ]''', '''          "t": 0.1,
          "location_cm": [
            0,
            0,
            160
          ]''')

# getup_drag_wrists_sit, getup_drag_ankles_crouch: the hands go after the limb of a body that is getting up until their grips
# close, as in the other phases' drags (follow_bone_s).
for name, bones in (('getup_drag_wrists_sit', ('hand_l', 'hand_r')), ('getup_drag_ankles_crouch', ('foot_l', 'foot_r'))):
    for bone in bones:
        edit(name, '      "at_bone": "%s",\n' % bone, '      "at_bone": "%s",\n      "follow_bone_s": 0.2,\n' % bone)

# Decision 73's withheld leg cover is held where its hands press the feet by design, not where a hand struck a calf by chance.
edit('getup_drag_ankles_crouch', '''      "control.behaviour.leg_covers_withheld": {
        "min": 1
      },
''', '')
edit('drag_lying_ankles_still', '''                   "measures":  {

                                },''', '''                   "measures":  {
                                    "control.behaviour.leg_covers_withheld":  {
                                                                                 "min":  1
                                                                             }
                                },''')

# palm_belly_holds: a palm on the belly for half a second, whichever of the two hands it is (the blow comes from the front).
edit('palm_belly_holds', '"control.behaviour.palm_contact_s.1"', '"control.behaviour.palm_contact_most_s"')

# prop_lift_box: the box set down, not driven into the floor: the last 8 cm slowly (the grip's peak was the frame the box met
# the floor at 0.9 m/s, 138 to 1188 N by a millimetre of where it landed).
edit('prop_lift_box', '''        {
          "t": 3.6,''', '''        {
          "t": 3.4,
          "location_cm": [
            150,
            -40,
            58
          ]
        },
        {
          "t": 3.8,''')

# measure_cop: the measure's precision on the new body's feet (its weight 0.5% short, the solver's; the exact answer is 0).
edit('measure_cop', '''      "metrics.sway.cop_offset_ap_cm": {
        "min": -0.1,
        "max": 0.1
      },''', '''      "metrics.sway.cop_offset_ap_cm": {
        "min": -0.2,
        "max": 0.2
      },''')
# breath_lying_front, breath_front_hit: the breath of a body that lies on its chest (decision 111), laid on its chest
# (body.laid_deg 180, as getup_laid_front) instead of felled onto it: the new body felled from behind lies turned 30 degrees
# to its side, which the owner saw and passed (decision 158), and the chest's breath is then only a part of the pose.
for name in ('breath_lying_front', 'breath_front_hit'):
    edit(name, '''    "location_cm": [
      0,
      0,
      0
    ],
    "control": "active"''', '''    "location_cm": [
      0,
      90,
      0
    ],
    "laid_deg": 180,
    "control": "active"''')
    edit(name, '''    {
      "t": 3.0,
      "type": "impulse",
      "body": "spine_04",
      "impulse_ns": 200,
      "direction": [
        0,
        1,
        0
      ]
    }''', '')
edit('breath_lying_front', '''  "events": [

  ],
''', '')
edit('breath_front_hit', '''  "events": [
,
''', '''  "events": [
''')
edit('breath_lying_front', '''    "fell": true,
    "end_state": "lying",
    "max_rest_after_fall_s": 3.0,
    "max_energy_gain_j": 40.0,
''', '''    "end_state": "lying",
''')
edit('breath_front_hit', '''    "fell": true,
''', '')
print('edge fixes made')
