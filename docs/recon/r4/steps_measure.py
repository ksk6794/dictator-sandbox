"""R4's steps every way (docs/recon/r4/clip_steps.py): one line a run of a sweep, read from its files: the end, the pelvis's way, how many
times each foot came down (left the floor under 30 N and stood again over 150 N), the feet's slide under load (foot_slide.py's way of
reading it), the share of loaded frames on the toe (foot_pitch.py's), how closely the body followed the clip (lead_error.py's), the world's
help while led (control.authority, the state led: the mean and the largest in body weights, the seconds), the largest command jump.
   python -I docs/recon/r4/steps_measure.py <the sweep's runs folder, e.g. Saved/Sweeps/r4s_b/runs/001> [from s] [to s]
The feet are read up to the lead's end (or [to s] if earlier)."""
import csv
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def tool(name, *args):
    done = subprocess.run([sys.executable, '-I', os.path.join(HERE, name)] + [str(a) for a in args], capture_output=True, text=True)
    return (done.stdout.strip().splitlines() or [''])[-1] if done.returncode == 0 else 'error: ' + done.stderr.strip().splitlines()[-1]


def touchdowns(run, t0, t1):
    rows = list(csv.DictReader(open(os.path.join(run, 'series.csv'), encoding='utf-8-sig')))
    out = []
    for key in ('foot_left_n', 'foot_right_n'):
        up = False
        n = 0
        for r in rows:
            t = float(r['t'])
            if t < t0 or t > t1:
                continue
            f = float(r[key])
            if f < 30.0:
                up = True
            elif f > 150.0 and up:
                up = False
                n += 1
        out.append(n)
    return out


def main():
    runs = sys.argv[1]
    t0 = float(sys.argv[2]) if len(sys.argv) > 2 else 3.0
    t1 = float(sys.argv[3]) if len(sys.argv) > 3 else 99.0
    for name in sorted(os.listdir(runs)):
        run = os.path.join(runs, name)
        metrics_path = os.path.join(run, 'metrics.json')
        if not os.path.exists(metrics_path):
            continue
        m = json.load(open(metrics_path, encoding='utf-8-sig'))
        control = m.get('control', {})
        metrics = m.get('metrics', {})
        led = control.get('authority', {}).get('states', {}).get('led', {})
        # Up to the lead's end (the feet planted where they stand), or the given end: the standing after it creeps a few centimetres over
        # seconds, which is not a step's slide.
        end = t1
        for line in open(os.path.join(run, 'run.log'), encoding='utf-8', errors='replace'):
            found = re.search(r"standing at ([\d.]+) s \(the clip's lead ends", line)
            if found:
                end = min(t1, float(found.group(1)))
                break
        downs = touchdowns(run, t0, end)
        slide = tool('foot_slide.py', run, t0, end)
        pitch = tool('foot_pitch.py', run, t0, end)
        error = tool('lead_error.py', os.path.join(run, 'run.log'))
        print('%s: %s, fell %s, pelvis %.0f cm; feet down L %d R %d; led %.2f s, world %.1f mean %.1f most (weights); jump %.0f N*m; drops %s' % (
            name, control.get('end_state'), metrics.get('fell'), metrics.get('max_pelvis_drift_cm', 0.0), downs[0], downs[1],
            led.get('seconds', 0.0), led.get('mean', 0.0), led.get('peak', 0.0),
            control.get('pose', {}).get('command_jump_max_nm', 0.0), control.get('clip_lead_drops')))
        print('    slide: ' + slide + ' (to %.2f s)' % end)
        print('    toe:   ' + pitch)
        print('    lead:  ' + error)


main()
