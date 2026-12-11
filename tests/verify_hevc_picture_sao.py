"""Complete HEVC loop-filter parity, independent normal and SAO-suppressed FFmpeg outputs."""
import hashlib
import os
import json
import pathlib
import subprocess
import sys
if __name__=="__main__":
    native,deblock,reference,items,graph,base,extended,active,sao,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:])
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
def reference_planes(path,skip_sao):
    env=dict(os.environ);env.pop("CPV_TEST_SKIP_SAO",None)
    if skip_sao:env["CPV_TEST_SKIP_SAO"]="1"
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
    return result,q.stderr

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

def sao_records(text):
    plain=[];extra={};item=None
    for line in text.splitlines():
        tag,*p=line.split()
        if tag=="ITEM":
            item=int(p[0]);extra[item]=dict(modes={},merges=None)
        elif tag=="MODES":
            assert item is not None
            c,b,e=map(int,p);assert c not in extra[item]["modes"] and min(b,e)>=0
            extra[item]["modes"][c]=(b,e);continue
        elif tag=="MERGES":
            assert item is not None and extra[item]["merges"] is None
            v=list(map(int,p));assert len(v)==2 and min(v)>=0
            extra[item]["merges"]=v;continue
        elif tag=="END":item=None
        plain.append(line)
    data,skip=native_records("\n".join(plain))
    assert set(data)==set(extra)
    for i,d in data.items():
        assert set(d["planes"])==set(extra[i]["modes"]) and extra[i]["merges"] is not None
        d.update(extra[i])
        for c,(b,e) in d["modes"].items():
            assert b+e==d["stats"][c][2]
    return data,skip

if __name__=="__main__":
    rows=[];summary={}
    def save(status):
        (out/"report.json").write_text(json.dumps(dict(status=status,groups=summary,items=rows),indent=2))
    for name,directory,expected,expected_skip,expected_samples in (
            ("base",base,36,0,None),("extended",extended,36,0,None),
            ("deblock",active,24,0,294912),("sao",sao,36,0,442368)):
        group=dict(files=0,passed=0,deferred=0,failed=0,samples=0,active_items=0,
                   changed_by_depth={},mode_changed=[0,0],mode_ctus=[0,0],merges=[0,0])
        summary[name]=group
        manifest=json.loads((directory/"report.json").read_text())
        assert len(manifest)==(24 if name in ("base","extended") else expected) and all(e["status"]=="PASS" for e in manifest)
        for entry in manifest:
            path=directory/(entry["name"]+".heic");raw=path.read_bytes();group["files"]+=1
            try:
                assert hashlib.sha256(raw).hexdigest()==entry["sha256"]
                data,skip=sao_records(run(native,path).stdout)
                before,bskip=native_records(run(deblock,path).stdout)
                streams=annexb(path,raw)
                assert skip==bskip and set(data)==set(before) and set(streams)==set(data)|set(skip)
                for i,flags in skip.items():
                    rows.append(dict(group=name,file=path.name,item=i,status="DEFERRED",flags=flags));group["deferred"]+=1
                for i,d in data.items():
                    row=dict(group=name,file=path.name,item=i,status="FAIL",depth=d["depth"],
                             native_stats=d["stats"],native_modes=d["modes"],merges=d["merges"])
                    try:
                        stream=out/"reference-input.hevc";stream.write_bytes(streams[i])
                        off,_=reference_planes(stream,True)
                        final,_=reference_planes(stream,False)
                        if d["chroma"]:assert set(final)==set(off)=={0,1,2}
                        mismatch=difference(before[i]["planes"],off)
                        if mismatch:row["first_deblock_mismatch"]=mismatch
                        mismatch2=difference(d["planes"],final)
                        if mismatch2:row["first_final_mismatch"]=mismatch2
                        changes={}
                        for c,(w,h,v) in d["planes"].items():
                            assert off[c][:2]==final[c][:2]==(w,h)
                            changes[c]=sum(a!=b for a,b in zip(off[c][2],final[c][2]))
                        row["reference_changed"]=changes
                        assert not mismatch,"deblock mismatch on SAO corpus"
                        assert not mismatch2,"final SAO plane mismatch"
                        assert all(changes[c]==d["stats"][c][2] for c in changes),"SAO activity mismatch"
                        samples=sum(len(v[2]) for v in d["planes"].values())
                        group["passed"]+=1;group["samples"]+=samples
                        group["active_items"]+=int(any(changes.values()))
                        depth=str(d["depth"])
                        totals=group["changed_by_depth"].setdefault(depth,[0,0,0])
                        for c,n in changes.items():
                            totals[c]+=n
                            for k in (0,1):
                                group["mode_changed"][k]+=d["modes"][c][k]
                                group["mode_ctus"][k]+=d["stats"][c][k]
                        for k in (0,1):group["merges"][k]+=d["merges"][k]
                        row.update(status="PASS",samples=samples)
                    except Exception as e:
                        row["error"]=str(e);group["failed"]+=1
                    rows.append(row);print("HEVC final picture:",row,flush=True);save("IN_PROGRESS")
                assert path.read_bytes()==raw
            except Exception as e:
                group["failed"]+=1;rows.append(dict(group=name,file=path.name,status="FAIL",error=str(e)))
                print(rows[-1],flush=True)
            save("IN_PROGRESS")
        group["pass"]=group["passed"]==expected and group["deferred"]==expected_skip and not group["failed"] and (expected_samples is None or group["samples"]==expected_samples)
        print("HEVC picture SAO group:",name,group,flush=True)
    g=summary["sao"]
    active_gate=(g["active_items"]>=6 and set(g["changed_by_depth"])=={"8","10"} and
                 all(sum(a)>0 for a in g["changed_by_depth"].values()) and
                 all(sum(a[c] for a in g["changed_by_depth"].values())>0 for c in range(3)) and
                 all(n>0 for n in g["mode_changed"]))
    # Both merge directions are mandatory in synthetic tests; record real
    # merge coverage separately. A later expanded corpus can require each.
    legacy=[r for r in rows if r["status"]=="PASS" and r["group"] in ("base","extended") and not ("-d10-" in r["file"] and r["item"]==1)]
    status="PASS" if all(g["pass"] for g in summary.values()) and len(legacy)==48 and sum(r["samples"] for r in legacy)==1356800 and active_gate else "FAIL"
    save(status)
    print(f"HEVC independent final filtered planes: {sum(g['passed'] for g in summary.values())}/132 items / {sum(g['samples'] for g in summary.values())} samples / active SAO gate={active_gate} {status}",flush=True)
    if status!="PASS":raise SystemExit(1)
