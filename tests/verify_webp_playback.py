"""Repeated playback gate against independent libwebpdemux canvas/timestamps."""
import hashlib
import json
import pathlib
import struct
import subprocess
import sys
native,oracle,fixtures,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:5])
out.mkdir(parents=True,exist_ok=True)
rows=[]
for path in sorted(fixtures.glob("animation-*.webp")):
    raw=path.read_bytes()
    row={"name":path.name,"source_sha256":hashlib.sha256(raw).hexdigest()}
    try:
        files=[out/"native.tmp",out/"reference.tmp"]
        for exe,dest in zip((native,oracle),files):
            if dest.exists():dest.unlink()
            q=subprocess.run([str(exe),str(path),str(dest)],capture_output=True,text=True,timeout=60)
            if q.returncode:raise RuntimeError(str(exe.name)+": "+q.stderr)
        actual,reference=(p.read_bytes() for p in files)
        w,h,loop,n=struct.unpack_from("<4I",reference)
        stride=w*h*4+8
        assert n==5 and len(reference)==20+n*stride
        assert path.read_bytes()==raw
        frames=[];previous=0
        for i in range(n):
            start=20+i*stride
            end=struct.unpack_from("<Q",reference,start)[0]
            frames.append((max(10,end-previous),reference[start+8:start+stride]))
            previous=end
        plays=min(loop,3) if loop else 3
        done=bool(loop and loop<=3)
        expected=bytearray(struct.pack("<4I",w,h,loop,n))
        for play in range(plays):
            for i,(delay,pixels) in enumerate(frames):
                expected.extend(struct.pack("<3I",i,delay,play))
                expected.extend(pixels)
        expected.extend(struct.pack("<4I",plays*n,n-1 if done else 0,plays,int(done)))
        row.update(frames=plays*n,plays=plays,loop=loop,finished=done,
                   native_sha256=hashlib.sha256(actual).hexdigest(),
                   oracle_sha256=hashlib.sha256(expected).hexdigest(),
                   status="PASS" if actual==expected else "FAIL")
        if actual!=expected:
            row["first_offset"]=next((i for i,(a,b) in enumerate(zip(actual,expected)) if a!=b),min(len(actual),len(expected)))
    except Exception as e:row.update(status="FAIL",error=str(e))
    if row["status"]!="PASS":print(row,flush=True)
    rows.append(row)
    (out/"report.json").write_text(json.dumps(rows,indent=2))
for name in ("native.tmp","reference.tmp"):
    p=out/name
    if p.exists():p.unlink()
good=sum(r["status"]=="PASS" for r in rows)
frames=sum(r["frames"] for r in rows if r["status"]=="PASS")
print(f"WebP playback oracle: {good}/12 animations, {frames}/135 displayed canvases/delays/loop state exact",flush=True)
assert len(rows)==12 and good==12 and frames==135
