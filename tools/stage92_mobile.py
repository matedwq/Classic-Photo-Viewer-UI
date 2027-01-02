"""Time identical RAW files with the two native workers. No file IO in timers."""
import csv
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile


def run(path, full, exe):
    with path.open('rb') as src:
        p = subprocess.run([exe, '--view' if full else '--thumbnail'], stdin=src,
                           capture_output=True, timeout=180, check=True)
    rows = [l.split() for l in p.stderr.decode().splitlines()]
    assert len(rows) == 1 + full and rows[0][0] == 'thumb'
    if full:
        assert rows[1][0] == 'viewer'
    times = [int(r.pop(3)) for r in rows]
    return rows, times


def measure(row):
    full = row['id'] in ('retained-4264', 'apple_iphone_13_pro', 'leica_m11', 'samsung_galaxy_s23_ultra')
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder) / 'camera'
        assert row['url'].startswith(('https://img.photographyblog.com/', 'https://raw.githubusercontent.com/'))
        assert 0 < row['bytes'] <= 256 << 20
        subprocess.run(['curl', '--proto', '=https', '-fsSL', '--max-filesize', str(row['bytes']),
                        '--retry', '3', '--max-time', '160', '-o', path, row['url']], check=True)
        assert path.stat().st_size == row['bytes']
        assert hashlib.sha256(path.read_bytes()).hexdigest() == row['sha']
        reference = None
        for i, order in enumerate(('AB', 'BA', 'BA', 'AB') * 3):
            pair = {}
            for version in order:
                pixels, elapsed = run(path, full, sys.argv[1 if version == 'A' else 2])
                if reference is None:
                    reference = pixels
                assert pixels == reference
                pair[version] = elapsed
            yield [row['id'], row['sha'], i+1, order, reference[0][-1],
                   *([reference[1][-1]] if full else ['']), pair['A'][0], pair['B'][0],
                   *([pair['A'][1], pair['B'][1]] if full else ['', ''])]


if __name__ == '__main__':
    w = csv.writer(sys.stdout, lineterminator='\n')
    w.writerow('camera sha256 pair order thumbnail full thumb_186_us thumb_187_us view_186_us view_187_us'.split())
    for line in Path('docs/stage80-camera-inputs.jsonl').read_text().splitlines():
        w.writerows(measure(json.loads(line)))
        sys.stdout.flush()
