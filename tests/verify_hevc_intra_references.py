"""Reference substitution and filtering, synthetic masks plus real FFmpeg pre/post-filter traces."""
import hashlib
import json
import pathlib
import random
import subprocess
import sys
native,reference,scope,items,graph,base,extended,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:9])
out.mkdir(parents=True,exist_ok=True)
def run(exe,*args):
    q=subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=90)
    if q.returncode:
        raise RuntimeError(f"{exe.name} exit={q.returncode}: {q.stderr[-1800:]}")
    return q
def be(b,p,n):
    assert p>=0 and n<=len(b)-p
    return int.from_bytes(b[p:p+n],"big")
def annexb(path,raw):
    il=[list(map(int,l.split())) for l in run(items,path).stdout.splitlines()]
    gl=[list(map(int,l.split())) for l in run(graph,path).stdout.splitlines()]
    primary,np,na,nr=gl[0];props=gl[1:1+np];assoc=gl[1+np:1+np+na]
    assert primary==il[0][0]
    result={}
    for id,t,hidden,located,method,total,n,*ext in il[1:]:
        if t!=int.from_bytes(b"hvc1","big"):continue
        assert located and len(ext)==2*n
        selected=[props[j-1] for i,j,e in assoc if i==id and j and props[j-1][0]==int.from_bytes(b"hvcC","big")]
        assert len(selected)==1
        _,off,size,p,l=selected[0];hv=raw[p:p+l];lb=(hv[21]&3)+1
        pos=23;units=[]
        for _ in range(hv[22]):
            num=be(hv,pos+1,2);pos+=3
            for _ in range(num):
                n=be(hv,pos,2);pos+=2;assert 2<=n<=len(hv)-pos
                units.append(hv[pos:pos+n]);pos+=n
        assert pos==len(hv)
        sample=b"".join(raw[o:o+s] for o,s in zip(ext[::2],ext[1::2]));assert len(sample)==total
        pos=0
        while pos<len(sample):
            n=be(sample,pos,lb);pos+=lb;assert 2<=n<=len(sample)-pos
            units.append(sample[pos:pos+n]);pos+=n
        result[id]=b"".join(b"\0\0\0\1"+u for u in units)
    return result


def oracle(meta,raw):
    depth,log,comp,mode,strong,disabled=meta
    n=1<<log;m=2*n;maximum=(1<<depth)-1
    assert len(raw)==4*n+1 and all(-1<=v<=maximum for v in raw)
    available=[i for i,v in enumerate(raw) if v>=0]
    # Independent positional search: closest preceding available boundary
    # position, or first available position if none precedes.
    edge=[raw[max((j for j in available if j<=i),default=available[0])] if available
          else 1<<(depth-1) for i in range(len(raw))]
    eligible=not disabled and comp==0 and log>2 and mode!=1 and min(abs(mode-10),abs(mode-26))>(7,1,0)[log-3]
    if not eligible:return 0,edge
    a,c,z=edge[0],edge[m],edge[-1]
    if strong and log==5 and max(abs(a+c-2*edge[n]),abs(c+z-2*edge[3*n]))<(1<<(depth-5)):
        # Interpolate each half from its endpoints, rounded independently.
        halves=[]
        for start,end in ((a,c),(c,z)):
            halves.append([(start*(m-i)+end*i+n)//m for i in range(m)])
        return 2,halves[0]+halves[1]+[z]
    return 1,[a]+[(x+2*y+z+2)//4 for x,y,z in zip(edge,edge[1:],edge[2:])]+[z]
def native_batch(cases):
    payload="".join(" ".join(map(str,[i,*meta,*edge]))+"\n" for i,(meta,edge) in enumerate(cases))
    q=subprocess.run([str(native)],input=payload,text=True,capture_output=True,timeout=180)
    assert q.returncode==0,(q.returncode,q.stderr[-1000:])
    rows=q.stdout.splitlines();assert len(rows)==len(cases)
    results=[]
    for i,line in enumerate(rows):
        v=list(map(int,line.split()));meta,edge=cases[i]
        assert len(v)==len(edge)+2 and v[0]==i and v[1] in (0,1,2)
        assert all(0<=x<(1<<meta[0]) for x in v[2:])
        results.append((v[1],v[2:]))
    return results
rng=random.Random(265112)
cases=[]
for depth in (8,10):
    maximum=(1<<depth)-1
    for log in range(2,6):
        n=1<<log;m=2*n
        # 32 masks of bottom-left, left, corner, top, top-right groups.
        for mask in range(32):
            groups=[n,n,1,n,n]
            edge=[rng.randint(0,maximum) if mask&(1<<j) else -1 for j,length in enumerate(groups) for _ in range(length)]
            cases.append(((depth,log,0,1,0,0),edge))
        for pos in range(4*n+1):
            edge=[-1]*(4*n+1);edge[pos]=rng.randint(0,maximum)
            cases.append(((depth,log,0,1,0,0),edge))
        for _ in range(128):
            edge=[rng.randint(0,maximum) if rng.randrange(4)==0 else -1 for _ in range(4*n+1)]
            cases.append(((depth,log,0,1,0,0),edge))
        for comp in range(3):
            for mode in range(35):
                for strong in (0,1):
                    for disabled in (0,1):
                        # Constant, linear, curvature just below/equal threshold,
                        # high-frequency and random edges.
                        center=maximum//2
                        smooth=[center+(i-m)//2 for i in range(4*n+1)]
                        below=smooth.copy();below[n]+=(1<<(depth-6))-1
                        equal=smooth.copy();equal[n]+=1<<(depth-6)
                        for edge in ([center]*(4*n+1),smooth,below,equal,
                                     [maximum*(i%2) for i in range(4*n+1)],
                                     [rng.randint(0,maximum) for _ in range(4*n+1)]):
                            cases.append(((depth,log,comp,mode,strong,disabled),edge))
assert len(cases)==21928
stats={"synthetic_vectors":len(cases),"synthetic_samples":0,"synthetic_filter_histogram":{},
       "files":0,"items":0,"deferred":0,"real_vectors":0,"real_samples":0,
       "real_filter_histogram":{},"failed":0,"mismatches":[]}
def save(status):
    (out/"report.json").write_text(json.dumps({"status":status,**stats},indent=2))
def mismatch(row):
    stats["failed"]+=1
    if len(stats["mismatches"])<100:stats["mismatches"].append(row)
    if stats["failed"]<=20:print(row,flush=True)
def record_filter(hist,kind):
    name=("none","weak","strong")[kind];hist[name]=hist.get(name,0)+1
legacy={"items":0,"vectors":0,"samples":0,"histogram":{}}
stats["legacy"]=legacy
actual=native_batch(cases)
for i,((meta,edge),got) in enumerate(zip(cases,actual)):
    want=oracle(meta,edge);stats["synthetic_samples"]+=len(edge)
    record_filter(stats["synthetic_filter_histogram"],want[0])
    if got!=want:mismatch({"type":"synthetic","id":i,"meta":meta,"input":edge,"native":got,"expected":want})
assert set(stats["synthetic_filter_histogram"])=={"none","weak","strong"}
save("IN_PROGRESS")
def traces(text):
    before=[];after=[]
    for line in text.splitlines():
        if not line.startswith(("CPVE ","CPVF ")):continue
        tag,*v=line.split();v=list(map(int,v));meta=tuple(v[:8]);depth,log,comp,mode,strong,disabled,x,y=meta
        assert depth in (8,10) and 2<=log<=5 and 0<=comp<=2 and 0<=mode<=34
        assert strong in (0,1) and disabled in (0,1) and min(x,y)>=0
        edge=v[8:];assert len(edge)==(4<<log)+1 and all(0<=z<(1<<depth) for z in edge)
        (before if tag=="CPVE" else after).append((meta,edge))
    assert before and len(before)==len(after)
    assert [m for m,e in before]==[m for m,e in after]
    return before,after
for directory in (base,extended):
    manifest=json.loads((directory/"report.json").read_text())
    assert len(manifest)==24 and all(x["status"]=="PASS" for x in manifest)
    for entry in manifest:
        p=directory/(entry["name"]+".heic");raw=p.read_bytes();stats["files"]+=1
        try:
            assert hashlib.sha256(raw).hexdigest()==entry["sha256"]
            streams=annexb(p,raw)
            chosen=set();skipped=set()
            for line in run(scope,"heif",p).stdout.splitlines():
                id,tag,*fields=line.split();id=int(id)
                if tag=="SLICE":chosen.add(id)
                elif tag=="SKIP":skipped.add(id)
                else:raise AssertionError(line)
            assert chosen.isdisjoint(skipped) and chosen|skipped==set(streams)
            stats["deferred"]+=len(skipped)
            for id in sorted(chosen):
                stats["items"]+=1
                old_cohort=not ("-d10-" in p.name and id==1)
                if old_cohort:legacy["items"]+=1
                sample=out/"reference-input.hevc";sample.write_bytes(streams[id])
                q=run(reference,sample);assert q.stdout.strip()=="FRAMES 1"
                before,after=traces(q.stderr)
                batch=[(meta[:6],edge) for meta,edge in before]
                native_results=native_batch(batch)
                for i,((meta,edge),(_,expected),got) in enumerate(zip(before,after,native_results)):
                    kind=oracle(meta[:6],edge)[0]
                    stats["real_vectors"]+=1;stats["real_samples"]+=len(edge)
                    record_filter(stats["real_filter_histogram"],kind)
                    if old_cohort:
                        legacy["vectors"]+=1;legacy["samples"]+=len(edge)
                        record_filter(legacy["histogram"],kind)
                    if got!=(kind,expected):mismatch({"type":"real","file":p.name,"item":id,"meta":meta,"input":edge,"native":got,"reference":expected})
            assert p.read_bytes()==raw
        except Exception as e:mismatch({"type":"file","file":p.name,"error":str(e)})
        save("IN_PROGRESS")
status="PASS" if (stats["files"],stats["items"],stats["deferred"],stats["failed"])==(48,72,0,0) and (stats["real_vectors"],stats["real_samples"])==(34589,978653) and stats["real_filter_histogram"]=={"strong":124,"none":31988,"weak":2477} and legacy=={"items":48,"vectors":25205,"samples":681781,"histogram":{"strong":48,"none":23614,"weak":1543}} and stats["synthetic_samples"]==1352328 and stats["synthetic_filter_histogram"]=={"none":20392,"weak":1280,"strong":256} else "FAIL"
save(status)
print(f"HEVC intra reference preparation: {stats['synthetic_vectors']} synthetic vectors / {stats['synthetic_samples']} samples / {stats['synthetic_filter_histogram']}; {stats['items']} real items / {stats['real_vectors']} reference blocks / {stats['real_samples']} samples / {stats['real_filter_histogram']} / {stats['failed']} failed / {stats['deferred']} deferred {status}",flush=True)
if status!="PASS":raise SystemExit(1)
