"""Independent bitstring reader for IDR intra headers. Qualified probes provide
SPS/PPS metadata and RBSP, then the original EBSP is reconstructed with exact
prevention positions. No CABAC/pixel validation.
"""
import hashlib
import json
import pathlib
import subprocess
import sys
probe,prefix,core,pps,nal,base,extended,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:9])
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

def encode(raw):
    b=bytearray()
    for x in raw:
        if x<=3 and b[-2:]==b"\0\0":b.append(3)
        b.append(x)
    return bytes(b)
def recover(raw,offsets):
    b=bytearray(raw)
    for x in offsets:b.insert(x,3)
    return bytes(b)
def fields(exe,*args):
    q=run(exe,*args);assert q.returncode==0,q.stderr
    return list(map(int,q.stdout.split()))
def config(sf,pf):
    s=fields(prefix,33,sf);c=fields(core,33,sf);p=fields(pps,sf,pf)
    i=23;nx=p[i];i+=1+nx;ny=p[i];i+=1+ny
    across,sl,control,override,disabled,beta,tc,scaling,count=p[i:i+9];i+=9
    for _ in range(count):i+=6+p[i+5]
    lists,merge,extension,ext,rext,ts,cross,ql=p[i:i+8]
    ctb=1<<s[19];cw=(s[7]+ctb-1)//ctb;ch=(s[8]+ctb-1)//ctb
    return dict(id=p[0],dep=p[2],output=p[3],extra=p[4],init=26+p[9],cb=p[14],cr=p[15],chroma_offsets=p[16],tiles=p[20],wpp=p[21],nx=nx,ny=ny,sl=sl,override=override,disabled=disabled,beta=beta,tc=tc,extension=extension,ql=ql,cw=cw,ch=ch,depth=s[15],chroma=s[5],sep=s[6],sao=c[6])
def expected(n,c):
    payload=n[2:];epb=[i for i in range(2,len(payload)) if payload[i-2:i]==b"\0\0" and payload[i]==3];skip=set(epb)
    raw=bytes(x for i,x in enumerate(payload) if i not in skip);b=R(raw)
    first,prior,pid=b.u(),b.u(),b.ue();address=0
    if not first:
        if c["dep"]:assert b.u()==0
        address=b.u((c["cw"]*c["ch"]-1).bit_length())
    assert b.u(c["extra"])==0
    typ=b.ue();output=b.u() if c["output"] else 1;plane=b.u(2) if c["sep"] else 0
    yl=b.u() if c["sao"] else 0;cl=b.u() if c["sao"] and c["chroma"] and not c["sep"] else 0
    q=b.se();cb,cr=(b.se(),b.se()) if c["chroma_offsets"] else (0,0)
    cu=b.u() if c["ql"] else 0
    override=b.u() if c["override"] else 0;disabled=c["disabled"];beta,tc=c["beta"],c["tc"]
    if override:
        disabled=b.u()
        if not disabled:beta,tc=b.se(),b.se()
    across=b.u() if c["sl"] and (yl or cl or not disabled) else c["sl"]
    entries=[];width=0
    if c["tiles"] or c["wpp"]:
        count=b.ue()
        if count:
            width=b.ue()+1;entries=[b.u(width)+1 for _ in range(count)]
    ext=[b.u(8) for _ in range(b.ue())] if c["extension"] else []
    assert b.u()==1
    assert b.u((-b.p)%8)==0
    rb=b.p//8;eb=rb
    for i in epb:
        if i<eb:eb+=1
    assert rb<len(raw) and sum(entries)<len(payload)-eb
    return [first,prior,pid,address,typ,output,plane,yl,cl,q,c["init"]+q,cb,cr,cu,override,disabled,beta,tc,across,width,len(entries),*entries,len(ext),*ext,rb,eb]
def make(c,i,d=""):
    b=W();first=i%2==0;b.u(first);b.u(0);b.ue(c["id"]+1 if d=="link" else c["id"])
    if not first:
        if c["dep"]:b.u(d=="dependent")
        b.u(0 if d=="address" else 1,(c["cw"]*c["ch"]-1).bit_length())
    for j in range(c["extra"]):b.u(d=="reserved")
    b.ue(1 if d=="type" else 2)
    if c["output"]:b.u(1)
    if c["sep"]:b.u(0,2)
    if c["sao"]:b.u(1)
    if c["sao"] and c["chroma"] and not c["sep"]:b.u(i%2)
    b.se(100 if d=="qp" else 20)
    if c["chroma_offsets"]:b.se(13 if d=="chroma" else 1);b.se(-1)
    if c["ql"]:b.u(1)
    if c["override"]:b.u(1);b.u(0);b.se(7 if d=="beta" else -1);b.se(2)
    if c["sl"]:b.u(1)
    if c["tiles"] or c["wpp"]:
        b.ue(65536 if d=="entries" else 1)
        b.ue(32 if d=="width" else 7);b.u(255 if d=="entry-range" else 1,8)
    if c["extension"]:
        b.ue(257 if d=="extension" else 4)
        for x in (0,0,1,7):b.u(x,8)
    raw=b.raw(d!="alignment")
    if d!="no-data":raw+=b"\x80\0\0\1\x80\x80"
    return bytes([0x02 if d=="nal-type" else 0x26,1])+encode(raw)
def check(sf,pf,n,name,kind,c):
    path=out/"slice.nal";path.write_bytes(n)
    row={"name":name,"kind":kind,"sha256":hashlib.sha256(n).hexdigest(),"status":"FAIL"}
    try:
        q=run(probe,sf,pf,path)
        if kind=="invalid":assert q.returncode==1 and not q.stdout,(q.returncode,q.stdout)
        else:
            exp=expected(n,c);assert q.returncode==0,q.stderr
            got=list(map(int,q.stdout.split()));assert got==exp,(got,exp);row["fields"]=got
        assert path.read_bytes()==n;row["status"]="PASS"
    except Exception as e:row["error"]=str(e)
    if row["status"]!="PASS":print(row,flush=True)
    rows.append(row);save()
sf=out/"sps.rbsp";pf=out/"pps.rbsp";sf.write_bytes(sps())
for i in range(36):
    pf.write_bytes(fixture(i));c=config(sf,pf);check(sf,pf,make(c,i),f"synthetic-{i}","synthetic",c)
for i in (11,23,35,47):
    pf.write_bytes(fixture(i));c=config(sf,pf)
    for d in ("link","dependent","address","reserved","type","qp","chroma","beta","entries","width","entry-range","extension","alignment","no-data","nal-type"):
        check(sf,pf,make(c,i,d),f"invalid-{i}-{d}","invalid",c)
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
            a=line.split();ident,group,t,layer,tid,count=map(int,a[:6])
            rb=bytes.fromhex(a[-1]);epb=list(map(int,a[6:6+count]))
            g=groups.setdefault(ident,{"sps":[],"pps":[],"slice":[]})
            if group==0 and t in (33,34):g["sps" if t==33 else "pps"].append(rb)
            if group==1 and t<32:
                assert t in (19,20) and layer==tid==0,(t,layer,tid)
                g["slice"].append(bytes([t<<1,1])+recover(rb,epb))
        assert groups
        for ident,g in groups.items():
            assert len(g["sps"])==len(g["pps"])==1 and g["slice"]
            sf.write_bytes(g["sps"][0]);pf.write_bytes(g["pps"][0]);c=config(sf,pf)
            for n in g["slice"]:check(sf,pf,n,f"{path.stem}-{ident}-{actual}","encoded",c);actual+=1
        assert path.read_bytes()==raw;files+=1
counts={k:sum(x["kind"]==k and x["status"]=="PASS" for x in rows) for k in ("synthetic","invalid","encoded")}
print(f"HEVC IDR slice oracle: {counts}; actual HEIC files={files}, slices={actual}",flush=True)
assert counts=={"synthetic":36,"invalid":60,"encoded":72} and files==48 and actual==72
