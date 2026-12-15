"""Production HEIF dispatch joined to independent same-run exact evidence.
Test-only output paths. Source files and metadata are never changed.
"""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys

probe,direct,build,out=map(lambda p:Path(p).resolve(),sys.argv[1:])
out.mkdir(parents=True,exist_ok=True)
rows=[]
def digest(b):return hashlib.sha256(b).hexdigest()
def manifest(folder):
    return json.loads((build/folder/"report.json").read_text())
def run(exe,*args):
    return subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=120)
def save(status):
    (out/"report.json").write_text(json.dumps(dict(status=status,counts={k:sum(r["kind"]==k and r["status"]=="PASS" for r in rows) for k in ("positive","negative","routing")},items=rows),indent=2))
def test(path,kind,expected=None,source_hash=None,expected_error=None):
    b=path.read_bytes();row=dict(file=str(path),kind=kind,sha256=digest(b),status="FAIL")
    dest=out/"native.tmp"
    if dest.exists():dest.unlink()
    try:
        if source_hash is not None:assert row["sha256"]==source_hash
        q=run(probe,path,dest)
        row["exit"]=q.returncode
        if expected is None:
            assert q.returncode==1 and not dest.exists() and q.stderr.strip()
            if expected_error:assert expected_error in q.stderr,q.stderr
            row["rejection"]=q.stderr.strip()
        else:
            assert q.returncode==0,q.stderr
            v=dest.read_bytes();assert len(v)>=8
            w,h=struct.unpack_from("<II",v)
            assert len(v)==8+w*h*4
            assert (w,h)==tuple(expected[:2])
            assert digest(v[8:])==expected[2],"production raster hash mismatch"
            row.update(size=[w,h],raster_sha256=digest(v[8:]))
        assert path.read_bytes()==b
        row["status"]="PASS"
    except Exception as e:row["error"]=repr(e)
    rows.append(row);save("IN_PROGRESS");print("HEIF dispatch:",json.dumps(row),flush=True)
g=manifest("heif-independent-graph");assert g["status"]=="PASS" and len(g["cases"])==156
folder={"known-colour-direct":"heif-color-active","oriented-direct":"heif-direct","flat-grid":"heif-grid","alpha-graph":"heif-alpha"}
for e in g["cases"]:
    assert e["status"]=="PASS" and e["different_bytes"]==0 and e["expected_raster_sha256"]==e["native_raster_sha256"]
    if e["group"]=="encoder-original":
        candidates=[build/f/e["file"] for f in ("heif-real","heif-real-extended")]
        matches=[p for p in candidates if p.is_file() and digest(p.read_bytes())==e["sha256"]]
        assert len(matches)==1
        path=matches[0]
    else:path=build/folder[e["group"]]/e["file"]
    test(path,"positive",[*e["expected_size"],e["expected_raster_sha256"]],e["sha256"])
g=manifest("heif-external-orientation");assert g["status"]=="PASS" and len(g["cases"])==32
for e in g["cases"]:
    assert e["status"]=="PASS" and e["native_difference"] is None and e["graph_difference"] is None
    w,h=map(int,e["file"].split("-")[0].split("x"))
    if e["orientation"]>=5:w,h=h,w
    test(build/"heif-external-orientation"/e["file"],"positive",[w,h,e["raster_sha256"]],e["sha256"])
g=manifest("hevc-active-dst-qp");assert g["status"]=="PASS" and len(g["items"])==12
for e in g["items"]:
    assert e["status"]=="PASS" and e["stage"]=="complete"
    path=build/"hevc-active-dst-qp"/e["file"]
    q=run(direct,path);assert q.returncode==0,q.stderr
    w,h,*v=map(int,q.stdout.split());assert w*h==e["pixels"] and len(v)==w*h*4
    test(path,"positive",[w,h,digest(bytes(v))],e["sha256"])
for folder,n in (("heif-direct",192),("heif-grid",52),("heif-alpha",44)):
    entries=[e for e in manifest(folder)["items"] if e["expected_exit"]!=0]
    assert len(entries)==n and all(e["status"]=="PASS" for e in entries)
    for e in entries:test(build/folder/e["file"],"negative",source_hash=e.get("sha256"))
# Mutate only test-owned copies of a previously qualified direct file.
e=next(e for e in manifest("heif-independent-graph")["cases"] if e["group"]=="known-colour-direct")
b=(build/"heif-color-active"/e["file"]).read_bytes()
assert b[4:8]==b"ftyp" and int.from_bytes(b[:4],"big")>=16
size=int.from_bytes(b[:4],"big")
expected=[*e["expected_size"],e["expected_raster_sha256"]]
for name in ("aliased.bin","aliased.HEIF","aliased.jpg"):
    p=out/name;p.write_bytes(b);test(p,"routing",expected,digest(b))
def brands(major,compat):
    # Same ftyp length as original: do not invalidate absolute iloc extents.
    assert size>=16 and (size-16)%4==0
    v=bytearray(b);v[8:12]=major
    for i in range(16,size,4):v[i:i+4]=compat
    return bytes(v)
for name,major,compat in (("avif",b"avif",b"mif1"),("mixed-avif",b"heic",b"avif"),("sequence",b"hevc",b"mif1"),("mixed-sequence",b"heic",b"msf1"),("mp4",b"isom",b"isom")):
    # Some ftyp boxes have no compatible slots; use major to test rejection.
    if size==16 and name.startswith("mixed-"):major=compat
    p=out/(name+".heic");p.write_bytes(brands(major,compat))
    # AVIF brands now reach the native AVIF graph gate. The original HEVC
    # item remains unsupported there; sequence and foreign brands retain
    # their existing outer-dispatch rejection.
    error="AVIF derived item type deferred" if name in ("avif","mixed-avif") else "Unsupported HEIF/BMFF codec or sequence"
    test(p,"routing",expected_error=error)
p=out/"generic.heif";p.write_bytes(brands(b"mif1",b"mif1"));test(p,"routing",expected)
for name,v in (("truncated",b[:8]),("bad-size",b"\x00\x00\x00\x07"+b[4:]),("short-ftyp",b"\x00\x00\x00\x0c"+b[4:])):
    p=out/(name+".heic");p.write_bytes(v);test(p,"routing")
counts={k:sum(r["kind"]==k and r["status"]=="PASS" for r in rows) for k in ("positive","negative","routing")}
ok=counts=={"positive":200,"negative":288,"routing":12} and len(rows)==500
save("PASS" if ok else "FAIL")
if (out/"native.tmp").exists():(out/"native.tmp").unlink()
print("HEIF production dispatch:",counts,"PASS" if ok else "FAIL",flush=True)
if not ok:raise SystemExit(1)
