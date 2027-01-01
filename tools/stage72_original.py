"""Time native macOS file opens on digest-pinned inputs selected before timing."""
from concurrent.futures import ThreadPoolExecutor
import csv
import hashlib
import json
import math
import os
import re
from pathlib import Path
import subprocess
import sys
import tempfile

def selection():
    if sys.argv[1:2] == ['--large']:
        files = list(map(json.loads, Path('tests/compatibility_corpus.jsonl').read_text().splitlines()))
        updates = json.loads(Path('tests/compatibility_updates.json').read_text())
        chosen = []
        for kind in ('jpg', 'png', 'webp', 'heic', 'avif', 'jxl'):
            candidates = []
            for index, r in enumerate(files):
                if r['group'] != kind or 'invalid/' in r['url']:
                    continue
                r.update(updates.get(r['sha256'], {}))
                if all(not s.startswith('!') for s in r['result']):
                    r['fmt'] = kind
                    candidates.append(index)
            chosen.extend(sorted(candidates, key=lambda i: -files[i]['bytes'])[:10])
        assert len(chosen) == len({files[i]['sha256'] for i in chosen}) == 60
        return files, chosen
    if sys.argv[1:2] == ['--camera']:
        from urllib.parse import urlsplit
        files = list(map(json.loads, Path('tests/compatibility_corpus.jsonl').read_text().splitlines()))
        hosts = ('www.dpreview.com', 'img.photographyblog.com')
        chosen = [i for i, r in enumerate(files)
                  if r['group'] == 'jpg' and urlsplit(r['url']).hostname in hosts]
        assert len(chosen) == len({files[i]['sha256'] for i in chosen}) == 100
        for i in chosen:
            files[i]['fmt'] = 'jpeg'
        return files, chosen
    files = list(map(json.loads, Path('docs/stage58-holdout.jsonl').read_text().splitlines()))
    samples = {}
    with open('docs/stage66-raster.tsv') as table:
        for row in csv.DictReader(table, delimiter='\t'):
            fmt = row['group']
            i = int(row['index'])
            assert files[i]['fmt'] == fmt
            if fmt not in ('jpeg', 'webp', 'png') or row['count_1.6.1'] != '6':
                continue
            if not re.fullmatch(r"[0-9]+x[0-9]+", row["viewer_1.6.1"]):
                continue
            w, h = map(int, row['viewer_1.6.1'].split('x'))
            if 50000 <= w*h <= 32000000 and files[i]['bytes'] <= (16 << 20):
                samples.setdefault(fmt, []).append(i)

    chosen = []
    for fmt in ('jpeg', 'png', 'webp'):
        candidates = sorted(samples[fmt], key=lambda i: files[i]['sha256'])
        assert len(candidates) >= 100
        chosen += [candidates[(2*k+1)*len(candidates)//200] for k in range(100)]
    assert len({files[i]['sha256'] for i in chosen}) == 300
    return files, chosen


if __name__ == '__main__':
    files, chosen = selection()
    workers = sys.argv[2:] if sys.argv[1:2] in (["--camera"], ["--large"]) else sys.argv[1:]
    assert len(workers) == 2
    cycles = 8 if sys.argv[1:2] == ["--large"] else 4
    if os.getenv("CPV_JPEG_REPLAY") == "1":
        chosen = [i for i in chosen if files[i]['fmt'] == 'jpeg']
        assert len(chosen) == 100
        cycles = 8 if sys.argv[1:2] == ["--camera"] else 12
    output = []
    with tempfile.TemporaryDirectory() as folder:
        def download(i):
            row = files[i]
            path = Path(folder, str(i)+'.'+row['fmt'])
            cmd = ['curl', '-fsSL', '--retry', '2', '--max-time', '45', '--proto', '=https',
                   '--max-filesize', str(row['bytes']), '-o', str(path), row['url']]
            if subprocess.run(cmd).returncode:
                return None
            assert path.stat().st_size == row['bytes']
            assert hashlib.sha256(path.read_bytes()).hexdigest() == row['sha256']
            return path

        with ThreadPoolExecutor(max_workers=4) as pool:
            paths = list(pool.map(download, chosen))
        for i, path in zip(chosen, paths):
            case = dict(index=i, sha256=files[i]['sha256'], fmt=files[i]['fmt'], pairs=[])
            output.append(case)
            if not path:
                case['unavailable'] = True
                continue
            for j in range(cycles):
                pair = [0., 0.]
                for k in ((1, 0) if (j+i) % 4 in (1, 2) else (0, 1)):
                    result = subprocess.run([workers[k]], text=True, capture_output=True,
                                            input=str(path)+'\n', timeout=90)
                    assert result.returncode in (0, 2, 3)
                    assert case.setdefault('status', result.returncode) == result.returncode
                    if result.returncode:
                        continue
                    w, h, preview, digest, ms = result.stdout.split()
                    pixels = [int(w), int(h), int(preview), digest]
                    assert case.setdefault('output', pixels) == pixels
                    pair[k] = float(ms)
                    assert math.isfinite(pair[k]) and pair[k] > 0
                if case['status']:
                    break
                case['pairs'].append(pair)
    print(len(output), 'files,', sum(bool(c['pairs']) for c in output), 'verified')
    Path('original.json').write_text(json.dumps(output, separators=(',', ':'))+'\n')
