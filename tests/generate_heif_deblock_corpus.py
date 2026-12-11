"""Generate separate lossy HEIC corpus with explicit QP, not the old regression fixtures."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
from heif_direct_main10 import encode_main10
oracle,probe,x265,out=map(lambda x:Path(x).resolve(),sys.argv[1:5])
sao_mode=len(sys.argv)==6 and sys.argv[5]=="sao"
crop_mode=len(sys.argv)==6 and sys.argv[5]=="crop"
assert len(sys.argv)==5 or sao_mode or crop_mode
out.mkdir(parents=True,exist_ok=True)
rows=[]
for w,h in (((66,70),(130,98)) if crop_mode else ((64,64),(128,96))):
    for depth in (8,10):
        for qp in ((32,) if crop_mode else (22,32,42)):
            for pattern in ((2,3,4) if sao_mode else (2,3)):
                name=f"{w}x{h}-d{depth}-qp{qp}-p{pattern}"
                path=out/(name+".heic")
                row=dict(name=name,width=w,height=h,depth=depth,requested_qp=qp,alpha=0,pattern=pattern,status="FAIL")
                try:
                    if depth==10 or sao_mode or crop_mode:
                        row["encoder"]="direct-x265-main10" if depth==10 else "direct-x265-main"
                        row["encoder_args"]=encode_main10(x265,path,w,h,qp,pattern,depth,sao_mode or crop_mode)
                        mode="inspect"
                    else:
                        row["encoder"]="libheif-x265-mainstillpicture"
                        mode=str(qp)
                    ref=subprocess.run([str(oracle),str(path),str(w),str(h),str(depth),"0",str(pattern),mode],capture_output=True,text=True,timeout=120,check=True)
                    v=list(map(int,ref.stdout.split()))
                    assert len(v)==6 and v[3]==depth and v[5]==0
                    raw=path.read_bytes()
                    # Only generated fixture files are inspected here; verify
                    # the real encoder's hvcC profile before claiming coverage.
                    assert raw.count(b"hvcC")==1,"unexpected config count"
                    offset=raw.index(b"hvcC")
                    size=int.from_bytes(raw[offset-4:offset],"big")
                    assert 31<=size<=len(raw)-(offset-4)
                    hv=raw[offset+4:offset+size-4]
                    assert hv[0]==1 and len(hv)>=23
                    profile=hv[1]&31
                    compatibility=int.from_bytes(hv[2:6],"big")
                    row.update(sha256=hashlib.sha256(raw).hexdigest(),bytes=len(raw),reference=v,
                               profile=profile,compatibility=compatibility)
                    # Record without stopping the corpus here: the mandatory
                    # independent picture gate also checks actual SPS scope.
                    row["expected_profile"]=(1 if sao_mode or crop_mode else 3) if depth==8 else 2
                    assert profile==row["expected_profile"],("unexpected emitted profile",profile)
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
assert len(rows)==(8 if crop_mode else 36 if sao_mode else 24) and all(r["status"]=="PASS" for r in rows)
