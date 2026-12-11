"""Independent scalar FFmpeg SAO DSP parity: BO all 32 bands, EO all directions."""
import json
import pathlib
import random
import subprocess
import sys
native,reference,out=map(pathlib.Path,sys.argv[1:])
out.mkdir(parents=True,exist_ok=True)
rng=random.Random(0x53414f);rows=[];groups={}
for depth in (8,10):
    cap=(1<<(depth-5))-1;maximum=(1<<depth)-1;shift=depth-5
    for typ,classes,repeats in ((1,32,32),(2,4,256)):
        for cls in range(classes):
            for rep in range(repeats):
                if typ==1:
                    offsets=[rng.randint(-cap,cap) for _ in range(4)]
                    # Force the selected band and wraparound into the test patch.
                    pixels=[(((cls+rng.randrange(6)-1)%32)<<shift)|rng.randrange(1<<shift) for _ in range(100)]
                else:
                    offsets=[rng.randint(1,cap),rng.randint(1,cap),-rng.randint(1,cap),-rng.randint(1,cap)]
                    if rep%4==0:pixels=[rng.choice((0,maximum)) for _ in range(100)]
                    elif rep%4==1:pixels=[rng.randrange(4)*(1<<(depth-2)) for _ in range(100)]
                    elif rep%4==2:pixels=[maximum//2+rng.randrange(-2,3) for _ in range(100)]
                    else:pixels=[rng.randrange(maximum+1) for _ in range(100)]
                rows.append([len(rows),depth,typ,cls if typ==1 else 0,cls if typ==2 else 0,*offsets,*pixels])
payload="".join(" ".join(map(str,r))+"\n" for r in rows)
def run(exe):
    p=subprocess.run([str(exe.resolve())],input=payload,text=True,capture_output=True,timeout=90,check=True)
    result=[list(map(int,l.split())) for l in p.stdout.splitlines()]
    assert len(result)==len(rows) and all(len(r)==65 and r[0]==i for i,r in enumerate(result))
    return result
a,b=run(native),run(reference);failed=[];changed=0
for row,native_row,ref_row in zip(rows,a,b):
    id,depth,typ,band,edge=row[:5];pixels=row[9:]
    center=[pixels[y*10+x] for y in range(1,9) for x in range(1,9)]
    key=f"{depth}:{typ}:{band if typ==1 else edge}"
    g=groups.setdefault(key,dict(vectors=0,changed=0))
    g["vectors"]+=1
    c=sum(x!=y for x,y in zip(center,ref_row[1:]));changed+=c;g["changed"]+=c
    if native_row!=ref_row:
        i=next(i for i,(x,y) in enumerate(zip(native_row[1:],ref_row[1:])) if x!=y)
        failed.append(dict(id=id,depth=depth,type=typ,band=band,edge=edge,sample=i,native=native_row[i+1],reference=ref_row[i+1]))
status="PASS" if len(rows)==4096 and not failed and len(groups)==72 and all(g["changed"]>0 for g in groups.values()) else "FAIL"
(out/"report.json").write_text(json.dumps(dict(status=status,vectors=len(rows),samples=len(rows)*64,changed_samples=changed,groups=groups,failed=len(failed),first_mismatches=failed[:32]),indent=2))
print(f"HEVC independent SAO kernels: {len(rows)-len(failed)}/{len(rows)} vectors / {len(rows)*64} samples / {changed} changed / {len(groups)} classes / {len(failed)} failed {status}",flush=True)
if status!="PASS":raise SystemExit(1)
