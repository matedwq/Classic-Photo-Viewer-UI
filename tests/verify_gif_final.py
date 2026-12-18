"""Independent literal GIF encoder and analytical palette oracle, no Pillow dependency.
Pinned Pillow oracles run separately. Fresh process peak RSS for long playback,
not a measurement of GUI working set or a proof of absence of every leak.
"""
import hashlib
import json
import pathlib
import resource
import struct
import subprocess
import sys

probe, canvas, stress, out = (pathlib.Path(v).resolve() for v in sys.argv[1:])
out.mkdir(parents=True, exist_ok=True)
result = subprocess.run([str(stress)], capture_output=True, text=True, check=True, timeout=60)
print(result.stdout, end="", flush=True)
peak = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
assert 0 < peak < 128 * 1024, f"long playback peak RSS KiB={peak}"
print(f"GIF long playback process peak RSS: {peak} KiB PASS", flush=True)

def u16(n):
    return struct.pack("<H", n)

def palette(bits):
    return bytes(v for i in range(1 << bits) for v in ((i*17+41)%256,(i*73+11)%256,(i*113+23)%256))

def literals(indices, minimum):
    # Emit clears before any code-width transition. This encoder needs
    # neither dictionary insertion nor the decoder's width-growth rules.
    width = minimum + 1
    clear = 1 << minimum
    chunk = min(200, clear-2)
    encoded = bytearray()
    acc = used = 0
    def put(code):
        nonlocal acc, used
        acc |= code << used
        used += width
        while used >= 8:
            encoded.append(acc & 255)
            acc >>= 8
            used -= 8
    for start in range(0,len(indices),chunk):
        put(clear)
        for i in indices[start:start+chunk]:
            put(i)
    put(clear+1)
    if used:
        encoded.append(acc & 255)
    return b"".join(bytes([len(encoded[i:i+255])])+encoded[i:i+255] for i in range(0,len(encoded),255))+b"\0"

def header(w,h,bits,global_table=True):
    return b"GIF89a"+u16(w)+u16(h)+bytes([(0x80 | (bits-1)) if global_table else 0,0,0])+(palette(bits) if global_table else b"")

def image(w,h,bits,indices,interlaced=False,local=False):
    if interlaced:
        rows=[y for start,step in ((0,8),(4,8),(2,4),(1,2)) for y in range(start,h,step)]
        indices=b"".join(indices[y*w:(y+1)*w] for y in rows)
    flags=(0x40 if interlaced else 0)|((0x80|bits-1) if local else 0)
    minimum=max(2,bits)
    return b"\x2c"+b"\0"*4+u16(w)+u16(h)+bytes([flags])+(palette(bits) if local else b"")+bytes([minimum])+literals(indices,minimum)

report={"stress":{"cycles":5000,"canvases":20000,"peak_rss_kib":peak},"valid":[],"invalid":[]}
for bits in range(1,9):
    for interlaced in (False,True):
        w,h=37+bits,19+bits
        local=(bits%2==0)
        indices=bytes((x*3+y*5+x*y) % (1<<bits) for y in range(h) for x in range(w))
        data=header(w,h,bits,not local)+image(w,h,bits,indices,interlaced,local)+b"\x3b"
        name=f"palette{1<<bits}-{'local' if local else 'global'}-interlace{int(interlaced)}"
        path=out/(name+".gif")
        path.write_bytes(data)
        dest=out/"pixels.tmp"
        subprocess.run([str(probe),str(path),str(dest)],check=True,timeout=30)
        pal=palette(bits)
        pixels=[bytes((pal[3*i+2],pal[3*i+1],pal[3*i],255)) for i in range(1<<bits)]
        expected=struct.pack("<II",w,h)+b"".join(pixels[i] for i in indices)
        assert dest.read_bytes()==expected,name
        report["valid"].append({"case":name,"sha256":hashlib.sha256(expected).hexdigest()})
        dest.unlink()

# Large 3.15MP, eight-bit palette, many independent subblocks.
w,h=2048,1536
row=bytes(i%256 for i in range(w))
indices=row*h
data=header(w,h,8)+image(w,h,8,indices,True)+b"\x3b"
path=out/"large-interlaced.gif";path.write_bytes(data)
dest=out/"pixels.tmp"
subprocess.run([str(probe),str(path),str(dest)],check=True,timeout=60)
pal=palette(8)
expected_row=b"".join(bytes((pal[3*i+2],pal[3*i+1],pal[3*i],255)) for i in row)
expected=struct.pack("<II",w,h)+expected_row*h
assert dest.read_bytes()==expected,"large interlaced BGRA"
report["valid"].append({"case":"large-interlaced","sha256":hashlib.sha256(expected).hexdigest()})
dest.unlink()
print(f"Independent GIF literal encoder: {len(report['valid'])}/17 exact PASS",flush=True)

tiny=header(1,1,1)
frame=image(1,1,1,b"\x00")
loop=b"\x21\xff\x0bNETSCAPE2.0\x03\x01\0\0\0"
gce=b"\x21\xf9\x04\x00\x03\0\0\0"
valid=tiny+frame+b"\x3b"
invalid={
    "oversized-canvas":header(65535,65535,1)+frame+b"\x3b",
    "zero-screen":header(0,1,1)+frame+b"\x3b",
    "frame-limit":tiny+frame*4097+b"\x3b",
    "missing-palette":header(1,1,1,False)+frame+b"\x3b",
    "position-overflow":tiny+frame[:1]+u16(65535)+frame[3:]+b"\x3b",
    "malformed-second-loop":tiny+loop+loop[:-1]+b"\x01"+frame+b"\x3b",
    "duplicate-gce":tiny+gce+gce+frame+b"\x3b",
    "incomplete-gce":tiny+frame+gce[:-1]+b"\x3b",
    "invalid-disposal":tiny+b"\x21\xf9\x04\x10\x03\0\0\0"+frame+b"\x3b",
    "plain-text":tiny+b"\x21\x01\x0c"+b"\0"*12+b"\0"+frame+b"\x3b",
    "trailing-data":valid+b"\0",
    "no-trailer":valid[:-1],
    "empty-animation":tiny+b"\x3b",
    "palette-index-overflow":tiny+image(1,1,1,b"\x03")+b"\x3b",
}
# Use the animation probe (not static-only probe), so a valid multi-frame
# stream cannot be mistaken for a rejected parser input.
for name,data in invalid.items():
    path=out/(name+".invalid");path.write_bytes(data)
    dest=out/"invalid.tmp"
    proc=subprocess.run([str(canvas),str(path),str(dest)],capture_output=True,timeout=20)
    assert proc.returncode==1 and b"invalid or unsupported GIF" in proc.stderr,name
    assert not dest.exists(),name+" unexpectedly created output"
    report["invalid"].append(name)
# Positive control at exactly 4096 frames, not just rejection at 4097.
path=out/"frame-limit-valid.gif";path.write_bytes(tiny+frame*4096+b"\x3b")
dest=out/"pixels.tmp"
subprocess.run([str(canvas),str(path),str(dest)],check=True,timeout=30)
pix=bytes((23,11,41,255))
assert dest.read_bytes()==struct.pack("<IIII",1,1,4096,0xffffffff)+pix*8192,"frame-limit control"
dest.unlink()
print(f"GIF limits: 4096 frames accepted, 4097 rejected; {len(report['invalid'])}/14 malformed rejected PASS",flush=True)
(out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
