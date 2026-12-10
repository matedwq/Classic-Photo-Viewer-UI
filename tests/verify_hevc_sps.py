"""SPS VUI/range-extension syntax oracle, independent bitstring tail reader.
The already qualified core probe supplies the tail offset. Synthetic prefix
writer is reused from the preceding test, not a production implementation.
"""
import hashlib
import json
import pathlib
import subprocess
import sys
probe,core,nal,base,extended,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:7])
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
    return b


def make(i,defect=""):
    b=fixture(33,i)
    if i%2:
        b.u(1,1);aspect=255 if i%4==3 else 1;b.u(aspect,8)
        if aspect==255:b.u(4,16);b.u(3,16)
        b.u(1,1);b.u(i%3==0,1)
        b.u(1,1);b.u(5,3);b.u(i%4==3,1);b.u(1,1)
        b.u(9,8);b.u(16,8);b.u(9,8)
        b.u(1,1);b.ue(6 if defect=="chroma" else i%6);b.ue(2)
        b.u(0,1);b.u(0,1);b.u(1,1)
        b.u(1,1)
        for x in (128 if defect=="window" else 1,2,3,4):b.ue(x)
        b.u(1,1);b.u(0 if defect=="clock" else 1001,32);b.u(60000,32)
        b.u(1,1);b.ue(i);b.u(defect=="hrd",1)
        b.u(1,1);b.u(1,1);b.u(0,1);b.u(1,1)
        for x in (4096 if defect=="segmentation" else 128,2,1,15,16):b.ue(x)
    # Range flag combinations including each individual tool.
    ext=i%3!=0 or defect=="unsupported"
    b.u(ext,1)
    if ext:
        rext=i%3==2;b.u(rext,1);b.u(1 if defect=="unsupported" else 0,7)
        if rext:b.u(1<<((i//3)%9),9)
    if defect=="stop":
        s=b.s+"0"*(8-len(b.s)%8);return bytes(int(s[j:j+8],2) for j in range(0,len(s),8))
    raw=b.raw()
    if defect=="extra":return raw+b"\0"
    if defect=="truncate":return raw[:15]
    return raw
def expected(raw,p):
    b=Reader(raw,p[2]);v=[]
    if p[15]:
        ap=b.u(1);a=b.u(8) if ap else 0;sw,sh=(b.u(16),b.u(16)) if a==255 else (0,0)
        op=b.u(1);oa=b.u(1) if op else 0
        sp=b.u(1);vf,fr,cp=(b.u(3),b.u(1),b.u(1)) if sp else (5,0,0)
        pr,tr,ma=(b.u(8),b.u(8),b.u(8)) if cp else (2,2,2)
        cl=b.u(1);ct,cb=(b.ue(),b.ue()) if cl else (0,0)
        nc,fs,ffi,win=[b.u(1) for _ in range(4)]
        offsets=[b.ue() for _ in range(4)] if win else [0]*4
        timing=b.u(1);units=scale=prop=ticks=0
        if timing:
            units,scale,prop=b.u(32),b.u(32),b.u(1)
            if prop:ticks=b.ue()
            assert b.u(1)==0
        res=b.u(1)
        restrictions=[b.u(1),b.u(1),b.u(1),*[b.ue() for _ in range(5)]] if res else [0,1,0,0,2,1,15,15]
        v=[ap,a,sw,sh,op,oa,sp,vf,fr,cp,pr,tr,ma,cl,ct,cb,nc,fs,ffi,win,*offsets,timing,units,scale,prop,ticks,res,*restrictions]
    ext=b.u(1);rext=flags=0
    if ext:
        rext=b.u(1);assert b.u(7)==0
        if rext:flags=b.u(9)
    assert b.u(1)==1 and len(b.s)-b.p<8 and set(b.s[b.p:])<=set("0")
    return [p[1],p[15],ext,rext,flags,*v]
def check(raw,name,kind):
    path=out/"input.rbsp";path.write_bytes(raw)
    row={"name":name,"kind":kind,"sha256":hashlib.sha256(raw).hexdigest(),"status":"FAIL"}
    try:
        q=run(probe,path)
        if kind=="invalid":assert q.returncode==1 and not q.stdout,(q.returncode,q.stdout)
        else:
            c=run(core,33,path);assert c.returncode==0,c.stderr
            exp=expected(raw,list(map(int,c.stdout.split())))
            assert q.returncode==0,q.stderr
            got=list(map(int,q.stdout.split()));assert got==exp,(got,exp)
            row["fields"]=got
        assert path.read_bytes()==raw;row["status"]="PASS"
    except Exception as e:row["error"]=str(e)
    if row["status"]!="PASS":print(row,flush=True)
    rows.append(row);save()
for i in range(36):check(make(i),f"synthetic-{i}","synthetic")
for i in (5,11,17,23):
    for d in ("chroma","window","clock","hrd","segmentation","unsupported","stop","extra","truncate"):
        check(make(i,d),f"invalid-{i}-{d}","invalid")
actual=files=0
for directory in (base,extended):
    manifest=json.loads((directory/"report.json").read_text())
    assert len(manifest)==24 and all(x["status"]=="PASS" for x in manifest)
    for item in manifest:
        p=directory/(item["name"]+".heic");raw=p.read_bytes()
        assert hashlib.sha256(raw).hexdigest()==item["sha256"]
        q=run(nal,"heif",p);assert q.returncode==0,q.stderr
        for line in q.stdout.splitlines():
            parts=line.split();ident,group,t=map(int,parts[:3])
            if group==0 and t==33:
                check(bytes.fromhex(parts[-1]),f"{p.stem}-{ident}-{actual}","encoded");actual+=1
        assert p.read_bytes()==raw;files+=1
counts={k:sum(x["kind"]==k and x["status"]=="PASS" for x in rows) for k in ("synthetic","invalid","encoded")}
print(f"HEVC SPS VUI oracle: {counts}; actual HEIC files={files}, SPS={actual}",flush=True)
assert counts=={"synthetic":36,"invalid":36,"encoded":72} and files==48 and actual==72
