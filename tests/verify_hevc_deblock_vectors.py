"""Compare independent FFmpeg scalar deblocking kernels on canonical edge patches."""
import json,pathlib,random,subprocess,sys
native,reference,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:4])
out.mkdir(parents=True,exist_ok=True)
rng=random.Random(26512)
vectors=[]
for depth in (8,10):
    maximum=(1<<depth)-1;scale=1<<(depth-8)
    for comp in range(3):
        for orient in (0,1):
            for case in range(512):
                pattern=case%8
                beta=rng.randint(0,64);tc=[rng.randint(0,24) for _ in range(2)]
                pp=[rng.randrange(2) for _ in range(2)];pq=[rng.randrange(2) for _ in range(2)]
                if case<16:
                    beta=64;tc=[24,24];pp=[0,0];pq=[0,0]
                if pattern==0:v=[rng.randint(0,maximum) for _ in range(64)]
                elif pattern==1:v=[(100 if i%8<4 else 104)*scale for i in range(64)]
                elif pattern==2:v=[(80 if i%8<4 else 100)*scale+rng.randint(-2,2)*scale for i in range(64)]
                elif pattern==3:
                    center=rng.randint(0,maximum)
                    v=[max(0,min(maximum,center+(i%8-4)*scale+rng.randint(-3,3)*scale)) for i in range(64)]
                elif pattern==4:v=[maximum if i%8<4 else 0 for i in range(64)]
                elif pattern==5:v=[rng.choice((0,1,maximum-1,maximum)) for _ in range(64)]
                elif pattern==6:
                    center=rng.randint(0,maximum)
                    v=[center]*64
                else:
                    center=rng.randint(0,maximum)
                    v=[max(0,min(maximum,center+rng.randint(-8,8)*scale+(i%8>=4)*8*scale)) for i in range(64)]
                vectors.append(([depth,comp,orient,beta,*tc,*pp,*pq],v))
assert len(vectors)==6144
payload="".join(" ".join(map(str,[i,*meta,*v]))+"\n" for i,(meta,v) in enumerate(vectors))
def execute(exe):
    q=subprocess.run([str(exe)],input=payload,capture_output=True,text=True,timeout=120)
    assert q.returncode==0,(str(exe),q.returncode,q.stderr[-2000:])
    rows=q.stdout.splitlines();assert len(rows)==len(vectors)
    return rows
def parse(line,id,depth):
    a=list(map(int,line.split()))
    assert len(a)==65 and a[0]==id and all(0<=x<(1<<depth) for x in a[1:])
    return a[1:]
a=execute(native);b=execute(reference)
hist={};errors=[];samples=passed=changed=0
for i,(meta,v) in enumerate(vectors):
    depth,comp,orient=meta[:3]
    aa=parse(a[i],i,depth);bb=parse(b[i],i,depth)
    key=f"{depth}-bit/{comp}/{'horizontal' if orient else 'vertical'}"
    h=hist.setdefault(key,{"vectors":0,"samples":0,"changed":0,"failed":0})
    h["vectors"]+=1;h["samples"]+=64;samples+=64
    if bb!=v:changed+=1;h["changed"]+=1
    if aa==bb:passed+=1;continue
    h["failed"]+=1
    j=next(k for k,(x,y) in enumerate(zip(aa,bb)) if x!=y)
    row={"id":i,"meta":meta,"input":v,"sample":j,"native":aa[j],"reference":bb[j]}
    errors.append(row)
    if len(errors)<=20:print(row,flush=True)
status="PASS" if passed==6144 and samples==393216 and not errors and len(hist)==12 and all(h["changed"]>0 for h in hist.values()) else "FAIL"
(out/"report.json").write_text(json.dumps({"status":status,"vectors":len(vectors),"passed":passed,"samples":samples,"changed":changed,"failed":len(errors),"coverage":hist,"mismatches":errors},indent=2))
print(f"HEVC independent deblock kernels: {passed}/{len(vectors)} vectors / {samples} samples / {changed} changed patches / {len(hist)} combinations / {len(errors)} failed {status}",flush=True)
if status!="PASS":raise SystemExit(1)
