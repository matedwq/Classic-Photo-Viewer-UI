"""Optional test-only regeneration of paired fixture bytes and checksums.
Pillow 12.3.0 used for the checked-in vectors; not a CI/runtime dependency.
"""
import base64
import hashlib
import io
import random
from PIL import Image

rng = random.Random(31)
for mode, w, h, sub in [("L",9,9,0),("RGB",17,9,2),("RGB",9,9,0),("RGB",19,17,1)]:
    if w == 19:
        im = Image.new(mode, (w,h))
        im.putdata([(40+5*x,50+6*y,180-3*x) for y in range(h) for x in range(w)])
    else:
        im = Image.frombytes(mode,(w,h),bytes(rng.randrange(256) for _ in range(w*h*len(mode))))
    decoded = []
    for progressive in (False, True):
        out = io.BytesIO()
        im.save(out,format="JPEG",quality=78,optimize=True,progressive=progressive,
                subsampling=sub,**({"restart_marker_blocks":1} if w==19 else {}))
        data = out.getvalue()
        fnv = 2166136261
        for byte in data:
            fnv = ((fnv ^ byte)*16777619)&0xffffffff
        print(w,h,progressive,len(data),hex(fnv),hashlib.sha256(data).hexdigest())
        print(base64.b64encode(data).decode("ascii"))
        decoded.append(Image.open(io.BytesIO(data)).convert("RGBA").tobytes())
    assert decoded[0] == decoded[1], "oracle pixels differ"
