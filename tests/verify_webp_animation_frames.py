"""Independent RIFF animation assembly from libwebp-encoded still frames.
Check each ANMF rectangle against independently decoded still BGRA.
This is not an animation canvas or playback oracle."""
import ctypes as C
import ctypes.util
import hashlib
import json
import pathlib
import random
import struct
import subprocess
import sys
probe=pathlib.Path(sys.argv[1]).resolve()
out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
lib=C.CDLL(ctypes.util.find_library("webp") or "libwebp.so.7")
for name in ("WebPEncodeBGRA","WebPEncodeLosslessBGRA"):
    f=getattr(lib,name)
    f.argtypes=[C.c_void_p,C.c_int,C.c_int,C.c_int]+([C.c_float] if name=="WebPEncodeBGRA" else [])+[C.POINTER(C.c_void_p)]
    f.restype=C.c_size_t
lib.WebPDecodeBGRA.argtypes=[C.c_void_p,C.c_size_t,C.POINTER(C.c_int),C.POINTER(C.c_int)]
lib.WebPDecodeBGRA.restype=C.c_void_p
lib.WebPFree.argtypes=[C.c_void_p];lib.WebPFree.restype=None
def encode(pixels,w,h,lossless):
    p=C.c_void_p();buf=C.create_string_buffer(pixels);args=[buf,w,h,w*4]
    n=(lib.WebPEncodeLosslessBGRA(*args,C.byref(p)) if lossless else
       lib.WebPEncodeBGRA(*args,73,C.byref(p)))
    assert n and p.value
    try:return C.string_at(p,n)
    finally:lib.WebPFree(p)
def decode(raw,w,h):
    rw,rh=C.c_int(),C.c_int();buf=C.create_string_buffer(raw)
    p=lib.WebPDecodeBGRA(buf,len(raw),C.byref(rw),C.byref(rh))
    assert p
    try:
        assert (rw.value,rh.value)==(w,h)
        return C.string_at(p,w*h*4)
    finally:lib.WebPFree(p)
def chunk(name,p):return name+struct.pack("<I",len(p))+p+b"\0"*(len(p)&1)
def riff(body):return b"RIFF"+struct.pack("<I",len(body)+4)+b"WEBP"+body
def u24(x):return x.to_bytes(3,"little")
def chunks(raw):
    p=12
    while p<len(raw):
        n=struct.unpack_from("<I",raw,p+4)[0]
        yield raw[p:p+4],raw[p+8:p+8+n]
        p+=8+n+(n&1)
def frame(x,y,w,h,delay,flags,sub):
    return chunk(b"ANMF",b"".join(map(u24,(x//2,y//2,w-1,h-1,delay)))+bytes([flags])+sub)
rows=[];bad=[]
dest=out/"native.tmp"
def run(path):
    if dest.exists():dest.unlink()
    return subprocess.run([str(probe),str(path),str(dest)],capture_output=True,text=True,timeout=60)
def save():
    (out/"report.json").write_text(json.dumps({"valid":rows,"malformed":bad},indent=2))
for seq in range(12):
    W,H=33+seq%3*16,29+seq%4*8
    loop=(0,1,2,65535)[seq%4];bg=bytes((seq*17,23,67,seq*19))
    head=chunk(b"VP8X",b"\x12\0\0\0"+u24(W-1)+u24(H-1))+chunk(b"ANIM",bg+struct.pack("<H",loop))
    frames=[];expected=bytearray(struct.pack("<IIII",W,H,loop,5)+bg)
    for j,(x,y,w,h) in enumerate(((0,0,W,H),(2,4,9,7),(4,2,13,11),(0,0,1,1),(W//2//2*2,H//2//2*2,3,5))):
        kind=(seq+j)%4 # opaque VP8, alpha VP8, opaque VP8L, alpha VP8L
        rng=random.Random(seq*1009+j)
        pixels=bytearray()
        for i in range(w*h):
            alpha=255 if kind%2==0 else (128 if i%3==0 else rng.randrange(256))
            pixels.extend(((i*13+seq)&255,(i*7+j)&255,(i*31)&255,alpha))
        still=encode(bytes(pixels),w,h,kind>=2)
        sub=b"".join(chunk(k,p) for k,p in chunks(still) if k in (b"ALPH",b"VP8 ",b"VP8L"))
        if kind==1:assert b"ALPH" in dict(chunks(still))
        delay=(0,1,10,100,0xffffff)[(seq+j)%5]
        flags=(seq+j)%4
        frames.append(frame(x,y,w,h,delay,flags,sub))
        expected.extend(struct.pack("<8I",x,y,w,h,delay,flags&1,(flags>>1)&1,int(kind>=2)))
        expected.extend(decode(still,w,h))
    raw=riff(head+b"".join(frames));path=out/f"animation-{seq}.webp";path.write_bytes(raw)
    row={"name":path.name,"frames":5,"sha256":hashlib.sha256(raw).hexdigest()}
    try:
        q=run(path)
        if q.returncode:raise RuntimeError(q.stderr.strip())
        actual=dest.read_bytes()
        assert path.read_bytes()==raw
        row.update(status="PASS" if actual==expected else "FAIL",
                   native_sha256=hashlib.sha256(actual).hexdigest(),reference_sha256=hashlib.sha256(expected).hexdigest())
        if actual!=expected:row["first_mismatch"]=next((i for i,(a,b) in enumerate(zip(actual,expected)) if a!=b),min(len(actual),len(expected)))
    except Exception as e:row.update(status="FAIL",error=str(e))
    if row["status"]!="PASS":print(row,flush=True)
    rows.append(row);save()
    # invalid later frame must fail atomically; no partial output file
    if seq<6:
        f=frames[-1]
        for name,data in (
            ("truncated",raw[:-1]),
            ("no-frames",riff(head)),
            ("reserved",riff(head+frames[0]+f[:23]+bytes([f[23]|4])+f[24:])),
            ("missing-image",riff(head+frames[0]+chunk(b"ANMF",f[8:24]))),
            ("bad-later-vp8l",riff(head+frames[0]+frame(0,0,1,1,10,0,chunk(b"VP8L",b"\x2f\0\0\0\0\0")))),
            ("outside",riff(head+frames[0]+f[:8]+u24(W)+f[11:]))):
            path=out/f"bad-{seq}-{name}.webp";path.write_bytes(data)
            q=run(path);ok=q.returncode==1 and not dest.exists() and path.read_bytes()==data
            bad.append({"name":path.name,"status":"PASS" if ok else "FAIL","error":q.stderr.strip(),"exit":q.returncode})
            if not ok:print(bad[-1],flush=True)
            save()
if dest.exists():dest.unlink()
good=sum(r["status"]=="PASS" for r in rows);invalid=sum(r["status"]=="PASS" for r in bad)
print(f"WebP animation rectangles: {good}/12 sequences, {good*5}/60 frames exact; {invalid}/36 malformed rejected",flush=True)
assert len(rows)==12 and good==12 and len(bad)==36 and invalid==36
