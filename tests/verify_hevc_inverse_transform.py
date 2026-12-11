"""Compare full spatial residual blocks before prediction addition against FFmpeg."""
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
def add(target,v):
    assert len(v)>=4
    c,x,y,log=v[:4];key=(c,x,y,log)
    assert 0<=c<=2 and min(x,y)>=0 and 2<=log<=5
    assert key not in target and len(v)==4+(1<<(2*log))
    assert all(-32768<=z<=32767 for z in v[4:])
    target[key]=tuple(v[4:])
def parse_native(text):
    result={};deferred={};ends={}
    for line in text.splitlines():
        tag,*parts=line.split();v=list(map(int,parts));id=v[0]
        if tag=="ITEM":
            assert len(v)==1 and id not in result and id not in deferred
            result[id]={}
        elif tag=="T":
            assert id in result and id not in ends
            add(result[id],v[1:])
        elif tag=="END":
            assert len(v)==4 and id in result and id not in ends
            assert v[1]>0 and v[2]==len(result[id]) and v[3]==sum(map(len,result[id].values()))
            ends[id]=v[1:]
        elif tag=="SKIP":
            assert len(v)==2 and id not in result and id not in deferred and v[1]>0
            deferred[id]=v[1]
        else:raise AssertionError(line)
    assert result.keys()==ends.keys()
    return result,deferred,ends
def parse_reference(text):
    result={}
    for line in text.splitlines():
        if line.startswith("CPVT "):add(result,list(map(int,line.split()[1:])))
    return result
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

def difference(a,b):
    for k in sorted(a.keys()|b.keys()):
        if k not in a or k not in b:return {"block":k,"native_present":k in a,"reference_present":k in b}
        if a[k]!=b[k]:
            i=next(i for i,(x,y) in enumerate(zip(a[k],b[k])) if x!=y)
            return {"block":k,"sample":i,"native":a[k][i],"reference":b[k][i]}
    return None
k=(0,0,0,2);one={k:(0,)*16}
assert difference(one,dict(one)) is None
assert difference(one,{}) is not None and difference({},one) is not None
assert difference(one,{k:(1,)+(0,)*15}) is not None
try:
    add({},[0,0,0,2,1])
except AssertionError:pass
else:raise AssertionError("wrong length accepted")
try:
    add(dict(one),[0,0,0,2]+[0]*16)
except AssertionError:pass
else:raise AssertionError("duplicate accepted")
if __name__=="__main__":
    rows=[];files=passed=failed=skipped=ctus=blocks=samples=0
    kinds={}
    def save(status):
        (out/"report.json").write_text(json.dumps({"status":status,"files":files,"passed":passed,"failed":failed,
            "deferred":skipped,"ctus":ctus,"blocks":blocks,"samples":samples,"transform_histogram":kinds,
            "comparator_negative":5,"items":rows},indent=2))
    for directory in (base,extended):
        manifest=json.loads((directory/"report.json").read_text())
        assert len(manifest)==24 and all(x["status"]=="PASS" for x in manifest)
        for entry in manifest:
            p=directory/(entry["name"]+".heic");raw=p.read_bytes();files+=1
            try:
                digest=hashlib.sha256(raw).hexdigest();assert digest==entry["sha256"]
                a,skip,ends=parse_native(run(native,"heif",p).stdout)
                streams=annexb(p,raw);assert set(streams)==set(a)|set(skip)
                for id,flag in skip.items():
                    rows.append({"file":p.name,"item":id,"status":"DEFERRED","flags":flag});skipped+=1
                for id,actual in a.items():
                    row={"file":p.name,"item":id,"status":"FAIL","input_sha256":digest}
                    try:
                        sample=out/"reference-input.hevc";sample.write_bytes(streams[id])
                        q=run(reference,sample);assert q.stdout.strip()=="FRAMES 1"
                        expected=parse_reference(q.stderr)
                        mismatch=difference(actual,expected)
                        if mismatch is not None:
                            row["first_mismatch"]=mismatch
                            raise AssertionError("spatial residual mismatch")
                        for key in actual:
                            c,x,y,log=key
                            kind=("DST" if c==0 and log==2 else "DCT")+str(1<<log)
                            kinds[kind]=kinds.get(kind,0)+1
                        row["ctus"],row["blocks"],row["samples"]=ends[id]
                        row["status"]="PASS";passed+=1;ctus+=ends[id][0];blocks+=ends[id][1];samples+=ends[id][2]
                    except Exception as e:
                        row["error"]=str(e);failed+=1;print(row,flush=True)
                    rows.append(row);save("IN_PROGRESS")
                assert p.read_bytes()==raw
            except Exception as e:
                failed+=1;row={"file":p.name,"status":"FAIL","error":str(e)};rows.append(row);print(row,flush=True)
            save("IN_PROGRESS")
    legacy=[r for r in rows if r["status"]=="PASS" and not ("-d10-" in r["file"] and r["item"]==1)]
    status="PASS" if (files,passed,failed,skipped)==(48,72,0,0) and len(legacy)==48 and sum(r["ctus"] for r in legacy)==328 and sum(r["blocks"] for r in legacy)==25043 and sum(r["samples"] for r in legacy)==1354016 and samples>1354016 else "FAIL"
    save(status)
    print(f"HEVC independent inverse transform: {files} HEIC / {passed} exact items / {ctus} CTUs / {blocks} blocks / {samples} spatial residual samples / {kinds} / {failed} failed / {skipped} deferred {status}",flush=True)
    if status!="PASS":raise SystemExit(1)
