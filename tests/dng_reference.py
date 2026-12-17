"""Independent test inputs only. No photos are included in the release."""
import hashlib, pathlib, urllib.request, rawpy, tifffile
sources = [
    ("raw.githubusercontent.com/syoyo/tinydng/a11d4f6d93ea1275b4ed83b34ecba62d779a5b73/colorchart.dng", "97397cf2cf83af59e0a58b74ca95d1ad3ed95415"),
    ("raw.githubusercontent.com/photoprism/photoprism/720ecdb35c55241efed29caa05f5be4e653a11de/assets/samples/canon_eos_6d.dng", "3d7efc3651f9acfa41f678cea2568bfa0c316356"),
    ("media.githubusercontent.com/media/imazen/codec-corpus/370c70db1afef36792b0234814801e5d9a0968b4/raw-conformance/valid/bayer/iphone12pro.dng", ""),
]
digests=['592dba160b03770752667847f60ef07e9d96c17bf841e78e2b0cb5cbc5616edd',
         'e5a7adfb8f7fbe43a31e637dab5bc161ed4af2c128f76bc1eb04162373893ecf',
         'e91e77a4533ed7cce551d83330676ea5c47dd5e55fb38adda7819366afdbdfc2']
import io, time, numpy as np
from PIL import Image
for (url, blob),digest in zip(sources,digests,strict=True):
    name = pathlib.Path(url.split('/')[-1])
    for attempt in range(3):
        try:
            with urllib.request.urlopen('https://' + url,timeout=60) as stream:
                data = stream.read(32*1024*1024)
            break
        except OSError:
            if attempt == 2:
                raise
            time.sleep(3)
    if blob:
        assert hashlib.sha1(b'blob %d\0'%len(data)+data).hexdigest()==blob
    assert hashlib.sha256(data).hexdigest()==digest
    name.write_bytes(data)
    print(name,len(data),digest)
    if name.name=='canon_eos_6d.dng':
        with tifffile.TiffFile(name) as tif:
            raw=tif.pages[0].pages[0]
            h,w=raw.imagelength,raw.imagewidth
            rgb=np.empty((h,w,3),np.uint8)
            for index,(pos,n) in enumerate(zip(raw.dataoffsets,raw.databytecounts,strict=True)):
                tile=np.array(Image.open(io.BytesIO(data[pos:pos+n])).convert('RGB'))
                y,x=divmod(index,(w+raw.tilewidth-1)//raw.tilewidth)
                y*=raw.tilelength
                x*=raw.tilewidth
                rgb[y:y+raw.tilelength,x:x+raw.tilewidth]=tile[:h-y,:w-x]
            rgb.tofile(str(name)+'.rgb')
    with rawpy.imread(str(name)) as r:
        print(name,r.raw_image.shape,r.black_level_per_channel,r.white_level)
        r.raw_image.tofile(str(name)+'.u16')
