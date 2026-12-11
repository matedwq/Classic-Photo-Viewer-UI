"""Independent test-only hashlib/zlib oracle and Windows handoff."""
import hashlib,json,os,random,subprocess,sys,zlib
from pathlib import Path
exe,out=Path(sys.argv[1]).resolve(),Path(sys.argv[2])
out.mkdir(parents=True,exist_ok=True)
fixtures=out/"fixtures";fixtures.mkdir(exist_ok=True)
rng=random.Random(3281);rows=[];manifest=[]
def test(n,chunks):
    data=rng.randbytes(n)
    p=fixtures/f"{n}.bin";p.write_bytes(data)
    expected=[str(n),f"{zlib.crc32(data):08x}"]+[hashlib.new(k,data).hexdigest() for k in ("md5","sha1","sha256","sha512")]
    manifest.append(dict(name=p.name,expected=expected,chunks=chunks))
    for chunk in chunks:
        row=dict(bytes=n,chunk=chunk,status="FAIL")
        try:
            q=subprocess.run([str(exe),str(p.resolve()),str(chunk)],capture_output=True,text=True,check=True,timeout=120).stdout.split()
            assert len(q)==7 and q[:6]==expected, (q[:6],expected)
            assert p.read_bytes()==data
            row.update(status="PASS",elapsed_ms=float(q[6]))
        except Exception as e:row["error"]=repr(e)
        rows.append(row)
for n in (0,1,2,3,15,16,31,32,55,56,57,63,64,65,111,112,113,119,120,127,128,129,191,192,255,256,257,1023,1024,1025,4097):
    test(n,(1,3,7,63,64,65,127,128,129,4096))
test(1000003,(17,4096,65536,1048576))
test(16*1024*1024+17,(65536,1048576))
ok=len(rows)==316 and all(r["status"]=="PASS" for r in rows)
revision=os.environ["GITHUB_SHA"]
(out/"report.json").write_text(json.dumps(dict(status="PASS" if ok else "FAIL",revision=revision,items=rows),indent=2))
if ok:(fixtures/"manifest.json").write_text(json.dumps(dict(revision=revision,expected_count=316,files=manifest),indent=2))
print("Native checksum independent parity:",sum(r["status"]=="PASS" for r in rows),"/316","PASS" if ok else "FAIL",flush=True)
if not ok:raise SystemExit(1)
