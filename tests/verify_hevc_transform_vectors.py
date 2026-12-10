"""Independent DSP vectors for all HEVC inverse transforms, not a pixel decoder."""
import json
import pathlib
import random
import subprocess
import sys
native,reference,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:4])
out.mkdir(parents=True,exist_ok=True)
rng=random.Random(26510)
rows=[]
vectors=[]
for depth in (8,10):
    for log,dst in ((2,0),(3,0),(4,0),(5,0),(2,1)):
        n=1<<log
        count=n*n
        kind=("DST" if dst else "DCT")+str(n)
        for i in range(count):
            v=[0]*count
            v[i]=32767 if i%2 else -32768
            vectors.append((depth,log,dst,kind,"impulse",v))
        for i in range(64):
            if i<8:
                v=[0]*count
                v[0]=(-32768,-8193,-129,-1,0,1,129,32767)[i]
            elif i==8:v=[32767]*count
            elif i==9:v=[-32768]*count
            elif i==10:v=[-32768 if (j//n+j%n)%2 else 32767 for j in range(count)]
            elif i==11:v=[32767 if j//n<n//2 else -32768 for j in range(count)]
            elif i<28:v=[rng.choice((-129,-128,-127,-65,-64,-63,-1,0,1,63,64,65,127,128,129)) for j in range(count)]
            elif i<44:
                v=[0]*count
                for j in rng.sample(range(count),max(1,count//8)):
                    v[j]=rng.randint(-32768,32767)
            else:v=[rng.randint(-32768,32767) for j in range(count)]
            vectors.append((depth,log,dst,kind,"stress",v))
assert len(vectors)==3392
assert sum(len(v[-1]) for v in vectors)==2413568
payload="".join(" ".join(map(str,[i,depth,log,dst,*v]))+"\n" for i,(depth,log,dst,kind,case,v) in enumerate(vectors))
def execute(exe):
    p=subprocess.run([str(exe)],input=payload,text=True,capture_output=True,timeout=180)
    assert p.returncode==0,(str(exe),p.returncode,p.stderr[-2000:])
    lines=p.stdout.splitlines()
    assert len(lines)==len(vectors),(str(exe),len(lines))
    return lines
def parse(line,i,count):
    v=list(map(int,line.split()))
    assert len(v)==count+1 and v[0]==i
    assert all(-32768<=x<=32767 for x in v[1:])
    return v[1:]
def compare(a,b):
    assert len(a)==len(b)
    return next((i for i,(x,y) in enumerate(zip(a,b)) if x!=y),None)
assert compare([0,1],[0,1]) is None and compare([0,1],[0,-1])==1
for line in ("1 0","0 0 0","0 32768"):
    try:parse(line,0,1)
    except AssertionError:pass
    else:raise AssertionError("malformed output accepted")
a=execute(native);b=execute(reference)
hist={};passed=failed=samples=0
for i,(depth,log,dst,kind,case,v) in enumerate(vectors):
    key=f"{depth}-bit/{kind}"
    h=hist.setdefault(key,{"vectors":0,"samples":0,"failed":0,"impulse":0,"stress":0})
    aa=parse(a[i],i,len(v));bb=parse(b[i],i,len(v));k=compare(aa,bb)
    h["vectors"]+=1;h["samples"]+=len(v);h[case]+=1;samples+=len(v)
    if k is None:passed+=1
    else:
        failed+=1;h["failed"]+=1
        row={"id":i,"depth":depth,"transform":kind,"case":case,"sample":k,"native":aa[k],"reference":bb[k],"input":v}
        rows.append(row)
        print({k:v for k,v in row.items() if k!="input"},flush=True)
status="PASS" if passed==3392 and failed==0 and samples==2413568 and len(hist)==10 else "FAIL"
(out/"report.json").write_text(json.dumps({"status":status,"vectors":len(vectors),"passed":passed,"failed":failed,"samples":samples,"coverage":hist,"mismatches":rows},indent=2))
print(f"HEVC independent transform vectors: {passed}/{len(vectors)} blocks / {samples} spatial samples / 10 depth-transform combinations / {failed} failed {status}",flush=True)
if status!="PASS":raise SystemExit(1)
