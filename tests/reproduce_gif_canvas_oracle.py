"""Optional developer tool. Reproduce pinned GIF89a canvas hashes with Pillow
12.3.0. No native decoder output involved. Extract compressed rectangles into
standalone GIFs; use Pillow only to decode each rectangle, then independently
apply logical-screen disposal. Compare original Pillow whole-GIF behavior.
"""
import ast
import base64
import hashlib
import io
import pathlib
import struct
from PIL import Image, __version__

assert __version__=="12.3.0",__version__
source=pathlib.Path(__file__).with_name("verify_gif_canvas_pillow.py")
tree=ast.parse(source.read_text(encoding="utf-8"))
def value(name):
    return ast.literal_eval(next(n.value for n in tree.body if isinstance(n,ast.Assign) and any(isinstance(t,ast.Name) and t.id==name for t in n.targets)))
def sha(b):
    return hashlib.sha256(b).hexdigest()
def bgra(im):
    return bytes(v for r,g,b,a in im.convert("RGBA").get_flattened_data() for v in ((b,g,r,a) if a else (0,0,0,0)))
def read_frames(b):
    w,h,flags,bg,_=struct.unpack_from("<HHBBB",b,6)
    p=13
    gct=b[p:p+3*(2<<(flags&7))] if flags&128 else b""
    p+=len(gct)
    background=tuple(gct[3*bg:3*bg+3])+(255,) if gct else (0,0,0,0)
    frames=[]
    gce=None
    def blocks(p):
        start=p
        while b[p]:
            p+=1+b[p]
        return b[start:p+1],p+1
    while p<len(b):
        tag=b[p];p+=1
        if tag==59:
            break
        if tag==33:
            label=b[p];p+=1
            data,p=blocks(p)
            if label==249:
                gce=data
            continue
        assert tag==44
        x,y,fw,fh,f=struct.unpack_from("<HHHHB",b,p)
        p+=9
        table=b[p:p+3*(2<<(f&7))] if f&128 else gct
        if f&128:
            p+=len(table)
        mn=b[p];p+=1
        z,p=blocks(p)
        header=b"GIF89a"+struct.pack("<HHBBB",fw,fh,0x80|((len(table)//3).bit_length()-2),0,0)+table
        control=b"\x21\xf9"+gce if gce else b""
        rectangle=header+control+b"\x2c"+struct.pack("<HHHHB",0,0,fw,fh,f&64)+bytes([mn])+z+b"\x3b"
        im=Image.open(io.BytesIO(rectangle)).convert("RGBA")
        transparent=gce is not None and bool(gce[1]&1)
        disposal=(gce[1]>>2)&7 if gce else 0
        frames.append((x,y,im,disposal,transparent))
        gce=None
    return w,h,background,frames

for name,loop,b64,source_hash,pixel_hash in value("fixtures"):
    b=base64.b64decode(b64,validate=True)
    assert sha(b)==source_hash
    w,h,background,frames=read_frames(b)
    initial=(0,0,0,0) if frames[0][4] else background
    canvas=Image.new("RGBA",(w,h),initial)
    spec=[]
    for x,y,im,dispose,_ in frames:
        previous=canvas.copy()
        canvas.alpha_composite(im,(x,y))
        spec.append(bgra(canvas))
        if dispose==2:
            canvas.paste(initial,(x,y,x+im.width,y+im.height))
        elif dispose==3:
            canvas=previous
    header=struct.pack("<IIII",w,h,len(frames),loop)
    expected=header+b"".join(spec)*2
    assert sha(expected)==value("spec_hashes")[name]
    original=Image.open(io.BytesIO(b))
    whole=[]
    for i in range(original.n_frames):
        original.seek(i)
        whole.append(bgra(original))
    pillow=header+b"".join(whole)*2
    assert sha(pillow)==pixel_hash
    print(name,"spec",sha(expected),"Pillow",sha(pillow),"differing pixels",sum(expected[i:i+4]!=pillow[i:i+4] for i in range(16,len(expected),4)))
