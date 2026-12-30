"""Offline comparison. Pass the path to a freshly built p61_layers_probe.

Install NumPy and an imagecodecs build with HTJ2K in the test environment only.
Generate deterministic HT cleanup streams in independent tools. Test the real
thumbnail stream interface, then compare the full viewer pixels.
"""
from collections import Counter
from pathlib import Path
import subprocess
import sys
import tempfile

import imagecodecs
import numpy as np


def box(tag, payload):
    return (8 + len(payload)).to_bytes(4, 'big') + tag + payload


def jph(stream, w, h, channels, depth):
    header = h.to_bytes(4, 'big') + w.to_bytes(4, 'big')
    header += bytes([0, channels, depth - 1, 7, 0, 0])
    color = bytes([1, 0, 0, 0, 0, 0, 16 if channels == 3 else 17])
    return (box(b'jP  ', bytes([13, 10, 135, 10])) +
            box(b'ftyp', b'jph ' + bytes(4) + b'jph ') +
            box(b'jp2h', box(b'ihdr', header) + box(b'colr', color)) +
            box(b'jp2c', stream))


def run(folder):
    rng = np.random.default_rng(5465)
    counts = Counter()
    dest = folder / 'display.bgra'
    for n in range(240):
        h, w = map(int, rng.integers(33, 272, 2))
        depth = (8, 12, 16)[n % 3]
        channels = (1, 3)[n // 3 % 2]
        lossless = n % 5 != 0
        samples = rng.integers(0, 2**depth, (h, w, channels),
                               dtype='u1' if depth == 8 else 'u2')
        if n // 6 % 2:
            samples[:h // 2, :] = 1 << (depth-1)
        if channels == 1:
            samples = samples[:, :, 0]
        stream = imagecodecs.htj2k_encode(
            samples, reversible=lossless, resolutions=n % 6 + 1,
            bitspersample=depth, prog_order=['LRCP', 'RLCP', 'RPCL'][n // 5 % 3])
        reference = imagecodecs.htj2k_decode(stream).astype('int32')
        reference = (reference*255 + 2**(depth-1)-1) // (2**depth-1)
        for suffix in ('jhc', 'jph'):
            src = folder / ('input.' + suffix)
            src.write_bytes(stream if suffix == 'jhc' else jph(stream, w, h, channels, depth))
            probe = subprocess.check_output([sys.argv[1], dest], input=str(src) + '\n', text=True)
            assert probe.rstrip().endswith(' PASS') and ' FAIL ' not in probe, (n, probe)
            pixels = np.fromfile(dest, np.uint8).reshape(h, w, 4)
            assert np.all(pixels[:, :, 3] == 255)
            out = pixels[:, :, 2::-1] if channels == 3 else pixels[:, :, 0]
            diff = np.abs(out - reference)
            counts[suffix, 'lossless' if lossless else 'lossy'] += 1
            if lossless:
                assert diff.max() == 0, (n, suffix, diff.max())
            else:
                counts[suffix, 'lossy samples with delta > 1'] += int((diff > 1).sum())
                counts[suffix, 'lossy samples'] += diff.size
                # Record the endpoints independently. A clipped white
                # and a wrapped reference zero are not a rounding error.
                white = (samples == (1 << depth) - 1)
                near_white = (samples == (1 << depth) - 2)
                saturated = (white | near_white) & (out == 255) & (reference == 0)
                counts[suffix, 'maximum returned as zero by reference'] += int((saturated & white).sum())
                counts[suffix, 'one below maximum returned as zero'] += int((saturated & near_white).sum())
                counts[suffix, 'one-code differences'] += int((diff == 1).sum())
                assert np.all((diff <= 1) | saturated), (n, suffix, diff.max())
    print(counts)


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as directory:
        run(Path(directory))
