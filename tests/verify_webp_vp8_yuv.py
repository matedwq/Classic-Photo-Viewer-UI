"""Exact unfiltered YUV420 comparison against actual libwebp decoder."""
import ctypes as C
import ctypes.util
import hashlib
import json
import pathlib
import random
import struct
import subprocess
import sys
probe,oracle=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:3])
out=pathlib.Path(sys.argv[3]);out.mkdir(parents=True,exist_ok=True)
filtered=len(sys.argv)>4 and sys.argv[4]=="--filtered"
extra=["--filtered"] if filtered else []
lib=C.CDLL(ctypes.util.find_library("webp") or "libwebp.so.7")
lib.WebPEncodeRGB.argtypes=[C.c_void_p,C.c_int,C.c_int,C.c_int,C.c_float,C.POINTER(C.c_void_p)]
lib.WebPEncodeRGB.restype=C.c_size_t
lib.WebPFree.argtypes=[C.c_void_p];lib.WebPFree.restype=None
report=[]
for w,h in ((1,1),(1,33),(33,1),(17,19),(65,33),(257,129)):
    for quality in (0,25,75,100):
        for texture in range(4):
            rng=random.Random(w*100+h)
            rgb=bytes((50+c*70) if texture==0 else
                      ((x*17+y*31+c*73+x*y*13)&255) if texture==1 else
                      ((x*3+y*5+c*17)&255) if texture==2 else rng.randrange(256)
                      for y in range(h) for x in range(w) for c in range(3))
            buf=C.create_string_buffer(rgb);ptr=C.c_void_p()
            n=lib.WebPEncodeRGB(buf,w,h,w*3,quality,C.byref(ptr));assert n and ptr.value
            try:raw=C.string_at(ptr,n)
            finally:lib.WebPFree(ptr)
            name=f"{w}x{h}-q{quality}-t{texture}";path=out/(name+".webp");path.write_bytes(raw)
            a=out/"native.tmp";b=out/"oracle.tmp"
            for p in (a,b):
                if p.exists():p.unlink()
            row={"name":name,"source_sha256":hashlib.sha256(raw).hexdigest()}
            try:
                for exe,dest in ((oracle,b),(probe,a)):
                    res=subprocess.run([str(exe),str(path),str(dest)]+extra,capture_output=True,text=True,timeout=30)
                    if res.returncode:raise RuntimeError(f"{exe.name}: {res.stderr.strip()}")
                actual,expected=a.read_bytes(),b.read_bytes()
                cw,ch=(w+1)//2,(h+1)//2
                assert expected[:8]==struct.pack("<II",w,h) and len(expected)==8+w*h+2*cw*ch
                assert len(actual)==len(expected) and actual[:8]==expected[:8]
                row["planes"]=[]
                p=8
                for plane,k in (("Y",w*h),("U",cw*ch),("V",cw*ch)):
                    dif=[abs(x-y) for x,y in zip(actual[p:p+k],expected[p:p+k])]
                    row["planes"].append({"plane":plane,"different":sum(bool(d) for d in dif),"max":max(dif),"mean":sum(dif)/k})
                    p+=k
                assert path.read_bytes()==raw
                row["status"]="PASS" if actual==expected else "FAIL"
                if actual!=expected:
                    first=next(i for i,(x,y) in enumerate(zip(actual,expected)) if x!=y)
                    pos=first-8
                    plane,width,height="Y",w,h
                    if pos>=w*h:
                        pos-=w*h;plane,width,height="U",cw,ch
                        if pos>=cw*ch:pos-=cw*ch;plane="V"
                    x,y=pos%width,pos//width
                    row["first_mismatch"]={"offset":first,"plane":plane,"x":x,"y":y,
                        "macroblock_x":x//(16 if plane=="Y" else 8),
                        "macroblock_y":y//(16 if plane=="Y" else 8),
                        "native":actual[first],"oracle":expected[first]}
                    print(name,row["planes"],row["first_mismatch"],flush=True)
            except Exception as ex:
                row["status"]="FAIL";row["error"]=str(ex);print(name,str(ex),flush=True)
            report.append(row)
            (out/"report.json").write_text(json.dumps(report,indent=2))
for p in (out/"native.tmp",out/"oracle.tmp"):
    if p.exists():p.unlink()
good=sum(r["status"]=="PASS" for r in report)
print(f"VP8 {'filtered' if filtered else 'unfiltered'} YUV oracle: {good}/96 exact Y/U/V (loop filter {'enabled' if filtered else 'bypassed'})")
assert len(report)==96 and good==96
