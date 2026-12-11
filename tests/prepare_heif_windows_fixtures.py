"""Export only independently qualified exact same-run source/raster fixtures."""
import hashlib,json,os,struct,subprocess,sys
from pathlib import Path
build=Path(sys.argv[1]).resolve()
out=build/"heif-windows-fixtures";out.mkdir(parents=True,exist_ok=True)
def sha(b):return hashlib.sha256(b).hexdigest()
def report(folder):return json.loads((build/folder/"report.json").read_text())
g=report("heif-independent-graph");p=report("heif-dispatch")
assert g["status"]==p["status"]=="PASS" and len(g["cases"])==156 and len(p["items"])==500
files=[]
for source,name,raster in (("c8-a8-grid-grid.heic","01.heic","01.bgra"),("c10-a10-direct-direct.heic","03.HEIF","03.bgra")):
    e=next(x for x in g["cases"] if x["group"]=="alpha-graph" and x["file"]==source)
    assert e["status"]=="PASS" and e["different_bytes"]==0 and e["alpha"] is not None
    path=build/"heif-alpha"/source;b=path.read_bytes();assert sha(b)==e["sha256"]
    assert any(x["kind"]=="positive" and x["status"]=="PASS" and x["sha256"]==e["sha256"] and x["raster_sha256"]==e["expected_raster_sha256"] for x in p["items"])
    (out/name).write_bytes(b)
    subprocess.run([str(build/"webp_dispatch_probe"),str(path),str(out/raster)],check=True,timeout=120)
    rb=(out/raster).read_bytes();w,h=struct.unpack_from("<II",rb)
    assert [w,h]==e["expected_size"] and len(rb)==8+w*h*4 and sha(rb[8:])==e["expected_raster_sha256"]
    assert any(0<a<255 for a in rb[11::4])
    assert path.read_bytes()==b
    files.extend([dict(name=name,sha256=sha(b)),dict(name=raster,sha256=sha(rb))])
(out/"manifest.json").write_text(json.dumps(dict(revision=os.environ["GITHUB_SHA"],files=files),indent=2))
print("HEIF Windows fixtures: 2/2 independent exact raster hashes PASS")
