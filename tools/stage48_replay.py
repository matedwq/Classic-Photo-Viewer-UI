"""Replay the public GIF and WebP inputs with the two native probes."""
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys

root = Path(sys.argv[1]).resolve()
rows = [json.loads(s) for s in Path("docs/stage48-motion.jsonl").read_text().splitlines()]
rows = [r for r in rows if r.get("url") and r["format"] in ("gif", "webp")]
assert len(rows) == len({r["sha256"] for r in rows}) == 490


def check(row):
    assert row["url"].startswith("https://fonts.gstatic.com/s/e/notoemoji/")
    data = subprocess.check_output([
        "curl", "--proto", "=https", "-fsS", "--max-filesize", str(row["bytes"]),
        "--max-time", "45", "--retry", "3", "--retry-all-errors", row["url"]
    ])
    assert len(data) == row["bytes"] and sha256(data).hexdigest() == row["sha256"]
    timing = subprocess.check_output([root / "play"], input=data, timeout=120)
    frames, loops, wrapped = map(int, timing.split())
    assert (frames, loops, wrapped) == (row["frames"], 1, int(row["wrap"]))
    result = subprocess.check_output([root / "sizes", "--compare-memory"], input=data, timeout=120)
    columns = result.decode().split()
    assert len(columns) == 18 and columns[3::3] == row["sizes"] and columns[4::3] == row["hashes"]
    return frames


with ThreadPoolExecutor(3) as pool:
    counts = list(pool.map(check, rows))
print(len(rows), "animations,", sum(counts), "frames,", len(rows)*5, "thumbnail sizes verified")
