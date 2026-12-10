"""Independent significance syntax generator with interval encoder.
Synthetic streams omit interleaved coefficient levels/signs.
Actual HEIC stops after significance of last group in first coded TU component."""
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
V=[91,171,134,141,111,111,125,110,110,94,124,108,124,107,125,141,179,153,125,107,125,141,179,153,125,107,125,141,179,153,125,140,139,182,182,152,136,152,136,153,136,139,111,136,139,111]
def init(v,qp):
    p=max(1,min(126,((v//16)*5-45)*max(0,min(51,qp))//16+8*(v%16)-16))
    return (p-64,1) if p>=64 else (63-p,0)
def encode(qp,ops):
    ctx=[init(v,qp) for v in V]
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
def run(*args,inp=None):
    return subprocess.run([str(probe),*map(str,args)],input=inp,text=True,capture_output=True,timeout=60)

def key(x,y,s):
    return (x+y,x) if s==0 else (y,x) if s==1 else (x,y)
maps=[[1,1,1,0,1,1,0,0,1,0,0,0,0,0,0,0],
      [2,2,2,2,1,1,1,1,0,0,0,0,0,0,0,0],
      [2,1,0,0,2,1,0,0,2,1,0,0,2,1,0,0],[2]*16]
small=[0,1,4,5,2,3,4,5,6,6,8,8,7,7,8,8]
def context(log,c,s,gx,gy,x,y,neighbours):
    base=27 if c else 0
    if log==2:return 4+base+small[y*4+x]
    offset=({3:9,4:12}[log] if c else ({3:9 if s==0 else 15,4:21,5:21}[log]+3*int(gx+gy>0)))
    if x==y==0:return 4+base+(0 if gx==gy==0 else offset+2)
    return 4+base+offset+maps[neighbours][y*4+x]
rng=random.Random(2656);report=[];total_groups=total_nz=total_inferred=0;group_contexts=set()
combos=[(l,c,m,s) for l in range(2,6) for c in range(3 if l<5 else 1) for m,s in ([(0,0),(26,1),(10,2)] if l<=3 else [(0,0)])]
for log,comp,mode,scan in combos:
    n=1<<log
    order=sorted(((x,y) for x in range(n) for y in range(n)),key=lambda p:(key(p[0]//4,p[1]//4,scan),key(p[0]%4,p[1]%4,scan)))
    for j in range(16):
        qp=[0,22,37,51][j%4]
        last=[0,1,15,n*n-1][j] if j<4 else rng.randrange(n*n)
        # Random predetermined significance; middle coded groups must be nonempty.
        nz={last};flags={}
        for rank in range(last):
            if j%5!=0 and rng.randrange(5)==0:nz.add(rank)
        ops=[];expected=[]
        for gi in range(last//16,-1,-1):
            gx,gy=map(lambda v:v//4,order[16*gi])
            right=flags.get((gx+1,gy),False);below=flags.get((gx,gy+1),False)
            coded=0<gi<last//16
            if coded and j%4==0:nz.add(16*gi)
            positions=sorted((v for v in nz if v//16==gi),reverse=True)
            present=bool(positions) if coded else True
            flags[gx,gy]=present
            if coded:
                ctx=2*int(comp!=0)+int(right or below);group_contexts.add(ctx);ops.append((ctx,int(present)))
            inferred=False
            if present:
                above=last-1 if gi==last//16 else 16*gi+15
                for rank in range(above,16*gi-1,-1):
                    if rank%16==0 and coded and positions==[rank]:
                        inferred=True;continue
                    x,y=order[rank]
                    ctx=context(log,comp,scan,gx,gy,x%4,y%4,int(right)+2*int(below))
                    ops.append((ctx,int(rank in nz)))
            expected.append([gi,gx,gy,int(present),int(coded),int(inferred),len(positions),*positions])
        raw,bits=encode(qp,ops)
        q=run("fixture",inp=f"{qp} {log} {comp} {mode} {last} {raw.hex()}\n")
        lines=q.stdout.splitlines()
        assert q.returncode==0 and lines[-1]==f"BITS {bits}" and [list(map(int,l.split())) for l in lines[:-1]]==expected,(log,comp,mode,j,q.stderr,q.stdout,expected)
        total_groups+=len(expected);total_nz+=len(nz);total_inferred+=sum(g[5] for g in expected)
        report.append({"log":log,"component":comp,"scan":scan,"last":last,"groups":len(expected),"nonzero":len(nz),"status":"PASS"})
assert total_inferred>0 and group_contexts=={0,1,2,3}
invalid=["22 1 0 0 0 fe80","22 6 0 0 0 fe80","22 5 1 0 0 fe80","22 2 3 0 0 fe80",
         "22 2 0 35 0 fe80","22 2 0 0 16 fe80","22 2 0 0 0 ff00","22 2 0 0 0 00",
         "22 2 0 0 0 xx","22 2 0 0 0 0000"]
for inp in invalid:
    q=run("fixture",inp=inp+"\n");assert q.returncode==1 and not q.stdout,(inp,q.stdout,q.stderr)
real=[];files=prefix=zero=skip=0
for directory in (base,extended):
    for entry in json.loads((directory/"report.json").read_text()):
        p=directory/(entry["name"]+".heic");raw=p.read_bytes();q=run("heif",p)
        assert q.returncode==0 and raw==p.read_bytes(),(p,q.stderr)
        for line in q.stdout.splitlines():
            cols=line.split()
            if cols[1]=="PREFIX":
                v=list(map(int,cols[2:]));last=v[1];g=v[2:]
                assert g[0]==last//16 and g[3:6]==[1,0,0] and g[6]==len(g[7:]) and g[7]==last
                assert g[7:]==sorted(set(g[7:]),reverse=True) and all(k//16==g[0] for k in g[7:])
                prefix+=1
            elif cols[1]=="ZERO":zero+=1
            else:assert cols[1]=="SKIP",line;skip+=1
            real.append({"file":p.name,"item":int(cols[0]),"kind":cols[1],"fields":list(map(int,cols[2:]))})
        files+=1
assert (files,prefix+zero,skip)==(48,48,24) and prefix>0
(out/"report.json").write_text(json.dumps({"synthetic":report,"groups":total_groups,"nonzero":total_nz,"inferred_dc":total_inferred,"invalid":len(invalid),"real_prefix_smoke":real},indent=2))
print(f"HEVC significance oracle: {len(report)} synthetic maps / {total_groups} groups / {total_nz} nonzero ranks / {total_inferred} inferred DC exact, {len(invalid)} rejected; {files} HEIC / {prefix} first group smoke / {zero} zero CBF / {skip} deferred PASS")
