"""Development-only Canon fixtures. Run with --reference for independent pixels."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import time
import urllib.request

# Hashes of complete LE uint16 sensor arrays from rawpy 0.28.0.
fixtures = [
    ("https://media.githubusercontent.com/media/imazen/codec-corpus/370c70db1afef36792b0234814801e5d9a0968b4/raw-conformance/valid/bayer/canon_350d.cr2",
     "8cbb84e04d93b005fe082da9c954122a612b5281af00aa088d767850f343fd38",
     "bcaa2532c1336bffb1c0cfede546c6bd23621b8a0db754fdd9d7591bb5f6840c",
     (52, 19, 3456, 2304), 256),
    ("https://raw.githubusercontent.com/letmaik/rawpy/728a5aaee1e01a6e65cbc14885fc0e9d4fc47986/test/RAW_CANON_5DMARK2_PREPROD.CR2",
     "0da28f6f2718ea82fdf95c35a1790597a3a7ecbe328a3f5b60a05f4e95e380e6",
     "3ea8ab3946e5866470e59d4d95db311251a27723c63e743977b33abb23805648",
     (168, 56, 5616, 3744), 1024),
    ("https://rawsamples.ch/raws/canon/RAW_CANON_EOS_5DS.CR2",
     "8d24674dc6845efd89fc0df8cc0f6a79a6fde891e26026dd52e35768ef6fa6b3",
     "83f61b066f87c8b5c22894ddf6a87fe5795c19110df4e9829dd4a05094ca129a",
     (196, 100, 8688, 5792), 2048),
    ("https://raw.pixls.us/getfile.php/2974/nice/Canon%20-%20EOS%205DS%20R%20-%20RAW%20(3:2).CR2",
     "01b94b0586419d64894ccdf2e7b9f1defeedc7b51dfcd306c622fe784181a9b8",
     "4d7c8c4e1c5b892de1d5b5dd9a8cba3e3666d04cec7fc3aa1ca1ce1d73e1a816",
     (196, 100, 8688, 5792), 2048),
]

def compare(path, out, crop, black):
    import rawpy
    import numpy as np
    left, top, w, h = crop
    with rawpy.imread(str(path)) as ref:
        sensor = np.fromfile(out / "sensor.u16", "<u2").reshape(ref.raw_image.shape)
        np.testing.assert_array_equal(sensor, ref.raw_image)
        print(sensor.size, "sensor samples exact")
        # These cameras report full-resolution crop boundaries in SensorInfo.
        data = ref.raw_image[top:top+h, left:left+w].astype(float)
        data = np.clip((data-black)/(ref.white_level-black), 0, 1)
        pattern = np.array([0, 1, 2, 1])[ref.raw_pattern]
        mosaic = pattern[(np.arange(h)[:, None]+top-ref.sizes.top_margin)%2,
                         (np.arange(w)[None, :]+left-ref.sizes.left_margin)%2]
        xyz = np.linalg.inv(ref.rgb_xyz_matrix[:3].astype(float))
        r, g1, b, g2 = ref.camera_whitebalance
        neutral = np.array([(g1+g2)/(2*r), 1., (g1+g2)/(2*b)])
    cone = np.array([[.8951,.2664,-.1614],[-.7502,1.7135,.0367],[.0389,-.0685,1.0296]])
    adapt = np.linalg.inv(cone) @ np.diag((cone @ [.95047,1,1.08883])/(cone @ xyz @ neutral)) @ cone
    rgb = np.array([[3.2404542,-1.5371385,-.4985314],[-.969266,1.8760108,.041556],[.0556434,-.2040259,1.0572252]])
    m = rgb @ adapt @ xyz * max(neutral)
    actual = np.fromfile(out / "display.bgra", np.uint8).reshape(h,w,4)
    if not np.all(actual[:,:,3] == 255):
        raise ValueError("alpha mismatch")
    peak = total = 0
    # Bilinear interpolation as masked box filtering with reflected borders.
    for y in range(0,h,64):
        height = min(64,h-y)
        rows = np.arange(y-1,y+height+1)
        rows[rows<0] = 1
        rows[rows==h] = h-2
        def box(a):
            a = np.pad(a.astype(float), ((0,0),(1,1)), mode='reflect')
            return sum(a[i:i+height,j:j+w] for i in range(3) for j in range(3))
        planes = []
        for c in range(3):
            mask = mosaic[rows]==c
            planes.append(np.where(mask[1:-1],data[y:y+height],box(data[rows]*mask)/box(mask)))
        linear = np.clip(np.stack(planes,axis=-1) @ m.T,0,1)
        expected = np.rint(255*np.where(linear<=.0031308,12.92*linear,1.055*linear**(1/2.4)-.055))
        err = np.abs(actual[y:y+height,:,2::-1]-expected)
        peak = max(peak,err.max())
        total += err.sum()
    mean = total/(w*h*3)
    print(w,h,"display peak",peak,"mean",mean)
    if peak > 1 or mean > .03:
        raise ValueError("display mismatch")

def run(probe, directory, reference, com=False):
    for url,digest,sensor,crop,black in fixtures:
        path = directory / ('canon-5ds-r.CR2' if '2974/nice/' in url else url.rsplit('/',1)[1])
        if not path.exists():
            for attempt in range(3):
                try:
                    source = url.replace('https://rawsamples.ch/', 'https://www.rawsamples.ch/') if attempt == 1 else url
                    request = urllib.request.Request(source, headers={'Cache-Control': 'no-cache'} if attempt else {})
                    with urllib.request.urlopen(request, timeout=120) as response:
                        content = response.read(80*1024*1024)
                    if hashlib.sha256(content).hexdigest()!=digest:
                        raise ValueError(f"fixture hash mismatch for {path.name} ({len(content)} bytes)")
                    with path.open('xb') as f:
                        f.write(content)
                    break
                except (OSError, ValueError):
                    if attempt==2:
                        raise
                    time.sleep(3)
        if hashlib.sha256(path.read_bytes()).hexdigest()!=digest:
            raise ValueError("fixture hash mismatch")
        with tempfile.TemporaryDirectory(dir=directory) as tmp:
            out = Path(tmp)
            subprocess.run([str(probe),str(path),str(out)],check=True)
            if hashlib.sha256((out/"sensor.u16").read_bytes()).hexdigest()!=sensor:
                raise ValueError("sensor hash mismatch")
            if com:
                for edge in (96, 256, 512):
                    target = out / "bitmap"
                    data = json.loads(subprocess.check_output([
                        probe.parent / "thumbnail_com_probe.exe",
                        probe.parent / "ClassicPhotoThumbnail.dll",
                        path, str(edge), target], timeout=60))
                    w, h = data["width"], data["height"]
                    if (data["status"] != "PASS" or max(w, h) != edge or min(w, h) <= edge // 2
                            or target.stat().st_size != w*h*4 or len(set(target.read_bytes())) < 32):
                        raise ValueError("COM thumbnail mismatch")
                    print(path.name, edge, data, flush=True)
            if reference:
                compare(path,out,crop,black)
        if hashlib.sha256(path.read_bytes()).hexdigest()!=digest:
            raise ValueError("input changed")
        print(path.name, "PASS", flush=True)

if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("probe",type=Path)
    parser.add_argument("directory",type=Path)
    parser.add_argument("--reference",action="store_true")
    parser.add_argument("--com",action="store_true")
    args=parser.parse_args()
    args.directory.mkdir(exist_ok=True,parents=True)
    run(args.probe.resolve(),args.directory.resolve(),args.reference,args.com)
