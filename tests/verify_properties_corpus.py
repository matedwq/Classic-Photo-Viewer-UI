"""Independent file encoders/previously qualified actual files, no production metadata oracle.
Expectations come from encoder parameters, not the candidate output.
"""
import hashlib, json, os, pathlib, shutil, struct, subprocess, sys, zlib
build=pathlib.Path(sys.argv[1]).resolve()
out=build/"properties-corpus"
out.mkdir(parents=True,exist_ok=True)
rows={}
def add(name,data,fmt,w,h,**fields):
    assert name not in rows
    (out/name).write_bytes(data)
    rows[name]={"Format":fmt,"Resolution":f"{w} x {h}",**fields}
def absent():
    return {"Manufacturer":"@absent","Capture date":"@absent","@camera_rows":"0"}
def chunk(t,b):
    return struct.pack(">I",len(b))+t+b+struct.pack(">I",zlib.crc32(t+b))
sig=b"\x89PNG\r\n\x1a\n"
w,h=8,4
rgb=bytes([11,44,90])*w
rgba=bytes([11,44,90,123])*w
def pnghead(depth=8,color=2):
    return sig+chunk(b"IHDR",struct.pack(">IIBBBBB",w,h,depth,color,0,0,0))
def data(row):
    return zlib.compress((b"\0"+row)*h)
def exif(make=b"Fixture Camera\0",model=b"Fixture Model\0"):
    # Classic LE IFD0 with two ASCII strings; an opaque unknown MakerNote
    # is in a separate ExifIFD. No camera timestamps are invented.
    # Align both out-of-line ASCII values and the nested IFD to word boundaries.
    makepad=b"\0"*(len(make)%2)
    modeloff=50+len(make)+len(makepad)
    modelpad=b"\0"*(len(model)%2)
    exifoff=modeloff+len(model)+len(modelpad)
    assert modeloff%2==exifoff%2==0
    root=struct.pack("<H",3)
    root+=struct.pack("<HHII",271,2,len(make),50)
    root+=struct.pack("<HHII",272,2,len(model),modeloff)
    root+=struct.pack("<HHII",34665,4,1,exifoff)+struct.pack("<I",0)
    assert len(root)==42
    note=b"UnknownMakerNote"
    # An independently known EXIF version proves that the nested directory
    # was actually visited, while the unknown MakerNote must not produce rows.
    # Six entries, followed by opaque MakerNote and a distinct aligned
    # interoperability directory. Exact values come from the encoder here.
    noteoff=exifoff+2+6*12+4
    notepad=b"\0"*(len(note)%2)
    interopoff=noteoff+len(note)+len(notepad)
    ed=struct.pack("<H",6)+struct.pack("<HHI4s",36864,7,4,b"0232")
    ed+=struct.pack("<HHI",37385,3,1)+struct.pack("<H",95)+b"\0\0"
    ed+=struct.pack("<HHII",37500,7,len(note),noteoff)
    ed+=struct.pack("<HHII",40965,4,1,interopoff)
    ed+=struct.pack("<HHI",41985,3,1)+b"\0"*4
    ed+=struct.pack("<HHI",41996,3,1)+struct.pack("<H",1)+b"\0\0"
    ed+=struct.pack("<I",0)+note+notepad
    ed+=struct.pack("<H",2)+struct.pack("<HHI4s",1,2,4,b"R98\0")+struct.pack("<HHI4s",2,7,4,b"0100")+struct.pack("<I",0)
    return b"II"+struct.pack("<HI",42,8)+root+make+makepad+model+modelpad+ed
camera={"Manufacturer":"Fixture Camera","Model":"Fixture Model","EXIF version":"0232","Flash":"Fired","Flash mode":"Auto","Flash return detection":"Detected","Flash function":"Present","Red-eye reduction":"Yes","Custom rendering":"Normal process","Subject distance range":"Macro","Interoperability index":"R98","Interoperability version":"0100","Capture date":"@absent","@camera_rows":"12"}
p=pnghead()+chunk(b"pHYs",struct.pack(">IIB",11811,11811,1))+chunk(b"sRGB",b"\0")+chunk(b"eXIf",exif())+chunk(b"IDAT",data(rgb))+chunk(b"IEND",b"")
add("png-exif.wrong",p,"PNG",w,h,**{"Codec":"DEFLATE","Bit depth":"8 bits per sample","Color model":"RGB","DPI":"299.9994 x 299.9994","Color profile":"sRGB","Compression":"Lossless",**camera})
p=pnghead(8,6)+chunk(b"eXIf",b"II\x2a\0\xff\xff\xff\xff")+chunk(b"IDAT",data(rgba))+chunk(b"IEND",b"")
add("png-malformed-exif.wrong",p,"PNG",w,h,**{"Alpha":"Alpha channel","Bit depth":"8 bits per sample",**absent()})
p=pnghead(16,6)+chunk(b"IDAT",data(struct.pack(">HHHH",1234,3456,4567,30000)*w))+chunk(b"IEND",b"")
add("png-rgba16.wrong",p,"PNG",w,h,**{"Alpha":"Alpha channel","Bit depth":"16 bits per sample",**absent()})
ctl=lambda seq,delay:chunk(b"fcTL",struct.pack(">IIIIIHHBB",seq,w,h,0,0,delay,100,0,0))
p=pnghead(8,6)+chunk(b"acTL",struct.pack(">II",2,3))+ctl(0,10)+chunk(b"IDAT",data(rgba))+ctl(1,20)+chunk(b"fdAT",struct.pack(">I",2)+data(bytes([70,8,50,200])*w))+chunk(b"IEND",b"")
add("apng.wrong",p,"APNG",w,h,**{"Frames":"2","Duration":"300 ms per play","Loop count":"3 total plays","Alpha":"Alpha channel",**absent()})
# BMP 24-bit, padded rows, 300 DPI declaration.
stride=(w*3+3)&~3
r=bytes([90,44,11])*w+b"\0"*(stride-w*3)
dib=struct.pack("<IiiHHIIiiII",40,w,h,1,24,0,stride*h,11811,11811,0,0)
bmp=struct.pack("<2sIHHI",b"BM",54+stride*h,0,0,54)+dib+r*h
add("bmp.wrong",bmp,"BMP",w,h,**{"Codec":"BI_RGB","Stored bits per pixel":"24","Alpha":"None","DPI":"299.9994 x 299.9994",**absent()})
# Real classic TIFF grayscale strips: Compression/SamplesPerPixel omitted,
# both have defined defaults; explicit bit depth and photometric.
for endian,name in [("<","tiff-le.wrong"),(">","tiff-be.wrong")]:
    def pack(fmt,*a):return struct.pack(endian+fmt,*a)
    off=8+2+7*12+4
    tags=[(256,4,w),(257,4,h),(258,3,8),(262,3,1),(273,4,off),(278,4,h),(279,4,w*h)]
    t=(b"II" if endian=="<" else b"MM")+pack("HI",42,8)+pack("H",len(tags))
    for tag,typ,val in tags:
        t+=pack("HHI",tag,typ,1)+(pack("H",val)+b"\0\0" if typ==3 else pack("I",val))
    t+=pack("I",0)+bytes(range(w*h))
    add(name,t,"TIFF",w,h,**{"Codec":"Uncompressed","Compression":"Uncompressed","Channels":"1","Bit depth":"8 bits per sample","Pages":"1",**absent()})
# Reuse independent libjpeg pairs with pinned integrity and dimensions.
jdir=out/"jpeg-export"
subprocess.run([str(build/"jpeg_progressive_tests"),str(jdir)],check=True,timeout=120)
for n,scan in [("1-baseline.jpg","Baseline sequential"),("1-progressive.jpg","Progressive")]:
    j=(jdir/n).read_bytes()
    payload=b"Exif\0\0"+exif()
    j=j[:2]+b"\xff\xe1"+struct.pack(">H",len(payload)+2)+payload+j[2:]
    add(n+".wrong",j,"JPEG",17,9,**{"Codec":"JPEG","Scan mode":scan,"Chroma subsampling":"4:2:0","Color model":"YCbCr","Alpha":"None",**camera})
# Separate decodable JPEGs with independently authored Canon-style IFDs;
# not camera-original samples. Keep the existing 19-image matrix unchanged.
def canon_exif(endian,mode):
    def pack(fmt,*args):return struct.pack(endian+fmt,*args)
    def entry(tag,typ,count,val):
        return pack("HHI",tag,typ,count)+(val if isinstance(val,bytes) else pack("I",val))
    make=b"Canon\0" if mode!="foreign" else b"NIKON\0"
    # IFD0: make and ExifIFD pointer. Make payload at 38, EXIF at 44.
    exifoff=44
    direct=b"Standard lens\0"
    exifcount=2 if mode=="precedence" else 1
    exifsize=2+12*exifcount+4
    directoff=exifoff+exifsize
    noteoff=directoff+(len(direct)+(len(direct)%2) if exifcount==2 else 0)
    tags=[(7,b"Firmware Version 1.2.3\0"),(9,b"ABC\0"),(0x95,b"Fixture lens\0"),(0x99,b"Ignored\0")]
    table=2+12*len(tags)+4
    entries=[];payload=b""
    for tag,value in tags:
        if len(value)<=4:val=value.ljust(4,b"\0")
        else:
            val=noteoff+table+len(payload)
            if mode=="bad-offset" and tag==7:val=0xffffffff
            payload+=value+b"\0"*(len(value)%2)
        entries.append(entry(tag,2,len(value),val))
    note=pack("H",len(tags))+b"".join(entries)+pack("I",0)+payload
    root=pack("H",2)+entry(271,2,len(make),38)+entry(34665,4,1,exifoff)+pack("I",0)+make
    ex=pack("H",exifcount)+entry(37500,7,len(note),noteoff)
    if exifcount==2:ex+=entry(42036,2,len(direct),directoff)
    ex+=pack("I",0)
    if exifcount==2:ex+=direct+b"\0"*(len(direct)%2)
    header=(b"II" if endian=="<" else b"MM")+pack("HI",42,8)
    assert len(header+root)==exifoff and len(header+root+ex)==noteoff
    return header+root+ex+note
for order,mode in [("<","valid"),(">","precedence"),("<","bad-offset"),(">","foreign")]:
    j=(jdir/"1-baseline.jpg").read_bytes()
    payload=b"Exif\0\0"+canon_exif(order,mode)
    j=j[:2]+b"\xff\xe1"+struct.pack(">H",len(payload)+2)+payload+j[2:]
    known=mode!="foreign"
    fields={"Manufacturer":"Canon" if known else "NIKON","Firmware version":"Firmware Version 1.2.3" if known and mode!="bad-offset" else "@absent",
        "Camera owner":"ABC" if known else "@absent","Lens model":("Standard lens" if mode=="precedence" else "Fixture lens") if known else "@absent",
        "Capture date":"@absent","@camera_rows":str(4 if known and mode!="bad-offset" else 3 if known else 1)}
    add("canon-"+mode+".wrong",j,"JPEG",17,9,**fields)
shutil.rmtree(jdir)
# Independently encoded stored GIFs qualified by the prior GIF oracle.
for name,w,h in [("transparent89a",7,5),("interlaced87a",33,19)]:
    g=(build/"gif-oracle"/(name+".gif")).read_bytes()
    add(name+".wrong",g,"GIF",w,h,**{"Codec":"LZW","Frames":"1","Alpha":"Transparent index declared" if name=="transparent89a" else "None",**absent()})
# Actual independently generated GIF animation: read only block boundaries,
# delays and loop extension for an independent expected count/duration.
g=(build/"gif-canvas"/"finite.gif").read_bytes()
gw,gh=struct.unpack_from("<HH",g,6)
pos=13+(3*(2<<(g[10]&7)) if g[10]&128 else 0)
frames=duration=pending=0;repeat=None
def blocks(pos):
    result=[]
    while g[pos]:
        n=g[pos];pos+=1;result.append(g[pos:pos+n]);pos+=n
    return result,pos+1
while g[pos]!=0x3b:
    if g[pos]==0x21:
        kind=g[pos+1];parts,pos=blocks(pos+2)
        if kind==0xf9:pending=struct.unpack_from("<H",parts[0],1)[0]*10
        if kind==0xff and parts[0]==b"NETSCAPE2.0":repeat=struct.unpack_from("<H",parts[1],1)[0]
    else:
        assert g[pos]==0x2c
        flag=g[pos+9];pos+=10
        if flag&128:pos+=3*(2<<(flag&7))
        _,pos=blocks(pos+1);frames+=1;duration+=pending;pending=0
assert frames==4 and repeat==2
add("gif-animation.wrong",g,"GIF",gw,gh,**{"Frames":str(frames),"Duration":f"{duration} ms per play","Loop count":"2 additional repeats",**absent()})
# Actual libtiff BigTIFF LE/BE generated and raster-qualified earlier in CI.
for order in ("l","b"):
    b=(build/"tiff-bigtiff"/f"libtiff-big-{order}-1-1-1-0.tif").read_bytes()
    add(f"bigtiff-{order}.wrong",b,"BigTIFF",35,19,**{"Codec":"Uncompressed","Color model":"RGB","Channels":"3","Bit depth":"8 bits per sample","Pages":"1",**absent()})
# Native-format properties checked against known external libwebp encoder parameters.
for alpha in (0,1):
    b=(build/"webp-lossless-full"/f"65x33-gradient-a{alpha}-p4.webp").read_bytes()
    fields={"Codec":"VP8L","Compression":"Lossless","Bit depth":"8 bits per sample","Color model":"RGB",**absent()}
    if alpha:fields["Alpha"]="Declared"
    add(f"webp-lossless-{alpha}.wrong",b,"WebP",65,33,**fields)
b=(build/"webp-vp8-final"/"valid"/"129x67-t1-p0.webp").read_bytes()
add("webp-lossy.wrong",b,"WebP",129,67,**{"Codec":"VP8","Compression":"Lossy","Color model":"YCbCr","Chroma subsampling":"4:2:0","Alpha":"None",**absent()})
# Same-run independent exact HEIF graph/raster oracle: both alpha variants.
manifest=json.loads((build/"heif-windows-fixtures"/"manifest.json").read_text())
assert manifest["revision"]==os.environ["GITHUB_SHA"]
for source,name,w,h,depth,grid in [("01.heic","heif-grid.wrong",127,125,8,True),("03.HEIF","heif-direct.wrong",64,64,10,False)]:
    b=(build/"heif-windows-fixtures"/source).read_bytes()
    assert hashlib.sha256(b).hexdigest()==next(x["sha256"] for x in manifest["files"] if x["name"]==source)
    fields={"Codec":"HEVC","Alpha":"Auxiliary alpha","Bit depth":f"{depth} bits per sample","Color model":"YCbCr","Chroma subsampling":"4:2:0","Compression":"@absent",**absent()}
    if not grid:fields["Visible resolution"]="64 x 64"
    add(name,b,"HEIF / HEIC",w,h,**fields)
# Same-run AVIF graph/raster oracle, including transformed grid transparency.
avif_dir=build/"avif-real"/"fixtures"/"avif-gui"
avif_manifest=json.loads((avif_dir/"manifest.json").read_text())
assert avif_manifest["revision"]==os.environ["GITHUB_SHA"]
for source,name,depth in [("01.avif","avif-grid.wrong",8),("03.AVIF","avif-direct.wrong",10)]:
    b=(avif_dir/source).read_bytes()
    assert hashlib.sha256(b).hexdigest()==next(x["sha256"] for x in avif_manifest["files"] if x["name"]==source)
    expected=(avif_dir/("01.bgra" if depth==8 else "03.bgra")).read_bytes()
    w,h=struct.unpack_from("<II",expected)
    assert len(expected)==8+w*h*4
    fields={"Codec":"AV1","Alpha":"Auxiliary alpha","Bit depth":f"{depth} bits per sample","Frames":"1","Compression":"@absent",**absent()}
    add(name,b,"AVIF",w,h,**fields)
(out/"expect.tsv").write_text("".join(f"{name}\t{k}\t{v}\n" for name,fields in rows.items() for k,v in fields.items()),encoding="ascii")
hashes={name:hashlib.sha256((out/name).read_bytes()).hexdigest() for name in rows}
(out/"sha256.tsv").write_text("".join(f"{name}\t{digest}\n" for name,digest in hashes.items()),encoding="ascii")
assert len(rows)==25, f"Expected exactly 25 fixtures, got {len(rows)}"
# Separate large, valid 24-bit BMP, 4096 x 4096; compact artifact due to
# constant rows. All digest expectations computed independently.
large_w=large_h=4096
large_stride=large_w*3
large_dib=struct.pack("<IiiHHIIiiII",40,large_w,large_h,1,24,0,large_stride*large_h,0,0,0,0)
large_path=out/"large-gui.bmp"
with large_path.open("wb") as f:
    f.write(struct.pack("<2sIHHI",b"BM",54+large_stride*large_h,0,0,54)+large_dib)
    row=bytes([17,61,113])*large_w
    for _ in range(large_h):f.write(row)
with (out/"gui-digests.tsv").open("w",encoding="ascii") as f:
    for name in [*rows,"large-gui.bmp"]:
        content=(out/name).read_bytes()
        fields={"File name":name,"Exact bytes":str(len(content)),"CRC32":f"{zlib.crc32(content):08x}"}
        fields.update({k.upper():hashlib.new(k,content).hexdigest() for k in ("md5","sha1","sha256","sha512")})
        for key,value in fields.items():f.write(f"{name}\t{key}\t{value}\n")
with (out/"sha256.tsv").open("a",encoding="ascii") as f:
    f.write(f"large-gui.bmp\t{hashlib.sha256(large_path.read_bytes()).hexdigest()}\n")
# Always retain expectations, exit status, stdout and stderr. In particular
# do not raise CalledProcessError before printing captured diagnostics.
report={"revision":os.environ["GITHUB_SHA"],"status":"IN_PROGRESS","fixtures":len(rows),"expectations":sum(map(len,rows.values())),"sha256":hashes,"expected":rows}
def save():
    (out/"report.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
save()
try:
    result=subprocess.run([str(build/"properties_corpus_probe"),str(out)],check=False,capture_output=True,text=True,timeout=180)
    (out/"probe.stdout.txt").write_text(result.stdout,encoding="utf-8")
    (out/"probe.stderr.txt").write_text(result.stderr,encoding="utf-8")
    print(result.stdout,flush=True)
    print(result.stderr,file=sys.stderr,flush=True)
    report["exit_code"]=result.returncode
    report["stdout"]=result.stdout
    report["stderr"]=result.stderr
    report["source_hashes_unchanged"]=all(hashlib.sha256((out/name).read_bytes()).hexdigest()==digest for name,digest in hashes.items())
    report["status"]="PASS" if result.returncode==0 and report["source_hashes_unchanged"] else "FAIL"
except Exception as exc:
    report["status"]="FAIL"
    report["exception"]=repr(exc)
    raise
finally:
    save()
if report["status"]!="PASS":
    raise SystemExit("Independent properties corpus FAIL; see per-fixture diagnostics above")
