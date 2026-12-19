"""Direct HEIF integration: real encoded inputs, independent raster mutations.
Baseline already independently qualified by FFmpeg+H.273 in previous gate.
"""
import hashlib
import json
import pathlib
import subprocess
import sys
from hevc_color_reference import bgra
from heif_direct_main10 import wrap_main10,be
native,baseline,corpus,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:])
out.mkdir(parents=True,exist_ok=True)
def run(exe,p):
    return subprocess.run([str(exe),str(p)],text=True,capture_output=True,timeout=90)
def read_bgra(p,e):
    q=run(baseline,p);q.check_returncode()
    ls=q.stdout.splitlines()
    assert len(ls)==5 and ls[0].startswith("ITEM 1 ") and ls[-1]=="END 1"
    planes={}
    for line in ls[1:-1]:
        c,w,h,*v=map(int,line.split()[1:])
        assert len(v)==w*h
        planes[c]=w,h,v
    w,h=e["width"],e["height"]
    assert planes[0][:2]==(w,h)
    v=bgra(planes,e["depth"],e["matrix"],e["full_range"],e["location"],True,e["primaries"],e["transfer"])
    assert len(v)==w*h*4 and all(0<=x<=255 for x in v)
    return [[tuple(v[4*(y*w+x):4*(y*w+x+1)]) for x in range(w)] for y in range(h)]
def pack(p):return [len(p[0]),len(p),*[v for row in p for pixel in row for v in pixel]]
def aperture(w,h):
    # x=2,y=2, width=w-6,height=h-8; signed offset=-1,-2.
    return (b"clap",b"".join(be(v&0xffffffff,4) for v in (w-6,1,h-8,1,-1,1,-2,1)),True)
def rot(n):return (b"irot",bytes([n]),True)
def mir(n):return (b"imir",bytes([n]),True)
rows=[];positive=negative=0;pixels=0
def save(status):
    (out/"report.json").write_text(json.dumps(dict(status=status,positive=positive,negative=negative,pixels=pixels,items=rows),indent=2))
entries=json.loads((corpus/"report.json").read_text())
assert len(entries)==24 and all(e["status"]=="PASS" for e in entries)
for e in entries:
    src=corpus/(e["name"]+".heic");raw=src.read_bytes()
    assert hashlib.sha256(raw).hexdigest()==e["sha256"]
    w,h,d=e["width"],e["height"],e["depth"]
    stream=src.with_suffix(".hevc").read_bytes()
    base=read_bgra(src,e)
    c=(b"colr",b"nclx"+be(e["primaries"],2)+be(e["transfer"],2)+be(e["matrix"],2)+bytes([128*e["full_range"]]),True)
    wrong=(b"colr",b"nclx"+be(e["primaries"],2)+be(e["transfer"],2)+be(6 if e["matrix"]==1 else 1,2)+bytes([128*e["full_range"]]),True)
    # Crop then CCW then left-right; second order mirror then CCW.
    cut=[row[2:w-4] for row in base[2:h-6]]
    a=[list(row)[::-1] for row in list(zip(*cut))[::-1]]
    b=[list(row) for row in zip(*base[::-1])][::-1]
    cases=[("original",None,base,0),
           ("crop-rotate-mirror",[c,aperture(w,h),rot(1),mir(1),(b"zzzz",b"ignored",False)],a,0),
           ("mirror-rotate",[c,mir(0),rot(1)],b,0),
           ("unknown-essential",[(b"zzzz",b"unknown",True)],None,3),
           ("nclx-conflict",[wrong],None,3),
           ("duplicate-nclx",[c,c],None,1),
           ("duplicate-rotation",[rot(1),rot(2)],None,1),
           ("nonsquare-pasp",[(b"pasp",be(2,4)+be(1,4),True)],None,3),
           ("bad-pixi",[(b"pixi",bytes([0,0,0,0,3,8,8,8]),True)],None,1),
           ("icc",[(b"colr",b"prof"+bytes(128),False)],None,3),
           ("invalid-irot",[(b"irot",bytes([4]),True)],None,1)]
    for name,props,want,code in cases:
        p=src if props is None else out/(e["name"]+"-"+name+".heic")
        if props is not None:p.write_bytes(wrap_main10(stream,w,h,d,props))
        before=p.read_bytes();row=dict(file=p.name,case=name,expected_exit=code,status="FAIL")
        try:
            q=run(native,p);row["exit"]=q.returncode
            assert q.returncode==code,q.stderr[-1000:]
            if code==0:
                actual=list(map(int,q.stdout.split()));expect=pack(want)
                if actual!=expect:
                    i=next((i for i,(x,y) in enumerate(zip(actual,expect)) if x!=y),None)
                    row["first_difference"]=i
                    raise AssertionError("BGRA mismatch")
                pixels+=len(want)*len(want[0]);positive+=1
            else:
                assert not q.stdout.strip() and q.stderr.strip()
                negative+=1
            assert p.read_bytes()==before
            row["status"]="PASS"
        except Exception as ex:row["error"]=str(ex)
        rows.append(row);print("HEIF direct:",row,flush=True);save("IN_PROGRESS")
    assert src.read_bytes()==raw
status="PASS" if positive==72 and negative==192 and all(r["status"]=="PASS" for r in rows) else "FAIL"
save(status)
print(f"HEIF independent direct integration: {positive}/72 positive / {negative}/192 negative / {pixels} pixels {status}",flush=True)
if status!="PASS":raise SystemExit(1)
