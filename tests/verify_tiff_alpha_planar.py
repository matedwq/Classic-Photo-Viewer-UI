"""Independent TIFF strip encoder and analytical straight BGRA8 reference.
libtiff test-only: compare decoded scanlines at native sample precision, plus
RGBA raster for opaque RGB8. No production libtiff linkage.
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
mode=sys.argv[3] if len(sys.argv)==4 else ''
zip_code=8 if mode.startswith('--deflate') else 32946 if mode.startswith('--adobe-deflate') else 0
predict=mode.endswith('-predictor')
from tiff_packbits_encoder import encode_row
from tiff_lzw_encoder import encode_strip
lzw=mode in ('--lzw','--lzw-predictor')
packbits=len(sys.argv)==4 and sys.argv[3]=='--packbits'

probe=pathlib.Path(sys.argv[1]).resolve()
out=pathlib.Path(sys.argv[2])
out.mkdir(parents=True,exist_ok=True)
libname=ctypes.util.find_library("tiff")
if not libname:
    raise RuntimeError("mandatory independent libtiff oracle unavailable")
lib=C.CDLL(libname)
lib.TIFFGetVersion.restype=C.c_char_p
lib.TIFFOpen.argtypes=[C.c_char_p,C.c_char_p]
lib.TIFFOpen.restype=C.c_void_p
lib.TIFFClose.argtypes=[C.c_void_p]
lib.TIFFClose.restype=None
lib.TIFFScanlineSize.argtypes=[C.c_void_p]
lib.TIFFScanlineSize.restype=C.c_ssize_t
lib.TIFFReadScanline.argtypes=[C.c_void_p,C.c_void_p,C.c_uint32,C.c_uint16]
lib.TIFFReadScanline.restype=C.c_int
lib.TIFFReadRGBAImageOriented.argtypes=[C.c_void_p,C.c_uint32,C.c_uint32,C.POINTER(C.c_uint32),C.c_int,C.c_int]
lib.TIFFReadRGBAImageOriented.restype=C.c_int
version=lib.TIFFGetVersion().decode().splitlines()[0]
print("TIFF independent library:",version,flush=True)
report={"libtiff":version,"valid":[],"invalid":[]}

def build(endian,photo,depth,planar,alpha,rows,change=None,broken=False):
    w,h=13,7
    maximum=(1<<depth)-1
    channels=3 if photo==2 else 1
    spp=channels+bool(alpha)
    pack=lambda fmt,*v:struct.pack(endian+fmt,*v)
    scale=lambda v:(v*255+maximum//2)//maximum
    samples=[]
    expected=bytearray(struct.pack("<II",w,h))
    for y in range(h):
        line=[]
        for x in range(w):
            a=(0,1,maximum//3,maximum//2,maximum-1,maximum)[(x+y)%6] if alpha else maximum
            base=[(x*1297+y*7919+c*2345+17)&maximum for c in range(channels)]
            stored=[(v*a+maximum//2)//maximum for v in base] if alpha==1 else base
            if broken and x==0 and y==0:stored[0]=maximum
            line.append(stored+([a] if alpha else []))
            straight=[((v*maximum+a//2)//a if a else 0) for v in stored] if alpha==1 else stored
            if photo==2:r,g,b=map(scale,straight)
            else:r=g=b=scale(maximum-straight[0] if photo==0 else straight[0])
            expected+=bytes((b,g,r,scale(a)))
        samples.append(line)
    planes=spp if planar==2 else 1
    def row_values(p,y):
        return [pixel[p] for pixel in samples[y]] if planar==2 else [v for pixel in samples[y] for v in pixel]
    def encode(vals,order):
        return bytes(vals) if depth==8 else struct.pack(order+"H"*len(vals),*vals)
    strips=[]
    for p in range(planes):
        for y in range(0,h,rows):
            def encoded_row(k):
                vals=row_values(p,k)
                if predict:
                    stride=1 if planar==2 else spp
                    vals=[(v-vals[i-stride])&maximum if i>=stride else v for i,v in enumerate(vals)]
                return encode(vals,endian)
            rawrows=[encoded_row(k) for k in range(y,min(y+rows,h))]
            if packbits:rawrows=[encode_row(row) for row in rawrows]
            strip=b"".join(rawrows)
            strips.append(zlib.compress(strip,(len(strips)%3)*4) if zip_code else encode_strip(strip) if lzw else strip)
    data=bytearray((b"II" if endian=="<" else b"MM")+pack("HI",42,0))
    offsets=[0]*len(strips)
    for i in reversed(range(len(strips))):
        offsets[i]=len(data);data+=strips[i]
    if len(data)%2:data+=b"\0"
    ifd=len(data);data[4:8]=pack("I",ifd)
    tags={256:(4,[w]),257:(4,[h]),258:(3,[depth]*spp),259:(3,[zip_code or (32773 if packbits else 5 if lzw else 1)]),262:(3,[photo]),
          273:(4,offsets),277:(3,[spp]),278:(4,[rows]),279:(4,[len(s) for s in strips]),284:(3,[planar])}
    if alpha:tags[338]=(3,[alpha])
    if predict:tags[317]=(3,[2])
    for tag,v in (change or {}).items():
        if v is None:tags.pop(tag,None)
        else:tags[tag]=v
    data+=pack("H",len(tags))+b"\0"*(12*len(tags)+4)
    for i,(tag,(typ,vals)) in enumerate(sorted(tags.items())):
        buf=pack(("H" if typ==3 else "I")*len(vals),*vals)
        if len(buf)>4:
            if len(data)%2:data+=b"\0"
            field=pack("I",len(data));data+=buf
        else:field=buf.ljust(4,b"\0")
        pos=ifd+2+i*12;data[pos:pos+12]=pack("HHI",tag,typ,len(vals))+field
    scanlines=[[encode(row_values(p,y),"=") for y in range(h)] for p in range(planes)]
    return bytes(data),bytes(expected),scanlines

def libtiff_check(path,scanlines,expected,rgba):
    t=lib.TIFFOpen(os.fsencode(path),b"r")
    assert t,path
    try:
        size=lib.TIFFScanlineSize(t)
        assert size==len(scanlines[0][0]),path
        buf=C.create_string_buffer(size)
        for p,lines in enumerate(scanlines):
            for y,line in enumerate(lines):
                assert lib.TIFFReadScanline(t,buf,y,p)==1,(path,p,y)
                assert buf.raw==line,(path,p,y,"libtiff scanline")
        if rgba:
            w,h=struct.unpack_from("<II",expected)
            raster=(C.c_uint32*(w*h))()
            assert lib.TIFFReadRGBAImageOriented(t,w,h,raster,1,1)==1,path
            bgra=b"".join(bytes(((v>>16)&255,(v>>8)&255,v&255,(v>>24)&255)) for v in raster)
            assert bgra==expected[8:],(path,"libtiff RGBA raster")
    finally:lib.TIFFClose(t)

for endian in ("<",">"):
    for depth in (8,16):
        for planar in (1,2):
            for photo,alphas in ((0,(0,2)),(1,(0,1,2)),(2,(0,1,2))):
                for alpha in alphas:
                    for rows in (2,7):
                        name=f"{'II' if endian=='<' else 'MM'}-d{depth}-p{photo}-planar{planar}-alpha{alpha}-rows{rows}"
                        data,expected,scanlines=build(endian,photo,depth,planar,alpha,rows)
                        path=out/(name+".tif");path.write_bytes(data)
                        dest=out/"pixels.tmp"
                        subprocess.run([str(probe),str(path),str(dest)],check=True,timeout=20)
                        assert dest.read_bytes()==expected,name
                        dest.unlink()
                        rgba=photo==2 and depth==8 and alpha==0
                        libtiff_check(path,scanlines,expected,rgba)
                        report["valid"].append({"case":name,"sha256":hashlib.sha256(expected).hexdigest(),"libtiff_scanlines":True,"libtiff_rgba":rgba})

invalid={
    "missing-alpha-tag":build("<",2,8,1,2,2,change={338:None})[0],
    "unspecified-alpha":build("<",2,8,1,2,2,change={338:(3,[0])})[0],
    "extra-alpha":build("<",2,8,1,2,2,change={338:(3,[2,2])})[0],
    "alpha-type":build("<",2,8,1,2,2,change={338:(4,[2])})[0],
    "bad-planar":build("<",2,8,1,0,2,change={284:(3,[3])})[0],
    "missing-plane-offsets":build("<",2,8,2,2,2,change={273:(4,[8]*4)})[0],
    "missing-plane-counts":build("<",2,8,2,2,2,change={279:(4,[26]*4)})[0],
    "invalid-associated":build("<",2,8,2,1,2,broken=True)[0],
    "invalid-associated16":build(">",2,16,1,1,2,broken=True)[0],
    "associated-white-is-zero":build("<",0,8,1,1,2)[0],
}
for name,data in invalid.items():
    path=out/(name+".invalid");path.write_bytes(data);dest=out/"invalid.tmp"
    proc=subprocess.run([str(probe),str(path),str(dest)],capture_output=True,timeout=20)
    assert proc.returncode==1 and b"invalid or unsupported TIFF" in proc.stderr and not dest.exists(),name
    report["invalid"].append(name)
assert len(report["valid"])==128
assert sum(x["libtiff_rgba"] for x in report["valid"])==8
report["compression"]=f"DEFLATE-{zip_code}" if zip_code else "PackBits" if packbits else "LZW" if lzw else "None"
report["predictor"]=2 if predict else 1
print(f"TIFF alpha/planar ({report['compression']}, Predictor {report['predictor']}): 128/128 analytical exact, 128/128 independent libtiff scanlines exact, 8/8 opaque RGB8 libtiff RGBA exact; 10/10 invalid rejected PASS",flush=True)
(out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
