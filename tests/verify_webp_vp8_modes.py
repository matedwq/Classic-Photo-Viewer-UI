"""Independent integer-interval writer and expected macroblock records.
Normative probability constants are read from CPV's transcribed data file;
tree paths and context tracking are independently authored here.
Actual libwebp files qualify structural consumption, not pixel/mode oracle.
"""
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
    match=re.search(r"\b"+name+r"\s*\{([^}]+)\}",tables)
    a=list(map(int,re.findall(r"\d+",match.group(1))))
    assert len(a)==n
    return a
defaults=table("coefficient_defaults",1056)
updates=table("coefficient_updates",1056)
bp=table("subblock_probabilities",900)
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
def encode_path(f,code,nodes,probs):
    for bit,node in zip(code,nodes):f.bit(bit=="1",probs[node])
def y_mode(f,m):
    paths=[("100",[0,1,2]),("101",[0,1,2]),("110",[0,1,3]),("111",[0,1,3]),("0",[0])]
    encode_path(f,*paths[m],[145,156,163,128])
def uv_mode(f,m):
    paths=[("0",[0]),("10",[0,1]),("110",[0,1,2]),("111",[0,1,2])]
    encode_path(f,*paths[m],[142,114,183])
def submode(f,m,a,l):
    paths=[("0",[0]),("10",[0,1]),("110",[0,1,2]),("11100",[0,1,2,3,4]),
           ("11110",[0,1,2,3,6]),("111010",[0,1,2,3,4,5]),("111011",[0,1,2,3,4,5]),
           ("111110",[0,1,2,3,6,7]),("1111110",[0,1,2,3,6,7,8]),("1111111",[0,1,2,3,6,7,8])]
    # RFC tree has LD=11110, VL=111110, HD/HU=1111110/1.
    start=(a*10+l)*9
    encode_path(f,*paths[m],bp[start:start+9])
def riff(p):
    ch=b"VP8 "+struct.pack("<I",len(p))+p+b"\0"*(len(p)%2)
    return b"RIFF"+struct.pack("<I",4+len(ch))+b"WEBP"+ch
def wrap(w,h,control):
    return riff(((len(control)<<5)|16).to_bytes(3,"little")+b"\x9d\x01\x2a"+struct.pack("<HH",w,h)+control+b"\0"*8)
def inspect(name,raw):
    path=out/(name+".webp");path.write_bytes(raw)
    lines=subprocess.check_output([str(probe),str(path)],text=True,timeout=30).splitlines()
    assert path.read_bytes()==raw
    return [list(map(int,line.split())) for line in lines]
report={"synthetic":[],"encoded":[],"malformed":[]}
for case in range(16):
    w,h=33+(case%3)*16,33+(case%2)*16
    mw,mh=(w+15)//16,(h+15)//16
    seg=bool(case&1);skip=bool(case&2);changed=bool(case&4)
    f=Writer()
    f.bit(0);f.bit(0);f.bit(seg)
    sp=[111,77,201]
    if seg:
        f.bit(1);f.bit(0)
        for p in sp:f.bit(1);f.literal(p,8)
    f.bit(0);f.literal(0,6);f.literal(0,3);f.bit(0);f.literal(0,2);f.literal(23,7)
    for _ in range(5):f.bit(0)
    f.bit(0)
    expected=defaults[:]
    for i,p in enumerate(updates):
        modify=changed and (i%31==case or i in (0,1055))
        f.bit(modify,p)
        if modify:
            expected[i]=(i*29+case*17)&255;f.literal(expected[i],8)
    f.bit(skip)
    if skip:f.literal(137,8)
    # A full 4x4 lattice makes edge and macroblock-boundary context explicit.
    grid=[[0]*(mw*4) for _ in range(mh*4)]
    records=[]
    for y in range(mh):
        for x in range(mw):
            i=y*mw+x;segment=(i+case)%4 if seg else 0
            if seg:f.bit(segment>=2,sp[0]);f.bit(segment&1,sp[2 if segment>=2 else 1])
            sk=bool((i+case)&1) if skip else False
            if skip:f.bit(sk,137)
            ym=4 if case>=8 or i%3==0 else (i+case)%4
            uv=(i+case)%4
            y_mode(f,ym)
            blocks=[]
            for sy in range(4):
                for sx in range(4):
                    xx=x*4+sx;yy=y*4+sy
                    m=(i*3+sy*4+sx+case)%10 if ym==4 else (0,2,3,1)[ym]
                    if ym==4:submode(f,m,grid[yy-1][xx] if yy else 0,grid[yy][xx-1] if xx else 0)
                    grid[yy][xx]=m;blocks.append(m)
            uv_mode(f,uv)
            records.append([segment,int(sk),ym,uv]+blocks)
    control=f.finish();name=f"synthetic-{case}"
    got=inspect(name,wrap(w,h,control))
    assert got[0]==[w,h,mw,mh,int(skip),137 if skip else 0],(name,got[0])
    assert got[1]==expected,(name,"coefficient probability update")
    assert got[2:]==records,(name,"macroblock record")
    report["synthetic"].append({"name":name,"macroblocks":len(records)})
    if case==15:
        for cut in (1,2,len(control)//4,len(control)//2):
            path=out/f"trunc-control-{cut}.webp";path.write_bytes(wrap(w,h,control[:cut]))
            q=subprocess.run([str(probe),str(path)],capture_output=True,timeout=30)
            assert q.returncode==1,(cut,q.returncode)
            report["malformed"].append(cut)
lib=C.CDLL(ctypes.util.find_library("webp") or "libwebp.so.7")
lib.WebPEncodeRGB.argtypes=[C.c_void_p,C.c_int,C.c_int,C.c_int,C.c_float,C.POINTER(C.c_void_p)]
lib.WebPEncodeRGB.restype=C.c_size_t
lib.WebPFree.argtypes=[C.c_void_p];lib.WebPFree.restype=None
census=[0]*5;subcensus=[0]*10
for w,h in ((1,1),(1,33),(33,1),(17,19),(65,33),(257,129)):
    for quality in (0,25,75,100):
        for texture in (0,1):
            rgb=bytes(((x*17+y*31+c*73+x*y*13)&255) if texture else (50+c*70) for y in range(h) for x in range(w) for c in range(3))
            buf=C.create_string_buffer(rgb);ptr=C.c_void_p()
            n=lib.WebPEncodeRGB(buf,w,h,w*3,quality,C.byref(ptr));assert n and ptr.value
            try:raw=C.string_at(ptr,n)
            finally:lib.WebPFree(ptr)
            name=f"encoder-{w}x{h}-q{quality}-t{texture}"
            got=inspect(name,raw);mw,mh=(w+15)//16,(h+15)//16
            assert got[0][:4]==[w,h,mw,mh] and len(got[1])==1056 and len(got[2:])==mw*mh
            for mb in got[2:]:
                assert len(mb)==20 and 0<=mb[0]<=3 and mb[1] in (0,1) and 0<=mb[2]<=4 and 0<=mb[3]<=3
                assert all(0<=v<=9 for v in mb[4:])
                census[mb[2]]+=1
                if mb[2]==4:
                    for v in mb[4:]:subcensus[v]+=1
            report["encoded"].append({"name":name,"macroblocks":mw*mh,"sha256":hashlib.sha256(raw).hexdigest()})
assert len(report["synthetic"])==16 and len(report["encoded"])==48 and len(report["malformed"])==4
report["real_luma_census"]=census;report["real_subblock_census"]=subcensus
(out/"report.json").write_text(json.dumps(report,indent=2))
print(f"VP8 keyframe modes: 16/16 analytical records, 48/48 independent encoder structures, 4/4 truncated rejected; real luma {census}, subblock {subcensus} PASS (no pixel decode)")
