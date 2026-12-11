"""Independent full coded-plane deblock comparison; SAO suppressed only in reference."""
import hashlib
import os
import json
import pathlib
import subprocess
import sys
native,reference,items,graph,base,extended,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:8])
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
def native_records(text):
    data={};skips={};active=None
    for line in text.splitlines():
        tag,*p=line.split()
        if tag=="SKIP":
            i,flag=map(int,p)
            assert active is None and i not in skips and i not in data and flag
            skips[i]=flag
        elif tag=="ITEM":
            i,depth,chroma,disabled=map(int,p)
            assert active is None and i not in data and i not in skips and depth in (8,10) and chroma in (0,1) and disabled in (0,1)
            active=i;data[i]=dict(depth=depth,chroma=chroma,disabled=disabled,planes={},stats={})
        elif tag=="PLANE":
            assert active is not None
            c,v=plane(p);d=data[active]
            assert c not in d["planes"] and all(0<=s<(1<<d["depth"]) for s in v[2])
            d["planes"][c]=v
        elif tag=="STATS":
            assert active is not None
            c,v,h,n=map(int,p);d=data[active]
            assert c in d["planes"] and c not in d["stats"] and min(v,h,n)>=0
            d["stats"][c]=(v,h,n)
        elif tag=="END":
            assert active is not None and p==[str(active)]
            d=data[active];want={0,1,2} if d["chroma"] else {0}
            assert set(d["planes"])==set(d["stats"])==want
            w,h,_=d["planes"][0]
            assert not d["chroma"] or all(d["planes"][c][:2]==(w//2,h//2) for c in (1,2))
            assert not d["disabled"] or all(s==(0,0,0) for s in d["stats"].values())
            active=None
        else:raise AssertionError(tag)
    assert active is None
    return data,skips
def reference_planes(path):
    env=dict(os.environ,CPV_TEST_SKIP_SAO="1")
    q=subprocess.run([str(reference),str(path),"planes"],env=env,capture_output=True,text=True,timeout=90)
    if q.returncode:raise RuntimeError(f"reference exit={q.returncode}: {q.stderr[-1800:]}")
    result={};frames=0
    for l in q.stdout.splitlines():
        tag,*p=l.split()
        if tag=="FRAMES":
            assert p==["1"];frames+=1
        elif tag=="PLANE":
            c,v=plane(p);assert c not in result;result[c]=v
        else:raise AssertionError(tag)
    assert frames==1 and 0 in result
    return result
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
rows=[];files=passed=failed=skipped=samples=0
totals={str(c):[0,0,0] for c in range(3)};depths={};disabled=0
def save(status):
    (out/"report.json").write_text(json.dumps(dict(status=status,files=files,passed=passed,failed=failed,
        deferred=skipped,samples=samples,disabled=disabled,depths=depths,stats_by_component=totals,
        comparator_negatives=3,items=rows),indent=2))
for directory in (base,extended):
    manifest=json.loads((directory/"report.json").read_text())
    assert len(manifest)==24 and all(x["status"]=="PASS" for x in manifest)
    for entry in manifest:
        p=directory/(entry["name"]+".heic");raw=p.read_bytes();files+=1
        try:
            digest=hashlib.sha256(raw).hexdigest();assert digest==entry["sha256"]
            native_data,skip=native_records(run(native,p).stdout)
            streams=annexb(p,raw);assert set(streams)==set(native_data)|set(skip)
            for i,flag in skip.items():
                rows.append(dict(file=p.name,item=i,status="DEFERRED",flags=flag));skipped+=1
            for i,d in native_data.items():
                row=dict(file=p.name,item=i,status="FAIL",input_sha256=digest)
                try:
                    sample=out/"reference-input.hevc";sample.write_bytes(streams[i])
                    ref=reference_planes(sample)
                    # A decoder may expose neutral chroma for a monochrome stream.
                    # Compare all coded planes, not synthesized chroma.
                    if d["chroma"]:assert set(ref)=={0,1,2}
                    mismatch=difference(d["planes"],ref)
                    if mismatch:
                        row["first_mismatch"]=mismatch
                        raise AssertionError("deblocked plane mismatch")
                    n=sum(len(v[2]) for v in d["planes"].values())
                    row.update(status="PASS",samples=n,depth=d["depth"],chroma=d["chroma"],disabled=d["disabled"],stats=d["stats"])
                    passed+=1;samples+=n;disabled+=d["disabled"]
                    depths[str(d["depth"])]=depths.get(str(d["depth"]),0)+n
                    for c,stats in d["stats"].items():
                        totals[str(c)]=[x+y for x,y in zip(totals[str(c)],stats)]
                except Exception as e:
                    row["error"]=str(e);failed+=1;print(row,flush=True)
                rows.append(row);save("IN_PROGRESS")
            assert p.read_bytes()==raw
        except Exception as e:
            failed+=1;rows.append(dict(file=p.name,status="FAIL",error=str(e)));print(rows[-1],flush=True)
        save("IN_PROGRESS")
status="PASS" if (files,passed,failed,skipped,samples)==(48,48,0,24,1356800) and set(depths)=={"8","10"} else "FAIL"
save(status)
print(f"HEVC independent deblocked planes: {passed}/48 items / {samples} samples / {failed} failed / {skipped} deferred / stats={totals} / {disabled} disabled {status}",flush=True)
if status!="PASS":raise SystemExit(1)
