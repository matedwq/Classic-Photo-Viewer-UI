"""Replay the 0.0.9 public survey. ImageMagick is only a test fixture encoder."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import statistics
import subprocess
import tempfile


def sha(data):
    return hashlib.sha256(data).hexdigest()


def identity(data, ext):
    # ImageMagick writes the output path and current time into the film
    # headers. Normalize only those text fields on derived samples.
    if ext in ("cin", "dpx"):
        data = bytearray(data)
        fields = [(32, 156), (720, 844)] if ext == "cin" else [(136, 160)]
        for start, end in fields:
            data[start:end] = bytes(end - start)
    return sha(data)


def obtain(entry, cache, fetch):
    ext = entry["format"]
    output = cache / (entry["sha256"] + "." + ext)
    if not output.is_file():
        if not fetch:
            raise FileNotFoundError(output)
        with tempfile.TemporaryDirectory(dir=cache) as tmp:
            source = Path(tmp) / "source.jpg"
            subprocess.run(["curl", "--proto", "=https", "--proto-redir", "=https",
                            "-fsSL", "--retry", "3", "--max-time", "100", "--max-filesize",
                            "16000000", "-o", source, entry["url"]], check=True)
            if sha(source.read_bytes()) != entry.get("source_sha256", entry["sha256"]):
                raise ValueError("Downloaded input has changed")
            if "encoder" in entry:
                path = Path(tmp) / ("fixture." + ext)
                subprocess.run(["magick", source, *entry["encoder"], path], check=True,
                               env=dict(os.environ, MAGICK_THREAD_LIMIT="1"), timeout=45)
                if identity(path.read_bytes(), ext) != entry["normalized_sha256"]:
                    raise ValueError("Encoder output differs. Check ImageMagick 7.1.1-43 Q16")
            else:
                path = source
            path.replace(output)
    data = output.read_bytes()
    if len(data) != entry["bytes"] or (sha(data) != entry["sha256"] and
            identity(data, ext) != entry.get("normalized_sha256")):
        raise ValueError("Cached file differs")
    return output, sha(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("cache", type=Path)
    parser.add_argument("--fetch", action="store_true")
    parser.add_argument("--format", action="append")
    parser.add_argument("--summary", type=Path)
    args = parser.parse_args()
    args.cache.mkdir(parents=True, exist_ok=True)
    manifest = Path(__file__).with_name("professional_corpus.jsonl")
    results = {}
    seen = set()
    failures = 0
    for line in manifest.read_text(encoding="utf-8").splitlines():
        item = json.loads(line)
        ext = item["format"]
        if args.format and ext not in args.format:
            continue
        if item["sha256"] in seen:
            raise ValueError("Duplicate test input")
        seen.add(item["sha256"])
        stats = results.setdefault(ext, dict(files=0, originals=0, displayed=0, thumbnails=0,
                                            thumbnail_us=[], display_us=[]))
        stats["files"] += 1
        stats["originals"] += int("encoder" not in item)
        try:
            path, digest = obtain(item, args.cache, args.fetch)
            run = subprocess.check_output([args.build.resolve() / "compatibility_probe", path, "256"],
                                          text=True, timeout=120)
            display, dt, thumb, tt = run.rstrip().split("\t")
            if sha(path.read_bytes()) != digest or [display, thumb] != item["result"]:
                raise ValueError("File changed or unexpected result " + run.strip())
            if not display.startswith("!"):
                stats["displayed"] += 1
                stats["display_us"].append(int(dt))
            if not thumb.startswith("!"):
                stats["thumbnails"] += 1
                stats["thumbnail_us"].append(int(tt))
        except (OSError, subprocess.SubprocessError, ValueError) as error:
            print(ext, item["sha256"], error, flush=True)
            failures += 1
    required = set(args.format or "psd psb exr hdr tga dpx cin".split())
    if required != set(results) or failures:
        raise SystemExit(f"{failures} failures, groups missing {required - set(results)}")
    for ext, stats in results.items():
        for label in ("display", "thumbnail"):
            values = sorted(stats.pop(label + "_us"))
            if len(values) < 100:
                raise SystemExit(f"{ext} needs at least 100 successful {label} cases")
            stats[label + "_median_us"] = statistics.median(values)
            stats[label + "_p90_us"] = values[(len(values) * 9 - 1) // 10]
        print(ext, stats, flush=True)
    if args.summary:
        args.summary.write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
