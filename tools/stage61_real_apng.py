"""Systematic sample across the compressed-size distribution. No content is uploaded."""
import concurrent.futures
import hashlib
import json
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path('docs')
pool = [r for suffix in ('48-motion', '48-additional', '55-motion')
        for r in map(json.loads, (root / ('stage' + suffix + '.jsonl')).read_text().splitlines())
        if r.get('url') and r['format'] == 'apng']
assert len(pool) == len({r['sha256'] for r in pool}) == 532
pool.sort(key=lambda r: (r['bytes'], r['sha256']))
chosen = [pool[(2*i+1)*len(pool)//96] for i in range(48)]
if '--sample' in sys.argv:
    chosen = chosen[:1]
folder = pathlib.Path('trials')
folder.mkdir(exist_ok=True)

def fetch(pair):
    i, r = pair
    path = pathlib.Path(tmp) / (str(i) + '.png')
    assert r['url'].startswith('https://media.githubusercontent.com/')
    subprocess.run(['curl', '--proto', '=https', '--retry', '3', '--max-time', '90', '-fsSL',
                    '--max-filesize', str(r['bytes']), '-o', str(path), r['url']], check=True)
    assert path.stat().st_size == r['bytes'] and hashlib.sha256(path.read_bytes()).hexdigest() == r['sha256']
    return path

with tempfile.TemporaryDirectory() as tmp:
    with concurrent.futures.ThreadPoolExecutor(4) as executor:
        paths = list(executor.map(fetch, enumerate(chosen)))
    (folder / 'samples.txt').write_text(''.join(r['sha256'] + '\n' for r in chosen))
    reference = {}
    for i, program in enumerate((sys.argv[1],sys.argv[2],sys.argv[2],sys.argv[1])):
        ordered = paths if i < 2 else paths[::-1]
        output = subprocess.check_output([program, *ordered], text=True, timeout=600)
        observed = {}
        for line in output.splitlines():
            index, trial, frames, digest, prepare, advance = line.split()
            key = ordered[int(index)-1]
            row = chosen[paths.index(key)]
            assert int(frames) == row['frames'] and float(prepare) > 0 and float(advance) >= 0
            assert reference.setdefault(key, digest) == digest
            assert (key, trial) not in observed
            observed[key, trial] = f"{row['sha256']} {trial} {frames} {digest} {prepare} {advance}\n"
        assert len(observed) == len(paths)*3
        (folder / f'apng-{i}.txt').write_text(''.join(observed.values()))
        print(i, len(paths), sum(r['frames'] for r in chosen), flush=True)
