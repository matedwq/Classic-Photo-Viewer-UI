"""Independent syntax generator / arithmetic interval encoder.
Synthetic trees omit residual syntax; actual HEIC stops at first CU."""
import json
import pathlib
import random
import subprocess
import sys
probe,base,extended,out=map(lambda x:pathlib.Path(x).resolve(),sys.argv[1:5])
out.mkdir(parents=True,exist_ok=True)
prior=pathlib.Path(__file__).with_name("verify_hevc_cabac.py").read_text()
L=[list(map(int,line.split())) for line in prior.split('for line in """',1)[1].split('"""',1)[0].splitlines()]
T=list(map(int,prior.split('T=list(map(int,"',1)[1].split('"',1)[0].split()))
def init(v,qp):
    p=max(1,min(126,((v//16)*5-45)*max(0,min(51,qp))//16+8*(v%16)-16))
    return (p-64,1) if p>=64 else (63-p,0)
def encode(qp,ops):
    ctx={k:init(v,qp) for k,v in enumerate([139,141,157,184,184,63])}
    low,width,n=0,510,9
    for op,bit in ops:
        if op=="b":
            low=2*low+bit*width;n+=1;continue
        state,mps=ctx[op];l=L[state][width//64-4];width-=l
        if bit!=mps:
            low+=width;width=l;ctx[op]=(T[state],mps^(state==0))
        else:ctx[op]=(min(state+1,62),mps)
        while width<256:
            low*=2;width*=2;n+=1
    low+=width-2;pad=(-n)%8
    return (low<<pad).to_bytes((n+pad)//8,"big"),n
def cand(l,u):
    if l!=u:return [l,u,next(x for x in [0,1,26] if x not in (l,u))]
    if l<2:return [0,1,26]
    return [l,2+((l-3)%32),2+((l-1)%32)]
def run(*args,inp=None):
    return subprocess.run([str(probe),*map(str,args)],input=inp,text=True,capture_output=True,timeout=30)
rng=random.Random(2653);report=[]
for i in range(192):
    qp=[0,22,37,51][i%4];ch=(i//4)%2
    w,h,mi,ctb=[(64,64,3,6),(40,24,3,6),(32,64,3,6),(8,8,3,3),(64,32,4,5),(32,32,4,5)][(i//8)%6]
    ops=[];expected=[];depths={};modes={};contexts=set()
    def put(grid,x,y,size,value):
        for yy in range(y,y+size):
            for xx in range(x,x+size):grid[xx,yy]=value
    def fixed(v,n):ops.extend(("b",(v>>k)&1) for k in range(n-1,-1,-1))
    def walk(x,y,log,dep):
        size=1<<log
        if log==mi:split=False
        elif x+size>w or y+size>h:split=True
        else:
            inc=sum(depths.get(p,-1)>dep for p in [(x-1,y),(x,y-1)])
            contexts.add(inc);split=(i%7==0 or (i%7!=1 and rng.randrange(2)==1))
            ops.append((inc,int(split)))
        if split:
            half=size//2
            for px,py in [(x,y),(x+half,y),(x,y+half),(x+half,y+half)]:
                if px<w and py<h:walk(px,py,log-1,dep+1)
            return
        nxn=log==mi and rng.randrange(2)==1
        if log==mi:ops.append((3,int(not nxn)))
        count=4 if nxn else 1;pu=size//2 if nxn else size
        prev=[rng.randrange(2) for _ in range(count)]
        ops.extend((4,v) for v in prev)
        lm=[]
        for j in range(count):
            px=x+j%2*pu;py=y+j//2*pu
            cs=cand(modes.get((px-1,py),1),modes.get((px,py-1),1))
            if prev[j]:
                k=rng.randrange(3);ops.append(("b",int(k>0)))
                if k:ops.append(("b",k-1))
                mode=cs[k]
            else:
                others=[v for v in range(35) if v not in cs]
                k=rng.randrange(32);fixed(k,5);mode=others[k]
            lm.append(mode);put(modes,px,py,pu,mode)
        cm=0
        if ch:
            code=rng.randrange(5);ops.append((5,int(code!=4)))
            if code==4:cm=lm[0]
            else:
                fixed(code,2);cm=[0,26,10,1][code]
                if cm==lm[0]:cm=34
        expected.append([x,y,log,dep,int(nxn),*(lm+[0]*(4-count)),cm])
        put(depths,x,y,size,dep)
    walk(0,0,ctb,0)
    raw,bits=encode(qp,ops)
    inp=f"{qp} {w} {h} {mi} {ctb} {ch} 8 8 0 0 {raw.hex()}\n"
    q=run("fixture",inp=inp);lines=q.stdout.splitlines()
    assert q.returncode==0 and lines[-1]==f"BITS {bits}" and [list(map(int,l.split())) for l in lines[:-1]]==expected,(i,q.stderr,q.stdout,expected)
    report.append({"case":i,"leaves":len(expected),"nxn":sum(x[4] for x in expected),"split_contexts":sorted(contexts),"status":"PASS"})
invalid=["22 0 64 3 6 1 8 8 0 0 fe80","22 33 64 3 6 1 8 8 0 0 fe80","22 64 64 3 7 1 8 8 0 0 fe80",
         "22 64 64 3 6 2 8 8 0 0 fe80","22 64 64 3 6 1 8 8 0 0 ff00","22 64 64 3 6 1 8 8 0 0 00",
         "22 64 64 3 6 1 8 8 0 0 0000","22 64 64 3 6 1 8 8 0 0 xx"]
for inp in invalid:
    q=run("fixture",inp=inp+"\n")
    assert q.returncode==1 and not q.stdout,(inp,q.stdout,q.stderr)
real=[];files=prefix=skip=0
for directory in (base,extended):
    manifest=json.loads((directory/"report.json").read_text())
    for entry in manifest:
        p=directory/(entry["name"]+".heic");raw=p.read_bytes();q=run("heif",p)
        assert q.returncode==0 and raw==p.read_bytes(),(p,q.stderr)
        for line in q.stdout.splitlines():
            cols=line.split()
            if cols[1]=="PREFIX":
                assert len(cols)==13,line
                v=list(map(int,cols[3:]));assert v[0:2]==[0,0] and 3<=v[2]<=6 and all(0<=m<=34 for m in v[5:])
                prefix+=1
            else:
                assert cols[1]=="SKIP",line;skip+=1
            real.append({"file":p.name,"item":int(cols[0]),"kind":cols[1],"fields":list(map(int,cols[2:]))})
        files+=1
assert (files,prefix,skip)==(48,48,24)
assert set.union(*(set(x["split_contexts"]) for x in report))=={0,1,2}
leaves=sum(x["leaves"] for x in report)
(out/"report.json").write_text(json.dumps({"synthetic":report,"leaves":leaves,"invalid":len(invalid),"real_prefix_smoke":real},indent=2))
print(f"HEVC CU oracle: {len(report)} synthetic trees / {leaves} leaves exact, {len(invalid)} rejected; {files} HEIC / {prefix} first CU smoke / {skip} deferred PASS")
