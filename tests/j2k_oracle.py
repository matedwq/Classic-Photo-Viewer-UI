"""Independent test-only OpenJPEG oracle via Pillow. No production dependency."""
from PIL import Image
import random
from pathlib import Path
import subprocess
import sys
import tempfile


def check(reader, folder, i, suffix):
    size = (67 + i * 17 % 251, 69 + i * 13 % 157)
    mode = 'RGB' if i % 3 else 'L'
    rnd = random.Random(i)
    src = Image.frombytes(mode, size, rnd.randbytes(size[0]*size[1]*len(mode)))
    lossy = bool(i % 2)
    filename = folder / ('image.' + suffix)
    side = [16, 32, 64][i//3 % 3]
    src.save(filename, irreversible=lossy, mct=int(mode == 'RGB' and i % 5 != 0),
             no_jp2=suffix=='j2k', num_resolutions=2+i%5, codeblock_size=(side, side),
             tile_size=(128, 128) if i%4 < 2 else size,
             progression='RLCP' if i%7 < 3 else 'LRCP',
             quality_layers=[8, 4, 1] if i%5 < 3 else [1])
    with Image.open(filename) as reference:
        expected = reference.convert('RGBA').tobytes('raw', 'BGRA')
    got = subprocess.check_output([reader, filename])
    assert len(got) == len(expected), (i, suffix)
    if got != expected:
        delta = max(abs(v-w) for v,w in zip(got,expected))
        assert lossy and delta <= 1, (i, suffix, delta)


with tempfile.TemporaryDirectory() as tmp:
    for extension in ('jp2', 'j2k'):
        for number in range(100):
            check(sys.argv[1], Path(tmp), number, extension)
        print(extension, '100 passed')
