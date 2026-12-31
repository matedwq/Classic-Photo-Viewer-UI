"""Alternate first requests, then compare cached sizes with fresh streams."""
import hashlib
import json
import math
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from stage76_mac import corpus


def run(folder, targets):
    rows = []
    for kind, source in corpus():
        if 'key' in source:
            continue
        path = folder / ('sample.' + kind)
        assert source['url'].startswith('https://') and source['bytes'] <= 32 << 20
        subprocess.run(['curl', '-fsSL', '--retry', '4', '--proto', '=https',
                        '--max-time', '80', '--max-filesize', str(source['bytes']),
                        '-o', path, source['url']], check=True)
        sha = hashlib.sha256(path.read_bytes()).hexdigest()
        assert path.stat().st_size == source['bytes'] and sha == source['sha256']
        row = dict(sha256=sha, kind=kind, pairs=[])
        for n in range(8):
            pair = [None, None]
            for i in ((1, 0) if n in (0, 3, 5, 6) else (0, 1)):
                ms, *result = subprocess.check_output([targets[i], path], timeout=80, text=True).split()
                assert len(result) == 4 and result == row.setdefault('output', result)
                pair[i] = [float(ms)]
                assert math.isfinite(float(ms)) and float(ms) > 0
            row['pairs'].append(pair)
        subprocess.run([targets[2], path], check=True, timeout=180)
        rows.append(row)
        print(kind, sha[:12], row['output'], flush=True)
    assert len(rows) == len({row['sha256'] for row in rows}) == 40
    return rows


if __name__ == '__main__':
    with TemporaryDirectory() as temp:
        Path('first.json').write_text(json.dumps(run(Path(temp), sys.argv[1:])) + '\n')
