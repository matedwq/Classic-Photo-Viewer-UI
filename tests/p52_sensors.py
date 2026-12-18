"""Check one source at a time, keeping only files explicitly placed in the cache."""
import argparse
import csv
import hashlib
from pathlib import Path
import subprocess
import tempfile

def replay(probe, filename, row):
    sha, url, size, ext = row
    if not filename.exists():
        subprocess.run(['curl', '-fsSL', '--proto', '=https', '--max-filesize', size,
                        '--max-time', '120', '-o', filename, url], check=True)
    with open(filename, 'rb') as f:
        if filename.stat().st_size != int(size) or hashlib.file_digest(f, 'sha256').hexdigest() != sha:
            raise ValueError('Source mismatch ' + url)
    out = subprocess.check_output([probe, filename], text=True, timeout=90).strip()
    print(sha, out, flush=True)
    display, _, thumb, _ = out.split('\t')
    if display.startswith('!') or not thumb.startswith(ext.upper()+':'):
        raise ValueError('Decode failed ' + url)

if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('probe', type=Path)
    p.add_argument('--cache', type=Path)
    p.add_argument('--fetch', action='store_true')
    args = p.parse_args()
    with Path(__file__).with_suffix('.csv').open() as source:
        rows = list(csv.reader(source))[1:]
    if len(set(r[0] for r in rows)) != len(rows):
        raise ValueError('Duplicates')
    for row in rows:
        with tempfile.TemporaryDirectory() as temp:
            name = row[0] + '.' + row[3]
            path = Path(temp) / name
            if args.cache and (args.cache / name).exists():
                path = args.cache / name
            if not path.exists() and not args.fetch:
                raise FileNotFoundError(name)
            replay(args.probe, path, row)
