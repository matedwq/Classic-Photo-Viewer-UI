"""Run both native Apple file readers in fresh processes on the same bytes."""
from pathlib import Path
from tempfile import TemporaryDirectory
import hashlib
import json
import math
import subprocess
import sys

def corpus():
    for key, kind in [(7, 'heic'), (11, 'jxl'), (14, 'webp'), (15, 'apng')]:
        yield kind, dict(key=key, frames=12 if key >= 14 else 0)
    updates = json.loads(Path('tests/compatibility_updates.json').read_text())
    for kind in ['heic', 'jxl']:
        choices = []
        for r in map(json.loads, open('tests/compatibility_corpus.jsonl')):
            if r['group'] != kind or 'invalid/' in r['url']:
                continue
            r.update(updates.get(r['sha256'], {}))
            if all(not s.startswith('!') for s in r['result']):
                choices.append(r)
        choices.sort(key=lambda r: -r['bytes'])
        for i in (0, 1, 2, 4, 7, 10, 15, 20):
            yield kind, choices[i]
    for kind, dims in [('webp', '512x512'), ('apng', '256x256')]:
        rows = [r for family in ['stage48-motion', 'stage48-additional', 'stage55-motion']
                for r in map(json.loads, open('docs/' + family + '.jsonl'))
                if r.get('url') and r['format'] == kind and r['sizes'][0] == dims]
        for i in range(12):
            yield kind, rows[i * len(rows) // 12]

def run(path, bins):
    results = []
    for kind, r in corpus():
        p = path / ('input.' + kind)
        if 'key' in r:
            subprocess.run([bins[1], 'generate', str(r['key']), p], check=True)
        else:
            assert r['url'].startswith('https://') and r['bytes'] <= 32 << 20
            subprocess.run(['curl', '-fsSL', '--retry', '3', '--max-time', '60', '--proto', '=https',
                            '--max-filesize', str(r['bytes']), '-o', p, r['url']], check=True)
            assert p.stat().st_size == r['bytes']
        sha = hashlib.sha256(p.read_bytes()).hexdigest()
        assert sha == r.get('sha256', sha)
        count = r.get('frames', 0)
        record = dict(kind=kind, case=r.get('key'), sha256=sha, frames=count, pairs=[])
        for n in range(4):
            pair = [None, None]
            for i in ((1, 0) if n in (1, 2) else (0, 1)):
                args = [bins[i], kind, str(count), p]
                *times, peak, digest = subprocess.check_output(args, text=True, timeout=90).split()
                assert digest == record.setdefault('digest', digest)
                assert len(times) == (8 if count else 6) and int(peak) > 0
                assert all(math.isfinite(float(t)) and float(t) >= 0 for t in times)
                pair[i] = [*map(float, times), int(peak)]
            record['pairs'].append(pair)
        results.append(record)
        print(kind, sha[:12], count, digest, flush=True)
    assert len(results) == len({r['sha256'] for r in results}) == 44
    return results

if __name__ == '__main__':
    with TemporaryDirectory() as folder:
        data = run(Path(folder), sys.argv[1:])
    Path('provider.json').write_text(json.dumps(data, separators=(',', ':')) + '\n')
