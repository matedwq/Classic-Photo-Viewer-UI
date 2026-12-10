"""Extended independent encoder corpus and strict malformed VP8 rejection."""
import collections
import hashlib
import json
import pathlib
import random
import struct
import subprocess
import sys
encoder,header,probe=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:4])
out=pathlib.Path(sys.argv[4]).resolve();out.mkdir(parents=True,exist_ok=True)
fixtures=out/"valid";fixtures.mkdir(exist_ok=True)
bad_dir=out/"invalid";bad_dir.mkdir(exist_ok=True)
source=out/"input.bgra";dest=out/"native.tmp"
rows=[];bad_rows=[]
def run(exe,*args):
    return subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=120)
def save():
    (out/"coverage.json").write_text(json.dumps({"valid":rows,"malformed":bad_rows},indent=2))
def pixel_data(w,h,texture):
    rng=random.Random(1000003*w+h*17+texture)
    data=bytearray()
    for y in range(h):
        for x in range(w):
            if texture==0:
                rgb=(x*5+y*3,(x//5%2)*180+y*7,(x+y)*11)
            elif texture==1:
                rgb=((x//16+y//16)*83+x%4*17,x//7*53+y//9*23,255-(x*13^y*17))
            else:
                n=rng.randrange(256)
                rgb=(x*3+y*5+n//3,y*11+n//2,x*17+n)
            data.extend((rgb[0]&255,rgb[1]&255,rgb[2]&255,255))
    return data
dims=((2,2),(2,31),(32,2),(16,16),(31,32),(129,67),(513,257),(1025,513))
for w,h in dims:
    for texture in range(3):
        source.write_bytes(pixel_data(w,h,texture))
        for profile in range(4):
            name=f"{w}x{h}-t{texture}-p{profile}"
            path=fixtures/(name+".webp")
            q=run(encoder,w,h,profile,source,path)
            if q.returncode:raise RuntimeError(name+": "+q.stderr)
            raw=path.read_bytes()
            q=run(header,path)
            if q.returncode:raise RuntimeError(name+": "+q.stderr)
            values=list(map(int,q.stdout.splitlines()[0].split()))
            assert len(values)==20 and values[:2]==[w,h]
            assert path.read_bytes()==raw
            rows.append({"name":name,"profile":profile,"sha256":hashlib.sha256(raw).hexdigest(),
                         "size":len(raw),"segmented":values[7],"simple_filter":values[11],
                         "filter_level":values[12],"sharpness":values[13],"partitions":values[19]})
            save()
source.unlink()
assert len(rows)==96 and len(list(fixtures.glob("*.webp")))==96
# Reuse the mandatory exact BGRA oracle, without changing its 96/96 gate.
q=run(sys.executable,pathlib.Path(__file__).with_name("verify_webp_vp8_color.py"),probe,fixtures,out/"pixels")
print(q.stdout,flush=True)
if q.stderr:print(q.stderr,flush=True)
pixel_ok=q.returncode==0
def riff(p):
    chunk=b"VP8 "+struct.pack("<I",len(p))+p+b"\0"*(len(p)&1)
    return b"RIFF"+struct.pack("<I",4+len(chunk))+b"WEBP"+chunk
def mutate(p,offset,replace):
    return p[:offset]+replace+p[offset+len(replace):]
# Six actual encoded streams; include container and payload-level failures.
seeds=[fixtures/f"{w}x{h}-t{t}-p{p}.webp" for w,h,t,p in
       ((16,16,0,0),(31,32,1,1),(129,67,2,2),(129,67,0,3),(513,257,1,2),(1025,513,2,3))]
for i,path in enumerate(seeds):
    raw=path.read_bytes()
    assert raw[12:16]==b"VP8 "
    size=struct.unpack_from("<I",raw,16)[0];p=raw[20:20+size]
    tag=int.from_bytes(p[:3],"little")
    cases={
        "empty":b"",
        "riff-prefix":raw[:11],
        "riff-truncated":raw[:-1],
        "riff-size":mutate(raw,4,b"\xff"*4),
        "signature":mutate(raw,8,b"FAIL"),
        "keyframe-code":riff(mutate(p,3,b"\0\0\0")),
        "interframe":riff(mutate(p,0,bytes([p[0]|1]))),
        "invisible":riff(mutate(p,0,bytes([p[0]&~16]))),
        "version7":riff(mutate(p,0,bytes([(p[0]&~14)|14]))),
        "zero-width":riff(mutate(p,6,b"\0\0")),
        "control-overrun":riff(mutate(p,0,((0x7ffff<<5)|(tag&31)).to_bytes(3,"little"))),
        "control-one-byte":riff(((1<<5)|(tag&31)).to_bytes(3,"little")+p[3:11])
    }
    for name,data in cases.items():
        test=bad_dir/f"{i}-{name}.webp";test.write_bytes(data)
        if dest.exists():dest.unlink()
        q=run(probe,test,dest)
        ok=q.returncode==1 and not dest.exists() and test.read_bytes()==data
        bad_rows.append({"name":test.name,"status":"PASS" if ok else "FAIL","exit":q.returncode,
                         "error":q.stderr.strip(),"sha256":hashlib.sha256(data).hexdigest()})
        if not ok:print(bad_rows[-1],flush=True)
        save()
    assert path.read_bytes()==raw
if dest.exists():dest.unlink()
good=sum(r["status"]=="PASS" for r in bad_rows)
census={k:dict(collections.Counter(r[k] for r in rows)) for k in
        ("segmented","simple_filter","filter_level","sharpness","partitions")}
(out/"coverage.json").write_text(json.dumps({"valid":rows,"malformed":bad_rows,"census":census,
    "distinct_sha256":len({r["sha256"] for r in rows}),"pixel_gate_pass":pixel_ok},indent=2))
print("VP8 final encoder census:",census,flush=True)
print(f"VP8 final malformed: {good}/72 rejected without output; source hashes unchanged",flush=True)
assert len(bad_rows)==72 and good==72 and pixel_ok
