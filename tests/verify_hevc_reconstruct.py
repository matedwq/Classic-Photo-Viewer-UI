"""Compare native full coded-picture reconstruction BEFORE loop filters.
FFmpeg reference: actual prediction pixels plus spatial residual trace and clip.
No FFmpeg reference samples are supplied to the native decoder.
"""
import hashlib
import json
import pathlib
import subprocess
import sys
if __name__=="__main__":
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


def put(target,key,values):
    assert key not in target,("duplicate block",key)
    target[key]=values
def native_records(text):
    data={};skips={};ends={}
    for line in text.splitlines():
        tag,*parts=line.split();v=list(map(int,parts));id=v[0]
        if tag=="ITEM":
            assert len(v)==1 and id not in data and id not in skips
            data[id]={"E":{},"P":{},"R":{}}
        elif tag in ("E","P","R"):
            assert id in data and id not in ends
            c,x,y,log,extra=v[1:6];key=(c,x,y,log)
            assert 0<=c<=2 and min(x,y)>=0 and 2<=log<=5
            assert 0<=extra<=(1 if tag=="R" else 34)
            assert len(v[6:])==((4<<log)+1 if tag=="E" else 1<<(2*log))
            put(data[id][tag],key,(extra,v[6:]))
        elif tag=="END":
            assert id in data and id not in ends and len(v)==9
            ctus,blocks,samples,coded,depth,chroma,w,h=v[1:]
            assert depth in (8,10) and chroma in (0,1) and min(w,h)>0
            assert ctus>0 and blocks==len(data[id]["R"])
            assert data[id]["E"].keys()==data[id]["P"].keys()==data[id]["R"].keys()
            assert samples==sum(len(a[1]) for a in data[id]["R"].values())
            assert coded==sum(a[0] for a in data[id]["R"].values())
            assert samples==w*h*(3 if chroma else 2)//2
            for group in data[id].values():
                assert all(0<=s<(1<<depth) for _,values in group.values() for s in values)
            ends[id]=v[1:]
        elif tag=="SKIP":
            assert len(v)==2 and id not in data and id not in skips and v[1]>0
            skips[id]=v[1]
        else:raise AssertionError(line)
    assert data.keys()==ends.keys()
    return data,skips,ends
def reference_records(text):
    edges={};pred={};res={};depths=set()
    for line in text.splitlines():
        if not line.startswith(("CPVF ","CPVP ","CPVT ")):continue
        tag,*parts=line.split();v=list(map(int,parts))
        if tag=="CPVF":
            depth,log,c,mode,strong,disabled,x,y=v[:8];values=v[8:]
            assert len(values)==(4<<log)+1
            put(edges,(c,x,y,log),(mode,values))
        elif tag=="CPVP":
            depth,log,c,mode,x,y=v[:6];values=v[6:]
            assert len(values)==1<<(2*log)
            put(pred,(c,x,y,log),(mode,values));depths.add(depth)
        else:
            c,x,y,log=v[:4];values=v[4:]
            assert len(values)==1<<(2*log) and all(-32768<=s<=32767 for s in values)
            put(res,(c,x,y,log),values)
    assert len(depths)==1 and edges.keys()==pred.keys() and res.keys()<=pred.keys()
    depth=depths.pop();assert depth in (8,10)
    maximum=(1<<depth)-1
    recon={}
    for k,(mode,pixels) in pred.items():
        assert all(0<=s<=maximum for s in pixels)
        coded=k in res
        residual=res.get(k,[0]*len(pixels))
        recon[k]=(int(coded),[min(maximum,max(0,p+d)) for p,d in zip(pixels,residual)])
    return {"E":edges,"P":pred,"R":recon},depth
def difference(actual,expected):
    # Compare references and prediction before residual addition to localize divergence.
    for tag in ("E","P","R"):
        a,b=actual[tag],expected[tag]
        for k in sorted(a.keys()|b.keys()):
            if k not in a or k not in b:return {"stage":tag,"block":k,"native_present":k in a,"reference_present":k in b}
            mode1,v=a[k];mode2,w=b[k]
            if mode1!=mode2:return {"stage":tag,"block":k,"native_mode_or_cbf":mode1,"reference_mode_or_cbf":mode2}
            if v!=w:
                i=next(i for i,(x,y) in enumerate(zip(v,w)) if x!=y)
                return {"stage":tag,"block":k,"sample":i,"native":v[i],"reference":w[i]}
    return None
k=(0,0,0,2);one={"E":{k:(1,[0]*17)},"P":{k:(1,[0]*16)},"R":{k:(0,[0]*16)}}
assert difference(one,one) is None
for tag in one:
    other={t:dict(v) for t,v in one.items()}
    other[tag]={}
    assert difference(one,other)["stage"]==tag
other={t:dict(v) for t,v in one.items()}
other["R"][k]=(0,[1]+[0]*15)
assert difference(one,other)["sample"]==0
if __name__=="__main__":
    rows=[];files=passed=failed=skipped=ctus=blocks=samples=coded=0
    components={};bit_depths={}
    def save(status):
        (out/"report.json").write_text(json.dumps({"status":status,"files":files,"passed":passed,"failed":failed,
            "deferred":skipped,"ctus":ctus,"blocks":blocks,"coded_blocks":coded,"zero_cbf_blocks":blocks-coded,
            "samples":samples,"components":components,"bit_depths":bit_depths,"comparator_negative":4,"items":rows},indent=2))
    for directory in (base,extended):
        manifest=json.loads((directory/"report.json").read_text())
        assert len(manifest)==24 and all(x["status"]=="PASS" for x in manifest)
        for entry in manifest:
            p=directory/(entry["name"]+".heic");raw=p.read_bytes();files+=1
            try:
                digest=hashlib.sha256(raw).hexdigest();assert digest==entry["sha256"]
                a,skip,ends=native_records(run(native,"heif",p).stdout)
                streams=annexb(p,raw);assert set(streams)==set(a)|set(skip)
                for id,flag in skip.items():
                    rows.append({"file":p.name,"item":id,"status":"DEFERRED","flags":flag});skipped+=1
                for id,actual in a.items():
                    row={"file":p.name,"item":id,"status":"FAIL","input_sha256":digest}
                    try:
                        sample=out/"reference-input.hevc";sample.write_bytes(streams[id])
                        q=run(reference,sample);assert q.stdout.strip()=="FRAMES 1"
                        expected,depth=reference_records(q.stderr)
                        assert depth==ends[id][4]
                        mismatch=difference(actual,expected)
                        if mismatch is not None:
                            row["first_mismatch"]=mismatch
                            raise AssertionError("pre-filter reconstruction mismatch")
                        ctu,nblocks,nsamples,ncoded,d,chroma,w,h=ends[id]
                        row.update({"ctus":ctu,"blocks":nblocks,"samples":nsamples,"coded_blocks":ncoded,
                                    "depth":d,"chroma":chroma,"width":w,"height":h,"status":"PASS"})
                        for key,(_,v) in actual["R"].items():
                            name=str(key[0]);components[name]=components.get(name,0)+len(v)
                        bit_depths[str(d)]=bit_depths.get(str(d),0)+nsamples
                        passed+=1;ctus+=ctu;blocks+=nblocks;samples+=nsamples;coded+=ncoded
                    except Exception as e:
                        row["error"]=str(e);failed+=1;print(row,flush=True)
                    rows.append(row);save("IN_PROGRESS")
                assert p.read_bytes()==raw
            except Exception as e:
                failed+=1;row={"file":p.name,"status":"FAIL","error":str(e)};rows.append(row);print(row,flush=True)
            save("IN_PROGRESS")
    legacy=[r for r in rows if r["status"]=="PASS" and not ("-d10-" in r["file"] and r["item"]==1)]
    status="PASS" if (files,passed,failed,skipped)==(48,72,0,0) and len(legacy)==48 and sum(r["ctus"] for r in legacy)==328 and sum(r["blocks"] for r in legacy)==25205 and sum(r["coded_blocks"] for r in legacy)==25043 and sum(r["samples"] for r in legacy)==1356800 and samples>1356800 and set(components)=={"0","1","2"} and set(bit_depths)=={"8","10"} else "FAIL"
    save(status)
    print(f"HEVC independent pre-filter reconstruction: {files} HEIC / {passed} exact items / {ctus} CTUs / {blocks} blocks / {coded} coded / {blocks-coded} zero CBF / {samples} reconstructed samples / {failed} failed / {skipped} deferred {status}",flush=True)
    if status!="PASS":raise SystemExit(1)
