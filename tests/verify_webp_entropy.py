"""Handwritten entropy-only VP8L fixtures; libwebp is independent pixel oracle.
No transforms/multi-group images in this phase. No runtime dependency.
"""
import ctypes as C
import ctypes.util
import hashlib
import json
import pathlib
import struct
import subprocess
import sys
probe=pathlib.Path(sys.argv[1]).resolve()
out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
lib=C.CDLL(ctypes.util.find_library("webp") or "libwebp.so.7")
lib.WebPDecodeBGRA.argtypes=[C.c_void_p,C.c_size_t,C.POINTER(C.c_int),C.POINTER(C.c_int)]
lib.WebPDecodeBGRA.restype=C.c_void_p
lib.WebPFree.argtypes=[C.c_void_p]
lib.WebPFree.restype=None
class Writer:
    def __init__(self,w,h,cache=0,spatial=False):
        self.data=bytearray();self.pos=0
        self.bits(w-1,14);self.bits(h-1,14);self.bits(1,1);self.bits(0,3)
        self.bits(0,1);self.bits(bool(cache),1)
        if cache:self.bits(cache,4)
        self.bits(spatial,1)
    def bits(self,v,n):
        for i in range(n):
            if self.pos%8==0:self.data.append(0)
            self.data[-1]|=((v>>i)&1)<<(self.pos%8)
            self.pos+=1
    def single(self,s):
        self.bits(1,1);self.bits(0,1);self.bits(s>1,1);self.bits(s,8 if s>1 else 1)
    def simple_pair(self,a,b):
        self.bits(1,1);self.bits(1,1);self.bits(a>1,1);self.bits(a,8 if a>1 else 1);self.bits(b,8)
    def normal_pair(self,a,b,alphabet):
        # Two leaves at code length 1; use a {0,1} code-length alphabet.
        self.bits(0,1);self.bits(0,4)
        for n in (0,0,1,1):self.bits(n,3)
        self.bits(0,1)
        for i in range(alphabet):self.bits(i in (a,b),1)
    def riff(self):
        p=b"\x2f"+self.data
        ch=b"VP8L"+struct.pack("<I",len(p))+p+b"\0"*(len(p)%2)
        return b"RIFF"+struct.pack("<I",len(ch)+4)+b"WEBP"+ch
report=[]
def check(name,w,h,writer,pixels):
    raw=writer.riff()
    path=out/(name+".webp");path.write_bytes(raw)
    before=hashlib.sha256(raw).hexdigest()
    buf=C.create_string_buffer(raw)
    x=C.c_int();y=C.c_int()
    ptr=lib.WebPDecodeBGRA(buf,len(raw),C.byref(x),C.byref(y))
    assert ptr and (x.value,y.value)==(w,h),name
    try: ref=C.string_at(ptr,w*h*4)
    finally:lib.WebPFree(ptr)
    assert ref==pixels,(name,"independent analytical mismatch")
    dest=out/"pixels.tmp"
    subprocess.run([str(probe),str(path),str(dest)],check=True,timeout=30)
    assert dest.read_bytes()==struct.pack("<II",w,h)+ref,(name,"native mismatch")
    dest.unlink()
    assert hashlib.sha256(path.read_bytes()).hexdigest()==before
    report.append({"file":path.name,"sha256":before,"bgra_sha256":hashlib.sha256(ref).hexdigest()})
for w,h in ((1,1),(17,19),(64,37),(257,113)):
    for a in (0,128,255):
        f=Writer(w,h)
        for s in (17,71,19,a,0):f.single(s)
        check(f"constant-{w}-{h}-{a}",w,h,f,bytes((19,17,71,a))*(w*h))
for normal in (False,True):
    for w,h in ((7,5),(31,9),(64,16)):
        f=Writer(w,h)
        if normal:f.normal_pair(9,201,280)
        else:f.simple_pair(201,9)
        for s in (42,199,128,0):f.single(s)
        expected=bytearray()
        for i in range(w*h):
            bit=(i^(i//w))&1
            f.bits(bit,1)
            expected.extend((199,201 if bit else 9,42,128))
        check(f"literal-{normal}-{w}-{h}",w,h,f,bytes(expected))
# One literal then an overlapping backward copy, both 2D and linear distances.
for w,h in ((4,1),(1,4),(2,2)):
    f=Writer(w,h);f.normal_pair(9,258,280) # length code 2 -> 3
    for s in (42,199,128,1):f.single(s) # distance prefix 1 -> code 2 -> left 1
    f.bits(0,1);f.bits(1,1)
    check(f"copy-{w}-{h}",w,h,f,bytes((199,9,42,128))*4)
for bits in (1,4,11):
    color=(128<<24)|(42<<16)|(9<<8)|199
    index=((color*0x1e35a7bd)&0xffffffff)>>(32-bits)
    f=Writer(9,3,bits);f.normal_pair(9,280+index,280+(1<<bits))
    for s in (42,199,128,0):f.single(s)
    f.bits(0,1)
    for _ in range(26):f.bits(1,1)
    check(f"cache-{bits}",9,3,f,bytes((199,9,42,128))*27)
assert len(report)==24
(out/"report.json").write_text(json.dumps(report,indent=2))
print("VP8L independent libwebp oracle: 24/24 exact BGRA, constants/simple/normal literals/LZ77/cache, source hashes unchanged PASS")
