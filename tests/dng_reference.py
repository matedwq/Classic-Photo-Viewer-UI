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
for (url, blob),digest in zip(sources,digests,strict=True):
    try:
        name = pathlib.Path(url.split('/')[-1])
        data = urllib.request.urlopen('https://' + url,timeout=45).read()
        if blob:
            assert hashlib.sha1(b'blob %d\0'%len(data)+data).hexdigest()==blob
        assert hashlib.sha256(data).hexdigest()==digest
        name.write_bytes(data)
        print(name,len(data),hashlib.sha256(data).hexdigest())
        with tifffile.TiffFile(name) as tif:
            for page in list(tif.pages) + list(tif.pages[0].pages or []):
                if page.subfiletype==0:
                    print("Calibration",[(k.code,str(k.value)[:240]) for k in page.tags.values() if k.code in (50721,50727,50730)])
                    if 51009 in page.tags: print("Opcode",page.tags[51009].value.hex()[:620])
                    print("Block",data[page.dataoffsets[0]:page.dataoffsets[0]+128].hex())
                    if 50712 in page.tags:print("LUT",page.tags[50712].value[:20])
        with rawpy.imread(str(name)) as r:
            print(name, r.raw_image.shape,r.raw_pattern,r.black_level_per_channel,r.white_level)
            print("Raw",name, r.raw_image.reshape(-1)[:20])
            r.raw_image.tofile(str(name)+'.u16')
    except Exception as ex:
        raise
