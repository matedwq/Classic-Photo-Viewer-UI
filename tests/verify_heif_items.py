"""Independent HEIF item/extent fixture assembly; not HEVC pixel decoding."""
import hashlib
import json
import pathlib
import struct
import subprocess
import sys
probe=pathlib.Path(sys.argv[1]).resolve();out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
def be(v,n):return v.to_bytes(n,"big")
def cc(s):return int.from_bytes(s,"big")
def box(t,d,wide=False):
    return (be(1,4)+t+be(16+len(d),8) if wide else be(8+len(d),4)+t)+d
def full(v,flags=0):return be(v,1)+be(flags,3)
def fixture(v,method,wide,variant,defect=""):
    # v=0,1,2 for iloc; v2 exercises 32-bit item IDs.
    ids=[70001,70005] if v==2 else [7,12]
    idw=4 if v==2 else 2
    w=8 if wide else 4
    ft=box(b"ftyp",b"heic"+be(0,4)+b"mif1")
    raw=bytes(range(64));md=box(b"mdat",raw,wide)
    origin=len(ft)+(16 if wide else 8)
    primary=ids[0] if defect!="unknown-primary" else ids[1]+10
    pit=box(b"pitm",full(v==2)+be(primary,idw))
    def info(i,t,hidden):
        return box(b"infe",full(3 if v==2 else 2,hidden)+be(i,idw)+be(1 if defect=="protected" else 0,2)+t+b"name\0"+(b"image/jpeg\0gzip\0" if t==b"mime" else b""),wide)
    entries=info(ids[1],b"mime",1)+info(ids[0] if defect!="duplicate-id" else ids[1],b"hvc1",int(defect=="hidden-primary"))
    inf=box(b"iinf",full(v==2)+be(3 if defect=="count" else 2,4 if v==2 else 2)+entries)
    loc=full(v)+bytes([(w<<4)|(0 if defect=="implicit" else w),(w<<4)|(w if v else 0)])+be(2,4 if v==2 else 2)
    expected=[]
    for j,i in enumerate(ids):
        ident=ids[0] if defect=="duplicate-location" else i+100 if defect=="unknown-location" else i
        loc+=be(ident,idw)
        if v:loc+=be(2 if defect=="method2" else method,2)
        loc+=be(1 if defect=="external" else 0,2)
        base=5 if method else origin+5
        if defect=="overflow" and wide:base=2**64-1
        loc+=be(base,w)+be(2,2)
        ranges=[]
        for k,(off,n) in enumerate(((j+variant,3),(12+j,4))):
            if v:loc+=be(k+1,w)
            if defect=="range":off=2**(w*8)-1
            if defect=="zero":n=0
            loc+=be(off,w)
            if defect!="implicit":loc+=be(n,w)
            ranges.extend([base+off,n])
        expected.append([i,cc(b"hvc1" if j==0 else b"mime"),j,1,method,7,2,*ranges])
    il=box(b"iloc",loc[:-1] if defect=="truncate" else loc)
    pre=full(0)+pit+inf+il
    if defect=="duplicate-pitm":pre+=pit
    idat=box(b"idat",raw,wide) if method and defect!="missing-idat" else b""
    if method:
        origin=len(ft)+len(md)+8+len(pre)+(16 if wide else 8)
        for row in expected:
            for k in (7,9):row[k]+=origin
    data=ft+md+box(b"meta",pre+idat)
    return data,[[primary,2],*expected]
rows=[]
def run(raw,expected,name,valid):
    path=out/(name+".heif");path.write_bytes(raw)
    q=subprocess.run([str(probe),str(path)],capture_output=True,text=True,timeout=30)
    row={"name":name,"kind":"valid" if valid else "invalid","sha256":hashlib.sha256(raw).hexdigest()}
    try:
        if valid:
            assert q.returncode==0,q.stderr
            actual=[list(map(int,l.split())) for l in q.stdout.splitlines()]
            assert actual==expected,(actual,expected)
        else:assert q.returncode==1 and not q.stdout,(q.returncode,q.stdout)
        assert path.read_bytes()==raw
        row["status"]="PASS"
    except Exception as e:row.update(status="FAIL",error=str(e))
    if row["status"]!="PASS":print(row,flush=True)
    rows.append(row);(out/"report.json").write_text(json.dumps(rows,indent=2))
for v,method in ((0,0),(1,0),(1,1),(2,0),(2,1)):
    for wide in (False,True):
        for variant in range(4):
            raw,exp=fixture(v,method,wide,variant)
            run(raw,exp,f"valid-{v}-{method}-{int(wide)}-{variant}",True)
for variant in range(4):
    for defect in ("unknown-primary","protected","duplicate-id","hidden-primary","count","duplicate-location","unknown-location","method2","external","overflow","range","zero","implicit","truncate","duplicate-pitm","missing-idat"):
        raw,exp=fixture(2,1,True,variant,defect)
        run(raw,exp,f"bad-{variant}-{defect}",False)
good=sum(r["kind"]=="valid" and r["status"]=="PASS" for r in rows)
bad=sum(r["kind"]=="invalid" and r["status"]=="PASS" for r in rows)
print(f"HEIF items oracle: {good}/40 exact IDs and ordered extents; {bad}/64 malformed/unsupported rejected",flush=True)
assert len(rows)==104 and good==40 and bad==64
