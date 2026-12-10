"""Independent multi-context interval encoder plus actual HEIC prefix smoke.
Real replay is not an independent syntax trace or pixel comparison."""
import json
import pathlib
import random
import subprocess
import sys
probe,base,extended,out=map(lambda x:pathlib.Path(x).resolve(),sys.argv[1:5])
out.mkdir(parents=True,exist_ok=True)
# Reuse only normative constants from the previously qualified oracle.
prior=pathlib.Path(__file__).with_name("verify_hevc_cabac.py").read_text()
L=[list(map(int,line.split())) for line in prior.split('for line in """',1)[1].split('"""',1)[0].splitlines()]
T=list(map(int,prior.split('T=list(map(int,"',1)[1].split('"',1)[0].split()))
def init(v,qp):
    p=max(1,min(126,((v//16)*5-45)*max(0,min(51,qp))//16+8*(v%16)-16))
    return (p-64,1) if p>=64 else (63-p,0)
def encode(qp,ops):
    ctx={k:init(v,qp) for k,v in (("s",200),("r",139))}
    low,width,n=0,510,9
    for op,bit in ops:
        if op=="b":
            low=2*low+bit*width;n+=1
            continue
        state,mps=ctx[op]
        l=L[state][width//64-4]
        width-=l
        if bit!=mps:
            low+=width;width=l
            ctx[op]=(T[state],mps^(state==0))
        else:ctx[op]=(min(state+1,62),mps)
        while width<256:
            low*=2;width*=2;n+=1
    # Synthetic sentinel termination: not end-of-CTU syntax.
    low+=width-2
    pad=(-n)%8
    return (low<<pad).to_bytes((n+pad)//8,"big"),n
def run(*args,inp=None):
    return subprocess.run([str(probe),*map(str,args)],input=inp,text=True,capture_output=True,timeout=30)
rng=random.Random(2652)
report=[]
def component(ops,depth,typ,inherit=False,edge=0):
    if not inherit:
        ops.append(("s",int(typ!=0)))
        if typ:ops.append(("b",typ-1))
    if not typ:return [0]*7
    cap=(1<<(min(depth,10)-5))-1
    mags=[0,cap,rng.randrange(cap+1),rng.randrange(cap+1)]
    for v in mags:
        ops.extend([("b",1)]*v)
        if v<cap:ops.append(("b",0))
    band=0
    if typ==1:
        for j,v in enumerate(mags):
            if v:
                sign=rng.randrange(2);ops.append(("b",sign))
                if sign:mags[j]=-v
        band=rng.randrange(32);ops.extend(("b",(band>>i)&1) for i in range(4,-1,-1))
        edge=0
    else:
        mags[2]=-mags[2];mags[3]=-mags[3]
        if not inherit:
            edge=rng.randrange(4);ops.extend(("b",(edge>>i)&1) for i in (1,0))
    return [typ,band,edge,*mags]
for i in range(288):
    depth=8+2*(i%2);ch=(i//2)%2;qp=[-12,0,22,37,51,63][(i//4)%6]
    y=(i//24)%2;c=ch and (i//48)%2
    yt=(i//3)%3;ct=(i//7)%3
    geometry=i%4
    # Vary geometry independently from chroma/depth.
    geometry=(i//11)%4
    w,h,mi,ctb=[(64,64,3,6),(32,64,3,6),(64,24,3,6),(8,8,3,3)][geometry]
    ops=[];expected=component(ops,depth,yt) if y else [0]*7
    cb=component(ops,depth,ct) if c else [0]*7
    cr=component(ops,depth,ct,True,cb[2]) if c else [0]*7
    expected+=cb+cr
    coded=geometry==0;split=i%2 if coded else int(geometry in (1,2))
    if coded:ops.append(("r",split))
    raw,bits=encode(qp,ops);expected += [split,int(coded),bits]
    inp=f"{qp} {w} {h} {mi} {ctb} {ch} {depth} {depth} {y} {int(c)} {raw.hex()}\n"
    q=run("fixture",inp=inp)
    assert q.returncode==0 and list(map(int,q.stdout.split()))==expected,(i,inp,q.stderr,q.stdout,expected)
    report.append({"case":i,"status":"PASS","expected":expected,"bytes":len(raw)})
invalid=[
"22 0 64 3 6 1 8 8 0 0 fe80",
"22 64 64 3 7 1 8 8 0 0 fe80",
"22 64 64 2 6 1 8 8 0 0 fe80",
"22 64 64 3 6 2 8 8 0 0 fe80",
"22 64 64 3 6 0 8 8 0 1 fe80",
"22 64 64 3 6 1 8 10 0 0 fe80",
"22 64 64 3 6 1 12 12 0 0 fe80",
"22 64 64 3 6 1 8 8 2 0 fe80",
"22 64 64 3 6 1 8 8 0 0 ff00",
"22 64 64 3 6 1 8 8 1 1 00",
"22 64 64 3 6 1 8 8 0 0 0000",
"22 64 64 3 6 1 8 8 0 0 xx"]
for inp in invalid:
    q=run("fixture",inp=inp+"\n")
    assert q.returncode==1 and not q.stdout,(inp,q.stdout,q.stderr)
real=[];prefixes=skipped=files=0
for directory in (base,extended):
    manifest=json.loads((directory/"report.json").read_text())
    for entry in manifest:
        p=directory/(entry["name"]+".heic")
        raw=p.read_bytes()
        q=run("heif",p)
        assert q.returncode==0 and p.read_bytes()==raw,(p,q.stderr)
        for line in q.stdout.splitlines():
            cols=line.split()
            assert cols[1] in ("PREFIX","SKIP"),line
            if cols[1]=="PREFIX":
                assert len(cols)==26,line
                prefixes+=1
            else:skipped+=1
            real.append({"file":p.name,"item":int(cols[0]),"kind":cols[1],"fields":list(map(int,cols[2:]))})
        files+=1
assert (files,prefixes,skipped)==(48,48,24),(files,prefixes,skipped)
(out/"report.json").write_text(json.dumps({"synthetic":report,"invalid":len(invalid),"real_prefix_smoke":real},indent=2))
print(f"HEVC first CTU oracle: {len(report)} synthetic exact, {len(invalid)} rejected, {files} HEIC / {prefixes} prefix smoke / {skipped} deferred PASS")
