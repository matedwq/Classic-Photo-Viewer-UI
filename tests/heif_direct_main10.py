"""Test-only direct x265 Main10 IDR fixture. No native codec code or header rewriting."""
import re
import subprocess

def be(v,n):return v.to_bytes(n,"big")
def box(t,d):return be(8+len(d),4)+t+d
def full(v=0,f=0):return bytes([v])+be(f,3)

def wrap_main10(stream,w,h,depth=10,extra_properties=()):
    units=[n for n in re.split(rb"\x00\x00\x00\x01|\x00\x00\x01",stream) if n]
    params={};idr=None;later=0
    for n in units:
        assert len(n)>=2 and not n[0]&128 and n[1]==1,"unexpected NAL header"
        t=(n[0]>>1)&63
        if idr is None:
            if t in (32,33,34):
                assert t not in params;params[t]=n
            elif t<32:
                assert t in (19,20) and len(n)>2 and n[2]&128,"first picture must be a single independent IDR"
                idr=n
        elif t<32:
            assert len(n)>2 and n[2]&128 and t not in (19,20),"unexpected additional slice/IDR"
            later+=1
    assert set(params)=={32,33,34} and idr and later==1,"expected exactly two pictures"
    # Copy actual profile/tier/compatibility/constraints/level from SPS PTL.
    # The original EBSP NAL units are preserved byte-for-byte in hvcC and mdat.
    rbsp=params[33][2:].replace(b"\0\0\3",b"\0\0")
    assert (rbsp[0]>>1)&7==0,"unexpected temporal layers"
    ptl=rbsp[1:13];assert len(ptl)==12 and ptl[0]&31==(2 if depth==10 else 1),"unexpected emitted Main/Main10 profile"
    hv=bytes([1])+ptl+b"\xf0\x00\xfc\xfd"+bytes([0xf8+depth-8]*2)+b"\0\0"+bytes([0x08|((rbsp[0]&1)<<2)|3,3])
    hv+=b"".join(bytes([128|t])+be(1,2)+be(len(params[t]),2)+params[t] for t in (32,33,34))
    sample=be(len(idr),4)+idr
    ft=box(b"ftyp",b"heic"+be(0,4)+b"mif1heic")
    hdlr=box(b"hdlr",full()+be(0,4)+b"pict"+bytes(12)+b"\0")
    pitm=box(b"pitm",full()+be(1,2))
    inf=box(b"iinf",full()+be(1,2)+box(b"infe",full(2)+be(1,2)+be(0,2)+b"hvc1\0"))
    props=box(b"hvcC",hv)+box(b"ispe",full()+be(w,4)+be(h,4))+box(b"pixi",full()+bytes([3,depth,depth,depth]))
    flags=[0x81,0x82,3]
    for t,payload,essential in extra_properties:
        props+=box(t,payload)
        index=len(flags)+1
        assert index<128
        flags.append(index|(128 if essential else 0))
    assoc=box(b"ipma",full()+be(1,4)+be(1,2)+bytes([len(flags),*flags]))
    iprp=box(b"iprp",box(b"ipco",props)+assoc)
    def meta(offset):
        loc=box(b"iloc",full()+b"\x44\x00"+be(1,2)+be(1,2)+be(0,2)+be(1,2)+be(offset,4)+be(len(sample),4))
        return box(b"meta",full()+hdlr+pitm+loc+inf+iprp)
    m=meta(len(ft)+len(meta(0))+8)
    return ft+m+box(b"mdat",sample)

def encode_main10(x265,path,w,h,qp,pattern,depth=10,sao=False,color_args=()):
    # Two identical input frames deliberately prevent still/intra-only profile
    # selection. Only the first IDR is packaged; the second P frame is discarded.
    yuv=path.with_suffix(".yuv");stream=path.with_suffix(".hevc")
    frame=bytearray()
    for c in range(3):
        s=2 if c else 1
        for y in range(h//s):
            for x in range(w//s):
                v=72+c*35
                if pattern==2:v+=(x//8%4)*5+(y//8%4)*4+(x+y)%5
                elif pattern==3:v+=(x//16%3)*11+(y//16%3)*7+(x*3+y*5+x*y%11)%13
                elif pattern==4:
                    # Broad tone ramp and smooth curved contours, distinct
                    # chroma gradients and deterministic fine texture.
                    v=24+((x*3+y*2+c*41)//3)%192
                    if (x-w//(2*s))**2+(y-h//(2*s))**2<(min(w,h)//(3*s))**2:
                        v=min(250,v+23)
                    v=max(0,min(255,v+(x*y+3*x+7*y)%7-3))
                else:raise ValueError("pattern")
                frame+=(v<<(depth-8)).to_bytes(2 if depth>8 else 1,"little")
    yuv.write_bytes(frame*2)
    cmd=[str(x265),"--input",str(yuv),"--output",str(stream),"--input-res",f"{w}x{h}",
         "--input-csp","i420","--input-depth",str(depth),"--output-depth",str(depth),"--fps","1",
         "--frames","2","--profile","main10" if depth==10 else "main","--preset","ultrafast",
         "--pools","none","--frame-threads","1","--keyint","2","--min-keyint","1",
         "--bframes","0","--rc-lookahead","0","--no-open-gop","--no-scenecut",
         "--qp",str(qp),"--ipratio","1.0","--aq-mode","0","--no-cutree",
         "--ctu","64","--min-cu-size","8","--no-wpp","--no-tskip",
         "--repeat-headers","--no-info","--deblock","0:0","--sao" if sao else "--no-sao"]
    cmd.extend(color_args)
    q=subprocess.run(cmd,capture_output=True,text=True,timeout=120)
    path.with_suffix(".encoder.log").write_text(q.stdout+"\n"+q.stderr)
    q.check_returncode()
    path.write_bytes(wrap_main10(stream.read_bytes(),w,h,depth))
    yuv.unlink()
    return cmd[1:]
