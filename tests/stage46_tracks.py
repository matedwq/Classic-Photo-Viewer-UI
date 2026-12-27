"""Check all presented frames and both thumbnail inputs on digest-pinned HEIF bursts."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument("program")
parser.add_argument("--local", type=Path)
args = parser.parse_args()
program = Path(args.program).resolve()
manifest = Path(__file__).parent.parent / "docs/stage46-heif.jsonl"
total = 0
with tempfile.TemporaryDirectory() as tmp:
    for index, line in enumerate(manifest.read_text().splitlines()):
        item = json.loads(line)
        if args.local:
            image = args.local / f"{index}.heic"
        else:
            image = Path(tmp) / "burst.heic"
            subprocess.run(["curl", "--proto", "=https", "--retry", "3", "-fsSL",
                            "--max-time", "60", "--max-filesize", str(item["bytes"]),
                            "-o", str(image), item["url"]], check=True)
        assert image.stat().st_size == item["bytes"]
        assert hashlib.sha256(image.read_bytes()).hexdigest() == item["sha256"]
        rows = subprocess.check_output([program, image, "pixels"], text=True, timeout=180).splitlines()
        # Exact image dimensions, rendered CRC, presentation index and delay.
        # Byte counts for seekable reads can differ across stream backends.
        fields = [r.split() for r in rows]
        assert [int(r[3]) for r in fields[:5]] == [96, 128, 256, 512, 1024]
        assert [int(r[4]) for r in fields[5:]] == list(range(item["frames_141"]))
        canonical = [r[:4] for r in fields[:5]] + fields[5:]
        digest = hashlib.sha256(json.dumps(canonical).encode()).hexdigest()
        print(item["url"].split("/")[-1], len(rows)-5, digest, flush=True)
        assert digest == item["render_sha256"], "pixel or presentation mismatch"
        total += len(rows)-5
assert index == 20
print("HEIF frames", total, "thumbnail pairs", 5*(index+1))
