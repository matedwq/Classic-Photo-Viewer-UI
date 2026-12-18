"""Generate small in-memory fixtures. Only the AV1 encoder requires FFmpeg."""
import pathlib
import struct
import subprocess
import sys
import tempfile
import zlib
from collections import Counter
from struct import pack


def png_chunk(name, payload):
    return pack('>I', len(payload)) + name + payload + pack('>I', zlib.crc32(name + payload))


def generate(i, av1):
    w, h = 16 + i % 27, 16 + i % 21
    n = w * h
    gray = bytes((j * 73 + i * 11) % 256 for j in range(n))
    mono = bytes(255 if v >= 128 else 0 for v in gray)
    rgba = bytes((j * 17 + i * 29 + j // 11) % 256 for j in range(4 * n))
    rgb = b''.join(rgba[j:j+3] for j in range(0, len(rgba), 4))
    opaque = b''.join(rgb[j:j+3] + b'\xff' for j in range(0, len(rgb), 3))
    def grayscale(data):
        return b''.join(bytes([v, v, v, 255]) for v in data)
    def rows(b, pitch):
        return [b[j:j+pitch] for j in range(0, len(b), pitch)]
    def padded(b, multiple):
        return b + bytes(-len(b) % multiple)
    dims = f'{w} {h}\n'.encode()
    # Integer and floating primary arrays, with the FITS bottom row first.
    bits, code = ((8, 'B'), (16, 'h'), (32, 'i'), (64, 'q'), (-32, 'f'), (-64, 'd'))[i % 6]
    planes = 3 if (i // 6) % 2 else 1
    cards = ['SIMPLE  = T', f'BITPIX  = {bits}', f'NAXIS   = {3 if planes == 3 else 2}',
             f'NAXIS1  = {w}', f'NAXIS2  = {h}']
    if planes == 3:
        cards.append('NAXIS3  = 3')
    cards += ['BSCALE  = 2.0D0', 'BZERO   = -256', 'END']
    header = ''.join(s.ljust(80) for s in cards).ljust(2880).encode()
    full = bytes([0, 255]) + gray[2:]
    channels = [full, full[::-1], full[1:]+full[:1]][:planes]
    values = b''.join(pack('>' + code, sample) for channel in channels
                      for row in reversed(rows(channel, w)) for sample in row)
    expected = b''.join(bytes([r,g,b,255]) for r,g,b in zip(*(channels if planes == 3 else channels*3)))
    yield 'fits', header + padded(values, 2880), expected
    bits = 8 if i % 2 else 16
    ctype = 'unsigned char' if bits == 8 else 'short'
    words = [sum(int(not v) << j for j, v in enumerate(row[x:x+bits]))
             for row in rows(mono, w) for x in range(0,w,bits)]
    data = f'#define x_width {w}\n#define x_height {h}\nstatic {ctype} x_bits[] = {{'
    yield 'xbm', (data + ', '.join(map(hex, words)) + '};').encode(), grayscale(mono)
    lines = [f'{w} {h} 2 1', '. c #000000', 'o c #ffffff']
    lines += [''.join('o' if v else '.' for v in row) for row in rows(mono, w)]
    if i % 2:
        data = '! XPM2\n' + '\n'.join(lines) + '\n'
    else:
        data = '/* XPM */\nstatic char *icon[] = {\n"' + '",\n"'.join(lines) + '"};'
    yield 'xpm', data.encode(), grayscale(mono)
    color = bytes([i, 255-i, i*2])
    svg = (f'<svg preserveAspectRatio="none" viewBox="0 0 {w} {h}" width="{w}" height="{h}">'
           f'<g transform="translate(-1 -1)"><path fill="#{color.hex()}" '
           f'd="M1 1h{w}v{h}h-{w}Z"/></g></svg>')
    yield 'svg', svg.encode(), (color+b'\xff') * n
    yield 'pgm', b'P5\n' + dims + b'255\n' + gray, grayscale(gray)
    yield 'ppm', b'P6\n' + dims + b'65535\n' + b''.join(bytes([v, v]) for v in rgb), opaque
    yield 'pnm', b'P2\n' + dims + b'255\n' + b' '.join(str(v).encode() for v in gray), grayscale(gray)
    pbm = b''.join(sum(int(not v) << (7 - x % 8 + ((w - 1) // 8 - x // 8) * 8)
                       for x, v in enumerate(row)).to_bytes((w+7)//8, 'big') for row in rows(mono, w))
    yield 'pbm', b'P4\n' + dims + pbm, grayscale(mono)
    pam = f'P7\nWIDTH {w}\nHEIGHT {h}\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n'.encode()
    yield 'pam', pam + rgba, rgba
    order = '<' if i % 2 else '>'
    floats = b''.join(pack(order + 'f', v / 255) for row in reversed(rows(mono, w)) for v in row)
    yield 'pfm', b'Pf\n' + dims + (b'-1\n' if i % 2 else b'1\n') + floats, grayscale(mono)
    yield 'ff', b'farbfeld' + pack('>II', w, h) + b''.join(bytes([v, v]) for v in rgba), rgba
    qoi = b'qoif' + pack('>IIBB', w, h, 4, 0) + b''.join(b'\xff' + p for p in rows(rgba, 4))
    yield 'qoi', qoi + bytes(7) + b'\1', rgba
    ras = b''.join(padded(row, 2) for row in rows(rgb, w * 3))
    yield 'ras', pack('>8I', 0x59a66a95, w, h, 24, len(ras), 3, 0, 0) + ras, opaque
    sgi = pack('>HBBHHHHII', 474, 0, 1, 3, w, h, 4, 0, 255).ljust(512, b'\0')
    yield 'sgi', sgi + b''.join(row[c::4] for c in range(4) for row in reversed(rows(rgba, w*4))), rgba
    pcx = bytearray(128)
    struct.pack_into('<4B4H', pcx, 0, 10, 5, 0, 8, 0, 0, w-1, h-1)
    struct.pack_into('<BH', pcx, 65, 3, w + w % 2)
    pcx += b''.join(padded(row[c::3], 2) for row in rows(rgb, 3*w) for c in range(3))
    yield 'pcx', pcx, opaque
    yield 'dcx', pack('<II', 0x3ade68b1, 4100) + bytes(4092) + pcx, opaque
    bgr = b''.join(p[::-1] for p in rows(rgb, 3))
    dib = pack('<IIIHH', 40, w, h, 1, 24).ljust(40, b'\0')
    yield 'dib', dib + b''.join(padded(row, 4) for row in reversed(rows(bgr, 3*w))), opaque
    dds = bytearray(148)
    struct.pack_into('<5I', dds, 0, 0x20534444, 124, 0x100f, h, w)
    struct.pack_into('<I', dds, 20, w*4)
    struct.pack_into('<II4s', dds, 76, 32, 4, b'DX10')
    struct.pack_into('<5I', dds, 128, 28, 3, 0, 1, 0)
    yield 'dds', dds + rgba, rgba
    png = b'\x89PNG\r\n\x1a\n' + png_chunk(b'IHDR', pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0))
    png += png_chunk(b'IDAT', zlib.compress(b''.join(b'\0' + row for row in rows(rgba, 4*w))))
    png += png_chunk(b'IEND', b'')
    for kind in (1, 2):
        header = pack('<HHHBBBBHHII', 0, kind, 1, w, h, 0, 0, 1, 32 if kind == 1 else 1, len(png), 22)
        yield 'ico' if kind == 1 else 'cur', header + png, rgba
    side = (16, 32, 64)[i % 3]
    icon = (rgba * (1 + side*side // n))[:4*side*side]
    png = b'\x89PNG\r\n\x1a\n' + png_chunk(b'IHDR', pack('>IIBBBBB', side, side, 8, 6, 0, 0, 0))
    png += png_chunk(b'IDAT', zlib.compress(b''.join(b'\0' + row for row in rows(icon, 4*side))))
    png += png_chunk(b'IEND', b'')
    tag = (b'icp4', b'icp5', b'icp6')[i % 3]
    yield 'icns', pack('>4sI4sI', b'icns', 16+len(png), tag, 8+len(png)) + png, icon
    if av1:
        ivf = subprocess.check_output(['ffmpeg', '-v', 'error', '-f', 'rawvideo', '-pix_fmt', 'gray',
            '-s', f'{w}x{h}', '-color_range', 'pc', '-i', '-', '-c:v', 'libaom-av1', '-threads', '1',
            '-cpu-used', '8', '-crf', '0', '-color_range', 'pc', '-f', 'ivf', '-'], input=gray)
        yield 'ivf', ivf, grayscale(gray)
        yield 'obu', ivf[44:], grayscale(gray)


if __name__ == '__main__':
    counts = Counter()
    with tempfile.TemporaryDirectory() as folder:
        path = pathlib.Path(folder) / 'vectors.bin'
        with path.open('wb') as f:
            for i in range(100):
                for kind, data, pixels in generate(i, '--av1' in sys.argv):
                    w, h = 16 + i % 27, 16 + i % 21
                    if kind == 'icns':
                        w = h = (16, 32, 64)[i % 3]
                    assert len(pixels) == 4*w*h
                    f.write(f'{kind}-{i} {w} {h} {len(data)}\n'.encode())
                    f.write(data)
                    bgra = bytearray(pixels)
                    bgra[0::4], bgra[2::4] = pixels[2::4], pixels[0::4]
                    f.write(bgra)
                    counts[kind] += 1
        passed = int(subprocess.check_output([sys.argv[1], path]))
        assert passed == sum(counts.values())
        print(passed, 'display + 13 and 256 pixel thumbnail cases passed', dict(counts))
