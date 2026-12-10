"""Independent full residual syntax generator, actual first-component smoke."""
import json
import pathlib
import random
import subprocess
import sys
probe,base_dir,extended_dir,out=map(lambda x:pathlib.Path(x).resolve(),sys.argv[1:5])
out.mkdir(parents=True,exist_ok=True)
# Validate the corpus paths before spending time on synthetic vectors.
corpora=(base_dir,extended_dir)
for corpus_dir in corpora:
    if not (corpus_dir/"report.json").is_file():
        raise FileNotFoundError(corpus_dir/"report.json")
prior=pathlib.Path(__file__).with_name("verify_hevc_cabac.py").read_text()
L=[list(map(int,line.split())) for line in prior.split('for line in """',1)[1].split('"""',1)[0].splitlines()]
T=list(map(int,prior.split('T=list(map(int,"',1)[1].split('"',1)[0].split()))
V=[91,171,134,141,111,111,125,110,110,94,124,108,124,107,125,141,179,153,125,107,125,141,179,153,125,107,125,141,179,153,125,140,139,182,182,152,136,152,136,153,136,139,111,136,139,111,110,110,124,125,140,153,125,127,140,109,111,143,127,111,79,108,123,63,110,110,124,125,140,153,125,127,140,109,111,143,127,111,79,108,123,63,140,92,137,138,140,152,138,139,153,74,149,92,139,107,122,152,140,179,166,182,140,227,122,197,138,153,136,167,152,152]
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

# Context numbering: significance 0..45, last X/Y 46..81, greater flags 82..111.
Y={2:[0,1,2],3:[3,3,4,4,5],4:[6,6,7,7,8,8,9],5:[10,10,11,11,12,12,13,13,14]}
C={2:[15,16,17],3:[15,15,16,16,17],4:[15,15,15,15,16,16,16]}
def coord(v):
    for p,(lo,n) in enumerate([(0,1),(1,1),(2,1),(3,1),(4,2),(6,2),(8,4),(12,4),(16,8),(24,8)]):
        if lo<=v<lo+n:return p,v-lo,n.bit_length()-1
    raise AssertionError(v)
def fixed(ops,v,k):
    ops.extend(("b",(v>>j)&1) for j in range(k-1,-1,-1))
def remainder(ops,value,rice):
    p=0;start=0;length=1<<rice
    while value>=start+length:
        start+=length;p+=1
        if p>3:length*=2
    ops.extend([("b",1)]*p+[("b",0)])
    fixed(ops,value-start,length.bit_length()-1)
rng=random.Random(2657);report=[];total_groups=total_nz=total_hide=0;rice_seen=set()
combos=[(l,c,m,s) for l in range(2,6) for c in range(3 if l<5 else 1) for m,s in ([(0,0),(26,1),(10,2)] if l<=3 else [(0,0)])]
for log,comp,mode,scan in combos:
    n=1<<log
    order=sorted(((x,y) for x in range(n) for y in range(n)),key=lambda p:(key(p[0]//4,p[1]//4,scan),key(p[0]%4,p[1]%4,scan)))
    for j in range(16):
        qp=[0,22,37,51][j%4];hide=j%2
        last=[0,1,15,n*n-1][j] if j<4 else rng.randrange(n*n)
        nz={last};flags={}
        for rank in range(last):
            if j%5!=0 and rng.randrange(2 if j%3==0 else 5)==0:nz.add(rank)
        ops=[];raster=[0]*(n*n);hidden=0;prev=1
        x,y=order[last]
        if scan==2:x,y=y,x
        px,sx,nx=coord(x);py,sy,ny=coord(y)
        tab=C[log] if comp else Y[log]
        for off,p in [(46,px),(64,py)]:
            ops.extend((off+tab[i],1) for i in range(p))
            if p<len(tab):ops.append((off+tab[p],0))
        fixed(ops,sx,nx);fixed(ops,sy,ny)
        for gi in range(last//16,-1,-1):
            gx,gy=map(lambda v:v//4,order[16*gi])
            right=flags.get((gx+1,gy),False);below=flags.get((gx,gy+1),False)
            coded=0<gi<last//16
            positions=sorted((v for v in nz if v//16==gi),reverse=True)
            present=bool(positions) if coded else True;flags[gx,gy]=present
            if coded:ops.append((2*int(comp!=0)+int(right or below),int(present)))
            if present:
                for rank in range(last-1 if gi==last//16 else 16*gi+15,16*gi-1,-1):
                    if rank%16==0 and coded and positions==[rank]:continue
                    x,y=order[rank]
                    ops.append((context(log,comp,scan,gx,gy,x%4,y%4,int(right)+2*int(below)),int(rank in nz)))
            if not positions:continue
            vals=[rng.choice([1,1,2,3,4,7,15,31,65,120,511,4096,32767]) for _ in positions]
            if j==0:vals=[32768]
            signs=[rng.randrange(2) for _ in positions]
            if j==0:signs=[1]
            setidx=(4 if comp else 2 if gi else 0)+int(prev==0)
            state=1;first=None
            for k,v in enumerate(vals[:8]):
                gt=v>1;ops.append((82+4*setidx+state,int(gt)))
                if gt:
                    state=0
                    if first is None:first=k
                elif state:state=min(3,state+1)
            prev=state
            if first is not None:ops.append((106+setidx,int(vals[first]>2)))
            conceal=bool(hide and positions[0]-positions[-1]>=4)
            if conceal:signs[-1]=sum(vals)%2;hidden+=1
            ops.extend(("b",s) for s in signs[:len(signs)-int(conceal)])
            rice=0
            for k,v in enumerate(vals):
                base_level=1 if k>=8 or v==1 else 3 if k==first and v>=3 else 2
                needs=k>=8 or (k==first and v>=3) or (k!=first and v>=2)
                if needs:
                    rice_seen.add(rice);remainder(ops,v-base_level,rice)
                    if v>3*(1<<rice):rice=min(4,rice+1)
                x,y=order[positions[k]];raster[y*n+x]=(-v if signs[k] else v)
        raw,bits=encode(qp,ops)
        q=run("fixture",inp=f"{qp} {log} {comp} {mode} {hide} {raw.hex()}\n")
        expected=[comp,log,scan,last,last//16+1,len(nz),hidden,bits,*raster]
        assert q.returncode==0 and list(map(int,q.stdout.split()))==expected,(log,comp,mode,j,q.stderr,q.stdout,expected)
        total_groups+=last//16+1;total_nz+=len(nz);total_hide+=hidden
        report.append({"log":log,"component":comp,"scan":scan,"last":last,"nonzero":len(nz),"hidden":hidden,"status":"PASS"})
assert total_hide>0 and rice_seen==set(range(5))
invalid=["22 1 0 0 0 fe80","22 6 0 0 0 fe80","22 5 1 0 0 fe80","22 2 3 0 0 fe80","22 2 0 35 0 fe80","22 2 0 0 2 fe80","22 2 0 0 0 ff00","22 2 0 0 0 00","22 2 0 0 0 xx"]
for inp in invalid:
    q=run("fixture",inp=inp+"\n");assert q.returncode==1 and not q.stdout,(inp,q.stdout,q.stderr)
# Valid last position 0, first greater1 and greater2 true, positive sign:
# positive 32768 out of signed 16-bit range; 32769 negative also out of range.
for mag,sign in [(32768,0),(32769,1),(65536,0)]:
    ops=[(46,0),(64,0),(83,1),(106,1),("b",sign)]
    remainder(ops,mag-3,0);raw,_=encode(22,ops)
    q=run("fixture",inp=f"22 2 0 0 0 {raw.hex()}\n")
    assert q.returncode==1 and not q.stdout,(mag,q.stdout,q.stderr)
    invalid.append(str(mag))
# Keep synthetic results even if the subsequent real-file gate fails.
assert len(report)==352 and len(invalid)==12
synthetic_summary={"status":"PASS","scope":"synthetic only; real-file gate not yet evaluated",
                   "synthetic":report,"groups":total_groups,"nonzero":total_nz,
                   "hidden":total_hide,"rice_parameters":sorted(rice_seen),"invalid":len(invalid)}
(out/"synthetic-report.json").write_text(json.dumps(synthetic_summary,indent=2))
print(f"HEVC residual synthetic gate: {len(report)} blocks / {total_groups} groups / {total_nz} signed coefficients / {total_hide} hidden signs exact, {len(invalid)} rejected; Rice 0..4 PASS",flush=True)
real=[];files=prefix=zero=skip=0
for directory in corpora:
    for entry in json.loads((directory/"report.json").read_text()):
        p=directory/(entry["name"]+".heic");raw=p.read_bytes();q=run("heif",p)
        assert q.returncode==0 and raw==p.read_bytes(),(p,q.stderr)
        for line in q.stdout.splitlines():
            cols=line.split()
            if cols[1]=="RESIDUAL":
                v=list(map(int,cols[2:]));n=1<<v[1]
                assert len(v)==8+n*n and v[5]==sum(k!=0 for k in v[8:]) and v[5]>0
                assert v[4]==v[3]//16+1 and 0<=v[6]<=v[4]
                prefix+=1
            elif cols[1]=="ZERO":zero+=1
            else:assert cols[1]=="SKIP",line;skip+=1
            real.append({"file":p.name,"item":int(cols[0]),"kind":cols[1],"fields":list(map(int,cols[2:]))})
        files+=1
assert (files,prefix+zero,skip)==(48,48,24) and prefix>0
(out/"report.json").write_text(json.dumps({"synthetic":report,"groups":total_groups,"nonzero":total_nz,"hidden":total_hide,"invalid":len(invalid),"real_residual_smoke":real},indent=2))
print(f"HEVC residual oracle: {len(report)} synthetic blocks / {total_groups} groups / {total_nz} signed coefficients / {total_hide} hidden signs exact, {len(invalid)} rejected; {files} HEIC / {prefix} first residual smoke / {zero} zero CBF / {skip} deferred PASS")
