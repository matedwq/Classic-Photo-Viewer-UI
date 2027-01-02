"""Locate retained test inputs by hash, including gzip copies. No uploads."""
import argparse
import csv
import gzip
import hashlib
import json
import zlib
from pathlib import Path


def inventory():
    with Path('docs/stage80-sensors.csv').open(encoding='utf-8') as source:
        for row in csv.DictReader(source):
            yield row['sha256'], int(row['bytes'])
    with Path('tests/compatibility_corpus.jsonl').open(encoding='utf-8') as source:
        for row in map(json.loads, source):
            yield row['sha256'], row['bytes']


def locate(roots, expected):
    sizes = set(expected.values())
    found = {}
    seen = set()
    for root in roots:
        for p in root.rglob('*'):
            if p.is_symlink() or not p.is_file() or '.git' in p.parts:
                continue
            try:
                stat = p.stat()
                key = stat.st_dev, stat.st_ino
                if key in seen:
                    continue
                seen.add(key)
                size = stat.st_size
                compressed = p.suffix == '.gz'
                if compressed and size >= 18:
                    with p.open('rb') as f:
                        f.seek(-4, 2)
                        size = int.from_bytes(f.read(4), 'little')
                if size not in sizes:
                    continue
                digest = hashlib.sha256()
                length = 0
                with (gzip.open if compressed else open)(p, 'rb') as f:
                    while length <= size:
                        part = f.read(1024 * 1024)
                        if not part:
                            break
                        length += len(part)
                        digest.update(part)
                h = digest.hexdigest()
                if length == size and expected.get(h) == size:
                    found.setdefault(h, str(p.resolve()))
            except (OSError, EOFError, zlib.error):
                continue
    return found


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('roots', type=Path, nargs='+')
    parser.add_argument('--local-index', type=Path, help='Private path index outside the repository')
    args = parser.parse_args()
    expected = dict(inventory())
    found = locate(args.roots, expected)
    if args.local_index:
        if args.local_index.resolve().is_relative_to(Path(__file__).resolve().parents[1]):
            parser.error('Keep the index outside the repository')
        with args.local_index.open('x', encoding='utf-8') as output:
            json.dump(found, output)
    print(f'{len(found)} verified inputs of {len(expected)} unique hashes')
