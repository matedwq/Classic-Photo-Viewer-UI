"""Final independent qualification, Python stdlib only.
Stored APNG fixtures encoded and decoded with Pillow 12.3.0 on development
host; SHA256 of complete two-cycle BGRA dump is independent of native code.
No external codec at runtime or mandatory package installation on runners.
"""
import base64
import hashlib
import json
import pathlib
import struct
import subprocess
import sys
import time
import zlib

png_probe=pathlib.Path(sys.argv[1]).resolve()
apng_probe=pathlib.Path(sys.argv[2]).resolve()
out=pathlib.Path(sys.argv[3])
out.mkdir(parents=True,exist_ok=True)
sig=b"\x89PNG\r\n\x1a\n"
def chunk(t,d):
    return struct.pack(">I",len(d))+t+d+struct.pack(">I",zlib.crc32(t+d)&0xffffffff)
def ihdr(w,h,depth,color,adam=0):
    return chunk(b"IHDR",struct.pack(">IIBBBBB",w,h,depth,color,0,0,adam))
def sha(b):
    return hashlib.sha256(b).hexdigest()

report=[]
# Independent large images: deterministic rows; compare all output bytes.
# Pattern changes with x and y; 16-bit low bytes are deliberately nonzero.
for name,w,h,depth,color,adam in [
    ("rgb12mp",4033,3025,8,2,0),
    ("rgba16",1921,1081,16,6,0),
    ("adam7-rgba",1025,769,8,6,1),
]:
    channels=3 if color==2 else 4
    maximum=(1<<depth)-1
    def sample(x,y):
        return tuple((x*769+y*1237+k*5101+17)&maximum for k in range(channels))
    # y repeats after 256/65536, x period matches bit depth.
    def rgba(x,y):
        v=sample(x,y)
        q=tuple((s*255+maximum//2)//maximum for s in v)
        return bytes((q[2],q[1],q[0],q[3] if channels==4 else 255))
    # Cache rows for 8-bit inputs; generate 16-bit once per row.
    rows={}
    def row(y,x0,dx):
        key=(y if depth==16 else y%256,x0,dx)
        if key in rows:return rows[key]
        vals=[v for x in range(x0,w,dx) for v in sample(x,y)]
        result=bytes(vals) if depth==8 else struct.pack(">"+"H"*len(vals),*vals)
        if depth==8:rows[key]=result
        return result
    z=zlib.compressobj(6)
    encoded=[]
    passes=((0,0,8,8),(4,0,8,8),(0,4,4,8),(2,0,4,4),(0,2,2,4),(1,0,2,2),(0,1,1,2)) if adam else ((0,0,1,1),)
    for x0,y0,dx,dy in passes:
        if x0>=w:continue
        prev=None
        for j,y in enumerate(range(y0,h,dy)):
            r=row(y,x0,dx)
            # alternate None and Up, reset prior row for each pass
            filtered=bytes((a-b)&255 for a,b in zip(r,prev)) if prev is not None and j%2 else r
            encoded.append(z.compress(bytes((2 if prev is not None and j%2 else 0,))+filtered))
            prev=r
    encoded.append(z.flush())
    data=b"".join(encoded)
    png=sig+ihdr(w,h,depth,color,adam)+b"".join(chunk(b"IDAT",data[i:i+65536]) for i in range(0,len(data),65536))+chunk(b"IEND",b"")
    src=out/(name+".png");dest=out/(name+".bgra")
    src.write_bytes(png)
    start=time.perf_counter()
    subprocess.run([str(png_probe),str(src),str(dest)],check=True)
    elapsed=(time.perf_counter()-start)*1000
    expected_hash=hashlib.sha256(struct.pack("<II",w,h))
    cache={}
    for y in range(h):
        key=y if depth==16 else y%256
        r=cache.get(key)
        if r is None:
            r=b"".join(rgba(x,y) for x in range(w))
            if depth==8:cache[key]=r
        expected_hash.update(r)
    actual=dest.read_bytes()
    assert len(actual)==8+w*h*4 and sha(actual)==expected_hash.hexdigest(),name+" pixels"
    dest.unlink()
    report.append({"case":name,"width":w,"height":h,"bytes":len(png),"probe_ms":elapsed,"bgra_sha256":expected_hash.hexdigest(),"result":"PASS"})
    print(f"Large PNG {name} {w}x{h}: exact SHA256 PASS; process_ms={elapsed:.1f}",flush=True)

# Independently produced Pillow APNGs: 4 frames with SOURCE, mixed disposal,
# partial rectangles, both poster modes; all two-cycle canvas bytes hashed.
fixtures=[
("pillow-default",
"iVBORw0KGgoAAAANSUhEUgAAAAcAAAAFCAYAAACJmvbYAAAACGFjVEwAAAAEAAAAApLDB/wAAAAaZmNUTAAAAAAAAAAHAAAABQAAAAAAAAAAAAEAGQAAU79DiQAAACVJREFUeNpjFNGw+c+AAzAxMDAwbLnxiGHLjUfYJXEBRoLG4gIALwIH04eONeAAAAAaZmNUTAAAAAEAAAADAAAAAgAAAAEAAAABAAcAZAEAFy5AMwAAAB1mZEFUAAAAAnjaYxTRsPm/5c0jBgYGBgYmBiQAAFNKA/17qDrsAAAAGmZjVEwAAAADAAAABAAAAAIAAAABAAAAAQAJAGQCACSb9TMAAAAhZmRBVAAAAAR42mMU0bD5z8DAwLCF4REDAwMDAxMDGgAAUwIDEWwhbSQAAAAaZmNUTAAAAAUAAAADAAAAAgAAAAEAAAABAAMAGQAAp8CNIgAAAB1mZEFUAAAABnjaYzxhI/efgYGBweeNHAMTAxIAAEegA3tzojCEAAAAAElFTkSuQmCC",
"6ea23d90d2a3e51550e216e83cd74504c490f091589030efc3f3d6334ea7e634",
"c2fbc324836ef3f92aa8568dc9d4f4e3f9cfd16d9d146085a38ea375fdba5b11"),
("pillow-poster",
"iVBORw0KGgoAAAANSUhEUgAAAAcAAAAFCAYAAACJmvbYAAAACGFjVEwAAAAEAAAAApLDB/wAAAAuSURBVHjaYxTRsGlgwAGYGBgYGLbceLR/y41H+7FK4gIsDAwMDD4aco44jcUFAGKPCDGKV9iyAAAAGmZjVEwAAAAAAAAABwAAAAUAAAAAAAAAAAABABkAAFO/Q4kAAAAuZmRBVAAAAAF42mMU0bBpYMABmGCMLW8e3d3y5tFdrJLYAAuM4SMip4zTWGwAAGTfCGNTS7XBAAAAGmZjVEwAAAACAAAAAwAAAAIAAAACAAAAAQAHAGQBAPgpHw8AAAAdZmRBVAAAAAN42mMU0bBp2MLw6DcDAwMDEwMSAABHlgONd9u50AAAABpmY1RMAAAABAAAAAQAAAACAAAAAQAAAAEACQBkAgBSIm2dAAAAIWZkQVQAAAAFeNpjPGEjN5OBgYHB543ccwYGBgYmBjQAAGtWA/zNYMTgAAAAGmZjVEwAAAAGAAAAAwAAAAIAAAACAAAAAQADABkAAEjH0h4AAAAdZmRBVAAAAAd42mM8ESC3nYGBgcHnhtxJJgYkAABNDgP8KtakvAAAAABJRU5ErkJggg==",
"d71e16168d285d2f5d42d3e2039caf05ba8cc944e0e7a7734c26933ad7162d42",
"962862da8d8934627f37a54bb223e48bb9f3c33003cf457f2e218e594ab9e26d")]
for name,b64,source_hash,pixel_hash in fixtures:
    data=base64.b64decode(b64,validate=True)
    assert sha(data)==source_hash,"fixture transfer corruption"
    src=out/(name+".apng");dest=out/(name+".bgra")
    src.write_bytes(data)
    subprocess.run([str(apng_probe),str(src),str(dest)],check=True)
    actual=dest.read_bytes()
    assert len(actual)==16+7*5*4*8 and sha(actual)==pixel_hash,name+" canvas mismatch"
    dest.unlink()
    report.append({"case":name,"source_sha256":source_hash,"canvas_sha256":pixel_hash,"frames":8,"result":"PASS"})
    print(f"Independent Pillow 12.3.0 APNG {name}: 8/8 canvas SHA256 exact PASS",flush=True)

# Reject valid-CRC oversized headers before inflation, inflated-size mismatch,
# invalid filter and unsupported critical chunk. No actual huge allocation.
invalid=[
("oversized",sig+ihdr(0x7fffffff,0x7fffffff,8,6)+chunk(b"IDAT",zlib.compress(b"\0"))+chunk(b"IEND",b"")),
("output-budget",sig+ihdr(4097,4097,8,6)+chunk(b"IDAT",zlib.compress(b"\0"))+chunk(b"IEND",b"")),
("filtered-budget",sig+ihdr(4096,4096,16,6)+chunk(b"IDAT",zlib.compress(b"\0"))+chunk(b"IEND",b"")),
("short-inflate",sig+ihdr(2,2,8,6)+chunk(b"IDAT",zlib.compress(b"\0"*17))+chunk(b"IEND",b"")),
("long-inflate",sig+ihdr(2,2,8,6)+chunk(b"IDAT",zlib.compress(b"\0"*19))+chunk(b"IEND",b"")),
("filter",sig+ihdr(1,1,8,6)+chunk(b"IDAT",zlib.compress(b"\5\0\0\0\0"))+chunk(b"IEND",b"")),
("critical",sig+ihdr(1,1,8,6)+chunk(b"ABCD",b"")+chunk(b"IDAT",zlib.compress(b"\0"*5))+chunk(b"IEND",b"")),
]
for name,data in invalid:
    src=out/(name+".invalid");dest=out/(name+".bgra");src.write_bytes(data)
    result=subprocess.run([str(png_probe),str(src),str(dest)],capture_output=True,timeout=10)
    assert result.returncode==1 and not dest.exists(),name+" rejection"
    report.append({"case":name,"result":"REJECT PASS"})
    print(f"PNG final invalid {name}: PASS",flush=True)
(out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
print("Final PNG/APNG oracle: 3/3 large PNG, 2/2 Pillow APNG (16/16 canvases), 7/7 invalid PASS")
