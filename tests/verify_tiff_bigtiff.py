"""Independent classic-to-BigTIFF directory rewriter, retaining the previously
verified source pixels/compressed blocks, plus independently generated libtiff
BigTIFF files. All expected hashes refer to analytical output from prior gates.
"""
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
build=pathlib.Path(sys.argv[2])
out=pathlib.Path(sys.argv[3]);out.mkdir(parents=True,exist_ok=True)
report={"converted":[],"libtiff_writer":[],"invalid":[]}
def convert(source):
    endian="<" if source[:2]==b"II" else ">"
    pack=lambda fmt,*v:struct.pack(endian+fmt,*v)
    unpack=lambda fmt,p:struct.unpack_from(endian+fmt,source,p)
    magic,ifd=unpack("HI",2);assert magic==42
    count,=unpack("H",ifd)
    tags={}
    for i in range(count):
        p=ifd+2+i*12
        tag,typ,n=unpack("HHI",p)
        f={3:"H",4:"I"}[typ]
        size=struct.calcsize(f)*n
        loc=p+8 if size<=4 else unpack("I",p+8)[0]
        vals=list(unpack(f*n,loc))
        if tag in (273,324):
            vals=[v+16 for v in vals];typ=16
        elif tag in (279,325):typ=16
        tags[tag]=(typ,vals)
    data=bytearray(source[:2]+pack("HHHQ",43,8,0,0))
    data+=source
    while len(data)%8:data.append(0)
    new_ifd=len(data);data[8:16]=pack("Q",new_ifd)
    data+=pack("Q",len(tags))+b"\0"*(20*len(tags)+8)
    for i,(tag,(typ,vals)) in enumerate(sorted(tags.items())):
        v=pack({3:"H",4:"I",16:"Q"}[typ]*len(vals),*vals)
        if len(v)>8:
            while len(data)%8:data.append(0)
            field=pack("Q",len(data));data+=v
        else:field=v.ljust(8,b"\0")
        p=new_ifd+8+i*20
        data[p:p+20]=pack("HHQ",tag,typ,len(vals))+field
    return bytes(data)
def verify(path,digest):
    dest=out/"pixels.tmp"
    subprocess.run([str(probe),str(path),str(dest)],check=True,timeout=30)
    assert hashlib.sha256(dest.read_bytes()).hexdigest()==digest,path
    dest.unlink()
for folder,key in (("tiff-baseline","valid"),("tiff-zip-lzw-predictor-alpha","valid"),("tiff-tiles","analytical")):
    directory=build/folder
    rows=json.loads((directory/"report.json").read_text())[key]
    for entry in rows:
        name=entry.get("name") or entry.get("case") or entry["file"]
        path=out/(folder+"-"+name+".tif")
        path.write_bytes(convert((directory/(name+".tif")).read_bytes()))
        verify(path,entry["sha256"])
        report["converted"].append({"file":path.name,"sha256":entry["sha256"]})
assert len(report["converted"])==449
print("BigTIFF analytical conversion: 449/449 exact PASS",flush=True)

lib=C.CDLL(ctypes.util.find_library("tiff") or "libtiff.so.6")
lib.TIFFOpen.argtypes=[C.c_char_p,C.c_char_p];lib.TIFFOpen.restype=C.c_void_p
lib.TIFFClose.argtypes=[C.c_void_p];lib.TIFFClose.restype=None
lib.TIFFSetField.argtypes=[C.c_void_p,C.c_uint32];lib.TIFFSetField.restype=C.c_int
lib.TIFFWriteScanline.argtypes=[C.c_void_p,C.c_void_p,C.c_uint32,C.c_uint16];lib.TIFFWriteScanline.restype=C.c_int
lib.TIFFWriteEncodedTile.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_ssize_t];lib.TIFFWriteEncodedTile.restype=C.c_ssize_t
modes=((1,1),(32773,1),(5,1),(8,1),(32946,1),(5,2),(8,2),(32946,2))
w,h=35,19
def pixel(x,y):return [(x*19+y*31+c*79)%256 for c in range(3)]
expected=struct.pack("<II",w,h)+bytes(v for y in range(h) for x in range(w) for v in (*pixel(x,y)[::-1],255))
digest=hashlib.sha256(expected).hexdigest()
for order in ("l","b"):
    for compression,predictor in modes:
        for planar in (1,2):
            for tiled in (False,True):
                path=out/f"libtiff-big-{order}-{compression}-{predictor}-{planar}-{int(tiled)}.tif"
                t=lib.TIFFOpen(os.fsencode(path),("w8"+order).encode());assert t,path
                try:
                    tags=[(256,w),(257,h),(258,8),(259,compression),(262,2),(277,3),(284,planar)]
                    tags.extend(((322,16),(323,16)) if tiled else ((278,5),))
                    if compression in (5,8,32946):tags.append((317,predictor))
                    for tag,val in tags:assert lib.TIFFSetField(t,tag,C.c_uint32(val))==1,(tag,val)
                    planes=3 if planar==2 else 1
                    def row(p,y,x0,n):
                        return bytes(v for x in range(x0,x0+n) for v in (pixel(x,y)[p:p+1] if planar==2 else pixel(x,y)))
                    if tiled:
                        i=0
                        for p in range(planes):
                            for y0 in range(0,h,16):
                                for x0 in range(0,w,16):
                                    raw=b"".join(row(p,y,x0,16) for y in range(y0,y0+16))
                                    buf=C.create_string_buffer(raw)
                                    assert lib.TIFFWriteEncodedTile(t,i,buf,len(raw))>0,(path,i)
                                    i+=1
                    else:
                        for p in range(planes):
                            for y in range(h):
                                buf=C.create_string_buffer(row(p,y,0,w))
                                assert lib.TIFFWriteScanline(t,buf,y,p)==1,(path,p,y)
                finally:lib.TIFFClose(t)
                assert path.read_bytes()[:4]==(b"II+\0" if order=="l" else b"MM\0+")
                verify(path,digest)
                report["libtiff_writer"].append({"file":path.name,"sha256":digest})
assert len(report["libtiff_writer"])==64
print("BigTIFF independent libtiff writer: 64/64 exact PASS",flush=True)

# Corrupt a real converted little-endian strip file, including high-bit
# values whose low 32 bits point at valid data.
source=(build/"tiff-baseline"/"II-photo2-rows3-short0.tif").read_bytes()
good=convert(source)
ifd=struct.unpack_from("<Q",good,8)[0]
n=struct.unpack_from("<Q",good,ifd)[0]
entries={struct.unpack_from("<H",good,ifd+8+i*20)[0]:ifd+8+i*20 for i in range(n)}
def patch(p,fmt,v):
    data=bytearray(good);struct.pack_into("<"+fmt,data,p,v);return bytes(data)
off_field=entries[273]+12
off_array=struct.unpack_from("<Q",good,off_field)[0]
offset=struct.unpack_from("<Q",good,off_array)[0]
count_field=entries[279]+12
count_array=struct.unpack_from("<Q",good,count_field)[0]
count=struct.unpack_from("<Q",good,count_array)[0]
invalid={
    "header-offset-size":patch(4,"H",4),
    "header-reserved":patch(6,"H",1),
    "ifd-high32":patch(8,"Q",ifd+(1<<32)),
    "ifd-max":patch(8,"Q",2**64-1),
    "ifd-before-header":patch(8,"Q",8),
    "ifd-odd":patch(8,"Q",ifd+1),
    "entry-count-overflow":patch(ifd,"Q",2**64-1),
    "value-count-high32":patch(entries[273]+4,"Q",3+(1<<32)),
    "offset-array-high32":patch(off_field,"Q",off_array+(1<<32)),
    "offset-high32":patch(off_array,"Q",offset+(1<<32)),
    "bytecount-high32":patch(count_array,"Q",count+(1<<32)),
    "next-ifd-high32":patch(ifd+8+n*20,"Q",ifd+(1<<32)),
    "next-ifd-self":patch(ifd+8+n*20,"Q",ifd),
    "signed-long8":patch(entries[273]+2,"H",17),
    "ifd8-not-offset-value":patch(entries[273]+2,"H",18),
}
# Width in LONG8 form with high bits set: must not wrap to valid width.
bad=bytearray(good)
struct.pack_into("<H",bad,entries[256]+2,16)
struct.pack_into("<Q",bad,entries[256]+12,9+(1<<32))
invalid["width-high32"]=bytes(bad)
for k in range(16):invalid[f"header-prefix-{k}"]=good[:k]
for name,data in invalid.items():
    path=out/(name+".invalid");path.write_bytes(data);dest=out/"invalid.tmp"
    proc=subprocess.run([str(probe),str(path),str(dest)],capture_output=True,timeout=20)
    assert proc.returncode==1 and b"invalid or unsupported TIFF" in proc.stderr and not dest.exists(),(name,proc.returncode,proc.stderr.decode(errors="replace"),dest.exists())
    report["invalid"].append(name)
assert len(report["invalid"])==32
print("BigTIFF: 449/449 analytical conversion hashes exact, 64/64 libtiff-encoded files exact, 32/32 malformed rejected PASS",flush=True)
(out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
