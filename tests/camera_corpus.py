"""Replay the public camera corpus without shipping photos or linking a reference codec."""
import argparse
import collections
import hashlib
import json
import statistics
import subprocess
import tempfile
from pathlib import Path
from urllib.parse import urlsplit


def require(valid, detail):
    if not valid:
        raise ValueError(detail)


def digest(path, rect=None, width=None):
    h = hashlib.sha256()
    with path.open("rb") as src:
        if rect is None:
            for data in iter(lambda: src.read(1024 * 1024), b""):
                h.update(data)
        else:
            # Exclude undefined optical-black padding on seven older sensors.
            x, y, w, height = rect
            for row in range(y, y + height):
                src.seek(2 * (row * width + x))
                data = src.read(2 * w)
                require(len(data) == 2 * w, "incomplete crop")
                h.update(data)
    return h.hexdigest()


def replay(args, row, ext, scratch):
    path = args.cache / row["path"]
    if not path.exists() and args.fetch:
        path.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
            raw = Path(tmp) / "download"
            subprocess.run(["curl", "-fsSL", "--proto", "=https", "--retry", "2",
                            "--max-time", "180", "--max-filesize", str(row["bytes"]),
                            "-o", str(raw), row["url"]], check=True)
            require(digest(raw) == row["sha256"], "download hash")
            raw.rename(path)
    require(path.stat().st_size == row["bytes"] and digest(path) == row["sha256"], "input hash")

    def run(mode):
        result = subprocess.run([args.probe, path, mode], capture_output=True, text=True, timeout=120)
        require(result.returncode == 0, result.stderr or result.returncode)
        values = result.stdout.split()
        require(values[0].lower() == ext, "wrong format")
        return values

    a = run(scratch)
    h, w, *channels = row["shape"]
    require([int(a[1]), int(a[2])] == [w, h], "physical dimensions")
    require(scratch.stat().st_size == 2 * h * w * (channels or [1])[0], "sensor byte count")
    require(digest(scratch, row.get("rect"), w) == row["sensor_sha256"], "sensor hash")
    scratch.unlink()
    b = run("thumb" if row["bytes"] <= 64 * 1024**2 else "oversize")
    require(digest(path) == row["sha256"], "source modified")
    return dict(path=row["path"], unpack_us=int(a[6]), render_us=int(a[7]), width=int(a[8]),
                height=int(a[9]), thumb=b[6], thumb_us=int(b[7]))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", type=Path)
    parser.add_argument("cache", type=Path)
    parser.add_argument("--fetch", action="store_true", help="download missing originals (about 25 GB)")
    parser.add_argument("--format", choices="arw cr2 cr3 nef nrw orf pef raf rw2 srw".split())
    parser.add_argument("--limit", type=int, default=100)
    args = parser.parse_args()
    args.probe = args.probe.resolve()
    files = collections.defaultdict(list)
    seen = set()
    for line in Path(__file__).with_name("camera_corpus.jsonl").read_text().splitlines():
        row = json.loads(line)
        ext, name = row["path"].split("/")
        require(ext.isalnum() and name.endswith("." + ext) and "\\" not in name, "bad path")
        require(row["sha256"] not in seen, "duplicate input")
        seen.add(row["sha256"])
        files[ext].append(row)
    require(len(files) == 10 and 0 < args.limit <= 100, "coverage")
    failed = 0
    with tempfile.TemporaryDirectory() as tmp:
        for ext, rows in files.items():
            require(len(rows) == 100 and len({urlsplit(r["url"]).hostname for r in rows}) >= 2, ext)
            if args.format and ext != args.format:
                continue
            results = []
            for row in rows[:args.limit]:
                try:
                    report = replay(args, row, ext, Path(tmp) / "sensor.u16")
                    results.append(report)
                    print(json.dumps(report), flush=True)
                except Exception as exc:
                    print(json.dumps({"path": row["path"], "error": str(exc)}), flush=True)
                    failed += 1
            if results:
                print(json.dumps(dict(format=ext, passed=len(results),
                      median_ms=statistics.median((r["unpack_us"]+r["render_us"])/1000 for r in results),
                      thumbnails=collections.Counter(r["thumb"] for r in results))), flush=True)
    return int(failed != 0)


if __name__ == "__main__":
    raise SystemExit(main())
