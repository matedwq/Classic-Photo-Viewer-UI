"""Independent complete HEIF positive corpus oracle.
Read actual container item graph, not fixture generator expectations or native parser.
Two independent HEVC decoders; no color-converted libheif data as raw reference.
"""
import hashlib
import json
from fractions import Fraction
import verify_hevc_raw_triangulation as raw

build,out=raw.build,raw.out
def prop(props,t,required=False):
    found=[p for k,p in props if k==t]
    assert len(found)<=1 and (not required or found),(t,len(found))
    return found[0] if found else None

def refs(b):
    a,z=raw.one(list(raw.boxes(b)),b"meta")
    rr=[(x,y) for t,x,y in raw.boxes(b,a+4,z) if t==b"iref"]
    if not rr:return []
    assert len(rr)==1
    a,z=rr[0];v=b[a];assert v in (0,1)
    n=2 if v==0 else 4
    out=[]
    for t,p,end in raw.boxes(b,a+4,z):
        source=raw.num(b,p,n);p+=n
        count=raw.num(b,p,2);p+=2
        assert count and p+count*n==end
        out.append((t,source,[raw.num(b,p+j*n,n) for j in range(count)]))
    return out

def spatial(props):
    p=prop(props,b"ispe",True);assert len(p)==12 and p[:4]==bytes(4)
    w,h=raw.num(p,4,4),raw.num(p,8,4)
    assert 0<w<=2048 and 0<h<=2048
    return w,h

def pixi(props,d,mono):
    p=prop(props,b"pixi")
    if p is not None:
        n=1 if mono else 3
        assert p==bytes(4)+bytes([n]+[d]*n)

def config(stream,props,parent):
    # Read independent FFmpeg decoded frame metadata, no native VUI.
    tmp=out/"reference-color.hevc";tmp.write_bytes(stream)
    import os,subprocess
    env=dict(os.environ);env.pop("CPV_TEST_SKIP_SAO",None)
    q=subprocess.run([str(raw.reference),str(tmp),"color"],env=env,capture_output=True,text=True,timeout=90,check=True)
    m=[list(map(int,l.split()[1:])) for l in q.stdout.splitlines() if l.startswith("COLOR ")]
    assert len(m)==1 and len(m[0])==6
    matrix,rng,loc,prim,trc,d=m[0]
    assert rng in (0,1,2) and loc in range(7) and d in (8,10)
    p=prop(props,b"colr");q=prop(parent,b"colr")
    if p is not None and q is not None:assert p==q
    p=p if p is not None else q
    if p is not None:
        assert len(p)==11 and p[:4]==b"nclx"
        pp,tt,mm=[raw.num(p,i,2) for i in (4,6,8)]
        for x,y in ((matrix,mm),(prim,pp),(trc,tt)):assert x==2 or y==2 or x==y
        matrix=mm if mm!=2 else matrix
        prim=pp if pp!=2 else prim
        trc=tt if tt!=2 else trc
        full=bool(p[10]&128)
        assert not rng or full==(rng==2)
    else:full=rng==2
    return (matrix,int(full),max(0,loc-1),prim,trc),d

def transform(values,w,h,props):
    raster=[[tuple(values[4*(y*w+x):4*(y*w+x+1)]) for x in range(w)] for y in range(h)]
    ops=[]
    for t,p in props:
        if t==b"clap":
            assert len(p)==32
            v=[int.from_bytes(p[i:i+4],"big",signed=i in (16,24)) for i in range(0,32,4)]
            cw,ch=Fraction(v[0],v[1]),Fraction(v[2],v[3])
            x=Fraction(len(raster[0])-cw,2)+Fraction(v[4],v[5])
            y=Fraction(len(raster)-ch,2)+Fraction(v[6],v[7])
            assert all(z.denominator==1 for z in (cw,ch,x,y))
            cw,ch,x,y=map(int,(cw,ch,x,y))
            assert cw>0 and ch>0 and 0<=x<=len(raster[0])-cw and 0<=y<=len(raster)-ch
            raster=[line[x:x+cw] for line in raster[y:y+ch]]
            ops.append(["clap",cw,ch,x,y])
        elif t==b"irot":
            assert len(p)==1 and p[0]<4
            for _ in range(p[0]):raster=[list(line) for line in zip(*raster)][::-1]
            ops.append(["irot",p[0]])
        elif t==b"imir":
            assert len(p)==1 and p[0]<2
            raster=[line[::-1] for line in raster] if p[0] else raster[::-1]
            ops.append(["imir",p[0]])
    return len(raster[0]),len(raster),[x for line in raster for pixel in line for x in pixel],ops

def expected(b,exact=False):
    primary,_,rootprops=raw.extract(b,raw_parts=True)
    relations=refs(b);cache={};graphs=[]
    def coded(i,mono,parent):
        key=(i,mono,tuple(parent))
        if key in cache:return cache[key]
        _,_,props=raw.extract(b,i,raw_parts=True)
        assert prop(props,b"hvcC",True) and not any(t==b"dimg" and source==i for t,source,_ in relations)
        _,stream=raw.extract(b,i)
        f=raw.ffmpeg(stream,out/"reference-item.hevc",mono)
        d,p=raw.de265(stream,mono)
        assert raw.diff(f,p) is None,("independent raw codec mismatch",i,raw.diff(f,p))
        assert f[0][:2]==spatial(props)
        pixi(props,d,mono)
        cfg=None
        if not mono:
            cfg,rd=config(stream,props,parent);assert rd==d
        cache[key]=(f,d,cfg,props)
        return cache[key]
    def layer(i,mono):
        _,payload,props=raw.extract(b,i,raw_parts=True)
        w,h=spatial(props)
        if prop(props,b"hvcC") is not None:
            p,d,cfg,_=coded(i,mono,[])
            graphs.append(dict(root=i,kind="direct",opacity=mono,tiles=[i],size=[w,h]))
            return p,d,cfg,props
        assert len(payload) in (8,12) and payload[0]==0 and payload[1] in (0,1)
        n=4 if payload[1] else 2
        assert len(payload)==4+2*n
        rows,cols=payload[2]+1,payload[3]+1
        assert (raw.num(payload,4,n),raw.num(payload,4+n,n))==(w,h)
        edges=[ids for t,source,ids in relations if t==b"dimg" and source==i]
        assert len(edges)==1 and len(edges[0])==rows*cols<=4096
        ids=edges[0];assert i not in ids
        tiles=[coded(j,mono,props) for j in ids]
        tw,th=tiles[0][0][0][:2];d,cfg=tiles[0][1:3]
        assert (cols-1)*tw<w<=cols*tw and (rows-1)*th<h<=rows*th
        for p,dd,cc,pr in tiles:
            assert p[0][:2]==(tw,th) and (dd,cc)==(d,cfg)
            assert not any(t in (b"clap",b"irot",b"imir") for t,_ in pr)
        pixi(props,d,mono)
        composed={}
        for c in tiles[0][0]:
            scale=2 if c else 1
            pw,ph=(w+scale-1)//scale,(h+scale-1)//scale
            sw,sh=tiles[0][0][c][:2]
            assert all(t[0][c][:2]==(sw,sh) for t in tiles)
            scan=[]
            for r in range(rows):
                for y in range(sh):
                    if len(scan)>=ph:break
                    line=[]
                    for k in range(cols):
                        plane=tiles[r*cols+k][0][c][2]
                        line.extend(plane[y*sw:(y+1)*sw])
                    scan.append(line[:pw])
            assert len(scan)==ph and all(len(line)==pw for line in scan)
            composed[c]=(pw,ph,[x for line in scan for x in line])
        graphs.append(dict(root=i,kind="grid",opacity=mono,tiles=ids,size=[w,h],grid=[rows,cols]))
        return composed,d,cfg,props
    p,d,cfg,props=layer(primary,False)
    w,h=p[0][:2]
    values=raw.bgra(p,d,*cfg[:3],exact,*cfg[3:])
    aid=raw.alpha_item(b,primary)
    if aid is not None:
        a,ad,_,ap=layer(aid,True)
        assert prop(ap,b"auxC",True)[4:] in (b"urn:mpeg:hevc:2015:auxid:1\0",b"urn:mpeg:mpegB:cicp:systems:auxiliary:alpha\0")
        assert not any(t in (b"clap",b"irot",b"imir") for t,_ in ap)
        assert a[0][:2]==(w,h)
        maximum=(1<<ad)-1
        values[3::4]=[(v*255+maximum//2)//maximum for v in a[0][2]]
    width,height,values,ops=transform(values,w,h,props)
    return width,height,values,dict(primary=primary,alpha=aid,graphs=graphs,transforms=ops,config=cfg,
        decoded_items=len(cache),codec_samples=sum(sum(len(v) for _,_,v in p.values()) for p,d,c,pr in cache.values()))

if __name__=="__main__":
    rows=[]
    def save(status):
        groups={}
        for row in rows:
            g=groups.setdefault(row["group"],dict(cases=0,passed=0,pixels=0,codec_samples=0))
            g["cases"]+=1
            if row["status"]=="PASS":
                g["passed"]+=1;g["pixels"]+=row["pixels"];g["codec_samples"]+=row["codec_samples"]
        (out/"report.json").write_text(json.dumps(dict(status=status,groups=groups,cases=rows),indent=2))
    def check(group,path,digest):
        b=path.read_bytes();row=dict(group=group,file=path.name,sha256=hashlib.sha256(b).hexdigest(),status="FAIL")
        try:
            if digest is not None:assert row["sha256"]==digest
            w,h,want,info=expected(b)
            row.update(info)
            aw,ah,got=raw.raster(path)
            row["expected_size"]=[w,h];row["actual_size"]=[aw,ah]
            assert (aw,ah)==(w,h)
            if got!=want:
                w,h,want,info=expected(b,True)
            assert len(got)==len(want)==w*h*4
            row["different_bytes"]=sum(a!=b for a,b in zip(got,want))
            if row["different_bytes"]:
                j=next(i for i,(a,b) in enumerate(zip(got,want)) if a!=b)
                row["first_difference"]=[j//4%w,j//4//w,j%4,got[j],want[j]]
            assert row["different_bytes"]==0,"exact final BGRA mismatch"
            row["native_raster_sha256"]=hashlib.sha256(bytes(got)).hexdigest()
            row["expected_raster_sha256"]=hashlib.sha256(bytes(want)).hexdigest()
            row["pixels"]=w*h;row["status"]="PASS"
        except Exception as e:row["error"]=repr(e)
        row["unchanged"]=path.read_bytes()==b
        if not row["unchanged"]:row["status"]="FAIL"
        rows.append(row);save("IN_PROGRESS");print("HEIF independent graph:",json.dumps(row),flush=True)
    for folder,group,count in (("heif-real","encoder-original",24),("heif-real-extended","encoder-original",24),("heif-color-active","known-colour-direct",24),("heif-direct","oriented-direct",48),("heif-grid","flat-grid",12),("heif-alpha","alpha-graph",24)):
        entries=json.loads((build/folder/"report.json").read_text())
        if isinstance(entries,dict):
            entries=[e for e in entries["items"] if e["expected_exit"]==0 and e["case"]!="original"]
        assert len(entries)==count and all(e["status"]=="PASS" for e in entries)
        for e in entries:
            name=e["file"] if "file" in e else e["name"]+".heic"
            check(group,build/folder/name,e.get("sha256"))
    ok=len(rows)==156 and all(r["status"]=="PASS" for r in rows)
    save("PASS" if ok else "FAIL")
    print("HEIF independent complete graph:",sum(r["status"]=="PASS" for r in rows),"/156", "PASS" if ok else "FAIL",flush=True)
    if not ok:raise SystemExit(1)
