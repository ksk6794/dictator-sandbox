# Audit 10: stills of both halves of a film pair at chosen times, in two rows (before over after), brightened, for a quick look.
# python docs/recon/audit10/stills.py <pair tag> <out.png> <t1,t2,...> [crop left share] [crop right share]
import glob
import os
import sys

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
tag, out, times = sys.argv[1], sys.argv[2], [float(t) for t in sys.argv[3].split(',')]
left = float(sys.argv[4]) if len(sys.argv) > 4 else 0.25
right = float(sys.argv[5]) if len(sys.argv) > 5 else 0.75
rows = []
for side in 'ab':
    folder = os.path.join(ROOT, 'Saved', 'Films', '%s_%s' % (tag, side))
    have = sorted(float(os.path.basename(p)[5:-4]) for p in glob.glob(os.path.join(folder, 'shot_*.png')))
    tiles = []
    for t in times:
        near = min(have, key=lambda h: abs(h - t))
        image = Image.open(os.path.join(folder, 'shot_%.3f.png' % near)).convert('RGB')
        w, h = image.size
        image = image.crop((int(w * left), 0, int(w * right), h)).point(lambda v: int(255 * (v / 255.0) ** 0.5))
        image.thumbnail((330, 440))
        tiles.append(image)
    rows.append(tiles)
width = sum(t.size[0] for t in rows[0])
height = rows[0][0].size[1]
sheet = Image.new('RGB', (width, 2 * height))
for r, tiles in enumerate(rows):
    x = 0
    for tile in tiles:
        sheet.paste(tile, (x, r * height))
        x += tile.size[0]
sheet.save(out)
print(out, sheet.size)
