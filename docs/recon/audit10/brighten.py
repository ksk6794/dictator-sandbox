# Audit 10: a film's sheet with its dark tones lifted (the uniform is dark green before a black wall): sheet_g.png beside
# each sheet.png of the tags that begin with the given prefix. python docs/recon/audit10/brighten.py a10b_
import glob, os, sys
import numpy as np
from PIL import Image
root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
count = 0
for sheet in glob.glob(os.path.join(root, 'Saved', 'Films', sys.argv[1] + '*', 'sheet.png')):
    a = np.asarray(Image.open(sheet).convert('RGB')).astype(np.float32) / 255.0
    Image.fromarray((np.power(a, 0.5) * 255).astype(np.uint8)).save(os.path.join(os.path.dirname(sheet), 'sheet_g.png'))
    count += 1
print(count, 'sheets brightened')
