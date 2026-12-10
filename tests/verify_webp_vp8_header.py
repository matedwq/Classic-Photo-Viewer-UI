"""RFC 6386 control-prefix tests with exact integer interval writer,
plus actual independent libwebp lossy outputs. No pixel decode claim."""
import ctypes as C
import ctypes.util
import hashlib
import json
import pathlib
import struct
import subprocess
import sys
probe=pathlib.Path(sys.argv[1]).resolve()
out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
class Writer:
    # Arbitrary-precision absolute interval origin, independent of byte carry logic.
    def __init__(self):self.low=0;self.span=255;self.shifts=0
    def bit(self,v,p=128):
        split=1+((self.span-1)*p//256)
        if v:self.low+=split;self.span-=split
        else:self.span=split
        while self.span<128:self.low*=2;self.span*=2;self.shifts+=1
    def literal(self,v,n):
        for i in range(n-1,-1,-1):self.bit((v>>i)&1)
    def optional(self,v,n):
        self.bit(v is not None)
        if v is not None:self.literal(abs(v),n);self.bit(v<0)
    def finish(self):
        n=self.shifts+8;pad=(-n)%8
        return (self.low<<pad).to_bytes((n+pad)//8,"big")+b"\0"*4
def riff(payload):
    chunk=b"VP8 "+struct.pack("<I",len(payload))+payload+b"\0"*(len(payload)%2)
    return b"RIFF"+struct.pack("<I",4+len(chunk))+b"WEBP"+chunk
def payload(w,h,version,control,sizes):
    tag=(len(control)<<5)|16|(version<<1)
    return tag.to_bytes(3,"little")+b"\x9d\x01\x2a"+struct.pack("<HH",w,h)+control+b"".join(n.to_bytes(3,"little") for n in sizes[:-1])+b"".join(bytes([i])*n for i,n in enumerate(sizes))
def inspect(name,raw):
    path=out/(name+".webp");path.write_bytes(raw)
    lines=subprocess.check_output([str(probe),str(path)],text=True,timeout=20).splitlines()
    assert path.read_bytes()==raw
    return [list(map(int,line.split())) for line in lines]
report={"synthetic":[],"encoded":[],"malformed":[]}
for version in range(4):
    for log in range(4):
        for full in (False,True):
            w,h=31+version,17+log
            f=Writer();f.bit(0);f.bit(full);f.bit(full)
            sq=[-127,0,127,None] if full else [None]*4
            sf=[63,-63,None,0] if full else [None]*4
            probs=[0,128,255] if full else [255]*3
            rd=[-63,1,None,0] if full else [None]*4
            md=[63,None,-17,4] if full else [None]*4
            qd=[-15,15,0,None,-1] if full else [None]*5
            if full:
                f.bit(1);f.bit(1);f.bit(version&1)
                for v in sq:f.optional(v,7)
                for v in sf:f.optional(v,6)
                for v in probs:f.bit(1);f.literal(v,8)
            f.bit(full);f.literal(63 if full else 0,6);f.literal(7 if full else 0,3);f.bit(full)
            if full:
                f.bit(1)
                for v in rd+md:f.optional(v,6)
            f.literal(log,2);f.literal(127 if full else 0,7)
            for v in qd:f.optional(v,4)
            f.bit(full)
            control=f.finish();sizes=[i+1 for i in range(1<<log)]
            raw=riff(payload(w,h,version,control,sizes))
            name=f"synthetic-v{version}-p{1<<log}-full{int(full)}"
            got=inspect(name,raw)
            wanted=[w,h,version,0,0,0,int(full),int(full),int(full),int(full),version&1 if full else 0,int(full),63 if full else 0,7 if full else 0,int(full),int(full),127 if full else 0,int(full),len(control),len(sizes)]
            assert got[0]==wanted,(name,got[0],wanted)
            assert got[1:7]==[[v or 0 for v in x] for x in (sq,sf,probs,rd,md,qd)],(name,got)
            at=10+len(control)+3*(len(sizes)-1)
            for g,n in zip(got[7:],sizes):
                assert g==[at,n],(name,g,at,n)
                at+=n
            report["synthetic"].append(name)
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
            got=inspect(name,raw);assert got[0][:2]==[w,h]
            assert got[0][-1] in (1,2,4,8)
            p=12
            while raw[p:p+4]!=b"VP8 ":
                z=struct.unpack_from("<I",raw,p+4)[0];p+=8+z+(z&1)
                assert p+8<=len(raw)
            size=struct.unpack_from("<I",raw,p+4)[0]
            part=got[7:];assert len(part)==got[0][-1]
            assert part[0][0]==10+got[0][-2]+3*(len(part)-1)
            assert all(a[0]+a[1]==b[0] for a,b in zip(part,part[1:]))
            assert part[-1][0]+part[-1][1]==size
            report["encoded"].append({"name":name,"header":got[0],"sha256":hashlib.sha256(raw).hexdigest()})
# Explicit malformed partition table, partition length and truncated control stream.
f=Writer()
for v in (0,0,0,0):f.bit(v)
f.literal(0,6);f.literal(0,3);f.bit(0);f.literal(3,2);f.literal(0,7)
for _ in range(6):f.bit(0)
control=f.finish();valid=payload(17,19,0,control,[1]*8)
cases=[valid[:10+len(control)+i] for i in range(21)]
bad=bytearray(valid);bad[10+len(control):13+len(control)]=b"\xff"*3;cases.append(bytes(bad))
for i,p in enumerate(cases):
    path=out/f"bad-{i}.webp";path.write_bytes(riff(p))
    q=subprocess.run([str(probe),str(path)],capture_output=True,timeout=20)
    assert q.returncode==1,(i,q.returncode,q.stdout)
    report["malformed"].append(i)
assert len(report["synthetic"])==32 and len(report["encoded"])==48 and len(report["malformed"])==22
(out/"report.json").write_text(json.dumps(report,indent=2))
print("VP8 control prefix: 32/32 analytical headers, 48/48 independent encoder structures, 22/22 malformed rejected PASS (no pixel decode)")
