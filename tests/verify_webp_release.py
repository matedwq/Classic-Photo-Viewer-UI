"""Final WebP multi-partition pixel gate and repeatable performance baseline."""
import ctypes as C
import ctypes.util
import hashlib
import json
import pathlib
import random
import statistics
import struct
import subprocess
import sys
import time
encoder,header,probe,bench,build,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:7])
out.mkdir(parents=True,exist_ok=True)
fixtures=out/"valid";fixtures.mkdir(exist_ok=True)
source=out/"input.bgra";dest=out/"native.tmp"
lib=C.CDLL(ctypes.util.find_library("webp") or "libwebp.so.7")
lib.WebPDecodeBGRA.argtypes=[C.c_void_p,C.c_size_t,C.POINTER(C.c_int),C.POINTER(C.c_int)]
lib.WebPDecodeBGRA.restype=C.c_void_p
lib.WebPFree.argtypes=[C.c_void_p];lib.WebPFree.restype=None
rows=[];perf=[]
def save():
    (out/"report.json").write_text(json.dumps({"partitions":rows,"performance":perf},indent=2))
def run(exe,*args):
    q=subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=180)
    if q.returncode:raise RuntimeError(str(exe.name)+": "+q.stderr)
    return q.stdout
def pixels(w,h,t):
    rng=random.Random(w*911+h+t*100003)
    b=bytearray()
    for y in range(h):
        for x in range(w):
            if t==0:c=(x*7+y*3,x*11+y*17,x*19+y*5)
            elif t==1:c=((x//8+y//8)*73,x*3+y*5,255-(x*13^y*17))
            else:
                n=rng.randrange(256);c=(n+x*3,n//2+y*5,n//3+x*7)
            b.extend((c[0]&255,c[1]&255,c[2]&255,255))
    return b
def reference(raw,w,h):
    buf=C.create_string_buffer(raw);rw,rh=C.c_int(),C.c_int()
    p=lib.WebPDecodeBGRA(buf,len(raw),C.byref(rw),C.byref(rh))
    if not p:raise RuntimeError("reference decode")
    try:
        assert (rw.value,rh.value)==(w,h)
        return C.string_at(p,w*h*4)
    finally:lib.WebPFree(p)
def compare(w,h,t,profile,large=False):
    name=f"{w}x{h}-t{t}-p{profile}";path=fixtures/(name+".webp")
    row={"name":name,"requested_partitions":1<<profile}
    try:
        pix=pixels(w,h,t);source.write_bytes(pix)
        run(encoder,w,h,profile,source,path)
        raw=path.read_bytes()
        v=list(map(int,run(header,path).splitlines()[0].split()))
        assert len(v)==20 and v[:2]==[w,h]
        row.update(partitions=v[19],sha256=hashlib.sha256(raw).hexdigest(),bytes=len(raw))
        assert v[19]==1<<profile
        if dest.exists():dest.unlink()
        run(probe,path,dest);actual=dest.read_bytes()
        expected=struct.pack("<II",w,h)+reference(raw,w,h)
        row["different_bytes"]=sum(a!=b for a,b in zip(actual,expected))
        assert path.read_bytes()==raw and source.read_bytes()==pix
        assert actual==expected
        row["status"]="PASS"
    except Exception as e:row.update(status="FAIL",error=str(e))
    if row["status"]!="PASS":print(row,flush=True)
    rows.append(row);save()
    return path
def benchmark(path):
    raw=path.read_bytes();row={"name":str(path.relative_to(build)),"bytes":len(raw)}
    try:
        w,h,ms,rss,checksum=run(bench,path).split()
        w,h=int(w),int(h)
        ref=reference(raw,w,h)
        v=14695981039346656037
        for c in ref:v=((v^c)*1099511628211)&0xffffffffffffffff
        assert v==int(checksum) and path.read_bytes()==raw
        samples=[]
        for _ in range(3):
            start=time.perf_counter()
            reference(raw,w,h)
            samples.append((time.perf_counter()-start)*1000)
        row.update(width=w,height=h,native_median_ms=float(ms),native_peak_rss_kib=int(rss),
                   reference_median_ms=statistics.median(samples),status="PASS")
        assert float(ms)>0 and int(rss)>0
    except Exception as e:row.update(status="FAIL",error=str(e))
    print("WebP performance:",row,flush=True)
    perf.append(row);save()
for w,h in ((257,257),(1025,513)):
    for t in range(3):
        for p in (1,2,3):compare(w,h,t,p)
large=compare(1920,1080,0,3,True)
for p in [fixtures/"257x257-t0-p1.webp",fixtures/"1025x513-t2-p3.webp",large,
          build/"webp-alpha-final/valid/lossless-257x129-t0-p4.webp",
          build/"webp-alpha-final/valid/alpha-513x257-t0-p6.webp"]:
    benchmark(p)
for p in (source,dest):
    if p.exists():p.unlink()
good=sum(r["status"]=="PASS" for r in rows)
print(f"WebP release multi-partition: {good}/19 exact BGRA; 2/4/8 token partitions required; performance {sum(r['status']=='PASS' for r in perf)}/5",flush=True)
assert len(rows)==19 and good==19 and len(perf)==5 and all(r["status"]=="PASS" for r in perf)
