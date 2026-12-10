"""Independent synthetic typed property fixtures. NAL payloads are structural, not valid HEVC parameter sets."""
import hashlib
import json
import pathlib
import subprocess
import sys
probe=pathlib.Path(sys.argv[1]).resolve();out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
def be(v,n):return v.to_bytes(n,"big",signed=v<0)
def cc(t):return int.from_bytes(t,"big")
def box(t,d,wide=False):return (be(1,4)+t+be(16+len(d),8) if wide else be(8+len(d),4)+t)+d
def full(v=0,f=0):return be(v,1)+be(f,3)
def fixture(v,defect=""):
    ft=box(b"ftyp",b"heic"+be(0,4)+b"mif1")
    pit=box(b"pitm",full()+be(7,2))
    inf=box(b"iinf",full()+be(1,2)+box(b"infe",full(2)+be(7,2)+b"\0\0hvc1name\0"))
    loc=box(b"iloc",full(1)+b"\x44\0"+be(1,2)+be(7,2)+b"\0\1\0\0\0\1"+be(0,4)+be(1,4))
    pre=full()+pit+inf+loc+box(b"idat",b"x")
    props=b"";expected=[]
    pos=len(ft)+8+len(pre)+8+8
    def add(t,d,kind,values):
        nonlocal pos,props
        wide=bool(v%2 and len(expected)%2)
        start=pos+(16 if wide else 8)
        if callable(values):values=values(start)
        if defect=="trailing-"+t.decode():d+=b"x"
        b=box(t,d,wide);expected.append([cc(t),kind,*values]);props+=b;pos+=len(b)
    w,h=31+v,19+v;depth=8+v%3*2
    add(b"ispe",full(1 if defect=="ispe-version" else 0)+be(0 if defect=="ispe-zero" else w,4)+be(h,4),1,[w,h])
    add(b"pixi",full()+bytes([3,depth,0 if defect=="pixi-zero" else depth,depth])[:3 if defect=="pixi-truncate" else 4],2,[3,depth,depth,depth])
    add(b"irot",bytes([4 if defect=="irot-reserved" else v%4]),3,[v%4])
    add(b"imir",bytes([2 if defect=="imir-reserved" else v%2]),4,[v%2])
    rat=[w*2,2,h*3,3,-v-1,2,v,3]
    add(b"clap",b"".join(be(0 if defect=="clap-denominator" and i==5 else x,4) for i,x in enumerate(rat)),5,rat)
    add(b"pasp",be(0 if defect=="pasp-zero" else 2,4)+be(3,4),6,[2,3])
    color=b"nclx"+be(1,2)+be(13,2)+be(6,2)+bytes([1 if defect=="nclx-reserved" else 128*(v%2)])
    add(b"colr",color,7,[cc(b"nclx"),1,13,6,v%2,0,0])
    profile=b"ICC"+bytes([v])
    add(b"colr",b"prof"+(b"" if defect=="empty-icc" else profile),7,lambda start:[cc(b"prof"),0,0,0,0,start+4,len(profile)])
    aux=b"urn:mpeg:hevc:2015:auxid:1";sub=bytes([v,1,2])
    add(b"auxC",full()+aux+(b"" if defect=="aux-unterminated" else b"\0"+sub),8,lambda start:[len(aux),*aux,start+5+len(aux),len(sub)])
    # 23-byte HEVCDecoderConfigurationRecord followed by bounded NAL arrays.
    lb=[1,2,4][v%3];profile_id=1+v%2
    hdr=bytearray(bytes([1,0x20|profile_id])+be(0x60000000,4)+be(0x123456789abc,6)+bytes([120])+be(0xf123,2)+bytes([0xfc,0xfd,0xf8+depth-8,0xf8+depth-8])+be(30,2)+bytes([0x4c|(lb-1),3]))
    if defect=="hvcc-version":hdr[0]=2
    if defect=="hvcc-reserved":hdr[15]=0
    if defect=="hvcc-length":hdr[21]=(hdr[21]&0xfc)|2
    units=[];tail=bytearray()
    for j,t in enumerate((32,33,34)):
        ty=32 if defect=="hvcc-duplicate" and j==1 else t
        tail+=bytes([ty|128|(64 if defect=="hvcc-array-reserved" and j==0 else 0)])+be(2,2)
        ranges=[]
        for k in range(2):
            nal=bytes([(ty<<1)|(128 if defect=="hvcc-forbidden" and k==0 else 0),0 if defect=="hvcc-temporal" else 1,v,j,k])
            if defect=="hvcc-type" and j==1:nal=bytes([0])+nal[1:]
            tail+=be(1 if defect=="hvcc-short" and j==0 and k==0 else len(nal),2)
            ranges.append((len(hdr)+len(tail),len(nal)));tail+=nal
        units.append((ty,ranges))
    hv=bytes(hdr+tail)
    if defect=="hvcc-truncate":hv=hv[:-1]
    def hv_expected(start):
        vals=[0,1,profile_id,0x60000000,0x123456789abc,120,0x123,0,1,depth,depth,30,1,1,1,lb,3]
        for ty,ranges in units:
            vals.extend([ty,1,len(ranges)])
            for off,n in ranges:vals.extend([start+off,n])
        return vals
    add(b"hvcC",hv,9,hv_expected)
    add(b"zzzz",b"unknown",0,[])
    co=box(b"ipco",props);ma=box(b"ipma",full()+be(1,4)+be(7,2)+bytes([len(expected),*range(1,len(expected)+1)]))
    return ft+box(b"meta",pre+box(b"iprp",co+ma)),[[7,len(expected)],*expected]
rows=[]
def run(raw,expected,name,valid):
    path=out/(name+".heif");path.write_bytes(raw)
    q=subprocess.run([str(probe),str(path)],capture_output=True,text=True,timeout=30)
    row={"name":name,"kind":"valid" if valid else "invalid","sha256":hashlib.sha256(raw).hexdigest()}
    try:
        if valid:
            assert q.returncode==0,q.stderr
            actual=[list(map(int,l.split())) for l in q.stdout.splitlines()]
            assert actual==expected,(actual,expected)
        else:assert q.returncode==1 and not q.stdout,(q.returncode,q.stdout)
        assert path.read_bytes()==raw
        row["status"]="PASS"
    except Exception as e:row.update(status="FAIL",error=str(e))
    if row["status"]!="PASS":print(row,flush=True)
    rows.append(row);(out/"report.json").write_text(json.dumps(rows,indent=2))
for v in range(24):
    raw,exp=fixture(v);run(raw,exp,f"valid-{v}",True)
defects=("ispe-version","ispe-zero","pixi-zero","pixi-truncate","irot-reserved","imir-reserved","clap-denominator","pasp-zero","nclx-reserved","empty-icc","aux-unterminated","hvcc-version","hvcc-reserved","hvcc-length","hvcc-duplicate","hvcc-array-reserved","hvcc-forbidden","hvcc-temporal","hvcc-type","hvcc-short","hvcc-truncate","trailing-ispe","trailing-irot","trailing-hvcC")
for v in range(3):
    for defect in defects:
        raw,exp=fixture(v,defect);run(raw,exp,f"bad-{v}-{defect}",False)
good=sum(r["kind"]=="valid" and r["status"]=="PASS" for r in rows)
bad=sum(r["kind"]=="invalid" and r["status"]=="PASS" for r in rows)
print(f"HEIF typed oracle: {good}/24 exact property records; {bad}/72 invalid rejected",flush=True)
assert len(rows)==96 and good==24 and bad==72
