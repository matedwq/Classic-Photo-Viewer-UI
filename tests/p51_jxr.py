"""Compare native JPEG XR against offline jxrlib tools on synthetic 24-bit images."""
import pathlib
import struct
import subprocess
import sys
import tempfile


def case(folder, index, bands, overlap, wide, *, sub=None, tiled=False):
    w = (272 if wide else 16) + 4 * (index % 13)
    h = 16 + 4 * (index // 3)
    if sub is not None:
        w, h = 272 + 16*(index % 4), 48 + 16*(index // 3)
    # BMP strides are multiples of four. Alternate between smooth ramps
    # and patterns that span the 16-macroblock entropy reset boundary.
    def sample(x, y, k):
        if wide:
            return (x*y*13 + k*17 + x%6*index + 87*y*y) % 256
        return (x//3*3 + y*7 + k*14 + index) % 256
    rgb = bytes(sample(x, y, x % 3) for y in range(h) for x in range(3*w))
    bmp, encoded, ref = (folder / name for name in ('in.bmp', 'in.jxr', 'out.bmp'))
    bmp.write_bytes(struct.pack('<2sIHHIIiiHHIIIIII', b'BM', 54+len(rgb), 0, 0, 54,
                                40, w, h, 1, 24, 0, len(rgb), 0, 0, 0, 0) + rgb)
    subprocess.run(['JxrEncApp', '-i', bmp, '-o', encoded, '-c', '0', '-d', str(sub or 3),
                    '-q', str((6 if sub else 1) + index % 14), '-l', str(overlap), '-s', str(bands)]
                   + (['-U', '2', '2'] if tiled else []) + (['-f'] if index % 2 else []), check=True, stdout=subprocess.DEVNULL)
    subprocess.run(['JxrDecApp', '-i', encoded, '-o', ref], check=True, stdout=subprocess.DEVNULL)
    raw = ref.read_bytes()
    if raw[:2] != b'BM' or struct.unpack_from('<iiHHI', raw, 18) != (w,h,1,24,0):
        raise ValueError("Unexpected reference BMP layout")
    start = struct.unpack_from('<I', raw, 10)[0]
    pixels = bytearray(b'\xff' * (w*h*4))
    for y in range(h):
        row = raw[start+3*w*y:start+3*w*(y+1)]
        pos = (h-y-1)*w*4
        for c in range(3):
            pixels[pos+c:pos+w*4:4] = row[c::3]
    return w, h, encoded.read_bytes(), pixels


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        folder = pathlib.Path(tmp)
        vectors = folder / 'jxr.bin'
        with vectors.open('wb') as out:
            for n in range(100):
                for group, (bands, overlap) in enumerate(((3,0), (2,0), (0,0), (0,1), (0,2), (0,0), (1,n%3))):
                    w, h, data, bgra = case(folder, n, bands, overlap, group >= 5)
                    out.write(f'jxr-{group}-{n} {w} {h} {len(data)}\n'.encode())
                    out.write(data)
                    out.write(bgra)
        count = int(subprocess.check_output([sys.argv[1], vectors]))
        if count != 700:
            raise ValueError(count)
        print(count, 'JPEG XR exact rasters and native thumbnails PASS')
