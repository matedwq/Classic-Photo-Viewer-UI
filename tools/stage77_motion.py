"""Compare the two actual decoders on an evenly spaced sample of GIF, WebP and APNG files."""
from pathlib import Path
from tempfile import TemporaryDirectory
import hashlib
import json
import math
import subprocess
import sys

files = []
for manifest in ('stage48-motion', 'stage48-additional', 'stage55-motion'):
    for line in Path('docs', manifest + '.jsonl').read_text().splitlines():
        r = json.loads(line)
        if r.get('url'):
            files.append(r)
selected = []
for kind, count in [('gif', 681), ('webp', 651), ('apng', 532)]:
    group = [r for r in files if r['format'] == kind]
    assert len(group) == count
    selected += [group[count*i//24] for i in range(24)]
assert len({r['sha256'] for r in selected}) == 72
results = []
with TemporaryDirectory() as folder:
    workers = [subprocess.Popen([str(Path(p).resolve())], cwd=folder, text=True,
                                stdin=subprocess.PIPE, stdout=subprocess.PIPE) for p in sys.argv[1:]]
    assert len(workers) == 2
    try:
        for r in selected:
            assert r['url'].startswith('https://') and r['bytes'] <= 32*1024*1024
            data = subprocess.check_output(['curl', '--retry', '2', '--max-time', '45',
                                            '-fsSL', '--proto', '=https', '--max-filesize',
                                            str(r['bytes']), r['url']])
            assert len(data) == r['bytes'] and hashlib.sha256(data).hexdigest() == r['sha256']
            Path(folder, 'sample.img').write_bytes(data)
            record = dict(kind=r['format'], sha256=r['sha256'], frames=r['frames'], pairs=[])
            for n in range(-1, 8):
                pair = [None, None]
                for i in ((1, 0) if n % 4 in (1, 2) else (0, 1)):
                    w = workers[i]
                    print(r['frames'], file=w.stdin, flush=True)
                    digest, *times = w.stdout.readline().split()
                    assert digest == record.setdefault('digest', digest)
                    pair[i] = list(map(float, times))
                    assert len(times) == 3 and all(math.isfinite(t) and t>0 for t in pair[i])
                if n>=0:
                    record['pairs'].append(pair)
            results.append(record)
            print(len(results), r['frames'], digest, flush=True)
    finally:
        for w in workers:
            w.stdin.close()
            w.wait(timeout=30)
    assert all(w.returncode == 0 for w in workers)
Path('real-motion.json').write_text(json.dumps(results, separators=(',', ':')) + '\n')
