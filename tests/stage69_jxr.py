"""Offline CMYK16 and CMYKA16 display reference with one final colour rounding."""
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
import imagecodecs


def qualify(directory, probe):
    rng = np.random.default_rng(69)
    batch = directory / 'batch'
    with batch.open('wb') as output:
        for n in range(48):
            w, h, components = 64 + n % 5, 47 + n % 7, 4 + n % 2
            source = rng.integers(0, 65536, size=(h, w, components), dtype=np.uint16)
            source[0, 0] = 65535
            source[0, 1] = 0
            data = imagecodecs.jpegxr_encode(source, level=1., photometric='cmyk', hasalpha=components == 5)
            assert np.array_equal(imagecodecs.jpegxr_decode(data), source)
            ink = source.astype(np.float64) / 65535
            expected = np.empty((h, w, 4), dtype=np.uint8)
            expected[:, :, :3] = np.rint(255 * (1 - ink[:, :, 2::-1]) * (1 - ink[:, :, 3:4]))
            expected[:, :, 3] = 255 if components == 4 else source[:, :, 4] >> 8
            output.write(f'jxr-ink16-{n} {w} {h} {len(data)}\n'.encode() + data + expected.tobytes())
    subprocess.run([probe, batch], check=True)


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as work:
        qualify(Path(work), sys.argv[1])
