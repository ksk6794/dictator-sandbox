"""How far two pictures of the same size differ, pixel by pixel.

    python Tools/python/picture_diff.py <a.png> <b.png> [<a2.png> <b2.png> ...]

Prints one JSON line a pair: the share of pixels that differ at all, the share that differ by more than 2 of 255 in a channel, the
largest difference and the mean one. Exit code 0 read, 2 a picture is missing or the sizes differ.
"""
import json
import sys

import numpy as np
from PIL import Image


def main():
    paths = sys.argv[1:]
    if not paths or len(paths) % 2:
        print(json.dumps({'ok': False, 'error': 'give pairs of pictures'}))
        sys.exit(2)
    failed = False
    for first, second in zip(paths[0::2], paths[1::2]):
        try:
            a = np.asarray(Image.open(first).convert('RGB'), dtype=np.int16)
            b = np.asarray(Image.open(second).convert('RGB'), dtype=np.int16)
        except OSError as error:
            print(json.dumps({'ok': False, 'a': first, 'b': second, 'error': str(error)}))
            failed = True
            continue
        if a.shape != b.shape:
            print(json.dumps({'ok': False, 'a': first, 'b': second, 'error': 'the sizes differ'}))
            failed = True
            continue
        off = np.abs(a - b).max(2)
        print(json.dumps({'ok': True, 'a': first, 'b': second, 'pixels': int(off.size), 'differ_share': round(float((off > 0).mean()), 6),
                          'differ_over_2_share': round(float((off > 2).mean()), 6), 'largest': int(off.max()), 'mean': round(float(off.mean()), 4)}))
    sys.exit(2 if failed else 0)


if __name__ == '__main__':
    main()
