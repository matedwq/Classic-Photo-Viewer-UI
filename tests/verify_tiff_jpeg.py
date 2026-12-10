"""Independent libtiff/libjpeg writer and RGBA oracle, JPEG Compression 7.
Constant chroma per block avoids conflating IDCT parity with different
chroma interpolation kernels. The source still varies across blocks/rows.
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
lib.TIFFWriteScanline.argtypes=[C.c_void_p,C.c_void_p,C.c_uint32,C.c_uint16];lib.TIFFWriteScanline.restype=C.c_int
lib.TIFFWriteEncodedTile.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_ssize_t];lib.TIFFWriteEncodedTile.restype=C.c_ssize_t
lib.TIFFReadRGBAImageOriented.argtypes=[C.c_void_p,C.c_uint32,C.c_uint32,C.POINTER(C.c_uint32),C.c_int,C.c_int]
lib.TIFFReadRGBAImageOriented.restype=C.c_int
w,h=35,37
report={"valid":[],"invalid":[]}
fixture=None
for endian in ("l","b"):
    for big in (False,True):
        for tiled in (False,True):
            for photo,hs,vs in ((1,1,1),(2,1,1),(6,1,1),(6,2,1),(6,2,2)):
                for tablesmode in range(4):
                    name=f"{endian}-big{int(big)}-tile{int(tiled)}-photo{photo}-{hs}{vs}-tables{tablesmode}"
                    path=out/(name+".tif")
                    t=lib.TIFFOpen(os.fsencode(path),("w"+("8" if big else "")+endian).encode());assert t
                    spp=1 if photo==1 else 3
                    def row(y,x0,n):
                        # Each tile/strip has distinct colors, smooth luma.
                        return bytes(v for x in range(x0,x0+n) for v in ([75+(x//16)*18+(y//16)*13+(x+y)%7] if spp==1 else
                            [45+(x//16)*18+(y//16)*13+(x+y)%7,95+(x//16)*18+(y//16)*13+(x+y)%7,145+(x//16)*18+(y//16)*13+(x+y)%7]))
                    try:
                        tags=[(256,w),(257,h),(258,8),(259,7),(262,photo),(277,spp),(284,1),(65537,93),(65539,tablesmode)]
                        tags.extend(((322,16),(323,16)) if tiled else ((278,16),))
                        if photo==6:
                            tags.append((65538,1))
                        for tag,v in tags:assert lib.TIFFSetField(t,tag,C.c_uint32(v))==1,(name,tag,v)
                        if photo==6:assert lib.TIFFSetField(t,530,C.c_uint32(hs),C.c_uint32(vs))==1
                        if tiled:
                            i=0
                            for y in range(0,h,16):
                                for x in range(0,w,16):
                                    raw=b"".join(row(yy,x,16) for yy in range(y,y+16))
                                    buf=C.create_string_buffer(raw)
                                    assert lib.TIFFWriteEncodedTile(t,i,buf,len(raw))>0,(name,i)
                                    i+=1
                        else:
                            for y in range(h):
                                buf=C.create_string_buffer(row(y,0,w))
                                assert lib.TIFFWriteScanline(t,buf,y,0)==1,(name,y)
                    finally:lib.TIFFClose(t)
                    data=path.read_bytes()
                    assert data[:4]==(b"II" if endian=="l" else b"MM")+struct.pack("<H" if endian=="l" else ">H",43 if big else 42)
                    t=lib.TIFFOpen(os.fsencode(path),b"r");assert t
                    try:
                        rgba=(C.c_uint32*(w*h))()
                        assert lib.TIFFReadRGBAImageOriented(t,w,h,rgba,1,1)==1,name
                    finally:lib.TIFFClose(t)
                    expected=bytes(v for q in rgba for v in ((q>>16)&255,(q>>8)&255,q&255,(q>>24)&255))
                    dest=out/"pixels.tmp"
                    subprocess.run([str(probe),str(path),str(dest)],check=True,timeout=30)
                    actual=dest.read_bytes();dest.unlink()
                    assert actual[:8]==struct.pack("<II",w,h) and len(actual)==8+len(expected),name
                    diffs=[abs(a-b) for a,b in zip(actual[8:],expected)]
                    maximum=max(diffs);mean=sum(diffs)/len(diffs)
                    assert maximum<=5 and mean<=1.0,(name,maximum,mean)
                    assert all(a==255 for a in actual[11::4]),name
                    report["valid"].append({"file":name,"max":maximum,"mean":mean})
                    if endian=="l" and not big and not tiled and photo==6 and hs==2 and vs==2 and tablesmode==3:fixture=data
assert len(report["valid"])==160
print(f"TIFF JPEG independent libtiff: 160/160 within max5 mean1; observed max={max(x['max'] for x in report['valid'])} mean={max(x['mean'] for x in report['valid']):.4f} PASS",flush=True)
assert fixture
ifd=struct.unpack_from("<I",fixture,4)[0]
n=struct.unpack_from("<H",fixture,ifd)[0]
entries={struct.unpack_from("<H",fixture,ifd+2+i*12)[0]:ifd+2+i*12 for i in range(n)}
def patch(p,fmt,v):
    data=bytearray(fixture);struct.pack_into("<"+fmt,data,p,v);return bytes(data)
def scalar(tag,v):
    p=entries[tag];typ=struct.unpack_from("<H",fixture,p+2)[0]
    return patch(p+8,"H" if typ==3 else "I",v)
table=struct.unpack_from("<I",fixture,entries[347]+8)[0]
off_array=struct.unpack_from("<I",fixture,entries[273]+8)[0]
off_type=struct.unpack_from("<H",fixture,entries[273]+2)[0]
offset=struct.unpack_from("<H" if off_type==3 else "<I",fixture,off_array)[0]
invalid={
    "legacy-compression6":scalar(259,6),
    "planar-jpeg":scalar(284,2),
    "wrong-width":scalar(256,w-1),
    "wrong-height":scalar(257,h-1),
    "wrong-subsampling":patch(entries[530]+8,"H",1),
    "bad-table-type":patch(entries[347]+2,"H",1),
    "bad-table-length":patch(entries[347]+4,"I",3),
    "bad-table-soi":patch(table,"B",0),
    "missing-global-tables":patch(entries[347],"H",346),
    "bad-segment-soi":patch(offset,"B",0),
    "bad-reference-blackwhite":patch(struct.unpack_from("<I",fixture,entries[532]+8)[0],"I",16),
}
for name,data in invalid.items():
    path=out/(name+".invalid");path.write_bytes(data);dest=out/"invalid.tmp"
    p=subprocess.run([str(probe),str(path),str(dest)],capture_output=True,timeout=20)
    assert p.returncode==1 and b"invalid or unsupported TIFF" in p.stderr and not dest.exists(),(name,p.returncode,p.stderr)
    report["invalid"].append(name)
print(f"TIFF JPEG malformed: {len(report['invalid'])}/11 rejected PASS",flush=True)
(out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
