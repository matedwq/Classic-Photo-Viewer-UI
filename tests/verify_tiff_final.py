"""Final production-dispatch parity over every qualified TIFF file.
Earlier mandatory generators establish independent analytical/libtiff
references. This gate verifies that the actual image dispatcher yields
the same pixels and that every malformed corpus file remains rejected.
No user paths, no source writes.
"""
import hashlib
import json
import pathlib
import subprocess
import sys
probe=pathlib.Path(sys.argv[1]).resolve()
build=pathlib.Path(sys.argv[2]).resolve()
out=pathlib.Path(sys.argv[3]).resolve()
out.mkdir(parents=True,exist_ok=True)
folders=[
    "tiff-baseline","tiff-color","tiff-alpha-planar",
    "tiff-packbits-color","tiff-packbits-alpha","tiff-packbits-libtiff",
    "tiff-lzw-color","tiff-lzw-alpha","tiff-lzw-libtiff",
    *[f"tiff-zip-{mode}-{kind}" for mode in ("deflate","adobe-deflate","deflate-predictor","adobe-deflate-predictor","lzw-predictor") for kind in ("alpha",)],
    *[f"tiff-zip-{mode}-color" for mode in ("deflate","adobe-deflate")],
    *[f"tiff-zip-libtiff-{c}-{p}" for c in (8,32946) for p in (1,2)],
    "tiff-zip-libtiff-5-2",
    "tiff-zip-invalid","tiff-tiles","tiff-bigtiff","tiff-jpeg","tiff-orientation-cmyk",
    "tiff-fax","tiff-jpeg-separated","tiff-fillorder"
]
report={"valid":0,"invalid":0,"groups":[]}
direct=out/"direct.tmp";dispatch=out/"dispatch.tmp"
for name in folders:
    d=build/name
    assert (d/"report.json").is_file(),name
    # Reports are mandatory and the directories are freshly generated on CI.
    good=sorted(d.glob("*.tif"))
    bad=sorted(d.glob("*.invalid"))
    digest=hashlib.sha256()
    for p in good:
        before=hashlib.sha256(p.read_bytes()).digest()
        subprocess.run([str(probe),str(p),str(direct)],check=True,timeout=30)
        subprocess.run([str(probe),str(p),str(dispatch),"--dispatch"],check=True,timeout=30)
        a=direct.read_bytes();b=dispatch.read_bytes()
        assert a==b and len(a)>=12,(name,p.name)
        assert hashlib.sha256(p.read_bytes()).digest()==before,p
        digest.update(hashlib.sha256(b).digest())
        direct.unlink();dispatch.unlink()
    for p in bad:
        before=hashlib.sha256(p.read_bytes()).digest()
        proc=subprocess.run([str(probe),str(p),str(dispatch),"--dispatch"],capture_output=True,timeout=30)
        assert proc.returncode==1 and not dispatch.exists(),(name,p.name,proc.returncode,proc.stderr)
        assert hashlib.sha256(p.read_bytes()).digest()==before,p
    report["valid"]+=len(good);report["invalid"]+=len(bad)
    report["groups"].append({"name":name,"valid":len(good),"invalid":len(bad),"raster_digest":digest.hexdigest()})
    print(f"Final TIFF dispatch {name}: {len(good)} exact, {len(bad)} rejected",flush=True)
(out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
assert report["valid"]==3412,report
assert report["invalid"]==237,report
print(f"Final TIFF dispatch: {report['valid']}/3412 exact, {report['invalid']} malformed rejected, source hashes unchanged PASS",flush=True)
