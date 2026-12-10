"""Independent coordinate codebook + interval encoder, grouped scan rank oracle.
Real HEIC: prefix smoke only, no independent coefficient trace."""
import json
import pathlib
import subprocess
import sys
probe,base,extended,out=map(lambda x:pathlib.Path(x).resolve(),sys.argv[1:5])
out.mkdir(parents=True,exist_ok=True)
prior=pathlib.Path(__file__).with_name("verify_hevc_cabac.py").read_text()
L=[list(map(int,line.split())) for line in prior.split('for line in """',1)[1].split('"""',1)[0].splitlines()]
T=list(map(int,prior.split('T=list(map(int,"',1)[1].split('"',1)[0].split()))
V=[110,110,124,125,140,153,125,127,140,109,111,143,127,111,79,108,123,63]
def init(v,qp):
    p=max(1,min(126,((v//16)*5-45)*max(0,min(51,qp))//16+8*(v%16)-16))
    return (p-64,1) if p>=64 else (63-p,0)
def encode(qp,ops):
    ctx=[init(v,qp) for v in V*2]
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
# Explicit independent codebook ranges and context-index rows.
groups=[(0,1),(1,1),(2,1),(3,1),(4,2),(6,2),(8,4),(12,4),(16,8),(24,8)]
Y={2:[0,1,2],3:[3,3,4,4,5],4:[6,6,7,7,8,8,9],5:[10,10,11,11,12,12,13,13,14]}
C={2:[15,16,17],3:[15,15,16,16,17],4:[15,15,15,15,16,16,16]}
def code(v):
    for p,(lo,n) in enumerate(groups):
        if lo<=v<lo+n:return p,v-lo,n.bit_length()-1
    raise AssertionError(v)
def key(x,y,s):
    return (x+y,x) if s==0 else (y,x) if s==1 else (x,y)
inputs=[];expected=[];report=[]
for log in range(2,6):
    n=1<<log
    for comp in range(3 if log<5 else 1):
        for mode,s in ([(0,0),(26,1),(10,2)] if log<=3 else [(26,0)]):
            coords=sorted(((x,y) for x in range(n) for y in range(n)),
                key=lambda p:(key(p[0]//4,p[1]//4,s),key(p[0]%4,p[1]%4,s)))
            for rank,(x,y) in enumerate(coords):
                qp=[0,22,37,51][rank%4]
                u,v=(y,x) if s==2 else (x,y)
                px,sx,nx=code(u);py,sy,ny=code(v)
                table=C[log] if comp else Y[log];ops=[]
                for off,p in [(0,px),(18,py)]:
                    ops.extend((off+table[i],1) for i in range(p))
                    if p<len(table):ops.append((off+table[p],0))
                for val,k in [(sx,nx),(sy,ny)]:
                    ops.extend(("b",(val>>j)&1) for j in range(k-1,-1,-1))
                raw,bits=encode(qp,ops)
                inputs.append(f"{qp} {log} {comp} {mode} {raw.hex()}\n")
                expected.append([comp,log,s,px,py,sx,sy,x,y,rank,rank//16,bits])
            report.append({"log":log,"component":comp,"scan":s,"coordinates":len(coords),"status":"PASS"})
q=run("fixture",inp="".join(inputs))
assert q.returncode==0,q.stderr
got=[list(map(int,l.split())) for l in q.stdout.splitlines()]
assert len(got)==len(expected)
for i,(g,e) in enumerate(zip(got,expected)):
    assert g==e,(i,inputs[i],g,e)
invalid=["22 1 0 0 fe80","22 6 0 0 fe80","22 5 1 0 fe80","22 2 3 0 fe80",
         "22 2 0 35 fe80","22 2 0 0 ff00","22 2 0 0 00","22 2 0 0 xx",
         "22 2 0 0 0000"]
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
                assert len(cols)==14,line
                v=list(map(int,cols[2:]));n=1<<v[1]
                assert v[0]<=2 and 2<=v[1]<=5 and v[2]<=2 and 0<=v[7]<n and 0<=v[8]<n and v[9]<n*n and v[10]==v[9]//16,line
                prefix+=1
            elif cols[1]=="ZERO":assert len(cols)==3;zero+=1
            else:assert cols[1]=="SKIP",line;skip+=1
            real.append({"file":p.name,"item":int(cols[0]),"kind":cols[1],"fields":list(map(int,cols[2:]))})
        files+=1
assert (files,prefix+zero,skip)==(48,48,24) and prefix>0
(out/"report.json").write_text(json.dumps({"synthetic":report,"coordinates":len(expected),"invalid":len(invalid),"prefix":prefix,"zero":zero,"real_prefix_smoke":real},indent=2))
print(f"HEVC last coefficient oracle: {len(expected)} coordinates exact, {len(report)} component/size/scan combinations, {len(invalid)} rejected; {files} HEIC / {prefix} first coefficient smoke / {zero} zero CBF / {skip} deferred PASS")
