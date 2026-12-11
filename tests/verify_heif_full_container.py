"""P3.2e.3a: independent full-container discovery and exact baseline qualification.
Do not treat different RGB interpolation or diagnostic exclusions as full PASS.
The oracle receives complete HEIC files, not native-extracted NALs.
"""
import hashlib
import json
import pathlib
import subprocess
import sys
from hevc_color_reference import bgra

native,oracle,build,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:])
out.mkdir(parents=True,exist_ok=True)
rows=[]
def run(exe,*args):
    q=subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=120)
    return q
def raster(s,ref=False):
    a=list(map(int,s.split()));w,h=a[:2];v=a[3:] if ref else a[2:]
    assert 0<w<=2048 and 0<h<=2048 and len(v)==4*w*h
    assert all(0<=x<=255 for x in v)
    return w,h,v
def stats(a,b):
    assert len(a)==len(b)
    d=[abs(x-y) for x,y in zip(a,b)]
    return dict(samples=len(d),different=sum(x!=0 for x in d),max_abs=max(d,default=0),sum_abs=sum(d))
def planes(s):
    result={};depths={}
    for l in s.splitlines():
        c,w,h,d,*v=map(int,l.split())
        assert c in range(4) and c not in result and d in (8,10)
        assert w>0 and h>0 and len(v)==w*h and all(0<=x<2**d for x in v)
        result[c]=(w,h,v);depths[c]=d
    assert set(result) in ({0,1,2},{0,1,2,3}) and depths[0]==depths[1]==depths[2]
    return result,depths
def save():
    (out/"report.json").write_text(json.dumps(dict(
        stage="P3.2e.3a",scope="full-container discovery, exact known-colour direct baseline; discrepancies remain open",
        cases=rows),indent=2))
def check(group,path,expected_hash=None,config=None,expected_alpha=None):
    raw=path.read_bytes();digest=hashlib.sha256(raw).hexdigest()
    if expected_hash:assert digest==expected_hash
    row=dict(group=group,file=path.name,sha256=digest,bytes=len(raw),baseline=config is not None)
    try:
        q=run(oracle,path,"rgba");row["reference_exit"]=q.returncode
        n=run(native,path);row["native_exit"]=n.returncode
        if q.returncode:row["reference_error"]=q.stderr[-1500:]
        if n.returncode:row["native_error"]=n.stderr[-1500:]
        if not q.returncode:
            rw,rh,rv=raster(q.stdout,True);has_alpha=int(q.stdout.split()[2])
            assert has_alpha in (0,1)
            row.update(reference_size=[rw,rh],reference_alpha=has_alpha)
            if expected_alpha is not None:row["reference_alpha_expected"]=has_alpha==expected_alpha
            row["reference_alpha_range"]=[min(rv[3::4]),max(rv[3::4])]
        if not n.returncode:
            nw,nh,nv=raster(n.stdout);row["native_size"]=[nw,nh]
        if not q.returncode and not n.returncode:
            row["same_geometry"]=(rw,rh)==(nw,nh)
            if row["same_geometry"]:
                row["rgb"]=stats([v for i,v in enumerate(nv) if i%4!=3],[v for i,v in enumerate(rv) if i%4!=3])
                row["alpha"]=stats(nv[3::4],rv[3::4])
        # Independent raw samples are from the complete HEIF graph, with transforms
        # disabled. RGBA output above still exercises the library's transforms.
        p=run(oracle,path,"planes");row["planes_exit"]=p.returncode
        if p.returncode:row["planes_error"]=p.stderr[-1500:]
        else:
            ps,ds=planes(p.stdout)
            row["raw_planes"]={str(c):[v[0],v[1],ds[c]] for c,v in ps.items()}
            if 3 in ps:
                a=ps[3][2];row["raw_alpha_range"]=[min(a),max(a)]
            if config is not None and not n.returncode:
                assert set(ps)=={0,1,2} and ps[0][:2]==(nw,nh)
                d,m,r,l=config;assert ds[0]==d
                expect=bgra(ps,d,m,r,l)
                if nv!=expect:expect=bgra(ps,d,m,r,l,True)
                row["exact_policy"]=stats(nv,expect)
        row["unchanged"]=path.read_bytes()==raw
    except Exception as e:
        row["error"]=repr(e)
        row["unchanged"]=path.read_bytes()==raw
    rows.append(row);save();print("HEIF full-container:",json.dumps(row),flush=True)

def manifest(folder):
    return json.loads((build/folder/"report.json").read_text())

for folder in ("heif-real","heif-real-extended"):
    entries=manifest(folder);assert len(entries)==24
    for e in entries:
        assert e["status"]=="PASS"
        check("encoder-original",build/folder/(e["name"]+".heic"),e["sha256"],expected_alpha=e["alpha"])
entries=manifest("heif-color-active");assert len(entries)==24
for e in entries:
    assert e["status"]=="PASS"
    check("known-colour-direct",build/"heif-color-active"/(e["name"]+".heic"),e["sha256"],
          (e["depth"],e["matrix"],e["full_range"],e["location"]),0)
for folder,group,count in (("heif-direct","oriented-direct",48),("heif-grid","flat-grid",12),("heif-alpha","alpha-graph",24)):
    entries=[e for e in manifest(folder)["items"] if e["expected_exit"]==0 and e["case"]!="original"]
    assert len(entries)==count
    for e in entries:
        assert e["status"]=="PASS"
        alpha=int(group=="alpha-graph" and not e["case"].startswith("opaque"))
        check(group,build/folder/e["file"],e.get("sha256"),expected_alpha=alpha)

assert len(rows)==156
groups={g: [r for r in rows if r["group"]==g] for g in sorted({r["group"] for r in rows})}
summary={}
for g,rs in groups.items():
    summary[g]=dict(cases=len(rs),reference_ok=sum(r.get("reference_exit")==0 for r in rs),
        native_ok=sum(r.get("native_exit")==0 for r in rs),
        same_geometry=sum(r.get("same_geometry",False) for r in rs),
        alpha_exact=sum(r.get("alpha",{}).get("different")==0 for r in rs),
        rgb_exact=sum(r.get("rgb",{}).get("different")==0 for r in rs),
        raw_ok=sum(r.get("planes_exit")==0 for r in rs),
        exact_policy=sum(r.get("exact_policy",{}).get("different")==0 for r in rs))
# Discovery is a separately named gate: preserve every discrepancy and require
# independent successful full-container decoding in each category. The 24
# known-colour direct images must also match the independent full-container
# samples under the established H.273/siting policy exactly.
baseline=groups["known-colour-direct"]
ok=all(r.get("unchanged") and "error" not in r for r in rows) and all(
    s["reference_ok"]>0 and s["same_geometry"]>0 for s in summary.values()) and all(
    r.get("exact_policy",{}).get("different")==0 and r.get("reference_alpha_expected") and r.get("same_geometry") for r in baseline)
status="PASS_DISCOVERY" if ok else "FAIL_DISCOVERY"
(out/"report.json").write_text(json.dumps(dict(status=status,full_qualification="PENDING",
    summary=summary,cases=rows),indent=2))
print("HEIF full-container discovery:",json.dumps(summary),status,flush=True)
if not ok:raise SystemExit(1)
