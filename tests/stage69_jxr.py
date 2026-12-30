"""Offline 16-bit ink and associated floating-point RGBA display checks."""
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
import imagecodecs


def qualify(directory, probe):
    rng = np.random.default_rng(69)
    batch = directory / 'batch'
    with batch.open('wb') as output:
        for n in range(48):
            w, h, components = 64 + n % 5, 47 + n % 7, 4 + n % 2
            source = rng.integers(0, 65536, size=(h, w, components), dtype=np.uint16)
            source[0, 0] = 65535
            source[0, 1] = 0
            data = imagecodecs.jpegxr_encode(source, level=1., photometric='cmyk', hasalpha=components == 5)
            assert np.array_equal(imagecodecs.jpegxr_decode(data), source)
            ink = source.astype(np.float64) / 65535
            expected = np.empty((h, w, 4), dtype=np.uint8)
            expected[:, :, :3] = np.rint(255 * (1 - ink[:, :, 2::-1]) * (1 - ink[:, :, 3:4]))
            expected[:, :, 3] = 255 if components == 4 else source[:, :, 4] >> 8
            output.write(f'jxr-ink16-{n} {w} {h} {len(data)}\n'.encode() + data + expected.tobytes())
        # Store exact binary fractions with a very small linear opacity.
        # The generic encoder identifies RGBAFloat. Set the container type
        # to PRGBAFloat since these RGB samples are already associated.
        for w,h in [(64,48), (135,99), (289,171)]:
            y,x = np.mgrid[:h, :w]
            alpha = np.array([0., 1/512, 1/256, 1/32, .125, .5, 1.], np.float32)[x % 7]
            rgb = np.stack([x % 8, y % 8, (x + y) % 8], axis=-1).astype('f') / 8
            rgb[alpha == 0] = 0
            associated = np.concatenate([rgb * alpha[:, :, None], alpha[:, :, None]], axis=-1)
            encoded = imagecodecs.jpegxr_encode(associated, level=1., photometric='rgb', hasalpha=True)
            assert np.array_equal(imagecodecs.jpegxr_decode(encoded), associated)
            guid = bytes.fromhex('24c3dd6f034efe4bb1853d77768dc919')
            assert encoded.count(guid) == 1
            data = encoded.replace(guid, guid[:-1] + b'\x1a')
            expected = np.empty((h, w, 4), dtype=np.uint8)
            expected[:, :, :3] = np.rint(255*np.maximum(0., 1.055*rgb[:, :, ::-1]**(1/2.4) - .055))
            expected[:, :, 3] = np.floor(255*alpha + .5)
            output.write(f'jxr-associated-{w} {w} {h} {len(data)}\n'.encode() + data + expected.tobytes())
    subprocess.run([probe, batch], check=True)


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as work:
        qualify(Path(work), sys.argv[1])
