"""Independent ALPH writer and actual libwebp encoder, exact BGRA/alpha."""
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
def encode(pixels,w,h,quality=None):
    p=C.c_void_p();buf=C.create_string_buffer(pixels)
    args=[buf,w,h,w*4]
    n=(lib.WebPEncodeLosslessBGRA(*args,C.byref(p)) if quality is None else
       lib.WebPEncodeBGRA(*args,quality,C.byref(p)))
    assert n and p.value
    try:return C.string_at(p,n)
    finally:lib.WebPFree(p)
def chunks(raw):
    at=12
    while at<len(raw):
        name=raw[at:at+4];n=struct.unpack_from("<I",raw,at+4)[0]
        yield name,raw[at+8:at+8+n]
        at+=8+n+(n&1)
def chunk(name,data):return name+struct.pack("<I",len(data))+data+b"\0"*(len(data)&1)
def riff(w,h,alpha,vp8):
    head=b"\x10\0\0\0"+(w-1).to_bytes(3,"little")+(h-1).to_bytes(3,"little")
    data=b"WEBP"+chunk(b"VP8X",head)+chunk(b"ALPH",alpha)+chunk(b"VP8 ",vp8)
    return b"RIFF"+struct.pack("<I",len(data))+data
def residual(alpha,w,h,f):
    result=bytearray()
    for i,v in enumerate(alpha):
        x,y=i%w,i//w
        left=alpha[i-1] if x else 0
        top=alpha[i-w] if y else 0
        tl=alpha[i-w-1] if x and y else 0
        if not f:pred=0
        elif not y:pred=left
        elif not x:pred=top
        elif f==1:pred=left
        elif f==2:pred=top
        else:pred=max(0,min(255,left+top-tl))
        result.append((v-pred)&255)
    return bytes(result)
report=[];bad=[]
def save():
    (out/"report.json").write_text(json.dumps({"valid":report,"malformed":bad},indent=2))
def compare(name,raw,w,h,alpha,kind):
    path=out/(name+".webp");path.write_bytes(raw)
    dest=out/"native.tmp"
    if dest.exists():dest.unlink()
    row={"name":name,"kind":kind,"sha256":hashlib.sha256(raw).hexdigest()}
    try:
        rw,rh=C.c_int(),C.c_int();buf=C.create_string_buffer(raw)
        p=lib.WebPDecodeBGRA(buf,len(raw),C.byref(rw),C.byref(rh))
        if not p:raise RuntimeError("reference decode")
        try:ref=C.string_at(p,rw.value*rh.value*4)
        finally:lib.WebPFree(p)
        assert (rw.value,rh.value)==(w,h) and ref[3::4]==alpha
        q=subprocess.run([str(probe),str(path),str(dest)],capture_output=True,text=True,timeout=60)
        if q.returncode:raise RuntimeError(q.stderr.strip())
        actual=dest.read_bytes()
        assert actual[:8]==struct.pack("<II",w,h) and len(actual)==len(ref)+8
        actual=actual[8:]
        row["alpha_exact"]=actual[3::4]==alpha
        row["different"]=sum(a!=b for a,b in zip(actual,ref))
        assert path.read_bytes()==raw
        row["status"]="PASS" if actual==ref else "FAIL"
        if actual!=ref:
            i=next(i for i,(a,b) in enumerate(zip(actual,ref)) if a!=b)
            row["first_mismatch"]={"x":i//4%w,"y":i//4//w,"channel":"BGRA"[i%4],"native":actual[i],"reference":ref[i]}
    except Exception as e:row.update(status="FAIL",error=str(e))
    if row["status"]!="PASS":print(row,flush=True)
    report.append(row);save()
for w,h in ((1,1),(1,17),(19,1),(3,2),(17,19),(65,33)):
    n=w*h;rng=random.Random(w*313+h)
    alpha=bytes([0,255,1,254,127,128][i%6] if i%3 else rng.randrange(256) for i in range(n))
    opaque=bytes(v for i in range(n) for v in ((i*7)&255,(i*13)&255,(i*23)&255,255))
    vp8=dict(chunks(encode(opaque,w,h,72)))[b"VP8 "]
    for f in range(4):
        res=residual(alpha,w,h,f)
        green=bytes(v for g in res for v in (0,g,0,255))
        packed=dict(chunks(encode(green,w,h)))[b"VP8L"][5:]
        for method,data in ((0,res),(1,packed)):
            flags=method|(f<<2)
            compare(f"synthetic-{w}x{h}-m{method}-f{f}",riff(w,h,bytes([flags])+data,vp8),w,h,alpha,"synthetic")
    for quality in (25,90):
        for texture in range(3):
            a=bytes((i*31+texture*17)&255 if texture==0 else
                    (0 if i%2 else 255) if texture==1 else (127 if i%4 else 1) for i in range(n))
            pixels=bytes(v for i in range(n) for v in (*opaque[4*i:4*i+3],a[i]))
            raw=encode(pixels,w,h,quality)
            compare(f"encoder-{w}x{h}-q{quality}-t{texture}",raw,w,h,a,"encoder")
    for name,p in (("empty",b""),("flags-only",b"\0"),("reserved-method",b"\x02\0"),
                   ("raw-short",b"\0"+bytes(n-1)),("raw-long",b"\0"+bytes(n+1)),
                   ("compressed-truncated",b"\x01\0")):
        raw=riff(w,h,p,vp8);path=out/f"bad-{w}x{h}-{name}.webp";path.write_bytes(raw)
        dest=out/"native.tmp"
        if dest.exists():dest.unlink()
        q=subprocess.run([str(probe),str(path),str(dest)],capture_output=True,text=True,timeout=60)
        ok=q.returncode==1 and not dest.exists() and path.read_bytes()==raw
        bad.append({"name":path.name,"status":"PASS" if ok else "FAIL","exit":q.returncode,"error":q.stderr.strip()})
        if not ok:print(bad[-1],flush=True)
        save()
good=sum(r["status"]=="PASS" for r in report);rejected=sum(r["status"]=="PASS" for r in bad)
print(f"WebP alpha oracle: {good}/84 exact BGRA; {rejected}/36 malformed rejected")
assert len(report)==84 and good==84 and len(bad)==36 and rejected==36
