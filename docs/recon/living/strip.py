# A strip of chosen frames of a film, cropped close to the body, for looking at before a film is shown:
#   python docs/recon/living/strip.py <out.png> <cols> <crop w:h:x:y of 1280x720> <tag> <from_s> <to_s> <every_s>
import glob, os, subprocess, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
FILMS = os.path.join(REPO, 'Saved', 'Films')
out, cols, crop, tag = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
start, end, every = float(sys.argv[5]), float(sys.argv[6]), float(sys.argv[7])
shots = sorted(glob.glob(os.path.join(FILMS, tag, 'shot_*.png')), key=lambda p: float(os.path.basename(p)[5:-4]))
files = []
t = start
while t <= end + 1e-6:
    best = min(shots, key=lambda p: abs(float(os.path.basename(p)[5:-4]) - t))
    if best not in files:
        files.append(best)
    t += every
rows = (len(files) + cols - 1) // cols
listing = out + '.txt'
with open(listing, 'w', encoding='utf-8') as f:
    for path in files:
        f.write("file '{}'\nduration 1\n".format(path.replace('\\', '/')))
subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'concat', '-safe', '0', '-i', listing, '-vf',
                'crop={},tile={}x{}'.format(crop, cols, rows), '-frames:v', '1', out], check=True)
print('written', out, len(files), 'frames:', ' '.join(os.path.basename(p)[5:-4] for p in files))
