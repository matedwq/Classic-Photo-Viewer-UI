"""Controlled malformed mutations of independently encoded, previously qualified HEIC.
The Python locator is deliberately separate from the native parser.
Only baseline-direct hvc1 fixtures are used for mutations. Extended positives
are also replayed, with source hashes checked against their oracle reports.
"""
import hashlib
import json
import pathlib
import subprocess
import sys
probe,baseline,extended,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:5])
out.mkdir(parents=True,exist_ok=True)
rows=[]
def be(b,p,n):
    assert 0<=p<=len(b) and 0<=n<=len(b)-p
    return int.from_bytes(b[p:p+n],"big")
def boxes(b,start,end):
    p=start
    while p<end:
        assert end-p>=8
        n=be(b,p,4);t=b[p+4:p+8];h=8
        if n==1:n=be(b,p+8,8);h=16
        elif n==0:n=end-p
        if t==b"uuid":h+=16
        assert h<=n<=end-p
        yield (t,p,p+h,p+n)
        p+=n
    assert p==end
def one(bs,t):
    v=[b for b in bs if b[0]==t]
    assert len(v)==1,(t,v)
    return v[0]
def locate(raw):
    top=list(boxes(raw,0,len(raw)))
    ftyp=one(top,b"ftyp")
    meta=one(top,b"meta");mp=meta[2]
    children=list(boxes(raw,mp+4,meta[3]))
    pit=one(children,b"pitm")[2];pw=4 if raw[pit] else 2
    primary=be(raw,pit+4,pw)
    il=one(children,b"iloc")[2];v=raw[il];ow,lw=raw[il+4]>>4,raw[il+4]&15
    bw,ix=raw[il+5]>>4,raw[il+5]&15
    iw=4 if v==2 else 2
    n=be(raw,il+6,iw);p=il+6+iw;ext=None
    for _ in range(n):
        item=be(raw,p,iw);p+=iw
        method=be(raw,p,2) if v else 0;p+=2 if v else 0
        dataref=p;assert be(raw,p,2)==0;p+=2
        base=be(raw,p,bw);p+=bw
        count=be(raw,p,2);p+=2
        for j in range(count):
            p+=ix if v else 0
            off=be(raw,p,ow);p+=ow;lengthpos=p
            length=be(raw,p,lw);p+=lw
            if item==primary and j==0:
                origin=one(children,b"idat")[2] if method==1 else 0
                assert method in (0,1)
                ext=(origin+base+off,length,lengthpos,lw,dataref)
    assert ext is not None
    pr=one(children,b"iprp")
    prchildren=list(boxes(raw,pr[2],pr[3]))
    co=one(prchildren,b"ipco")
    props=list(boxes(raw,co[2],co[3]))
    indices=[]
    for mb in [x for x in prchildren if x[0]==b"ipma"]:
        p=mb[2];version=raw[p];flags=be(raw,p+1,3);n=be(raw,p+4,4);p+=8
        iw=4 if version else 2;aw=2 if flags&1 else 1
        mask=(1<<(aw*8-1))-1
        for _ in range(n):
            item=be(raw,p,iw);p+=iw;num=raw[p];p+=1
            for j in range(num):
                i=be(raw,p,aw)&mask;p+=aw
                if item==primary and i:indices.append(i)
        assert p==mb[3]
    assoc=[props[i-1] for i in indices]
    hv=one(assoc,b"hvcC")[2];sp=one(assoc,b"ispe")[2]
    length_bytes=(raw[hv+21]&3)+1
    start,length,lp,lw,dr=ext
    assert length_bytes in (1,2,4) and length>=length_bytes+2
    n=be(raw,start,length_bytes)
    assert 2<=n<=length-length_bytes
    return ftyp,mp,pit,pw,il,hv,sp,start,length_bytes,lp,lw,dr
def changed(raw,p,replacement):
    assert p+len(replacement)<=len(raw)
    b=bytearray(raw);b[p:p+len(replacement)]=replacement
    assert bytes(b)!=raw
    return bytes(b)
def save():
    (out/"report.json").write_text(json.dumps(rows,indent=2))
def sha(b):return hashlib.sha256(b).hexdigest()
def run(path):
    return subprocess.run([str(probe),str(path)],capture_output=True,text=True,timeout=30)
def corpus(directory):
    manifest=json.loads((directory/"report.json").read_text())
    assert len(manifest)==24 and all(x["status"]=="PASS" for x in manifest)
    for item in manifest:
        path=directory/(item["name"]+".heic")
        raw=path.read_bytes()
        assert sha(raw)==item["sha256"]
        yield path,raw,item
# Validate both positive corpora again, against prior independent metadata.
for directory in (baseline,extended):
    for path,raw,item in corpus(directory):
        row={"name":path.name,"kind":"positive-replay","source_sha256":sha(raw),"status":"FAIL"}
        try:
            q=run(path)
            assert q.returncode==0,q.stderr
            assert list(map(int,q.stdout.split()))==item["native"]
            assert path.read_bytes()==raw
            row["status"]="PASS"
        except Exception as e:row["error"]=str(e)
        rows.append(row);save()
# Eight distinct corruptions in every original fixture. The final two reach
# sample framing, not just outer container parsing.
for path,raw,item in corpus(baseline):
    ft,meta,pit,pw,il,hv,sp,start,lb,lp,lw,dr=locate(raw)
    cases=[
        ("ftyp-size",changed(raw,ft[1],b"\xff"*4)),
        ("meta-version",changed(raw,meta,b"\x01")),
        ("primary-zero",changed(raw,pit+4,b"\0"*pw)),
        ("iloc-external",changed(raw,dr,b"\0\1")),
        ("ispe-zero",changed(raw,sp+4,b"\0"*4)),
        ("hvcc-version",changed(raw,hv,b"\x02")),
        ("sample-length-zero",changed(raw,start,b"\0"*lb)),
        ("sample-forbidden-bit",changed(raw,start+lb,bytes([raw[start+lb]|128])))
    ]
    for name,damaged in cases:
        p=out/(path.stem+"-"+name+".heic");p.write_bytes(damaged)
        row={"name":p.name,"kind":"invalid","defect":name,"source_sha256":sha(raw),"mutated_sha256":sha(damaged),"status":"FAIL"}
        try:
            q=run(p);row.update(returncode=q.returncode,diagnostic=q.stderr.strip())
            assert q.returncode==1 and not q.stdout,(q.returncode,q.stdout,q.stderr)
            expected={"sample-length-zero":"sample NAL length","sample-forbidden-bit":"sample NAL header"}
            if name in expected:assert expected[name] in q.stderr,q.stderr
            assert p.read_bytes()==damaged and path.read_bytes()==raw
            row["status"]="PASS"
        except Exception as e:row["error"]=str(e)
        if row["status"]!="PASS":print(row,flush=True)
        rows.append(row);save()
good=sum(r["kind"]=="positive-replay" and r["status"]=="PASS" for r in rows)
bad=sum(r["kind"]=="invalid" and r["status"]=="PASS" for r in rows)
print(f"HEIF extended corpus replay: {good}/48; real malformed mutations: {bad}/192 rejected",flush=True)
assert len(rows)==240 and good==48 and bad==192
