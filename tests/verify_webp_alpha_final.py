"""Test-only actual libwebp ALPH profiles and shared VP8L frame entry."""
import collections
import ctypes as C
import ctypes.util
import hashlib
import json
import pathlib
import random
import struct
import subprocess
import sys
encoder,lossless,probe=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:4])
out=pathlib.Path(sys.argv[4]).resolve();out.mkdir(parents=True,exist_ok=True)
fixtures=out/"valid";fixtures.mkdir(exist_ok=True)
source=out/"input.bgra";dest=out/"native.tmp"
lib=C.CDLL(ctypes.util.find_library("webp") or "libwebp.so.7")
lib.WebPDecodeBGRA.argtypes=[C.c_void_p,C.c_size_t,C.POINTER(C.c_int),C.POINTER(C.c_int)]
lib.WebPDecodeBGRA.restype=C.c_void_p
lib.WebPFree.argtypes=[C.c_void_p];lib.WebPFree.restype=None
rows=[]
def save():
    (out/"report.json").write_text(json.dumps({"cases":rows},indent=2))
def run(exe,*args):
    return subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=120)
def chunks(raw):
    assert raw[:4]==b"RIFF" and raw[8:12]==b"WEBP"
    p=12;result={}
    while p<len(raw):
        n=struct.unpack_from("<I",raw,p+4)[0]
        assert p+8+n<=len(raw)
        result[raw[p:p+4]]=raw[p+8:p+8+n]
        p+=8+n+(n&1)
    assert p==len(raw)
    return result
def pixels(w,h,texture):
    rng=random.Random(w*313+h+texture*100003)
    data=bytearray()
    for y in range(h):
        for x in range(w):
            if texture==0:a=(x*17+y*9)%256
            elif texture==1:a=(0,255,1,254,32,96,160,224)[(x//3+y//5)%8]
            else:a=rng.randrange(256)
            data.extend(((x*7+y*3)%256,(x*11+y*5)%256,(x*23+y*13)%256,a))
    data[3]=0;data[7]=255
    return bytes(data)
def compare(w,h,texture,profile,pix,lossless_mode=False):
    name=f"{'lossless' if lossless_mode else 'alpha'}-{w}x{h}-t{texture}-p{profile}"
    path=fixtures/(name+".webp")
    row={"name":name,"kind":"lossless" if lossless_mode else "alpha",
         "width":w,"height":h,"texture":texture,"profile":profile}
    if dest.exists():dest.unlink()
    try:
        q=run(lossless if lossless_mode else encoder,w,h,profile,source,path)
        if q.returncode:raise RuntimeError(q.stderr.strip())
        raw=path.read_bytes();parts=chunks(raw)
        row["sha256"]=hashlib.sha256(raw).hexdigest()
        row["size"]=len(raw)
        if lossless_mode:
            assert b"VP8L" in parts and b"ALPH" not in parts
        else:
            assert b"VP8 " in parts and b"ALPH" in parts
            flags=parts[b"ALPH"][0]
            row.update(method=flags&3,filter=(flags>>2)&3,preprocess=(flags>>4)&3,
                       requested_alpha_quality=35 if profile%2 else 100,
                       requested_filter=(profile//2)%3,requested_method=profile//6)
        rw,rh=C.c_int(),C.c_int()
        buf=C.create_string_buffer(raw)
        p=lib.WebPDecodeBGRA(buf,len(raw),C.byref(rw),C.byref(rh))
        if not p:raise RuntimeError("reference decode")
        try:expected=C.string_at(p,rw.value*rh.value*4)
        finally:lib.WebPFree(p)
        assert (rw.value,rh.value)==(w,h)
        changes=sum(a!=b for a,b in zip(expected[3::4],pix[3::4]))
        row["reference_alpha_changed"]=changes
        if lossless_mode:assert expected==pix
        elif profile%2==0:assert changes==0
        q=run(probe,path,dest)
        if q.returncode:raise RuntimeError(q.stderr.strip())
        actual=dest.read_bytes()
        assert actual[:8]==struct.pack("<II",w,h) and len(actual)==len(expected)+8
        actual=actual[8:]
        assert source.read_bytes()==pix and path.read_bytes()==raw
        row.update(alpha_exact=actual[3::4]==expected[3::4],
                   different=sum(a!=b for a,b in zip(actual,expected)),
                   native_sha256=hashlib.sha256(actual).hexdigest(),
                   oracle_sha256=hashlib.sha256(expected).hexdigest(),
                   status="PASS" if actual==expected else "FAIL")
        if actual!=expected:
            i=next(i for i,(a,b) in enumerate(zip(actual,expected)) if a!=b)
            row["first_mismatch"]={"x":i//4%w,"y":i//4//w,"channel":"BGRA"[i%4],
                                   "native":actual[i],"oracle":expected[i]}
    except Exception as exc:
        row.update(status="FAIL",error=str(exc))
    if row["status"]!="PASS":print(row,flush=True)
    rows.append(row);save()
for w,h in ((3,2),(17,19),(65,33),(257,129),(513,257)):
    for texture in range(3):
        pix=pixels(w,h,texture);source.write_bytes(pix)
        for profile in range(12):compare(w,h,texture,profile,pix)
        # 12 exact hidden-RGB VP8L frame-dispatch comparisons.
        if (w,h)!=(513,257):compare(w,h,texture,4,pix,True)
alpha=[r for r in rows if r["kind"]=="alpha"]
loss=[r for r in rows if r["kind"]=="lossless"]
good=sum(r["status"]=="PASS" for r in alpha)
lgood=sum(r["status"]=="PASS" for r in loss)
census={k:dict(collections.Counter(r.get(k,"missing") for r in alpha))
        for k in ("method","filter","preprocess")}
reduced=sum(r.get("reference_alpha_changed",0)>0 for r in alpha)
(out/"report.json").write_text(json.dumps({"cases":rows,"census":census,
    "reference_reduced_cases":reduced,"distinct_sha256":len({r["sha256"] for r in rows if "sha256" in r})},indent=2))
print("WebP final alpha census:",census,flush=True)
print(f"WebP final alpha: {good}/180 exact BGRA, {reduced} reference alpha-reduced cases; VP8L frame entry {lgood}/12 exact",flush=True)
for p in (source,dest):
    if p.exists():p.unlink()
assert len(alpha)==180 and good==180 and len(loss)==12 and lgood==12
assert set(census["method"])=={0,1} and set(census["preprocess"])=={0,1} and reduced>0
