"""Compare 100 native AVIS loops with an offline AV1 and rational color oracle."""
from pathlib import Path
import subprocess
import sys
import tempfile

from avif_direct_qualification import color_reference


def test(index, folder, probe, *, size=None, options=()):
    width, height = 32 + 2 * (index % 12), 30 + 2 * (index % 9)
    if size:
        width, height = size
    rate, frames = (6, 10, 24, 30, 60)[index % 5], 4 + index % 5
    src = bytearray()
    for t in range(frames):
        for channel in range(3):
            step = 2 if channel else 1
            for y in range(height // step):
                for x in range(width // step):
                    src.append(16 + (3*x + 7*y + 5*t + 43*channel + index) % 220)
    encoded, raster = folder / 'color.avif', folder / 'color.bgra'
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'yuv420p',
                    '-s', f'{width}x{height}', '-r', str(rate), '-i', '-', '-c:v', 'libaom-av1',
                    '-colorspace', 'bt709', '-color_range', 'tv', '-threads', '1', '-cpu-used', '8',
                    *options, '-g', '12', '-crf', str(index % 25), encoded], input=src, check=True, timeout=60)
    delays = list(map(int, subprocess.check_output([probe, encoded, raster], timeout=60).split()))
    if len(delays) != frames or min(delays) <= 0 or sum(delays) != (frames * 1000 + rate // 2) // rate:
        raise ValueError(f'Incorrect timing at sample {index}')
    # Read the sequence, skipping the primary poster. Retain the original
    # YUV planes for the independent rational conversion used by the CI suite.
    raw = subprocess.check_output(['ffmpeg', '-v', 'error', '-i', encoded, '-map', '0:v:1',
                                   '-pix_fmt', 'yuv420p', '-f', 'rawvideo', '-'], timeout=60)
    pixels = raster.read_bytes()
    n = width * height
    if len(raw) != n * 3 // 2 * frames or len(pixels) != n * 4 * frames:
        raise ValueError(f'Frame extent at sample {index}')
    for i in range(frames):
        block = raw[n*3//2*i:n*3//2*(i+1)]
        yuv = (block[:n], block[n:n+n//4], block[n+n//4:])
        ref = color_reference(dict(width=width, height=height, depth=8, sx=1, sy=1,
                                   mono=False, location=0, planes=yuv), (2, 2, 1, 0))
        if ref != pixels[i*n*4:(i+1)*n*4]:
            raise ValueError(f'BGRA mismatch at sample {index}, frame {i}')


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        for number in range(100):
            test(number, Path(tmp), Path(sys.argv[1]).resolve())
    print('100 predictive YUV420 AVIS sequences, BGRA and timing PASS')
