"""Offline JPEG XR linear light fixtures. Only the native executable decodes."""
from pathlib import Path
import subprocess
import sys
import tempfile

import numpy as np
import tifffile


def test(folder, probe):
    count = 0
    for fmt, channels in [(4,1),(5,1),(7,1),(8,1),(11,3),(12,3),(14,3),(24,4),(25,4),(27,4),(28,4)]:
        for n in range(6):
            w, h = 64, 48
            # Dyadic values are exactly representable in all four formats.
            a = np.random.default_rng(n).integers(-8, 41, (h,w,channels)) / 32.
            if fmt in (4,11,24):
                raw = (a*8192).astype('int16')
            elif fmt in (7,14,27):
                raw = (a*16777216).astype('int32')
            else:
                raw = a.astype('float16' if fmt in (5,12,25) else 'float32')
            tifffile.imwrite(folder/'a.tif', raw.squeeze(), metadata=None,
                             photometric='minisblack' if channels==1 else 'rgb')
            args = ['JxrEncApp','-i','a.tif','-o','a.jxr','-c',str(fmt),'-q','1',
                    '-d','0' if channels==1 else '3','-l',str(n%3)]
            if n&1:
                args += ['-f']
            if channels == 4:
                args += ['-a','2' if n&2 else '3']
            subprocess.run(args, cwd=folder, check=True, stdout=subprocess.DEVNULL,timeout=30)
            b = (folder/'a.jxr').read_bytes()
            x = np.clip(a,0,1)
            rgb = x[:,:,:3]
            output = np.ones((h,w,4))
            output[:,:,:3] = np.where(rgb<=.0031308,12.92*rgb,1.055*rgb**(1/2.4)-.055)[:,:,::-1]
            if channels==4:
                output[:,:,3]=x[:,:,3]
            batch = folder/'batch'
            batch.write_bytes(f'jxr-{fmt}-{n} {w} {h} {len(b)}\n'.encode()+b+
                              (output*255+.5).astype('uint8').tobytes())
            subprocess.run([probe,batch],check=True,stdout=subprocess.DEVNULL,timeout=30)
            count += 1
    print(count,'linear JPEG XR images with native thumbnails PASS')


if __name__=='__main__':
    with tempfile.TemporaryDirectory() as temp:
        test(Path(temp),sys.argv[1])
