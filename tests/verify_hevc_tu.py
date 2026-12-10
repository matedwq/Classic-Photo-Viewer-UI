"""Synthetic transform syntax encoder without coefficient bins.
Actual HEIC replay is first-TU prefix smoke only."""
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
    ctx={k:init(v,qp) for k,v in enumerate([153,138,138,111,141,154,154,94,138,182,154,154])}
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
    return subprocess.run([str(probe),*map(str,args)],input=inp,text=True,capture_output=True,timeout=30)
rng=random.Random(2654);report=[]
for i in range(256):
    qp=[0,22,37,51][i%4];log=3+(i//4)%4;nxn=int(log==3 and (i//16)%2)
    mi=2;ma=3+(i//32)%3;md=(i//7)%5;ch=(i//2)%2;bd=8+2*(i%2);en=(i//11)%2
    ops=[];expected=[];coded=False;delta=0
    def bit(ctx):
        v=rng.randrange(2);ops.append((ctx,v));return v
    def qp_code(v):
        mag=abs(v);n=min(mag,5)
        for j in range(n):ops.append((5+int(j>0),1))
        if n<5:ops.append((5+int(n>0),0))
        else:
            rem=mag-5;k=(rem+1).bit_length()-1
            ops.extend([("b",1)]*k+[("b",0)])
            suffix=rem+1-(1<<k)
            ops.extend(("b",(suffix>>j)&1) for j in range(k-1,-1,-1))
        if mag:ops.append(("b",int(v<0)))
    def walk(x,y,n,d,idx,cb,cr):
        global coded,delta
        forced=n>ma or (nxn and d==0)
        split=forced or (n>mi and d<md+nxn and bit(5-n))
        if ch and n>2:
            cb=cb and bit(7+d);cr=cr and bit(7+d)
        if split:
            h=1<<(n-1)
            for j in range(4):walk(x+j%2*h,y+j//2*h,n-1,d+1,j,cb,cr)
            return
        l=bit(3+int(d==0));cx=cy=cn=0;bc=rc=0;read=0
        if ch and (n>2 or idx==3):
            cn=max(2,n-1);cx=(x-(4 if n==2 else 0))//2;cy=(y-(4 if n==2 else 0))//2
            bc=int(cb);rc=int(cr)
        if en and not coded and (l or cb or cr):
            extra=3*(bd-8)
            delta=[0,1,-1,4,-5,5,10,-17,25+extra,-26-extra][i%10]
            qp_code(delta);coded=True;read=1
        expected.append([x,y,n,d,cx,cy,cn,l,bc,rc,read,delta])
    walk(0,0,log,0,0,bool(ch),bool(ch))
    raw,bits=encode(qp,ops)
    inp=f"{qp} {log} {nxn} {mi} {ma} {md} {ch} {bd} {en} {raw.hex()}\n"
    q=run("fixture",inp=inp);lines=q.stdout.splitlines()
    assert q.returncode==0 and lines[-1]==f"BITS {bits}" and [list(map(int,l.split())) for l in lines[:-1]]==expected,(i,q.stderr,q.stdout,expected)
    report.append({"case":i,"leaves":len(expected),"qp_reads":sum(x[10] for x in expected),"delta":delta,"status":"PASS"})
invalid=["22 2 0 2 5 0 0 8 0 fe80","22 7 0 2 5 0 0 8 0 fe80","22 3 0 1 5 0 0 8 0 fe80",
         "22 3 0 2 6 0 0 8 0 fe80","22 3 0 2 5 5 0 8 0 fe80","22 3 0 2 5 0 2 8 0 fe80",
         "22 3 0 2 5 0 0 12 0 fe80","22 3 0 2 5 0 0 8 0 ff00","22 3 0 2 5 0 0 8 0 00",
         "22 3 0 2 5 0 0 8 0 0000"]
for inp in invalid:
    q=run("fixture",inp=inp+"\n");assert q.returncode==1 and not q.stdout,(inp,q.stdout,q.stderr)
# Explicit out-of-range positive/negative QP and overlong suffix.
for mag,sign in [(26,0),(27,1),(132,0)]:
    rem=mag-5;k=(rem+1).bit_length()-1
    ops=[(4,1),(5,1)]+[(6,1)]*4+[("b",1)]*k+[("b",0)]
    ops.extend(("b",((rem+1-(1<<k))>>j)&1) for j in range(k-1,-1,-1));ops.append(("b",sign))
    raw,_=encode(22,ops)
    q=run("fixture",inp=f"22 3 0 2 5 0 0 8 1 {raw.hex()}\n")
    assert q.returncode==1 and not q.stdout,(mag,q.stdout,q.stderr)
    invalid.append(str(mag))
real=[];files=prefix=skip=0
for directory in (base,extended):
    for entry in json.loads((directory/"report.json").read_text()):
        p=directory/(entry["name"]+".heic");raw=p.read_bytes();q=run("heif",p)
        assert q.returncode==0 and raw==p.read_bytes(),(p,q.stderr)
        for line in q.stdout.splitlines():
            cols=line.split()
            if cols[1]=="PREFIX":
                assert len(cols)==15,line
                v=list(map(int,cols[3:]));assert v[:2]==[0,0] and 2<=v[2]<=5
                prefix+=1
            else:assert cols[1]=="SKIP",line;skip+=1
            real.append({"file":p.name,"item":int(cols[0]),"kind":cols[1],"fields":list(map(int,cols[2:]))})
        files+=1
assert (files,prefix,skip)==(48,48,24)
leaves=sum(x["leaves"] for x in report);qps=sum(x["qp_reads"] for x in report)
assert qps>0
(out/"report.json").write_text(json.dumps({"synthetic":report,"leaves":leaves,"qp_reads":qps,"invalid":len(invalid),"real_prefix_smoke":real},indent=2))
print(f"HEVC TU oracle: {len(report)} synthetic trees / {leaves} leaves / {qps} QP deltas exact, {len(invalid)} rejected; {files} HEIC / {prefix} first TU smoke / {skip} deferred PASS")
