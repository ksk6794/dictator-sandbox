"""The strands file of USandboxGroomStrands (Source/SandboxEditor/Public/SandboxGroomStrands.h), read and written with numpy.

  "SGS1", int32 strands, int32 points, int32 donor[strands], int32 points_of[strands], float position[points][3] (cm),
  float width[points] (cm; below 0 keeps the donor's).
  "SGS2": the same, then float tone[points] (0 to 1, the point's colour as a grey; below 0 keeps the donor's colour).
"""

import struct

import numpy as np

MAGIC = b"SGS1"
MAGIC_TONE = b"SGS2"


class Strands:
    def __init__(self, donor, counts, positions, widths, tones=None):
        self.tones = None if tones is None else np.asarray(tones, dtype=np.float32)
        self.donor = np.asarray(donor, dtype=np.int32)
        self.counts = np.asarray(counts, dtype=np.int32)
        self.positions = np.asarray(positions, dtype=np.float32).reshape(-1, 3)
        self.widths = np.asarray(widths, dtype=np.float32)
        self.offsets = np.concatenate([[0], np.cumsum(self.counts)[:-1]]).astype(np.int64)

    def strand(self, index):
        start = self.offsets[index]
        return self.positions[start:start + self.counts[index]]

    def roots(self):
        return self.positions[self.offsets]

    def tips(self):
        return self.positions[self.offsets + self.counts - 1]

    def lengths(self):
        segments = np.linalg.norm(np.diff(self.positions, axis=0), axis=1)
        within = np.ones(len(self.positions) - 1, dtype=bool)
        within[(self.offsets + self.counts - 1)[:-1]] = False
        cumulative = np.concatenate([[0.0], np.cumsum(np.where(within, segments, 0.0))])
        return cumulative[self.offsets + self.counts - 1] - cumulative[self.offsets]


def read(path):
    with open(path, "rb") as handle:
        data = handle.read()
    if data[:4] not in (MAGIC, MAGIC_TONE):
        raise ValueError(f"{path} is not a strands file")
    strands, points = struct.unpack_from("<ii", data, 4)
    at = 12
    donor = np.frombuffer(data, dtype="<i4", count=strands, offset=at)
    at += 4 * strands
    counts = np.frombuffer(data, dtype="<i4", count=strands, offset=at)
    at += 4 * strands
    positions = np.frombuffer(data, dtype="<f4", count=3 * points, offset=at)
    at += 12 * points
    widths = np.frombuffer(data, dtype="<f4", count=points, offset=at)
    tones = np.frombuffer(data, dtype="<f4", count=points, offset=at + 4 * points) if data[:4] == MAGIC_TONE else None
    return Strands(donor, counts, positions, widths, tones)


def write(path, strands):
    counts = strands.counts.astype("<i4")
    if int(counts.sum()) != len(strands.positions) or len(strands.widths) != len(strands.positions):
        raise ValueError("the strands' points do not add up")
    with open(path, "wb") as handle:
        handle.write(MAGIC if strands.tones is None else MAGIC_TONE)
        handle.write(struct.pack("<ii", len(counts), len(strands.positions)))
        handle.write(strands.donor.astype("<i4").tobytes())
        handle.write(counts.tobytes())
        handle.write(strands.positions.astype("<f4").tobytes())
        handle.write(strands.widths.astype("<f4").tobytes())
        if strands.tones is not None:
            if len(strands.tones) != len(strands.positions):
                raise ValueError("a tone for every point")
            handle.write(strands.tones.astype("<f4").tobytes())
