"""Independent synthetic picture linkage writer, plus actual HEIC replay
against already qualified prefix and slice header outputs. CTB intervals are
expected address intervals, not evidence of decoded CTB coverage."""
import hashlib
import json
import pathlib
import subprocess
import sys
probe,prefix,nal,base,extended,slice_report,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:8])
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

def wrap(t,raw):return bytes([t<<1,1])+encode(raw)
def vps():
    b=W();b.u(0,4);b.u(3,2);b.u(0,6);b.u(0,3);b.u(1);b.u(65535,16)
    b.u(1,8);b.u(0x60000000,32);b.u(0x900000000000,48);b.u(120,8)
    b.u(0)
    for x in (4,0,0):b.ue(x)
    b.u(0,6);b.ue(0);b.u(0);b.u(0)
    return wrap(32,b.raw())
def pps_simple(tiles=False,pid=0,sid=0):
    b=W();b.ue(pid);b.ue(sid);b.u(0);b.u(0);b.u(0,3);b.u(0);b.u(0)
    b.ue(0);b.ue(0);b.se(0);b.u(0);b.u(0);b.u(0);b.se(0);b.se(0)
    for _ in range(4):b.u(0)
    b.u(tiles);b.u(0)
    if tiles:b.ue(1);b.ue(0);b.u(1);b.u(1)
    b.u(0);b.u(0);b.u(0);b.u(0);b.ue(0);b.u(0);b.u(0)
    return wrap(34,b.raw())
def slice_nal(first,address,tiles,qp=0,t=19,pid=0):
    b=W();b.u(first);b.u(0);b.ue(pid)
    if not first:b.u(address,4)
    b.ue(2);b.u(0);b.u(0);b.se(qp)
    if tiles:b.ue(0)
    h=b.raw();raw=h+b"\x80"
    return wrap(t,raw),len(h),len(encode(h)),len(raw)
def framed(n):return len(n).to_bytes(4,"big")+n
def fixture(i,d=""):
    tiles=bool(i%2);pid=i%4
    config=[vps(),wrap(33,sps()),pps_simple(tiles,pid)]
    # Order independent config arrays.
    if i%3:config=config[::-1]
    addresses=[0,4,2] if tiles else [0,2,5]
    if i%3==0:addresses=[0]
    entries=[]
    for j,addr in enumerate(addresses):
        n,rb,eb,size=slice_nal(j==0,addr,tiles,i%6,19,pid)
        x,y=addr%4,addr//4;ts=(x//2)*6+y*2+x%2 if tiles else addr
        entries.append((n,[19,addr,ts,12,26+i%6,rb,eb,size,0]))
    for j in range(len(entries)-1):entries[j][1][3]=entries[j+1][1][2]
    samples=[n for n,_ in entries]
    if d=="missing-vps":config=[n for n in config if n[0]>>1!=32]
    if d=="missing-sps":config=[n for n in config if n[0]>>1!=33]
    if d=="duplicate":config.append(pps_simple(tiles,pid))
    if d=="bad-sps-link":config=[n for n in config if n[0]>>1!=34]+[pps_simple(tiles,pid,1)]
    if d=="missing-first":samples=[slice_nal(False,1,tiles,pid=pid)[0]]
    if d=="repeated-first":samples.append(samples[0])
    if d=="order":samples=[samples[0],slice_nal(False,5,tiles,pid=pid)[0],slice_nal(False,1,tiles,pid=pid)[0]]
    if d=="mixed-type":samples.append(slice_nal(False,1,tiles,t=20,pid=pid)[0])
    if d=="unknown-pps":samples=[slice_nal(True,0,tiles,pid=pid+1)[0]]
    if d=="inband":samples.insert(0,pps_simple(tiles,pid))
    if d=="no-slice":samples=[b"\x4e\x01\x80"]
    if d=="suffix-order":samples=[samples[0],b"\x50\x01\x80",slice_nal(False,1,tiles,pid=pid)[0]]
    raw=bytes([len(config)])+b"".join(map(framed,config))+b"".join(map(framed,samples))
    return raw,[[7,0,0,pid,256,192,256,192,10,10,1,4,3,len(entries)],*[e for _,e in entries]]
def compare(path,mode,expected,kind,name=None):
    raw=path.read_bytes();row={"name":name or path.name,"kind":kind,"sha256":hashlib.sha256(raw).hexdigest(),"status":"FAIL"}
    try:
        q=run(probe,mode,path)
        if kind=="invalid":assert q.returncode==1 and not q.stdout,(q.returncode,q.stdout)
        else:
            assert q.returncode==0,q.stderr
            got=[list(map(int,l.split())) for l in q.stdout.splitlines()]
            assert got==expected,(got,expected)
            row["pictures"]=sum(len(x)==14 for x in got)
        assert path.read_bytes()==raw
        row["status"]="PASS"
    except Exception as e:row["error"]=str(e)
    if row["status"]!="PASS":print(row,flush=True)
    rows.append(row);save()
p=out/"fixture.bin"
for i in range(24):
    raw,exp=fixture(i);p.write_bytes(raw);compare(p,"fixture",exp,"synthetic",f"valid-{i}")
for i in (1,2,4,5):
    for d in ("missing-vps","missing-sps","duplicate","bad-sps-link","missing-first","repeated-first","order","mixed-type","unknown-pps","inband","no-slice","suffix-order"):
        raw,exp=fixture(i,d);p.write_bytes(raw);compare(p,"fixture",[],"invalid",f"bad-{i}-{d}")
prior=json.loads(slice_report.read_text())
prior=[x for x in prior if x["kind"]=="encoded"]
assert len(prior)==72 and all(x["status"]=="PASS" for x in prior)
actual=0;files=0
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
            rb=bytes.fromhex(a[-1]);g=groups.setdefault(ident,{"sps":[],"slice":[]})
            if group==0 and t==33:g["sps"].append(rb)
            if group==1 and t<32:g["slice"].append((t,rb))
        exp=[]
        for ident,g in groups.items():
            assert len(g["sps"])==len(g["slice"])==1
            sf=out/"sps.rbsp";sf.write_bytes(g["sps"][0])
            s=fields(prefix,33,sf);t,rb=g["slice"][0]
            record=prior[actual];assert record["name"]==f"{path.stem}-{ident}-{actual}"
            h=record["fields"];assert h[0]==1 and h[3]==0
            ctb=1<<s[19];cw=(s[7]+ctb-1)//ctb;ch=(s[8]+ctb-1)//ctb
            exp.append([ident,s[1],s[4],h[2],s[7],s[8],s[13],s[14],s[15],s[16],s[5],cw,ch,1])
            exp.append([t,0,0,cw*ch,h[10],h[-2],h[-1],len(rb),h[20]])
            actual+=1
        compare(path,"heif",exp,"encoded");files+=1
counts={k:sum(x["kind"]==k and x["status"]=="PASS" for x in rows) for k in ("synthetic","invalid","encoded")}
print(f"HEVC picture linkage oracle: {counts}; actual files={files}, coded pictures={actual}",flush=True)
assert counts=={"synthetic":24,"invalid":48,"encoded":48} and files==48 and actual==72
