"""Build real flat HEIF grids using unchanged previously qualified x265 NALs.
Independent FFmpeg YUV tiles, row/column composition, global H.273 conversion.
Test fixtures only; no production code or native parser reused by oracle.
"""
import hashlib
import json
import os
import pathlib
import subprocess
import sys
from heif_direct_main10 import box,be,full
from hevc_color_reference import bgra
native,reference,corpus,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:])
out.mkdir(parents=True,exist_ok=True)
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

def boxes(raw):
    pos=0
    while pos<len(raw):
        n=int.from_bytes(raw[pos:pos+4],"big")
        assert n>=8 and pos+n<=len(raw)
        yield raw[pos+4:pos+8],raw[pos+8:pos+n]
        pos+=n
    assert pos==len(raw)
def get(raw,typ):
    matches=[v for t,v in boxes(raw) if t==typ]
    assert len(matches)==1
    return matches[0]
def direct_parts(raw):
    m=get(raw,b"meta")
    assert m[:4]==full()
    hv=get(get(get(m[4:],b"iprp"),b"ipco"),b"hvcC")
    sample=get(raw,b"mdat")
    pos=23;units=[]
    for _ in range(hv[22]):
        count=int.from_bytes(hv[pos+1:pos+3],"big");pos+=3
        for _ in range(count):
            n=int.from_bytes(hv[pos:pos+2],"big");pos+=2
            units.append(hv[pos:pos+n]);pos+=n
    assert pos==len(hv)
    pos=0;lb=(hv[21]&3)+1
    while pos<len(sample):
        n=int.from_bytes(sample[pos:pos+lb],"big");pos+=lb
        units.append(sample[pos:pos+n]);pos+=n
    assert pos==len(sample)
    return hv,sample,b"".join(b"\0\0\0\1"+u for u in units)
def ispe(w,h):return box(b"ispe",full()+be(w,4)+be(h,4))
def pixi(depth):return box(b"pixi",full()+bytes([3,depth,depth,depth]))
def make_grid(tiles,w,h,depth,targets,wide=False,idat=False,props=(),mode=""):
    """tiles: (hvcC, sample, width,height), ids 2..; grid id1."""
    n=4 if wide else 2
    grid=bytes([0,int(wide),1,1])+be(w,n)+be(h,n)
    if mode=="short-payload":grid=grid[:-1]
    sizes=(w+1,h) if mode=="wrong-ispe" else (w,h)
    properties=[ispe(*sizes),pixi(depth),*props]
    flags=[0x81,2]+[128+i for i in range(3,len(properties)+1)]
    associations=[(1,flags)]
    info=[box(b"infe",full(2)+be(1,2)+be(0,2)+b"grid\0")]
    for id,(hv,sample,tw,th) in enumerate(tiles,2):
        typ=b"grid" if mode=="nested" and id==2 else b"hvc1"
        info.append(box(b"infe",full(2,1)+be(id,2)+be(0,2)+typ+b"\0"))
        if mode=="bad-tile-size" and id==2:tw-=2
        ix=len(properties)+1
        properties.extend((box(b"hvcC",hv),ispe(tw,th),pixi(depth)))
        associations.append((id,[128|ix,128|(ix+1),ix+2]))
    if mode=="unknown-essential":
        properties.append(box(b"zzzz",b"unknown"))
        associations[0][1].append(128|len(properties))
    ipma=box(b"ipma",full()+be(len(associations),4)+b"".join(be(id,2)+bytes([len(a),*a]) for id,a in associations))
    iprp=box(b"iprp",box(b"ipco",b"".join(properties))+ipma)
    def ref(typ,source,to):
        return box(typ,be(source,2)+be(len(to),2)+b"".join(be(t,2) for t in to))
    refs=b"" if mode=="missing-dimg" else ref(b"dimg",1,targets)
    if mode=="duplicate-dimg":refs+=ref(b"dimg",1,targets)
    if mode=="tile-dimg":refs+=ref(b"dimg",2,[3])
    if mode=="aux":refs+=ref(b"auxl",2,[1])
    if mode=="prem":refs+=ref(b"prem",1,[2])
    ir=box(b"iref",full()+refs) if refs else b""
    ft=box(b"ftyp",b"heic"+be(0,4)+b"mif1heic")
    hdlr=box(b"hdlr",full()+be(0,4)+b"pict"+bytes(12)+b"\0")
    pitm=box(b"pitm",full()+be(1,2))
    inf=box(b"iinf",full()+be(len(info),2)+b"".join(info))
    payload=(b"" if idat else grid)+b"".join(t[1] for t in tiles)
    def entry(id,method,extents):
        return be(id,2)+be(method,2)+be(0,2)+be(len(extents),2)+b"".join(be(o,4)+be(n,4) for o,n in extents)
    def meta(offset):
        if idat:
            # Store tail before head physically, require logical extent order.
            split=3;tail=grid[split:];head=grid[:split]
            data=box(b"idat",tail+head)
            loc=entry(1,1,[(len(tail),len(head)),(0,len(tail))])
        else:
            data=b"";loc=entry(1,0,[(offset,len(grid))]);offset+=len(grid)
        for id,t in enumerate(tiles,2):
            loc+=entry(id,0,[(offset,len(t[1]))]);offset+=len(t[1])
        iloc=box(b"iloc",full(1)+b"\x44\x00"+be(len(info),2)+loc)
        return box(b"meta",full()+hdlr+pitm+iloc+inf+iprp+ir+data)
    m=meta(len(ft)+len(meta(0))+8)
    return ft+m+box(b"mdat",payload)
def assemble(planes,order,w,h):
    outp={}
    for c in (0,1,2):
        tw,th,_=planes[0][c]
        scale=2 if c else 1
        pw,ph=(w+scale-1)//scale,(h+scale-1)//scale
        rows=[]
        for r in range(2):
            for y in range(th):
                rows.append([v for index in order[r*2:r*2+2] for v in planes[index][c][2][y*tw:(y+1)*tw]])
        outp[c]=(pw,ph,[v for row in rows[:ph] for v in row[:pw]])
    return outp
def transformed(values,w,h,turn):
    rows=[[values[4*(y*w+x):4*(y*w+x+1)] for x in range(w)] for y in range(h)]
    if turn:rows=[list(row) for row in zip(*rows)][::-1]
    return [len(rows[0]),len(rows),*[v for row in rows for pixel in row for v in pixel]]
manifest=json.loads((corpus/"report.json").read_text())
assert len(manifest)==36 and all(e["status"]=="PASS" for e in manifest)
rows=[];positive=negative=pixels=seam_changes=0
def save(status):
    (out/"report.json").write_text(json.dumps(dict(status=status,positive=positive,negative=negative,pixels=pixels,seam_changed_bytes=seam_changes,items=rows),indent=2))
for tw,th in ((64,64),(128,96)):
    for depth in (8,10):
        tiles=[];planes=[];config=None
        for qp,pattern in ((22,2),(32,3),(42,4),(32,2)):
            name=f"{tw}x{th}-d{depth}-qp{qp}-p{pattern}"
            e=next(e for e in manifest if e["name"]==name)
            path=corpus/(name+".heic");raw=path.read_bytes()
            assert hashlib.sha256(raw).hexdigest()==e["sha256"]
            hv,sample,stream=direct_parts(raw)
            tmp=out/"reference-tile.hevc";tmp.write_bytes(stream)
            p,c,d=reference_data(tmp)
            assert d==depth and set(p)=={0,1,2} and p[0][:2]==(tw,th)
            if config is None:config=c
            else:assert c==config
            tiles.append((hv,sample,tw,th));planes.append(p)
            assert path.read_bytes()==raw
        assert len({t[1] for t in tiles})==4
        matrix,rng,loc,prim,trc=config
        colr=box(b"colr",b"nclx"+be(prim,2)+be(trc,2)+be(matrix,2)+bytes([128*rng]))
        cases=[
            ("full",2*tw,2*th,[2,3,4,5],False,False,(),0,"",0),
            ("odd-edge-rotation",2*tw-3,2*th-1,[5,2,4,3],True,True,(colr,box(b"irot",b"\1")),1,"",0),
            ("repeat",2*tw-2,2*th-4,[4,2,4,2],False,True,(),0,"",0),
            ("missing",2*tw,2*th,[2,3,4,5],False,False,(),0,"missing-dimg",1),
            ("count",2*tw,2*th,[2,3,4],False,False,(),0,"",1),
            ("cycle",2*tw,2*th,[1,3,4,5],False,False,(),0,"",1),
            ("duplicate",2*tw,2*th,[2,3,4,5],False,False,(),0,"duplicate-dimg",1),
            ("tile-dimg",2*tw,2*th,[2,3,4,5],False,False,(),0,"tile-dimg",1),
            ("coverage",2*tw+1,2*th,[2,3,4,5],False,False,(),0,"",1),
            ("bad-ispe",2*tw,2*th,[2,3,4,5],False,False,(),0,"wrong-ispe",1),
            ("bad-tile-size",2*tw,2*th,[2,3,4,5],False,False,(),0,"bad-tile-size",1),
            ("short-payload",2*tw,2*th,[2,3,4,5],False,False,(),0,"short-payload",1),
            ("unknown-essential",2*tw,2*th,[2,3,4,5],False,False,(),0,"unknown-essential",3),
            ("nested",2*tw,2*th,[2,3,4,5],False,False,(),0,"nested",3),
            ("alpha-deferred",2*tw,2*th,[2,3,4,5],False,False,(),0,"aux",3),
            ("prem-deferred",2*tw,2*th,[2,3,4,5],False,False,(),0,"prem",3)]
        for name,w,h,targets,wide,idat,props,turn,mode,code in cases:
            path=out/(f"{tw}x{th}-d{depth}-{name}.heic")
            raw=make_grid(tiles,w,h,depth,targets,wide,idat,props,mode);path.write_bytes(raw)
            row=dict(file=path.name,case=name,expected_exit=code,status="FAIL",sha256=hashlib.sha256(raw).hexdigest())
            try:
                q=subprocess.run([str(native),str(path)],text=True,capture_output=True,timeout=90)
                row["exit"]=q.returncode
                assert q.returncode==code,q.stderr[-1200:]
                if not code:
                    order=[t-2 for t in targets]
                    composed=assemble(planes,order,w,h)
                    expected=bgra(composed,depth,matrix,rng,loc)
                    actual=list(map(int,q.stdout.split()))
                    want=transformed(expected,w,h,turn)
                    if actual!=want:
                        # Confirm exact rational rounding rather than allowing tolerance.
                        expected=bgra(composed,depth,matrix,rng,loc,True)
                        want=transformed(expected,w,h,turn)
                    if actual!=want:
                        row["first_difference"]=next((i for i,(a,b) in enumerate(zip(actual,want)) if a!=b),None)
                        raise AssertionError("grid BGRA mismatch")
                    if name=="full":
                        # Demonstrate the corpus detects independently converted
                        # tile seams (incorrect clamp at interior tile boundaries).
                        separate=[bgra(p,depth,matrix,rng,loc) for p in planes]
                        independently_tiled=[]
                        for rr in range(2):
                            for yy in range(th):
                                for tile in order[rr*2:rr*2+2]:
                                    independently_tiled.extend(separate[tile][yy*tw*4:(yy+1)*tw*4])
                        changed=sum(a!=b for a,b in zip(expected,independently_tiled))
                        row["seam_changed_bytes"]=changed;seam_changes+=changed
                        assert changed>0
                    positive+=1;pixels+=w*h
                else:
                    assert not q.stdout.strip() and q.stderr.strip();negative+=1
                assert path.read_bytes()==raw
                row["status"]="PASS"
            except Exception as e:row["error"]=str(e)
            rows.append(row);print("HEIF grid:",row,flush=True);save("IN_PROGRESS")
status="PASS" if positive==12 and negative==52 and seam_changes>0 and all(r["status"]=="PASS" for r in rows) else "FAIL"
save(status)
print(f"HEIF independent grid integration: {positive}/12 positive / {negative}/52 negative / {pixels} pixels / {seam_changes} seam-sensitive bytes {status}",flush=True)
if status!="PASS":raise SystemExit(1)
