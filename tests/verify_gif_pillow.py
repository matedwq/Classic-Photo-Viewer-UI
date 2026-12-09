"""Pinned GIF bytes and independent BGRA SHA256 from Pillow 12.3.0.
No Pillow installation needed on runner; includes GIF87a Adam-style four-pass
GIF interlacing (not PNG Adam7), GIF89a transparency, and 8-bit LZW minimum.
"""
import base64
import hashlib
import json
import pathlib
import subprocess
import sys
probe=pathlib.Path(sys.argv[1]).resolve()
out=pathlib.Path(sys.argv[2])
out.mkdir(parents=True,exist_ok=True)
fixtures=[
("transparent89a",7,5,
"R0lGODlhBwAFAIMAAAAAAB8RST4ikl0z23xEJJtVbbpmttl3/xeZkTaq2lW7I3TMbJPdtdH/RwAAAAAAACH5BAEAAAMALAAAAAAHAAUAAAgoAAEMMIBgQQMBBRAwCJCQQYIGBBAcWBCgQQEFCQBYJKBAgQABCBAEBAA7",
"3e3f255856bfaf66005ec6164b6554376b9a0bc02b664bbcfa9ed5826534c69c",
"43acd949a4e72765f331549b89b3d3d003725cde02ffa32b043b09dd13107be9"),
("interlaced87a",33,19,
"R0lGODdhIQATAIMAAAAAAB8RST4ikl0z23xEJJtVbbpmttl3//iISBeZkTaq2lW7I3TMbJPdtbLu/tH/RywAAAAAIQATAEAI/wABDDCQgMEDAQUQLHAQgMABBQ0EEjSIUCFDhxABIGAAgMBGAA0CFEgQsoAAAwocnFRwYMGDAS0fcPTIsYCCBw0EHLD5gIBOBjcJJDjAIEDPBA6KGhDqYEDDBQsECEhAFQCAAwccaC1QgAGDAWAVKAgQAIHZBw8MGGBAoIABBw8ABEigYMGAtm/jIqBrt20DuBrpCgg6tOjRpAGWInVqYMFiBI0BNEXQYOGBBAsaPAgwgIEDAAIIGEDAucDlzKMVeAadebMABA4aDHh9QDbtBgxu5w5Qe/eBtQJ4TzyYcGHDhxEHFiRu8XjGgWPLIkCb1kCDBgSyQ5VKNYFVrFodcLT1OrIkyZQrVb6MCZNmx40kRSZ4UGCBAgD0CdzPr2B+Af3zOQDgAwIOEKBQAQgwwAIM/GXAAQjIpSCDDbgFoYR1NWjhS8NVZBxGyXVY3EXICZQTUUH9ZJRQRCXGlFKONZXYApJlJV5XXoUVnXRoqWUddgRAFdVUCQSg2mehGbDZAKZhJhoCRwKAmWalIRnkei4N8N5MCJQnXwPooaQeTC7VFwAABtR3X5r24aemm/rB2R9/AQEAOw==",
"fc01e4de2a19f7666c4d5af94ab0568729e6a9d64c06270a30b9afca078719e6",
"60b9c55d024d9f0b981b4fb839c4d173b7f7e01cfac373e1adfad926c4f3eaec")]
report=[]
for name,w,h,b64,src_hash,pixel_hash in fixtures:
    data=base64.b64decode(b64,validate=True)
    assert hashlib.sha256(data).hexdigest()==src_hash,"fixture transfer"
    src=out/(name+".gif");dst=out/(name+".bgra");src.write_bytes(data)
    subprocess.run([str(probe),str(src),str(dst)],check=True)
    actual=dst.read_bytes()
    assert len(actual)==8+w*h*4 and hashlib.sha256(actual).hexdigest()==pixel_hash,name+" independent pixel mismatch"
    dst.unlink()
    report.append({"case":name,"source_sha256":src_hash,"bgra_sha256":pixel_hash,"result":"PASS"})
    print(f"Independent Pillow GIF {name}: {w}x{h} BGRA exact PASS",flush=True)
(out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
print("Independent Pillow GIF: 2/2 exact PASS")
