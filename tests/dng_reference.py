"""Independent test inputs only. No photos are included in the release."""
import hashlib, pathlib, urllib.request, rawpy, tifffile
sources = [
    ("raw.githubusercontent.com/syoyo/tinydng/a11d4f6d93ea1275b4ed83b34ecba62d779a5b73/colorchart.dng", "97397cf2cf83af59e0a58b74ca95d1ad3ed95415"),
    ("raw.githubusercontent.com/photoprism/photoprism/720ecdb35c55241efed29caa05f5be4e653a11de/assets/samples/canon_eos_6d.dng", "3d7efc3651f9acfa41f678cea2568bfa0c316356"),
    ("media.githubusercontent.com/media/imazen/codec-corpus/370c70db1afef36792b0234814801e5d9a0968b4/raw-conformance/valid/bayer/iphone12pro.dng", ""),
]
for url, blob in sources:
    try:
        name = pathlib.Path(url.split('/')[-1])
        data = urllib.request.urlopen('https://' + url,timeout=45).read()
        if blob:
            assert hashlib.sha1(b'blob %d\0'%len(data)+data).hexdigest()==blob
        name.write_bytes(data)
        print(name,len(data),hashlib.sha256(data).hexdigest())
        with tifffile.TiffFile(name) as tif:
            for page in list(tif.pages) + list(tif.pages[0].pages or []):
                print(page.shape,[(k.code,str(k.value)[:76]) for k in page.tags.values() if k.code in (254,258,259,262,273,274,277,278,322,323,324,33422,50706,50707,50714,50717,50719,50720,50721,50722,50728,50829,51008,51009,51022)])
        with rawpy.imread(str(name)) as r:
            print(name, r.raw_image.shape,r.raw_pattern,r.black_level_per_channel,r.white_level)
            r.raw_image.tofile(str(name)+'.u16')
    except Exception as ex:
        print("Sample:",ex)
