"""Independent struct-based classic TIFF encoder, analytical BGRA reference.
No native encoder or runtime library required. External libtiff/WIC oracle later.
"""
import hashlib
import json
import pathlib
import struct
import subprocess
import sys
probe=pathlib.Path(sys.argv[1]).resolve()
out=pathlib.Path(sys.argv[2])
out.mkdir(parents=True,exist_ok=True)
report={"valid":[],"invalid":[]}
def build(endian,w,h,photo,rows,short_offsets=False,overrides=None):
    spp=3 if photo==2 else 1
    raw=bytes((x*17+y*31+c*73+9)%256 for y in range(h) for x in range(w) for c in range(spp))
    strips=[raw[y*w*spp:min(y+rows,h)*w*spp] for y in range(0,h,rows)]
    pack=lambda fmt,*v:struct.pack(endian+fmt,*v)
    # Put pixel strips before the IFD, in reversed physical order.
    data=bytearray(b"II" if endian=="<" else b"MM")
    data+=pack("HI",42,0)
    offsets=[0]*len(strips)
    for i in reversed(range(len(strips))):
        offsets[i]=len(data);data+=strips[i]
    if len(data)%2:data+=b"\0"
    ifd=len(data)
    data[4:8]=pack("I",ifd)
    tags={256:(4,[w]),257:(4,[h]),258:(3,[8]*spp),259:(3,[1]),262:(3,[photo]),
          273:(3 if short_offsets else 4,offsets),277:(3,[spp]),278:(4,[rows]),
          279:(3 if short_offsets else 4,[len(s) for s in strips]),284:(3,[1])}
    if overrides:
        for tag,val in overrides.items():
            if val is None:tags.pop(tag,None)
            else:tags[tag]=val
    data+=pack("H",len(tags))+b"\0"*(12*len(tags)+4)
    for i,(tag,(typ,vals)) in enumerate(sorted(tags.items())):
        v=pack(("H" if typ==3 else "I")*len(vals),*vals)
        if len(v)>4:
            if len(data)%2:data+=b"\0"
            field=pack("I",len(data));data+=v
        else:field=v.ljust(4,b"\0")
        start=ifd+2+12*i
        data[start:start+12]=pack("HHI",tag,typ,len(vals))+field
    expected=bytearray(struct.pack("<II",w,h))
    for i in range(0,len(raw),spp):
        if spp==3:r,g,b=raw[i:i+3]
        else:r=g=b=raw[i] if photo==1 else 255-raw[i]
        expected+=bytes((b,g,r,255))
    return bytes(data),bytes(expected)
def valid(name,data,expected):
    p=out/(name+".tif");p.write_bytes(data)
    dest=out/"pixels.tmp"
    subprocess.run([str(probe),str(p),str(dest)],check=True,timeout=30)
    assert dest.read_bytes()==expected,name
    dest.unlink()
    report["valid"].append({"name":name,"sha256":hashlib.sha256(expected).hexdigest()})
for endian in ("<",">"):
    for photo in (0,1,2):
        for rows in (1,3,7):
            for short in (False,True):
                name=f"{'II' if endian=='<' else 'MM'}-photo{photo}-rows{rows}-short{int(short)}"
                valid(name,*build(endian,9,7,photo,rows,short))
valid("large-rgb",*build("<",1024,768,2,37))
good,_=build("<",9,7,2,3)
ifd=struct.unpack_from("<I",good,4)[0]
invalid={
    "big-tiff":good[:2]+b"\x2b\0"+good[4:],
    "bad-ifd":good[:4]+b"\xff"*4+good[8:],
    "truncated-ifd":good[:ifd+8],
    "missing-width":build("<",9,7,2,3,overrides={256:None})[0],
    "zero-width":build("<",9,7,2,3,overrides={256:(4,[0])})[0],
    "huge-width":build("<",9,7,2,3,overrides={256:(4,[0xffffffff])})[0],
    "compression":build("<",9,7,2,3,overrides={259:(3,[5])})[0],
    "bits":build("<",9,7,2,3,overrides={258:(3,[8,16,8])})[0],
    "bits-count":build("<",9,7,2,3,overrides={258:(3,[8])})[0],
    "offset":build("<",9,7,2,3,overrides={273:(4,[0xffffffff,8,9])})[0],
    "strip-count":build("<",9,7,2,3,overrides={279:(4,[81,81])})[0],
    "strip-size":build("<",9,7,2,3,overrides={279:(4,[80,81,27])})[0],
    "zero-rows":build("<",9,7,2,3,overrides={278:(4,[0])})[0],
    "planar":build("<",9,7,2,3,overrides={284:(3,[2])})[0],
    "orientation":build("<",9,7,2,3,overrides={274:(3,[9])})[0],
    "tiles":build("<",9,7,2,3,overrides={322:(4,[16])})[0],
    "extra-samples":build("<",9,7,2,3,overrides={338:(3,[2])})[0],
    "mixed-sample-formats":build("<",9,7,2,3,overrides={339:(3,[2,1,2])})[0],
}
for name,data in invalid.items():
    p=out/(name+".invalid");p.write_bytes(data);dest=out/"invalid.tmp"
    proc=subprocess.run([str(probe),str(p),str(dest)],capture_output=True,timeout=15)
    assert proc.returncode==1 and b"invalid or unsupported TIFF" in proc.stderr and not dest.exists(),name
    report["invalid"].append(name)
print(f"Independent classic TIFF encoder: {len(report['valid'])}/37 exact, {len(report['invalid'])}/18 invalid rejected PASS",flush=True)
(out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
