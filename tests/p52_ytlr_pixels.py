"""Compare native playback against an offline WebP oracle, one frame at a time.
Use the YTLR cache by default or pass --webp for the 300-animation cache.
"""
import csv
import hashlib
from pathlib import Path
import struct
import subprocess
import sys
from PIL import Image


def compare(probe, path, count):
    with Image.open(path) as image, subprocess.Popen(
        [probe, path, '/dev/stdout'], stdout=subprocess.PIPE
    ) as player:
        try:
            read = player.stdout.read
            w, h, loops, n = struct.unpack('<4I', read(16))
            if (w, h) != image.size or count != n or n != image.n_frames or loops != image.info['loop']:
                raise ValueError('Timeline mismatch')
            for index in range(n):
                frame, delay, completed = struct.unpack('<3I', read(12))
                image.seek(index)
                pixels = image.convert('RGBA').tobytes('raw', 'BGRA')
                if frame != index or delay != image.info['duration'] or completed:
                    raise ValueError(f'Timing mismatch at {index}')
                if read(w * h * 4) != pixels:
                    raise ValueError(f'Pixel mismatch at {index}')
            while read(1 << 20):
                pass
            if player.wait(timeout=60):
                raise ValueError('Native playback failed')
        finally:
            if player.poll() is None:
                player.kill()


if __name__ == '__main__':
    if len(sys.argv) != 3 and not (len(sys.argv) == 4 and sys.argv[3] == '--webp'):
        raise SystemExit('usage: p52_ytlr_pixels.py playback_probe cache [--webp]')
    manifest = 'p52_webp.csv' if len(sys.argv) == 4 else 'p52_ytlr.csv'
    with Path(__file__).with_name(manifest).open() as f:
        for row in csv.DictReader(f):
            count = int(row['frames'])
            if not count:
                continue
            path = Path(sys.argv[2]) / (row['sha256'] + '.webp')
            if hashlib.sha256(path.read_bytes()).hexdigest() != row['sha256']:
                raise ValueError('Cache mismatch')
            compare(sys.argv[1], path, count)
            print(row['url'].split('/')[-1], count, 'PASS', flush=True)
