# Audit 10: a small ensemble of scenarios before and after a change. Each scenario runs five times with the arms' damping moved
# by 1 to 2 percent (a change no behaviour is meant to depend on), with the files as they are and with the values given as "before";
# a scenario that passes 2 of 5 before stands on an edge, and one that goes from 5 of 5 to 0 of 5 was made worse.
# python docs/recon/audit10/ensemble.py <name> "<scenario,scenario>" "<before: a=1,b=2>" ["<after: c=3>"]
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
name, scenarios, before = sys.argv[1], sys.argv[2], sys.argv[3]
after = sys.argv[4] if len(sys.argv) > 4 else ''
moves = ['muscles.arms.damping_s=%s' % v for v in ('0.148', '0.149', '0.151', '0.152', '0.153')]
sets = '|'.join(','.join(p for p in (side, move) if p) for side in (before, after) for move in moves)
done = subprocess.run(['powershell', '-ExecutionPolicy', 'Bypass', '-File', os.path.join(ROOT, 'Tools', 'sweep.ps1'), '-Name', name, '-Scenarios', scenarios,
                       '-Sets', sets], capture_output=True, text=True, encoding='utf-8', errors='replace', cwd=ROOT)
passed = {}
for found in re.finditer(r'SCENARIO (PASS|FAIL): (\S+) \[setting (\d+)\]', done.stdout):
    side = 'before' if int(found.group(3)) <= 5 else 'after'
    passed.setdefault(found.group(2), {'before': [], 'after': []})[side].append(found.group(1) == 'PASS')
print((re.findall(r'SWEEP DONE.*', done.stdout) or ['no sweep: ' + done.stdout[-300:]])[0])
for scenario in sorted(passed):
    b, a = passed[scenario]['before'], passed[scenario]['after']
    print('%-34s before %d/%d  after %d/%d' % (scenario, sum(b), len(b), sum(a), len(a)))
