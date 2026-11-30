# The tuning the new body of FR-66 changes (decision 156), for switch.py and make_films70.py; `python -I tuning70.py` prints it as
# a -Tune string. Each value is today's times the ratio of the new body's length to today's that it stands for, measured on the
# two meshes by measure_body.py (Saved\Recon\body70\figures_SandboxNPC.json and figures_SandboxNPC70.json; the build of
# 30 November evening, decision 157: the belly drawn in, Muscularity 0 and Fat -1, the body texture 6).
LEGS = 0.974        # thigh and shank
PELVIS = 0.980      # the pelvis bone's height: the trunk's and legs' moment against gravity
HIPS = 0.989        # the hip joints' spacing
FOOT = 1.065        # the foot's length
ARM = 0.940         # upper arm and forearm
KNEE = 0.989        # the knee joint's height
HEAD = 0.951        # the head's breadth and depth
CHEST = 0.955       # the chest's girth
HAND = 1.024        # the hand, wrist to the middle knuckle
NAVEL = 0.976       # the girth at the navel
SHOULDERS = 0.947   # the shoulders' breadth at their joints


def scaled(today, ratio):
    return (today, round(today * ratio, 1))


# name: (today's value, the new body's)
TUNING = {
    'balance.step_reach_cm': scaled(60, LEGS), 'balance.step_width_min_cm': scaled(18, HIPS),
    'balance.cross_offset_cm': scaled(22, FOOT), 'balance.cross_past_cm': scaled(12, HIPS),
    'thresholds.fall_pelvis_drop_cm': scaled(20, PELVIS), 'balance.lower_max_cm': scaled(15, PELVIS),
    'balance.step_lift_cm': scaled(8, LEGS), 'reactions.knee_give_reach_cm': scaled(25, KNEE),
    'fall.reach_ahead_cm': scaled(30, ARM), 'getup.arm_reach_cm': scaled(15, ARM), 'getup.arm_pull_in_cm': scaled(35, ARM),
    'behaviour.offer_reach_cm': scaled(90, ARM), 'behaviour.struggle_pull_in_cm': scaled(45, ARM),
    'behaviour.struggle_leg_in_cm': scaled(70, LEGS), 'perception.head_radius_cm': scaled(10, HEAD),
    'perception.trunk_radius_cm': scaled(15, CHEST),
    # The lengths of R5's and L3's holds that stand for the body's (found at the switch; decision 160): a hand's place from the
    # head's middle and the face's, the palm's middle along the hand, two palms' spread across the belly and one over another,
    # and the drop between a lying body's shoulders.
    'behaviour.face_hold_reach_cm': scaled(9, HEAD), 'behaviour.knockdown_face_spread_cm': scaled(4, HEAD),
    'behaviour.palm_along_cm': scaled(6, HAND), 'behaviour.palm_stack_cm': scaled(4.5, HAND),
    'behaviour.palm_stack_side_cm': scaled(3, HAND), 'behaviour.belly_hold_spread_cm': scaled(7, NAVEL),
    'behaviour.palm_under_arm_cm': scaled(12, SHOULDERS),
}
# Every joint's muscle by the size it moves: the same mass on shorter levers needs that much less torque against gravity (m g L).
for _kind, _ratio in (('spine_02', PELVIS), ('spine_04', PELVIS), ('clavicle', PELVIS), ('thigh', PELVIS), ('calf', PELVIS),
                      ('foot', PELVIS), ('ball', PELVIS), ('upperarm', ARM), ('lowerarm', ARM), ('hand', ARM)):
    TUNING['muscles.joints.%s.stiffness_scale' % _kind] = (1, _ratio)
    TUNING['muscles.joints.%s.max_torque_scale' % _kind] = (1, _ratio)
# The breath's collarbones by their length (8 degrees on 16.6 cm, 8.9 on 14.9).
for _pose in ('breath', 'breath_front'):
    for _side in ('l', 'r'):
        TUNING['poses.%s.clavicle_%s.swing2_deg' % (_pose, _side)] = (8, 8.9)

if __name__ == '__main__':
    # --old: the values the body before the switch had (decision 160), for a tool run on it after the switch.
    import sys
    column = 0 if '--old' in sys.argv[1:] else 1
    print(','.join('%s=%g' % (name, values[column]) for name, values in TUNING.items()))
