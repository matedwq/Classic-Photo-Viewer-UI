"""Independent PPS writer/reader and actual HEIC parameter set qualification."""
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
class W:
    def __init__(self):self.s=""
    def u(self,v,n=1):assert 0<=v<1<<n;self.s+=f"{v:0{n}b}"
    def ue(self,v):
        s=f"{v+1:b}";self.s+="0"*(len(s)-1)+s
    def se(self,v):self.ue(2*v-1 if v>0 else -2*v)
    def raw(self,stop=True):
        s=self.s+("1" if stop else "0");s+="0"*((-len(s))%8);return bytes(int(s[i:i+8],2) for i in range(0,len(s),8))
class R:
    def __init__(self,raw):self.s="".join(f"{x:08b}" for x in raw);self.p=0
    def u(self,n=1):
        assert self.p+n<=len(self.s)
        v=int(self.s[self.p:self.p+n],2) if n else 0;self.p+=n;return v
    def ue(self):
        k=self.s.index("1",self.p)-self.p;self.p+=k+1;return (1<<k)-1+self.u(k)
    def se(self):
        n=self.ue();return (n+1)//2 if n%2 else -(n//2)
def sps():
    b=W();b.u(0,4);b.u(0,3);b.u(1)
    b.u(1,8);b.u(0x60000000,32);b.u(0x900000000000,48);b.u(120,8)
    for x in (0,1,256,192):b.ue(x)
    b.u(0)
    for x in (2,2,4):b.ue(x)
    b.u(0)
    for x in (4,0,0,0,3,0,3,2,2):b.ue(x)
    b.u(1);b.u(0) # scaling enabled, no SPS lists
    b.u(1);b.u(1);b.u(0);b.ue(0);b.u(0) # AMP SAO PCM RPS long-term
    b.u(1);b.u(1);b.u(0);b.u(0) # temporal MVP, smoothing, VUI, extension
    return b.raw()
def fixture(i,d=""):
    b=W();b.ue(64 if d=="id" else i%64);b.ue(1 if d=="link" else 0)
    b.u(i%2);b.u((i//2)%2);b.u(i%8,3);b.u(1);b.u(i%2)
    b.ue(15 if d=="refs" else 0);b.ue(1);b.se(-39 if d=="qp" else -30+i%10)
    b.u(1);b.u(1);b.u(1);b.ue(4 if d=="depth" else 2)
    b.se(13 if d=="chroma" else -2);b.se(3)
    for x in (1,0,0,i%2):b.u(x)
    tiles=i%3!=0;uniform=i%3==1;b.u(tiles);b.u(i%2)
    if tiles:
        b.ue(4 if d=="tiles" else 1);b.ue(1);b.u(uniform)
        if not uniform:b.ue(3 if d=="extent" else 0);b.ue(0)
        b.u(0)
    b.u(1);b.u(1);b.u(1);b.u(0);b.se(7 if d=="beta" else -2);b.se(3)
    scaling=i%4==3;b.u(scaling)
    if scaling:
        for s in range(4):
            for j in range(0,6,3 if s==3 else 1):
                explicit=(s+j)%2;b.u(explicit)
                if explicit:
                    if s>1:b.se(0)
                    for k in range(16 if s==0 else 64):b.se(k%5-2)
                else:b.ue(7 if d=="scaling" else 0)
    b.u(1);b.ue(5 if d=="merge" else 2);b.u(i%2)
    ext=i%2 or d=="extension";b.u(bool(ext))
    if ext:
        b.u(1);b.u(1 if d=="extension" else 0,7)
        b.ue(1);b.u(0);b.u(1);b.ue(1);b.ue(6 if d=="list" else 1)
        for x in (-2,3,4,-1):b.se(x)
        b.ue(1 if d=="sao" else 0);b.ue(0)
    raw=b.raw(d!="stop")
    return raw+b"\0" if d=="extra" else raw[:2] if d=="truncate" else raw
def expected(raw,sp):
    b=R(raw);r=[b.ue(),b.ue(),b.u(),b.u(),b.u(3),b.u(),b.u(),b.ue(),b.ue(),b.se(),b.u(),b.u()]
    q=b.u();r += [q,b.ue() if q else 0,b.se(),b.se(),*[b.u() for _ in range(4)]]
    tiles,wpp=b.u(),b.u();r += [tiles,wpp]
    ctb=1<<sp[19];cw=(sp[7]+ctb-1)//ctb;ch=(sp[8]+ctb-1)//ctb
    nx,ny,uniform=(b.ue()+1,b.ue()+1,b.u()) if tiles else (1,1,1)
    r.append(uniform)
    for n,size in ((nx,cw),(ny,ch)):
        if uniform:a=[(j+1)*size//n-j*size//n for j in range(n)]
        else:
            a=[b.ue()+1 for _ in range(n-1)];a.append(size-sum(a))
        r += [n,*a]
    across=b.u() if tiles else 1;sl=b.u();control=b.u()
    override,disabled=(b.u(),b.u()) if control else (0,0)
    beta,tc=(b.se(),b.se()) if control and not disabled else (0,0)
    r += [across,sl,control,override,disabled,beta,tc]
    scaling=b.u();mat=[]
    if scaling:
        for s in range(4):
            for j in range(0,6,3 if s==3 else 1):
                mode=b.u();pd=dc=0;ds=[]
                if mode:
                    if s>1:dc=b.se()
                    ds=[b.se() for _ in range(16 if s==0 else 64)]
                else:pd=b.ue()
                mat.append([s,j,mode,pd,dc,len(ds),*ds])
    r += [scaling,len(mat),*sum(mat,[]),b.u(),b.ue()+2,b.u()]
    ext=b.u();rext=0;ts=2;cross=ql=qd=sy=sc=0;offsets=[]
    if ext:
        rext=b.u();assert b.u(7)==0
        if rext:
            if r[11]:ts=b.ue()+2
            cross,ql=b.u(),b.u()
            if ql:
                qd=b.ue();offsets=[[b.se(),b.se()] for _ in range(b.ue()+1)]
            sy,sc=b.ue(),b.ue()
    assert b.u()==1 and len(b.s)-b.p<8 and set(b.s[b.p:])<=set("0")
    return r+[ext,rext,ts,cross,ql,qd,len(offsets),*sum(offsets,[]),sy,sc]
def check(s,p,name,kind):
    sf=out/"sps.rbsp";pf=out/"pps.rbsp";sf.write_bytes(s);pf.write_bytes(p)
    row={"name":name,"kind":kind,"sha256":hashlib.sha256(p).hexdigest(),"status":"FAIL"}
    try:
        q=run(probe,sf,pf)
        if kind=="invalid":assert q.returncode==1 and not q.stdout,(q.returncode,q.stdout)
        else:
            sp=run(prefix,33,sf);assert sp.returncode==0,sp.stderr
            exp=expected(p,list(map(int,sp.stdout.split())))
            assert q.returncode==0,q.stderr
            got=list(map(int,q.stdout.split()));assert got==exp,(got,exp)
            row["fields"]=got
        assert sf.read_bytes()==s and pf.read_bytes()==p;row["status"]="PASS"
    except Exception as e:row["error"]=str(e)
    if row["status"]!="PASS":print(row,flush=True)
    rows.append(row);save()
for i in range(36):check(sps(),fixture(i),f"synthetic-{i}","synthetic")
for i in (11,23,35,47):
    for d in ("id","link","refs","qp","depth","chroma","tiles","extent","beta","scaling","merge","extension","list","sao","stop","extra","truncate"):
        check(sps(),fixture(i,d),f"invalid-{i}-{d}","invalid")
files=actual=0
for directory in (base,extended):
    manifest=json.loads((directory/"report.json").read_text())
    assert len(manifest)==24 and all(x["status"]=="PASS" for x in manifest)
    for item in manifest:
        path=directory/(item["name"]+".heic");raw=path.read_bytes()
        assert hashlib.sha256(raw).hexdigest()==item["sha256"]
        q=run(nal,"heif",path);assert q.returncode==0,q.stderr
        groups={}
        for line in q.stdout.splitlines():
            p=line.split();ident,group,t=map(int,p[:3])
            if group==0 and t in (33,34):groups.setdefault(ident,{}).setdefault(t,[]).append(bytes.fromhex(p[-1]))
        assert groups
        for ident,g in groups.items():
            assert len(g[33])==1 and len(g[34])==1 # current x265 corpus
            check(g[33][0],g[34][0],f"{path.stem}-{ident}-{actual}","encoded");actual+=1
        assert path.read_bytes()==raw;files+=1
counts={k:sum(x["kind"]==k and x["status"]=="PASS" for x in rows) for k in ("synthetic","invalid","encoded")}
print(f"HEVC PPS oracle: {counts}; actual HEIC files={files}, PPS={actual}",flush=True)
assert counts=={"synthetic":36,"invalid":68,"encoded":72} and files==48 and actual==72
