"""Real independent libwebp encoder -> native decoder, exact BGRA qualification.
All fixture generation is deterministic; no external production codec dependency.
"""
import ctypes as C
import ctypes.util
import hashlib
import json
import pathlib
import random
import struct
import subprocess
import sys
import time
probe=pathlib.Path(sys.argv[1]).resolve()
encoder=pathlib.Path(sys.argv[2]).resolve()
out=pathlib.Path(sys.argv[3]);out.mkdir(parents=True,exist_ok=True)
lib=C.CDLL(ctypes.util.find_library("webp") or "libwebp.so.7")
lib.WebPDecodeBGRA.argtypes=[C.c_void_p,C.c_size_t,C.POINTER(C.c_int),C.POINTER(C.c_int)]
lib.WebPDecodeBGRA.restype=C.c_void_p
lib.WebPFree.argtypes=[C.c_void_p];lib.WebPFree.restype=None
lib.WebPGetDecoderVersion.restype=C.c_int
def sha(b):return hashlib.sha256(b).hexdigest()
def ref(raw,w,h):
    buf=C.create_string_buffer(raw);x=C.c_int();y=C.c_int()
    ptr=lib.WebPDecodeBGRA(buf,len(raw),C.byref(x),C.byref(y))
    if not ptr:raise RuntimeError("independent decoder rejected encoded fixture")
    try:
        assert (x.value,y.value)==(w,h)
        return C.string_at(ptr,w*h*4)
    finally:lib.WebPFree(ptr)
patterns=("constant","gradient","palette","noise","repeated","photo_like")
def pixels(w,h,kind,alpha):
    rng=random.Random(12345+w*101+h*17+patterns.index(kind)*991+alpha)
    p=bytearray(w*h*4)
    palette=[(0,0,0),(255,255,255),(255,0,0),(0,255,0),(0,0,255),
             (17,99,201),(201,27,49),(17,99,200),(127,128,129)]
    for y in range(h):
        for x in range(w):
            if kind=="constant":rgb=(19,93,211)
            elif kind=="gradient":rgb=((x*7+y*3)&255,(x*3+y*5)&255,(x+y*11)&255)
            elif kind=="palette":rgb=palette[(x//3+y//5)%len(palette)]
            elif kind=="noise":rgb=(rng.randrange(256),rng.randrange(256),rng.randrange(256))
            elif kind=="repeated":rgb=(((x%23)*9+(y%7)*13)&255,((x%23)*3+(y%7)*29)&255,((x%23)*7+(y%7)*17)&255)
            else:
                # Smooth regions, fine texture and correlated RGB; synthetic, not a real photograph.
                v=(x*170//max(w-1,1)+y*71//max(h-1,1)+rng.randrange(12))&255
                rgb=(max(0,v-19),v,min(255,v+23+((x*y)%17)))
            a=255
            if alpha:
                if kind=="constant":a=0
                elif kind=="palette":a=(0,1,127,128,255)[(x//3+y//5)%5]
                elif kind=="noise":a=rng.randrange(256)
                else:a=0 if (x+y)%7==0 else (x*17+y*31)&255
            i=4*(y*w+x);p[i:i+4]=bytes((*rgb,a))
    return bytes(p)
def info(raw):
    p=12
    while p+8<=len(raw):
        name=raw[p:p+4];n=struct.unpack_from("<I",raw,p+4)[0];at=p+8
        if name==b"VP8L":
            assert n>=6 and at+n<=len(raw) and raw[at]==0x2f
            return at,n
        p=at+n+(n&1)
    raise RuntimeError("missing VP8L")
report={"libwebp_decoder_version":lib.WebPGetDecoderVersion(),"cases":[],"malformed":[]}
raw_path=out/"source.tmp";decoded_path=out/"pixels.tmp"
def write_report():
    (out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
def check(w,h,kind,alpha,preset):
    name=f"{w}x{h}-{kind}-a{int(alpha)}-p{preset}"
    path=out/(name+".webp")
    row={"file":path.name,"width":w,"height":h,"kind":kind,"alpha":alpha,"preset":preset}
    try:
        expected=pixels(w,h,kind,alpha);raw_path.write_bytes(expected)
        subprocess.run([str(encoder),str(w),str(h),str(preset),str(raw_path),str(path)],check=True,timeout=60)
        raw=path.read_bytes();row["sha256"]=sha(raw);row["bytes"]=len(raw)
        at,n=info(raw);row["vp8l_payload_bytes"]=n
        row["first_transform"]=None if not raw[at+5]&1 else (raw[at+5]>>1)&3
        oracle=ref(raw,w,h)
        if oracle!=expected:raise RuntimeError("reference round-trip differs from exact source")
        row["bgra_sha256"]=sha(oracle)
        if decoded_path.exists():decoded_path.unlink()
        t=time.monotonic()
        result=subprocess.run([str(probe),str(path),str(decoded_path)],capture_output=True,text=True,timeout=60)
        row["probe_ms"]=round((time.monotonic()-t)*1000,3)
        if result.returncode:raise RuntimeError("native rejected: "+result.stderr.strip())
        decoded=decoded_path.read_bytes()
        header=struct.pack("<II",w,h)
        if decoded!=header+oracle:
            mismatch=next((i for i,(a,b) in enumerate(zip(decoded,header+oracle)) if a!=b),min(len(decoded),len(header+oracle)))
            raise RuntimeError(f"native BGRA mismatch at byte {mismatch}; actual length {len(decoded)}")
        if sha(path.read_bytes())!=row["sha256"] or raw_path.read_bytes()!=expected:
            raise RuntimeError("source changed")
        row["status"]="PASS"
    except Exception as exc:
        row["status"]="FAIL";row["error"]=str(exc)
        print(name,row["error"],flush=True)
    finally:
        report["cases"].append(row);write_report()
for w,h in ((1,1),(1,37),(37,1),(17,19),(65,33),(257,129)):
    for kind in patterns:
        for alpha in (False,True):
            for preset in (0,4,9):check(w,h,kind,alpha,preset)
for kind in ("gradient","palette","photo_like"):
    for alpha in (False,True):
        for preset in (0,6):check(1025,513,kind,alpha,preset)
assert len(report["cases"])==228
# Deterministic malformed cases from real encoded streams. No arbitrary mutation
# is assumed invalid merely because it differs; choose explicit structural violations.
# Use one distinct source per selected pattern.
seeds=[r for r in report["cases"] if r["width"]==65 and r["height"]==33 and r["alpha"] and r["preset"]==4 and "sha256" in r]
for row in seeds:
    raw=(out/row["file"]).read_bytes();at,n=info(raw)
    invalid={}
    for cut in (0,1,11,12,len(raw)//2,len(raw)-1):
        invalid[f"truncated-{cut}"]=raw[:cut]
    for field,pos,value in (("vp8l-signature",at,0),("version",at+4,raw[at+4]|0x20)):
        b=bytearray(raw);b[pos]=value;invalid[field]=bytes(b)
    b=bytearray(raw);struct.pack_into("<I",b,at-4,0xffffffff);invalid["oversize-chunk"]=bytes(b)
    b=bytearray(raw);struct.pack_into("<I",b,4,len(raw));invalid["wrong-riff-size"]=bytes(b)
    for name,data in invalid.items():
        path=out/(row["file"]+"."+name+".invalid");path.write_bytes(data)
        if decoded_path.exists():decoded_path.unlink()
        result=subprocess.run([str(probe),str(path),str(decoded_path)],capture_output=True,text=True,timeout=30)
        ok=result.returncode==1 and not decoded_path.exists() and path.read_bytes()==data
        report["malformed"].append({"file":path.name,"status":"PASS" if ok else "FAIL","sha256":sha(data),"returncode":result.returncode})
        if not ok:print("malformed accepted or abnormal exit:",path.name,result.returncode,flush=True)
        write_report()
for path in (raw_path,decoded_path):
    if path.exists():path.unlink()
good=sum(r["status"]=="PASS" for r in report["cases"])
bad=sum(r["status"]=="PASS" for r in report["malformed"])
report["valid_pass"]=good;report["invalid_rejected"]=bad
report["first_transform_census"]={str(k):sum(r.get("first_transform")==k for r in report["cases"] if "first_transform" in r) for k in (None,0,1,2,3)}
write_report()
print(f"VP8L full encoder oracle: {good}/228 exact BGRA; malformed {bad}/60 rejected; first transform census {report['first_transform_census']}",flush=True)
assert good==228 and len(report["malformed"])==60 and bad==60
