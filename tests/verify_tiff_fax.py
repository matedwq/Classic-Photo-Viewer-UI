"""Independent libtiff fax encoder/decoder plus analytical packed samples."""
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
    fn=getattr(lib,name);fn.argtypes=[C.c_void_p,C.c_void_p,C.c_uint32,C.c_uint16];fn.restype=C.c_int
for name in ("TIFFWriteEncodedTile","TIFFReadEncodedTile"):
    fn=getattr(lib,name);fn.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_ssize_t];fn.restype=C.c_ssize_t
report={"valid":[],"invalid":[]}
modes=((2,0),(3,0),(3,1),(3,4),(3,5),(4,0))
def pixel(x,y,w):
    # Alternating solid, narrow, shifted, irregular, long makeup runs.
    k=y%9
    if k==0:return 0
    if k==1:return 1
    if k==2:return int(x%2==0)
    if k==3:return int((x//7)%2==0)
    if k==4:return int(((x+1)//7)%2==0)
    if k==5:return int(((x+4)//7)%2==0)
    if k==6:return int(x>=w//2)
    if k==7:return int(x<w//3 or x>=w-3)
    return int((x*73+y*31)%101<37)
def packed(y,x0,n,w):
    b=bytearray((n+7)//8)
    for i in range(n):
        if pixel(x0+i,y,w):b[i//8]|=128>>(i%8)
    return bytes(b)
def fixture(order,big,tiled,photo,fill,code,options,w,h):
    name=f"{order}-b{int(big)}-t{int(tiled)}-p{photo}-f{fill}-c{code}-o{options}-{w}x{h}"
    path=out/(name+".tif")
    t=lib.TIFFOpen(os.fsencode(path),("w"+("8" if big else "")+order).encode());assert t
    tw,th=32,16
    try:
        tags=[(256,w),(257,h),(258,1),(259,code),(262,photo),(266,fill),(277,1),(284,1)]
        tags.extend(((322,tw),(323,th)) if tiled else ((278,5),))
        if code==3:tags.append((292,options))
        if code==4:tags.append((293,options))
        for tag,val in tags:assert lib.TIFFSetField(t,tag,C.c_uint32(val))==1,(name,tag,val)
        if tiled:
            i=0
            for y0 in range(0,h,th):
                for x0 in range(0,w,tw):
                    raw=b"".join(packed(y,x0,tw,w) for y in range(y0,y0+th))
                    buf=C.create_string_buffer(raw)
                    assert lib.TIFFWriteEncodedTile(t,i,buf,len(raw))>0,(name,i)
                    i+=1
        else:
            for y in range(h):
                raw=packed(y,0,w,w);buf=C.create_string_buffer(raw)
                assert lib.TIFFWriteScanline(t,buf,y,0)==1,(name,y)
    finally:lib.TIFFClose(t)
    t=lib.TIFFOpen(os.fsencode(path),b"r");assert t
    try:
        if tiled:
            i=0
            for y0 in range(0,h,th):
                for x0 in range(0,w,tw):
                    raw=b"".join(packed(y,x0,tw,w) for y in range(y0,y0+th))
                    buf=C.create_string_buffer(len(raw))
                    assert lib.TIFFReadEncodedTile(t,i,buf,len(raw))==len(raw) and buf.raw==raw,(name,i)
                    i+=1
        else:
            for y in range(h):
                raw=packed(y,0,w,w);buf=C.create_string_buffer(len(raw))
                assert lib.TIFFReadScanline(t,buf,y,0)==1 and buf.raw==raw,(name,y)
    finally:lib.TIFFClose(t)
    expected=bytearray(struct.pack("<II",w,h))
    for y in range(h):
        for x in range(w):
            v=255*(pixel(x,y,w) if photo==1 else 1-pixel(x,y,w))
            expected+=bytes((v,v,v,255))
    dest=out/"pixels.tmp"
    subprocess.run([str(probe),str(path),str(dest)],check=True,timeout=30)
    assert dest.read_bytes()==expected,name
    dest.unlink()
    report["valid"].append({"file":name,"sha256":hashlib.sha256(expected).hexdigest(),"native_samples":True})
for order in ("l","b"):
    for big in (False,True):
        for tiled in (False,True):
            for photo in (0,1):
                for fill in (1,2):
                    for code,options in modes:fixture(order,big,tiled,photo,fill,code,options,67,21)
for fill in (1,2):
    for code,options in modes:fixture("l",False,False,0,fill,code,options,6003,19)
assert len(report["valid"])==204
print("TIFF fax: 204/204 independent libtiff writer/sample and analytical BGRA exact PASS",flush=True)
data=(out/"l-b0-t0-p0-f1-c3-o1-67x21.tif").read_bytes()
ifd=struct.unpack_from("<I",data,4)[0];n=struct.unpack_from("<H",data,ifd)[0]
entries={struct.unpack_from("<H",data,ifd+2+12*i)[0]:ifd+2+12*i for i in range(n)}
def patch(tag,value):
    b=bytearray(data);p=entries[tag];typ=struct.unpack_from("<H",b,p+2)[0]
    struct.pack_into("<H" if typ==3 else "<I",b,p+8,value)
    return bytes(b)
invalid={"uncompressed-extension":patch(292,3),"unknown-option":patch(292,8),
         "bad-depth":patch(258,8),"bad-photo":patch(262,3),"bad-fill":patch(266,3),
         "bad-samples":patch(277,2)}
for name,raw in invalid.items():
    path=out/(name+".invalid");path.write_bytes(raw);dest=out/"invalid.tmp"
    p=subprocess.run([str(probe),str(path),str(dest)],capture_output=True,timeout=20)
    assert p.returncode==1 and b"invalid or unsupported TIFF" in p.stderr and not dest.exists(),(name,p.stderr)
    report["invalid"].append(name)
print("TIFF fax malformed: 6/6 rejected PASS",flush=True)
(out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
