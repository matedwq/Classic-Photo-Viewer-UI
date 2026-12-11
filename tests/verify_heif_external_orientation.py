"""External libheif authored orientation corpus; no native wrapper.
Independent EXIF coordinate mapping versus actual graph and native raster.
"""
import hashlib
import json
import subprocess
import verify_hevc_raw_triangulation as raw
import verify_heif_independent_graph as graph

build,out=raw.build,raw.out
def requested_orientation(v,w,h,o):
    # Map each original pixel to the destination using EXIF orientation.
    # This does not use the container transform implementation.
    dw,dh=(h,w) if o>=5 else (w,h)
    dst=[-1]*(dw*dh*4)
    for y in range(h):
        for x in range(w):
            dx,dy=((x,y),(w-1-x,y),(w-1-x,h-1-y),(x,h-1-y),
                   (y,x),(h-1-y,x),(h-1-y,w-1-x),(y,w-1-x))[o-1]
            j=(dy*dw+dx)*4;k=(y*w+x)*4
            assert dst[j]==-1
            dst[j:j+4]=v[k:k+4]
    assert -1 not in dst
    return dw,dh,dst
def compare(a,b):
    if len(a)!=len(b):return dict(lengths=[len(a),len(b)])
    if a!=b:
        i=next(i for i,(x,y) in enumerate(zip(a,b)) if x!=y)
        return dict(index=i,actual=a[i],expected=b[i],different=sum(x!=y for x,y in zip(a,b)))
    return None
rows=[]
def save(status):
    (out/"report.json").write_text(json.dumps(dict(status=status,passed=sum(r["status"]=="PASS" for r in rows),
        pixels=sum(r.get("pixels",0) for r in rows),cases=rows),indent=2))
for d in (8,10):
    for w,h in ((96,80),(130,98)):
        for o in range(1,9):
            path=out/f"{w}x{h}-d{d}-orientation{o}.heic"
            row=dict(file=path.name,depth=d,orientation=o,status="FAIL")
            try:
                row["stage"]="external encoder"
                q=subprocess.run([str(build/"heif_orientation_encoder"),str(path),str(w),str(h),str(d),"0","1",str(o)],
                    capture_output=True,text=True,timeout=120)
                path.with_suffix(".encoder.log").write_text(q.stdout+"\n"+q.stderr)
                q.check_returncode()
                b=path.read_bytes();row["sha256"]=hashlib.sha256(b).hexdigest()
                row["stage"]="independent raw samples"
                i,stream=raw.extract(b)
                _,_,props=raw.extract(b,i,raw_parts=True)
                f=raw.ffmpeg(stream,out/"reference-input.hevc");dd,p=raw.de265(stream)
                assert dd==d and f[0][:2]==(w,h) and raw.diff(f,p) is None
                cfg,rd=graph.config(stream,props,[]);assert rd==d
                assert raw.alpha_item(b,i) is None
                row["stage"]="independent graph and requested EXIF orientation"
                gw,gh,gpixels,info=graph.expected(b)
                row.update(info)
                assert o==1 or any(op[0] in ("irot","imir") for op in info["transforms"])
                pixels=raw.bgra(f,d,*cfg[:3])
                ew,eh,want=requested_orientation(pixels,w,h,o)
                assert (gw,gh)==(ew,eh)
                if gpixels!=want:
                    gw,gh,gpixels,info=graph.expected(b,True)
                    ew,eh,want=requested_orientation(raw.bgra(f,d,*cfg[:3],True),w,h,o)
                row["graph_difference"]=compare(gpixels,want)
                assert row["graph_difference"] is None,"encoded orientation differs from requested mapping"
                row["stage"]="native raster"
                nw,nh,got=raw.raster(path);assert (nw,nh)==(ew,eh)
                if got!=want:
                    gw,gh,gpixels,info=graph.expected(b,True)
                    ew,eh,want=requested_orientation(raw.bgra(f,d,*cfg[:3],True),w,h,o)
                    assert gpixels==want
                row["native_difference"]=compare(got,want)
                assert row["native_difference"] is None
                assert path.read_bytes()==b
                row["pixels"]=ew*eh;row["raster_sha256"]=hashlib.sha256(bytes(got)).hexdigest()
                row["stage"]="libheif diagnostic"
                q=subprocess.run([str(build/"heif_full_container_oracle"),str(path),"rgba"],capture_output=True,text=True,timeout=120)
                row["libheif_exit"]=q.returncode
                if q.returncode:
                    row["libheif_error"]=q.stderr[-1500:]
                    assert d==10 and o in (2,4,5,7) and "mirror images with 8 bits per pixel" in q.stderr
                else:
                    v=list(map(int,q.stdout.split()))
                    assert v[:3]==[ew,eh,0] and len(v)==3+4*ew*eh
                    row["libheif_rgb_different"]=sum(x!=y for j,(x,y) in enumerate(zip(v[3:],got)) if j%4!=3)
                assert path.read_bytes()==b
                row["unchanged"]=True;row["stage"]="complete";row["status"]="PASS"
            except Exception as e:row["error"]=repr(e)
            rows.append(row);save("IN_PROGRESS");print("HEIF external orientation:",json.dumps(row),flush=True)
ok=len(rows)==32 and all(r["status"]=="PASS" for r in rows) and sum(r["pixels"] for r in rows)==16*(96*80+130*98)
save("PASS" if ok else "FAIL")
print("HEIF independently authored orientation:",sum(r["status"]=="PASS" for r in rows),"/32","PASS" if ok else "FAIL",flush=True)
if not ok:raise SystemExit(1)
