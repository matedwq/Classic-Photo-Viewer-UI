"""Replay public Nikon originals against the sensor and the actual Windows provider."""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path
from camera_corpus import digest, replay, require

def main():
    cli = argparse.ArgumentParser()
    cli.add_argument("build", type=Path)
    cli.add_argument("cache", type=Path)
    cli.add_argument("--com", action="store_true")
    cli.add_argument("--fetch", action="store_true")
    cli.add_argument("--all", action="store_true")
    args = cli.parse_args()
    build = args.build.resolve()
    args.probe = build / "camera_raw_tests"
    args.cache.mkdir(parents=True, exist_ok=True)
    rows = json.loads(Path(__file__).with_name("nikon_replay.json").read_text())
    with tempfile.TemporaryDirectory(dir=args.cache) as work:
        for row in rows:
            name = row["path"]
            if not args.all and name not in ("DSC_2201.NEF", "_DSC4175.NEF"):
                continue
            result = replay(args, row, "nef", Path(work) / "sensor")
            require(result["thumb"] == "camera-small-jpeg", "Nikon thumbnail path")
            print(name, result, flush=True)
            if not args.com:
                continue
            original = args.cache / name
            for edge in (96, 256, 512):
                target = Path(work) / "bitmap"
                data = json.loads(subprocess.check_output([
                    build / "thumbnail_com_probe.exe", build / "ClassicPhotoThumbnail.dll",
                    original, str(edge), target], timeout=60))
                w, h = data["width"], data["height"]
                require(data["status"] == "PASS" and max(w, h) == edge and
                        min(w, h) > edge // 2 and target.stat().st_size == w*h*4, "COM output")
                require(len(set(target.read_bytes())) > 32, "blank thumbnail")
                print(name, edge, data, flush=True)
            require(digest(original) == row["sha256"], "provider changed source")

if __name__ == "__main__":
    main()
