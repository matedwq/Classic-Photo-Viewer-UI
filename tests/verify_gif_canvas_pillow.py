"""Stored Pillow 12.3.0 encoder/decoder oracle, generated locally.
BGRA hashes normalize fully transparent RGB only. Two canvas resets are
compared independently of finite/infinite timing policy (portable CTest).
"""
import base64
import hashlib
import json
import pathlib
import subprocess
import sys
import struct
probe=pathlib.Path(sys.argv[1]).resolve()
out=pathlib.Path(sys.argv[2])
out.mkdir(parents=True,exist_ok=True)
fixtures=[
("finite",2,
"R0lGODlhCQAHAIEBANwyRhS+UAAAAAAAACH/C05FVFNDQVBFMi4wAwECAAAh+QQEAwAAACwAAAAACQAHAAAIFwABCBw4MIDBAAQBHERIcGHChxAjPgwIACH5BAkHAAIALAAAAQAFAAQAgdwyRjJQ3AAAAAAAAAgPAAEEGBhAIEGDAwUQDBAQACH5BAwEAAAALAAAAAAJAAcAgdwyRhS+UAAAAAAAAAgXAAEIHEgQQICDAQoiTEhwYcGHECMSDAgAIfkEBQoAAgAsAgABAAUABACB3DJGMlDcAAAAAAAACA8AAQQYGEAgQYMDBRAMEBAAOw==",
"a05a35558faf7d4919a9a9d684aa9ce76b4c98799fc36a43be8cbfac701a742f",
"9ff3d82aff1a92e1b31bf1ccc3d462f4f3c25907d5db41d3ada6a4c7b0e58630"),
("infinite",0,
"R0lGODlhCQAHAIEAAAAAABS+UAAAAAAAACH/C05FVFNDQVBFMi4wAwEAAAAh+QQFAwAAACwAAAAACQAHAAAIFwABCBw4MIDBAAQBHERIcGHChxAjPgwIACH5BAkHAAAALAAAAQAFAAQAgQAAADJQ3AAAAAAAAAgOAAEEGBhAIEGDAxEGCAgAIfkEDQQAAAAsAgABAAQAAwCBAAAAFL5QAAAAAAAACAgAAwgcSFBgQAAh+QQFCgAAACwCAAEABQAEAIEAAAAyUNwAAAAAAAAIDgABBBgYQCBBgwMRBggIADs=",
"800f2da0e71faba5e02aa2dbf60654f500514d02ff6e0a50e9a7e348b4490913",
"ea99f38f04a0bba90ff6b85d4a446eb714bd17a47b811a04d181117f5540f408"),
("once",0xffffffff,
"R0lGODlhCQAHAIEBANwyRhS+UAAAAAAAACH5BAQDAAAALAAAAAAJAAcAAAgXAAEIHDgwgMEABAEcREhwYcKHECM+DAgAIfkECQcAAgAsAAABAAUABACB3DJGMlDcAAAAAAAACA8AAQQYGEAgQYMDBRAMEBAAIfkEDAQAAAAsAAAAAAkABwCB3DJGFL5QAAAAAAAACBcAAQgcSBBAgIMBCiJMSHBhwYcQIxIMCAAh+QQFCgACACwCAAEABQAEAIHcMkYyUNwAAAAAAAAIDwABBBgYQCBBgwMFEAwQEAA7",
"6a7c626422dcc21677b6ef76293a91b5f73a3c58985dddca46e4b1218d7ba707",
"bb69d3454eb1225e3278b1c81e845333cd702e14a17d9453ccc2124122066b82")]
report=[]
for name,loop,b64,source_hash,pixel_hash in fixtures:
    data=base64.b64decode(b64,validate=True)
    assert hashlib.sha256(data).hexdigest()==source_hash,"fixture transfer"
    src=out/(name+".gif");dst=out/(name+".bgra")
    src.write_bytes(data)
    subprocess.run([str(probe),str(src),str(dst)],check=True)
    actual=dst.read_bytes()
    assert len(actual)==16+9*7*4*8 and struct.unpack("<IIII",actual[:16])==(9,7,4,loop),name+" metadata"
    assert hashlib.sha256(actual).hexdigest()==pixel_hash,name+" independent canvas mismatch"
    dst.unlink()
    report.append({"case":name,"loop":loop,"frames":4,"cycles_compared":2,"source_sha256":source_hash,"canvas_sha256":pixel_hash,"result":"PASS"})
    print(f"Independent Pillow animated GIF {name}: 8/8 canvases exact (visible BGRA) PASS",flush=True)
(out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
print("Independent Pillow GIF canvas: 3/3 files, 24/24 canvases PASS")
