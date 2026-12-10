"""Exact independent libwebpdemux full canvas and cumulative timestamp gate."""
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
        actual,expected=(p.read_bytes() for p in files)
        w,h,loop,n=struct.unpack_from("<4I",expected)
        stride=w*h*4+8
        assert len(expected)==20+n*stride and n==5
        assert path.read_bytes()==raw
        row.update(width=w,height=h,frames=n,loop=loop,
                   native_sha256=hashlib.sha256(actual).hexdigest(),
                   oracle_sha256=hashlib.sha256(expected).hexdigest(),
                   status="PASS" if actual==expected else "FAIL")
        if actual!=expected:
            i=next((i for i,(a,b) in enumerate(zip(actual,expected)) if a!=b),min(len(actual),len(expected)))
            row["first_offset"]=i
            if i>=20:
                j=(i-20)%stride
                row["frame"]=(i-20)//stride
                if j>=8:row.update(x=((j-8)//4)%w,y=((j-8)//4)//w,channel="BGRA"[(j-8)%4])
    except Exception as e:row.update(status="FAIL",error=str(e))
    if row["status"]!="PASS":print(row,flush=True)
    rows.append(row)
    (out/"report.json").write_text(json.dumps(rows,indent=2))
for name in ("native.tmp","reference.tmp"):
    p=out/name
    if p.exists():p.unlink()
good=sum(r["status"]=="PASS" for r in rows)
print(f"WebP canvas oracle: {good}/12 animations, {good*5}/60 full canvases and timestamps exact",flush=True)
assert len(rows)==12 and good==12
