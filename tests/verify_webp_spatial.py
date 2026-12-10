"""Handwritten spatial VP8L streams, independent libwebp BGRA oracle.
Build all group trees in index order, including sparse unused group IDs.
"""
# Reuse only the test bit writer and independent comparison helpers.
import runpy
import pathlib
import sys
dest=pathlib.Path(sys.argv[2])
# Keep the previous 24 fixtures independently mandatory, with their own report.
ns=runpy.run_path(str(pathlib.Path(__file__).with_name("verify_webp_entropy.py")))
Writer,check,report=ns["Writer"],ns["check"],ns["report"]
out=ns["out"]
import json
report.clear()
def single_group(f,g,r=42,b=199,a=128,d=0):
    for s in (g,r,b,a,d):f.single(s)
def map_pair(f,ids,high=False):
    f.bits(0,1)  # entropy image cache absent; no meta marker
    if high:
        f.single(0);f.simple_pair(0,1)
    else:
        f.simple_pair(0,1);f.single(0)
    for s in (0,255,0):f.single(s)
    for i in ids:f.bits(bool(i),1)
for exponent in range(2,10):
    block=1<<exponent
    w,h=block+3,block+1
    mw,mh=2,2
    ids=[0,1,1,0]
    f=Writer(w,h,spatial=True)
    f.bits(exponent-2,3);map_pair(f,ids)
    single_group(f,9);single_group(f,201)
    pixels=bytes(v for y in range(h) for x in range(w)
                 for v in (199,201 if ids[(y//block)*mw+x//block] else 9,42,128))
    check(f"map-block-{block}",w,h,f,pixels)
# Sparse map tests red high byte (id 256), not just green low byte.
f=Writer(9,3,spatial=True);f.bits(0,3);map_pair(f,[0,256,0],True)
for g in range(257):single_group(f,201 if g==256 else 9)
check("sparse-id-256",9,3,f,bytes(v for y in range(3) for x in range(9) for v in (199,201 if 4<=x<8 else 9,42,128)))
# One LZ copy crosses a group boundary; select next group by new output position.
f=Writer(10,1,spatial=True);f.bits(0,3);map_pair(f,[0,1,0])
f.normal_pair(9,260,280)
for s in (42,199,128,1):f.single(s)
single_group(f,201)
f.bits(0,1);f.bits(1,1);f.bits(1,1) # literal, length 6, left distance
f.bits(0,1);f.bits(0,1) # pos8 and pos9, group 0
check("lz-cross-group",10,1,f,bytes(v for x in range(10) for v in (199,201 if x==7 else 9,42,128)))
# Global color cache persists across spatial groups, including after literals.
cache_bits=4;color=(128<<24)|(42<<16)|(9<<8)|199
index=((color*0x1e35a7bd)&0xffffffff)>>(32-cache_bits)
f=Writer(8,1,cache_bits,True);f.bits(0,3);map_pair(f,[0,1])
single_group(f,9)
# One-symbol normal green tree, using full alphabet lengths with a single leaf.
f.bits(0,1);f.bits(0,4)
for n in (0,0,1,1):f.bits(n,3)
f.bits(0,1)
for i in range(280+(1<<cache_bits)):f.bits(i==280+index,1)
for s in (0,0,0,0):f.single(s)
check("global-cache-across-groups",8,1,f,bytes((199,9,42,128))*8)
assert len(report)==11
(out/"report.json").write_text(json.dumps(report,indent=2))
print("VP8L independent spatial oracle: 11/11 exact BGRA; block sizes 4..512, sparse group256, cross-group LZ/cache PASS")
