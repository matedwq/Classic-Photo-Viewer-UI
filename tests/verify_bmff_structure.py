"""Independent fixture writer with expected byte ranges, not a HEIF image oracle."""
import hashlib
import json
import pathlib
import struct
import subprocess
import sys
probe=pathlib.Path(sys.argv[1]).resolve()
out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
def u32(n):return struct.pack(">I",n)
def u64(n):return struct.pack(">Q",n)
def cc(s):return int.from_bytes(s,"big")
def box(t,p,mode=0,uid=b""):
    h=8+(8 if mode==1 else 0)+len(uid)
    return (u32(1 if mode==1 else 0 if mode==2 else h+len(p))+t+
            (u64(h+len(p)) if mode==1 else b"")+uid+p)
def entry(level,t,p,mode,offset,uid=b""):
    h=8+(8 if mode==1 else 0)+len(uid)
    return [level,cc(t),offset,h+len(p),offset+h,len(p),bool(uid),*uid]
def ftyp(major,brands,mode=0):
    return box(b"ftyp",major+u32(17)+b"".join(brands),mode)
def run(path):
    return subprocess.run([str(probe),str(path)],capture_output=True,text=True,timeout=30)
rows=[]
def save():
    (out/"report.json").write_text(json.dumps(rows,indent=2))
profiles=[
 (b"heic",[b"mif1"],[1,1,0,0]),(b"mif1",[b"heix"],[1,1,0,0]),
 (b"hevc",[b"msf1"],[1,1,0,1]),(b"avif",[b"mif1"],[1,0,1,0]),
 (b"avis",[b"msf1"],[1,0,1,1]),(b"mif1",[b"miaf"],[1,0,0,0]),
 (b"isom",[b"mp41"],[0,0,0,0]),(b"mif1",[b"heic",b"avif"],[1,1,1,0])]
for k,(major,brands,flags) in enumerate(profiles):
    for mode in range(2):
        for variant in range(3):
            data=bytearray();expected=[];children=[]
            def add(t,p,m=0,uid=b""):
                expected.append(entry(0,t,p,m,len(data),uid));data.extend(box(t,p,m,uid))
            p=major+u32(17)+b"".join(brands)
            if variant==2:add(b"free",b"lead")
            add(b"ftyp",p,mode)
            uid=bytes(range(16));add(b"uuid",b"uuid-payload",mode,uid)
            meta=bytearray(b"\0"*4);base=len(data)+8+8*mode
            for t,p,m in [(b"hdlr",b"\0"*24,0),(b"pitm",b"\0"*5+b"\1",mode),(b"iprp",b"unknown",0),(b"idat",bytes(range(13)),mode)]:
                children.append(entry(1,t,p,m,base+len(meta)));meta.extend(box(t,p,m))
            if variant!=1:add(b"meta",bytes(meta),mode)
            else:children=[]
            add(b"mdat",bytes(range(31)),2 if variant==2 else mode)
            name=f"valid-{k}-{mode}-{variant}.bmff";path=out/name;raw=bytes(data);path.write_bytes(raw)
            q=run(path);row={"name":name,"kind":"valid","sha256":hashlib.sha256(raw).hexdigest()}
            try:
                assert q.returncode==0,q.stderr
                actual=[list(map(int,l.split())) for l in q.stdout.splitlines()]
                assert actual==[[cc(major),17,*flags,len(brands),*map(cc,brands)],*expected,*children]
                assert path.read_bytes()==raw
                row["status"]="PASS"
            except Exception as e:row.update(status="FAIL",error=str(e),stdout=q.stdout[:500])
            rows.append(row);save()
base=ftyp(b"heic",[b"mif1"])
for k in range(4):
    pad=box(b"free",bytes([k])*k)
    prefix=base+pad
    cases=[b"",prefix+b"x",prefix+u32(7)+b"free",prefix+u32(1)+b"free",
           prefix+u32(1)+b"free"+u64(15),prefix+u32(1)+b"free"+u64(2**64-1),
           prefix+u32(8)+b"uuid",prefix+box(b"meta",b"\0"*3),
           prefix+box(b"meta",b"\1\0\0\0"),
           prefix+box(b"meta",b"\0"*4+u32(0)+b"free"),
           prefix+box(b"meta",b"\0"*4+u32(30)+b"free"),
           prefix+base, prefix+box(b"meta",b"\0"*4)*2,
           box(b"ftyp",b"heic"+u32(0)+b"x"),
           box(b"ftyp",b"heic"+u32(0)+b"mif1"*4097),
           box(b"mdat",b"no ftyp")]
    for i,raw in enumerate(cases):
        path=out/f"bad-{k}-{i}.bmff";path.write_bytes(raw);q=run(path)
        ok=q.returncode==1 and not q.stdout and path.read_bytes()==raw
        rows.append({"name":path.name,"kind":"invalid","status":"PASS" if ok else "FAIL","error":q.stderr.strip()});save()
good=sum(r["kind"]=="valid" and r["status"]=="PASS" for r in rows)
bad=sum(r["kind"]=="invalid" and r["status"]=="PASS" for r in rows)
print(f"BMFF structure oracle: {good}/48 exact indexes and brands; {bad}/64 malformed rejected",flush=True)
assert len(rows)==112 and good==48 and bad==64
