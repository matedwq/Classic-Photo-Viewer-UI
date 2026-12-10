"""Independent libtiff JPEG planar and CMYK writer + decoded sample oracle.
No production dependency. RGB and CMYK sample planes have distinct patterns;
CMYK oracle uses decoded ink samples rather than original pre-lossy pixels.
"""
import ctypes as C
import ctypes.util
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
report={"valid":[],"invalid":[]}
w,h=35,37
tw,th=16,16
fixture=None
for order in ("l","b"):
    for big in (False,True):
        for tiled in (False,True):
            for photo,planar in ((2,2),(5,1),(5,2)):
                for tablemode in range(4):
                    spp=4 if photo==5 else 3
                    planes=spp if planar==2 else 1
                    channels=1 if planar==2 else spp
                    name=f"{order}-b{int(big)}-t{int(tiled)}-p{photo}-s{planar}-j{tablemode}"
                    path=out/(name+".tif")
                    def row(p,y,x0,n):
                        return bytes((x*13+y*7+c*51+(x//8)*17)%256 for x in range(x0,x0+n)
                                     for c in ((p,) if planar==2 else range(spp)))
                    t=lib.TIFFOpen(os.fsencode(path),("w"+("8" if big else "")+order).encode());assert t
                    try:
                        tags=[(256,w),(257,h),(258,8),(259,7),(262,photo),(277,spp),(284,planar),(65537,93),(65539,tablemode)]
                        tags.extend(((322,tw),(323,th)) if tiled else ((278,16),))
                        if photo==5:tags.extend(((332,1),(334,4)))
                        for tag,v in tags:assert lib.TIFFSetField(t,tag,C.c_uint32(v))==1,(name,tag,v)
                        if tiled:
                            i=0
                            for p in range(planes):
                                for y in range(0,h,th):
                                    for x in range(0,w,tw):
                                        raw=b"".join(row(p,yy,x,tw) for yy in range(y,y+th))
                                        buf=C.create_string_buffer(raw)
                                        assert lib.TIFFWriteEncodedTile(t,i,buf,len(raw))>0,(name,i)
                                        i+=1
                        else:
                            for p in range(planes):
                                for y in range(h):
                                    buf=C.create_string_buffer(row(p,y,0,w))
                                    assert lib.TIFFWriteScanline(t,buf,y,p)==1,(name,p,y)
                    finally:lib.TIFFClose(t)
                    samples=bytearray(w*h*spp)
                    def store(raw,p,x0,y0,bw,bh):
                        for y in range(min(bh,h-y0)):
                            for x in range(min(bw,w-x0)):
                                pos=((y0+y)*w+x0+x)*spp
                                src=(y*bw+x)*channels
                                if planar==2:samples[pos+p]=raw[src]
                                else:samples[pos:pos+spp]=raw[src:src+spp]
                    t=lib.TIFFOpen(os.fsencode(path),b"r");assert t
                    try:
                        if tiled:
                            i=0
                            for p in range(planes):
                                for y in range(0,h,th):
                                    for x in range(0,w,tw):
                                        size=tw*th*channels
                                        buf=C.create_string_buffer(size)
                                        assert lib.TIFFReadEncodedTile(t,i,buf,size)==size,(name,i)
                                        store(buf.raw,p,x,y,tw,th);i+=1
                        else:
                            for p in range(planes):
                                for y in range(h):
                                    buf=C.create_string_buffer(w*channels)
                                    assert lib.TIFFReadScanline(t,buf,y,p)==1,(name,p,y)
                                    store(buf.raw,p,0,y,w,1)
                    finally:lib.TIFFClose(t)
                    expected=bytearray()
                    for pos in range(0,len(samples),spp):
                        v=samples[pos:pos+spp]
                        if photo==5:v=[((255-c)*(255-v[3])+127)//255 for c in v[:3]]
                        expected+=bytes((v[2],v[1],v[0],255))
                    dest=out/"pixels.tmp"
                    subprocess.run([str(probe),str(path),str(dest)],check=True,timeout=30)
                    actual=dest.read_bytes();dest.unlink()
                    assert actual[:8]==struct.pack("<II",w,h) and len(actual)==8+len(expected),name
                    diff=[abs(a-b) for a,b in zip(actual[8:],expected)]
                    mx=max(diff);mean=sum(diff)/len(diff)
                    assert mx<=5 and mean<=1,(name,mx,mean)
                    assert all(a==255 for a in actual[11::4]),name
                    report["valid"].append({"file":name,"max":mx,"mean":mean})
                    if order=="l" and not big and not tiled and photo==5 and planar==2 and tablemode==3:fixture=path.read_bytes()
assert len(report["valid"])==96
print(f"TIFF JPEG separated: 96/96 within max5 mean1, observed max={max(v['max'] for v in report['valid'])}, worst mean={max(v['mean'] for v in report['valid']):.4f} PASS",flush=True)
assert fixture
ifd=struct.unpack_from("<I",fixture,4)[0];n=struct.unpack_from("<H",fixture,ifd)[0]
entries={struct.unpack_from("<H",fixture,ifd+2+12*i)[0]:ifd+2+12*i for i in range(n)}
def patch(p,fmt,v):
    b=bytearray(fixture);struct.pack_into("<"+fmt,b,p,v);return bytes(b)
def scalar(tag,v):
    p=entries[tag];typ=struct.unpack_from("<H",fixture,p+2)[0]
    return patch(p+8,"H" if typ==3 else "I",v)
array=struct.unpack_from("<I",fixture,entries[273]+8)[0]
typ=struct.unpack_from("<H",fixture,entries[273]+2)[0]
fmt="H" if typ==3 else "I"
stride=struct.calcsize(fmt)
offset=struct.unpack_from("<"+fmt,fixture,array+3*stride)[0]
invalid={
    "wrong-planar":scalar(284,1),
    "wrong-samples":scalar(277,3),
    "wrong-inkset":scalar(332,2),
    "wrong-ink-count":scalar(334,3),
    "wrong-plane-count":patch(entries[273]+4,"I",3),
    "invalid-second-plane":patch(offset,"B",0),
}
for name,b in invalid.items():
    path=out/(name+".invalid");path.write_bytes(b);dest=out/"invalid.tmp"
    p=subprocess.run([str(probe),str(path),str(dest)],capture_output=True,timeout=20)
    assert p.returncode==1 and b"invalid or unsupported TIFF" in p.stderr and not dest.exists(),(name,p.stderr)
    report["invalid"].append(name)
print("TIFF JPEG separated malformed: 6/6 rejected PASS",flush=True)
(out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
