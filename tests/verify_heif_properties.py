"""Independent iprp/ipco/ipma/iref writer; raw metadata graph only."""
import hashlib
import json
import pathlib
import subprocess
import sys
probe=pathlib.Path(sys.argv[1]).resolve();out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
def be(v,n):return v.to_bytes(n,"big")
def cc(t):return int.from_bytes(t,"big")
def box(t,d,wide=False):
    return (be(1,4)+t+be(16+len(d),8) if wide else be(8+len(d),4)+t)+d
def full(v=0,f=0):return be(v,1)+be(f,3)
def fixture(version,wide,variant,defect=""):
    iw=4 if version else 2
    ids=[70001,70002,70003] if version else [7,8,9]
    ft=box(b"ftyp",b"heic"+be(0,4)+b"mif1")
    pit=box(b"pitm",full(version)+be(ids[0],iw))
    inf=box(b"iinf",full(version)+be(3,4 if version else 2)+b"".join(
        box(b"infe",full(3 if version else 2)+be(i,iw)+b"\0\0"+t+b"n\0")
        for i,t in zip(ids,(b"hvc1",b"grid",b"hvc1"))))
    loc=full(2 if version else 1)+b"\x44\0"+be(3,4 if version else 2)
    for j,i in enumerate(ids):loc+=be(i,iw)+b"\0\1\0\0\0\1"+be(j,4)+be(1,4)
    pre=full()+pit+inf+box(b"iloc",loc)+box(b"idat",b"abc")
    properties=[(b"ispe",full()+be(31,4)+be(19,4)),(b"pixi",full()+b"\x03\x08\x08\x08"),(b"zzzz",bytes([variant]))]
    if wide:properties += [(b"free",bytes([i%256])) for i in range(127)]
    props=b"";expected=[]
    # meta header + iprp header + ipco header
    pos=len(ft)+8+len(pre)+8+8
    for i,(t,d) in enumerate(properties):
        extended=bool(variant&1 and i%2)
        b=box(t,d,extended)
        expected.append([cc(t),pos,len(b),pos+(16 if extended else 8),len(d)])
        props+=b;pos+=len(b)
    if defect=="nested-size":props+=be(0,4)+b"free"
    co=box(b"ipco",props)
    flags=int(wide);mask=0x8000 if wide else 0x80;aw=2 if wide else 1
    index=130 if wide else 3
    ass=[(ids[0],[(1,1),(index,1),(0,0)]),(ids[1],[(2,0)]),(ids[2],[(1,0),(3,0)])]
    if defect=="bad-index":ass[0][1][0]=(len(properties)+1,1)
    if defect=="zero-essential":ass[0][1][0]=(0,1)
    if defect=="unknown-assoc":ass[0]=(ids[0]-1,ass[0][1])
    if defect=="order":ass[0],ass[1]=ass[1],ass[0]
    if defect=="dup-assoc":ass[1]=(ids[0],ass[1][1])
    ma=full(2 if defect=="ipma-version" else version,2 if defect=="ipma-flags" else flags)+be(len(ass),4)
    ae=[]
    for i,entries in ass:
        ma+=be(i,iw)+be(len(entries),1)
        for ix,essential in entries:
            ma+=be(ix|(mask if essential else 0),aw);ae.append([i,ix,essential])
    if defect=="ipma-trailing":ma+=b"x"
    mb=box(b"ipma",ma)
    pr=co+mb
    if defect=="duplicate-ipma":pr+=mb
    if defect=="duplicate-ipco":pr=co+pr
    if defect=="missing-ipco":pr=mb
    if defect=="missing-ipma":pr=co
    refs=[(b"dimg",ids[1],[ids[2],ids[0]]),(b"auxl",ids[2],[ids[0]])]
    if defect=="unknown-from":refs[0]=(b"dimg",ids[0]-1,refs[0][2])
    if defect=="unknown-to":refs[0]=(b"dimg",ids[1],[ids[2]+1])
    rf=full(version,1 if defect=="iref-flags" else 0);re=[]
    for t,i,to in refs:
        rf+=box(t,be(i,iw)+be(len(to),2)+b"".join(be(j,iw) for j in to),bool(variant&1))
        re.append([cc(t),i,len(to),*to])
    if defect=="iref-truncate":rf=rf[:-1]
    if defect=="iref-trailing":rf+=b"x"
    tail=box(b"iprp",pr)+box(b"iref",rf)
    if defect=="duplicate-iref":tail+=box(b"iref",rf)
    if defect=="duplicate-iprp":tail+=box(b"iprp",pr)
    return ft+box(b"meta",pre+tail),[[ids[0],len(properties),len(ae),len(re)],*expected,*ae,*re]
rows=[]
def run(raw,expected,name,valid):
    path=out/(name+".heif");path.write_bytes(raw)
    q=subprocess.run([str(probe),str(path)],capture_output=True,text=True,timeout=30)
    row={"name":name,"kind":"valid" if valid else "invalid","sha256":hashlib.sha256(raw).hexdigest()}
    try:
        if valid:
            assert q.returncode==0,q.stderr
            actual=[list(map(int,l.split())) for l in q.stdout.splitlines()]
            assert actual==expected
        else:assert q.returncode==1 and not q.stdout
        assert path.read_bytes()==raw
        row["status"]="PASS"
    except Exception as e:row.update(status="FAIL",error=str(e),stderr=q.stderr[:500],stdout=q.stdout[:500])
    if row["status"]!="PASS":print(row,flush=True)
    rows.append(row);(out/"report.json").write_text(json.dumps(rows,indent=2))
for version in (0,1):
    for wide in (False,True):
        for v in range(8):
            raw,exp=fixture(version,wide,v)
            run(raw,exp,f"valid-{version}-{int(wide)}-{v}",True)
for v in range(4):
    for defect in ("nested-size","bad-index","zero-essential","unknown-assoc","order","dup-assoc","ipma-version","ipma-flags","ipma-trailing","duplicate-ipma","duplicate-ipco","missing-ipco","missing-ipma","unknown-from","unknown-to","iref-flags","iref-truncate","iref-trailing","duplicate-iref","duplicate-iprp"):
        raw,exp=fixture(1,True,v,defect)
        run(raw,exp,f"bad-{v}-{defect}",False)
good=sum(r["kind"]=="valid" and r["status"]=="PASS" for r in rows)
bad=sum(r["kind"]=="invalid" and r["status"]=="PASS" for r in rows)
print(f"HEIF property graph oracle: {good}/32 exact indexes/associations/references; {bad}/80 invalid rejected",flush=True)
assert len(rows)==112 and good==32 and bad==80
