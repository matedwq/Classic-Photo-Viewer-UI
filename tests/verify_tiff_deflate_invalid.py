"""Standalone zlib strip envelope and Predictor tag rejection fixtures."""
import pathlib
import struct
import subprocess
import sys
import zlib
import json
probe=pathlib.Path(sys.argv[1]).resolve()
out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
raw=bytes([10,20,30,40,50,60])
good=zlib.compress(raw)
def fixture(stream,compression=8,predictor=1,depth=8,width=3,height=2,fill=1):
    tags={256:(4,width),257:(4,height),258:(3,depth),259:(3,compression),262:(3,1),266:(3,fill),
          273:(4,8+2+12*12+4),277:(3,1),278:(4,height),279:(4,len(stream)),284:(3,1),317:(3,predictor)}
    b=bytearray(b"II"+struct.pack("<HIH",42,8,len(tags)))
    for tag,(typ,value) in sorted(tags.items()):
        b+=struct.pack("<HHI",tag,typ,1)
        b+=struct.pack("<HH",value,0) if typ==3 else struct.pack("<I",value)
    b+=b"\0"*4
    assert len(b)==tags[273][1]
    return bytes(b)+stream
invalid={
    "bad-header":fixture(bytes([0])+good[1:]),
    "checksum":fixture(good[:-1]+bytes([good[-1]^1])),
    "trailing":fixture(good+b"\0"),
    "short-output":fixture(zlib.compress(raw[:-1])),
    "long-output":fixture(zlib.compress(raw+b"\0")),
    "empty-stream":fixture(b""),
    "unknown-predictor":fixture(good,predictor=3),
    "predictor-packed":fixture(zlib.compress(b"\0\0"),predictor=2,depth=4),
    "predictor-uncompressed":fixture(raw,compression=1,predictor=2),
    "predictor-packbits":fixture(b"\x02\x01\x02\x03\x02\x01\x02\x03",compression=32773,predictor=2),
    "fill2-unreversed-stream":fixture(good,fill=2),
    "oversize-strip":fixture(good,width=16777217,height=4),
}
# The last case must have legal BGRA budget but exceed the 64 MiB zlib strip cap.
invalid["oversize-strip"]=fixture(good,width=33554433,height=1,depth=16)
for n in range(1,len(good)):invalid[f"truncated-{n}"]=fixture(good[:n])
for name,b in invalid.items():
    path=out/(name+".invalid");path.write_bytes(b);dest=out/"pixels.tmp"
    proc=subprocess.run([str(probe),str(path),str(dest)],capture_output=True,timeout=20)
    assert proc.returncode==1 and b"invalid or unsupported TIFF" in proc.stderr and not dest.exists(),name
print(f"TIFF DEFLATE malformed: {len(invalid)}/{len(invalid)} rejected PASS",flush=True)
(out/"report.json").write_text(json.dumps({"invalid":list(invalid)},indent=2),encoding="utf-8")
