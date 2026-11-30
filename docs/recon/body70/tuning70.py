# The tuning the new body of FR-66 changes (decision 156), for switch.py and make_films70.py.
# name: (today's value, the new body's), in Config\Tuning\body.json or poses.json (decision 156). The lengths of the body, each
# by the length it stands for (the legs x0.970, the pelvis's height x0.973, the hip joints' spacing x1.021, the foot x1.076, the
# arm x0.957, the knee's height x1.004, the head x1.015, the chest's girth x0.954; docs/recon/body70_plan.md, the table "before");
# every joint's muscle by the size it moves (gravity's moment m g L at the same mass: the trunk, collarbones and legs x0.973, the
# arms x0.957, the neck and head x1); the breath's collarbones by their length (8 degrees on 16.6 cm, 8.9 on 14.9).
TUNING = {
    'balance.step_reach_cm': (60, 58.2), 'balance.step_width_min_cm': (18, 18.4), 'balance.cross_offset_cm': (22, 23.7),
    'balance.cross_past_cm': (12, 12.3), 'thresholds.fall_pelvis_drop_cm': (20, 19.5), 'balance.lower_max_cm': (15, 14.6),
    'balance.step_lift_cm': (8, 7.8), 'reactions.knee_give_reach_cm': (25, 25.1), 'fall.reach_ahead_cm': (30, 28.7),
    'getup.arm_reach_cm': (15, 14.4), 'getup.arm_pull_in_cm': (35, 33.5), 'behaviour.offer_reach_cm': (90, 86.1),
    'behaviour.struggle_pull_in_cm': (45, 43.1), 'behaviour.struggle_leg_in_cm': (70, 67.9),
    'perception.head_radius_cm': (10, 10.2), 'perception.trunk_radius_cm': (15, 14.3),
}
for _kind, _scale in (('spine_02', 0.973), ('spine_04', 0.973), ('clavicle', 0.973), ('thigh', 0.973), ('calf', 0.973),
                      ('foot', 0.973), ('ball', 0.973), ('upperarm', 0.957), ('lowerarm', 0.957), ('hand', 0.957)):
    TUNING['muscles.joints.%s.stiffness_scale' % _kind] = (1, _scale)
    TUNING['muscles.joints.%s.max_torque_scale' % _kind] = (1, _scale)
for _pose in ('breath', 'breath_front'):
    for _side in ('l', 'r'):
        TUNING['poses.%s.clavicle_%s.swing2_deg' % (_pose, _side)] = (8, 8.9)
