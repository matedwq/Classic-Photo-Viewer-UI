"""Pentax K-3 III with three equal-sized Bayer exposures. Pin the primary."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile
from camera_corpus import digest, replay, require

sample = {
    "path": "primary.pef",
    "url": "https://raw.pixls.us/getfile.php/5835/nice/Pentax%20-%20K-3%20Mark%20III%20-%2014bit%20(3:2).PEF",
    "bytes": 89328835,
    "sha256": "f90d749cb1a8aa02aad3645a2aa97ac548e240a00d2d4ce2b0674c5a407f581b",
    "shape": [4224, 6304],
    "sensor_sha256": "39d48529e01a4f9a5ff9d65a49bb8e7b8404ecde54fcd00032529ae86a8a0b62",
}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("build", type=Path)
    parser.add_argument("cache", type=Path)
    parser.add_argument("--fetch", action="store_true")
    parser.add_argument("--com", action="store_true")
    args = parser.parse_args()
    args.cache.mkdir(parents=True, exist_ok=True)
    root = args.build.resolve()
    args.probe = root / "camera_raw_tests"
    with tempfile.TemporaryDirectory(dir=args.cache) as tmp:
        result = replay(args, sample, "pef", Path(tmp) / "sensor")
        require((result["width"], result["height"]) == (6224, 4160), "crop")
        print("PEF primary sensor SHA-256, render and properties PASS")
        if args.com:
            raw = args.cache / sample["path"]
            for edge in (96, 256, 512):
                raster = Path(tmp) / "preview"
                output = json.loads(subprocess.check_output([
                    root / "thumbnail_com_probe.exe", root / "ClassicPhotoThumbnail.dll",
                    raw, str(edge), raster], timeout=60))
                w, h = output["width"], output["height"]
                require(output["status"] == "PASS" and max(w, h) == edge and min(w, h) > edge // 2
                        and raster.stat().st_size == w*h*4 and len(set(raster.read_bytes())) > 32,
                        "PEF COM thumbnail")
                print(output)
            require(digest(raw) == sample["sha256"], "file changed")


if __name__ == "__main__":
    main()
