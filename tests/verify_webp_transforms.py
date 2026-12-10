"""Independent libwebp/analytical qualification of four inverse VP8L transforms."""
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
lib=C.CDLL(ctypes.util.find_library("webp") or "libwebp.so.7")
lib.WebPDecodeBGRA.argtypes=[C.c_void_p,C.c_size_t,C.POINTER(C.c_int),C.POINTER(C.c_int)]
lib.WebPDecodeBGRA.restype=C.c_void_p
lib.WebPFree.argtypes=[C.c_void_p];lib.WebPFree.restype=None
class Writer:
    def __init__(self,w,h):
        self.data=bytearray();self.pos=0
        self.bits(w-1,14);self.bits(h-1,14);self.bits(1,1);self.bits(0,3)
    def bits(self,v,n):
        for i in range(n):
            if self.pos%8==0:self.data.append(0)
            self.data[-1]|=((v>>i)&1)<<(self.pos%8);self.pos+=1
    def tree(self,alphabet):
        # Canonical length 8 for each literal 0..255, zero for unused symbols.
        # Code-length alphabet {0,8}; order index 11 is symbol 8.
        self.bits(0,1);self.bits(8,4)
        for i in range(12):self.bits(int(i in (2,11)),3)
        self.bits(0,1)
        for i in range(alphabet):self.bits(i<256,1)
    def single(self,s):
        self.bits(1,1);self.bits(0,1);self.bits(s>1,1);self.bits(s,8 if s>1 else 1)
    def image(self,pixels,main=False):
        self.bits(0,1)
        if main:self.bits(0,1)
        for a in (280,256,256,256):self.tree(a)
        self.single(0)
        for b,g,r,a in pixels:
            for v in (g,r,b,a):
                self.bits(int(f"{v:08b}"[::-1],2),8)
    def transform(self,t):self.bits(1,1);self.bits(t,2)
    def end(self,pixels):self.bits(0,1);self.image(pixels,True)
    def riff(self):
        p=b"\x2f"+self.data
        c=b"VP8L"+struct.pack("<I",len(p))+p+b"\0"*(len(p)%2)
        return b"RIFF"+struct.pack("<I",len(c)+4)+b"WEBP"+c
report=[]
def check(name,w,h,f,pixels):
    raw=f.riff();path=out/(name+".webp");path.write_bytes(raw)
    expected=bytes(v for p in pixels for v in p)
    buf=C.create_string_buffer(raw);x=C.c_int();y=C.c_int()
    ptr=lib.WebPDecodeBGRA(buf,len(raw),C.byref(x),C.byref(y))
    assert ptr and (x.value,y.value)==(w,h),(name,"reference decode")
    try:ref=C.string_at(ptr,w*h*4)
    finally:lib.WebPFree(ptr)
    assert ref==expected,(name,"analytical reference mismatch")
    target=out/"decoded.tmp"
    subprocess.run([str(probe),str(path),str(target)],check=True,timeout=30)
    assert target.read_bytes()==struct.pack("<II",w,h)+ref,(name,"native mismatch")
    target.unlink()
    digest=hashlib.sha256(raw).hexdigest()
    assert hashlib.sha256(path.read_bytes()).hexdigest()==digest
    report.append({"file":path.name,"sha256":digest,"bgra_sha256":hashlib.sha256(ref).hexdigest()})
def source(w,h,seed=0):
    return [tuple((x*(17+k*29)+y*(61-k*9)+x*y*13+seed*(k+1)+k*67)&255 for k in range(4))
            for y in range(h) for x in range(w)]
def sub(a,b):return tuple((x-y)&255 for x,y in zip(a,b))
def avg(a,b):return tuple((x+y)//2 for x,y in zip(a,b))
def clamp(x):return min(255,max(0,x))
def prediction(m,l,t,tl,tr):
    if m==0:return (0,0,0,255)
    if m in (1,2,3,4):return (l,t,tr,tl)[m-1]
    if m==5:return avg(avg(l,tr),t)
    if m==6:return avg(l,tl)
    if m==7:return avg(l,t)
    if m==8:return avg(tl,t)
    if m==9:return avg(t,tr)
    if m==10:return avg(avg(l,tl),avg(t,tr))
    if m==11:
        est=[a+b-c for a,b,c in zip(l,t,tl)]
        return l if sum(abs(a-b) for a,b in zip(est,l))<sum(abs(a-b) for a,b in zip(est,t)) else t
    if m==12:return tuple(clamp(a+b-c) for a,b,c in zip(l,t,tl))
    if m==13:return tuple(clamp(a+int((a-b)/2)) for a,b in zip(avg(l,t),tl))
    raise ValueError(m)
def pred(f,p,w,h,block_bits,modes):
    f.transform(0);f.bits(block_bits-2,3)
    f.image([(0,m,0,255) for m in modes])
    mw=(w+(1<<block_bits)-1)>>block_bits
    residual=[]
    for y in range(h):
        for x in range(w):
            i=y*w+x
            if not x and not y:q=(0,0,0,255)
            elif not y:q=p[i-1]
            elif not x:q=p[i-w]
            else:q=prediction(modes[(y>>block_bits)*mw+(x>>block_bits)],
                              p[i-1],p[i-w],p[i-w-1],p[i-w+1] if x+1<w else p[y*w])
            residual.append(sub(p[i],q))
    return residual
def green(f,p):
    f.transform(2)
    return [((b-g)&255,g,(r-g)&255,a) for b,g,r,a in p]
def signed(v):return v if v<128 else v-256
def color(f,p,w,h,bits,coeff):
    f.transform(1);f.bits(bits-2,3);f.image(coeff)
    mw=(w+(1<<bits)-1)>>bits
    res=[]
    for i,(b,g,r,a) in enumerate(p):
        gr,gb,rb,_=coeff[((i//w)>>bits)*mw+((i%w)>>bits)]
        res.append(((b-signed(gb)*signed(g)//32-signed(rb)*signed(r)//32)&255,
                    g,(r-signed(gr)*signed(g)//32)&255,a))
    return res
for mode in range(14):
    for w,h in ((9,7),(1,11),(11,1)):
        p=source(w,h,mode);f=Writer(w,h)
        modes=[mode]*(((w+3)//4)*((h+3)//4))
        f.end(pred(f,p,w,h,2,modes))
        check(f"predictor-{mode}-{w}x{h}",w,h,f,p)
for bits in (2,3,5,9):
    w,h=19,13;p=source(w,h,bits);f=Writer(w,h)
    size=(((w+(1<<bits)-1)>>bits)*((h+(1<<bits)-1)>>bits))
    modes=[(i*7+3)%14 for i in range(size)]
    f.end(pred(f,p,w,h,bits,modes))
    check(f"predictor-mixed-{bits}",w,h,f,p)
for coeff in ((0,0,0,255),(32,64,96,255),(255,128,129,255),(127,17,201,255)):
    w,h=9,7;p=source(w,h,coeff[0]);f=Writer(w,h)
    f.end(color(f,p,w,h,2,[coeff]*6))
    check("color-"+str(coeff[0]),w,h,f,p)
for w,h in ((1,1),(9,7),(23,11)):
    p=source(w,h);f=Writer(w,h);f.end(green(f,p))
    check(f"subtract-green-{w}x{h}",w,h,f,p)
def palette(f,w,h,colors,indices):
    f.transform(3);f.bits(len(colors)-1,8)
    f.image([colors[0]]+[sub(colors[i],colors[i-1]) for i in range(1,len(colors))])
    bundle=8 if len(colors)<=2 else 4 if len(colors)<=4 else 2 if len(colors)<=16 else 1
    n=8//bundle;res=[]
    for y in range(h):
        for x in range(0,w,bundle):
            value=sum(indices[y*w+j]<<((j-x)*n) for j in range(x,min(x+bundle,w)))
            res.append((0,value,0,255))
    return (w+bundle-1)//bundle,res
for count in (1,2,3,4,5,16,17,255,256):
    w,h=19,5;colors=[((i*17)&255,(i*41)&255,i,(i*67)&255) for i in range(count)]
    indices=[(x+3*y)%count for y in range(h) for x in range(w)]
    if count in (1,3,5,17,255):indices[-1]=count # representable absent index -> transparent
    p=[colors[i] if i<count else (0,0,0,0) for i in indices]
    f=Writer(w,h);_,res=palette(f,w,h,colors,indices);f.end(res)
    check(f"palette-{count}",w,h,f,p)
# Noncommuting transforms, reverse order, signed coefficients, mixed block modes.
for order in ((0,1,2),(2,0,1),(1,2,0)):
    w,h=13,9;p=source(w,h,7);f=Writer(w,h);res=p
    for m in order:
        if m==0:res=pred(f,res,w,h,2,[i%14 for i in range(12)])
        elif m==1:res=color(f,res,w,h,2,[(i*19%256,255-i*11,i*29%256,255) for i in range(12)])
        else:res=green(f,res)
    f.end(res);check("order-"+"".join(map(str,order)),w,h,f,p)
# Palette first, subsequent predictor uses the reduced width.
w,h=19,7;colors=[(19,81,27,0),(33,77,99,128),(72,26,48,255)]
indices=[(x+y)%3 for y in range(h) for x in range(w)]
p=[colors[i] for i in indices];f=Writer(w,h);rw,res=palette(f,w,h,colors,indices)
f.end(pred(f,res,rw,h,2,[3,7,11,13]))
check("palette-then-predictor",w,h,f,p)
assert len(report)==66,len(report)
(out/"report.json").write_text(json.dumps(report,indent=2))
print("VP8L independent transform oracle: 66/66 exact BGRA, all 14 predictors, signed color, green, palette and reverse order PASS")
