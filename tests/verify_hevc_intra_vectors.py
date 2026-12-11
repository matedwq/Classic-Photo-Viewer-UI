"""Independent prediction kernel parity with prepared edges (not reference gathering)."""
import json
import pathlib
import random
import subprocess
import sys
native,reference,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:4])
out.mkdir(parents=True,exist_ok=True)
rng=random.Random(26511)
vectors=[]
for depth in (8,10):
    maximum=(1<<depth)-1
    for log in range(2,6):
        n=1<<log
        for comp in range(3):
            for mode in range(35):
                for case in range(12):
                    if case<3:
                        c=(0,maximum//2,maximum)[case];t=l=[c]*(2*n)
                    elif case==3:
                        c=0;t=[maximum]*(2*n);l=[0]*(2*n)
                    elif case==4:
                        c=maximum;t=[0]*(2*n);l=[maximum]*(2*n)
                    elif case==5:
                        c=maximum//2;t=[i*maximum//(2*n-1) for i in range(2*n)];l=t[::-1]
                    elif case==6:
                        c=maximum;t=[maximum*(i%2) for i in range(2*n)];l=t[::-1]
                    elif case==7:
                        c=1;t=[maximum-1]*(2*n);l=[maximum if i%2 else 0 for i in range(2*n)]
                    else:
                        c=rng.randint(0,maximum)
                        t=[rng.randint(0,maximum) for _ in range(2*n)]
                        l=[rng.randint(0,maximum) for _ in range(2*n)]
                    vectors.append((depth,log,comp,mode,case,c,t,l))
assert len(vectors)==10080
payload="".join(" ".join(map(str,[i,d,l,c,m,corner,*t,*left]))+"\n"
    for i,(d,l,c,m,case,corner,t,left) in enumerate(vectors))
def execute(exe):
    q=subprocess.run([str(exe)],input=payload,capture_output=True,text=True,timeout=180)
    assert q.returncode==0,(str(exe),q.returncode,q.stderr[-2000:])
    rows=q.stdout.splitlines();assert len(rows)==len(vectors),(str(exe),len(rows))
    return rows
def parse(line,i,log,depth):
    v=list(map(int,line.split()))
    assert len(v)==1+(1<<(2*log)) and v[0]==i
    assert all(0<=x<(1<<depth) for x in v[1:])
    return v[1:]
for line in ("1 0","0 0 0","0 "+" ".join(["256"]*16)):
    try:parse(line,0,2,8)
    except AssertionError:pass
    else:raise AssertionError("malformed output accepted")
a=execute(native);b=execute(reference)
hist={};fail=[];samples=passed=0
for i,(d,l,c,m,case,corner,t,left) in enumerate(vectors):
    aa=parse(a[i],i,l,d);bb=parse(b[i],i,l,d)
    samples+=len(aa)
    key=f"{d}-bit/{1<<l}/component-{c}/mode-{m}"
    h=hist.setdefault(key,{"vectors":0,"samples":0,"failed":0})
    h["vectors"]+=1;h["samples"]+=len(aa)
    if aa==bb:passed+=1;continue
    k=next(j for j,(x,y) in enumerate(zip(aa,bb)) if x!=y)
    h["failed"]+=1
    row={"id":i,"depth":d,"log":l,"component":c,"mode":m,"case":case,
         "sample":k,"native":aa[k],"reference":bb[k],"corner":corner,"top":t,"left":left}
    fail.append(row)
    if len(fail)<=20:print(row,flush=True)
status="PASS" if passed==10080 and not fail and samples==3427200 and len(hist)==840 else "FAIL"
(out/"report.json").write_text(json.dumps({"status":status,"vectors":len(vectors),"passed":passed,
    "samples":samples,"coverage":hist,"failed":len(fail),"mismatches":fail},indent=2))
print(f"HEVC independent intra prediction: {passed}/{len(vectors)} vectors / {samples} samples / {len(hist)} depth-size-component-mode combinations / {len(fail)} failed {status}",flush=True)
if status!="PASS":raise SystemExit(1)
