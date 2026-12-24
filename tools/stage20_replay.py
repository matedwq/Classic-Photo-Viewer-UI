"""Offline driver for the native tests/p60_raw_probe.cpp program.
Build against the release cpv_thumbnail_core and cpv_codec static targets.
Reads only the pinned originals and never redistributes the photographs.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys

def replay(probe, case, cache, fetch):
    key = case["sha256"]
    file = cache / key if cache else None
    if file and file.is_file():
        data = file.read_bytes()
    elif fetch:
        data = subprocess.check_output([
            "curl", "--proto", "=https", "--fail", "--silent", "--show-error",
            "--location", "--max-filesize", "268435456", "--max-time", "180",
            "--retry", "2", case["url"]])
    else:
        raise ValueError("missing local original, pass --fetch to download")
    if hashlib.sha256(data).hexdigest() != key:
        raise ValueError("original changed")
    def run(*flags):
        return subprocess.run([probe, *flags], input=data, capture_output=True,
                              check=True, timeout=180)
    frame = run().stderr.decode().splitlines()
    thumb, view = frame[0].split(), frame[-1].split()
    if thumb[0] != "thumb" or view[0] not in ("viewer", "preview"):
        raise ValueError("decode failed")
    result = [thumb[1], *thumb[4:6], *view[:3]]
    if result != case["expected"]:
        raise ValueError(f"thumbnail or image mismatch {result}")
    sensor = run("--samples").stdout
    digest = hashlib.sha256(sensor).hexdigest() if sensor else None
    if digest != case["sensor_sha256"]:
        raise ValueError("unpacked samples differ")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", type=Path)
    parser.add_argument("--cache", type=Path, help="flat directory named by SHA-256")
    parser.add_argument("--fetch", action="store_true")
    parser.add_argument("--id", type=int, action="append")
    args = parser.parse_args()
    if not (args.fetch or args.cache):
        parser.error("supply --cache or --fetch")
    rows = Path(__file__).with_name("stage20_raw.jsonl").read_text().splitlines()
    seen = set()
    failures = 0
    for row in map(json.loads, rows):
        i = row["id"]
        if args.id and i not in args.id:
            continue
        seen.add(i)
        try:
            replay(args.probe.resolve(), row, args.cache, args.fetch)
        except (OSError, ValueError, subprocess.SubprocessError) as error:
            failures += 1
            print(i, error, file=sys.stderr)
    if args.id and seen != set(args.id):
        parser.error("requested ID missing from manifest")
    print(len(seen), "originals,", failures, "failures")
    return int(not seen or failures != 0)

if __name__ == "__main__":
    sys.exit(main())
