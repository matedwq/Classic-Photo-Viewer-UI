"""Generate separate lossy HEIC corpus with explicit QP, not the old regression fixtures."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
oracle,probe,out=map(lambda x:Path(x).resolve(),sys.argv[1:])
out.mkdir(parents=True,exist_ok=True)
rows=[]
for w,h in ((64,64),(128,96)):
    for depth in (8,10):
        for qp in (22,32,42):
            for pattern in (2,3):
                name=f"{w}x{h}-d{depth}-qp{qp}-p{pattern}"
                path=out/(name+".heic")
                row=dict(name=name,width=w,height=h,depth=depth,requested_qp=qp,alpha=0,pattern=pattern,status="FAIL")
                try:
                    ref=subprocess.run([str(oracle),str(path),str(w),str(h),str(depth),"0",str(pattern),str(qp)],capture_output=True,text=True,timeout=120,check=True)
                    v=list(map(int,ref.stdout.split()))
                    assert len(v)==6 and v[3]==depth and v[5]==0
                    raw=path.read_bytes()
                    row.update(sha256=hashlib.sha256(raw).hexdigest(),bytes=len(raw),reference=v)
                    native=subprocess.run([str(probe),str(path)],capture_output=True,text=True,timeout=120,check=True)
                    got=list(map(int,native.stdout.split()))
                    assert len(got)==7 and got[:6]==v and got[6]==1,(got,v)
                    assert path.read_bytes()==raw
                    row["status"]="PASS"
                except Exception as e:
                    row["error"]=str(e)
                    if isinstance(e,subprocess.CalledProcessError):row["stderr"]=e.stderr[-3000:]
                rows.append(row)
                (out/"report.json").write_text(json.dumps(rows,indent=2)+"\n")
                print("HEIF lossy deblock fixture:",row,flush=True)
assert len(rows)==24 and all(r["status"]=="PASS" for r in rows)
