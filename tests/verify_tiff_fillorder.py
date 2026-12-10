"""Independent libtiff FillOrder2 writer/reader with analytical raster oracle."""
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
report={"lossless":[],"jpeg":[],"invalid":[]}
w,h,tw,th=35,19,16,16
modes=((1,1),(32773,1),(5,1),(8,1),(32946,1),(5,2),(8,2),(32946,2))
cases=((0,1,1),(1,2,1),(1,4,1),(1,8,1),(1,16,1),(2,8,1),(2,16,2),(5,8,2))
def run(order,big,tiled,photo,depth,planar,code,predictor):
    spp=4 if photo==5 else 3 if photo==2 else 1
    planes=spp if planar==2 else 1
    maximum=(1<<depth)-1
    name=f"{order}-b{int(big)}-t{int(tiled)}-p{photo}-d{depth}-s{planar}-c{code}-pr{predictor}"
    path=out/(name+".tif")
    def pixel(x,y):
        return [(x*1297+y*7919+c*2345+17+(x//7)*11)&maximum for c in range(spp)]
    def row(p,y,x0,n):
        vals=[v for x in range(x0,x0+n) for v in (pixel(x,y)[p:p+1] if planar==2 else pixel(x,y))]
        if depth==8:return bytes(vals)
        if depth==16:return struct.pack("="+"H"*len(vals),*vals)
        bits="".join(format(v,f"0{depth}b") for v in vals)
        bits=bits.ljust((len(bits)+7)//8*8,"0")
        return bytes(int(bits[i:i+8],2) for i in range(0,len(bits),8))
    t=lib.TIFFOpen(os.fsencode(path),("w"+("8" if big else "")+order).encode());assert t
    try:
        tags=[(256,w),(257,h),(258,depth),(259,code),(262,photo),(266,2),(277,spp),(284,planar)]
        tags.extend(((322,tw),(323,th)) if tiled else ((278,16 if code==7 else 5),))
        if photo==5:tags.extend(((332,1),(334,4)))
        if code in (5,8,32946):tags.append((317,predictor))
        if code==7:tags.append((65537,93))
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
                    raw=row(p,y,0,w);buf=C.create_string_buffer(raw)
                    assert lib.TIFFWriteScanline(t,buf,y,p)==1,(name,p,y)
    finally:lib.TIFFClose(t)
    decoded=bytearray(w*h)
    t=lib.TIFFOpen(os.fsencode(path),b"r");assert t
    try:
        if tiled:
            i=0
            for p in range(planes):
                for y in range(0,h,th):
                    for x in range(0,w,tw):
                        raw=b"".join(row(p,yy,x,tw) for yy in range(y,y+th))
                        buf=C.create_string_buffer(len(raw))
                        assert lib.TIFFReadEncodedTile(t,i,buf,len(raw))==len(raw),(name,i)
                        if code==7:
                            for yy in range(min(th,h-y)):
                                n=min(tw,w-x)
                                decoded[(y+yy)*w+x:(y+yy)*w+x+n]=buf.raw[yy*tw:yy*tw+n]
                        else:assert buf.raw==raw,(name,i,"sample oracle")
                        i+=1
        else:
            for p in range(planes):
                for y in range(h):
                    raw=row(p,y,0,w);buf=C.create_string_buffer(len(raw))
                    assert lib.TIFFReadScanline(t,buf,y,p)==1,(name,p,y)
                    if code==7:decoded[y*w:(y+1)*w]=buf.raw
                    elif depth<8 and w*depth%8:
                        mask=255<<(8-w*depth%8)&255
                        assert buf.raw[:-1]==raw[:-1] and (buf.raw[-1]&mask)==(raw[-1]&mask),(name,p,y)
                    else:assert buf.raw==raw,(name,p,y)
    finally:lib.TIFFClose(t)
    expected=bytearray(struct.pack("<II",w,h))
    scale=lambda v:(v*255+maximum//2)//maximum
    for y in range(h):
        for x in range(w):
            q=pixel(x,y)
            if code==7:r=g=b=decoded[y*w+x]
            elif photo==5:
                den=maximum*maximum
                r,g,b=(((maximum-v)*(maximum-q[3])*255+den//2)//den for v in q[:3])
            elif photo==2:r,g,b=map(scale,q)
            else:r=g=b=scale(maximum-q[0] if photo==0 else q[0])
            expected+=bytes((b,g,r,255))
    dest=out/"pixels.tmp"
    subprocess.run([str(probe),str(path),str(dest)],check=True,timeout=30)
    actual=dest.read_bytes();dest.unlink()
    if code==7:
        assert len(actual)==len(expected) and actual[:8]==expected[:8],name
        diff=[abs(a-b) for a,b in zip(actual[8:],expected[8:])]
        mx=max(diff);mean=sum(diff)/len(diff)
        assert mx<=5 and mean<=1,(name,mx,mean)
        report["jpeg"].append({"file":name,"max":mx,"mean":mean})
    else:
        assert actual==expected,name
        report["lossless"].append({"file":name,"sha256":hashlib.sha256(expected).hexdigest(),"native_samples":True})
for order in ("l","b"):
    for big in (False,True):
        for tiled in (False,True):
            for code,predictor in modes:
                for photo,depth,planar in cases:
                    if predictor==2 and depth<8:continue
                    run(order,big,tiled,photo,depth,planar,code,predictor)
            run(order,big,tiled,1,8,1,7,1)
assert len(report["lossless"])==440 and len(report["jpeg"])==8
print("TIFF FillOrder2: 440/440 lossless analytical/libtiff sample exact, 8/8 JPEG within max5 mean1 PASS",flush=True)
def bad(code,fill):
    data=bytearray((out/f"l-b0-t0-p1-d8-s1-c{code}-pr1.tif").read_bytes())
    ifd=struct.unpack_from("<I",data,4)[0];n=struct.unpack_from("<H",data,ifd)[0]
    for i in range(n):
        p=ifd+2+12*i
        if struct.unpack_from("<H",data,p)[0]==266:
            struct.pack_into("<H",data,p+8,fill)
            return bytes(data)
    raise AssertionError("missing FillOrder")
for name,data in (("packbits-wrong-fill",bad(32773,1)),("lzw-wrong-fill",bad(5,1)),
                  ("deflate-wrong-fill",bad(8,1)),("fill-reserved",bad(1,3))):
    path=out/(name+".invalid");path.write_bytes(data);dest=out/"invalid.tmp"
    p=subprocess.run([str(probe),str(path),str(dest)],capture_output=True,timeout=20)
    assert p.returncode==1 and b"invalid or unsupported TIFF" in p.stderr and not dest.exists(),(name,p.stderr)
    report["invalid"].append(name)
print("TIFF FillOrder malformed: 4/4 rejected PASS",flush=True)
(out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
