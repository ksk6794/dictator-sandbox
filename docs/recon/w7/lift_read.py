# How often the carry holds the whole body in the air in a sweep's runs (read from each run.log, four samples a second): both feet
# carrying 0 N while the world's net pull upward is over the body's weight; with each set's stand outcome.
#   python -I docs\recon\w7\lift_read.py <sweep name>
import glob, json, os, re, statistics, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
G = re.compile(r'getting up at ([0-9.]+) s: clip ([0-9.]+) s.*floor on feet ([0-9.]+) and ([0-9.]+) N')
L = re.compile(r'led at ([0-9.]+) s: the world gives ([0-9.]+) N in all, net \(([-0-9.]+), ([-0-9.]+), ([-0-9.]+)\) of a weight of ([0-9.]+) N')
for folder in sorted(glob.glob(os.path.join(REPO, 'Saved', 'Sweeps', sys.argv[1], 'runs', '*'))):
    runs = lifted = samples = lifts = stand = first = attempts = 0
    for log in glob.glob(os.path.join(folder, '*', 'run.log')):
        feet, any_lift = {}, False
        for line in open(log, encoding='utf-8', errors='ignore'):
            m = G.search(line)
            if m:
                feet[m.group(1)] = (float(m.group(3)), float(m.group(4)))
            m = L.search(line)
            if m:
                samples += 1
                f = feet.get(m.group(1))
                if f and f[0] == 0 and f[1] == 0 and float(m.group(5)) > float(m.group(6)):
                    lifts += 1
                    any_lift = True
        runs += 1
        lifted += any_lift
        metrics = json.load(open(os.path.join(os.path.dirname(log), 'metrics.json'), encoding='utf-8-sig'))
        get_up = metrics['control'].get('get_up') or {}
        standing = metrics['control'].get('end_state') == 'standing'
        stand += standing
        attempts += get_up.get('attempts') or 0
        first += standing and get_up.get('attempts') == 1
    print('%s: %d runs, %d with a lift (%d of %d samples); %d stand, %d at the first attempt, %d attempts' % (
        os.path.basename(folder), runs, lifted, lifts, samples, stand, first, attempts))
