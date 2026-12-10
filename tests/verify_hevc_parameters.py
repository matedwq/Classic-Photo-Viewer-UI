"""HEVC VPS/SPS prefix syntax. Python bitstring reader independent of C++.
Real RBSP ranges supplied by qualified NAL probe; no full parameter-set validation.
"""
import hashlib
import json
import pathlib
import subprocess
import sys
probe,nal,base,extended,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:6])
out.mkdir(parents=True,exist_ok=True)
rows=[]
def run(exe,*args):return subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=60)
def save():(out/"report.json").write_text(json.dumps(rows,indent=2))
class Reader:
    def __init__(self,raw):self.s="".join(f"{x:08b}" for x in raw);self.p=0
    def u(self,n):
        assert self.p+n<=len(self.s)
        v=int(self.s[self.p:self.p+n],2) if n else 0;self.p+=n;return v
    def ue(self):
        start=self.p;one=self.s.index("1",start);self.p=one+1
        n=one-start;return (1<<n)-1+self.u(n)
def ptl(b,n):
    def prof():return [b.u(2),b.u(1),b.u(5),b.u(32),b.u(48)]
    general=prof()+[b.u(8),n-1]
    flags=[(b.u(1),b.u(1)) for _ in range(n-1)]
    if n>1:assert b.u(2*(9-n))==0
    for p,l in flags:
        general += [p,l]
        if p:general+=prof()
        if l:general+=[b.u(8)]
    return general
def order(b,n):
    first=0 if b.u(1) else n-1
    r=[[b.ue(),b.ue(),b.ue()] for _ in range(first,n)]
    return [n,*sum([r[0]]*first+r,[])]
def expected(t,raw):
    b=Reader(raw)
    v=b.u(4)
    if t==32:
        internal=b.u(1);available=b.u(1);layers=b.u(6)+1;n=b.u(3)+1;nested=b.u(1)
        assert b.u(16)==65535
        p=ptl(b,n);o=order(b,n)
        return [t,v,layers,n,internal,available,nested,b.p,*p,*o]
    n=b.u(3)+1;nested=b.u(1);p=ptl(b,n)
    ident=b.ue();ch=b.ue();sep=b.u(1) if ch==3 else 0
    w,h=b.ue(),b.ue();l,r,top,bot=[b.ue() for _ in range(4)] if b.u(1) else [0]*4
    ca=0 if sep else ch
    dw=w-(l+r)*(2 if ca in (1,2) else 1);dh=h-(top+bot)*(2 if ca==1 else 1)
    ld,cd,poc=b.ue()+8,b.ue()+8,b.ue()+4;o=order(b,n)
    cb=b.ue()+3;ctb=cb+b.ue();tb=b.ue()+2;mtb=tb+b.ue();inter,intra=b.ue(),b.ue()
    return [t,v,n,nested,ident,ch,sep,w,h,l,r,top,bot,dw,dh,ld,cd,poc,cb,ctb,tb,mtb,inter,intra,b.p,*p,*o]
class Writer:
    def __init__(self):self.s=""
    def u(self,v,n):assert 0<=v<1<<n;self.s+=f"{v:0{n}b}"
    def ue(self,v):
        s=f"{v+1:b}";self.s+="0"*(len(s)-1)+s
    def raw(self):
        s=self.s+"1";s+="0"*((-len(s))%8);return bytes(int(s[i:i+8],2) for i in range(0,len(s),8))
def fixture(t,i,defect=""):
    b=Writer();n=1+i%3;v=i%16;b.u(v,4)
    if t==32:
        b.u(1,1);b.u(1,1);b.u(i%4,6)
    b.u(7 if defect=="layers" else n-1,3);b.u(1,1)
    if t==32:b.u(0 if defect=="vps-reserved" else 65535,16)
    def prof(j):
        b.u(j%4,2);b.u(j%2,1);b.u(1+j%2,5);b.u(0x60000000,32);b.u(0x900000000000+j,48)
    prof(i);b.u(120,8)
    flags=[(int((i+j)%2==0),int((i+j)%3!=0)) for j in range(n-1)]
    for p,l in flags:b.u(p,1);b.u(l,1)
    if n>1:b.u(1 if defect=="ptl-reserved" else 0,2*(9-n))
    for j,(p,l) in enumerate(flags):
        if p:prof(i+j+1)
        if l:b.u(90+j,8)
    if t==33:
        ch=i%4;sep=int(ch==3 and i%8==7)
        b.ue(16 if defect=="sps-id" else v);b.ue(4 if defect=="chroma" else ch)
        if ch==3:b.u(sep,1)
        b.ue(0 if defect=="width" else 128+i*8);b.ue(96)
        b.u(1,1)
        for x in (65535 if defect=="crop" else 1,2,3,4):b.ue(x)
        for x in (9 if defect=="depth" else i%3*2,i%3*2,4):b.ue(x)
    all_layers=i%2;b.u(all_layers,1)
    for j in range(0 if all_layers else n-1,n):
        b.ue(16 if defect=="dpb" else 4);b.ue(5 if defect=="reorder" else j);b.ue(i)
    if t==33:
        for x in (0,4 if defect=="ctb" else 3,0,4 if defect=="transform" else 3,5 if defect=="hierarchy" else 2,2):b.ue(x)
    return b.raw()
def compare(t,raw,name,kind,exp=None):
    path=out/"input.rbsp";path.write_bytes(raw)
    row={"name":name,"kind":kind,"type":t,"sha256":hashlib.sha256(raw).hexdigest(),"status":"FAIL"}
    try:
        q=run(probe,t,path)
        if kind=="invalid":assert q.returncode==1 and not q.stdout,(q.returncode,q.stdout)
        else:
            assert q.returncode==0,q.stderr
            got=list(map(int,q.stdout.split()));assert got==exp,(got,exp)
            row["fields"]=got
        assert path.read_bytes()==raw;row["status"]="PASS"
    except Exception as e:row["error"]=str(e)
    if row["status"]!="PASS":print(row,flush=True)
    rows.append(row);save()
    return row
for t in (32,33):
    for i in range(24):
        raw=fixture(t,i);compare(t,raw,f"synthetic-{t}-{i}","synthetic",expected(t,raw))
for i in (1,4,7,10):
    for t,defects in ((32,("layers","vps-reserved","ptl-reserved","dpb","reorder","truncate")),(33,("layers","ptl-reserved","sps-id","chroma","width","crop","depth","dpb","reorder","ctb","transform","hierarchy","truncate"))):
        for defect in defects:
            raw=fixture(t,i,defect)
            if defect=="truncate":raw=raw[:3]
            compare(t,raw,f"invalid-{t}-{i}-{defect}","invalid")
files=0;actual=0
for directory in (base,extended):
    manifest=json.loads((directory/"report.json").read_text())
    assert len(manifest)==24 and all(x["status"]=="PASS" for x in manifest)
    for item in manifest:
        path=directory/(item["name"]+".heic");original=path.read_bytes()
        assert hashlib.sha256(original).hexdigest()==item["sha256"]
        q=run(nal,"heif",path);assert q.returncode==0,q.stderr
        groups={}
        for line in q.stdout.splitlines():
            parts=line.split();ident,group,t=map(int,parts[:3])
            if group!=0 or t not in (32,33):continue
            raw=bytes.fromhex(parts[-1]);exp=expected(t,raw)
            row=compare(t,raw,f"{path.stem}-{ident}-{t}-{actual}","encoded",exp)
            groups.setdefault(ident,{}).setdefault(t,[]).append(exp);actual+=1
        assert groups and item["reference"][0] in groups
        for ident,g in groups.items():
            assert 32 in g and 33 in g
            for s in g[33]:
                assert any(v[1]==s[1] and v[3]>=s[2] for v in g[32])
                if ident==item["reference"][0]:assert s[15:17]==item["reference"][3:5]
        assert path.read_bytes()==original
        files+=1
counts={k:sum(x["kind"]==k and x["status"]=="PASS" for x in rows) for k in ("synthetic","invalid","encoded")}
print(f"HEVC parameter prefix oracle: {counts}; actual HEIC files={files}, parameter sets={actual}",flush=True)
assert counts=={"synthetic":48,"invalid":76,"encoded":actual} and files==48 and actual>=144
