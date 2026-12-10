"""Independent RBSP byte oracle (synthetic writer + all actual encoded HEIC).
HEIF locator uses already-qualified item/property probes for ranges; RBSP,
headers, lengths and prevention offsets independently evaluated in Python.
"""
import hashlib
import json
import pathlib
import random
import subprocess
import sys
probe,items,graph,base,extended,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:7])
out.mkdir(parents=True,exist_ok=True)
rows=[]
def run(exe,*args):
    return subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=60)
def save():
    (out/"report.json").write_text(json.dumps(rows,indent=2))
def oracle(n,id=0,group=0):
    assert len(n)>=2 and not n[0]&128 and n[1]&7
    # Deliberately use EBSP lookbehind rather than the native zero counter.
    payload=n[2:]
    offsets=[i for i in range(2,len(payload)) if payload[i-2:i]==b"\0\0" and payload[i]==3]
    skip=set(offsets)
    rbsp=bytes(x for i,x in enumerate(payload) if i not in skip)
    return " ".join(map(str,[id,group,(n[0]>>1)&63,((n[0]&1)<<5)|(n[1]>>3),(n[1]&7)-1,len(offsets),*offsets]))+" "+(rbsp.hex() or "-")
def encode(rbsp):
    out=bytearray()
    for b in rbsp:
        if b<=3 and out[-2:]==b"\0\0":out.append(3)
        out.append(b)
    return bytes(out)
def compare(path,mode,expected,kind):
    raw=path.read_bytes();row={"name":path.name,"kind":kind,"sha256":hashlib.sha256(raw).hexdigest(),"status":"FAIL"}
    try:
        q=run(probe,mode,path)
        if kind=="invalid":assert q.returncode==1 and not q.stdout,(q.returncode,q.stdout)
        else:
            assert q.returncode==0,q.stderr
            actual=q.stdout.splitlines();assert actual==expected
            row["nals"]=len(actual)
            row["prevention_bytes"]=sum(int(x.split()[5]) for x in actual)
        assert path.read_bytes()==raw
        row["status"]="PASS"
    except Exception as e:row["error"]=str(e)
    if row["status"]!="PASS":print(row,flush=True)
    rows.append(row);save()
rng=random.Random(265)
for i in range(64):
    t=(19,32,33,34)[i%4];layer=i%64;tid=i%7
    body=bytes(rng.choice([0,0,0,1,2,3,4,255,rng.randrange(256)]) for _ in range(32+i))+b"\x80"
    # Guarantee every escaped value 00..03, including repeated zero runs.
    body=b"\0\0"+bytes([i%4])+b"\0"*7+b"\x04"+body
    n=bytes([(t<<1)|(layer>>5),((layer&31)<<3)|(tid+1)])+encode(body)
    p=out/f"valid-{i}.nal";p.write_bytes(n)
    expected=oracle(n);assert expected.split()[-1]==body.hex()
    compare(p,"nal",[expected],"synthetic")
for i in range(4):
    n=b"\x26\x01"+encode(b"\x80"+b"\0"*(2+2*i))+b"\x03"
    p=out/f"terminal-{i}.nal";p.write_bytes(n);compare(p,"nal",[oracle(n)],"synthetic")
for i in range(8):
    h=bytes([0x42,1+i%7])
    for j,n in enumerate((b"",b"\x42",bytes([0xc2,1]),bytes([0x42,0]),h+b"\0\0\0\x80",h+b"\0\0\1\x80",h+b"\0\0\2\x80",h+b"\0\0\3\4",h+b"\0\0\3",h+b"\x80\0")):
        p=out/f"bad-{i}-{j}.nal";p.write_bytes(n);compare(p,"nal",[],"invalid")
def be(b,p,n):
    assert p>=0 and n<=len(b)-p
    return int.from_bytes(b[p:p+n],"big")
def actual_expected(path):
    raw=path.read_bytes()
    a=run(items,path);g=run(graph,path);assert a.returncode==g.returncode==0
    il=[list(map(int,l.split())) for l in a.stdout.splitlines()]
    gl=[list(map(int,l.split())) for l in g.stdout.splitlines()]
    primary,np,na,nr=gl[0];props=gl[1:1+np];assoc=gl[1+np:1+np+na]
    assert primary==il[0][0]
    result=[]
    for i,t,hidden,located,method,total,n,*ext in il[1:]:
        if t!=int.from_bytes(b"hvc1","big"):continue
        assert located and len(ext)==2*n
        selected=[props[j-1] for id,j,e in assoc if id==i and j and props[j-1][0]==int.from_bytes(b"hvcC","big")]
        assert len(selected)==1
        _,off,size,p,l=selected[0];hv=raw[p:p+l];lb=(hv[21]&3)+1
        pos=23
        for _ in range(hv[22]):
            num=be(hv,pos+1,2);pos+=3
            for _ in range(num):
                n=be(hv,pos,2);pos+=2;result.append(oracle(hv[pos:pos+n],i,0));pos+=n
        assert pos==len(hv)
        sample=b"".join(raw[o:o+s] for o,s in zip(ext[::2],ext[1::2]));assert len(sample)==total
        pos=0
        while pos<len(sample):
            n=be(sample,pos,lb);pos+=lb
            assert 2<=n<=len(sample)-pos
            result.append(oracle(sample[pos:pos+n],i,1));pos+=n
        assert pos==len(sample)
    assert result
    return result
for directory in (base,extended):
    manifest=json.loads((directory/"report.json").read_text())
    assert len(manifest)==24 and all(x["status"]=="PASS" for x in manifest)
    for item in manifest:
        p=directory/(item["name"]+".heic")
        assert hashlib.sha256(p.read_bytes()).hexdigest()==item["sha256"]
        compare(p,"heif",actual_expected(p),"encoded")
counts={k:sum(x["kind"]==k and x["status"]=="PASS" for x in rows) for k in ("synthetic","invalid","encoded")}
nals=sum(x.get("nals",0) for x in rows if x["kind"]=="encoded")
epb=sum(x.get("prevention_bytes",0) for x in rows if x["kind"]=="encoded")
print(f"HEVC NAL oracle: {counts}; actual encoded NALs={nals}, prevention bytes={epb}",flush=True)
assert counts=={"synthetic":68,"invalid":80,"encoded":48} and len(rows)==196 and nals>=288 and epb>0
