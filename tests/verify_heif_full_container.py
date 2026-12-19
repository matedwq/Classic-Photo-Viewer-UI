"""P3.2e.3a-R1: independent full-container discovery and exact baseline qualification.
Do not treat different RGB interpolation or diagnostic exclusions as full PASS.
The oracle receives complete HEIC files, not native-extracted NALs.
"""
import hashlib
import json
import pathlib
import subprocess
import sys
from hevc_color_reference import bgra

native,oracle,visible,items,build,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:])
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
FLAGS=("profile","sublayers","pcm","scaling","transform_skip","bypass","range_tools","tiles","wpp","multi_slice","field","sample")
def scope_records(s):
    data={};skips={};item=None
    for line in s.splitlines():
        tag,*p=line.split()
        if tag=="SKIP":
            i,mask=map(int,p)
            assert item is None and i not in data and i not in skips and mask
            skips[i]=dict(mask=mask,flags=[name for bit,name in enumerate(FLAGS) if mask&(1<<bit)])
        elif tag=="ITEM":
            i,d,ch,*geometry=map(int,p)
            assert item is None and i not in data and i not in skips
            item=i;data[i]=dict(depth=d,chroma=ch,geometry=geometry,planes={})
        elif tag=="PLANE":
            c,w,h,*v=map(int,p)
            assert item is not None and c not in data[item]["planes"] and len(v)==w*h
            data[item]["planes"][c]=(w,h,v)
        elif tag=="END":
            assert item is not None and p==[str(item)]
            assert set(data[item]["planes"])==({0,1,2} if data[item]["chroma"] else {0})
            item=None
        else:raise AssertionError(tag)
    assert item is None
    return data,skips
def plane_stats(a,b,ad,bd):
    result={}
    for c in sorted(set(a)|set(b)):
        if c not in a or c not in b:
            result[str(c)]={"missing":"native" if c not in a else "reference"};continue
        w,h,v=a[c];rw,rh,q=b[c]
        entry=dict(native_size=[w,h],reference_size=[rw,rh],native_depth=ad[c],reference_depth=bd[c])
        if (w,h)==(rw,rh):
            entry.update(stats(v,q))
            if v!=q:
                i=next(i for i,(x,y) in enumerate(zip(v,q)) if x!=y)
                entry["first"]=[i%w,i//w,v[i],q[i]]
        result[str(c)]=entry
    return result
def rotate_values(values,w,h,turn):
    r=[values[y*w:(y+1)*w] for y in range(h)]
    for _ in range(turn):r=[list(x) for x in zip(*r)][::-1]
    return len(r[0]),len(r),[x for row in r for x in row]
def alpha_differential(row,ps,ds,native_raster,ref_raster):
    if 3 not in ps:return
    w,h,a=ps[3];maximum=(1<<ds[3])-1
    rounded=[(v*255+maximum//2)//maximum for v in a]
    truncated=[v*255//maximum for v in a]
    turn=0
    if row["group"]=="alpha-graph":
        f=row["file"]
        turn=3 if "-grid-direct." in f else 1 if "-direct-grid." in f or "-grid-grid." in f else 0
    row["alpha_expected_turn"]=turn
    for name,ras in (("native",native_raster),("reference",ref_raster)):
        if ras is None:continue
        rw,rh,rv=ras
        for rounding,values in (("rounded",rounded),("truncated",truncated)):
            ew,eh,v=rotate_values(values,w,h,turn)
            if (rw,rh)==(ew,eh):
                row[name+"_alpha_rotated_"+rounding]=stats(rv[3::4],v)
            if (rw,rh)==(w,h):
                row[name+"_alpha_unrotated_"+rounding]=stats(rv[3::4],values)

def save():
    (out/"report.json").write_text(json.dumps(dict(
        stage="P3.2e.3a-R5",scope="full-container discovery, exact known-colour direct baseline; discrepancies remain open",
        cases=rows),indent=2))
def check(group,path,expected_hash=None,config=None,expected_alpha=None):
    raw=path.read_bytes();digest=hashlib.sha256(raw).hexdigest()
    if expected_hash:assert digest==expected_hash
    row=dict(group=group,file=path.name,sha256=digest,bytes=len(raw),baseline=config is not None)
    try:
        native_raster=ref_raster=None
        vi=run(visible,path);row["visible_exit"]=vi.returncode
        if vi.returncode:row["visible_error"]=vi.stderr[-1500:]
        else:
            coded,skips=scope_records(vi.stdout);row["scope_deferred"]=skips
        ip=run(items,path);assert ip.returncode==0,ip.stderr
        primary=int(ip.stdout.splitlines()[0].split()[0]);row["primary_id"]=primary
        q=run(oracle,path,"rgba");row["reference_exit"]=q.returncode
        n=run(native,path);row["native_exit"]=n.returncode
        if q.returncode:row["reference_error"]=q.stderr[-1500:]
        if n.returncode:row["native_error"]=n.stderr[-1500:]
        if not q.returncode:
            rw,rh,rv=raster(q.stdout,True);ref_raster=(rw,rh,rv);has_alpha=int(q.stdout.split()[2])
            assert has_alpha in (0,1)
            row.update(reference_size=[rw,rh],reference_alpha=has_alpha)
            if expected_alpha is not None:row["reference_alpha_expected"]=has_alpha==expected_alpha
            row["reference_alpha_range"]=[min(rv[3::4]),max(rv[3::4])]
        if not n.returncode:
            nw,nh,nv=raster(n.stdout);native_raster=(nw,nh,nv);row["native_size"]=[nw,nh];row["native_raster_sha256"]=hashlib.sha256(bytes(nv)).hexdigest()
        if not q.returncode and not n.returncode:
            row["same_geometry"]=(rw,rh)==(nw,nh)
            if row["same_geometry"]:
                row["rgb"]=stats([v for i,v in enumerate(nv) if i%4!=3],[v for i,v in enumerate(rv) if i%4!=3])
                row["alpha"]=stats(nv[3::4],rv[3::4])
        # Forced and codec-native decode are separate observations. Neither
        # a conversion failure nor a RGB policy difference is silently waived.
        reference_planes={}
        for mode in ("planes","raw"):
            p=run(oracle,path,mode);row[mode+"_exit"]=p.returncode
            if p.returncode:
                row[mode+"_error"]=p.stderr[-1500:];continue
            ps,ds=planes(p.stdout);reference_planes[mode]=(ps,ds)
            row[mode+"_geometry"]={str(c):[v[0],v[1],ds[c]] for c,v in ps.items()}
            if 3 in ps:
                a=ps[3][2];row[mode+"_alpha_range"]=[min(a),max(a)]
            if not vi.returncode and primary in coded:
                cp=coded[primary];native_planes=cp["planes"]
                row[mode+"_vs_native_planes"]=plane_stats(native_planes,{c:v for c,v in ps.items() if c!=3},
                    {c:cp["depth"] for c in native_planes},ds)
            if config is not None and native_raster is not None:
                assert set(ps)=={0,1,2} and ps[0][:2]==(nw,nh)
                d,m,r,l,prim,trc=config;assert ds[0]==d
                expect=bgra(ps,d,m,r,l,False,prim,trc)
                if nv!=expect:expect=bgra(ps,d,m,r,l,True,prim,trc)
                row["exact_policy" if mode=="raw" else "forced_exact_policy"]=stats(nv,expect)
        if len(reference_planes)==2:
            a,ad=reference_planes["raw"];b,bd=reference_planes["planes"]
            row["raw_vs_forced"]=plane_stats(a,b,ad,bd)
        if "raw" in reference_planes:
            ps,ds=reference_planes["raw"]
            alpha_differential(row,ps,ds,native_raster,ref_raster)
        row["unchanged"]=path.read_bytes()==raw
    except Exception as e:
        row["error"]=repr(e)
        row["unchanged"]=path.read_bytes()==raw
    rows.append(row);save();print("HEIF full-container:",json.dumps(row),flush=True)

def manifest(folder):
    path=build/folder/"report.json"
    if not path.is_file():
        missing=[str(build/f/"report.json") for f in ("heif-real","heif-real-extended","heif-color-active","heif-direct","heif-grid","heif-alpha") if not (build/f/"report.json").is_file()]
        (out/"report.json").write_text(json.dumps(dict(status="BLOCKED_MISSING_CORPUS",full_qualification="PENDING",missing=missing,completed_cases=len(rows),cases=rows),indent=2))
        print("HEIF full-container BLOCKED_MISSING_CORPUS:",json.dumps(missing),"completed",len(rows),flush=True)
        raise SystemExit(1)
    return json.loads(path.read_text())

for folder in ("heif-real","heif-real-extended"):
    entries=manifest(folder);assert len(entries)==24
    for e in entries:
        assert e["status"]=="PASS"
        check("encoder-original",build/folder/(e["name"]+".heic"),e["sha256"],expected_alpha=e["alpha"])
entries=manifest("heif-color-active");assert len(entries)==24
for e in entries:
    assert e["status"]=="PASS"
    check("known-colour-direct",build/"heif-color-active"/(e["name"]+".heic"),e["sha256"],
          (e["depth"],e["matrix"],e["full_range"],e["location"],e["primaries"],e["transfer"]),0)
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
        forced_ok=sum(r.get("planes_exit")==0 for r in rs),
        raw_ok=sum(r.get("raw_exit")==0 for r in rs),
        forced_exact_policy=sum(r.get("forced_exact_policy",{}).get("different")==0 for r in rs),
        raw_direct_plane_exact=sum(bool(r.get("raw_vs_native_planes")) and all(p.get("different")==0 and p.get("native_depth")==p.get("reference_depth") for p in r["raw_vs_native_planes"].values()) for r in rs),
        exact_policy=sum(r.get("exact_policy",{}).get("different")==0 for r in rs))
# Discovery is a separately named gate: preserve every discrepancy and require
# independent successful full-container decoding in each category. The 24
# known-colour direct images must also match the independent full-container
# samples under the established H.273/siting policy exactly.
baseline=groups["known-colour-direct"]
originals=groups["encoder-original"]
original_gate=len(originals)==48 and all(r.get("native_exit")==0 and r.get("same_geometry") and r.get("reference_alpha_expected") for r in originals)
print("HEIF native original profile/geometry gate:",sum(r.get("native_exit")==0 and r.get("same_geometry",False) and r.get("reference_alpha_expected",False) for r in originals),"/48","PASS" if original_gate else "FAIL",flush=True)
ok=original_gate and all(r.get("unchanged") and r.get("visible_exit")==0 and "error" not in r for r in rows) and all(
    s["reference_ok"]>0 and s["same_geometry"]>0 for s in summary.values()) and all(
    r.get("exact_policy",{}).get("different")==0 and bool(r.get("raw_vs_native_planes")) and all(p.get("different")==0 and p.get("native_depth")==p.get("reference_depth") for p in r["raw_vs_native_planes"].values()) and r.get("reference_alpha_expected") and r.get("same_geometry") for r in baseline)
legacy_status="PASS_DISCOVERY" if ok else "FAIL_DISCOVERY"
# Mandatory exact independent graph evidence replaces the invalid assertion
# that converted libheif RGB444 is original HEVC YCbCr420. Do NOT turn a
# reference disagreement into a native PASS without same-input exact evidence.
errors=[]
try:
    graph=json.loads((build/"heif-independent-graph/report.json").read_text())
    assert graph["status"]=="PASS"
    exact={(r["group"],r["file"]):r for r in graph["cases"]}
    assert len(exact)==len(graph["cases"])==156
    assert sum(r["pixels"] for r in exact.values())==1915652
    assert sum(r["codec_samples"] for r in exact.values())==3459976
    pinned=json.loads((pathlib.Path(__file__).parent/"heif_libheif_r4_baseline.json").read_text())
    assert pinned["run"]==48753678927
    baseline=pinned["cases"];assert len(baseline)==156
    # Keep all R4 input, raw-sample, geometry and alpha pins. Only the
    # differential against libheif's RGB changes with BT.2020 display mapping.
    display=json.loads((pathlib.Path(__file__).parent/"heif_bt2020_display_baseline.json").read_text())
    assert display["run"]==50484335615 and len(display["cases"])==16
    for name,changes in display["cases"].items():
        assert "-m9-" in name and name in baseline
        fields={"rgb","native_raster_sha256"}
        if name.startswith("known-colour-direct/"):fields.add("forced_exact_policy")
        assert set(changes)==fields
        baseline[name].update(changes)
    for r in rows:
        key=(r["group"],r["file"]);b=baseline["/".join(key)];e=exact[key]
        problems=[]
        if not (e["status"]=="PASS" and e["different_bytes"]==0 and e["unchanged"] and r.get("unchanged") and e["sha256"]==r["sha256"]==b["sha256"]):
            problems.append("independent exact graph/input mismatch")
        if not (r.get("native_exit")==0 and r.get("visible_exit")==0 and not r.get("scope_deferred") and "error" not in r and r.get("native_size")==e["actual_size"]==e["expected_size"] and r.get("native_raster_sha256")==e.get("native_raster_sha256")==e.get("expected_raster_sha256")):
            problems.append("native final raster/scope mismatch")
        differences=[k for k,v in b.items() if r.get(k)!=v]
        if differences:problems.append("libheif pinned R4 differential changed: "+", ".join(differences))
        classifications=[]
        if r.get("reference_exit")!=0:
            message=r.get("reference_error","")
            if "Can currently only mirror images with 8 bits per pixel" in message and r["group"]=="oriented-direct":
                classifications.append("LIBHEIF_10BIT_MIRROR_UNSUPPORTED")
            elif "'iref' has double references" in message and r["group"]=="flat-grid":
                classifications.append("LIBHEIF_REPEATED_DIMG_REJECTED")
            elif "Unsupported color conversion" in message and r["group"]=="alpha-graph":
                classifications.append("LIBHEIF_MIXED_DEPTH_CONVERSION_UNSUPPORTED")
            else:problems.append("unknown reference failure")
        else:
            if not (r.get("same_geometry") and r.get("reference_alpha_expected")):problems.append("reference geometry or alpha presence mismatch")
            if r.get("rgb",{}).get("different",0):classifications.append("RGB_DISPLAY_POLICY_DIFFERENTIAL")
            alpha=r.get("alpha",{})
            if alpha.get("different",0):
                if alpha.get("max_abs")==1:classifications.append("ALPHA_DEPTH_QUANTIZATION_DIFFERENTIAL")
                elif r["group"]=="alpha-graph" and any(op[0]=="irot" for op in e["transforms"]):
                    classifications.append("ROTATED_ALPHA_DIFFERENTIAL")
                else:problems.append("unclassified alpha discrepancy")
        message=r.get("raw_error","")
        if "colorspace=1 chroma=3" in message:classifications.append("RAW_REQUEST_RETURNED_RGB444")
        elif "'iref' has double references" in message and r["group"]=="flat-grid":classifications.append("RAW_REPEATED_DIMG_REJECTED")
        elif r.get("raw_exit")!=0:problems.append("unclassified raw failure")
        r["reconciliation"]=dict(status="PASS" if not problems else "FAIL",classifications=classifications,problems=problems,
            independent_graph_sha256=e.get("expected_raster_sha256"))
        if problems:errors.append(dict(file=r["file"],group=r["group"],problems=problems))
        print("HEIF differential reconciliation:",r["group"],r["file"],json.dumps(r["reconciliation"]),flush=True)
except Exception as ex:errors.append(dict(error=repr(ex)))
passed=sum(r.get("reconciliation",{}).get("status")=="PASS" for r in rows)
ok=original_gate and not errors and passed==156
status="PASS_RECONCILIATION" if ok else "FAIL_RECONCILIATION"
(out/"report.json").write_text(json.dumps(dict(status=status,legacy_raw_status=legacy_status,full_qualification="PENDING",
    baseline_run=48753678927,bt2020_display_run=50484335615,exact_independent_cases=passed,errors=errors,summary=summary,cases=rows),indent=2))
print("HEIF full-container reconciliation:",passed,"/156",status,"legacy raw criterion:",legacy_status,flush=True)
if not ok:raise SystemExit(1)
