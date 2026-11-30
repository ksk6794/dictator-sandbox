# L5: a folder of knockdowns (Tools\knockdowns.ps1 -Out <folder>) in one line: the falls, in how many the head struck the floor
# (0.5 m/s or more downward), the fastest head, in how many a hand or forearm came first and ahead, the most energy gained,
# the slowest rest.
#   python -I docs\recon\living\l5_knock_read.py <label>=<folder> [<label>=<folder> ...]
import glob, json, os, sys

for arg in sys.argv[1:]:
    label, folder = arg.split('=', 1)
    falls = struck = touched = ahead = judged = 0
    fastest = gain = rest = 0.0
    for path in glob.glob(os.path.join(folder, 'runs', '*', 'metrics.json')):
        m = json.load(open(path, encoding='utf-8-sig'))
        fall = (m.get('control') or {}).get('fall') or {}
        if fall.get('started_t') is None:
            continue
        falls += 1
        speed = fall.get('head_impact_speed_mps')
        touched += 1 if fall.get('head_touched') else 0
        struck += 1 if fall.get('head_struck') else 0
        fastest = max(fastest, speed or 0.0)
        if fall.get('hands_ahead_first') is not None:
            judged += 1
            ahead += 1 if fall.get('hands_ahead_first') else 0
        gain = max(gain, (m.get('energy') or {}).get('max_gain_j') or 0.0)
        rest = max(rest, fall.get('rest_after_s') or 0.0)
    print('%-26s %d falls | the head struck in %d (touched in %d), fastest %.1f m/s | hands first and ahead %d of %d | most energy gained %3.0f J | slowest rest %.2f s' % (
        label, falls, struck, touched, fastest, ahead, judged, gain, rest))
