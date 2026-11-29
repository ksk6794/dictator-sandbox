# Makes a small sheet of chosen frames of the audit films for looking at: python -I contact.py <out.png> <cols> tag:time ...
import glob, os, subprocess, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
# What these scripts write goes under Saved, which is not in git (docs/recon keeps the scripts only).
HERE = os.path.join(REPO, 'Saved', 'Recon', 'living')
os.makedirs(HERE, exist_ok=True)

FILMS = os.path.join(REPO, 'Saved', 'Films')
out, cols, picks = sys.argv[1], int(sys.argv[2]), sys.argv[3:]
files = []
for pick in picks:
    tag, t = pick.rsplit(':', 1)
    shots = glob.glob(os.path.join(FILMS, tag, 'shot_*.png'))
    if t == 'end':
        best = max(shots, key=lambda p: float(os.path.basename(p)[5:-4]))
    else:
        best = min(shots, key=lambda p: abs(float(os.path.basename(p)[5:-4]) - float(t)))
    files.append(best)
    print(pick, '->', os.path.basename(best))
rows = (len(files) + cols - 1) // cols
listing = out + '.txt'
with open(listing, 'w', encoding='utf-8') as f:
    for path in files:
        f.write("file '{}'\nduration 1\n".format(path.replace('\\', '/')))
subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'concat', '-safe', '0', '-i', listing, '-vf', 'crop=iw*0.7:ih:iw*0.15:0,scale=480:-1,tile={}x{}'.format(cols, rows), '-frames:v', '1', out], check=True)
print('written', out)
