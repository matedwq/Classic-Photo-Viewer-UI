"""Replay the P5.1 public inputs through the production display and stream probe."""
import argparse
import csv
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile
import urllib.request


def verify(path, row):
    if path.stat().st_size != int(row['bytes']) or hashlib.sha256(path.read_bytes()).hexdigest() != row['sha256']:
        raise ValueError('size or digest mismatch')


def fetch(cache, row):
    target = cache / row['sha256']
    size = int(row['bytes'])
    if not target.exists():
        if not 0 < size <= 256*1024*1024 or not row['url'].startswith('https://'):
            raise ValueError('input limit or URL')
        with tempfile.TemporaryDirectory(dir=cache) as folder:
            item = Path(folder) / 'download'
            with urllib.request.urlopen(row['url'], timeout=60) as src, item.open('wb') as out:
                remaining = size
                while remaining:
                    chunk = src.read(min(65536, remaining))
                    if not chunk:
                        raise ValueError('incomplete response')
                    out.write(chunk)
                    remaining -= len(chunk)
                if src.read(1):
                    raise ValueError('long response')
            verify(item, row)
            item.replace(target)
    verify(target, row)
    return target


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('probe', type=Path)
    parser.add_argument('cache', type=Path, help='directory indexed by SHA-256')
    parser.add_argument('--fetch', action='store_true')
    args = parser.parse_args()
    if args.fetch:
        args.cache.mkdir(parents=True, exist_ok=True)
    passed = rejected = failed = 0
    with Path(__file__).with_name('p51_public_replay.csv').open(encoding='utf-8') as stream:
        for row in csv.DictReader(stream):
            try:
                if args.fetch:
                    path = fetch(args.cache, row)
                else:
                    path = args.cache / row['sha256']
                    verify(path, row)
                output = subprocess.check_output([args.probe.resolve(), path, '256'], text=True, timeout=90)
                image, _, thumbnail, _ = output.rstrip().split('\t')
                if (image, thumbnail) != (row['first_image'], row['thumbnail_256']):
                    raise ValueError((image, thumbnail))
                if image.startswith('!') or thumbnail.startswith('!'):
                    rejected += 1
                else:
                    passed += 1
            except (OSError, ValueError, subprocess.SubprocessError) as e:
                print(row['sample'], e, file=sys.stderr)
                failed += 1
    print('both decoded', passed, 'expected rejections', rejected, 'changed or missing', failed)
    return int(failed != 0 or not passed)


if __name__ == '__main__':
    sys.exit(main())
