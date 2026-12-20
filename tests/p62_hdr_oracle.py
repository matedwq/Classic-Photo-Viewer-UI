"""Offline only. Pass the compiled p61_layers_probe and p62_hdr_probe executables.

The reference writer and reader are external test tools. The tested C++ binaries
link only to the release project's own thumbnail and image libraries.
"""
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
import OpenEXR as exr


def render(image, dest, layer):
    status = subprocess.check_output([sys.argv[2], image, str(layer), dest], text=True)
    width, height, count = map(int, status.split())
    assert layer < count
    return np.fromfile(dest, '<f4').reshape(height, width, 4)


def test_codec(mode, folder):
    rng = np.random.default_rng(42556)
    maximum = 0
    path = folder / 'image.exr'
    dump = folder / 'display.bgra'
    for i in range(32):
        w, h = [(3, 4), (17, 19), (65, 31), (130, 39), (121, 257), (33, 59),
                (256, 63), (5, 2)][i % 8]
        a = rng.random((h, w), dtype='f4')
        values = {'R': a, 'B': a**2, 'G': a**.4}
        if i // 8 == 1:
            values.update(A=.5 + a/2, Z=rng.random((h, w), dtype='f4'))
        if i // 8 == 2:
            values = {'Y': a*.7}
        data = {k: v.astype('f4' if i // 8 == 3 else 'f2') for k, v in values.items()}
        if i % 4 == 0:
            for n in data.values():
                n[:] = .75
        exr.File({'compression': getattr(exr, mode+'_COMPRESSION')}, data).write(str(path))
        channels = exr.File(str(path), separate_channels=True).channels()
        rgb = np.stack([channels[c].pixels.astype('f4') for c in
                        ('BGR' if 'R' in channels else 'YYY')], 2)
        alpha = channels['A'].pixels.astype('f4') if 'A' in channels else np.ones((h, w))
        v = (rgb / alpha[:, :, None]).clip(0, 1)
        code = np.where(v <= .0031308, 12.92*v, 1.055*v**(1/2.4)-.055)
        reference = np.rint(255*np.dstack((code, alpha)))
        result = subprocess.check_output([sys.argv[1], dump], input=str(path)+'\n', text=True)
        assert ' EXR ' in result and result.rstrip().endswith(' PASS'), result
        actual = np.fromfile(dump, 'u1').reshape(reference.shape)
        error = abs(actual - reference).max()
        assert error <= 1, (mode, i, error)
        maximum = max(maximum, error)
    print(mode, '32 images and thumbnails, maximum code error', int(maximum))


def test_parts(folder):
    path = folder / 'parts.exr'
    dest = folder / 'out.f32'
    a = np.full((8, 13), 3.25, dtype='f2')
    b = np.full((12, 7), .25, dtype='f2')
    attrs = {'displayWindow': (np.array([0, 0], dtype='i4'), np.array([12, 11], dtype='i4'))}
    exr.File([exr.Part(attrs.copy(), {'R': a, 'G': a, 'B': a}, 'light'),
              exr.Part(attrs.copy(), {'rim.R': b, 'rim.B': b, 'rim.G': b}, 'rim')]).write(str(path))
    for i, expected in enumerate((a, b)):
        out = render(path, dest, i)
        assert out.shape[:2] == expected.shape and (out[:, :, :3] == expected[:, :, None]).all()
    print('Multipart and named layer selection, including values above SDR white PASS')


def test_deep(folder):
    path = folder / 'deep.exr'
    dest = folder / 'out.f32'
    channels = {}
    rng = np.random.default_rng(220)
    samples = rng.random((11, 14, 5, 5), dtype='f4')
    for index, name in enumerate('RGBAZ'):
        data = np.empty(samples.shape[:2], dtype='O')
        for y, x in np.ndindex(data.shape):
            data[y, x] = samples[y, x, :, index].copy()
        channels[name] = data
    for layout in (exr.deepscanline, exr.deeptile):
        attrs = {'type': layout, 'compression': exr.ZIPS_COMPRESSION}
        if layout == exr.deeptile:
            attrs['tiles'] = exr.TileDescription()
        exr.File(attrs, channels).write(str(path))
        out = render(path, dest, 0)
        for y, x in np.ndindex(out.shape[:2]):
            trans = 1.
            rgb = np.zeros(3)
            for v in sorted(samples[y, x], key=lambda v: v[4]):
                rgb += v[:3]*trans
                trans *= 1 - v[3]
            assert np.allclose(out[y, x], [*(rgb/(1-trans)), 1-trans], atol=2e-6)
    print('Deep scanline and tile depth ordering, premultiplied alpha PASS')


def test_aces(folder):
    path = folder / 'aces.exr'
    dest = folder / 'out.f32'
    # Derive the conversion separately from primaries, whites and Bradford adaptation.
    def xyz(x, y):
        return np.array([x, y, 1-x-y])

    def basis(xy, white):
        p = np.stack([xyz(*pair) for pair in np.reshape(xy, (3, 2))], axis=1)
        return p*np.linalg.solve(p, white)

    d60 = xyz(.32168, .33767)/.33767
    d65 = xyz(.3127, .329)/.329
    srgb = basis((.64, .33, .30, .60, .15, .06), d65)
    bradford = np.array([[.8951, .2664, -.1614], [-.7502, 1.7135, .0367],
                         [.0389, -.0685, 1.0296]])
    adapt = np.linalg.solve(bradford, np.diag((bradford @ d65)/(bradford @ d60)) @ bradford)
    data = np.array([[[.75, .25, .25], [.5, .75, .25], [.25, .25, .75], [2., 2., 2.]]], 'f2')
    channels = {k: data[:, :, i].copy() for i, k in enumerate('RGB')}
    for primaries in ((.7347, .2653, 0., 1., .0001, -.077), (.713, .293, .165, .83, .128, .044)):
        attrs = {'chromaticities': primaries + (.32168, .33767)}
        exr.File(attrs, channels).write(str(path))
        out = render(path, dest, 0)
        reference = data @ np.linalg.solve(srgb, adapt @ basis(primaries, d60)).T
        np.testing.assert_allclose(out[:, :, :3], reference, atol=2e-5)
    print('ACES AP0 and AP1 Bradford white adaptation PASS')


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        for codec in ('B44', 'B44A', 'DWAA', 'DWAB'):
            test_codec(codec, root)
        test_parts(root)
        test_deep(root)
        test_aces(root)
