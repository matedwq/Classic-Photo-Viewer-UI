"""Straight alpha integration from real independently decoded HEVC color/mono NALs.
Repackage only container metadata; preserve compressed bytes. FFmpeg provides
reference samples; Python composes native planes and applies raw opacity.
"""
import hashlib
import json
import os
import pathlib
import subprocess
import sys
from fractions import Fraction
from heif_direct_main10 import box,be,full
from hevc_color_reference import bgra
native,reference,items,graph,base,sao,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:])
out.mkdir(parents=True,exist_ok=True)
def run(exe,*args):
    q=subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=90)
    if q.returncode:
        raise RuntimeError(f"{exe.name} exit={q.returncode}: {q.stderr[-1800:]}")
    return q
def readbe(b,p,n):
    assert p>=0 and n<=len(b)-p
    return int.from_bytes(b[p:p+n],"big")
def plane(parts):
    c,w,h,*v=map(int,parts)
    assert c in (0,1,2) and w>0 and h>0 and len(v)==w*h
    return c,(w,h,v)


def reference_data(path):
    env=dict(os.environ);env.pop("CPV_TEST_SKIP_SAO",None)
    q=subprocess.run([str(reference),str(path),"color"],env=env,capture_output=True,text=True,timeout=90)
    if q.returncode:raise RuntimeError(f"reference exit={q.returncode}: {q.stderr[-1800:]}")
    result={};frames=0;meta=None
    for line in q.stdout.splitlines():
        tag,*p=line.split()
        if tag=="FRAMES":assert p==["1"];frames+=1
        elif tag=="COLOR":
            assert meta is None;meta=list(map(int,p));assert len(meta)==6
        elif tag=="PLANE":
            c,v=plane(p);assert c not in result;result[c]=v
        else:raise AssertionError(tag)
    assert frames==1 and 0 in result and meta is not None
    matrix,rng,location,prim,trc,depth=meta
    assert rng in (0,1,2) and location in range(7)
    return result,[matrix,int(rng==2),max(0,location-1),prim,trc],depth

def extract(directory,name,item_id):
    manifest=json.loads((directory/"report.json").read_text())
    e=next(e for e in manifest if e["name"]==name)
    path=directory/(name+".heic");raw=path.read_bytes()
    assert e["status"]=="PASS" and hashlib.sha256(raw).hexdigest()==e["sha256"]
    il=[list(map(int,l.split())) for l in run(items,path).stdout.splitlines()]
    gl=[list(map(int,l.split())) for l in run(graph,path).stdout.splitlines()]
    _,np,na,_=gl[0];props=gl[1:1+np];assoc=gl[1+np:1+np+na]
    a=next(a for a in il[1:] if a[0]==item_id)
    _,typ,hidden,located,method,total,n,*ext=a
    assert typ==int.from_bytes(b"hvc1","big") and located and len(ext)==2*n
    hvp=[props[j-1] for i,j,ess in assoc if i==item_id and j and props[j-1][0]==int.from_bytes(b"hvcC","big")]
    assert len(hvp)==1
    _,_,_,off,size=hvp[0];hv=raw[off:off+size]
    sample=b"".join(raw[o:o+n] for o,n in zip(ext[::2],ext[1::2]))
    assert len(sample)==total
    pos=23;units=[]
    for _ in range(hv[22]):
        count=readbe(hv,pos+1,2);pos+=3
        for _ in range(count):
            n=readbe(hv,pos,2);pos+=2;units.append(hv[pos:pos+n]);pos+=n
    assert pos==len(hv)
    pos=0;lb=(hv[21]&3)+1
    while pos<len(sample):
        n=readbe(sample,pos,lb);pos+=lb;assert 2<=n<=len(sample)-pos
        units.append(sample[pos:pos+n]);pos+=n
    stream=b"".join(b"\0\0\0\1"+u for u in units)
    tmp=out/"reference-input.hevc";tmp.write_bytes(stream)
    p,c,d=reference_data(tmp)
    w,h,_=p[0]
    chroma=hv[16]&3
    assert chroma in (0,1) and d==8+(hv[17]&7)
    if chroma==0:p={0:p[0]}
    else:assert set(p)=={0,1,2}
    assert path.read_bytes()==raw
    return dict(hv=hv,sample=sample,w=w,h=h,depth=d,chroma=chroma,planes=p,config=c)
def ispe(w,h):return box(b"ispe",full()+be(w,4)+be(h,4))
def pixi(d,ch):return box(b"pixi",full()+bytes([3,d,d,d] if ch else [1,d]))
def auxc(typ,extra=b""):return box(b"auxC",full()+typ.encode()+b"\0"+extra)
URN=("urn:mpeg:hevc:2015:auxid:1","urn:mpeg:mpegB:cicp:systems:auxiliary:alpha")
def make_file(color,opacity,cgrid,agrid,w,h,turn=0,mode="",urn=URN[0]):
    # IDs 1 master, 2 auxiliary; tile IDs start at3.
    # Each entry holds actual payload and ordered property boxes.
    entries={};refs=[];nextid=3
    def direct(id,t,extras,hidden):
        entries[id]=(b"hvc1",t["sample"],[box(b"hvcC",t["hv"]),ispe(t["w"],t["h"]),pixi(t["depth"],t["chroma"]),*extras],hidden)
    def root(id,tiles,usegrid,extras,hidden,sw,sh):
        nonlocal nextid
        if not usegrid:
            direct(id,tiles[0],extras,hidden);return
        n=1 if len(tiles)==1 else 2
        assert len(tiles)==n*n
        g=bytes([0,1,n-1,n-1])+be(sw,4)+be(sh,4)
        entries[id]=(b"grid",g,[ispe(sw,sh),pixi(tiles[0]["depth"],tiles[0]["chroma"]),*extras],hidden)
        ids=[]
        for t in tiles:
            ids.append(nextid);direct(nextid,t,[],True);nextid+=1
        refs.append((b"dimg",id,ids))
    extras=[box(b"irot",bytes([turn]))] if turn else []
    root(1,color,cgrid,extras,False,w,h)
    if opacity is not None:
        ae=[] if mode=="missing-auxC" else [auxc("urn:unknown" if mode=="unknown" else urn,b"x" if mode=="subtype" else b"")]
        if mode=="duplicate-auxC":ae.append(auxc(urn))
        if mode=="alpha-transform":ae.append(box(b"imir",b"\0"))
        if mode=="wrong-geometry":
            # A one-tile grid can expose smaller valid visible dimensions.
            agrid=True
        root(2,opacity,agrid,ae,True,w-1 if mode=="wrong-geometry" else w,h)
        refs.append((b"auxl",2,[1,1] if mode=="shared" else [1]))
        if mode=="prem":refs.append((b"prem",1,[2]))
        if mode=="duplicate-auxl":refs.append((b"auxl",2,[1]))
        if mode=="cycle":refs.append((b"auxl",1,[2]))
    info=[];properties=[];associations=[];payload=b""
    for id,(typ,data,props,hidden) in sorted(entries.items()):
        info.append(box(b"infe",full(2,int(hidden))+be(id,2)+be(0,2)+typ+b"\0"))
        ix=len(properties)+1;properties.extend(props)
        # Use essential flags for all except pixel info. All indices bounded.
        flags=[128|j for j in range(ix,len(properties)+1)]
        assert len(properties)<128
        associations.append(be(id,2)+bytes([len(flags),*flags]))
        payload+=data
    iprp=box(b"iprp",box(b"ipco",b"".join(properties))+box(b"ipma",full()+be(len(entries),4)+b"".join(associations)))
    ir=box(b"iref",full()+b"".join(box(t,be(i,2)+be(len(to),2)+b"".join(be(x,2) for x in to)) for t,i,to in refs)) if refs else b""
    ft=box(b"ftyp",b"heic"+be(0,4)+b"mif1heic")
    hdlr=box(b"hdlr",full()+be(0,4)+b"pict"+bytes(12)+b"\0")
    pitm=box(b"pitm",full()+be(1,2))
    inf=box(b"iinf",full()+be(len(info),2)+b"".join(info))
    def meta(offset):
        loc=b""
        for id,(_,data,_,_) in sorted(entries.items()):
            loc+=be(id,2)+be(0,2)+be(1,2)+be(offset,4)+be(len(data),4)
            offset+=len(data)
        return box(b"meta",full()+hdlr+pitm+box(b"iloc",full()+b"\x44\x00"+be(len(entries),2)+loc)+inf+iprp+ir)
    return ft+meta(len(ft)+len(meta(0))+8)+box(b"mdat",payload)
def assemble(tiles,w,h):
    n=1 if len(tiles)==1 else 2
    p={}
    for c in tiles[0]["planes"]:
        tw,th,_=tiles[0]["planes"][c];scale=2 if c else 1
        pw,ph=(w+scale-1)//scale,(h+scale-1)//scale
        rows=[]
        for r in range(n):
            for y in range(th):
                rows.append([v for t in tiles[r*n:r*n+n] for v in t["planes"][c][2][y*tw:(y+1)*tw]])
        p[c]=(pw,ph,[v for row in rows[:ph] for v in row[:pw]])
    return p
def expected(color,opacity,w,h,turn):
    p=assemble(color,w,h)
    v=bgra(p,color[0]["depth"],*color[0]["config"][:3],True)
    if opacity is not None:
        a=assemble(opacity,w,h)[0][2]
        maximum=(1<<opacity[0]["depth"])-1
        assert len(a)==w*h and min(a)<max(a)
        for i,x in enumerate(a):v[4*i+3]=int(Fraction(x*255,maximum)+Fraction(1,2))
    raster=[[v[4*(y*w+x):4*(y*w+x+1)] for x in range(w)] for y in range(h)]
    for _ in range(turn):raster=[list(row) for row in zip(*raster)][::-1]
    return [len(raster[0]),len(raster),*[x for row in raster for pixel in row for x in pixel]]
rows=[];positive=negative=pixels=0;coverage=set();nonopaque=0
def save(status):
    (out/"report.json").write_text(json.dumps(dict(status=status,positive=positive,negative=negative,pixels=pixels,nonopaque=nonopaque,depth_pairs=sorted(coverage),items=rows),indent=2))
color={};opacity={}
for d in (8,10):
    color[d]=[extract(sao,f"64x64-d{d}-qp{q}-p{p}",1) for q,p in ((22,2),(32,3),(42,4),(32,2))]
    opacity[d]=[extract(base,f"64x64-d{d}-a1-p{p}",2) for p in (0,1)]
    assert all(t["chroma"]==1 and t["depth"]==d and (t["w"],t["h"])==(64,64) for t in color[d])
    assert all(t["chroma"]==0 and t["depth"]==d and (t["w"],t["h"])==(64,64) for t in opacity[d])
    assert len({t["sample"] for t in opacity[d]})==2
for cd in (8,10):
    for ad in (8,10):
        c=color[cd];a=opacity[ad];ag=[a[1],a[0],a[0],a[1]]
        cases=[
            ("direct-direct",c[:1],a[:1],False,False,64,64,0,"",0),
            ("direct-grid",c[:1],a[1:],False,True,64,64,1,"",0),
            ("grid-direct",c[:1],a[1:],True,False,64,64,3,"",0),
            ("grid-grid",c,ag,True,True,125,127,1,"",0),
            ("opaque-direct",c[:1],None,False,False,64,64,0,"",0),
            ("opaque-grid",c,None,True,False,125,127,0,"",0),
            ("unknown",c[:1],a[:1],False,False,64,64,0,"unknown",3),
            ("subtype",c[:1],a[:1],False,False,64,64,0,"subtype",3),
            ("missing-auxC",c[:1],a[:1],False,False,64,64,0,"missing-auxC",1),
            ("duplicate-auxC",c[:1],a[:1],False,False,64,64,0,"duplicate-auxC",1),
            ("prem",c[:1],a[:1],False,False,64,64,0,"prem",3),
            ("duplicate-auxl",c[:1],a[:1],False,False,64,64,0,"duplicate-auxl",1),
            ("cycle",c[:1],a[:1],False,False,64,64,0,"cycle",1),
            ("shared",c[:1],a[:1],False,False,64,64,0,"shared",3),
            ("wrong-geometry",c[:1],a[:1],False,False,64,64,0,"wrong-geometry",3),
            ("alpha-transform",c[:1],a[:1],False,False,64,64,0,"alpha-transform",3),
            ("nonmono",c[:1],c[:1],False,False,64,64,0,"",3)]
        for name,ct,at,cg,ag_flag,w,h,turn,mode,code in cases:
            path=out/f"c{cd}-a{ad}-{name}.heic"
            raw=make_file(ct,at,cg,ag_flag,w,h,turn,mode,URN[(cd!=ad)]);path.write_bytes(raw)
            row=dict(file=path.name,case=name,expected_exit=code,status="FAIL",sha256=hashlib.sha256(raw).hexdigest())
            try:
                q=subprocess.run([str(native),str(path)],text=True,capture_output=True,timeout=90)
                row["exit"]=q.returncode
                assert q.returncode==code,q.stderr[-1200:]
                if code==0:
                    want=expected(ct,at,w,h,turn)
                    actual=list(map(int,q.stdout.split()))
                    if actual!=want:
                        row["first_difference"]=next((i for i,(x,y) in enumerate(zip(actual,want)) if x!=y),None)
                        raise AssertionError("alpha BGRA mismatch")
                    if at is not None:
                        a_values=want[5::4];n=sum(v!=255 for v in a_values)
                        assert n>0 and len(set(a_values))>1
                        nonopaque+=n;coverage.add((cd,ad))
                    positive+=1;pixels+=w*h
                else:
                    assert not q.stdout.strip() and q.stderr.strip();negative+=1
                assert path.read_bytes()==raw
                row["status"]="PASS"
            except Exception as e:row["error"]=str(e)
            rows.append(row);print("HEIF alpha:",row,flush=True);save("IN_PROGRESS")
status="PASS" if positive==24 and negative==44 and len(coverage)==4 and nonopaque>0 and all(r["status"]=="PASS" for r in rows) else "FAIL"
save(status)
print(f"HEIF independent alpha integration: {positive}/24 positive / {negative}/44 negative / {pixels} pixels / {nonopaque} nonopaque / 4 depth pairs {status}",flush=True)
if status!="PASS":raise SystemExit(1)
