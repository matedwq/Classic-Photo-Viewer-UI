"""Verify the stage 9 Internet cases using only compatibility_probe for decoding."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile
from urllib.parse import urlsplit

from compatibility_replay import verify


def replay(probe, directory, row, edges):
    path = directory / (row["sha256"] + "." + row["ext"])
    verify(path, row)
    for edge in edges:
        line = subprocess.check_output([probe, path, str(edge)], timeout=120, text=True)
        image, _, thumb, _ = line.rstrip().split("\t")
        if image != row["view"] or (edge == 256 and thumb != row["thumbnail"]):
            raise ValueError(f"{path.name}, {edge} px, got {image!r} and {thumb!r}")
        if (edge in row["edges"]) != (not thumb.startswith("!")):
            raise ValueError(f"{path.name}, {edge} px, unexpected {thumb!r}")
    verify(path, row)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", type=Path)
    parser.add_argument("--cache", type=Path, help="Read SHA256.ext files from this directory")
    parser.add_argument("--fetch", action="store_true", help="Download missing public inputs temporarily")
    parser.add_argument("--all-sizes", action="store_true")
    args = parser.parse_args()
    edges = (96, 128, 256, 512, 1024) if args.all_sizes else (256,)
    rows = list(map(json.loads, Path(__file__).with_name("p525_internet_corpus.jsonl").read_text().splitlines()))
    if len({r["sha256"] for r in rows}) != len(rows):
        raise ValueError("duplicate file")
    success = 0
    for row in rows:
        sha = row["sha256"]
        url = urlsplit(row["url"])
        if (len(sha) != 64 or any(c not in "0123456789abcdef" for c in sha)
                or not row["ext"].isalnum() or not 0 < row["bytes"] <= 256 * 1024**2
                or url.scheme != "https" or url.netloc != "raw.githubusercontent.com"):
            raise ValueError("invalid sample record")
        name = sha + "." + row["ext"]
        if args.cache and (args.cache / name).is_file():
            replay(args.probe, args.cache, row, edges)
        elif args.fetch:
            with tempfile.TemporaryDirectory() as directory:
                subprocess.run(["curl", "--proto", "=https", "-fsS", "--retry", "2", "--max-time", "60",
                                "--max-filesize", str(row["bytes"]), "-o", str(Path(directory) / name), row["url"]],
                               check=True)
                replay(args.probe, Path(directory), row, edges)
        else:
            raise FileNotFoundError(f"Missing {name}. Use --fetch for a temporary download.")
        success += not row["view"].startswith("!")
    print(f"{len(rows)} matched, {success} readable including partial results and posters, {len(edges)} sizes")


if __name__ == "__main__":
    main()
