"""Generate TIFFs using libtiff's independent DEFLATE/LZW encoder (test-only).
Compare native output to original source pixel values. Includes long repeat
and literal runs and multiple strips with a short final strip.
"""
import ctypes as C
import ctypes.util
import hashlib
import json
import os
import pathlib
import struct
import subprocess
import sys
import random
probe=pathlib.Path(sys.argv[1]).resolve()
out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
lib=C.CDLL(ctypes.util.find_library("tiff") or "libtiff.so.6")
lib.TIFFOpen.argtypes=[C.c_char_p,C.c_char_p];lib.TIFFOpen.restype=C.c_void_p
lib.TIFFClose.argtypes=[C.c_void_p];lib.TIFFClose.restype=None
lib.TIFFSetField.argtypes=[C.c_void_p,C.c_uint32];lib.TIFFSetField.restype=C.c_int
lib.TIFFWriteScanline.argtypes=[C.c_void_p,C.c_void_p,C.c_uint32,C.c_uint16]
lib.TIFFWriteScanline.restype=C.c_int
report={"valid":[]}
w,h=391,7
compression,predictor=map(int,sys.argv[3:5])
for order in ("l","b"):
    for spp in (1,3):
        for planar in (1,2):
            path=out/f"libtiff-{order}-spp{spp}-planar{planar}.tif"
            t=lib.TIFFOpen(os.fsencode(path),("w"+order).encode());assert t
            rng=random.Random(1984+spp)
            rows=[]
            for y in range(h):
                rows.append([[rng.randrange(256) if x<3800 else (93+c*23)%256 for c in range(spp)] for x in range(w)])
            try:
                for tag,val in ((256,w),(257,h),(258,8),(259,compression),(262,2 if spp==3 else 1),(277,spp),(278,3),(284,planar),(317,predictor)):
                    assert lib.TIFFSetField(t,tag,C.c_uint32(val))==1,(tag,val)
                for p in range(spp if planar==2 else 1):
                    for y,row in enumerate(rows):
                        raw=bytes(pixel[p] for pixel in row) if planar==2 else bytes(v for pixel in row for v in pixel)
                        buf=C.create_string_buffer(raw)
                        assert lib.TIFFWriteScanline(t,buf,y,p)==1,(path,y,p)
            finally:lib.TIFFClose(t)
            expected=bytearray(struct.pack("<II",w,h))
            for row in rows:
                for pixel in row:
                    r,g,b=pixel if spp==3 else pixel*3
                    expected.extend((b,g,r,255))
            dest=out/"pixels.tmp"
            subprocess.run([str(probe),str(path),str(dest)],check=True,timeout=30)
            assert dest.read_bytes()==expected,path
            dest.unlink()
            assert path.read_bytes()[:2]==(b"II" if order=="l" else b"MM"),path
            report["valid"].append({"file":path.name,"sha256":hashlib.sha256(expected).hexdigest()})
assert len(report["valid"])==8
print(f"Independent libtiff encoder compression={compression} predictor={predictor}: 8/8 exact PASS",flush=True)
(out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
