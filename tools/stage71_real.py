"""Compare two native workers on a sample chosen before timing."""
from pathlib import Path
import hashlib
import json
import math
import statistics
import subprocess
import sys
import tempfile

rows = [r for group in ('motion', 'additional')
        for r in map(json.loads, Path(f'docs/stage48-{group}.jsonl').read_text().splitlines())
        if r.get('url') and r['format'] in ('gif', 'apng', 'webp')]
rows.extend(map(json.loads, Path('docs/stage55-motion.jsonl').read_text().splitlines()))
assert len(rows) == len(set(r['sha256'] for r in rows)) == 1864
per_format = 36 if sys.argv[1:2] == ["--extended"] else 12
workers = sys.argv[2:] if per_format == 36 else sys.argv[1:]
assert len(workers) == 2
out = []
for code, fmt in enumerate(('gif', 'webp', 'apng'), 7):
    group = sorted((r for r in rows if r['format'] == fmt and 2 <= r['frames'] <= 120
                    and len(r['sizes']) >= 5 and r['sizes'][-1] in ('256x256', '512x512')),
                   key=lambda r: r['sha256'])
    # Tripling the sample includes the original 12, plus two neighbours each.
    assert len(group) >= per_format
    for i in range(per_format):
        r = group[(2*i+1)*len(group)//(2*per_format)]
        assert r['url'].startswith('https://') and 0 < r['bytes'] <= 16*1024**2
        b = subprocess.check_output(['curl', '--proto', '=https', '-fsSL', '--retry', '2',
                                     '--max-time', '90', '--max-filesize', str(r['bytes']), r['url']])
        assert len(b) == r['bytes'] and hashlib.sha256(b).hexdigest() == r['sha256']
        w, h = map(int, r['sizes'][-1].split('x'))
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder, 'input')
            path.write_bytes(b)
            jobs = [subprocess.Popen([exe, path], stdin=subprocess.PIPE,
                                     stdout=subprocess.PIPE, text=True) for exe in workers]
            try:
                for task in (2, 4):
                    record = dict(format=fmt, task=task, sha256=r['sha256'], frames=r['frames'], pairs=[])
                    for j in range(-2, 8):
                        pair = [0., 0.]
                        for k in ((1, 0) if j % 4 in (1, 2) else (0, 1)):
                            p = jobs[k]
                            print(code, w, h, r['frames'], task, file=p.stdin, flush=True)
                            digest, ms = p.stdout.readline().split()
                            assert record.setdefault('pixels', digest) == digest
                            pair[k] = float(ms)
                            assert math.isfinite(pair[k]) and pair[k] > 0
                        if j >= 0:
                            record['pairs'].append(pair)
                    out.append(record)
                    print(fmt, i, task, *map(statistics.median, zip(*record['pairs'])), flush=True)
            finally:
                for p in jobs:
                    p.stdin.close()
                    assert p.wait(timeout=30) == 0
Path('public-timings.json').write_text(json.dumps(out, separators=(',', ':'))+'\n')
