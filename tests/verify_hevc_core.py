"""Independent bitstring oracle for VPS base syntax and SPS core.
Qualified prefix probe supplies offsets only; no VUI/HRD or pixel claims.
"""
import hashlib
import json
import pathlib
import subprocess
import sys
probe,prefix,nal,base,extended,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:7])
out.mkdir(parents=True,exist_ok=True)
rows=[]
def run(exe,*args):return subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=60)
def save():(out/"report.json").write_text(json.dumps(rows,indent=2))
class Reader:
    def __init__(self,raw,p):self.s="".join(f"{x:08b}" for x in raw);self.p=p
    def u(self,n):
        assert self.p+n<=len(self.s)
        v=int(self.s[self.p:self.p+n],2) if n else 0;self.p+=n;return v
    def ue(self):
        n=self.s.index("1",self.p)-self.p;self.p+=n+1;return (1<<n)-1+self.u(n)
    def se(self):
        v=self.ue();return (v+1)//2 if v%2 else -v//2
class Writer:
    def __init__(self):self.s=""
    def u(self,v,n):assert 0<=v<1<<n;self.s+=f"{v:0{n}b}"
    def ue(self,v):
        s=f"{v+1:b}";self.s+="0"*(len(s)-1)+s
    def se(self,v):self.ue(2*v-1 if v>0 else -2*v)
    def raw(self):
        s=self.s+"1";s+="0"*((-len(s))%8);return bytes(int(s[i:i+8],2) for i in range(0,len(s),8))
def expected(t,raw,p):
    b=Reader(raw,p[7] if t==32 else p[24])
    if t==32:
        assert b.u(6)==b.ue()==0
        timing=b.u(1);units=scale=proportional=ticks=0
        if timing:
            units,scale=b.u(32),b.u(32);proportional=b.u(1)
            if proportional:ticks=b.ue()
            assert b.ue()==0
        assert b.u(1)==0 and b.u(1)==1 and set(b.s[b.p:])<=set("0") and len(b.s)-b.p<8
        return [32,p[1],timing,units,scale,proportional,ticks]
    enabled=b.u(1);present=b.u(1) if enabled else 0
    scaling=[]
    if present:
        for s in range(4):
            for m in range(0,6,3 if s==3 else 1):
                explicit=b.u(1);pred=dc=0;deltas=[]
                if explicit:
                    if s>1:dc=b.se()
                    deltas=[b.se() for _ in range(16 if s==0 else 64)]
                else:pred=b.ue()
                scaling.append([s,m,explicit,pred,dc,len(deltas),*deltas])
    amp,sao,pcm=b.u(1),b.u(1),b.u(1)
    pc=[b.u(4)+1,b.u(4)+1] if pcm else [0,0]
    if pcm:
        mn=3+b.ue();pc += [mn,mn+b.ue(),b.u(1)]
    else:pc += [0,0,0]
    refs=[];records=[]
    for i in range(b.ue()):
        pred=b.u(1) if i else 0;shift=0
        if pred:
            sign=b.u(1);shift=(1+b.ue())*(-1 if sign else 1)
            candidates=refs[-1]+[(0,0)]
            pairs=[]
            for d,_ in candidates:
                used=b.u(1);keep=1 if used else b.u(1)
                if keep and d+shift:pairs.append((d+shift,used))
            pairs.sort(key=lambda x:(x[0]>0,abs(x[0])))
        else:
            neg,pos=b.ue(),b.ue();pairs=[]
            for n,sign in ((neg,-1),(pos,1)):
                d=0
                for _ in range(n):
                    d+=sign*(1+b.ue());pairs.append((d,b.u(1)))
        refs.append(pairs)
        records.append([pred,shift,len(pairs),*sum((list(x) for x in pairs),[])])
    lp=b.u(1);lt=[]
    if lp:
        for _ in range(b.ue()):lt += [b.u(p[17]),b.u(1)]
    tm,sm,vui=b.u(1),b.u(1),b.u(1)
    return [33,p[4],b.p,enabled,present,amp,sao,pcm,*pc,tm,sm,vui,len(scaling),*sum(scaling,[]),len(records),*sum(records,[]),lp,len(lt)//2,*lt]
def fixture(t,i,defect=""):
    b=Writer();b.u(i%16,4)
    if t==32:b.u(3,2);b.u(0,6)
    b.u(0,3);b.u(1,1)
    if t==32:b.u(65535,16)
    b.u(1,8);b.u(0x60000000,32);b.u(0x900000000000,48);b.u(120,8)
    if t==33:
        for x in (i%16,1,128,96):b.ue(x)
        b.u(0,1)
        for x in (2,2,4):b.ue(x)
    b.u(0,1)
    for x in (4,0,0):b.ue(x)
    if t==32:
        b.u(int(defect=="layer"),6);b.ue(0);timing=i%2;b.u(timing,1)
        if timing:
            b.u(0 if defect=="zero-timing" else 1001,32);b.u(60000,32);b.u(1,1);b.ue(i);b.ue(int(defect=="hrd"))
        b.u(int(defect=="extension"),1)
        if defect=="stop":
            s=b.s+"0"*(8- len(b.s)%8);return bytes(int(s[j:j+8],2) for j in range(0,len(s),8))
        return b.raw()
    for x in (0,3,0,3,2,2):b.ue(x)
    enabled=i%3!=0;present=i%3==2;b.u(enabled,1)
    if enabled:b.u(present,1)
    if present:
        for s in range(4):
            for m in range(0,6,3 if s==3 else 1):
                explicit=(m+s+i)%2;b.u(explicit,1)
                if explicit:
                    if s>1:b.se(248 if defect=="dc" else 0)
                    for j in range(16 if s==0 else 64):b.se(128 if defect=="delta" else (j%5)-2)
                else:b.ue(7 if defect=="prediction" else 0)
    b.u(i%2,1);b.u(1,1);pcm=i%2;b.u(pcm,1)
    if pcm:
        b.u(15 if defect=="pcm" else 9,4);b.u(9,4);b.ue(0);b.ue(1);b.u(1,1)
    b.ue(65 if defect=="rps-count" else 3)
    b.ue(17 if defect=="negative-count" else 2);b.ue(1)
    b.ue(0);b.u(1,1);b.ue(1);b.u(0,1);b.ue(1);b.u(1,1)
    # Predicted shift +1: [-1,-3,+2,0] -> [-2,+1,+3] (zero excluded).
    b.u(1,1);b.u(0,1);b.ue(0)
    for j in range(4):b.u(1,1)
    # Second prediction -1 exercises derived reference order and use_delta.
    b.u(1,1);b.u(1,1);b.ue(0)
    for j in range(4):
        b.u(j%2,1)
        if not j%2:b.u(1,1)
    b.u(1,1);b.ue(33 if defect=="long-count" else 2)
    b.u(17,8);b.u(1,1);b.u(31,8);b.u(0,1)
    b.u(1,1);b.u(i%2,1);b.u(i%2,1)
    return b.raw()
def check(t,raw,name,kind):
    path=out/"input.rbsp";path.write_bytes(raw)
    row={"name":name,"type":t,"kind":kind,"sha256":hashlib.sha256(raw).hexdigest(),"status":"FAIL"}
    try:
        q=run(probe,t,path)
        if kind=="invalid":assert q.returncode==1 and not q.stdout,(q.returncode,q.stdout)
        else:
            p=run(prefix,t,path);assert p.returncode==0,p.stderr
            exp=expected(t,raw,list(map(int,p.stdout.split())))
            assert q.returncode==0,q.stderr
            got=list(map(int,q.stdout.split()));assert got==exp,(got,exp)
            row["fields"]=got
        assert path.read_bytes()==raw;row["status"]="PASS"
    except Exception as e:row["error"]=str(e)
    if row["status"]!="PASS":print(row,flush=True)
    rows.append(row);save()
for t in (32,33):
    for i in range(24):check(t,fixture(t,i),f"synthetic-{t}-{i}","synthetic")
for i in (5,11,17,23):
    for t,defects in ((32,("layer","zero-timing","hrd","extension","stop","truncate")),(33,("dc","delta","prediction","pcm","rps-count","negative-count","long-count","truncate"))):
        for defect in defects:
            raw=fixture(t,i,defect)
            if defect=="truncate":raw=raw[:15]
            check(t,raw,f"invalid-{t}-{i}-{defect}","invalid")
actual=0;files=0
for directory in (base,extended):
    manifest=json.loads((directory/"report.json").read_text())
    assert len(manifest)==24 and all(x["status"]=="PASS" for x in manifest)
    for item in manifest:
        p=directory/(item["name"]+".heic");raw=p.read_bytes()
        assert hashlib.sha256(raw).hexdigest()==item["sha256"]
        q=run(nal,"heif",p);assert q.returncode==0,q.stderr
        for line in q.stdout.splitlines():
            parts=line.split();ident,group,t=map(int,parts[:3])
            if group==0 and t in (32,33):
                check(t,bytes.fromhex(parts[-1]),f"{p.stem}-{ident}-{t}-{actual}","encoded");actual+=1
        assert p.read_bytes()==raw;files+=1
counts={k:sum(x["kind"]==k and x["status"]=="PASS" for x in rows) for k in ("synthetic","invalid","encoded")}
print(f"HEVC parameter core oracle: {counts}; actual files={files}, parameter sets={actual}",flush=True)
assert counts=={"synthetic":48,"invalid":56,"encoded":144} and files==48 and actual==144
