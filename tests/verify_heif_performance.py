"""Independent exact large-picture baseline plus same-run Windows fixture handoff."""
import hashlib,json,os,platform,struct,subprocess
from pathlib import Path
from array import array
import sys
from heif_large_reference import binary_planes, exact_bgra
import verify_hevc_raw_triangulation as raw
import verify_heif_independent_graph as graph
from heif_direct_main10 import encode_main10
build,out=raw.build,raw.out
fixtures=out/"fixtures";fixtures.mkdir(exist_ok=True)
rows=[];manifest=[];ab_summary=None
sizes=((640,480),(1280,720),(1920,1080),(3840,2160),(4000,3000))
expected_count=2*len(sizes)+2
def sha(b):return hashlib.sha256(b).hexdigest()
def save(status):
    (out/"report.json").write_text(json.dumps(dict(status=status,revision=os.environ["GITHUB_SHA"],
        platform=platform.platform(),cpu=next((x.split(":",1)[1].strip() for x in Path("/proc/cpuinfo").read_text().splitlines() if x.startswith("model name")),"unknown"),items=rows,ab_summary=ab_summary),indent=2))
def run(exe,*args):
    return subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=660,check=True).stdout
def compare(path,expected,kind,d):
    b=path.read_bytes();row=dict(file=path.name,kind=kind,depth=d,bytes=len(b),sha256=sha(b),status="FAIL")
    try:
        dest=out/"native.tmp"
        if dest.exists():dest.unlink()
        run(build/"webp_dispatch_probe",path,dest)
        raster=dest.read_bytes();w,h=struct.unpack_from("<II",raster)
        assert len(raster)==8+w*h*4
        assert (w,h)==tuple(expected[:2]) and sha(raster[8:])==expected[2],"exact raster mismatch"
        checksum=14695981039346656037
        for c in raster[8:]:checksum=((checksum^c)*1099511628211)&0xffffffffffffffff
        # Two independent isolated processes, alternating A/B order by fixture.
        names=("heif_benchmark_baseline","heif_benchmark_previous","heif_benchmark") if len(rows)%2==0 else ("heif_benchmark","heif_benchmark_previous","heif_benchmark_baseline")
        results={name:json.loads(run(build/name,path)) for name in names}
        q=results["heif_benchmark"];control=results["heif_benchmark_baseline"];previous=results["heif_benchmark_previous"]
        for measurement,variant in ((q,"candidate"),(control,"g2a_transform"),(previous,"g2b1_sao")):
            assert measurement["warm_repeats"]==(64 if w*h<=65536 else 1)
            assert measurement["variant"]==variant
            assert (measurement["width"],measurement["height"])==(w,h) and measurement["fnv64"]==str(checksum)
            assert len(measurement["decode_ms"])==5 and measurement["median_ms"]>0 and measurement["peak_rss_kib"]>0 and measurement["memory_metric"]=="linux_vm_hwm"
        row["baseline"]=control
        row["previous"]=previous
        row["cumulative_speedup"]=control["median_ms"]/q["median_ms"]
        row["speedup"]=previous["median_ms"]/q["median_ms"]
        row["ab_order"]=names
        if kind=="direct" and w>=3840:
            phase=json.loads(run(build/"heif_phase_probe",path))
            prev_phase=json.loads(run(build/"heif_phase_probe_previous",path))
            assert phase["fnv64"]==str(checksum) and phase["width"]==w and phase["height"]==h
            from math import isfinite
            keys=("parse_ms","visible_ms","color_ms","transform_ms","reconstruction_ms","deblock_ms","sao_ms","crop_ms")
            assert all(isfinite(phase[k]) and phase[k]>=0 for k in keys)
            assert abs(sum(phase[k] for k in keys[4:])-phase["visible_ms"])<=0.01
            assert prev_phase["fnv64"]==str(checksum) and prev_phase["width"]==w and prev_phase["height"]==h
            assert all(isfinite(prev_phase[k]) and prev_phase[k]>=0 for k in keys)
            assert abs(sum(prev_phase[k] for k in keys[4:])-prev_phase["visible_ms"])<=0.01
            row["phase"]=phase;row["previous_phase"]=prev_phase
        assert (q["width"],q["height"])==(w,h) and q["fnv64"]==str(checksum)
        assert len(q["decode_ms"])==5 and q["median_ms"]>0 and q["peak_rss_kib"]>0 and q["memory_metric"]=="linux_vm_hwm"
        assert path.read_bytes()==b
        row.update(q,raster_sha256=sha(raster),status="PASS")
        manifest.append(dict(name=path.name,sha256=sha(b),raster_sha256=sha(raster),width=w,height=h,fnv64=str(checksum)))
    except Exception as e:row["error"]=repr(e)
    rows.append(row);save("IN_PROGRESS");print("HEIF performance:",json.dumps(row),flush=True)
for w,h in sizes:
    for d in (8,10):
        path=fixtures/f"{w}x{h}-d{d}.heic"
        try:
            encode_main10(build/"heif-test-sdk/extracted/usr/bin/x265",path,w,h,32,4,d,True)
            b=path.read_bytes();i,stream=raw.extract(b)
            _,_,props=raw.extract(b,i,raw_parts=True)
            # Compact test-only sample transport: both independent decoders and
            # the native visible reconstruction must agree on every sample.
            source=out/"reference-input.hevc";source.write_bytes(stream)
            env=dict(os.environ);env.pop("CPV_TEST_SKIP_SAO",None)
            ff=subprocess.run([str(raw.reference),str(source),"cropped-binary"],env=env,capture_output=True,timeout=180,check=True)
            fd,f=binary_planes(ff.stdout,w,h)
            del ff
            dd,p=raw.de265(stream,compact=True,max_dimension=4000)
            assert fd==dd==d and raw.diff(f,p) is None,"FFmpeg/libde265 sample mismatch"
            del p
            q=subprocess.run([str(raw.visible),str(path),"--binary"],capture_output=True,timeout=180,check=True)
            nd,n=binary_planes(q.stdout,w,h)
            del q
            assert nd==d and raw.diff(n,f) is None,"native visible sample mismatch"
            del n
            cfg,rd=graph.config(stream,props,[]);assert rd==d
            want=exact_bgra(f,d,*cfg[:3])
            if w<=1920:
                # Preserve the previous independently authored reference on all six old sizes.
                legacy=bytes(raw.bgra(f,d,*cfg[:3]))
                if legacy!=want:legacy=bytes(raw.bgra(f,d,*cfg[:3],True))
                assert legacy==want,"large reference parity"
                del legacy
            dest=out/"native.tmp";run(build/"webp_dispatch_probe",path,dest)
            actual=dest.read_bytes()
            assert actual[:8]==struct.pack("<II",w,h) and actual[8:]==want,"exact BGRA mismatch"
            assert path.read_bytes()==b
            compare(path,[w,h,sha(want)],"direct",d)
            del f,want,actual
        except Exception as e:
            rows.append(dict(file=path.name,kind="direct",depth=d,status="FAIL",error=repr(e)))
            save("IN_PROGRESS");print("HEIF performance:",json.dumps(rows[-1]),flush=True)
g=json.loads((build/"heif-independent-graph/report.json").read_text());assert g["status"]=="PASS"
for name,d in (("c8-a8-grid-grid.heic",8),("c10-a10-direct-direct.heic",10)):
    e=next(x for x in g["cases"] if x["group"]=="alpha-graph" and x["file"]==name)
    assert e["status"]=="PASS" and e["different_bytes"]==0
    b=(build/"heif-alpha"/name).read_bytes();assert sha(b)==e["sha256"]
    p=fixtures/name;p.write_bytes(b)
    compare(p,[*e["expected_size"],e["expected_raster_sha256"]],"alpha",d)
ok=len(rows)==expected_count and len(manifest)==expected_count and all(r["status"]=="PASS" for r in rows)
large=[r for r in rows if r.get("kind")=="direct" and r.get("width",0)>=3840 and r["status"]=="PASS"]
if len(large)==4:
    from math import prod
    speedup=prod(r["speedup"] for r in large)**0.25
    minimum=min(r["speedup"] for r in large)
    ab_summary=dict(geomean_speedup=speedup,min_speedup=minimum,status="PASS" if speedup>=1.02 and minimum>=1/1.10 else "REVIEW",count=len(large),cumulative_geomean_speedup=prod(r["cumulative_speedup"] for r in large)**0.25)
    print("HEIF same-run large A/B:",json.dumps(ab_summary),flush=True)
else:ok=False
save("PASS" if ok else "FAIL")
if ok:(fixtures/"manifest.json").write_text(json.dumps(dict(revision=os.environ["GITHUB_SHA"],files=manifest,expected_count=expected_count),indent=2))
# Keep encoded fixture, encoder log and evidence; remove temporary raw output.
for p in list(fixtures.glob("*.hevc"))+list(fixtures.glob("*.yuv"))+[out/"native.tmp",out/"reference-input.hevc",out/"reference-color.hevc"]:
    if p.exists():p.unlink()
print("HEIF performance baseline:",sum(r["status"]=="PASS" for r in rows),f"/{expected_count}","PASS" if ok else "FAIL",flush=True)
if not ok:raise SystemExit(1)
