"""Independent classic TIFF tile generator, analytical reference, libtiff
encoded-tile decoder and independent libtiff tile writer. Test-only.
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
import zlib
from tiff_packbits_encoder import encode_row
from tiff_lzw_encoder import encode_strip

probe=pathlib.Path(sys.argv[1]).resolve()
out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
lib=C.CDLL(ctypes.util.find_library("tiff") or "libtiff.so.6")
lib.TIFFOpen.argtypes=[C.c_char_p,C.c_char_p];lib.TIFFOpen.restype=C.c_void_p
lib.TIFFClose.argtypes=[C.c_void_p];lib.TIFFClose.restype=None
lib.TIFFSetField.argtypes=[C.c_void_p,C.c_uint32];lib.TIFFSetField.restype=C.c_int
for name in ("TIFFReadEncodedTile","TIFFWriteEncodedTile"):
    fn=getattr(lib,name);fn.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_ssize_t];fn.restype=C.c_ssize_t
report={"analytical":[],"libtiff_writer":[],"invalid":[]}

def build(endian,photo,depth,planar,alpha,compression,predictor,w=35,h=19,tw=16,th=16,change=None):
    spp=(3 if photo==2 else 1)+bool(alpha)
    maximum=(1<<depth)-1
    pack=lambda fmt,*v:struct.pack(endian+fmt,*v)
    scale=lambda v,m:(v*255+m//2)//m
    colors=[[(i*257*(k+1)+k*301)%65536 for i in range(1<<depth)] for k in range(3)] if photo==3 else []
    def pixel(x,y):
        a=(0,maximum//3,maximum)[(x+y)%3]
        v=[(x*1297+y*7919+c*2345+17)&maximum for c in range(spp-bool(alpha))]
        if alpha==1:v=[(q*a+maximum//2)//maximum for q in v]
        return v+([a] if alpha else [])
    expected=bytearray(struct.pack("<II",w,h))
    for y in range(h):
        for x in range(w):
            v=pixel(x,y);a=v[-1] if alpha else maximum
            q=v[:-1] if alpha else v
            if alpha==1:q=[(c*maximum+a//2)//a if a else 0 for c in q]
            if photo==2:r,g,b=(scale(c,maximum) for c in q)
            elif photo==3:r,g,b=(scale(colors[k][q[0]],65535) for k in range(3))
            else:r=g=b=scale(maximum-q[0] if photo==0 else q[0],maximum)
            expected+=bytes((b,g,r,scale(a,maximum)))
    def pack_row(vals,order):
        if depth==8:return bytes(vals)
        if depth==16:return struct.pack(order+"H"*len(vals),*vals)
        bits="".join(format(v,f"0{depth}b") for v in vals)
        bits=bits.ljust((len(bits)+7)//8*8,"0")
        return bytes(int(bits[i:i+8],2) for i in range(0,len(bits),8))
    tiles=[];native=[]
    planes=spp if planar==2 else 1
    for p in range(planes):
        for y0 in range(0,h,th):
            for x0 in range(0,w,tw):
                rows=[];original=[]
                for y in range(y0,y0+th):
                    vals=[v for x in range(x0,x0+tw) for v in (pixel(x,y)[p:p+1] if planar==2 else pixel(x,y))]
                    original.append(pack_row(vals,"="))
                    if predictor==2:
                        stride=1 if planar==2 else spp
                        vals=[(v-vals[i-stride])&maximum if i>=stride else v for i,v in enumerate(vals)]
                    rows.append(pack_row(vals,endian))
                native.append(b"".join(original))
                raw=b"".join(rows)
                tiles.append(b"".join(encode_row(row) for row in rows) if compression==32773 else encode_strip(raw) if compression==5 else zlib.compress(raw) if compression in (8,32946) else raw)
    data=bytearray((b"II" if endian=="<" else b"MM")+pack("HI",42,0))
    offsets=[0]*len(tiles)
    for i in reversed(range(len(tiles))):
        offsets[i]=len(data);data+=tiles[i]
    if len(data)%2:data+=b"\0"
    ifd=len(data);data[4:8]=pack("I",ifd)
    tags={256:(4,[w]),257:(4,[h]),258:(3,[depth]*spp),259:(3,[compression]),262:(3,[photo]),277:(3,[spp]),284:(3,[planar]),322:(4,[tw]),323:(4,[th]),324:(4,offsets),325:(4,[len(t) for t in tiles])}
    if alpha:tags[338]=(3,[alpha])
    if predictor==2:tags[317]=(3,[2])
    if photo==3:tags[320]=(3,sum(colors,[]))
    for tag,value in (change or {}).items():
        if value is None:tags.pop(tag,None)
        else:tags[tag]=value
    data+=pack("H",len(tags))+b"\0"*(12*len(tags)+4)
    for i,(tag,(typ,vals)) in enumerate(sorted(tags.items())):
        buf=pack(("H" if typ==3 else "I")*len(vals),*vals)
        if len(buf)>4:
            if len(data)%2:data+=b"\0"
            field=pack("I",len(data));data+=buf
        else:field=buf.ljust(4,b"\0")
        pos=ifd+2+i*12;data[pos:pos+12]=pack("HHI",tag,typ,len(vals))+field
    return bytes(data),bytes(expected),native

def verify(path,expected):
    dest=out/"pixels.tmp"
    subprocess.run([str(probe),str(path),str(dest)],check=True,timeout=30)
    assert dest.read_bytes()==expected,path
    dest.unlink()
    return hashlib.sha256(expected).hexdigest()

def check_tiles(path,original):
    t=lib.TIFFOpen(os.fsencode(path),b"r");assert t,path
    try:
        for i,raw in enumerate(original):
            buf=C.create_string_buffer(len(raw))
            assert lib.TIFFReadEncodedTile(t,i,buf,len(raw))==len(raw),(path,i)
            assert buf.raw==raw,(path,i,"libtiff tile bytes")
    finally:lib.TIFFClose(t)

# 2 endian * 8 compression/predictor modes * 2 geometries *
# 10 color/layout cases (packed cases only for Predictor1).
modes=((1,1),(32773,1),(5,1),(8,1),(32946,1),(5,2),(8,2),(32946,2))
cases=((0,1,1,0),(1,4,1,0),(3,2,1,0),(3,8,1,0),(1,16,1,0),
       (2,8,1,0),(2,16,2,0),(2,8,1,2),(2,16,2,1),(1,8,2,2))
for endian in ("<",">"):
    for compression,predictor in modes:
        for w,h,tw,th in ((35,19,16,16),(16,32,16,32)):
            for photo,depth,planar,alpha in cases:
                if predictor==2 and depth<8:continue
                name=f"{'II' if endian=='<' else 'MM'}-c{compression}-pr{predictor}-{w}x{h}-p{photo}-d{depth}-s{planar}-a{alpha}"
                data,expected,native=build(endian,photo,depth,planar,alpha,compression,predictor,w,h,tw,th)
                path=out/(name+".tif");path.write_bytes(data)
                digest=verify(path,expected)
                check_tiles(path,native)
                report["analytical"].append({"file":name,"sha256":digest,"libtiff_tiles":True})
# 284 analytical: 5*10 + 3*7 =71 per geometry/endian.
assert len(report["analytical"])==284
# Independent libtiff writes full tile padding and compression itself.
for endian in ("<",">"):
    for compression,predictor in modes:
        for planar in (1,2):
            w,h,tw,th=35,19,16,16
            _,expected,native=build(endian,2,8,planar,0,compression,predictor,w,h,tw,th)
            path=out/f"writer-{endian=='<'}-{compression}-{predictor}-{planar}.tif"
            t=lib.TIFFOpen(os.fsencode(path),b"wl" if endian=="<" else b"wb");assert t
            try:
                for tag,val in ((256,w),(257,h),(258,8),(259,compression),(262,2),(277,3),(284,planar),(322,tw),(323,th)):
                    assert lib.TIFFSetField(t,tag,C.c_uint32(val))==1,(tag,val)
                if compression in (5,8,32946):
                    assert lib.TIFFSetField(t,317,C.c_uint32(predictor))==1
                for i,raw in enumerate(native):
                    buf=C.create_string_buffer(raw)
                    assert lib.TIFFWriteEncodedTile(t,i,buf,len(raw))>0,(path,i)
            finally:lib.TIFFClose(t)
            assert path.read_bytes()[:2]==(b"II" if endian=="<" else b"MM")
            report["libtiff_writer"].append({"file":path.name,"sha256":verify(path,expected)})
assert len(report["libtiff_writer"])==32
def badcase(change,compression=1):
    return build("<",2,8,1,0,compression,1,change=change)[0]
invalid={
    "missing-width":badcase({322:None}),
    "missing-height":badcase({323:None}),
    "missing-offsets":badcase({324:None}),
    "missing-counts":badcase({325:None}),
    "zero-tile-width":badcase({322:(4,[0])}),
    "unaligned-width":badcase({322:(4,[15])}),
    "unaligned-height":badcase({323:(4,[17])}),
    "oversize-tile":badcase({322:(4,[0xfffffff0]),323:(4,[0xfffffff0])}),
    "mixed-layout":badcase({273:(4,[8])}),
    "short-offset-array":badcase({324:(4,[8])}),
    "short-count-array":badcase({325:(4,[768])}),
    "offset-outside":badcase({324:(4,[0xffffffff]*6)}),
    "short-uncompressed":badcase({325:(4,[767]*6)}),
    "empty-compressed":badcase({325:(4,[0]*6)},8),
}
for name,data in invalid.items():
    path=out/(name+".invalid");path.write_bytes(data);dest=out/"invalid.tmp"
    proc=subprocess.run([str(probe),str(path),str(dest)],capture_output=True,timeout=20)
    assert proc.returncode==1 and b"invalid or unsupported TIFF" in proc.stderr and not dest.exists(),name
    report["invalid"].append(name)
print("TIFF tiles: 284/284 analytical and independent libtiff decoded tiles exact, 32/32 libtiff-encoded images exact, 14/14 malformed rejected PASS",flush=True)
(out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
