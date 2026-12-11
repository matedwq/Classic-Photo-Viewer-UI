"""Mandatory real DST4 + spatial QP coverage, independent FFmpeg trace and libde265.
Existing constant-QP regression fixtures remain unchanged. No bitstream edits.
"""
import hashlib
import json
import os
import subprocess
from pathlib import Path
from heif_direct_main10 import wrap_main10
import verify_hevc_raw_triangulation as raw
import verify_hevc_dequant_trace as dq
import verify_hevc_inverse_transform as it
import verify_hevc_reconstruct as rec
import verify_hevc_picture_sao as filt

build,out=raw.build,raw.out
sdk=build/"heif-test-sdk/extracted"
x265=sdk/"usr/bin/x265"
assert x265.is_file()
def run(exe,*args,env=None):
    return subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=120,check=True,env=env)
def probe(name,*args):
    return run(build/name,*args).stdout
def fixture(path,w,h,d,pattern):
    # Alternating low-variance ramps and strong local texture create real AQ
    # spatial variation; 4x4 and 8x8 transforms exercise luma DST.
    frame=bytearray()
    for c in range(3):
        scale=2 if c else 1
        for y in range(h//scale):
            for x in range(w//scale):
                X,Y=x*scale,y*scale
                zone=(X//16+Y//16+pattern)%4
                base=48+36*c+(X//8+Y//8)%31
                if zone==0:v=base+(X+Y)%3
                elif zone==1:v=base+((X*13+Y*17+X*Y)%43)-21
                elif zone==2:v=base+((X//2+Y//2)%2)*90-45
                else:v=base+((X*37+Y*71+X*Y*3)%123)-61
                v=max(16,min(235,v))
                sample=(v<<(d-8))+((X*3+Y)%4 if d==10 and zone else 0)
                frame+=sample.to_bytes(1 if d==8 else 2,"little")
    yuv=path.with_suffix(".yuv");hevc=path.with_suffix(".hevc")
    # Two frames prevent still/intra-only profile selection.
    yuv.write_bytes(frame*2)
    cmd=[str(x265),"--input",str(yuv),"--output",str(hevc),"--input-res",f"{w}x{h}",
        "--input-csp","i420","--input-depth",str(d),"--output-depth",str(d),"--fps","1",
        "--frames","2","--profile","main10" if d==10 else "main","--preset","medium",
        "--pools","none","--frame-threads","1","--keyint","2","--min-keyint","1",
        "--bframes","0","--rc-lookahead","0","--no-open-gop","--no-scenecut",
        "--crf",str((18,24,30)[pattern]),"--ipratio","1.0","--aq-mode","2",
        "--aq-strength","2.0","--qg-size","8","--no-cutree","--ctu","32","--min-cu-size","8",
        "--max-tu-size",str(4 if pattern!=2 else 8),"--tu-intra-depth","3","--no-wpp","--no-tskip",
        "--repeat-headers","--no-info","--deblock","0:0","--sao"]
    q=subprocess.run(cmd,capture_output=True,text=True,timeout=120)
    path.with_suffix(".encoder.log").write_text(q.stdout+"\n"+q.stderr)
    q.check_returncode()
    path.write_bytes(wrap_main10(hevc.read_bytes(),w,h,d))
    yuv.unlink();hevc.unlink()
    return cmd[1:]
def compare(row,stage,actual,expected,diff):
    error=diff(actual,expected)
    if error is not None:
        row["first_mismatch"]=dict(stage=stage,detail=error)
        raise AssertionError(stage+" mismatch")
def planes(path,skip_sao=False):
    env=dict(os.environ);env.pop("CPV_TEST_SKIP_SAO",None)
    if skip_sao:env["CPV_TEST_SKIP_SAO"]="1"
    q=run(raw.reference,path,"planes",env=env)
    p={};frames=0
    for line in q.stdout.splitlines():
        tag,*v=line.split()
        if tag=="FRAMES":assert v==["1"];frames+=1
        elif tag=="PLANE":
            c,value=filt.plane(v);assert c not in p;p[c]=value
        else:raise AssertionError(tag)
    assert frames==1 and set(p)=={0,1,2}
    return p,q.stderr
def only(data,skips,i):
    assert not skips and set(data)=={i}
    return data[i]
rows=[]
def save(status):
    coverage={}
    for d in (8,10):
        good=[r for r in rows if r["depth"]==d and r["status"]=="PASS"]
        coverage[str(d)]=dict(passed=len(good),dst4=sum(r["dst4_nonzero"] for r in good),
            variable_qp=sum(len(r["luma_qps"])>=2 for r in good),
            joint=sum(r["dst4_nonzero"]>0 and len(r["luma_qps"])>=2 for r in good))
    (out/"report.json").write_text(json.dumps(dict(status=status,coverage=coverage,items=rows),indent=2))
    return coverage
for d in (8,10):
    for w,h in ((128,96),(192,128)):
        for pattern in range(3):
            path=out/f"{w}x{h}-d{d}-aq{pattern}.heic"
            row=dict(file=path.name,depth=d,pattern=pattern,status="FAIL")
            try:
                row["stage"]="encode"
                row["encoder_args"]=fixture(path,w,h,d,pattern)
                b=path.read_bytes();row["sha256"]=hashlib.sha256(b).hexdigest()
                i,stream=raw.extract(b);sample=out/"reference-input.hevc";sample.write_bytes(stream)
                row["annexb_sha256"]=hashlib.sha256(stream).hexdigest()
                row["stage"]="FFmpeg independent trace"
                q=run(raw.reference,sample);assert q.stdout.strip()=="FRAMES 1"
                row["stage"]="inverse quantization and QP"
                a,s,e,qs,ls=dq.parse_native(probe("hevc_dequant_trace_probe","heif",path))
                actual=only(a,s,i);expected,refqp=dq.parse_reference(q.stderr)
                compare(row,"effective QP",qs[i],refqp,dq.qp_difference)
                compare(row,"inverse quantized coefficients",actual,expected,dq.difference)
                assert actual.keys()==expected.keys() and len(refqp)==e[i][1]
                # Reference effective luma QP includes bit-depth bias.
                luma={v-6*(d-8) for k,v in refqp.items() if k[0]==0}
                assert luma=={v for k,v in ls[i].items() if k[0]==0}
                row["luma_qps"]=sorted(luma);row["qp_blocks"]=len(refqp)
                row["stage"]="inverse transform"
                a,s,e=it.parse_native(probe("hevc_inverse_transform_probe","heif",path))
                actual=only(a,s,i);expected=it.parse_reference(q.stderr)
                compare(row,"spatial residual",actual,expected,it.difference)
                row["dst4_nonzero"]=sum(k[0]==0 and k[3]==2 and any(v) for k,v in expected.items())
                row["transform_blocks"]=len(expected)
                row["stage"]="pre-filter reconstruction"
                a,s,e=rec.native_records(probe("hevc_reconstruct_probe","heif",path))
                actual=only(a,s,i);expected,depth=rec.reference_records(q.stderr);assert depth==d
                compare(row,"pre-filter reconstruction",actual,expected,rec.difference)
                row["stage"]="deblock and SAO"
                off,_=planes(sample,True);final,_=planes(sample)
                a,s=filt.native_records(probe("hevc_picture_deblock_probe",path))
                native_off=only(a,s,i)
                compare(row,"deblocked planes",native_off["planes"],off,raw.diff)
                a,s=filt.sao_records(probe("hevc_picture_sao_probe",path))
                native_final=only(a,s,i)
                compare(row,"SAO planes",native_final["planes"],final,raw.diff)
                changes={c:sum(x!=y for x,y in zip(off[c][2],final[c][2])) for c in final}
                assert all(changes[c]==native_final["stats"][c][2] for c in changes)
                row["sao_changed"]=changes;row["deblock_changed"]=sum(v[2] for v in native_off["stats"].values())
                row["stage"]="visible planes and final BGRA"
                f=raw.ffmpeg(stream,sample);dd,p=raw.de265(stream);assert dd==d
                compare(row,"FFmpeg/libde265 visible",f,p,raw.diff)
                native,audit,skips=raw.native_records(probe("hevc_visible_probe",path,"--profile-audit"))
                nd,np=only(native,skips,i);assert nd==d and audit[i]["mask"]==0 and audit[i]["trial"]==0
                compare(row,"native visible",np,f,raw.diff)
                q=run(raw.reference,sample,"color")
                m=[list(map(int,line.split()[1:])) for line in q.stdout.splitlines() if line.startswith("COLOR ")]
                assert len(m)==1 and len(m[0])==6
                matrix,rng,loc,prim,trc,depth=m[0];assert depth==d
                aw,ah,got=raw.raster(path);assert (aw,ah)==(w,h)==f[0][:2]
                want=raw.bgra(f,d,matrix,int(rng==2),max(0,loc-1))
                if got!=want:want=raw.bgra(f,d,matrix,int(rng==2),max(0,loc-1),True)
                assert len(want)==len(got)
                if got!=want:
                    j=next(i for i,(a,b) in enumerate(zip(got,want)) if a!=b)
                    row["first_mismatch"]=dict(stage="BGRA",index=j,native=got[j],reference=want[j])
                    raise AssertionError("exact BGRA mismatch")
                row["pixels"]=w*h
                assert path.read_bytes()==b
                row["stage"]="complete";row["status"]="PASS"
            except Exception as ex:
                row["error"]=repr(ex)
                if isinstance(ex,subprocess.CalledProcessError):row["stderr"]=ex.stderr[-2000:]
            rows.append(row);save("IN_PROGRESS");print("HEVC active DST4/QP:",json.dumps(row),flush=True)
cov=save("IN_PROGRESS")
ok=len(rows)==12 and all(r["status"]=="PASS" for r in rows) and all(v["passed"]==6 and v["dst4"]>0 and v["variable_qp"]>0 and v["joint"]>0 for v in cov.values())
save("PASS" if ok else "FAIL")
print("HEVC real active DST4/QP:",json.dumps(cov),"PASS" if ok else "FAIL",flush=True)
if not ok:raise SystemExit(1)
