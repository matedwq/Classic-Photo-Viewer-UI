"""Compare inverse-quantized coefficients of identical real HEVC samples.
Independent FFmpeg HEVC decoder instrumented after inverse quantization.
HEIF byte ranges use qualified locator probes, not the native CABAC decoder.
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
def add(target,values):
    assert len(values)==7
    c,x0,y0,log,x,y,v=values
    assert 0<=c<=2 and 2<=log<=5 and 0<=x<1<<log and 0<=y<1<<log and -32768<=v<=32767 and v!=0
    assert x0>=0 and y0>=0
    key=tuple(values[:-1])
    assert key not in target,("duplicate coefficient",key)
    target[key]=v
def parse_native(text):
    result={};deferred={};ends={};qps={};lumas={}
    for line in text.splitlines():
        tag,*parts=line.split();v=list(map(int,parts))
        id=v[0]
        if tag=="ITEM":
            assert len(v)==1 and id not in result and id not in deferred
            result[id]={};qps[id]={};lumas[id]={}
        elif tag=="QP":
            assert len(v)==7 and id in result and id not in ends
            c,x,y,log,qp,luma=v[1:];key=(c,x,y,log)
            assert 0<=c<=2 and min(x,y)>=0 and 2<=log<=5 and 0<=qp<=63 and -12<=luma<=51
            assert key not in qps[id]
            qps[id][key]=qp;lumas[id][key]=luma
        elif tag=="Q":
            assert id in result and id not in ends
            add(result[id],v[1:])
        elif tag=="END":
            assert len(v)==4 and id in result and id not in ends
            count=len(result[id]);blocks=len({k[:4] for k in result[id]})
            assert v[1]>0 and v[2]==len(qps[id]) and v[2]>=blocks and v[3]==count
            assert {k[:4] for k in result[id]}<=qps[id].keys()
            ends[id]=v[1:]
        elif tag=="SKIP":
            assert len(v)==2 and id not in result and id not in deferred and v[1]>0
            deferred[id]=v[1]
        else:raise AssertionError(line)
    assert result.keys()==ends.keys()
    return result,deferred,ends,qps,lumas
def parse_reference(text):
    result={};qps={};seen=set()
    for line in text.splitlines():
        if line.startswith("CPVD "):
            values=list(map(int,line.split()[1:]))
            assert len(values)==8 and 0<=values[-1]<=63
            key=tuple(values[:4]);coord=tuple(values[:6])
            assert coord not in seen,("duplicate reference position",coord)
            seen.add(coord)
            qp=values[-1]
            if key in qps:assert qps[key]==qp,("inconsistent reference QP",key)
            else:qps[key]=qp
            if values[-2]:add(result,values[:-1])
    return result,qps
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
    for key in sorted(a.keys()|b.keys()):
        if a.get(key,0)!=b.get(key,0):return {"key":key,"native":a.get(key,0),"reference":b.get(key,0)}
    return None
# Comparator checks: wrong magnitude, wrong sign, missing coefficient,
# wrong location and duplicate coefficient must not silently pass.
one={(0,0,0,2,0,0):1}
assert difference(one,dict(one)) is None
for other in ({(0,0,0,2,0,0):2},{(0,0,0,2,0,0):-1},{},{(0,0,0,2,1,0):1}):
    assert difference(one,other) is not None
try:
    parse_reference("CPVD 0 0 0 2 0 0 1 22\nCPVD 0 0 0 2 0 0 1 22")
except AssertionError:pass
else:raise AssertionError("duplicate accepted")
# Extra QP comparator negatives: missing block, extra block, different QP.
def qp_difference(a,b):
    for key in sorted(a.keys()|b.keys()):
        if a.get(key)!=b.get(key):
            return {"key":key,"native":a.get(key),"reference":b.get(key)}
    return None
qkey=(0,0,0,2)
assert qp_difference({qkey:22},{qkey:22}) is None
assert qp_difference({qkey:22},{qkey:23}) is not None
assert qp_difference({qkey:0},{}) is not None
assert qp_difference({},{qkey:0}) is not None
try:
    parse_reference("CPVD 0 0 0 2 0 0 1 22\nCPVD 0 0 0 2 0 1 1 23")
except AssertionError:pass
else:raise AssertionError("inconsistent QP accepted")
if __name__=="__main__":
    rows=[];files=passed=failed=skipped=ctus=blocks=coeff=qp_blocks=0
    qp_hist={};component_qp={str(i):{} for i in range(3)};luma_values=set()
    def save(status):
        (out/"report.json").write_text(json.dumps({"status":status,"files":files,"passed":passed,"failed":failed,
            "deferred":skipped,"ctus":ctus,"blocks":blocks,"nonzero_coefficients":coeff,
            "comparator_negative":9,"qp_blocks":qp_blocks,"qp_histogram":qp_hist,
            "component_qp_histogram":component_qp,"luma_qp_values":sorted(luma_values),"items":rows},indent=2))
    for directory in (base,extended):
        manifest=json.loads((directory/"report.json").read_text())
        assert len(manifest)==24 and all(x["status"]=="PASS" for x in manifest)
        for entry in manifest:
            p=directory/(entry["name"]+".heic");raw=p.read_bytes();files+=1
            try:
                digest=hashlib.sha256(raw).hexdigest();assert digest==entry["sha256"]
                a,skip,ends,qps,lumas=parse_native(run(native,"heif",p).stdout)
                samples=annexb(p,raw);assert set(samples)==set(a)|set(skip)
                for id,flag in skip.items():
                    rows.append({"file":p.name,"item":id,"status":"DEFERRED","flags":flag});skipped+=1
                for id,actual in a.items():
                    row={"file":p.name,"item":id,"status":"FAIL","input_sha256":digest,
                        "annexb_sha256":hashlib.sha256(samples[id]).hexdigest()}
                    try:
                        sample=out/"reference-input.hevc";sample.write_bytes(samples[id])
                        q=run(reference,sample);assert q.stdout.strip()=="FRAMES 1"
                        expected,reference_qp=parse_reference(q.stderr)
                        qp_mismatch=qp_difference(qps[id],reference_qp)
                        if qp_mismatch is not None:
                            row["first_qp_mismatch"]=qp_mismatch
                            raise AssertionError("effective QP mismatch")
                        assert len(reference_qp)==ends[id][1]
                        row["native_nonzero"]=len(actual);row["reference_nonzero"]=len(expected)
                        mismatch=difference(actual,expected)
                        if mismatch is not None:
                            row["first_mismatch"]=mismatch
                            raise AssertionError("inverse-quantized coefficient mismatch")
                        # All omitted positions represent zero; block presence also checked.
                        assert actual.keys()==expected.keys()
                        assert ends[id][1]>=len({k[:4] for k in expected})
                        row["ctus"],row["blocks"],row["nonzero"]=ends[id]
                        row["qp_blocks"]=len(reference_qp)
                        row["effective_qp_values"]=sorted(set(reference_qp.values()))
                        row["luma_qp_values"]=sorted(set(lumas[id].values()))
                        for key,qp in reference_qp.items():
                            qp_hist[qp]=qp_hist.get(qp,0)+1
                            h=component_qp[str(key[0])];h[qp]=h.get(qp,0)+1
                        luma_values.update(lumas[id].values());qp_blocks+=len(reference_qp)
                        row["status"]="PASS";passed+=1;ctus+=ends[id][0];blocks+=ends[id][1];coeff+=len(actual)
                    except Exception as e:
                        row["error"]=str(e);failed+=1;print(row,flush=True)
                    rows.append(row);save("IN_PROGRESS")
                assert p.read_bytes()==raw
            except Exception as e:
                failed+=1;row={"file":p.name,"status":"FAIL","error":str(e)};rows.append(row);print(row,flush=True)
            save("IN_PROGRESS")
    legacy=[r for r in rows if r["status"]=="PASS" and not ("-d10-" in r["file"] and r["item"]==1)]
    status="PASS" if (files,passed,failed,skipped)==(48,72,0,0) and len(legacy)==48 and sum(r["ctus"] for r in legacy)==328 and sum(r["blocks"] for r in legacy)==25043 and sum(r["qp_blocks"] for r in legacy)==25043 and sum(r["nonzero"] for r in legacy)==617520 and blocks==qp_blocks and blocks>25043 and coeff>617520 else "FAIL"
    save(status)
    print(f"HEVC effective QP trace: {qp_blocks} blocks / {len(qp_hist)} distinct effective QP values / {len(luma_values)} distinct luma QP values / 9 comparator negatives {status}",flush=True)
    print(f"HEVC independent inverse quantized trace: {files} HEIC / {passed} exact items / {ctus} CTUs / {blocks} blocks / {coeff} signed nonzero coefficients / {failed} failed / {skipped} deferred {status}",flush=True)
    if status!="PASS":raise SystemExit(1)
