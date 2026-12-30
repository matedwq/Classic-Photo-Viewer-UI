"""Offline synthetic DNG targets. Compare the native viewer with independent linear patches."""
from pathlib import Path
import subprocess
import sys
import tempfile

import numpy as np
import tifffile


def rational(a):
    return tuple(k for x in np.asarray(a).flatten() for k in (int(round(1000000*x)), 1000000))


def qualify(folder, probe):
    # The forward calibration maps reference RGB to Bradford-adapted PCS.
    # The intentionally different inverse calibration must not be applied
    # a second time. Vary gain, CFA phase, storage order and matrix count.
    forward = [[.436075, .385065, .143060],
               [.222505, .716879, .060616],
               [.013932, .097105, .713863]]
    patches = np.random.default_rng(69).uniform(.01, .95, (4, 6, 3))
    patches[0, :, :] = np.geomspace(.004, .94, 6)[:, None]
    rgb = np.repeat(np.repeat(patches, 32, 0), 32, 1)
    h, w, _ = rgb.shape
    expected = np.rint(255 * (1.055 * rgb**(1/2.4) - .055))
    interior = np.zeros((h, w), dtype=bool)
    for y in range(0, h, 32):
        for x in range(0, w, 32):
            interior[y+2:y+30, x+2:x+30] = True
    errors = []
    for n in range(16):
        neutral = np.array([.4 + .05*(n % 4), 1., .65 + .05*(n // 4)])
        pattern = np.array([[0, 1], [1, 2]], dtype=np.uint8)
        phase = np.roll(pattern, (n & 1, (n >> 1) & 1), axis=(0, 1))
        sites = np.tile(phase, (h//2, w//2))
        plane = np.take_along_axis(rgb * neutral, sites[:, :, None], axis=2)[:, :, 0]
        data = np.rint(plane * 65535).astype(np.uint16)
        tags = [(50706, 'B', 4, (1, 4, 0, 0), False),
                (50707, 'B', 4, (1, 2, 0, 0), False),
                (50708, 's', 0, 'CPV colour chart', False),
                (33421, 'H', 2, (2, 2), False),
                (33422, 'B', 4, phase.tobytes(), False),
                (50717, 'I', 1, 65535, False),
                (50721, '2i', 9, rational(np.eye(3)), False),
                (50727, '2I', 3, rational(neutral), False),
                (50728, '2I', 3, rational(neutral), False),
                (50778, 'H', 1, 17, False),
                (50964, '2i', 9, rational(forward), False)]
        if n & 4:
            tags += [(50722, '2i', 9, rational(np.eye(3)), False),
                     (50779, 'H', 1, 21, False),
                     (50965, '2i', 9, rational(forward), False)]
        path = folder / 'chart.dng'
        target = folder / 'raster'
        tifffile.imwrite(path, data, photometric=32803, metadata=None,
                         extratags=tags, byteorder='>' if n & 8 else '<')
        result = subprocess.check_output([probe, target], text=True, input=str(path)+'\n')
        assert result.strip().endswith(' PASS') and ' FAIL ' not in result, result
        pixels = np.fromfile(target, dtype=np.uint8).reshape(h, w, 4)
        assert np.all(pixels[:, :, 3] == 255)
        errors.append(np.abs(pixels[:, :, 2::-1][interior] - expected[interior]))
    e = np.stack(errors)
    print('16 DNGs, 384 patches, interior RGB codes', e.size, 'max', e.max(), 'mean', e.mean())
    assert e.max() <= 1


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as work:
        qualify(Path(work), sys.argv[1])
