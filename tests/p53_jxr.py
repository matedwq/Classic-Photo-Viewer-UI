"""Independent JPEG XR fixtures. Offline only, requires jxrlib tools and tifffile."""
from pathlib import Path
import subprocess
import sys
import tempfile

import numpy as np
import tifffile
from PIL import Image
from p51_jxr import case


def sixteen(folder, out):
    for fmt, count in ((3, 1), (10, 3), (23, 4)):
        for n in range(24):
            w, h = 64 + 4*(n % 4), 80 + 4*(n % 5)
            a = np.random.default_rng(n).integers(65536, size=(h, w, count), dtype=np.uint16)
            if count == 1:
                tifffile.imwrite(folder/'a.tif', a[:, :, 0], metadata=None)
            else:
                tifffile.imwrite(folder/'a.tif', a, photometric='rgb', metadata=None)
            args = ['JxrEncApp', '-i', 'a.tif', '-o', 'a.jxr', '-c', str(fmt), '-q', '1',
                    '-l', str(n % 3), '-d', '0' if fmt == 3 else '3']
            if n & 1:
                args += ['-f']
            if fmt == 23:
                args += ['-a', '2' if n & 2 else '3']
            subprocess.run(args, cwd=folder, check=True, timeout=30, stdout=subprocess.DEVNULL)
            b = (folder/'a.jxr').read_bytes()
            a = (a >> 8).astype('uint8')
            im = Image.fromarray(a[:, :, 0] if count == 1 else a).convert('RGBA')
            out.write(f'jxr-{fmt}-{n} {w} {h} {len(b)}\n'.encode()+b+im.tobytes('raw', 'BGRA'))


def subsampled(folder, out):
    for sub in (1, 2, 3):
        for overlap in range(3):
            for n in range(18):
                w, h, data, pixels = case(folder, n, 0, overlap, True, sub=sub, tiled=sub == 3)
                out.write(f'jxr-{sub}-{overlap}-{n} {w} {h} {len(data)}\n'.encode() + data + pixels)


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as temp:
        path = Path(temp)
        with (path/'batch').open('wb') as batch:
            sixteen(path, batch)
            subsampled(path, batch)
        result = subprocess.check_output([sys.argv[1], path/'batch'], timeout=120)
        if int(result) != 234:
            raise ValueError(result)
        print('234 JPEG XR display and thumbnail cases PASS')
