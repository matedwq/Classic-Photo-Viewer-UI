"""Offline color reference checks. Pass the probe and an RGB ICC directory.
NumPy and Pillow supply test data and references only. Use a little-endian host.
"""
import io
import subprocess as sp
import numpy as np
import zlib
import struct
from pathlib import Path
from PIL import Image, ImageCms
import sys, tempfile
probe = Path(sys.argv[1]).resolve()
p = Path(sys.argv[2])
temp = tempfile.TemporaryDirectory()
d = Path(temp.name)
profiles = sorted(p.glob('*.icc'))
assert profiles, 'Supply a directory containing the RGB test profiles'

def decode(source):
    sp.run([probe, source, d / 'pixels'], check=True)
    return (d / 'pixels').read_bytes()


# Compare straight-alpha RGBA16 with the profile reference.
k = np.arange(65536)
im = Image.fromarray(np.stack([k % 256, k >> 8, (19 * k + 47 * (k >> 8)) % 256], axis=1).reshape(256, 256, 3).astype('uint8'))

def chunk(tag, b):
    return struct.pack('>I', len(b)) + tag + b + struct.pack('>I', zlib.crc32(tag + b))

def png(tag, raw):
    b = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 256, 256, 16, 6, 0, 0, 0)) + tag + chunk(b'IDAT', zlib.compress(b''.join((b'\x00' + row.astype('>u2').tobytes() for row in raw)))) + chunk(b'IEND', b'')
    (d / 'test.png').write_bytes(b)
for path in profiles:
    raw = np.dstack([np.asarray(im), (k % 239).reshape(256, 256)]) * 257
    png(chunk(b'iCCP', b'RGB\x00\x00' + zlib.compress(path.read_bytes())), raw)
    a = np.frombuffer(decode(d / 'test.png'), dtype=np.uint8).reshape(256, 256, 4)
    assert np.all(a[:, :, 3].ravel() == k % 239)
    ref = np.array(ImageCms.profileToProfile(im, str(path), ImageCms.createProfile('sRGB'), renderingIntent=1))
    v = np.abs(ref.astype('i') - a[:, :, 2::-1])
    assert v.max() <= 1
    print(path.name, v.max(), round(v.mean(), 4))


# Use independent float64 transfer functions on all 16-bit codes.
for tf in (8, 13, 16, 18):
    raw = np.stack([k, k, k, k], axis=1).reshape(256, 256, 4)
    png(chunk(b'cICP', bytes([9, tf, 0, 1])), raw)
    sp.run([probe, d / 'test.png', d / 'test.f32', '0'], capture_output=True, check=True)
    lin = np.fromfile(d / 'test.f32', np.float32).reshape(-1, 4)
    t = k / 65535.0
    if tf == 8:
        r = t
    if tf == 13:
        r = np.where(t <= 0.04045, t / 12.92, ((t + 0.055) / 1.055) ** 2.4)
    if tf == 16:
        x = t ** (1 / 78.84375)
        r = 125 * (np.maximum(0, x - 0.8359375) / (18.8515625 - 18.6875 * x)) ** (1 / 0.1593017578125)
    if tf == 18:
        r = 12.5 * np.where(t <= 0.5, t * t / 3, (np.exp((t - 0.55991073) / 0.17883277) + 0.28466892) / 12) ** 1.2
    assert np.max(np.abs(lin[:, 3] - t)) < 3e-08
    print(tf, np.max(np.abs(lin[:, :3] - r[:, None])), np.max(np.abs(lin[:, 3] - t)))
    assert np.allclose(lin[:, :3], r[:, None], rtol=1e-06, atol=1e-07)

def jpg(image):
    t = io.BytesIO()
    image.save(t, 'JPEG', quality=95)
    return t.getvalue()

def segment(n, data):
    return bytes([255, 224 + n]) + struct.pack('>H', len(data) + 2) + data

def read(data):
    (d / 'input').write_bytes(data)
    return np.frombuffer(decode(d / 'input'), np.uint8).reshape(256, 256, 4)[:, :, 2::-1]


# Isolate ICC conversion from JPEG sample reconstruction.
raw = jpg(im)
orig = Image.fromarray(read(raw))
for path in profiles:
    prof = path.read_bytes()
    blocks = [prof[i * len(prof) // 3:(i + 1) * len(prof) // 3] for i in range(3)]
    app = b''.join((segment(2, b'ICC_PROFILE\x00' + bytes([i + 1, 3]) + blocks[i]) for i in (2, 0, 1)))
    blob = raw[:2] + app + raw[2:]
    buf = io.BytesIO()
    im.save(buf, 'PNG', icc_profile=prof)
    for source, blob2 in [(im, buf.getvalue()), (orig, blob)]:
        ref = ImageCms.profileToProfile(source, str(path), ImageCms.createProfile('sRGB'), renderingIntent=1)
        diff = np.abs(read(blob2).astype(int) - np.array(ref))
        print('png' if source is im else 'jpg', path.name, diff.max(), round(diff.mean(), 4))
        assert diff.max() <= 1
    assert np.array_equal(np.array(orig), read(raw[:2] + app[:-4 - len(blocks[1]) - 14] + raw[2:]))


# Construct an MPF gain map whose three-stop capacity is easy to verify.
base = jpg(Image.new('RGB', (8, 8), (128, 128, 128)))
g = jpg(Image.new('RGB', (8, 8), 'white'))
xmp = b'http://ns.adobe.com/xap/1.0/\x00<rdf:Description xmlns:hdrgm="http://ns.adobe.com/hdr-gain-map/1.0/" hdrgm:Version="1.0" hdrgm:GainMapMax="3" hdrgm:HDRCapacityMin="0" hdrgm:HDRCapacityMax="3" hdrgm:OffsetSDR="0" hdrgm:OffsetHDR="0"/>'
gain = g[:2] + segment(1, xmp) + g[2:]
mp = b'MPF\x00MM' + struct.pack('>HIHHHIII', 42, 8, 1, 45058, 7, 32, 26, 0) + bytes(20) + struct.pack('>II', len(gain), 26 + 32 + len(base) - 2) + bytes(4)
(d / 'gain.jpg').write_bytes(base[:2] + segment(2, mp) + base[2:] + gain)
for h in [1, 2, 4, 8, 16]:
    sp.run([probe, d / 'gain.jpg', d / 'gain.f32', str(h)], check=True, stdout=sp.DEVNULL)
    a = np.fromfile(d / 'gain.f32', np.float32).reshape(-1, 4)
    r = a[:, :3] / ((128 / 255 + 0.055) / 1.055) ** 2.4
    print(h, r.min(), r.max())
    assert np.allclose(r, min(h, 8), atol=0.0001)
