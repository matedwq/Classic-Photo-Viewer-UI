"""Offline JPEG XR CMYKA qualification using the native p51_raster_probe."""
from pathlib import Path
import subprocess
import sys
import tempfile

import numpy as np
import tifffile


def test(folder, probe):
    rng = np.random.default_rng(57)
    batch = folder / 'batch'
    with batch.open('wb') as out:
        for n in range(100):
            w, h = 64 + n % 5, 47 + n % 7
            ink = rng.integers(0, 256, (h, w, 5), dtype='uint8')
            if n % 5 == 0:
                ink[:] = ink[0, 0]  # Constant blocks exercise the DC shortcut.
            tifffile.imwrite(folder / 'ink.tif', ink, photometric='separated', metadata=None)
            args = ['JxrEncApp', '-i', 'ink.tif', '-o', 'ink.jxr', '-c', '32',
                    '-q', '1', '-l', str(n % 3), '-a', str(2 + n % 2)]
            if n & 2:
                args.append('-f')
            subprocess.run(args, cwd=folder, check=True, stdout=subprocess.DEVNULL, timeout=30)
            data = (folder / 'ink.jxr').read_bytes()
            channels = ink.astype('int32')
            want = ink[:, :, :4].copy()
            want[:, :, :3] = ((255 - channels[:, :, 2::-1]) *
                              (255 - channels[:, :, 3, None]) + 127) // 255
            want[:, :, 3] = ink[:, :, 4]
            out.write(f'jxr-cmyka-{n} {w} {h} {len(data)}\n'.encode())
            out.write(data)
            out.write(want.tobytes())
    subprocess.run([probe, batch], check=True, timeout=90)


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as temp:
        test(Path(temp), sys.argv[1])
