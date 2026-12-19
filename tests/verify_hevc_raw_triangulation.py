"""Test-only independent direct HEIC parsing + FFmpeg/libde265/native sample triangulation.
No native container probes, no changes to encoded NALs, no production scope override.
"""
import ctypes as C
from array import array
import hashlib
import json
import os
import pathlib
import subprocess
import sys
from hevc_color_reference import bgra

visible,reference,build,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:])
out.mkdir(parents=True,exist_ok=True)
libpath=build/"heif-test-sdk/extracted/usr/lib/x86_64-linux-gnu/libde265.so.0"
assert libpath.is_file()
lib=C.CDLL(str(libpath))
def api(name,result,args):
    f=getattr(lib,"de265_"+name);f.restype=result;f.argtypes=args;return f
P=C.c_void_p;I=C.c_int;IP=C.POINTER(I)
version=api("get_version",C.c_char_p,[])
new=api("new_decoder",P,[])
free=api("free_decoder",I,[P])
push=api("push_data",I,[P,P,I,C.c_int64,P])
flush=api("flush_data",I,[P])
decode=api("decode",I,[P,IP])
next_picture=api("get_next_picture",P,[P])
release=api("release_next_picture",None,[P])
width=api("get_image_width",I,[P,I])
height=api("get_image_height",I,[P,I])
depth=api("get_bits_per_pixel",I,[P,I])
chroma=api("get_chroma_format",I,[P])
plane=api("get_image_plane",P,[P,I,IP])
error=api("get_error_text",C.c_char_p,[I])
def ok(e):
    if e!=0:raise RuntimeError(f"libde265 {e}: {error(e).decode()}")
def de265(stream,mono=False,*,compact=False,max_dimension=2048):
    ctx=new();assert ctx
    frames=[]
    try:
        buf=C.create_string_buffer(stream)
        ok(push(ctx,C.cast(buf,P),len(stream),0,None));ok(flush(ctx))
        for _ in range(10000):
            more=I();e=decode(ctx,C.byref(more))
            # Drain picture queue before decoding further.
            while True:
                im=next_picture(ctx)
                if not im:break
                try:
                    assert chroma(im)==(0 if mono else 1)
                    d=depth(im,0);assert d in (8,10)
                    result={}
                    for c in range(1 if mono else 3):
                        w,h=width(im,c),height(im,c);stride=I()
                        p=plane(im,c,C.byref(stride));n=1 if d==8 else 2
                        assert p and 0<w<=max_dimension and 0<h<=max_dimension and depth(im,c)==d and stride.value>=w*n
                        values=array('H') if compact else []
                        for y in range(h):
                            line=C.string_at(p+y*stride.value,w*n)
                            if n==1:values.extend(line)
                            elif compact:values.frombytes(line)
                            else:values.extend(int.from_bytes(line[i:i+2],sys.byteorder) for i in range(0,len(line),2))
                        assert all(v<2**d for v in values)
                        result[c]=(w,h,values)
                    frames.append((d,result))
                finally:release(ctx)
            if e not in (0,13):ok(e)
            if not more.value or e==13:break
        else:raise AssertionError("decode iteration cap")
        assert len(frames)==1,len(frames)
        return frames[0]
    finally:free(ctx)

def num(b,p,n):
    assert 0<=p<=len(b) and 0<=n<=len(b)-p
    return int.from_bytes(b[p:p+n],"big")
def boxes(b,start=0,end=None):
    end=len(b) if end is None else end
    p=start
    while p<end:
        assert end-p>=8
        n=num(b,p,4);t=b[p+4:p+8];header=8
        if n==1:n=num(b,p+8,8);header=16
        if n==0:n=end-p
        assert header<=n<=end-p
        yield t,p+header,p+n
        p+=n
    assert p==end
def one(bs,t):
    v=[(a,z) for k,a,z in bs if k==t];assert len(v)==1,(t,v)
    return v[0]
def extract(b,item=None,opacity=False,raw_parts=False):
    # Direct primary only. Independent test parser for generated files, not a general HEIF decoder.
    top=list(boxes(b));a,z=one(top,b"meta")
    meta=list(boxes(b,a+4,z))
    a,z=one(meta,b"pitm");v=b[a];assert v in (0,1)
    primary=num(b,a+4,2 if v==0 else 4)
    if item is not None:primary=item
    a,z=one(meta,b"iloc");v=b[a];assert v in (0,1,2)
    p=a+4;osz=b[p]>>4;lsz=b[p]&15;bsz=b[p+1]>>4;isz=b[p+1]&15 if v else 0;p+=2
    assert all(x<=8 for x in (osz,lsz,bsz,isz))
    def take(n):
        nonlocal p
        assert p+n<=z
        q=num(b,p,n);p+=n;return q
    count=take(4 if v==2 else 2);assert 0<count<=4096
    selected=None
    for _ in range(count):
        ident=take(4 if v==2 else 2);method=take(2)&15 if v else 0
        dataref=take(2);base=take(bsz);n=take(2);assert n<=4096
        ext=[]
        for _ in range(n):
            if v and isz:take(isz)
            off=take(osz);size=take(lsz);ext.append((base+off,size))
        if ident==primary:
            assert selected is None and dataref==0 and method in (0,1) and ext
            selected=(method,ext)
    assert p==z and selected is not None
    method,ext=selected
    if method:
        origin,limit=one(meta,b"idat");ranges=[(origin,limit)]
    else:
        origin=0;ranges=[(a,z) for t,a,z in top if t==b"mdat"]
    sample=b""
    for off,n in ext:
        off+=origin;assert n>0 and any(a<=off and off+n<=z for a,z in ranges)
        sample+=b[off:off+n]
    a,z=one(meta,b"iprp");iprp=list(boxes(b,a,z))
    a,z=one(iprp,b"ipco");props=list(boxes(b,a,z))
    indices=[]
    for t,a,z in iprp:
        if t!=b"ipma":continue
        v=b[a];flags=num(b,a+1,3);assert v in (0,1)
        p=a+4
        n=take(4)
        for _ in range(n):
            ident=take(2 if v==0 else 4);count=take(1)
            for _ in range(count):
                q=take(2 if flags&1 else 1)&(32767 if flags&1 else 127)
                if ident==primary and q:indices.append(q)
        assert p==z
    assert all(0<i<=len(props) for i in indices)
    selected_props=[props[i-1] for i in indices]
    if raw_parts:return primary,sample,[(t,b[a:z]) for t,a,z in selected_props]
    if opacity:
        a,z=one(selected_props,b"auxC")
        assert b[a+4:z] in (b"urn:mpeg:hevc:2015:auxid:1\0",b"urn:mpeg:mpegB:cicp:systems:auxiliary:alpha\0")
    a,z=one(selected_props,b"hvcC");hv=b[a:z];assert len(hv)>=23
    p=23;units=[]
    for _ in range(hv[22]):
        assert p+3<=len(hv);n=num(hv,p+1,2);p+=3
        for _ in range(n):
            size=num(hv,p,2);p+=2;assert 2<=size<=len(hv)-p
            units.append(hv[p:p+size]);p+=size
    assert p==len(hv)
    p=0;lb=(hv[21]&3)+1
    while p<len(sample):
        n=num(sample,p,lb);p+=lb;assert 2<=n<=len(sample)-p
        units.append(sample[p:p+n]);p+=n
    assert p==len(sample) and sum(((u[0]>>1)&63)<32 for u in units)==1
    return primary,b"".join(b"\0\0\0\1"+u for u in units)

def alpha_item(b,primary):
    top=list(boxes(b));a,z=one(top,b"meta");meta=list(boxes(b,a+4,z))
    refs=[(a,z) for t,a,z in meta if t==b"iref"]
    if not refs:return None
    assert len(refs)==1
    a,z=refs[0];v=b[a];assert v in (0,1)
    n=2 if v==0 else 4
    result=[]
    for t,p,end in boxes(b,a+4,z):
        if t!=b"auxl":continue
        source=num(b,p,n);p+=n;count=num(b,p,2);p+=2
        assert p+count*n==end
        targets=[num(b,p+j*n,n) for j in range(count)]
        if primary in targets:
            assert targets==[primary] and source!=primary
            result.append(source)
    assert len(result)<=1
    return result[0] if result else None

def raster(path):
    q=subprocess.run([str(build/"heif_alpha_probe"),str(path)],capture_output=True,text=True,timeout=90,check=True)
    w,h,*values=map(int,q.stdout.split())
    assert 0<w<=2048 and 0<h<=2048 and len(values)==4*w*h and all(0<=v<=255 for v in values)
    return w,h,values

def native_records(text):
    items={};audits={};skips={};current=None
    for line in text.splitlines():
        tag,*p=line.split()
        if tag=="AUDIT":
            i,profile,compat,constraints,mask,trial=map(int,p)
            audits[i]=dict(profile=profile,compatibility=compat,constraints=hex(constraints),mask=mask,trial=trial)
        elif tag=="SKIP":
            i,mask=map(int,p);skips[i]=mask
        elif tag=="ITEM":
            i,d,ch,*g=map(int,p);assert current is None and i not in items
            current=i;items[i]=(d,{})
        elif tag=="PLANE":
            c,w,h,*v=map(int,p);assert current is not None and len(v)==w*h
            items[current][1][c]=(w,h,v)
        elif tag=="END":
            assert p==[str(current)];current=None
        else:raise AssertionError(tag)
    assert current is None
    return items,audits,skips
def ffmpeg(stream,path,mono=False):
    path.write_bytes(stream)
    env=dict(os.environ);env.pop("CPV_TEST_SKIP_SAO",None)
    q=subprocess.run([str(reference),str(path),"cropped"],env=env,capture_output=True,text=True,timeout=90,check=True)
    result={};frames=0
    for line in q.stdout.splitlines():
        tag,*p=line.split()
        if tag=="FRAMES":assert p==["1"];frames+=1
        elif tag=="PLANE":
            c,w,h,*v=map(int,p);assert c not in result and len(v)==w*h
            result[c]=(w,h,v)
        else:raise AssertionError(tag)
    assert frames==1 and 0 in result
    if mono:return {0:result[0]}
    assert set(result)=={0,1,2}
    return result
def diff(a,b):
    if set(a)!=set(b):return {"components":[sorted(a),sorted(b)]}
    for c in sorted(a):
        w,h,v=a[c];rw,rh,q=b[c]
        if (w,h)!=(rw,rh):return {"component":c,"size":[[w,h],[rw,rh]]}
        if v!=q:
            j=next(i for i,(x,y) in enumerate(zip(v,q)) if x!=y)
            return dict(component=c,x=j%w,y=j//w,a=v[j],b=q[j],different=sum(x!=y for x,y in zip(v,q)))
    return None
if __name__=="__main__":
    rows=[]
    def save(status):
        (out/"report.json").write_text(json.dumps(dict(status=status,libde265=version().decode(),libpath=str(libpath),
            counts={g:sum(r["status"]=="PASS" and r["group"]==g for r in rows) for g in ("known-colour","original8","main10-intra")},cases=rows),indent=2))
    for folder in ("heif-real","heif-real-extended","heif-color-active"):
        entries=json.loads((build/folder/"report.json").read_text());assert len(entries)==24
        for e in entries:
            p=build/folder/(e["name"]+".heic");raw=p.read_bytes()
            g="known-colour" if folder=="heif-color-active" else "original8" if e["depth"]==8 else "main10-intra"
            row=dict(file=p.name,folder=folder,group=g,status="FAIL",sha256=hashlib.sha256(raw).hexdigest())
            try:
                assert e["status"]=="PASS" and row["sha256"]==e["sha256"]
                primary,stream=extract(raw);row["primary"]=primary
                row["annexb_sha256"]=hashlib.sha256(stream).hexdigest()
                f=ffmpeg(stream,out/"reference-input.hevc")
                d,dp=de265(stream)
                assert d==e["depth"]
                row["reference_difference"]=diff(f,dp)
                q=subprocess.run([str(visible),str(p),"--profile-audit"],capture_output=True,text=True,timeout=90,check=True)
                native,audits,skips=native_records(q.stdout);row["audit"]=audits[primary]
                assert audits[primary]["mask"]==0
                assert audits[primary]["trial"]==0
                if g=="main10-intra":
                    assert audits[primary]["profile"]==4 and audits[primary]["compatibility"]==0x08000000 and audits[primary]["constraints"]=="0x9db800000000"
                nd,np=native[primary];assert nd==d
                row["native_ffmpeg_difference"]=diff(np,f)
                row["native_de265_difference"]=diff(np,dp)
                row["samples"]=sum(len(v) for w,h,v in f.values())
                assert all(row[k] is None for k in ("reference_difference","native_ffmpeg_difference","native_de265_difference"))
                # Independently locate auxiliary alpha by actual HEIF reference.
                # Compare both codecs in raw sample domain, then final native opacity.
                w,h,pixels=raster(p)
                assert (w,h)==f[0][:2]
                aid=alpha_item(raw,primary);row["alpha_item"]=aid
                assert bool(aid)==bool(e.get("alpha",0))
                if aid is not None:
                    _,astream=extract(raw,aid,True)
                    af=ffmpeg(astream,out/"reference-alpha.hevc",True)
                    ad,ap=de265(astream,True)
                    andepth,anative=native[aid]
                    assert ad==andepth and ad in (8,10) and af[0][:2]==(w,h)
                    row["alpha_reference_difference"]=diff(af,ap)
                    row["alpha_native_difference"]=diff(anative,af)
                    assert row["alpha_reference_difference"] is None and row["alpha_native_difference"] is None
                    maximum=(1<<ad)-1
                    alpha=[(v*255+maximum//2)//maximum for v in af[0][2]]
                else:alpha=[255]*(w*h)
                row["alpha_pixels"]=len(alpha)
                row["alpha_differences"]=sum(a!=b for a,b in zip(alpha,pixels[3::4]))
                assert row["alpha_differences"]==0
                if g=="known-colour":
                    want=bgra(f,d,e["matrix"],e["full_range"],e["location"],False,e["primaries"],e["transfer"])
                    if want!=pixels:want=bgra(f,d,e["matrix"],e["full_range"],e["location"],True,e["primaries"],e["transfer"])
                    row["bgra_differences"]=sum(a!=b for a,b in zip(want,pixels))
                    row["bgra_pixels"]=w*h
                    assert len(want)==len(pixels) and row["bgra_differences"]==0
                row["status"]="PASS"
            except Exception as ex:
                row["error"]=repr(ex)
                if isinstance(ex,subprocess.CalledProcessError):row["stderr"]=ex.stderr[-1500:]
            row["unchanged"]=p.read_bytes()==raw
            if not row["unchanged"]:row["status"]="FAIL"
            rows.append(row);save("IN_PROGRESS");print("HEVC raw triangulation:",json.dumps(row),flush=True)
    okall=len(rows)==72 and all(r["status"]=="PASS" for r in rows) and all(sum(r["group"]==g for r in rows)==24 for g in ("known-colour","original8","main10-intra"))
    okall=okall and sum(r.get("alpha_item") is not None for r in rows)==24 and sum(r.get("bgra_differences")==0 for r in rows)==24 and all(r.get("alpha_differences")==0 for r in rows)
    save("PASS" if okall else "FAIL")
    print("HEVC raw triangulation:",sum(r["status"]=="PASS" for r in rows),"/72","PASS" if okall else "FAIL",flush=True)
    if not okall:raise SystemExit(1)
