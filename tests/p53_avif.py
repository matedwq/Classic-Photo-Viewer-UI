"""Compare a timeline beyond the 0.1.2 decoded limit and AV1 frame ID streams."""
from pathlib import Path
import subprocess
import sys
import tempfile

from p51_color_animation import test


def long_track(folder, probe):
    encoded, raster = folder / 'long.avif', folder / 'frames.bgra'
    w, h, count = 768, 480, 72
    source = b''.join(bytes([(k * 23) % 240]) * (w * h) for k in range(count))
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'gray',
                    '-s', f'{w}x{h}', '-r', '25', '-color_range', 'pc', '-i', '-',
                    '-c:v', 'libaom-av1', '-threads', '2', '-cpu-used', '8', '-g', '12',
                    '-crf', '0', '-color_range', 'pc', encoded], input=source, check=True, timeout=120)
    delays = list(map(int, subprocess.check_output([probe, encoded, raster], timeout=120).split()))
    if delays != [40] * count:
        raise ValueError('AVIS timeline mismatch')
    raw = subprocess.check_output(['ffmpeg', '-v', 'error', '-i', encoded, '-map', '0:v:1',
                                   '-pix_fmt', 'gray', '-f', 'rawvideo', '-'], timeout=60)
    with raster.open('rb') as f:
        for k in range(count):
            pixels = f.read(w*h*4)
            if pixels[3::4] != b'\xff' * (w*h) or any(
                    pixels[c::4] != raw[k*w*h:(k+1)*w*h] for c in range(3)):
                raise ValueError(f'AVIS frame mismatch at {k}')
        if f.read(1):
            raise ValueError('AVIS excess pixels')
    print('72 streaming AVIS frames and delays PASS', flush=True)


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        probe = Path(sys.argv[1]).resolve()
        long_track(Path(tmp), probe)
        for i in range(3):
            test(i, Path(tmp), probe, size=(128, 128), options=('-error-resilience', '1'))
        print('AV1 error resilience and frame IDs PASS')
