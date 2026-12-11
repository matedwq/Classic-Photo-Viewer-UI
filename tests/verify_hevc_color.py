"""End-to-end BGRA: native HEIC versus independent FFmpeg visible planes/metadata
and H.273 floating point equations with explicitly matched chroma resampling.
No claim of libswscale bit equivalence or ICC/HDR display management.
"""
import hashlib
import os
import json
import pathlib
import subprocess
import sys
from hevc_color_reference import bgra
native,reference,items,graph,base,extended,active,sao,crop,color,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:])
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


def records(text):
    data={};skip={};item=None
    for line in text.splitlines():
        tag,*p=line.split()
        if tag=="SKIP":
            i,flags=map(int,p);assert item is None and i not in skip and i not in data and flags
            skip[i]=flags
        elif tag=="ITEM":
            i,d,ch,w,h,m,full,loc,prim,trc=map(int,p)
            assert item is None and i not in data and i not in skip and d in (8,10) and ch in (0,1)
            item=i;data[i]=dict(depth=d,chroma=ch,width=w,height=h,config=[m,full,loc,prim,trc])
        elif tag=="BGRA":
            assert item is not None and "pixels" not in data[item]
            v=list(map(int,p));assert all(0<=n<=255 for n in v)
            data[item]["pixels"]=v
        elif tag=="END":
            assert item is not None and p==[str(item)]
            d=data[item];assert len(d["pixels"])==4*d["width"]*d["height"]
            item=None
        else:raise AssertionError(tag)
    assert item is None
    return data,skip
def reference_data(path):
    env=dict(os.environ);env.pop("CPV_TEST_SKIP_SAO",None)
    q=subprocess.run([str(reference),str(path),"color"],env=env,capture_output=True,text=True,timeout=90)
    if q.returncode:raise RuntimeError(f"reference exit={q.returncode}: {q.stderr[-1800:]}")
    result={};frames=0;meta=None
    for line in q.stdout.splitlines():
        tag,*p=line.split()
        if tag=="FRAMES":assert p==["1"];frames+=1
        elif tag=="COLOR":
            assert meta is None;meta=list(map(int,p));assert len(meta)==6
        elif tag=="PLANE":
            c,v=plane(p);assert c not in result;result[c]=v
        else:raise AssertionError(tag)
    assert frames==1 and 0 in result and meta is not None
    matrix,rng,location,prim,trc,depth=meta
    assert rng in (0,1,2) and location in range(7)
    return result,[matrix,int(rng==2),max(0,location-1),prim,trc],depth
rows=[];summary={}
def save(status):
    (out/"report.json").write_text(json.dumps(dict(status=status,groups=summary,items=rows),indent=2))
for name,directory,expected,expected_skip in (
        ("base",base,36,0),("extended",extended,36,0),("deblock",active,24,0),
        ("sao",sao,36,0),("crop",crop,8,0),("color",color,24,0)):
    g=dict(files=0,passed=0,deferred=0,failed=0,pixels=0,bytes=0,max_error=0,nonexact=0,configs=[])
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
                row=dict(group=name,file=path.name,item=i,status="FAIL",depth=d["depth"],native_config=d["config"])
                try:
                    stream=out/"reference-input.hevc";stream.write_bytes(streams[i])
                    planes,config,depth=reference_data(stream)
                    row["reference_config"]=config
                    if not d["chroma"]:
                        # A decoder may report an irrelevant chroma location for mono.
                        planes={0:planes[0]};config[2]=d["config"][2]
                    assert depth==d["depth"] and config==d["config"],"VUI metadata mismatch"
                    assert set(planes)==({0,1,2} if d["chroma"] else {0})
                    assert planes[0][:2]==(d["width"],d["height"])
                    if name=="color":
                        assert config==[entry[k] for k in ("matrix","full_range","location","primaries","transfer")],"fixture metadata mismatch"
                    want=bgra(planes,depth,*config[:3]);got=d["pixels"]
                    assert len(want)==len(got)
                    maxerr=0;nonexact=0;first=None
                    for j,(a,b) in enumerate(zip(got,want)):
                        err=abs(a-b);maxerr=max(maxerr,err);nonexact+=err!=0
                        if (err>1 or (j%4==3 and err)) and first is None:
                            first=dict(pixel=j//4,channel=j%4,native=a,reference=b)
                    row.update(max_error=maxerr,nonexact=nonexact)
                    if first:row["first_mismatch"]=first
                    assert first is None,"BGRA tolerance exceeded"
                    # Only rounding ties may differ against the floating oracle.
                    # Exact rational synthetic gate remains mandatory.
                    assert nonexact<=max(4,len(got)//1000),"too many nonexact bytes"
                    key=[depth,*config[:3]]
                    if key not in g["configs"]:g["configs"].append(key)
                    g["passed"]+=1;g["pixels"]+=len(got)//4;g["bytes"]+=len(got)
                    g["max_error"]=max(g["max_error"],maxerr);g["nonexact"]+=nonexact
                    row.update(status="PASS",pixels=len(got)//4)
                except Exception as e:row["error"]=str(e);g["failed"]+=1
                rows.append(row);print("HEVC BGRA item:",row,flush=True);save("IN_PROGRESS")
            assert path.read_bytes()==raw
        except Exception as e:
            g["failed"]+=1;rows.append(dict(group=name,file=path.name,status="FAIL",error=str(e)))
            print(rows[-1],flush=True)
        save("IN_PROGRESS")
    g["pass"]=g["passed"]==expected and g["deferred"]==expected_skip and not g["failed"]
    print("HEVC BGRA group:",name,g,flush=True)
g=summary["color"]
cover=all({c[1] for c in g["configs"] if c[0]==d}=={1,6,9} and
          {c[2] for c in g["configs"] if c[0]==d}=={0,1} and
          {c[3] for c in g["configs"] if c[0]==d}==set(range(6)) for d in (8,10))
legacy=[r for r in rows if r["status"]=="PASS" and r["group"] in ("base","extended") and not ("-d10-" in r["file"] and r["item"]==1)]
status="PASS" if len(legacy)==48 and sum(r["pixels"] for r in legacy)==1044096 and all(v["pass"] for v in summary.values()) and cover and g["pixels"]==104592 else "FAIL"
save(status)
print(f"HEVC independent BGRA pictures: {sum(g['passed'] for g in summary.values())}/164 items / {sum(g['pixels'] for g in summary.values())} pixels / {sum(g['nonexact'] for g in summary.values())} rounding differences / metadata coverage={cover} {status}",flush=True)
if status!="PASS":raise SystemExit(1)
