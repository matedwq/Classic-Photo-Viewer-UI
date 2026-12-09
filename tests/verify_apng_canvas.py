"""Independent APNG encoder (stdlib zlib) and exact rational BGRA8 canvas oracle.
No optional packages; reference is mathematical, not a third-party APNG decoder.
"""
import fractions
import hashlib
import json
import pathlib
import random
import struct
import subprocess
import sys
import zlib

probe=pathlib.Path(sys.argv[1]).resolve()
out=pathlib.Path(sys.argv[2])
out.mkdir(parents=True,exist_ok=True)
F=fractions.Fraction
def rnd(v):
    return (2*v.numerator+v.denominator)//(2*v.denominator)
def over(s,d):
    # Straight RGBA reference. Fully transparent OVER preserves destination.
    if s[3]==0:
        return d
    sa,da=F(s[3],255),F(d[3],255)
    a=sa+da*(1-sa)
    return tuple(rnd((s[k]*sa+d[k]*da*(1-sa))/a) for k in range(3))+(rnd(a*255),)
def chunk(t,d):
    return struct.pack(">I",len(d))+t+d+struct.pack(">I",zlib.crc32(t+d)&0xffffffff)
def compress(p,w,h):
    return zlib.compress(b"".join(b"\0"+bytes(v for q in p[y*w:(y+1)*w] for v in q) for y in range(h)),9)
def bgra(p):
    return bytes(v for r,g,b,a in p for v in (b,g,r,a))

report=[]
for case in range(12):
    rng=random.Random(20261209+case)
    w,h=9+case%3,7+case%2
    poster=bool(case%2)
    plays=0 if case%3==0 else 3
    n=9
    data=b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",w,h,8,6,0,0,0))+chunk(b"acTL",struct.pack(">II",n,plays))
    if poster:
        # Deliberately unrelated opaque poster: must not initialize animation.
        data+=chunk(b"IDAT",compress([(250,17,231,255)]*(w*h),w,h))
    seq=0
    canvas=[(0,0,0,0)]*(w*h)
    expected=[]
    for i in range(n):
        if i==0 and not poster:
            x=y=0;fw,fh=w,h
        else:
            fw,fh=rng.randint(1,w),rng.randint(1,h)
            x,y=rng.randint(0,w-fw),rng.randint(0,h-fh)
        disp=(i+case)%3
        blend=(i+case//2)%2
        pixels=[(rng.randrange(256),rng.randrange(256),rng.randrange(256),rng.choice((0,1,63,127,128,191,254,255))) for _ in range(fw*fh)]
        data+=chunk(b"fcTL",struct.pack(">IIIIIHHBB",seq,fw,fh,x,y,1+i,100,disp,blend))
        seq+=1
        z=compress(pixels,fw,fh)
        if i==0 and not poster:
            data+=chunk(b"IDAT",z[:len(z)//2])+chunk(b"IDAT",z[len(z)//2:])
        else:
            for part in (z[:len(z)//2],z[len(z)//2:]):
                data+=chunk(b"fdAT",struct.pack(">I",seq)+part);seq+=1
        previous=canvas.copy()
        for yy in range(fh):
            for xx in range(fw):
                j=(y+yy)*w+x+xx
                s=pixels[yy*fw+xx]
                canvas[j]=over(s,canvas[j]) if blend else s
        expected.append(bgra(canvas))
        if disp==1 or (disp==2 and i==0):
            for yy in range(fh):
                for xx in range(fw):
                    canvas[(y+yy)*w+x+xx]=(0,0,0,0)
        elif disp==2:
            canvas=previous
    data+=chunk(b"IEND",b"")
    src=out/f"canvas-{case:02}.png"
    dest=out/f"canvas-{case:02}.bgra"
    src.write_bytes(data)
    subprocess.run([str(probe),str(src),str(dest)],check=True)
    actual=dest.read_bytes()
    reference=struct.pack("<IIII",w,h,n,plays)+b"".join(expected)*2
    if actual!=reference:
        at=next((i for i,(a,b) in enumerate(zip(actual,reference)) if a!=b),min(len(actual),len(reference)))
        raise RuntimeError(f"APNG case {case} differs at byte {at}: actual={actual[at:at+4].hex()} expected={reference[at:at+4].hex()}")
    dest.unlink()
    report.append({"case":case,"poster":poster,"plays":plays,"frames":n,"cycles":2,"sha256":hashlib.sha256(data).hexdigest(),"result":"PASS"})
    print(f"Independent APNG rational canvas {case}: {n*2}/{n*2} exact PASS",flush=True)
(out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
print("Independent APNG rational canvas: 12/12 files, 216/216 full canvases exact PASS")
