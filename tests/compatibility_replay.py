"""Replay the public compatibility survey with current or historical expectations."""
import argparse
import collections
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile


def verify(path, row):
    if path.stat().st_size != row["bytes"]:
        raise ValueError("length mismatch")
    with path.open("rb") as stream:
        digest = hashlib.sha256()
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    if digest.hexdigest() != row["sha256"]:
        raise ValueError("SHA-256 mismatch")


def run(probe, path):
    return subprocess.run([probe, path], capture_output=True, timeout=120,
                          encoding="utf-8", errors="replace")


def check(args, row, work):
    if not row["url"].startswith("https://") or not 0 < row["bytes"] <= 256 * 1024**2:
        raise ValueError("unexpected URL or size")
    name = row["sha256"]
    if len(name) != 64 or any(c not in "0123456789abcdef" for c in name):
        raise ValueError("invalid digest")
    cached = args.cache and (args.cache / name).is_file()
    path = (args.cache if cached else work) / name
    if not cached:
        if not args.fetch:
            raise ValueError("missing file in cache, supply --fetch to download")
        subprocess.run(["curl", "-fsSL", "--proto", "=https", "--retry", "2",
                        "--max-time", "180", "--max-filesize", str(row["bytes"]),
                        "-o", str(path), row["url"]], check=True)
    verify(path, row)
    if row["group"].startswith("animated-"):
        result = run(args.build / "animated_corpus", path)
        if result.returncode not in (0, 1):
            raise RuntimeError("animation probe failed")
        if result.stdout.strip().split() != row["playback"] or result.stderr.strip() != row["error"]:
            raise ValueError("animation outcome changed")
    else:
        result = run(args.build / "compatibility_probe", path)
        if result.returncode != 0:
            raise RuntimeError("viewer probe failed")
        display, _, thumbnail, _ = result.stdout.rstrip("\r\n").split("\t")
        if [display, thumbnail] != row["result"]:
            raise ValueError(f"outcome changed to {display}, {thumbnail}")
    verify(path, row)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path, help="directory containing the two native probes")
    parser.add_argument("--cache", type=Path, help="optional read-only directory of files named by SHA-256")
    parser.add_argument("--fetch", action="store_true", help="retrieve missing files one at a time")
    parser.add_argument("--group", action="append", help="e.g. cr2, jpg, animated-gif, animated-webp")
    parser.add_argument("--limit", type=int, help="maximum files per group")
    parser.add_argument("--historical", action="store_true", help="use original 0.0.8.1 outcomes")
    args = parser.parse_args()
    changes = {} if args.historical else json.loads(
        Path(__file__).with_name("compatibility_updates.json").read_text("utf-8"))
    args.build = args.build.resolve()
    counts = collections.Counter()
    failed = 0
    manifest = Path(__file__).with_name("compatibility_corpus.jsonl")
    with manifest.open(encoding="utf-8") as rows:
        for line in rows:
            row = json.loads(line)
            row.update(changes.get(row["sha256"], {}))
            key = row["group"]
            if (args.group and key not in args.group) or (args.limit is not None and counts[key] >= args.limit):
                continue
            try:
                with tempfile.TemporaryDirectory() as work:
                    check(args, row, Path(work))
            except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as exc:
                print(key, row["sha256"], exc, flush=True)
                failed += 1
            counts[key] += 1
    print("Compared", dict(counts), "differences or unavailable files", failed)
    if failed or not counts or set(args.group or []) - counts.keys():
        raise SystemExit(1)


if __name__ == "__main__":
    main()
