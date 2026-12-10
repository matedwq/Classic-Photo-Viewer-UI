"""Independent EBSP byte-label oracle and replay of the full encoded corpus.
Synthetic subsets exercise boundaries at/around EPBs; not encoded CABAC.
Real subset bounds use qualified slice/NAL records, no CABAC/pixel claim."""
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
def encode(raw):
    payload=bytearray();labels=[]
    for v in raw:
        if v<=3 and payload[-2:]==b"\0\0":payload.append(3);labels.append(0)
        payload.append(v);labels.append(1)
    return bytes(payload),labels
def expected(labels,e,r,entries):
    bounds=[e]
    for n in entries:bounds.append(bounds[-1]+n)
    bounds.append(len(labels))
    assert sum(labels[:e])==r
    result=[len(bounds)-1]
    for a,b in zip(bounds,bounds[1:]):
        assert a<b and sum(labels[a:b])>0
        result += [a,b-a,sum(labels[:a]),sum(labels[a:b])]
    return result
def be(x):return x.to_bytes(4,"big")
def fixture(i,defect=""):
    header=b"\x00\x00\x01"+bytes([128+i])
    raw=header+b"\x00\x00\x01\x80\x00\x00\x03\x80"+bytes([128+i])*4
    payload,labels=encode(raw);e=len(encode(header)[0]);r=len(header)
    # Two EPBs in the body. Exercise cuts immediately before, at and after
    # their positions without empty positive subsets.
    epb=[j for j,v in enumerate(labels) if not v and j>=e]
    if i%4==0:cuts=[]
    elif i%4==1:cuts=[epb[0],epb[1]]
    elif i%4==2:cuts=[epb[0]+1,epb[1]+1]
    else:cuts=[epb[0]-1,epb[1]+2]
    entries=[b-a for a,b in zip([e,*cuts],cuts)]
    exp=[expected(labels,e,r,entries)]
    if defect=="zero":entries=[0]
    if defect=="end":entries=[len(payload)-e]
    if defect=="over":entries=[0xffffffff]
    if defect=="empty":entries=[epb[0]-e,1]
    if defect=="header-r":r+=1
    if defect=="header-e":e+=1
    if defect=="no-data":e=len(payload);r=len(raw)
    if defect=="wrong-type":return be(r)+be(e)+be(len(entries))+b"".join(map(be,entries))+b"\x42\x01"+payload,exp
    return be(r)+be(e)+be(len(entries))+b"".join(map(be,entries))+b"\x26\x01"+payload,exp
def compare(path,mode,exp,kind,name):
    raw=path.read_bytes();row={"name":name,"kind":kind,"sha256":hashlib.sha256(raw).hexdigest(),"status":"FAIL"}
    try:
        q=run(probe,mode,path)
        if kind=="invalid":assert q.returncode==1 and not q.stdout,(q.returncode,q.stdout)
        else:
            assert q.returncode==0,q.stderr
            got=[list(map(int,l.split())) for l in q.stdout.splitlines()]
            if mode=="fixture":assert got==exp,(got,exp)
            else:
                assert len(got)==len(exp)
                profiles=[]
                for j,(g,x) in enumerate(zip(got,exp)):
                    if j%2==0:
                        assert len(g)==9 and g[:6]==x[:6] and g[8]==1 and 0<=g[6]<=4095 and g[7]==int(g[5]!=0 and g[6]==0),(g,x)
                        profiles.append(g)
                    else:assert g==x,(g,x)
                row["scope"]=profiles
            row["subsets"]=sum(x[0] for j,x in enumerate(got) if mode=="fixture" or j%2==1)
        assert path.read_bytes()==raw;row["status"]="PASS"
    except Exception as e:row["error"]=str(e)
    if row["status"]!="PASS":print(row,flush=True)
    rows.append(row);save()
p=out/"fixture.bin"
for i in range(32):
    raw,exp=fixture(i);p.write_bytes(raw);compare(p,"fixture",exp,"synthetic",f"valid-{i}")
for i in range(4):
    for d in ("zero","end","over","empty","header-r","header-e","no-data","wrong-type"):
        raw,exp=fixture(i,d);p.write_bytes(raw);compare(p,"fixture",[],"invalid",f"bad-{i}-{d}")
prior=[x for x in json.loads(slice_report.read_text()) if x["kind"]=="encoded"]
assert len(prior)==72 and all(x["status"]=="PASS" for x in prior)
actual=files=0
for directory in (base,extended):
    manifest=json.loads((directory/"report.json").read_text())
    assert len(manifest)==24 and all(x["status"]=="PASS" for x in manifest)
    for item in manifest:
        p=directory/(item["name"]+".heic");raw=p.read_bytes()
        assert hashlib.sha256(raw).hexdigest()==item["sha256"]
        q=run(nal,"heif",p);assert q.returncode==0,q.stderr
        groups={}
        for line in q.stdout.splitlines():
            a=line.split();ident,group,t,layer,tid,count=map(int,a[:6])
            g=groups.setdefault(ident,{"sps":[],"slice":[]});rb=bytes.fromhex(a[-1])
            if group==0 and t==33:g["sps"].append(rb)
            if group==1 and t<32:g["slice"].append((rb,list(map(int,a[6:6+count]))))
        exp=[]
        for ident,g in groups.items():
            assert len(g["sps"])==len(g["slice"])==1
            sf=out/"sps.rbsp";sf.write_bytes(g["sps"][0])
            z=run(prefix,33,sf);assert z.returncode==0,z.stderr;s=list(map(int,z.stdout.split()))
            # PTL general starts immediately after consumed_bits at index 24.
            profile=s[27];ch,ld,cd=s[5],s[15],s[16]
            cls={8:1,10:2}.get(ld,0) if ch==1 and ld==cd else {8:3,10:4}.get(ld,0) if ch==0 else 0
            exp.append([ident,profile,ch,ld,cd,cls])
            rb,epb=g["slice"][0];record=prior[actual]
            assert record["name"]==f"{p.stem}-{ident}-{actual}"
            h=record["fields"];skip=set(epb);labels=[int(j not in skip) for j in range(len(rb)+len(epb))]
            exp.append(expected(labels,h[-1],h[-2],h[21:21+h[20]]));actual+=1
        compare(p,"heif",exp,"encoded",p.name);files+=1
counts={k:sum(x["kind"]==k and x["status"]=="PASS" for x in rows) for k in ("synthetic","invalid","encoded")}
scopes=[p for x in rows if x["kind"]=="encoded" for p in x.get("scope",[])]
hist={str(k):sum(p[5]==k for p in scopes) for k in range(5)}
print(f"HEVC subset oracle: {counts}; actual files={files}, coded pictures={actual}, sample classes={hist}, initial candidates={sum(p[7] for p in scopes)}",flush=True)
assert counts=={"synthetic":32,"invalid":32,"encoded":48} and files==48 and actual==len(scopes)==72
