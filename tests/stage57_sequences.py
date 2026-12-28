"""Replay nine pinned movie files in the native player and thumbnail core."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument("player")
parser.add_argument("pixels")
parser.add_argument("--local", type=Path)
args = parser.parse_args()
counts = {
    "Chimera-AV1-10bit-480x270": 95,
    "alpha_video": 48,
    "animated_alpha_sample_without_shown_frame": 2,
    "poc_b_506387278": 2,
    "colors-animated-12bpc-keyframes-0-2-3": 5,
    "colors-animated-8bpc-alpha-exif-xmp": 5,
    "colors-animated-8bpc-audio": 5,
    "colors-animated-8bpc-depth-exif-xmp": 5,
    "colors-animated-8bpc": 5,
}
manifest = Path(__file__).resolve().parents[1] / "docs/stage47-public.jsonl"
rows = {r["name"]: r for r in map(json.loads, manifest.read_text().splitlines())}
with tempfile.TemporaryDirectory() as root:
    for name, count in counts.items():
        record = rows[name]
        image = (args.local or Path(root)) / (name + ".avif")
        if not args.local:
            subprocess.run(["curl", "--proto", "=https", "-fsSL", "--max-time", "120",
                            "--max-filesize", str(record["bytes"]), "--retry", "3",
                            "-o", image, record["url"]], check=True)
        data = image.read_bytes()
        if len(data) != record["bytes"] or hashlib.sha256(data).hexdigest() != record["sha256"]:
            raise RuntimeError("Unexpected file for " + name)
        movie = subprocess.check_output([args.player, image], timeout=180).split()
        if movie[-3:] != [b"PASS", str(count).encode(), b"0"]:
            raise RuntimeError("Wrong presentation count for " + name)
        sizes = subprocess.check_output([args.pixels], input=data, timeout=180).decode().split()
        if len(sizes) != 6 or "-" in sizes:
            raise RuntimeError("Missing photo or thumbnail for " + name)
        print(name, count, *sizes, flush=True)
print("Verified", len(counts), "sequences,", sum(counts.values()), "presentations and", 5*len(counts), "thumbnails")
