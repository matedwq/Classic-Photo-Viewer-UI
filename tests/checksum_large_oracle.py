"""Independent large sparse zero-stream reference; no 4GiB artifact."""
import hashlib,json,os,sys,time,zlib
from pathlib import Path
size=2**32+17
start=time.monotonic()
hashes=[hashlib.new(k) for k in ("md5","sha1","sha256","sha512")]
chunk=bytes(1024*1024)
crc=0
remaining=size
while remaining:
    data=chunk if remaining>=len(chunk) else chunk[:remaining]
    for h in hashes:h.update(data)
    crc=zlib.crc32(data,crc)
    remaining-=len(data)
expected=[str(size),f"{crc:08x}"]+[h.hexdigest() for h in hashes]
Path(sys.argv[1]).write_text(json.dumps(dict(revision=os.environ["GITHUB_SHA"],expected=expected,oracle_seconds=time.monotonic()-start),indent=2))
print("Independent >4GiB zero-stream oracle:",expected,flush=True)
