"""Exact rational reference vectors for every supported color configuration."""
import json
import pathlib
import random
import subprocess
import sys
from hevc_color_reference import bgra
native,out=map(pathlib.Path,sys.argv[1:])
out.mkdir(parents=True,exist_ok=True)
rng=random.Random(0x48455643)
rows=[];expected=[];groups={}
for depth in (8,10):
    for matrix in (1,2,5,6,9):
        for full in (0,1):
            for loc in range(6):
                key=f"{depth}:{matrix}:{full}:{loc}"
                groups[key]=0
                for chroma,w,h in ((1,8,6),(1,5,3),(1,1,1),(0,7,5)):
                    planes={}
                    for c in range(3 if chroma else 1):
                        s=2 if c else 1;pw=(w+s-1)//s;ph=(h+s-1)//s
                        values=[rng.randrange(1<<depth) for _ in range(pw*ph)]
                        if len(values)>=2:values[:2]=[0,(1<<depth)-1]
                        planes[c]=(pw,ph,values)
                    id=len(rows)
                    rows.append([id,depth,chroma,w,h,matrix,full,loc,*[n for _,_,v in planes.values() for n in v]])
                    expected.append(bgra(planes,depth,matrix,full,loc,True))
                    groups[key]+=1
payload="".join(" ".join(map(str,r))+"\n" for r in rows)
p=subprocess.run([str(native.resolve())],input=payload,text=True,capture_output=True,timeout=90,check=True)
actual=[list(map(int,l.split())) for l in p.stdout.splitlines()]
assert len(actual)==len(rows) and all(r[0]==i and len(r)==len(expected[i])+1 for i,r in enumerate(actual))
fail=[]
for i,(a,b) in enumerate(zip(actual,expected)):
    if a[1:]!=b:
        j=next(j for j,(x,y) in enumerate(zip(a[1:],b)) if x!=y)
        fail.append(dict(id=i,config=rows[i][1:8],sample=j,native=a[j+1],reference=b[j]))
status="PASS" if len(rows)==480 and len(groups)==120 and not fail else "FAIL"
(out/"report.json").write_text(json.dumps(dict(status=status,vectors=len(rows),samples=sum(map(len,expected)),groups=groups,failed=len(fail),first_mismatches=fail[:32]),indent=2))
print(f"HEVC independent rational BGRA: {len(rows)-len(fail)}/{len(rows)} vectors / {sum(map(len,expected))} bytes / {len(groups)} configurations / {len(fail)} failed {status}",flush=True)
if status!="PASS":raise SystemExit(1)
