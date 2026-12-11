"""Real Main/Main10 VUI matrix, range and chroma location corpus."""
import hashlib
import json
import pathlib
import subprocess
import sys
from heif_direct_main10 import encode_main10
oracle,probe,x265,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:])
out.mkdir(parents=True,exist_ok=True)
rows=[]
for depth in (8,10):
    for m,(matrix,mname,prim,prname,trc,trname) in enumerate(((6,"smpte170m",6,"smpte170m",6,"smpte170m"),(1,"bt709",1,"bt709",1,"bt709"),(9,"bt2020nc",9,"bt2020",14,"bt2020-10"))):
        for full in (0,1):
            for rep in (0,1):
                loc=(2*m+rep+3*full)%6
                w,h=(64,64) if not rep else (66,70)
                name=f"{w}x{h}-d{depth}-m{matrix}-r{full}-loc{loc}"
                path=out/(name+".heic")
                row=dict(name=name,width=w,height=h,depth=depth,matrix=matrix,full_range=full,location=loc,primaries=prim,transfer=trc,status="FAIL")
                try:
                    args=["--colormatrix",mname,"--colorprim",prname,"--transfer",trname,
                          "--range","full" if full else "limited","--chromaloc",str(loc)]
                    row["encoder_args"]=encode_main10(x265,path,w,h,32,4,depth,True,args)
                    ref=subprocess.run([str(oracle),str(path),str(w),str(h),str(depth),"0","4","inspect"],capture_output=True,text=True,timeout=120,check=True)
                    v=list(map(int,ref.stdout.split()))
                    raw=path.read_bytes()
                    native=subprocess.run([str(probe),str(path)],capture_output=True,text=True,timeout=120,check=True)
                    got=list(map(int,native.stdout.split()))
                    assert v==[1,w,h,depth,depth,0] and got==v+[1],(got,v)
                    assert path.read_bytes()==raw
                    row.update(status="PASS",sha256=hashlib.sha256(raw).hexdigest(),bytes=len(raw))
                except Exception as e:
                    row["error"]=str(e)
                    if isinstance(e,subprocess.CalledProcessError):row["stderr"]=e.stderr[-3000:]
                rows.append(row)
                (out/"report.json").write_text(json.dumps(rows,indent=2)+"\n")
                print("HEIF colour fixture:",row,flush=True)
assert len(rows)==24 and all(r["status"]=="PASS" for r in rows)
