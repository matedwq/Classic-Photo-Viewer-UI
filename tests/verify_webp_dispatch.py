"""Final-signature dispatch (static and first animated canvas) independent oracle."""
import ctypes as C
import ctypes.util
import hashlib
import json
import pathlib
import struct
import subprocess
import sys
probe,oracle,build,out=map(lambda p:pathlib.Path(p).resolve(),sys.argv[1:5])
out.mkdir(parents=True,exist_ok=True)
lib=C.CDLL(ctypes.util.find_library("webp") or "libwebp.so.7")
lib.WebPDecodeBGRA.argtypes=[C.c_void_p,C.c_size_t,C.POINTER(C.c_int),C.POINTER(C.c_int)]
lib.WebPDecodeBGRA.restype=C.c_void_p
lib.WebPFree.argtypes=[C.c_void_p];lib.WebPFree.restype=None
rows=[]
def run(exe,path,dest):
    if dest.exists():dest.unlink()
    q=subprocess.run([str(exe),str(path),str(dest)],capture_output=True,text=True,timeout=60)
    return q
def save():
    (out/"report.json").write_text(json.dumps(rows,indent=2))
def compare(path,animated,invalid):
    raw=path.read_bytes();row={"name":str(path.relative_to(build)),"kind":"invalid" if invalid else "animated" if animated else "static","sha256":hashlib.sha256(raw).hexdigest()}
    dest=out/"native.tmp"
    try:
        q=run(probe,path,dest)
        if invalid:
            assert q.returncode==1 and not dest.exists()
        else:
            if q.returncode:raise RuntimeError(q.stderr.strip())
            if animated:
                ref=out/"oracle.tmp";q=run(oracle,path,ref)
                if q.returncode:raise RuntimeError(q.stderr.strip())
                r=ref.read_bytes();w,h=struct.unpack_from("<2I",r);expected=r[:8]+r[28:28+w*h*4]
            else:
                w,h=C.c_int(),C.c_int();buf=C.create_string_buffer(raw)
                p=lib.WebPDecodeBGRA(buf,len(raw),C.byref(w),C.byref(h));assert p
                try:expected=struct.pack("<2I",w.value,h.value)+C.string_at(p,w.value*h.value*4)
                finally:lib.WebPFree(p)
            actual=dest.read_bytes()
            assert actual==expected
        assert path.read_bytes()==raw
        row["status"]="PASS"
    except Exception as e:row.update(status="FAIL",error=str(e))
    if row["status"]!="PASS":print(row,flush=True)
    rows.append(row);save()
for pattern,animated,invalid in (
    ("webp-alpha/synthetic-*.webp",False,False),("webp-alpha/encoder-*.webp",False,False),
    ("webp-alpha-final/valid/*.webp",False,False),
    ("webp-animation/animation-*.webp",True,False),
    ("webp-alpha/bad-*.webp",False,True),("webp-animation/bad-*.webp",True,True)):
    for path in sorted(build.glob(pattern)):compare(path,animated,invalid)
counts={k:sum(r["kind"]==k and r["status"]=="PASS" for r in rows) for k in ("static","animated","invalid")}
print("WebP production signature dispatch:",counts,flush=True)
for name in ("native.tmp","oracle.tmp"):
    p=out/name
    if p.exists():p.unlink()
assert len(rows)==360 and counts=={"static":276,"animated":12,"invalid":72}
