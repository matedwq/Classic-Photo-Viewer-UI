"""Pass two built compatibility_probe paths, or two stage42_replay paths
with --pixels. Optional trailing zero-based indices select cases to retry.
"""
import concurrent.futures
import hashlib
import json
from pathlib import Path
import random
import subprocess
import sys
import tempfile
import threading

before, after = sys.argv[1:3]
pixels = '--pixels' in sys.argv[3:]
rows = [json.loads(s) for s in Path('docs/stage58-holdout.jsonl').read_text().splitlines()]
assert len(rows) == len({r['sha256'] for r in rows}) == 2653
workers = threading.Semaphore(2)


def test(i):
    item = rows[i]
    try:
        assert item['url'].startswith('https://raw.githubusercontent.com/')
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'input'
            subprocess.run(['curl', '-fsSL', '--proto', '=https', '--retry', '2',
                            '--max-filesize', str(item['bytes']), '--max-time', '90',
                            '-o', path, item['url']], check=True, stderr=subprocess.DEVNULL)
            assert path.stat().st_size == item['bytes']
            assert hashlib.sha256(path.read_bytes()).hexdigest() == item['sha256']
            with workers:
                pair = []
                for program in ([before, after] if i % 2 else [after, before]):
                    if pixels:
                        with path.open('rb') as source:
                            trial = subprocess.run([program, '--artwork'], stdin=source,
                                                   capture_output=True, text=True, timeout=180)
                        row = trial.stdout.split()
                        if len(row) != 19 or trial.returncode not in (0, 1):
                            raise RuntimeError('replay did not report all six outputs')
                        pair.append([row[0], row[1::3], row[2::3]])
                    else:
                        line = subprocess.check_output([program, path], text=True, timeout=90)
                        image, _, thumb, _ = line.rstrip().split('\t')
                        pair.append([image, thumb])
                if i % 2 == 0:
                    pair.reverse()
            record = dict(i=i, before=pair[0], after=pair[1])
    except Exception as e:
        record = dict(i=i, error=type(e).__name__)
    print(json.dumps(record, separators=(',', ':')), flush=True)


if __name__ == '__main__':
    indices = [int(s) for s in sys.argv[3:] if s != '--pixels'] or list(range(len(rows)))
    random.Random(58).shuffle(indices)
    with concurrent.futures.ThreadPoolExecutor(6) as pool:
        list(pool.map(test, indices))
