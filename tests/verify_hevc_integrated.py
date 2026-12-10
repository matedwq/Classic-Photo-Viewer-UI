"""First CTU integration oracle: complete synthetic CTUs, real CTU structural gate."""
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
V=[91,171,134,141,111,111,125,110,110,94,124,108,124,107,125,141,179,153,125,107,125,141,179,153,125,107,125,141,179,153,125,140,139,182,182,152,136,152,136,153,136,139,111,136,139,111,110,110,124,125,140,153,125,127,140,109,111,143,127,111,79,108,123,63,110,110,124,125,140,153,125,127,140,109,111,143,127,111,79,108,123,63,140,92,137,138,140,152,138,139,153,74,149,92,139,107,122,152,140,179,166,182,140,227,122,197,138,153,136,167,152,152,139,141,157,184,184,63,153,138,138,111,141,154,154,94,138,182,154,154]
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

# Context slots 112..117 CU, 118..129 TU.
rng=random.Random(2658);reports=[]
for i in range(192):
    qp=[0,22,37,51][i%4];ctb=3+(i//4)%4;side=1<<ctb
    w=side if i%3 else max(8,side-8);h=side if i%5 else max(8,side-8)
    ch=(i//2)%2;bd=8+2*(i%2);en=(i//7)%2
    qdep=(i//11)%(ctb-2) if en else 0
    mi=2;ma=3+(i//13)%3;md=(i//17)%4;hide=i%2
    ops=[];rows=[];depths={};current=None;qpcoded=False;delta=0
    cus=tus=qgs=qpreads=blocks=nz=0
    def bit(k):
        v=rng.randrange(2);ops.append((k,v));return v
    def residual(comp,log):
        global blocks,nz
        # DC-only residuals isolate context persistence and interleaving.
        v=rng.choice([-4,-3,-2,-1,1,2,3,4])
        ix=15 if comp else [0,3,6,10][log-2]
        ops.extend([(46+ix,0),(64+ix,0),(82+(16 if comp else 0)+1,int(abs(v)>1))])
        if abs(v)>1:ops.append((106+(4 if comp else 0),int(abs(v)>2)))
        ops.append(("b",int(v<0)))
        if abs(v)>2:remainder(ops,abs(v)-3,0)
        rows.append(["R",comp,log,v,*([0]*((1<<(2*log))-1))]);blocks+=1;nz+=1
    def walk_tu(x,y,log,d,idx,nxn,cb,cr,origin):
        global qpcoded,delta,tus,qpreads
        forced=log>ma or (nxn and d==0)
        split=forced or (log>mi and d<md+nxn and bit(118+5-log))
        if ch and log>2:
            cb=cb and bit(125+d);cr=cr and bit(125+d)
        if split:
            half=1<<(log-1)
            for j in range(4):walk_tu(x+j%2*half,y+j//2*half,log-1,d+1,j,nxn,cb,cr,origin)
            return
        l=bit(121+int(d==0));cx=cy=cn=bc=rc=read=0
        if ch and (log>2 or idx==3):
            cn=max(2,log-1);cx=(x-(4 if log==2 else 0))//2;cy=(y-(4 if log==2 else 0))//2
            bc=int(cb);rc=int(cr)
        if en and not qpcoded and (l or cb or cr):
            delta=rng.choice([-2,-1,0,1,2])
            m=abs(delta)
            for j in range(m):ops.append((123+int(j>0),1))
            ops.append((123+int(m>0),0))
            if m:ops.append(("b",int(delta<0)))
            read=1;qpcoded=True;qpreads+=1
        rows.append(["TU",x,y,log,d,cx,cy,cn,l,bc,rc,read,delta,*origin,1,1 if ch else 0])
        tus+=1
        if l:residual(0,log)
        if bc:residual(1,cn)
        if rc:residual(2,cn)
    def walk_cu(x,y,log,d):
        global current,qpcoded,delta,cus,qgs
        n=1<<log
        if log==3:split=False
        elif x+n>w or y+n>h:split=True
        else:
            inc=sum(depths.get(p,-1)>d for p in [(x-1,y),(x,y-1)])
            split=i%5==0 or (i%5!=1 and rng.randrange(2)==1)
            ops.append((112+inc,int(split)))
        if split:
            half=n//2
            for j in range(4):
                xx=x+j%2*half;yy=y+j//2*half
                if xx<w and yy<h:walk_cu(xx,yy,log-1,d+1)
            return
        nxn=int(log==3 and rng.randrange(2)==1)
        if log==3:ops.append((115,1-nxn))
        count=4 if nxn else 1
        # Every luma neighbour and PU is DC: MPM [planar,DC,vertical], index 1.
        ops.extend([(116,1)]*count)
        for j in range(count):ops.extend([("b",1),("b",0)])
        if ch:ops.append((117,0))
        qsize=side>>qdep;origin=(x//qsize*qsize,y//qsize*qsize)
        if current!=origin:current=origin;qpcoded=False;delta=0;qgs+=1
        row=["CU",x,y,log,d,nxn,0];rows.append(row);before=tus;cus+=1
        walk_tu(x,y,log,0,0,nxn,bool(ch),bool(ch),origin);row[-1]=tus-before
        for yy in range(y,y+n):
            for xx in range(x,x+n):depths[xx,yy]=d
    walk_cu(0,0,ctb,0)
    raw,bits=encode(qp,ops)
    inp=f"{qp} {w} {h} 3 {ctb} {ch} {bd} {mi} {ma} {md} {en} {qdep} {hide} 1 {raw.hex()}\n"
    q=run("fixture",inp=inp)
    expected=[["CTU",cus,qgs,qpreads,blocks,nz,bits,1],*rows]
    got=[l.split() for l in q.stdout.splitlines()]
    assert q.returncode==0 and got==[list(map(str,l)) for l in expected],(i,q.stderr,q.stdout[:1000],expected[:5])
    reports.append({"case":i,"cus":cus,"tus":tus,"qgs":qgs,"qp_reads":qpreads,"blocks":blocks,"status":"PASS"})
    if i%24==0:
        # Same valid stream with deliberately contradictory termination expectation.
        bad=inp.rsplit(" 1 ",1)
        assert len(bad)==2
        q=run("fixture",inp=" 0 ".join(bad))
        assert q.returncode==1 and not q.stdout and "end_of_slice" in q.stderr,(i,q.stderr)

# Explicit angular chroma, rank-one AC coefficient. In 4:2:0, an 8x8
# chroma TB must use diagonal scan even when its intra mode is angular.
# For 4x4 the angular scan remains enabled. Exercise both components.
angular=[]
for log in (3,4,5):
    for mode,code in ((10,2),(26,1)):
        for comp in (1,2):
            qp=22;side=1<<log;clog=log-1;n=1<<clog
            ops=[]
            if log>3:ops.append((112,0)) # root not split
            else:ops.append((115,1)) # 2Nx2N
            ops.extend([(116,1),("b",1),("b",0),(117,1)])
            fixed(ops,code,2)
            # Intra transform depth zero, max TU equals CU: no split bin.
            ops.extend([(125,int(comp==1)),(125,int(comp==2)),(122,0)])
            scan=0 if clog>=3 else 2 if mode==10 else 1
            # Diagonal and vertical physical rank 1=(0,1); horizontal=(1,0).
            x,y=(1,0) if scan==1 else (0,1)
            sx,sy=(y,x) if scan==2 else (x,y)
            tab=C[clog]
            for off,pos in ((46,sx),(64,sy)):
                ops.extend((off+tab[k],1) for k in range(pos))
                ops.append((off+tab[pos],0))
            ops.extend([(31,0),(99,0),("b",0)]) # origin not significant, magnitude 1, positive
            raw,bits=encode(qp,ops)
            inp=f"{qp} {side} {side} 3 {log} 1 8 2 {log} 0 0 0 0 1 {raw.hex()}\n"
            q=run("fixture",inp=inp)
            raster=[0]*(n*n);raster[y*n+x]=1
            expected=[["CTU",1,1,0,1,1,bits,1],["CU",0,0,log,0,0,1],
                      ["TU",0,0,log,0,0,0,clog,0,int(comp==1),int(comp==2),0,0,0,0,1,mode],
                      ["R",comp,clog,*raster]]
            assert q.returncode==0 and [l.split() for l in q.stdout.splitlines()]==[list(map(str,l)) for l in expected],(log,mode,comp,q.stderr,q.stdout,expected)
            angular.append({"luma_log2":log,"chroma_log2":clog,"component":comp,"mode":mode,"scan":scan,"status":"PASS"})
assert len(angular)==12
print("HEVC integrated angular chroma: 12 AC vectors exact PASS",flush=True)

totals={k:sum(z[k] for z in reports) for k in ("cus","tus","qgs","qp_reads","blocks")}
assert len(reports)==192 and totals["qp_reads"]>0 and totals["blocks"]>0
(out/"synthetic-report.json").write_text(json.dumps({"status":"PASS","synthetic":reports,"totals":totals,"negative_termination":8,"angular_chroma":angular},indent=2))
print(f"HEVC integrated synthetic: {len(reports)} CTUs / {totals} exact; 8 wrong termination expectations rejected PASS",flush=True)
real=[];files=passed=failed=skip=0
for directory in corpora:
    for entry in json.loads((directory/"report.json").read_text()):
        p=directory/(entry["name"]+".heic");raw=p.read_bytes();q=run("heif",p)
        assert raw==p.read_bytes(),p
        if q.returncode:
            failed+=1;real.append({"file":p.name,"kind":"PROCESS_FAIL","error":q.stderr});files+=1;continue
        for line in q.stdout.splitlines():
            cols=line.split()
            if cols[1]=="CTU":
                v=list(map(int,cols[2:]));assert len(v)==8 and v[0]>0 and v[1]>=v[0] and v[2]>0 and v[3]<=v[2] and v[4]<=3*v[1] and v[5]>=v[4]
                passed+=1;real.append({"file":p.name,"item":int(cols[0]),"kind":"CTU","fields":v})
            elif cols[1]=="SKIP":
                skip+=1;real.append({"file":p.name,"item":int(cols[0]),"kind":"SKIP","flags":int(cols[2])})
            else:
                assert cols[1]=="FAIL",line;failed+=1;real.append({"file":p.name,"item":int(cols[0]),"kind":"FAIL","error":" ".join(cols[2:])})
        files+=1
status="PASS" if (files,passed,failed,skip)==(48,48,0,24) else "FAIL"
(out/"report.json").write_text(json.dumps({"status":status,"synthetic":totals,"angular_chroma":angular,"files":files,"passed":passed,"failed":failed,"deferred":skip,"real_first_ctu":real},indent=2))
print(f"HEVC integrated first CTU gate: {files} HEIC / {passed} complete first CTU / {failed} failed / {skip} deferred {status}",flush=True)
if status!="PASS":
    for z in real:
        if z["kind"] in ("FAIL","PROCESS_FAIL"):print(z,flush=True)
    raise SystemExit(1)
