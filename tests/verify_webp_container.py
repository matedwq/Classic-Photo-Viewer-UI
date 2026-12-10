"""Independent libwebp writer, test-only. Verify structure, not pixels."""
import ctypes as C
import ctypes.util
import hashlib
import json
import pathlib
import subprocess
import sys
probe=pathlib.Path(sys.argv[1]).resolve()
out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
lib=C.CDLL(ctypes.util.find_library("webp") or "libwebp.so.7")
lib.WebPFree.argtypes=[C.c_void_p]
lib.WebPFree.restype=None
report=[]
for w,h in [(1,1),(17,19),(64,37),(257,113)]:
    for alpha in (False,True):
        channels=4 if alpha else 3
        pixels=bytes((x*19+y*31+c*71)%256 for y in range(h) for x in range(w) for c in range(channels))
        buf=C.create_string_buffer(pixels)
        for lossless in (False,True):
            for quality in ((75.,) if lossless else (15.,90.)):
                name="WebPEncode"+("Lossless" if lossless else "")+("RGBA" if alpha else "RGB")
                fn=getattr(lib,name)
                fn.argtypes=[C.c_void_p,C.c_int,C.c_int,C.c_int]+([] if lossless else [C.c_float])+[C.POINTER(C.c_void_p)]
                fn.restype=C.c_size_t
                ptr=C.c_void_p()
                n=fn(buf,w,h,w*channels,*([] if lossless else [quality]),C.byref(ptr))
                assert n and ptr.value
                try: raw=C.string_at(ptr,n)
                finally: lib.WebPFree(ptr)
                file=out/f"{w}x{h}-{alpha}-{lossless}-{quality}.webp";file.write_bytes(raw)
                before=hashlib.sha256(raw).hexdigest()
                lines=subprocess.check_output([str(probe),str(file)],text=True,timeout=30).splitlines()
                assert len(lines)==2,lines
                header=list(map(int,lines[0].split()))
                f=list(map(int,lines[1].split()))
                assert header[:4]==[w,h,1,0] and f[:3]==[w,h,int(lossless)],(file,lines)
                assert f[3]==int(alpha and not lossless),(file,lines)
                assert f[4]>=20 and f[5]>0 and f[4]+f[5]<=len(raw)
                assert hashlib.sha256(file.read_bytes()).hexdigest()==before
                report.append({"file":file.name,"sha256":before,"container":header,"frame":f})
assert len(report)==24
(out/"report.json").write_text(json.dumps(report,indent=2))
print("Independent libwebp encoder: 24/24 container/dimensions/codec/alpha ranges PASS; no pixel decode")
