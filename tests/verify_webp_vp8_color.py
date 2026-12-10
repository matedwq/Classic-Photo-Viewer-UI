"""Mandatory exact BGRA comparison to default libwebp decode."""
import ctypes as C
import ctypes.util
import hashlib
import json
import pathlib
import struct
import subprocess
import sys
probe=pathlib.Path(sys.argv[1]).resolve()
fixtures=pathlib.Path(sys.argv[2])
out=pathlib.Path(sys.argv[3]);out.mkdir(parents=True,exist_ok=True)
lib=C.CDLL(ctypes.util.find_library("webp") or "libwebp.so.7")
lib.WebPDecodeBGRA.argtypes=[C.c_void_p,C.c_size_t,C.POINTER(C.c_int),C.POINTER(C.c_int)]
lib.WebPDecodeBGRA.restype=C.c_void_p
lib.WebPFree.argtypes=[C.c_void_p];lib.WebPFree.restype=None
report=[]
for path in sorted(fixtures.glob("*.webp")):
    raw=path.read_bytes()
    row={"name":path.name,"source_sha256":hashlib.sha256(raw).hexdigest()}
    dest=out/"native.tmp"
    if dest.exists():dest.unlink()
    try:
        w,h=C.c_int(),C.c_int()
        buf=C.create_string_buffer(raw)
        p=lib.WebPDecodeBGRA(buf,len(raw),C.byref(w),C.byref(h))
        if not p:raise RuntimeError("reference decode")
        try:expected=C.string_at(p,w.value*h.value*4)
        finally:lib.WebPFree(p)
        res=subprocess.run([str(probe),str(path),str(dest)],capture_output=True,text=True,timeout=30)
        if res.returncode:raise RuntimeError(res.stderr.strip())
        actual=dest.read_bytes()
        assert actual[:8]==struct.pack("<II",w.value,h.value)
        actual=actual[8:]
        assert len(actual)==len(expected)
        assert path.read_bytes()==raw
        diff=[abs(a-b) for a,b in zip(actual,expected)]
        row.update(width=w.value,height=h.value,different=sum(bool(d) for d in diff),
                   max=max(diff),mean=sum(diff)/len(diff),
                   native_sha256=hashlib.sha256(actual).hexdigest(),
                   oracle_sha256=hashlib.sha256(expected).hexdigest(),
                   status="PASS" if actual==expected else "FAIL")
        if actual!=expected:
            i=next(i for i,d in enumerate(diff) if d)
            row["first_mismatch"]={"x":(i//4)%w.value,"y":(i//4)//w.value,
                                   "channel":"BGRA"[i%4],"native":actual[i],"oracle":expected[i]}
    except Exception as exc:
        row.update(status="FAIL",error=str(exc))
    if row["status"]!="PASS":print(row,flush=True)
    report.append(row)
    (out/"report.json").write_text(json.dumps(report,indent=2))
if (out/"native.tmp").exists():(out/"native.tmp").unlink()
good=sum(r["status"]=="PASS" for r in report)
(out/"report.json").write_text(json.dumps(report,indent=2))
print(f"VP8 BGRA oracle: {good}/96 exact (default fancy chroma and loop filter)")
assert len(report)==96 and good==96
