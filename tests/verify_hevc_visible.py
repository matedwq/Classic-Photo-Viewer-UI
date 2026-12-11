"""Compare SPS-conformance cropped native samples with independent FFmpeg cropped AVFrame."""
import hashlib
import os
import json
import pathlib
import subprocess
import sys
native,reference,items,graph,base,extended,active,sao,crop,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:])
out.mkdir(parents=True,exist_ok=True)
def run(exe,*args):
    q=subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=90)
    if q.returncode:
        raise RuntimeError(f"{exe.name} exit={q.returncode}: {q.stderr[-1800:]}")
    return q
def be(b,p,n):
    assert p>=0 and n<=len(b)-p
    return int.from_bytes(b[p:p+n],"big")
def annexb(path,raw):
    il=[list(map(int,l.split())) for l in run(items,path).stdout.splitlines()]
    gl=[list(map(int,l.split())) for l in run(graph,path).stdout.splitlines()]
    primary,np,na,nr=gl[0];props=gl[1:1+np];assoc=gl[1+np:1+np+na]
    assert primary==il[0][0]
    result={}
    for id,t,hidden,located,method,total,n,*ext in il[1:]:
        if t!=int.from_bytes(b"hvc1","big"):continue
        assert located and len(ext)==2*n
        selected=[props[j-1] for i,j,e in assoc if i==id and j and props[j-1][0]==int.from_bytes(b"hvcC","big")]
        assert len(selected)==1
        _,off,size,p,l=selected[0];hv=raw[p:p+l];lb=(hv[21]&3)+1
        pos=23;units=[]
        for _ in range(hv[22]):
            num=be(hv,pos+1,2);pos+=3
            for _ in range(num):
                n=be(hv,pos,2);pos+=2;assert 2<=n<=len(hv)-pos
                units.append(hv[pos:pos+n]);pos+=n
        assert pos==len(hv)
        sample=b"".join(raw[o:o+s] for o,s in zip(ext[::2],ext[1::2]));assert len(sample)==total
        pos=0
        while pos<len(sample):
            n=be(sample,pos,lb);pos+=lb;assert 2<=n<=len(sample)-pos
            units.append(sample[pos:pos+n]);pos+=n
        result[id]=b"".join(b"\0\0\0\1"+u for u in units)
    return result


def plane(parts):
    c,w,h,*v=map(int,parts)
    assert c in (0,1,2) and w>0 and h>0 and len(v)==w*h
    return c,(w,h,v)

def difference(a,b):
    for c,(w,h,p) in a.items():
        if c not in b:return dict(component=c,missing=True)
        rw,rh,q=b[c]
        if (w,h)!=(rw,rh):return dict(component=c,native_size=[w,h],reference_size=[rw,rh])
        if p!=q:
            j=next(i for i,(x,y) in enumerate(zip(p,q)) if x!=y)
            return dict(component=c,x=j%w,y=j//w,native=p[j],reference=q[j],mismatched=sum(x!=y for x,y in zip(p,q)))
    return None
assert difference({0:(1,1,[1])},{0:(1,1,[2])})["mismatched"]==1
assert difference({0:(1,1,[1])},{})["missing"]
assert difference({0:(1,1,[1])},{0:(1,2,[1,1])})["reference_size"]==[1,2]


def records(text):
    data={};skip={};item=None
    for line in text.splitlines():
        tag,*p=line.split()
        if tag=="SKIP":
            i,flags=map(int,p);assert item is None and i not in skip and i not in data and flags
            skip[i]=flags
        elif tag=="ITEM":
            i,depth,chroma,w,h,l,r,t,b=map(int,p)
            assert item is None and i not in data and i not in skip
            assert depth in (8,10) and chroma in (0,1)
            item=i;data[i]=dict(depth=depth,chroma=chroma,coded=[w,h],window=[l,r,t,b],planes={})
        elif tag=="PLANE":
            assert item is not None
            c,v=plane(p);d=data[item]
            assert c not in d["planes"] and all(0<=s<(1<<d["depth"]) for s in v[2])
            d["planes"][c]=v
        elif tag=="END":
            assert item is not None and p==[str(item)]
            d=data[item];assert set(d["planes"])==({0,1,2} if d["chroma"] else {0})
            w,h=d["coded"];l,r,t,b=d["window"];u=2 if d["chroma"] else 1
            dw,dh=w-u*(l+r),h-u*(t+b)
            for c,(pw,ph,v) in d["planes"].items():
                assert (pw,ph)==(dw//(2 if c else 1),dh//(2 if c else 1))
            item=None
        else:raise AssertionError(tag)
    assert item is None
    return data,skip
def reference_planes(path):
    env=dict(os.environ);env.pop("CPV_TEST_SKIP_SAO",None)
    q=subprocess.run([str(reference),str(path),"cropped"],env=env,capture_output=True,text=True,timeout=90)
    if q.returncode:raise RuntimeError(f"reference exit={q.returncode}: {q.stderr[-1800:]}")
    result={};frames=0
    for line in q.stdout.splitlines():
        tag,*p=line.split()
        if tag=="FRAMES":assert p==["1"];frames+=1
        elif tag=="PLANE":
            c,v=plane(p);assert c not in result;result[c]=v
        else:raise AssertionError(tag)
    assert frames==1 and 0 in result
    return result
rows=[];summary={}
def save(status):
    (out/"report.json").write_text(json.dumps(dict(status=status,groups=summary,items=rows),indent=2))
for name,directory,expected,expected_skip in (
        ("base",base,36,0),("extended",extended,36,0),("deblock",active,24,0),
        ("sao",sao,36,0),("crop",crop,8,0)):
    g=dict(files=0,passed=0,deferred=0,failed=0,samples=0,real_crop=0,crop_depths=[])
    summary[name]=g
    manifest=json.loads((directory/"report.json").read_text())
    assert len(manifest)==(24 if name in ("base","extended") else expected) and all(e["status"]=="PASS" for e in manifest)
    for entry in manifest:
        path=directory/(entry["name"]+".heic");raw=path.read_bytes();g["files"]+=1
        try:
            assert hashlib.sha256(raw).hexdigest()==entry["sha256"]
            data,skip=records(run(native,path).stdout);streams=annexb(path,raw)
            assert set(streams)==set(data)|set(skip)
            for i,flags in skip.items():
                rows.append(dict(group=name,file=path.name,item=i,status="DEFERRED",flags=flags));g["deferred"]+=1
            for i,d in data.items():
                row=dict(group=name,file=path.name,item=i,status="FAIL",depth=d["depth"],coded=d["coded"],window=d["window"])
                try:
                    stream=out/"reference-input.hevc";stream.write_bytes(streams[i])
                    ref=reference_planes(stream)
                    if d["chroma"]:assert set(ref)=={0,1,2}
                    mismatch=difference(d["planes"],ref)
                    if mismatch:row["first_mismatch"]=mismatch
                    assert not mismatch,"visible plane mismatch"
                    dw,dh,_=d["planes"][0]
                    row["visible"]=[dw,dh]
                    if name=="crop":
                        assert (dw,dh)==(entry["width"],entry["height"])
                        assert any(d["window"]) and d["coded"]!=[dw,dh]
                    if any(d["window"]):
                        g["real_crop"]+=1
                        if d["depth"] not in g["crop_depths"]:g["crop_depths"].append(d["depth"])
                    n=sum(len(v[2]) for v in d["planes"].values())
                    g["passed"]+=1;g["samples"]+=n;row.update(status="PASS",samples=n)
                except Exception as e:row["error"]=str(e);g["failed"]+=1
                rows.append(row);print("HEVC visible item:",row,flush=True);save("IN_PROGRESS")
            assert path.read_bytes()==raw
        except Exception as e:
            g["failed"]+=1;rows.append(dict(group=name,file=path.name,status="FAIL",error=str(e)))
            print(rows[-1],flush=True)
        save("IN_PROGRESS")
    g["pass"]=g["passed"]==expected and g["deferred"]==expected_skip and not g["failed"]
    print("HEVC visible group:",name,g,flush=True)
g=summary["crop"]
legacy=[r for r in rows if r["status"]=="PASS" and r["group"] in ("base","extended") and not ("-d10-" in r["file"] and r["item"]==1)]
status="PASS" if len(legacy)==48 and sum(r["samples"] for r in legacy)==1305120 and all(v["pass"] for v in summary.values()) and g["real_crop"]==8 and set(g["crop_depths"])=={8,10} and g["samples"]==104160 else "FAIL"
save(status)
print(f"HEVC independent visible planes: {sum(g['passed'] for g in summary.values())}/140 items / {sum(g['samples'] for g in summary.values())} samples / {g['real_crop']} new cropped items {status}",flush=True)
if status!="PASS":raise SystemExit(1)
