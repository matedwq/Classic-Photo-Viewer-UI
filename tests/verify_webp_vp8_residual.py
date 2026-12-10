"""Analytical coefficient writer and real libwebp structural residual census."""
import ctypes as C
import ctypes.util
import hashlib
import json
import pathlib
import re
import struct
import subprocess
import sys
probe=pathlib.Path(sys.argv[1]).resolve()
out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
tables=(pathlib.Path(__file__).resolve().parents[1]/"src/webp_vp8_tables.hpp").read_text()
def table(name,n):
    a=list(map(int,re.findall(r"\d+",re.search(r"\b"+name+r"\s*\{([^}]+)\}",tables).group(1))))
    assert len(a)==n;return a
defaults=table("coefficient_defaults",1056);updates=table("coefficient_updates",1056)
dc=table("dc_quant",128);ac=table("ac_quant",128)
class Writer:
    def __init__(self):self.low=0;self.span=255;self.shifts=0
    def bit(self,v,p=128):
        split=1+(self.span-1)*p//256
        if v:self.low+=split;self.span-=split
        else:self.span=split
        while self.span<128:self.low*=2;self.span*=2;self.shifts+=1
    def literal(self,v,n):
        for i in range(n-1,-1,-1):self.bit((v>>i)&1)
    def finish(self):
        n=self.shifts+8;pad=(-n)%8
        return (self.low<<pad).to_bytes((n+pad)//8,"big")+b"\0"*4
def riff(p):
    ch=b"VP8 "+struct.pack("<I",len(p))+p+b"\0"*(len(p)%2)
    return b"RIFF"+struct.pack("<I",4+len(ch))+b"WEBP"+ch
def wrap(w,h,ctrl,parts):
    return riff(((len(ctrl)<<5)|16).to_bytes(3,"little")+b"\x9d\x01\x2a"+struct.pack("<HH",w,h)+ctrl+b"".join(len(p).to_bytes(3,"little") for p in parts[:-1])+b"".join(parts))
bands=[0,1,2,3,6,4,5,6,6,6,6,6,6,6,6,7]
zig=[0,1,4,8,5,2,3,6,9,12,13,10,7,11,14,15]
bases=[5,7,11,19,35,67]
extra=[[159],[165,145],[173,148,140],[176,155,140,135],[180,157,141,134,130],[254,254,243,230,196,177,153,140,133,130,129]]
# Explicit token paths with root branch omitted following a zero token.
paths=[("10",[0,1]),("110",[0,1,2]),("11100",[0,1,2,3,4]),("111010",[0,1,2,3,4,5]),("111011",[0,1,2,3,4,5]),
       ("111100",[0,1,2,3,6,7]),("111101",[0,1,2,3,6,7]),("1111100",[0,1,2,3,6,8,9]),("1111101",[0,1,2,3,6,8,9]),("1111110",[0,1,2,3,6,8,10]),("1111111",[0,1,2,3,6,8,10])]
def coefficients(f,values,typ,ctx,first,probs):
    prevzero=False
    last=max((i for i,v in enumerate(values) if v),default=-1)
    for i in range(first,16):
        p=probs[((typ*8+bands[i])*3+ctx)*11:((typ*8+bands[i])*3+ctx)*11+11]
        if i>last:f.bit(0,p[0]);break
        mag=abs(values[i]);cat=-1
        if mag<=4:token=mag
        else:
            cat=max(j for j,v in enumerate(bases) if v<=mag);token=5+cat
        code,nodes=paths[token]
        for c,node in zip(code[prevzero:],nodes[prevzero:]):f.bit(c=="1",p[node])
        if cat>=0:
            bits=mag-bases[cat]
            for j,pr in enumerate(extra[cat]):f.bit((bits>>(len(extra[cat])-1-j))&1,pr)
        if mag:f.bit(values[i]<0)
        ctx=min(2,mag);prevzero=mag==0
    raster=[0]*16
    for i,v in enumerate(values):raster[zig[i]]=v
    return raster
report={"synthetic":[],"encoded":[],"malformed":[]}
def run(name,raw):
    file=out/(name+".webp");file.write_bytes(raw)
    dest=out/"residual.tmp"
    if dest.exists():dest.unlink()
    q=subprocess.run([str(probe),str(file),str(dest)],capture_output=True,text=True,timeout=30)
    assert q.returncode==0,(name,q.stderr)
    data=dest.read_bytes();dest.unlink()
    assert file.read_bytes()==raw
    assert len(data)%4==0
    return list(struct.unpack("<"+"i"*(len(data)//4),data))
def matrix(q):
    return [dc[q],ac[q],2*dc[q],max(8,ac[q]*155//100),dc[min(q,117)],ac[q]]
mags=[1,2,3,4,5,6,7,10,11,18,19,34,35,66,67,2114]
for case in range(16):
    log=case%4;mw,mh=3,9;w,h=35,129
    q=[0,17,63,127][case//4]
    ctrl=Writer()
    for _ in range(3):ctrl.bit(0)
    ctrl.bit(0);ctrl.literal(0,6);ctrl.literal(0,3);ctrl.bit(0);ctrl.literal(log,2);ctrl.literal(q,7)
    for _ in range(6):ctrl.bit(0)
    # Retain nonuniform default probabilities in half the fixtures.
    probs=defaults[:] if case<8 else [128]*1056
    for i,p in enumerate(updates):
        change=case>=8
        ctrl.bit(change,p)
        if change:ctrl.literal(128,8)
    ctrl.bit(1);ctrl.literal(173,8)
    parts=[Writer() for _ in range(1<<log)]
    # Whole grids independently track nonzero adjacency, with separate persistent Y2.
    grids=[[[False]*(mw*n) for _ in range(mh*n)] for n in (4,2,2)]
    y2above=[False]*mw;expected=[w,h,mw,mh]+matrix(q)*4
    for my in range(mh):
        y2left=False
        for mx in range(mw):
            i=my*mw+mx;skip=i%7==3;has_y2=i%3!=1
            ctrl.bit(skip,173)
            if has_y2:
                for c,p in zip("100",[145,156,163]):ctrl.bit(c=="1",p)
            else:
                ctrl.bit(0,145)
                # All B_DC (above and left are always DC).
                bp=table("subblock_probabilities",900)[0]
                for _ in range(16):ctrl.bit(0,bp)
            ctrl.bit(0,142)
            blocks=[[0]*16 for _ in range(25)]
            f=parts[my%len(parts)]
            def vals(k,first):
                a=[0]*16
                if not skip and (i+k+case)%5:
                    a[first+(i+k)% (16-first)]=mags[(i+k+case)%16]*(-1 if (i+k)&1 else 1)
                    if k%4==0:a[15]=mags[(k+case+7)%16]
                return a
            if has_y2:
                v=vals(0,0)
                if not skip:blocks[0]=coefficients(f,v,1,int(y2left)+int(y2above[mx]),0,probs)
                y2left=y2above[mx]=any(v)
            for plane,(n,start) in enumerate(((4,1),(2,17),(2,21))):
                grid=grids[plane]
                typ=2 if plane else 0 if has_y2 else 3
                first=int(plane==0 and has_y2)
                for sy in range(n):
                    for sx in range(n):
                        yy=my*n+sy;xx=mx*n+sx;k=start+sy*n+sx
                        v=vals(k,first)
                        ctx=int(grid[yy-1][xx] if yy else False)+int(grid[yy][xx-1] if xx else False)
                        if not skip:blocks[k]=coefficients(f,v,typ,ctx,first,probs)
                        grid[yy][xx]=any(v)
            expected.append(int(has_y2))
            mat=matrix(q)
            for k,block in enumerate(blocks):
                d,a=mat[2:4] if k==0 else mat[:2] if k<17 else mat[4:6]
                expected+=block+[v*(d if j==0 else a) for j,v in enumerate(block)]
    partbytes=[p.finish() for p in parts];control=ctrl.finish()
    raw=wrap(w,h,control,partbytes);name=f"synthetic-{case}"
    got=run(name,raw)
    assert got==expected,(name,next((i for i,(a,b) in enumerate(zip(got,expected)) if a!=b),-1))
    report["synthetic"].append({"name":name,"macroblocks":mw*mh,"partitions":len(parts)})
    if case in (0,1,2,3):
        path=out/f"missing-tokens-{case}.webp";path.write_bytes(wrap(w,h,control,[b""]*len(parts)))
        dest=out/"invalid.tmp"
        if dest.exists():dest.unlink()
        q=subprocess.run([str(probe),str(path),str(dest)],capture_output=True,timeout=30)
        assert q.returncode==1 and not dest.exists()
        report["malformed"].append(case)
lib=C.CDLL(ctypes.util.find_library("webp") or "libwebp.so.7")
lib.WebPEncodeRGB.argtypes=[C.c_void_p,C.c_int,C.c_int,C.c_int,C.c_float,C.POINTER(C.c_void_p)]
lib.WebPEncodeRGB.restype=C.c_size_t
lib.WebPFree.argtypes=[C.c_void_p];lib.WebPFree.restype=None
for w,h in ((1,1),(1,33),(33,1),(17,19),(65,33),(257,129)):
    for quality in (0,25,75,100):
        for texture in (0,1):
            rgb=bytes(((x*17+y*31+c*73+x*y*13)&255) if texture else (50+c*70) for y in range(h) for x in range(w) for c in range(3))
            buf=C.create_string_buffer(rgb);ptr=C.c_void_p()
            n=lib.WebPEncodeRGB(buf,w,h,w*3,quality,C.byref(ptr));assert n and ptr.value
            try:raw=C.string_at(ptr,n)
            finally:lib.WebPFree(ptr)
            name=f"encoder-{w}x{h}-q{quality}-t{texture}"
            got=run(name,raw);mw,mh=(w+15)//16,(h+15)//16
            assert got[:4]==[w,h,mw,mh] and len(got)==28+mw*mh*801
            report["encoded"].append({"name":name,"macroblocks":mw*mh,"sha256":hashlib.sha256(raw).hexdigest()})
assert len(report["synthetic"])==16 and len(report["encoded"])==48 and len(report["malformed"])==4
(out/"report.json").write_text(json.dumps(report,indent=2))
print("VP8 residual: 16/16 analytical frames exact coefficients/dequant, 48/48 independent encoder structural decode, 4/4 missing partitions rejected PASS")
