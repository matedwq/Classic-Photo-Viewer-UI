"""Independent row/column model for HEIF geometry and raw opacity operations."""
import json
import pathlib
import random
import subprocess
import sys
from fractions import Fraction
native,out=map(pathlib.Path,sys.argv[1:])
out.mkdir(parents=True,exist_ok=True)
rng=random.Random(0x48454946)
rows=[];expected=[];groups={}
def raster(w,h):return [[tuple(rng.randrange(256) for _ in range(4)) for x in range(w)] for y in range(h)]
def flat(p):return [v for row in p for pixel in row for v in pixel]
def arg(p):return [len(p[0]),len(p),*flat(p)]
def add(op,args,p,key):
    i=len(rows);rows.append([i,op,*args]);expected.append([i,*arg(p)])
    groups[key]=groups.get(key,0)+1
for w,h in ((1,1),(1,7),(8,1),(3,5),(6,4),(7,7),(16,9),(17,18)):
    for r in range(4):
        for m in (0,1):
            for order in (0,1):
                p=raster(w,h)
                ops=[(0,r),(1,m)]
                if order:ops.reverse()
                q=p
                for t,v in ops:
                    if t==0:
                        for _ in range(v):q=[list(row) for row in zip(*q)][::-1]
                    elif v==0:q=q[::-1]
                    else:q=[row[::-1] for row in q]
                add(0,[2,*arg(p),*[n for pair in ops for n in pair]],q,"ordered_orientation")
for _ in range(128):
    w,h=rng.randint(1,24),rng.randint(1,24)
    p=raster(w,h);cw,ch=rng.randint(1,w),rng.randint(1,h)
    x,y=rng.randint(0,w-cw),rng.randint(0,h-ch)
    dx=Fraction(2*x-w+cw,2);dy=Fraction(2*y-h+ch,2)
    d=rng.randint(1,7)
    add(1,[cw*d,d,ch*d,d,dx.numerator,dx.denominator,dy.numerator,dy.denominator,*arg(p)],
        [row[x:x+cw] for row in p[y:y+ch]],"integral_clap")
for i in range(128):
    nr,nc=rng.randint(1,4),rng.randint(1,4);tw,th=rng.randint(1,12),rng.randint(1,12)
    w,h=nc*tw-rng.randrange(tw),nr*th-rng.randrange(th)
    tiles=[raster(tw,th) for _ in range(nr*nc)]
    n=4 if i%2 else 2
    payload=[0,int(n==4),nr-1,nc-1,*w.to_bytes(n,"big"),*h.to_bytes(n,"big")]
    full=[]
    for r in range(nr):
        for y in range(th):full.append([pixel for c in range(nc) for pixel in tiles[r*nc+c][y]])
    add(2,[len(payload),*payload,*[v for tile in tiles for v in arg(tile)]],
        [row[:w] for row in full[:h]],f"grid_{n*8}")
for depth in (8,10):
    maximum=(1<<depth)-1
    for _ in range(64):
        w,h=rng.randint(1,24),rng.randint(1,24);p=raster(w,h)
        a=[rng.randrange(maximum+1) for _ in range(w*h)]
        a[0]=0;a[-1]=maximum
        q=[[p[y][x][:3]+(int(Fraction(a[y*w+x]*255,maximum)+Fraction(1,2)),)
            for x in range(w)] for y in range(h)]
        add(3,[depth,*arg(p),*a],q,f"alpha_{depth}")
payload="".join(" ".join(map(str,r))+"\n" for r in rows)
q=subprocess.run([str(native.resolve())],input=payload,text=True,capture_output=True,timeout=90,check=True)
actual=[list(map(int,l.split())) for l in q.stdout.splitlines()]
assert len(actual)==len(expected)
bad=[]
for i,(a,b) in enumerate(zip(actual,expected)):
    if a!=b:
        j=next((j for j,(x,y) in enumerate(zip(a,b)) if x!=y),None)
        bad.append(dict(id=i,operation=rows[i][1],first_difference=j,native=a[:12],reference=b[:12]))
status="PASS" if len(rows)==512 and len(groups)==6 and not bad else "FAIL"
(out/"report.json").write_text(json.dumps(dict(status=status,vectors=len(rows),bytes=sum(len(v)-3 for v in expected),groups=groups,failed=len(bad),first_mismatches=bad[:32]),indent=2))
print(f"HEIF independent raster operations: {len(rows)-len(bad)}/{len(rows)} vectors / {sum(len(v)-3 for v in expected)} bytes / {len(groups)} groups / {len(bad)} failed {status}",flush=True)
if status!="PASS":raise SystemExit(1)
