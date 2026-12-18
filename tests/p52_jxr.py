"""Generate separate/interleaved alpha fixtures with an offline encoder."""
from pathlib import Path
import random
import subprocess
import sys
import tempfile

from PIL import Image


def test(folder, probe):
    batch = folder / 'batch'
    with batch.open('wb') as out:
        for n in range(200):
            width, height = 80 + n % 6 * 4, 64 + n % 5 * 4
            pixels = random.Random(n).randbytes(4 * width * height)
            img = Image.frombytes('RGBA', (width, height), pixels)
            img.save(folder / 'input.tif', compression='raw')
            opts = ['-U', '2', '2', '-l', '0'] if n & 1 else ['-l', '1']
            if n & 2:
                opts += ['-f']
            subprocess.run(['JxrEncApp', '-i', 'input.tif', '-o', 'output.jxr',
                            '-c', '22', '-a', '3' if n & 4 else '2', '-d', '3', '-q', '1',
                            *opts], cwd=folder, check=True, timeout=20, stdout=subprocess.DEVNULL)
            data = (folder / 'output.jxr').read_bytes()
            out.write(f'jxr-alpha-{n} {width} {height} {len(data)}\n'.encode())
            out.write(data)
            out.write(img.tobytes('raw', 'BGRA'))
    subprocess.run([probe, batch], check=True, timeout=120)


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as directory:
        test(Path(directory), Path(sys.argv[1]).resolve())
