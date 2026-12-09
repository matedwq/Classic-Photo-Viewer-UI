"""Independent PNG fixture encoder: Python stdlib struct/zlib, no Pillow needed."""
import hashlib
import json
import pathlib
import struct
import subprocess
import sys
import zlib

probe = pathlib.Path(sys.argv[1]).resolve()
out = pathlib.Path(sys.argv[2])
out.mkdir(parents=True, exist_ok=True)
matrix = [(0,d,1) for d in (1,2,4,8,16)] + [(2,d,3) for d in (8,16)] + [(3,d,1) for d in (1,2,4,8)] + [(4,d,2) for d in (8,16)] + [(6,d,4) for d in (8,16)]

def chunk(t, data):
    return struct.pack(">I",len(data))+t+data+struct.pack(">I",zlib.crc32(t+data)&0xffffffff)

def paeth(a,b,c):
    p=a+b-c
    return min((a,b,c), key=lambda v:abs(p-v))

def packed(values, depth):
    if depth==16:
        return struct.pack(">"+"H"*len(values),*values)
    if depth==8:
        return bytes(values)
    result=bytearray((len(values)*depth+7)//8)
    for i,v in enumerate(values):
        bit=i*depth
        result[bit//8] |= v << (8-depth-bit%8)
    return bytes(result)

report=[]
for color,depth,channels in matrix:
    for transparent in (False,True):
        if transparent and color in (4,6):
            continue
        w,h=13,11
        maximum=(1<<depth)-1
        # Distinct low bytes at 16-bit and non-byte-aligned low-depth rows.
        def pixel(x,y):
            return [(x*769+y*1237+k*5101+17)&maximum for k in range(channels)]
        key=pixel(0,0)
        def scale(v):
            return (v*255+maximum//2)//maximum
        palette=[(i*29%256,255-i,i*53%256) for i in range(1<<depth)] if color==3 else []
        alphas=[0,73,192][:len(palette)] if transparent and color==3 else []
        png=b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",w,h,depth,color,0,0,0))
        if palette:
            png+=chunk(b"PLTE",bytes(v for rgb in palette for v in rgb))
        if transparent:
            png+=chunk(b"tRNS",bytes(alphas) if palette else struct.pack(">"+"H"*len(key),*key))
        expected=bytearray(struct.pack("<II",w,h))
        for y in range(h):
            row_pixels=[pixel(x,y) for x in range(w)]
            for px in row_pixels:
                if color==3:
                    idx=px[0];r,g,b=palette[idx];a=alphas[idx] if idx<len(alphas) else 255
                elif color in (0,4):
                    r=g=b=scale(px[0]);a=scale(px[1]) if color==4 else 0 if transparent and px==key else 255
                else:
                    r,g,b=map(scale,px[:3]);a=scale(px[3]) if color==6 else 0 if transparent and px==key else 255
                expected.extend((b,g,r,a))
        for adam in (False,True):
            header=bytearray(png)
            # Build IHDR with valid CRC instead of patching compressed bytes.
            header=b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",w,h,depth,color,0,0,int(adam)))+png[33:]
            raw=bytearray()
            bpp=(channels*depth+7)//8
            passes=((0,0,8,8),(4,0,8,8),(0,4,4,8),(2,0,4,4),(0,2,2,4),(1,0,2,2),(0,1,1,2)) if adam else ((0,0,1,1),)
            for pi,(x0,y0,dx,dy) in enumerate(passes):
                xs=list(range(x0,w,dx))
                if not xs:
                    continue
                prev=bytes((len(xs)*channels*depth+7)//8)
                for j,y in enumerate(range(y0,h,dy)):
                    row=packed([v for x in xs for v in pixel(x,y)],depth)
                    f=(pi+j)%5
                    raw.append(f)
                    for i,v in enumerate(row):
                        a=row[i-bpp] if i>=bpp else 0
                        b=prev[i]
                        c=prev[i-bpp] if i>=bpp else 0
                        pred=(0,a,b,(a+b)//2,paeth(a,b,c))[f]
                        raw.append((v-pred)&255)
                    prev=row
            z=zlib.compress(raw,9)
            encoded=header+chunk(b"IDAT",z[:len(z)//2])+chunk(b"IDAT",z[len(z)//2:])+chunk(b"IEND",b"")
            name=f"type{color}-depth{depth}-trns{int(transparent)}-adam{int(adam)}"
            src=out/(name+".png");dest=out/(name+".bgra")
            src.write_bytes(encoded)
            subprocess.run([str(probe),str(src),str(dest)],check=True)
            actual=dest.read_bytes()
            if actual!=expected:
                raise RuntimeError(f"{name} pixel mismatch")
            dest.unlink()
            report.append({"case":name,"width":w,"height":h,"sha256":hashlib.sha256(encoded).hexdigest(),"result":"PASS"})
            print(f"Independent zlib PNG {name}: BGRA exact PASS",flush=True)
assert len(report)==52
(out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
print("Independent zlib PNG color/depth: 52/52 PASS")
