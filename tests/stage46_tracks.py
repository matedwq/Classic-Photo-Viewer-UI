"""Check all presented frames and both thumbnail inputs on digest-pinned HEIF bursts."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
from urllib.parse import urlsplit

parser = argparse.ArgumentParser()
parser.add_argument("program")
parser.add_argument("--local", type=Path)
args = parser.parse_args()
program = Path(args.program).resolve()
manifest = Path(__file__).parent.parent / "docs/stage46-heif.jsonl"
total = 0
def obtain(tmp, item, index):
    if args.local:
        image = args.local / f"{index}.heic"
    else:
        image = Path(tmp) / "burst.heic"
        url = item["url"]
        assert url.startswith("https://raw.githubusercontent.com/")
        org, repo, rev, path = urlsplit(url).path[1:].split("/", 3)
        api = f"https://api.github.com/repos/{org}/{repo}/contents/{path}?ref={rev}"
        for src in (url, api, url):
            result = subprocess.run(["curl", "--proto", "=https", "--retry", "3", "--retry-all-errors",
                                     "-fsSL", "--max-time", "90", "--max-filesize", str(item["bytes"]),
                                     "-H", "Accept: application/vnd.github.raw+json", src],
                                    stdout=subprocess.PIPE)
            if (result.returncode == 0 and len(result.stdout) == item["bytes"]
                    and hashlib.sha256(result.stdout).hexdigest() == item["sha256"]):
                image.write_bytes(result.stdout)
                break
        else:
            raise RuntimeError(f"Could not verify HEIF sample {index}")
    assert image.stat().st_size == item["bytes"]
    assert hashlib.sha256(image.read_bytes()).hexdigest() == item["sha256"]
    return image

with tempfile.TemporaryDirectory() as tmp:
    for index, line in enumerate(manifest.read_text().splitlines()):
        item = json.loads(line)
        image = obtain(tmp, item, index)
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

# The direct master of C044 is a predicted still. A valid reference poster
# with identical dimensions must not pass as the rendered master.
corpus = Path(__file__).with_name("compatibility_corpus.jsonl")
item = next(r for r in map(json.loads, corpus.read_text(encoding="utf-8").splitlines())
            if r["sha256"] == "550443448520e724af11734f86d51e50a8e42e3f4b5ed47debc2c5d25fdb3190")
with tempfile.TemporaryDirectory() as tmp:
    image = obtain(tmp, item, "C044")
    result = subprocess.check_output([program, image, "predicted"], text=True, timeout=180)
    print(result, flush=True)
    assert len(result.splitlines()) == 6
