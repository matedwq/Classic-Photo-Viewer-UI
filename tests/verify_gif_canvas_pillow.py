"""Stored Pillow 12.3.0 GIF oracle plus independent GIF89a composition.
For opaque screens Pillow's full-animation decoder differs in disposal
to background when a delta frame declares transparency. Preserve its
original hashes and require exact spec-policy hashes, independently derived
by decoding isolated rectangles with Pillow and composing on the logical
screen. Reproduce with reproduce_gif_canvas_oracle.py (Pillow test-only).
Transparent RGB is normalized; no pixel tolerance or ignored regions.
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
# Independently derived from original immutable GIF bytes, not native output.
# Opaque logical screen: global palette index 1 = RGB(20,190,80).
spec_hashes={
    "finite":"7818d16b79f3e5a0259f767b26c0b54a01c83b9e929e1cfe4e7ed347169c9dc6",
    "once":"228ad8e31325bedda4a845f00d79e21c9cc9a7185a5408d819aa76fe52c522c8",
    "infinite":"ea99f38f04a0bba90ff6b85d4a446eb714bd17a47b811a04d181117f5540f408",
}
difference_coords=[(0,1),(1,1),(0,2),(1,2),(0,3),(1,3),(0,4),(1,4),(2,4)]
report=[]
for name,loop,b64,source_hash,pixel_hash in fixtures:
    data=base64.b64decode(b64,validate=True)
    assert hashlib.sha256(data).hexdigest()==source_hash,"fixture transfer"
    src=out/(name+".gif");dst=out/(name+".bgra")
    src.write_bytes(data)
    subprocess.run([str(probe),str(src),str(dst)],check=True)
    actual=dst.read_bytes()
    assert len(actual)==16+9*7*4*8 and struct.unpack("<IIII",actual[:16])==(9,7,4,loop),name+" metadata"
    observed=hashlib.sha256(actual).hexdigest()
    assert observed==spec_hashes[name],name+" independent GIF89a canvas mismatch: "+observed
    # Independently require the original Pillow hash after EXACTLY the
    # documented discrepancy, with all native values checked beforehand.
    # No silent acceptance of new discrepancies.
    pillow_equivalent=bytearray(actual)
    differences=0
    if name!="infinite":
        for frame in (3,7):
            for x,y in difference_coords:
                i=16+(frame*9*7+y*9+x)*4
                assert pillow_equivalent[i:i+4]==bytes((80,190,20,255)),name+" global background"
                pillow_equivalent[i:i+4]=bytes((0,0,0,255))
                differences+=1
    assert hashlib.sha256(pillow_equivalent).hexdigest()==pixel_hash,name+" undocumented Pillow delta"
    dst.unlink()
    report.append({"case":name,"loop":loop,"frames":4,"cycles_compared":2,"source_sha256":source_hash,"spec_canvas_sha256":observed,"original_pillow_canvas_sha256":pixel_hash,"documented_pillow_differing_pixels":differences,"result":"PASS"})
    print(f"Independent GIF89a canvas {name}: 8/8 exact PASS; Pillow documented differing pixels={differences}",flush=True)
(out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
print("Independent GIF89a canvas: 3/3 files, 24/24 canvases exact PASS; original Pillow delta checks PASS")
