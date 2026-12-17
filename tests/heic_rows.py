"""Generate independent IDR row streams and raw YUV oracles for both OS jobs."""
from pathlib import Path
from heif_direct_main10 import wrap_main10
import hashlib,sys,subprocess

ffmpeg,root=sys.argv[1],Path(sys.argv[2])
root.mkdir(parents=True,exist_ok=True)
for case in range(4):
    depth=8 if case<3 else 10
    fmt="yuv420p" if depth==8 else "yuv420p10le"
    w,h=384,256
    params=("log-level=error:pools=2:frame-threads=1:ctu=32:min-cu-size=8:tskip=0:"
            "repeat-headers=1:info=0:qp=23:ipratio=1.0:aq-mode=0:bframes=0:rc-lookahead=0:"
            "keyint=2:min-keyint=1:scenecut=0:open-gop=0:wpp="+str(int(case!=1)))
    if case:params+=":scaling-list=default"
    out=root/str(case)
    # Keep a second picture to select a Main profile, package just the IDR.
    cmd=[ffmpeg,"-v","error","-f","lavfi","-i",f"testsrc2=size={w}x{h}:rate=1,format={fmt}",
         "-frames:v","2","-c:v","libx265","-preset","ultrafast","-x265-params",params,"-f","hevc","pipe:1"]
    stream=subprocess.run(cmd,check=True,capture_output=True,timeout=90).stdout
    out.with_suffix(".heic").write_bytes(wrap_main10(stream,w,h,depth))
    decoded=subprocess.run([ffmpeg,"-v","error","-f","hevc","-i","pipe:0","-frames:v","1","-f","rawvideo",
                            "-pix_fmt",fmt,"pipe:1"],input=stream,check=True,capture_output=True,timeout=90).stdout
    assert len(decoded)==w*h*3//2*(1 if depth==8 else 2)
    out.with_suffix(".yuv").write_bytes(decoded)
    print(case,depth,hashlib.sha256(decoded).hexdigest())
