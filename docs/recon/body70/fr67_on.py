# FR-67 switched on by the owner's yes (decision 163): the fall called at a pelvis tilt of 30 degrees, the get-up at 0.75 of
# its clip's pace with a roll of 2 s, and the scenarios timed to the fall and the get-up as they were put right by what each
# shows (docs/testing.md, "FR-67 switched on").
#   python -I docs\recon\body70\fr67_on.py
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
RATE = 0.75
GETUP_START_S = 2.011    # where the get-up of the scenarios below begins (lay still 1.5 s after the fall at 0.522 s)
FALL_SHIFT_S = 3.100 - 3.422   # the fall from 200 N*s at 45 degrees is called this much sooner at 30 degrees


def edit(path, old, new, count=1):
    full = os.path.join(REPO, path)
    raw = open(full, 'rb').read()
    bom = raw.startswith(b'\xef\xbb\xbf')
    text = raw.decode('utf-8-sig')
    crlf = '\r\n' in text
    text = text.replace('\r\n', '\n')
    assert text.count(old) == count, (path, old, text.count(old))
    text = text.replace(old, new)
    if crlf:
        text = text.replace('\n', '\r\n')
    open(full, 'wb').write((b'\xef\xbb\xbf' if bom else b'') + text.encode('utf-8'))


def in_getup(t):
    # The same moment of the clip at the slower pace.
    return round(GETUP_START_S + (t - GETUP_START_S) / RATE, 3)


def in_fall(t):
    return round(t + FALL_SHIFT_S, 3)


# The tuning.
edit('Config/Tuning/body.json', '"fall_tilt_deg": 35,', '"fall_tilt_deg": 30,')
edit('Config/Tuning/body.json', '"rate": 1.0,', '"rate": 0.75,')
edit('Config/Tuning/body.json', '"roll_s": 1.5,', '"roll_s": 2.0,')

# R3's catch while falling: the second blow, the hold and the push at the same moment of the fall.
edit('Scenarios/fall_phase_catch_hit.json', '"t": 3.6,', '"t": %g,' % in_fall(3.6))
edit('Scenarios/fall_phase_catch_hold.json', '"t": 3.4,', '"t": %g,' % in_fall(3.4))
edit('Scenarios/fall_phase_catch_push.json', '"t": 3.55,', '"t": %g,' % in_fall(3.55))
# A command, a hand and a blow at the same moment of the get-up's clip.
edit('Scenarios/command_give_hand_risen_refused.json', '"t": 4.3,', '"t": %g,' % in_getup(4.3))
edit('Scenarios/getup_pull_arm_yield_sit.json', '"t": 3.38,', '"t": %g,' % in_getup(3.38))
edit('Scenarios/protect_hit_rising_legs.json', '"t":  3.9,', '"t":  %g,' % in_getup(3.9))
# The get-up the offered hand helps takes as long again as its pace is slower.
edit('Scenarios/command_give_hand_lying.json', '"max":  4.5', '"max":  %g' % round(4.5 / RATE, 2))
# The hand that held the roll lets go and goes back the way it came (it rose over the chest, where the rising head met it).
edit('Scenarios/getup_roll_hold.json', '''        {
          "t": 2.7,
          "location_cm": [
            0,
            0,
            100
          ]''', '''        {
          "t": 2.7,
          "location_cm": [
            100,
            60,
            100
          ]''')
# The body falls from less now, and takes less from a hand that pushes it over.
edit('Scenarios/effector_push_chest_falls.json', '"min_effector_impulse_ns": 150,', '"min_effector_impulse_ns": 100,')
# L5's sign comes before the fall is called, by less now that it is called at 30 degrees.
edit('Scenarios/fall_ready_begins_at_sign.json', '''      "control.fall.sign.lead_s.0": {
        "min": 0.25
      },''', '''      "control.fall.sign.lead_s.0": {
        "min": 0.05
      },''')
edit('Scenarios/fall_sign_before_side_fall.json', '''      "control.fall.sign.lead_s.0": {
        "min": 0.25,
        "max": 0.6
      },''', '''      "control.fall.sign.lead_s.0": {
        "min": 0.05,
        "max": 0.6
      },''')
# The breath of a body on its chest: the pauses the owner passed on the new body (decision 158: 1.9 s).
edit('Scenarios/breath_lying_flat.json', '''      "metrics.stillness.longest_still_by_state_s.lying": {
        "max": 1.0
      },''', '''      "metrics.stillness.longest_still_by_state_s.lying": {
        "max": 1.9
      },''')
# The wall holds a body that a blow from a side would fell in the open: 160 N*s (200 fells it before it reaches the wall).
edit('Scenarios/legs_wall_side_stands.json', '"impulse_ns": 200,', '"impulse_ns": 160,')
print('FR-67 on')
