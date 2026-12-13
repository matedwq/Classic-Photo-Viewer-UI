#!/usr/bin/env python3
"""Test-only independent AVIF encoder/demuxer/decoder oracle (not a native pixel test)."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

def require(ok, message):
    if not ok:
        raise RuntimeError(message)

def sha(b):
    return hashlib.sha256(b).hexdigest()

def run(args):
    p = subprocess.run([str(x) for x in args], capture_output=True, timeout=90)
    require(p.returncode == 0, f"{args}: {p.returncode}: {p.stderr.decode(errors='replace')[-4000:]}")
    return p.stdout

def fingerprint(name):
    exe = shutil.which(name)
    require(exe, f"Required test-only tool {name} missing; no skip or installation")
    exe = Path(exe).resolve()
    version = run([exe, "-version"]).decode()
    deps = re.sub(r"\s+\(0x[0-9a-fA-F]+\)", "", run(["ldd", exe]).decode())
    require("not found" not in deps, f"{name}: missing dependency")
    libraries = {}
    for line in deps.splitlines():
        match = re.search(r"=>\s+(/\S+)(?:\s|$)", line)
        if match and re.search(r"lib(?:aom|dav1d|avcodec|avformat|avutil|swscale)\.", line):
            p = Path(match.group(1)).resolve()
            libraries[str(p)] = sha(p.read_bytes())
    return {"path": str(exe), "sha256": sha(exe.read_bytes()), "version": version,
            "linked_libraries": libraries, "ldd": deps}

def boxes(data, start, end):
    # Independent, limited walker for FFmpeg-authored single-primary fixtures.
    while start < end:
        require(end-start >= 8, "oracle box header")
        n = int.from_bytes(data[start:start+4], "big")
        kind = data[start+4:start+8]
        require(n >= 8 and n <= end-start, "oracle fixture box size")
        yield kind, start+8, start+n
        start += n

def one(data, start, end, kind):
    found = [(p,e) for k,p,e in boxes(data,start,end) if k == kind]
    require(len(found)==1, f"oracle expected one {kind!r}")
    return found[0]

def config_location(data):
    m,e = one(data,0,len(data),b"meta")
    p,e = one(data,m+4,e,b"iprp")
    p,e = one(data,p,e,b"ipco")
    return one(data,p,e,b"av1C")

def obus(data):
    rows = []
    pos = 0
    while pos < len(data):
        start = pos
        h = data[pos]
        pos += 1
        require(h & 0x83 == 2, "oracle OBU flags")
        if h & 4:
            require(pos < len(data) and data[pos] == 0, "oracle OBU extension")
            pos += 1
        chunks = []
        for _ in range(8):
            require(pos < len(data), "oracle OBU size truncation")
            v = data[pos]
            pos += 1
            chunks.append(v & 127)
            if v < 128:
                break
        else:
            raise RuntimeError("oracle OBU unterminated length")
        size = sum(v * 128**i for i,v in enumerate(chunks))
        require(size <= min(len(data)-pos, 0xffffffff), "oracle OBU payload bounds")
        rows.append([(h >> 3) & 15, start, pos, size])
        pos += size
    return rows

def pixel_format(fmt):
    if fmt.startswith("gray"):
        return (int(re.search(r"\d+",fmt).group()) if fmt != "gray" else 8,1,1,1)
    match = re.fullmatch(r"yuv(420|422|444)p(?:(10|12)le)?",fmt)
    require(match, f"unexpected format: {fmt}")
    chroma,depth = match.groups()
    return (int(depth or 8),0,int(chroma != "444"),int(chroma == "420"))

def main():
    probe, root = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
    root.mkdir(parents=True,exist_ok=True)
    fixtures = root/"fixtures"
    fixtures.mkdir(exist_ok=True)
    report = {"revision":os.environ.get("GITHUB_SHA") or run(["git","rev-parse","HEAD"]).decode().strip(),
              "status":"FAIL","positive":[],"negative":[]}
    def save():
        (root/"report.json").write_text(json.dumps(report,indent=2)+"\n")
    try:
        tools = {n:fingerprint(n) for n in ("ffmpeg","ffprobe")}
        report["tools"] = tools
        save()
        ff,fp = (tools[n]["path"] for n in ("ffmpeg","ffprobe"))
        require(tools["ffmpeg"]["version"].splitlines()[0].split()[2] ==
                tools["ffprobe"]["version"].splitlines()[0].split()[2],"FFmpeg/ffprobe version mismatch")
        require(any("libaom." in p for p in tools["ffmpeg"]["linked_libraries"]) and
                any("libdav1d." in p for p in tools["ffmpeg"]["linked_libraries"]),
                "reference libaom/dav1d linkage not confirmed")
        formats = [f"yuv{c}p{d}" for c in ("420","422","444") for d in ("","10le","12le")]
        formats += ["gray","gray10le","gray12le"]
        for still in (1,0):
            for fmt in formats:
                # Odd dimensions in reduced headers, even geometry in ordinary keyframes.
                w,h = (63,47) if still else (96,64)
                stem = f"{fmt}-still{still}"
                src = fixtures/(stem+".avif")
                encode = [ff,"-v","error","-y","-f","lavfi","-i",f"testsrc=size={w}x{h}:rate=1",
                          "-frames:v","1","-pix_fmt",fmt,"-c:v","libaom-av1","-cpu-used","8",
                          "-threads","1","-still-picture",str(still),"-f","avif",src]
                run(encode)
                data = src.read_bytes()
                ref = json.loads(run([fp,"-v","error","-select_streams","v:0","-show_streams",
                                      "-show_packets","-show_data_hash","sha256","-of","json",src]))
                require(len(ref["streams"])==len(ref["packets"])==1,stem+" single stream/packet")
                stream,packet = ref["streams"][0],ref["packets"][0]
                require(stream["codec_name"]=="av1" and stream["pix_fmt"]==fmt and
                        (stream["width"],stream["height"])==(w,h) and "K" in packet["flags"],
                        stem+" independent stream geometry/format/keyframe")
                pos,n = int(packet["pos"]),int(packet["size"])
                require(0<=pos<len(data) and 0<n<=len(data)-pos,stem+" reference extent")
                payload = data[pos:pos+n]
                digest = sha(payload)
                require(packet["data_hash"].lower()=="sha256:"+digest,stem+" reference packet hash")
                cp,ce = config_location(data)
                conf = data[cp:ce]
                require(len(conf)>=4 and stream["extradata_hash"].lower()=="sha256:"+sha(conf),
                        stem+" reference configuration bytes")
                depth,mono,sx,sy = pixel_format(fmt)
                profile = {"Main":0,"High":1,"Professional":2}[stream["profile"]]
                expected = {"id":int(stream["id"],0),"width":w,"height":h,
                            "profile":profile,"level":conf[1]&31,"depth":depth,"monochrome":mono,
                            "subsampling_x":sx,"subsampling_y":sy,"bytes":n,
                            "extents":[[pos,n]],"obus":obus(payload)}
                # Actual decodability triangulated by independent decoders.
                decode = [ff,"-v","error","-threads","1","-c:v"]
                raw = []
                for decoder in ("libdav1d","libaom-av1"):
                    raw.append(run(decode+[decoder,"-i",src,"-frames:v","1","-pix_fmt",fmt,
                                           "-f","rawvideo","pipe:1"]))
                samples = w*h + (0 if mono else 2*((w+(1<<sx)-1)>>sx)*((h+(1<<sy)-1)>>sy))
                require(len(raw[0])==samples*(1 if depth==8 else 2) and raw[0]==raw[1],
                        stem+" independent decoded planes")
                output = root/"native.obu"
                output.unlink(missing_ok=True)
                got = json.loads(run([probe,src,output]))
                require(got==expected, f"{stem} native metadata differs: {got} != {expected}")
                require(output.read_bytes()==payload and src.read_bytes()==data,stem+" native bytes/source")
                report["positive"].append({"file":src.name,"sha256":sha(data),"expected":expected,
                    "obu_sha256":digest,"reference_config_sha256":sha(conf),
                    "reference_yuv_sha256":sha(raw[0]),"encoder_command":[str(x) for x in encode]})
                save()
                print(stem,"container/packet/config/OBU PASS",flush=True)
                # Negatives derived from genuine encoded input, not invented positive samples.
                if fmt in ("yuv420p","yuv444p10le","gray12le"):
                    cases = []
                    def mutation(label,offset,value,code):
                        changed = bytearray(data)
                        changed[offset:offset+len(value)] = value
                        cases.append((label,bytes(changed),code))
                    mutation("bad-config",cp,b"\x01",2)
                    mutation("unknown-profile",cp+1,bytes([(conf[1]&31)|0xe0]),3)
                    mutation("forbidden-obu",pos,bytes([data[pos]|128]),2)
                    mutation("sequence-brand",8,b"avis",3)
                    cases.append(("truncated",data[:-1],2))
                    for label,changed,code in cases:
                        bad = fixtures/(stem+"-"+label+".avif")
                        bad.write_bytes(changed)
                        output.unlink(missing_ok=True)
                        p = subprocess.run([str(probe),str(bad),str(output)],capture_output=True,timeout=30)
                        require(p.returncode==code and not output.exists() and bad.read_bytes()==changed,
                                f"{bad.name}: expected exit {code}, got {p.returncode}: {p.stderr!r}")
                        report["negative"].append({"file":bad.name,"sha256":sha(changed),"exit":code})
                        save()
        require(len(report["positive"])==24 and len(report["negative"])==30,"coverage count")
        # Lock same-run tool identities: no unnoticed tool replacement during corpus generation.
        require(all(fingerprint(n)==tools[n] for n in tools),"oracle tooling changed during run")
        manifest = {k:report[k] for k in ("revision","positive","negative")}
        (fixtures/"manifest.json").write_text(json.dumps(manifest,indent=2)+"\n")
        report["status"]="PASS"
        print("Real AVIF direct primary: 24/24 exact; 30/30 classified negatives PASS",flush=True)
    except Exception as e:
        report["error"]=str(e)
        raise
    finally:
        save()

if __name__=="__main__":
    main()
