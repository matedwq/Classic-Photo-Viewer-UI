"""Independent libtiff writer, native sample oracle and analytical BGRA
orientation/CMYK conversion. ICC conversion intentionally not claimed."""
import ctypes as C
import ctypes.util
import hashlib
import json
import os
import pathlib
import struct
import subprocess
import sys
probe=pathlib.Path(sys.argv[1]).resolve()
out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
lib=C.CDLL(ctypes.util.find_library("tiff") or "libtiff.so.6")
lib.TIFFOpen.argtypes=[C.c_char_p,C.c_char_p];lib.TIFFOpen.restype=C.c_void_p
lib.TIFFClose.argtypes=[C.c_void_p];lib.TIFFClose.restype=None
lib.TIFFSetField.argtypes=[C.c_void_p,C.c_uint32];lib.TIFFSetField.restype=C.c_int
for name in ("TIFFWriteScanline","TIFFReadScanline"):
    f=getattr(lib,name);f.argtypes=[C.c_void_p,C.c_void_p,C.c_uint32,C.c_uint16];f.restype=C.c_int
for name in ("TIFFWriteEncodedTile","TIFFReadEncodedTile"):
    f=getattr(lib,name);f.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_ssize_t];f.restype=C.c_ssize_t
lib.TIFFReadRGBAImageOriented.argtypes=[C.c_void_p,C.c_uint32,C.c_uint32,C.POINTER(C.c_uint32),C.c_int,C.c_int]
lib.TIFFReadRGBAImageOriented.restype=C.c_int
report={"rgb_orientation":[],"cmyk":[],"jpeg_orientation":[],"invalid":[]}
w,h=35,19
modes=((1,1),(32773,1),(5,1),(8,1),(32946,1),(5,2),(8,2),(32946,2))
def orient(rows,o):
    # Independent reference: transpose and reverse complete rows/columns.
    if o>=5:rows=[list(row) for row in zip(*rows)]
    if o in (2,3,6,7):rows=[row[::-1] for row in rows]
    if o in (3,4,7,8):rows=rows[::-1]
    return struct.pack("<II",len(rows[0]),len(rows))+b"".join(v for row in rows for v in row)
def verify(path,expected):
    dest=out/"pixels.tmp"
    subprocess.run([str(probe),str(path),str(dest)],check=True,timeout=30)
    actual=dest.read_bytes();dest.unlink()
    assert actual==expected,path
    return hashlib.sha256(expected).hexdigest()
def fixture(order,big,tiled,photo,depth,planar,compression,predictor,o):
    spp=4 if photo==5 else 3
    maximum=(1<<depth)-1
    name=f"p{photo}-{order}-big{int(big)}-tile{int(tiled)}-d{depth}-s{planar}-c{compression}-pr{predictor}-o{o}"
    path=out/(name+".tif")
    def pixel(x,y):
        return [((x*1297+y*7919+c*2345+17) if depth==16 else (x*19+y*31+c*79))&maximum for c in range(spp)]
    def bgra(x,y):
        v=pixel(x,y)
        if photo==5:
            den=maximum*maximum
            rgb=[((maximum-c)*(maximum-v[3])*255+den//2)//den for c in v[:3]]
        else:rgb=v
        return bytes((*rgb[::-1],255))
    expected=orient([[bgra(x,y) for x in range(w)] for y in range(h)],o)
    def row(p,y,x0,n):
        vals=[v for x in range(x0,x0+n) for v in (pixel(x,y)[p:p+1] if planar==2 else pixel(x,y))]
        return bytes(vals) if depth==8 else struct.pack("="+"H"*len(vals),*vals)
    planes=spp if planar==2 else 1
    t=lib.TIFFOpen(os.fsencode(path),("w"+("8" if big else "")+order).encode());assert t
    try:
        tags=[(256,w),(257,h),(258,depth),(259,compression),(262,photo),(274,o),(277,spp),(284,planar)]
        tags.extend(((322,16),(323,16)) if tiled else ((278,5),))
        if photo==5:tags.extend(((332,1),(334,4)))
        if compression in (5,8,32946):tags.append((317,predictor))
        for tag,v in tags:assert lib.TIFFSetField(t,tag,C.c_uint32(v))==1,(name,tag,v)
        if tiled:
            i=0
            for p in range(planes):
                for y0 in range(0,h,16):
                    for x0 in range(0,w,16):
                        raw=b"".join(row(p,y,x0,16) for y in range(y0,y0+16))
                        buf=C.create_string_buffer(raw)
                        assert lib.TIFFWriteEncodedTile(t,i,buf,len(raw))>0,(name,i)
                        i+=1
        else:
            for p in range(planes):
                for y in range(h):
                    buf=C.create_string_buffer(row(p,y,0,w))
                    assert lib.TIFFWriteScanline(t,buf,y,p)==1,(name,p,y)
    finally:lib.TIFFClose(t)
    # Verify full original sample precision, independently of BGRA formula.
    t=lib.TIFFOpen(os.fsencode(path),b"r");assert t
    try:
        if tiled:
            i=0
            for p in range(planes):
                for y0 in range(0,h,16):
                    for x0 in range(0,w,16):
                        raw=b"".join(row(p,y,x0,16) for y in range(y0,y0+16))
                        buf=C.create_string_buffer(len(raw))
                        assert lib.TIFFReadEncodedTile(t,i,buf,len(raw))==len(raw) and buf.raw==raw,(name,i)
                        i+=1
        else:
            for p in range(planes):
                for y in range(h):
                    raw=row(p,y,0,w);buf=C.create_string_buffer(len(raw))
                    assert lib.TIFFReadScanline(t,buf,y,p)==1 and buf.raw==raw,(name,p,y)
        if photo==5 and depth==8 and o==1:
            rgba=(C.c_uint32*(w*h))()
            assert lib.TIFFReadRGBAImageOriented(t,w,h,rgba,1,1)==1,name
            oracle=bytes(v for q in rgba for v in ((q>>16)&255,(q>>8)&255,q&255,(q>>24)&255))
            assert max(abs(a-b) for a,b in zip(oracle,expected[8:]))<=2,name
    finally:lib.TIFFClose(t)
    digest=verify(path,expected)
    return {"file":name,"sha256":digest,"native_sample_oracle":True}
for order in ("l","b"):
    for big in (False,True):
        for tiled in (False,True):
            for o in range(1,9):
                report["rgb_orientation"].append(fixture(order,big,tiled,2,8,1,8,2,o))
            for depth in (8,16):
                for planar in (1,2):
                    for index,(compression,predictor) in enumerate(modes):
                        # Exercise each orientation once per endian/layout/depth/planar group.
                        report["cmyk"].append(fixture(order,big,tiled,5,depth,planar,compression,predictor,index+1))
assert len(report["rgb_orientation"])==64
assert len(report["cmyk"])==256
# JPEG orientation: encode the same pixels with libtiff independently,
# compare non-1 orientations to the exact decoded orientation-1 raster.
for big in (False,True):
    for tiled in (False,True):
        original=None
        for o in range(1,9):
            name=f"jpeg-big{int(big)}-tile{int(tiled)}-o{o}"
            path=out/(name+".tif")
            t=lib.TIFFOpen(os.fsencode(path),b"w8l" if big else b"wl");assert t
            try:
                tags=[(256,w),(257,h),(258,8),(259,7),(262,2),(274,o),(277,3),(284,1),(65537,90)]
                tags.extend(((322,16),(323,16)) if tiled else ((278,16),))
                for tag,v in tags:assert lib.TIFFSetField(t,tag,C.c_uint32(v))==1
                def row(y,x0,n):return bytes((x*13+y*7+c*67)%256 for x in range(x0,x0+n) for c in range(3))
                if tiled:
                    i=0
                    for y in range(0,h,16):
                        for x in range(0,w,16):
                            raw=b"".join(row(yy,x,16) for yy in range(y,y+16))
                            buf=C.create_string_buffer(raw)
                            assert lib.TIFFWriteEncodedTile(t,i,buf,len(raw))>0
                            i+=1
                else:
                    for y in range(h):
                        buf=C.create_string_buffer(row(y,0,w))
                        assert lib.TIFFWriteScanline(t,buf,y,0)==1
            finally:lib.TIFFClose(t)
            dest=out/"pixels.tmp"
            subprocess.run([str(probe),str(path),str(dest)],check=True,timeout=30)
            actual=dest.read_bytes();dest.unlink()
            if o==1:
                original=[[actual[8+4*(y*w+x):12+4*(y*w+x)] for x in range(w)] for y in range(h)]
                assert actual[:8]==struct.pack("<II",w,h)
            assert actual==orient(original,o),name
            report["jpeg_orientation"].append({"file":name,"sha256":hashlib.sha256(actual).hexdigest()})
assert len(report["jpeg_orientation"])==32
# Corrupt known classic CMYK fixture. Existing malformed corpus remains intact.
path=out/"p5-l-big0-tile0-d8-s1-c1-pr1-o1.tif"
data=path.read_bytes()
ifd=struct.unpack_from("<I",data,4)[0]
n=struct.unpack_from("<H",data,ifd)[0]
entries={struct.unpack_from("<H",data,ifd+2+12*i)[0]:ifd+2+12*i for i in range(n)}
def patch(tag,v):
    b=bytearray(data);p=entries[tag]
    typ=struct.unpack_from("<H",b,p+2)[0]
    struct.pack_into("<H" if typ==3 else "<I",b,p+8,v)
    return bytes(b)
invalid={"orientation-zero":patch(274,0),"orientation-nine":patch(274,9),
         "inkset-other":patch(332,2),"ink-count-three":patch(334,3),
         "sample-count-three":patch(277,3),"jpeg-cmyk-deferred":patch(259,7)}
for name,data in invalid.items():
    path=out/(name+".invalid");path.write_bytes(data);dest=out/"invalid.tmp"
    p=subprocess.run([str(probe),str(path),str(dest)],capture_output=True,timeout=20)
    assert p.returncode==1 and b"invalid or unsupported TIFF" in p.stderr and not dest.exists(),(name,p.stderr)
    report["invalid"].append(name)
print("TIFF orientation: 64/64 RGB exact, 32/32 JPEG orientation exact; CMYK: 256/256 analytical and native libtiff samples exact; 6/6 malformed rejected PASS",flush=True)
(out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
