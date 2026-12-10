"""Raster slice integration oracle: multi-CTU synthetic streams and real full-slice syntax gate."""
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
V=[91,171,134,141,111,111,125,110,110,94,124,108,124,107,125,141,179,153,125,107,125,141,179,153,125,107,125,141,179,153,125,140,139,182,182,152,136,152,136,153,136,139,111,136,139,111,110,110,124,125,140,153,125,127,140,109,111,143,127,111,79,108,123,63,110,110,124,125,140,153,125,127,140,109,111,143,127,111,79,108,123,63,140,92,137,138,140,152,138,139,153,74,149,92,139,107,122,152,140,179,166,182,140,227,122,197,138,153,136,167,152,152,139,141,157,184,184,63,153,138,138,111,141,154,154,94,138,182,154,154,153,200]
def init(v,qp):
    p=max(1,min(126,((v//16)*5-45)*max(0,min(51,qp))//16+8*(v%16)-16))
    return (p-64,1) if p>=64 else (63-p,0)
def encode(qp,ops):
    ctx=[init(v,qp) for v in V]
    low,width,n=0,510,9
    for op,bit in ops:
        if op=="t":
            width-=2
            assert bit==0
            while width<256:
                low*=2;width*=2;n+=1
            continue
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


# Synthetic 8x8 CTUs, one CU/TU each, mono or 420, no residual.
# Nonzero angular modes persist from left; above MPM is always DC at CTU top.
# SAO merge left/up is explicitly exercised with type-off parameters.
cases=[]
for i in range(96):
    qp=[0,22,37,51][i%4];cols=2+i%5;rows=2+(i//5)%4
    ch=i%2;bd=8+2*((i//2)%2);sao=(i//4)%2;mode=26 if i%3 else 10
    ops=[];ml=mu=0;previous={}
    for y in range(rows):
        for x in range(cols):
            if sao:
                left=x>0 and (x+y+i)%3==0
                up=y>0 and not left and (x+2*y+i)%2==0
                if x:ops.append((130,int(left)))
                if y and not left:ops.append((130,int(up)))
                ml+=left;mu+=up
                if not left and not up:ops.append((131,0))
            ops.append((115,1)) # 2Nx2N
            # First CTU in each row uses explicit non-MPM mode 10,
            # or MPM index2 for mode26. Subsequent CTUs use left MPM index0.
            if x:
                ops.extend([(116,1),("b",0)])
            elif mode==26:
                ops.extend([(116,1),("b",1),("b",1)])
            else:
                ops.append((116,0));fixed(ops,8,5) # remaining list excludes 0,1,26
            if ch:
                ops.append((117,0));ops.extend([(125,0),(125,0)])
            ops.append((122,0))
            if x+1!=cols or y+1!=rows:ops.append(("t",0))
    raw,_=encode(qp,ops)
    inp=f"{qp} {cols*8} {rows*8} 3 3 {ch} {bd} 2 3 0 0 0 0 1 {sao} {raw.hex()}\n"
    q=run("fixture",inp=inp);n=cols*rows
    assert q.returncode==0,(i,q.stderr)
    v=list(map(int,q.stdout.split()));assert v[:10]==[n,n,n,n,0,0,0,ml,mu,1],(i,v)
    cases.append({"case":i,"ctus":n,"sao_left":ml,"sao_up":mu,"status":"PASS"})
    if i%12==0:
        q=run("fixture",inp=inp.rsplit(" ",1)[0]+" "+raw[:max(1,len(raw)//2)].hex()+"\n")
        assert q.returncode==1 and not q.stdout,(i,q.stdout,q.stderr)
assert sum(z["sao_left"] for z in cases)>0 and sum(z["sao_up"] for z in cases)>0
(out/"synthetic-report.json").write_text(json.dumps({"status":"PASS","cases":cases,"truncated":8},indent=2))
print(f"HEVC multi-CTU synthetic: {len(cases)} slices / {sum(z['ctus'] for z in cases)} CTUs / {sum(z['sao_left'] for z in cases)} left / {sum(z['sao_up'] for z in cases)} up SAO merges; 8 truncated rejected PASS",flush=True)
real=[];files=passed=failed=skip=ctus=0
for directory in corpora:
    for entry in json.loads((directory/"report.json").read_text()):
        p=directory/(entry["name"]+".heic");raw=p.read_bytes();q=run("heif",p)
        assert raw==p.read_bytes(),p
        files+=1
        if q.returncode:
            failed+=1;real.append({"file":p.name,"kind":"PROCESS_FAIL","error":q.stderr});continue
        for line in q.stdout.splitlines():
            cols=line.split()
            if cols[1]=="SLICE":
                v=list(map(int,cols[2:]));assert len(v)==12 and v[0]==v[1] and v[2]>=v[1] and v[3]>=v[2] and v[5]<=v[4] and v[7]>=v[6] and v[10]==1
                passed+=1;ctus+=v[1];real.append({"file":p.name,"item":int(cols[0]),"kind":"SLICE","fields":v})
            elif cols[1]=="SKIP":
                skip+=1;real.append({"file":p.name,"item":int(cols[0]),"kind":"SKIP","flags":int(cols[2])})
            else:
                assert cols[1]=="FAIL",line;failed+=1;real.append({"file":p.name,"item":int(cols[0]),"kind":"FAIL","error":" ".join(cols[2:])})
status="PASS" if (files,passed,failed,skip)==(48,48,0,24) else "FAIL"
(out/"report.json").write_text(json.dumps({"status":status,"files":files,"passed":passed,"failed":failed,"deferred":skip,"ctus":ctus,"real_slice":real},indent=2))
print(f"HEVC full slice gate: {files} HEIC / {passed} complete slices / {ctus} CTUs / {failed} failed / {skip} deferred {status}",flush=True)
if status!="PASS":
    for z in real:
        if z["kind"] in ("FAIL","PROCESS_FAIL"):print(z,flush=True)
    raise SystemExit(1)
