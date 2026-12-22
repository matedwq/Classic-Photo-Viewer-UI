"""Build small analytic input files and compare BGRA and 256 px thumbnail pixels.

Run with the path to tests/p61_layers_probe.cpp linked to the native core.
No image library, network access or camera data is required.
"""
import bz2
from collections import Counter
import gzip
from pathlib import Path
from struct import pack, pack_into
import subprocess
import sys
from tempfile import TemporaryDirectory


def czi(w, h, pixels, split):
    def segment(name, data):
        length = (len(data) + 31) // 32 * 32
        return pack('<16sQQ', name, length, len(data)) + data.ljust(length, b'\0')

    # RFC 8878, a one-block frame with literal bytes.
    plane = pixels + pixels if split else pixels
    frame = b'\x28\xb5\x2f\xfd\xa0' + pack('<I', len(plane))
    frame += (len(plane) * 8 + 1).to_bytes(3, 'little') + plane
    if split:
        frame = b'\3\1\1' + frame
    desc = bytearray(256)
    pack_into('<Q2sI', desc, 8, len(frame), b'DV', int(split))
    pack_into('<I', desc, 34, 6 if split else 5)
    pack_into('<I', desc, 44, 2)
    for i, (name, size) in enumerate([(b'X', w), (b'Y', h)]):
        pack_into('<4sIIfI', desc, 48 + i * 20, name, 0, size, 0, size)
    return segment(b'ZISRAWFILE', bytes(128)) + segment(b'ZISRAWSUBBLOCK', desc + frame)


def fits(w, h, pixels):
    def unit(*cards):
        return b''.join(x.encode().ljust(80) for x in (*cards, 'END')).ljust(2880)

    data = gzip.compress(bytes(v >> 1 for v in pixels) + pixels, mtime=0)
    return (unit('SIMPLE  = T', 'BITPIX  = 8', 'NAXIS   = 0') +
            unit("XTENSION= 'BINTABLE'", "BITPIX  = 8", "NAXIS   = 2", "NAXIS1  = 8", "NAXIS2  = 1",
                 f"PCOUNT  = {len(data)}", "GCOUNT  = 1", "TTYPE1  = 'COMPRESSED_DATA'", "TFORM1  = '1PB'",
                 "ZIMAGE  = T", "ZBITPIX = 16", "ZNAXIS  = 2", f"ZNAXIS1 = {w}", f"ZNAXIS2 = {h}",
                 f"ZTILE1  = {w}", f"ZTILE2  = {h}", "ZCMPTYPE= 'GZIP_2'") +
            pack('>II', len(data), 0) + data)


def palette(w, h, pixels):
    def tag(key, value):
        return pack('<HHI', 40, key, len(value)) + value

    header = bytes(128) + b'DICM' + tag(4, b'PALETTE COLOR ')
    for key, v in [(2, 1), (16, h), (17, w), (256, 8), (257, 8), (258, 7), (259, 0)]:
        header += tag(key, pack('<H', v))
    for c in range(3):
        header += tag(0x1101 + c, pack('<HHH', 256, 0, 16))
    for c in range(3):
        header += tag(0x1201 + c, b''.join(pack('<H', 257 * (i if c == 0 else 0)) for i in range(256)))
    return header + pack('<HHI', 0x7fe0, 16, len(pixels)) + pixels


def cases(seed):
    w, h = 8 + seed % 11 * 2, 2 + seed // 11
    n = w * h
    pixels = bytes((i * 43 + seed) % 256 for i in range(n - 2)) + b'\0\xff'
    bw = bytes(255 * ((i * 31 + seed + i // w) & 1) for i in range(n))
    flip = b''.join(bw[i:i+w] for i in range(n-w, -1, -w))
    gray = lambda v: b''.join(bytes([k, k, k, 255]) for k in v)
    yield 'czi', czi(w, h, pixels, seed % 2), gray(pixels)
    yield 'dcm', palette(w, h, pixels), b''.join(bytes([0, 0, v, 255]) for v in pixels)
    yield 'fits', fits(w, h, flip), gray(bw)
    mode = 'hex' if seed % 2 else 'bz2'
    nrrd = f'NRRD0005\ntype: uint8\ndimension: 2\nsizes: {w} {h}\nencoding: {mode}\n\n'.encode()
    yield 'nrrd', nrrd + (pixels.hex().encode() if seed % 2 else bz2.compress(pixels)), gray(pixels)
    mrc = bytearray(1024)
    pack_into('<4I', mrc, 0, w, h, 1, 101)
    mrc[208:212] = b'MAP '
    yield 'mrc', mrc + bytes((a & 15) | (b & 240) for a, b in zip(flip[::2], flip[1::2])), gray(bw)
    nii = bytearray(352)
    pack_into('<I', nii, 0, 348)
    pack_into('<4H', nii, 40, 3, w, h, 1)
    pack_into('<HH', nii, 70, 1, 1)
    pack_into('<f', nii, 108, 352)
    nii[344:348] = b'n+1\0'
    yield 'nii', nii + sum((v & 1) << i for i, v in enumerate(flip)).to_bytes((n+7)//8, 'little'), gray(bw)
    yield 'xv', f'P7 332\n#END_OF_COMMENTS\n{w} {h} 255\n'.encode() + bw, gray(bw)
    yield 'cut', pack('<HHH', w, h, 0) + b''.join(
        pack('<HB', w+2, w) + pixels[i:i+w] + b'\0' for i in range(0, n, w)), gray(pixels)
    yield 'pat', pack('>5I', 26, 1, w, h, 1) + b'GPATx\0' + pixels, gray(pixels)
    yield 'gbr', pack('>5I', 30, 2, w, h, 1) + b'GIMP\0\0\0\1x\0' + pixels, gray(bytes(255-k for k in pixels))
    viff = bytearray(1024)
    viff[:3] = b'\xab\1\1'
    pack_into('>12I', viff, 520, w, h, 0, 0, 0, 0, 0, 1, 0, 1, 1, 1)
    yield 'viff', viff + pixels, gray(pixels)
    wpg = pack('<4sI4B4x', b'\xffWPC', 16, 1, 22, 2, 0)
    record = pack('<HHBB', w, h, 8, 0) + b''.join(bytes([k])*3 for k in pixels)
    yield 'wpg', wpg + b'\0\16\0\xff' + pack('<H', len(record)) + record, gray(pixels)


def fingerprint(data):
    result = 0
    for v in data:
        result = (131 * result + v) % (1 << 64)
    return str(result)


def main(probe):
    counts = Counter()
    with TemporaryDirectory() as directory:
        root = Path(directory)
        expected = {}
        for i in range(100):
            for fmt, content, bgra in cases(i):
                name = f'{i}.{fmt}'
                (root / name).write_bytes(content)
                expected[name] = fingerprint(bgra)
        log = subprocess.check_output([str(Path(probe).resolve())], cwd=root, text=True,
                                      input=''.join(name + '\n' for name in expected))
        for row in log.splitlines():
            fields = row.replace('XV 332', 'XV').split()
            name = fields[0]
            if fields[-1] != 'PASS' or fields[3] != expected[name] or fields[8] != expected[name]:
                raise ValueError(row)
            counts[name.split('.')[1]] += 1
            del expected[name]
        if expected:
            raise ValueError('Incomplete probe output')
    print(counts)


if __name__ == '__main__':
    main(sys.argv[1])
