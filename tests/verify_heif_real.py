"""Actual HEIC files from independent libheif/x265; compare primary metadata and sample framing."""
import hashlib
import json
import pathlib
import subprocess
import sys
oracle,probe,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:4])
out.mkdir(parents=True,exist_ok=True)
rows=[]
def run(exe,*args):
    return subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=120)
def save():
    (out/"report.json").write_text(json.dumps(rows,indent=2))
sizes=((64,64),(96,80),(192,128)) if len(sys.argv)==4 else ((66,70),(130,98),(320,240))
assert len(sys.argv)==4 or sys.argv[4]=='extended'
for w,h in sizes:
    for depth in (8,10):
        for alpha in (0,1):
            for pattern in (0,1):
                name=f"{w}x{h}-d{depth}-a{alpha}-p{pattern}";path=out/(name+".heic")
                row=dict(name=name,width=w,height=h,depth=depth,alpha=alpha,pattern=pattern,status="FAIL")
                try:
                    q=run(oracle,path,w,h,depth,alpha,pattern)
                    assert q.returncode==0,q.stderr[-3000:]
                    ref=list(map(int,q.stdout.split()))
                    assert len(ref)==6 and ref[3]==depth and ref[5]==alpha
                    raw=path.read_bytes()
                    row.update(reference=ref,sha256=hashlib.sha256(raw).hexdigest(),bytes=len(raw))
                    p=run(probe,path)
                    assert p.returncode==0,p.stderr
                    got=list(map(int,p.stdout.split()))
                    row["native"]=got
                    assert len(got)==7 and got[:6]==ref and got[6]>=1+alpha,(got,ref)
                    assert path.read_bytes()==raw
                    row["status"]="PASS"
                except Exception as e:row["error"]=str(e)
                print("HEIF real:",row,flush=True);rows.append(row);save()
good=sum(r["status"]=="PASS" for r in rows)
print(f"HEIF real container oracle: {good}/24 actual encoded HEIC, primary metadata + coded NAL framing",flush=True)
assert len(rows)==24 and good==24
