# Read-only: measures from the audit films' traces (every body's place and turn at each checkpoint) and metrics.
# python -I measure.py  ->  measures.json and a printed report
import json, math, os, sys, csv

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
# What these scripts write goes under Saved, which is not in git (docs/recon keeps the scripts only).
HERE = os.path.join(REPO, 'Saved', 'Recon', 'living')
os.makedirs(HERE, exist_ok=True)

FILMS = os.path.join(REPO, 'Saved', 'Films')
G = 981.0


def load(tag):
    folder = os.path.join(FILMS, tag)
    with open(os.path.join(folder, 'trace.json'), encoding='utf-8-sig') as f:
        trace = json.load(f)
    with open(os.path.join(folder, 'metrics.json'), encoding='utf-8-sig') as f:
        metrics = json.load(f)
    rows = []
    for c in trace['checkpoints']:
        rows.append((c['t'], {b['bone']: (b['p'], b['q']) for b in c['bodies']}))
    rows.sort(key=lambda r: r[0])
    return rows, metrics, folder


def sub(a, b): return [a[0] - b[0], a[1] - b[1], a[2] - b[2]]
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def norm(a): return math.sqrt(dot(a, a))


def angle(a, b):
    na, nb = norm(a), norm(b)
    if na < 1e-6 or nb < 1e-6:
        return 0.0
    return math.degrees(math.acos(max(-1.0, min(1.0, dot(a, b) / (na * nb)))))


def qmul(a, b):
    ax, ay, az, aw = a; bx, by, bz, bw = b
    return [aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz]


def qconj(q): return [-q[0], -q[1], -q[2], q[3]]


def qrot(q, v):
    r = qmul(qmul(q, [v[0], v[1], v[2], 0.0]), qconj(q))
    return r[:3]


def yaw_between(q0, q1):
    # How far a level arrow fixed in the body has turned about the vertical, degrees.
    a0 = qrot(q0, [1, 0, 0]); a1 = qrot(q1, [1, 0, 0])
    if math.hypot(a0[0], a0[1]) < 0.3:
        a0 = qrot(q0, [0, 1, 0]); a1 = qrot(q1, [0, 1, 0])
    d = math.degrees(math.atan2(a1[1], a1[0]) - math.atan2(a0[1], a0[0]))
    return (d + 180.0) % 360.0 - 180.0


def at(rows, t):
    best = min(rows, key=lambda r: abs(r[0] - t))
    return best[1]


def knee(b, side): return angle(sub(b['calf_' + side][0], b['thigh_' + side][0]), sub(b['foot_' + side][0], b['calf_' + side][0]))
def elbow(b, side): return angle(sub(b['lowerarm_' + side][0], b['upperarm_' + side][0]), sub(b['hand_' + side][0], b['lowerarm_' + side][0]))
def hip(b, side): return 180.0 - angle(sub(b['spine_04'][0], b['pelvis'][0]), sub(b['calf_' + side][0], b['thigh_' + side][0]))
def trunk_tilt(b): return angle(sub(b['head'][0], b['pelvis'][0]), [0, 0, 1])


def first_time(rows, t0, test, t1=None):
    for t, b in rows:
        if t < t0 or (t1 is not None and t > t1):
            continue
        if test(t, b):
            return t
    return None


def r(v, n=2): return None if v is None else round(v, n)


def state_times(metrics):
    return [(e['t'], e['state']) for e in metrics['control'].get('events', []) if e.get('type') == 'state']


def first_hit_t(metrics, default=3.0):
    for e in metrics['control'].get('events', []):
        if e.get('type') == 'hit':
            return e['t']
    return default


out = {}

# --- Blows that leave the body up: who moves when, how far, the turn about the vertical, the arm's swing -----------------
HITS = {
    'au_hit_face_20': ('head', [0, -1, 0]), 'au_hit_jaw_20': ('head', [1, 0, 0]), 'au_hit_nape_20': ('head', [0, 1, 0]),
    'au_hit_chest_30': ('spine_04', [0, -1, 0]), 'au_hit_chest_80': ('spine_04', [0, -1, 0]), 'au_hit_belly_50': ('spine_02', [0, -1, 0]),
    'au_hit_side_40': ('spine_02', [1, 0, 0]), 'au_hit_back_40': ('spine_04', [0, 1, 0]), 'au_hit_kidney_40': ('spine_02', [0, 1, 0]),
    'au_hit_groin_50': ('pelvis', [0, -1, 0]), 'au_hit_shoulder_20': ('upperarm_l', [0, -1, 0]), 'au_hit_forearm_10': ('lowerarm_l', [0, -1, 0]),
    'au_hit_hand_5': ('hand_l', [0, -1, 0]), 'au_hit_thigh_front_60': ('thigh_l', [0, -1, 0]), 'au_hit_thigh_side_60': ('thigh_l', [-1, 0, 0]),
    'au_hit_thigh_back_40': ('thigh_l', [0, 1, 0]), 'au_kick_knee_back': ('calf_l', [0, 1, 0]), 'au_kick_ankle_side': ('foot_l', [-1, 0, 0]),
    'au_kick_ankle_back': ('foot_l', [0, 1, 0]), 'au_kick_shin_front': ('calf_l', [0, -1, 0]),
    'au_knockdown_head_front': ('head', [0, -1, 0]), 'au_knockdown_head_side': ('head', [1, 0, 0]),
}
hits = {}
for tag, (bone, way) in HITS.items():
    try:
        rows, m, folder = load(tag)
    except Exception as error:
        hits[tag] = {'error': str(error)}
        continue
    c = m['control']
    t0 = first_hit_t(m)
    b0 = at(rows, t0 - 0.03)

    def along(b, name):
        return dot(sub(b[name][0], b0[name][0]), way)

    span = [(t, b) for t, b in rows if t0 - 0.02 <= t <= t0 + 3.5]
    row = {'hit_t': r(t0, 3), 'sequence': '>'.join(c.get('state_sequence', [])), 'end': c.get('end_state'), 'steps': c.get('step_count'), 'recovery_steps': c.get('recovery_step_count'),
           'fell': m['metrics'].get('fell')}
    reaction = (c.get('reactions') or [{}])[0]
    row['first_target_change_s'] = r(reaction.get('first_target_change_s'), 3)
    row['step_lift_s'] = r(reaction.get('step_lift_s'), 3)
    behaviour = c.get('behaviour', {})
    row['face_holds'] = behaviour.get('face_holds'); row['belly_holds'] = behaviour.get('belly_holds'); row['belly_curls'] = behaviour.get('belly_curls')
    row['look_blows'] = behaviour.get('look_blows'); row['doubled'] = c.get('double_overs'); row['knockdowns'] = c.get('knockdowns')
    for name in ('pelvis', 'spine_04', 'head', 'hand_l', 'hand_r', bone):
        moved = first_time(span, t0, lambda t, b, name=name: abs(along(b, name)) >= 1.0)
        row['moves_1cm_' + name] = r(None if moved is None else moved - t0, 3)
        peak = max(span, key=lambda tb, name=name: along(tb[1], name))
        row['peak_cm_' + name] = r(along(peak[1], name), 1)
        row['peak_at_' + name] = r(peak[0] - t0, 2)
    # The head against the chest along the blow: how far it is left behind, and how far it then goes past.
    rel = [(t - t0, along(b, 'head') - along(b, 'spine_04')) for t, b in span]
    row['head_behind_chest_cm'] = r(min(v for _, v in rel), 1); row['head_behind_at_s'] = r(min(rel, key=lambda x: x[1])[0], 2)
    row['head_past_chest_cm'] = r(max(v for _, v in rel), 1); row['head_past_at_s'] = r(max(rel, key=lambda x: x[1])[0], 2)
    yaws = [(t - t0, yaw_between(b0['pelvis'][1], b['pelvis'][1]), yaw_between(b0['spine_04'][1], b['spine_04'][1])) for t, b in span]
    row['yaw_pelvis_max_deg'] = r(max(yaws, key=lambda x: abs(x[1]))[1], 1); row['yaw_chest_max_deg'] = r(max(yaws, key=lambda x: abs(x[2]))[2], 1)
    row['yaw_chest_at_s'] = r(max(yaws, key=lambda x: abs(x[2]))[0], 2)
    row['yaw_chest_end_deg'] = r(yaws[-1][2], 1)
    row['knee_l_max_deg'] = r(max(knee(b, 'l') for _, b in span), 1); row['knee_r_max_deg'] = r(max(knee(b, 'r') for _, b in span), 1)
    row['pelvis_lowest_cm'] = r(min(b['pelvis'][0][2] for _, b in span) - b0['pelvis'][0][2], 1)
    hits[tag] = row
out['hits'] = hits

# --- The arm's swing after a blow the body stands (au_hit_chest_30): the hand against the shoulder, fore and aft ----------
swing = {}
for tag in ('au_hit_chest_30', 'au_hit_back_40', 'au_hit_face_20'):
    try:
        rows, m, folder = load(tag)
    except Exception as error:
        swing[tag] = {'error': str(error)}
        continue
    t0 = first_hit_t(m)
    series = []
    for t, b in rows:
        if t < t0 - 0.5:
            continue
        # The arm's angle from straight down, in the plane the chest faces (the chest's own forward: world y turned with it).
        forward = qrot(b['spine_04'][1], [0, 1, 0])  # not exact for this skeleton; the sign only matters for the swing's shape
        arm = sub(b['hand_l'][0], b['upperarm_l'][0])
        series.append((t - t0, math.degrees(math.atan2(arm[1], -arm[2]))))
    rest = sum(v for t, v in series if t > 3.0) / max(1, len([1 for t, v in series if t > 3.0]))
    before = sum(v for t, v in series if t < 0) / max(1, len([1 for t, v in series if t < 0]))
    after = [(t, v - rest) for t, v in series if t >= 0]
    extremes = []
    for i in range(1, len(after) - 1):
        if (after[i][1] - after[i - 1][1]) * (after[i + 1][1] - after[i][1]) < 0 and abs(after[i][1]) > 1.0:
            if not extremes or after[i][0] - extremes[-1][0] > 0.08:
                extremes.append((round(after[i][0], 2), round(after[i][1], 1)))
    crossings = [round(after[i][0], 2) for i in range(1, len(after)) if after[i - 1][1] * after[i][1] < 0]
    swing[tag] = {'arm_angle_before_deg': r(before, 1), 'arm_angle_rest_deg': r(rest, 1), 'extremes_s_deg': extremes[:8], 'zero_crossings_s': crossings[:8]}
out['arm_swing'] = swing

# --- The stance: left against right, the feet's travel, the weight's share ----------------------------------------------------
try:
    rows, m, folder = load('au_stand')
    quiet = [(t, b) for t, b in rows if t >= 2.0]
    stand = {}
    for name in ('foot_l', 'foot_r', 'hand_l', 'hand_r', 'head', 'pelvis', 'spine_04'):
        xs = [b[name][0][0] for _, b in quiet]; ys = [b[name][0][1] for _, b in quiet]; zs = [b[name][0][2] for _, b in quiet]
        stand['travel_cm_' + name] = [r(max(xs) - min(xs), 2), r(max(ys) - min(ys), 2), r(max(zs) - min(zs), 2)]
    stand['knee_deg_l_r'] = [r(sum(knee(b, 'l') for _, b in quiet) / len(quiet), 1), r(sum(knee(b, 'r') for _, b in quiet) / len(quiet), 1)]
    stand['elbow_deg_l_r'] = [r(sum(elbow(b, 'l') for _, b in quiet) / len(quiet), 1), r(sum(elbow(b, 'r') for _, b in quiet) / len(quiet), 1)]
    stand['hip_deg_l_r'] = [r(sum(hip(b, 'l') for _, b in quiet) / len(quiet), 1), r(sum(hip(b, 'r') for _, b in quiet) / len(quiet), 1)]
    b = quiet[len(quiet) // 2][1]
    stand['hand_from_pelvis_cm_l_r'] = [[r(v, 1) for v in sub(b['hand_l'][0], b['pelvis'][0])], [r(v, 1) for v in sub(b['hand_r'][0], b['pelvis'][0])]]
    stand['foot_from_pelvis_cm_l_r'] = [[r(v, 1) for v in sub(b['foot_l'][0], b['pelvis'][0])], [r(v, 1) for v in sub(b['foot_r'][0], b['pelvis'][0])]]
    shares = []
    with open(os.path.join(folder, 'series.csv'), encoding='utf-8-sig') as f:
        for line in csv.DictReader(f):
            if float(line['t']) >= 2.0 and line['state'] == 'standing':
                left, right = float(line['foot_left_n']), float(line['foot_right_n'])
                if left + right > 1:
                    shares.append(left / (left + right))
    stand['left_share_mean_min_max'] = [r(sum(shares) / len(shares), 3), r(min(shares), 3), r(max(shares), 3)]
    stand['left_share_crosses_half'] = sum(1 for i in range(1, len(shares)) if (shares[i - 1] - 0.5) * (shares[i] - 0.5) < 0)
    stand['sway'] = {k: m['metrics']['sway'].get(k) for k in ('cop_speed_mean_cmps', 'cop_rms_ml_cm', 'cop_rms_ap_cm', 'period_s', 'period_correlation', 'seconds')}
    out['stand'] = stand
except Exception as error:
    out['stand'] = {'error': str(error)}

# --- Falls: the knees and hips as the body goes down, when the arms begin, what meets the floor ------------------------------
falls = {}
for by in ('blow', 'hand'):
    for a in range(0, 360, 45):
        tag = 'au_fall_{}_{:03d}'.format(by, a)
        try:
            rows, m, folder = load(tag)
        except Exception as error:
            falls[tag] = {'error': str(error)}
            continue
        c = m['control']; fall = c.get('fall') or {}
        row = {'fell': m['metrics'].get('fell'), 'sequence': '>'.join(c.get('state_sequence', []))}
        if not m['metrics'].get('fell') or 'started_t' not in fall:
            falls[tag] = row
            continue
        t_hit = first_hit_t(m); t_fall = fall['started_t']
        first = fall.get('time_to_first_touch_s'); trunk = fall.get('time_to_trunk_s')
        t_trunk = t_fall + (trunk if trunk is not None else (first or 0.5))
        row.update({'hit_t': r(t_hit, 2), 'fall_after_hit_s': r(t_fall - t_hit, 2), 'first_touch': fall.get('first_touch_bone'), 'first_touch_after_hit_s': r(None if first is None else t_fall + first - t_hit, 2),
                    'hand_after_hit_s': r(None if fall.get('time_to_hand_s') is None else t_fall + fall['time_to_hand_s'] - t_hit, 2), 'trunk_after_hit_s': r(t_trunk - t_hit, 2),
                    'hands_ahead_first': fall.get('hands_ahead_first'), 'head_struck': fall.get('head_struck'), 'head_mps': r(fall.get('head_impact_speed_mps')), 'pelvis_mps': r(fall.get('pelvis_impact_speed_mps')),
                    'hand_mps': r(fall.get('hand_impact_speed_mps')), 'rest_after_s': r(fall.get('rest_after_s'))})
        for label, t in (('at_hit', t_hit), ('at_fall', t_fall), ('fall+0.1', t_fall + 0.1), ('fall+0.2', t_fall + 0.2), ('at_trunk_touch', t_trunk)):
            b = at(rows, t)
            row['knee_' + label] = [r(knee(b, 'l'), 0), r(knee(b, 'r'), 0)]
            row['hip_' + label] = [r(hip(b, 'l'), 0), r(hip(b, 'r'), 0)]
        # The pelvis's fastest way down, and the head's, before they meet the floor (cm/s from two checkpoints).
        best_p = 0.0; best_h = 0.0
        for i in range(1, len(rows)):
            t = rows[i][0]
            if t < t_hit or t > t_trunk + 0.3:
                continue
            dt = rows[i][0] - rows[i - 1][0]
            if dt <= 0:
                continue
            best_p = max(best_p, (rows[i - 1][1]['pelvis'][0][2] - rows[i][1]['pelvis'][0][2]) / dt)
            best_h = max(best_h, (rows[i - 1][1]['head'][0][2] - rows[i][1]['head'][0][2]) / dt)
        row['pelvis_down_max_mps'] = r(best_p / 100.0); row['head_down_max_mps'] = r(best_h / 100.0)
        # When an arm first moves against the chest (its wrist 5 cm from where it was, in the chest's own frame).
        b_ref = at(rows, t_hit - 0.03)

        def local(b, name):
            return qrot(qconj(b['spine_04'][1]), sub(b[name][0], b['spine_04'][0]))

        onset = None
        for side in ('l', 'r'):
            ref = local(b_ref, 'hand_' + side)
            t_on = first_time(rows, t_hit, lambda t, b, side=side, ref=ref: norm(sub(local(b, 'hand_' + side), ref)) >= 5.0)
            if t_on is not None and (onset is None or t_on < onset):
                onset = t_on
        row['arm_moves_after_hit_s'] = r(None if onset is None else onset - t_hit, 3)
        # Lying at the end: the pose.
        b = rows[-1][1]
        row['end_knee'] = [r(knee(b, 'l'), 0), r(knee(b, 'r'), 0)]; row['end_elbow'] = [r(elbow(b, 'l'), 0), r(elbow(b, 'r'), 0)]
        row['end_knee_height_cm'] = [r(b['calf_l'][0][2], 0), r(b['calf_r'][0][2], 0)]
        row['end_head_height_cm'] = r(b['head'][0][2], 0)
        falls[tag] = row
out['falls'] = falls

# --- Getting up: who rises first, how it ends -------------------------------------------------------------------------------
getups = {}
for tag in ('au_getup_back', 'au_getup_front', 'au_getup_side'):
    try:
        rows, m, folder = load(tag)
    except Exception as error:
        getups[tag] = {'error': str(error)}
        continue
    states = state_times(m)
    row = {'states': [(r(t, 2), s) for t, s in states]}
    t_lying = next((t for t, s in states if s == 'lying'), None)
    t_up = next((t for t, s in states if s == 'get_up'), None)
    t_stand = next((t for t, s in states if s == 'standing' and t_up is not None and t > t_up), None)
    if t_up is not None:
        b_lie = at(rows, t_up - 0.05)
        row['lay_s'] = r(None if t_lying is None else t_up - t_lying, 2)
        for name in ('head', 'spine_04', 'pelvis'):
            t_rise = first_time(rows, t_up, lambda t, b, name=name: b[name][0][2] - b_lie[name][0][2] >= 5.0)
            row['rises_5cm_' + name] = r(None if t_rise is None else t_rise - t_up, 2)
        # Before the get-up began: did anything stir? The head's and the hands' travel while lying.
        lying = [(t, b) for t, b in rows if t_lying is not None and t_lying + 0.5 <= t <= t_up]
        if lying:
            for name in ('head', 'hand_l', 'hand_r'):
                row['lying_travel_cm_' + name] = r(max(norm(sub(b[name][0], lying[0][1][name][0])) for _, b in lying), 1)
        if t_stand is not None:
            row['get_up_s'] = r(t_stand - t_up, 2)
            b_s = at(rows, t_stand)
            row['trunk_tilt_at_standing_deg'] = r(trunk_tilt(b_s), 1)
            end_tilt = trunk_tilt(rows[-1][1])
            t_straight = first_time(rows, t_stand, lambda t, b: trunk_tilt(b) <= end_tilt + 3.0)
            row['trunk_straight_after_standing_s'] = r(None if t_straight is None else t_straight - t_stand, 2)
            row['end_trunk_tilt_deg'] = r(end_tilt, 1)
            row['steps_in_run'] = m['control'].get('step_count')
            later = [(r(t - t_stand, 2), s) for t, s in states if t > t_stand]
            row['after_standing'] = later
            # The feet's travel after the body is called standing: the steps that end the get-up.
            for name in ('foot_l', 'foot_r'):
                row['after_standing_travel_cm_' + name] = r(max(math.hypot(b[name][0][0] - b_s[name][0][0], b[name][0][1] - b_s[name][0][1]) for t, b in rows if t >= t_stand), 1)
    g = m['control'].get('get_up') or {}
    row['clip'] = g.get('clip'); row['rise_trunk_deg'] = g.get('rise_trunk_deg'); row['rise_feet_cm'] = g.get('rise_feet_cm'); row['assist_force_share_mean'] = g.get('assist_force_share_mean')
    getups[tag] = row
out['getups'] = getups

# --- On the floor ----------------------------------------------------------------------------------------------------------------
lying = {}
try:
    rows, m, folder = load('au_lying_long')
    states = state_times(m)
    t_lying = next((t for t, s in states if s == 'lying'), 4.0)
    rest = [(t, b) for t, b in rows if t >= t_lying + 1.0]
    b = rows[-1][1]
    row = {'lying_from_s': r(t_lying, 2), 'still_longest_s': m['metrics']['stillness'].get('longest_still_s'), 'still_by_state': m['metrics']['stillness'].get('longest_still_by_state_s')}
    for name in ('head', 'hand_l', 'hand_r', 'foot_l', 'foot_r', 'spine_04', 'calf_l', 'calf_r'):
        row['travel_after_1s_cm_' + name] = r(max(norm(sub(bb[name][0], rest[0][1][name][0])) for _, bb in rest), 2)
    row['knee_deg_l_r'] = [r(knee(b, 'l'), 0), r(knee(b, 'r'), 0)]; row['elbow_deg_l_r'] = [r(elbow(b, 'l'), 0), r(elbow(b, 'r'), 0)]; row['hip_deg_l_r'] = [r(hip(b, 'l'), 0), r(hip(b, 'r'), 0)]
    row['heights_cm'] = {name: r(b[name][0][2], 0) for name in ('head', 'spine_04', 'pelvis', 'calf_l', 'calf_r', 'foot_l', 'foot_r', 'hand_l', 'hand_r', 'lowerarm_l', 'lowerarm_r')}
    row['head_yaw_vs_chest_deg'] = r(yaw_between(b['spine_04'][1], b['head'][1]) - yaw_between(rows[0][1]['spine_04'][1], rows[0][1]['head'][1]), 1)
    lying['au_lying_long'] = row
except Exception as error:
    lying['au_lying_long'] = {'error': str(error)}
try:
    rows, m, folder = load('au_lying_poke')
    row = {'sequence': '>'.join(m['control'].get('state_sequence', [])), 'hit_events': [(r(e['t'], 2), e.get('bone'), r(norm(e['impulse_ns']) if isinstance(e.get('impulse_ns'), list) else e.get('impulse_ns'), 1)) for e in m['control'].get('events', []) if e.get('type') == 'hit'],
           'reactions': [(r(x.get('hit_t'), 2), x.get('bone'), x.get('first_target_change_s'), x.get('first_strength_change_s')) for x in (m['control'].get('reactions') or [])],
           'covers': len((m['control'].get('behaviour') or {}).get('covers') or [])}
    for t_poke, name in ((4.0, 'lowerarm_l'), (6.0, 'head'), (8.0, 'calf_r')):
        b0 = at(rows, t_poke - 0.05)
        after = [(t, b) for t, b in rows if t_poke <= t <= t_poke + 1.9]
        peak = max(after, key=lambda tb: norm(sub(tb[1][name][0], b0[name][0])))
        row['poke_' + name] = {'peak_cm': r(norm(sub(peak[1][name][0], b0[name][0])), 1), 'peak_at_s': r(peak[0] - t_poke, 2), 'left_after_1.9s_cm': r(norm(sub(after[-1][1][name][0], b0[name][0])), 1),
                               'head_turned_deg': r(max(abs(yaw_between(b0['head'][1], b['head'][1])) for _, b in after), 1),
                               'other_hand_travel_cm': r(max(norm(sub(b['hand_r'][0], b0['hand_r'][0])) for _, b in after), 1)}
    lying['au_lying_poke'] = row
except Exception as error:
    lying['au_lying_poke'] = {'error': str(error)}
try:
    rows, m, folder = load('au_lying_lift_arm')
    hands = (m.get('effectors') or {}).get('list') or {}
    row = {'effectors': {k: {kk: v.get(kk) for kk in ('grabs', 'last_grabbed', 'grab_frames', 'grab_slips', 'max_grab_force_n')} for k, v in hands.items()} if isinstance(hands, dict) else str(type(hands))}
    zs = [(t, b['lowerarm_l'][0][2], b['hand_l'][0][2]) for t, b in rows]
    floor_z = sum(z for t, z, h in zs if 2.0 <= t <= 2.9) / max(1, len([1 for t, z, h in zs if 2.0 <= t <= 2.9]))
    top = max(zs, key=lambda x: x[1])
    row['forearm_rest_height_cm'] = r(floor_z, 1); row['forearm_top_cm'] = r(top[1], 1); row['top_at_s'] = r(top[0], 2)
    # After the hand lets go (6.4 s): the forearm's way down.
    release = 6.4
    after = [(t, z) for t, z, h in zs if t >= release]
    if after:
        z_rel = after[0][1]
        drop = z_rel - floor_z
        t_down = next((t for t, z in after if z - floor_z <= 2.0), None)
        row['height_at_release_cm'] = r(z_rel, 1); row['drop_cm'] = r(drop, 1)
        row['down_within_2cm_after_s'] = r(None if t_down is None else t_down - release, 2)
        row['free_fall_would_take_s'] = r(math.sqrt(2.0 * max(drop, 0.0) / G), 2)
        speed = 0.0
        for i in range(1, len(after)):
            dt = after[i][0] - after[i - 1][0]
            if dt > 0:
                speed = max(speed, (after[i - 1][1] - after[i][1]) / dt)
        row['fastest_down_mps'] = r(speed / 100.0)
        row['free_fall_speed_at_floor_mps'] = r(math.sqrt(2.0 * G * max(drop, 0.0)) / 100.0)
        row['elbow_deg_at_top_release_end'] = [r(elbow(at(rows, top[0]), 'l'), 0), r(elbow(at(rows, release), 'l'), 0), r(elbow(rows[-1][1], 'l'), 0)]
    lying['au_lying_lift_arm'] = row
except Exception as error:
    lying['au_lying_lift_arm'] = {'error': str(error)}
out['lying'] = lying

with open(os.path.join(HERE, 'measures.json'), 'w', encoding='utf-8') as f:
    json.dump(out, f, indent=1, ensure_ascii=False)
print(json.dumps(out, indent=1, ensure_ascii=False))
