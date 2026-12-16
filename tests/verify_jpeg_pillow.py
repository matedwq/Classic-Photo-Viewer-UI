"""Test-only independent JPEG encoder/decoder. No production dependencies."""
import argparse
import hashlib
import json
import pathlib
import random
import struct
import subprocess
import sys

try:
    from PIL import Image, features, __version__
except ImportError:
    print("Independent Pillow JPEG oracle: SKIP (Pillow not installed; mandatory Windows WIC gate remains)")
    sys.exit(0)

parser = argparse.ArgumentParser()
parser.add_argument("probe", type=pathlib.Path)
parser.add_argument("out", type=pathlib.Path)
args = parser.parse_args()
args.out.mkdir(parents=True, exist_ok=True)
probe = args.probe.resolve()
rng = random.Random(20261209)
results = []
# Different dimensions, quality, optimized Huffman, and content.
for mode, sub, size, quality, pattern in [
    ("L", 0, (1, 1), 90, "smooth"),
    ("L", 0, (37, 25), 35, "noise"),
    ("L", 0, (81, 67), 95, "noise"),
    ("RGB", 0, (31, 29), 95, "noise"),
    ("RGB", 0, (64, 48), 40, "noise"),
    ("RGB", 0, (129, 97), 85, "smooth"),
    ("RGB", 1, (33, 19), 90, "smooth"),
    ("RGB", 1, (65, 49), 50, "noise"),
    ("RGB", 2, (31, 33), 95, "smooth"),
    ("RGB", 2, (97, 73), 75, "noise"),
    ("RGB", 2, (1, 19), 85, "smooth"),
    ("RGB", 2, (19, 1), 85, "smooth"),
    # Widths on both sides of the short 4:2:0 chroma-row boundary.
    ("RGB", 2, (2, 17), 86, "noise"),
    ("RGB", 2, (3, 32), 90, "noise"),
    ("RGB", 2, (4, 33), 80, "noise"),
    ("RGB", 2, (5, 31), 85, "noise"),
]:
    w,h = size
    src = Image.new(mode,size)
    data=[]
    for y in range(h):
        for x in range(w):
            if mode=="L":
                v=rng.randrange(256) if pattern=="noise" else 73
            elif pattern=="noise":
                v=tuple(rng.randrange(256) for _ in range(3))
            else:
                v=(40+120*x//max(1,w-1),50+140*y//max(1,h-1),180-60*x//max(1,w-1))
            data.append(v)
    src.putdata(data)
    name=f"{len(results):02d}-{mode}-s{sub}-{w}x{h}-q{quality}"
    jpg=args.out/(name+".jpg")
    raw=args.out/(name+".bgra")
    src.save(jpg,format="JPEG",quality=quality,subsampling=sub,optimize=bool(len(results)%2),progressive=False)
    digest=hashlib.sha256(jpg.read_bytes()).hexdigest()
    subprocess.run([str(probe),str(jpg),str(raw)],check=True)
    payload=raw.read_bytes()
    assert len(payload)==8+w*h*4 and struct.unpack("<II",payload[:8])==(w,h)
    actual=payload[8:]
    with Image.open(jpg) as oracle:
        expected=oracle.convert("RGBA").tobytes("raw","BGRA")
    assert len(actual)==len(expected)
    assert all(actual[i]==255 for i in range(3,len(actual),4))
    errors=[abs(a-b) for i,(a,b) in enumerate(zip(actual,expected)) if i%4!=3]
    maximum=max(errors);mean=sum(errors)/len(errors)
    # JPEG IDCT rounding and centered chroma tie-breaking may differ by a few
    # levels from libjpeg. Gates fixed before CI; no auto-adjustment.
    max_limit=3 if mode=="L" or sub==0 else 6
    mean_limit=0.8 if mode=="L" or sub==0 else 1.4
    ok=maximum<=max_limit and mean<=mean_limit
    assert hashlib.sha256(jpg.read_bytes()).hexdigest()==digest
    item=dict(name=name,width=w,height=h,sha256=digest,max_error=maximum,mean_error=mean,max_limit=max_limit,mean_limit=mean_limit,passed=ok)
    results.append(item)
    print(f"Pillow JPEG {name}: max={maximum} mean={mean:.5f} {'PASS' if ok else 'FAIL'}",flush=True)
    raw.unlink()
report={"pillow":__version__,"libjpeg":features.version_codec("jpg"),"cases":results}
(args.out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
passed=sum(r["passed"] for r in results)
print(f"Independent Pillow JPEG oracle: {passed}/{len(results)} PASS")
sys.exit(0 if passed==len(results) else 1)
