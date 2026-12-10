"""Independent struct/bit-packing TIFF color oracle. Exact BGRA8, no native encoder."""
import hashlib
import json
import pathlib
import struct
import subprocess
import sys
import zlib
mode=sys.argv[3] if len(sys.argv)==4 else ''
zip_code=8 if mode=='--deflate' else 32946 if mode=='--adobe-deflate' else 0
from tiff_packbits_encoder import encode_row
from tiff_lzw_encoder import encode_strip
lzw=len(sys.argv)==4 and sys.argv[3]=='--lzw'
packbits=len(sys.argv)==4 and sys.argv[3]=='--packbits'
probe=pathlib.Path(sys.argv[1]).resolve()
out=pathlib.Path(sys.argv[2])
out.mkdir(parents=True,exist_ok=True)
report={"valid":[],"invalid":[]}
def build(endian,photo,depth,fill=1,omit_bits=False,change=None):
    w,h,rows=13,7,3
    spp=3 if photo==2 else 1
    maximum=(1<<depth)-1
    pack=lambda fmt,*v:struct.pack(endian+fmt,*v)
    scale=lambda v,m:(v*255+m//2)//m
    colors=[[(i*257*(k+1)+1234*k)%65536 for i in range(1<<depth)] for k in range(3)] if photo==3 else []
    raw=[]
    expected=bytearray(struct.pack("<II",w,h))
    for y in range(h):
        samples=[(x*1297+y*8191+c*2345+3)&maximum for x in range(w) for c in range(spp)]
        if depth<8:
            bits="".join(format(v,f"0{depth}b") for v in samples)
            bits=bits.ljust((len(bits)+7)//8*8,"0")
            raw.append(bytes(int(bits[i:i+8],2) for i in range(0,len(bits),8)))
        elif depth==8:raw.append(bytes(samples))
        else:raw.append(pack("H"*len(samples),*samples))
        for x in range(w):
            v=samples[x*spp]
            if photo==2:r,g,b=(scale(t,maximum) for t in samples[x*3:x*3+3])
            elif photo==3:r,g,b=(scale(colors[k][v],65535) for k in range(3))
            else:r=g=b=scale(maximum-v if photo==0 else v,maximum)
            expected+=bytes((b,g,r,255))
    data=bytearray((b"II" if endian=="<" else b"MM")+pack("HI",42,0))
    if packbits:raw=[encode_row(row) for row in raw]
    strips=[b"".join(raw[i:i+rows]) for i in range(0,h,rows)]
    if lzw:strips=[encode_strip(strip) for strip in strips]
    if zip_code:strips=[zlib.compress(strip,(i%3)*4) for i,strip in enumerate(strips)]
    if fill==2:
        reverse=bytes(int(f"{v:08b}"[::-1],2) for v in range(256))
        strips=[strip.translate(reverse) for strip in strips]
    offsets=[]
    for strip in strips:offsets.append(len(data));data+=strip
    if len(data)%2:data+=b"\0"
    ifd=len(data);data[4:8]=pack("I",ifd)
    tags={256:(4,[w]),257:(4,[h]),258:(3,[depth]*spp),259:(3,[zip_code or (32773 if packbits else 5 if lzw else 1)]),262:(3,[photo]),266:(3,[fill]),273:(4,offsets),277:(3,[spp]),278:(4,[rows]),279:(4,[len(s) for s in strips]),284:(3,[1])}
    if photo==3:tags[320]=(3,sum(colors,[]))
    if omit_bits:tags.pop(258)
    for k,v in (change or {}).items():
        if v is None:tags.pop(k,None)
        else:tags[k]=v
    data+=pack("H",len(tags))+b"\0"*(12*len(tags)+4)
    for i,(tag,(typ,values)) in enumerate(sorted(tags.items())):
        buf=pack(("H" if typ==3 else "I")*len(values),*values)
        if len(buf)>4:
            if len(data)%2:data+=b"\0"
            field=pack("I",len(data));data+=buf
        else:field=buf.ljust(4,b"\0")
        p=ifd+2+i*12;data[p:p+12]=pack("HHI",tag,typ,len(values))+field
    return bytes(data),bytes(expected)

def valid(name,data,expected):
    p=out/(name+".tif");p.write_bytes(data);dest=out/"pixels.tmp"
    subprocess.run([str(probe),str(p),str(dest)],check=True,timeout=20)
    assert dest.read_bytes()==expected,name
    dest.unlink()
    report["valid"].append({"case":name,"sha256":hashlib.sha256(expected).hexdigest()})

for endian in ("<",">"):
    order="II" if endian=="<" else "MM"
    for photo,depths in ((0,(1,2,4,8,16)),(1,(1,2,4,8,16)),(2,(8,16)),(3,(1,2,4,8))):
        for depth in depths:
            for fill in ((1,2) if depth<8 and not lzw and not zip_code else (1,)):
                valid(f"{order}-p{photo}-d{depth}-fill{fill}",*build(endian,photo,depth,fill))
    valid(order+"-default-bits",*build(endian,1,1,omit_bits=True))
invalid={
    "missing-colormap":build("<",3,4,change={320:None})[0],
    "short-colormap":build("<",3,4,change={320:(3,[0]*47)})[0],
    "wrong-colormap-type":build("<",3,4,change={320:(4,[0]*48)})[0],
    "bad-fill":build("<",1,4,change={266:(3,[3])})[0],
    "invalid-fill16":build(">",1,16,change={266:(3,[0])})[0],
    "rgb-packed":build("<",2,4)[0],
    "mixed-depth":build("<",2,8,change={258:(3,[8,16,8])})[0],
}
for name,data in invalid.items():
    p=out/(name+".invalid");p.write_bytes(data);dest=out/"invalid.tmp"
    proc=subprocess.run([str(probe),str(p),str(dest)],capture_output=True,timeout=20)
    assert proc.returncode==1 and b"invalid or unsupported TIFF" in proc.stderr and not dest.exists(),name
    report["invalid"].append(name)
assert len(report["valid"])==(34 if lzw or zip_code else 52)
report["compression"]=f"DEFLATE-{zip_code}" if zip_code else "PackBits" if packbits else "LZW" if lzw else "None"
print(f"Independent TIFF extended color ({report['compression']}): {len(report['valid'])}/{34 if lzw or zip_code else 52} exact; {len(report['invalid'])}/7 invalid rejected PASS",flush=True)
(out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
