"""Compare the native probes on fingerprinted public RAW files. Keep no images."""
import csv
import hashlib
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from urllib.parse import urlparse


def probe(exe, path, command):
    with path.open('rb') as image:
        result = subprocess.run([exe, command], stdin=image, capture_output=True,
                                timeout=300, check=True)
    return result.stderr.decode().splitlines(), hashlib.sha256(result.stdout).hexdigest()


def check(row, path, old, new):
    item = dict(id=row['id'], sha=row['sha256'], ext=row['format'])
    size = int(row['bytes'])
    assert 0 < size <= 256 << 20
    if path is None:
        return dict(item, error='source unavailable')
    assert path.stat().st_size == size
    with path.open('rb') as f:
        assert hashlib.file_digest(f, 'sha256').hexdigest() == item['sha']
    log, digest = probe(new, path, '--samples')
    assert log[1].startswith('sensor ')
    a, _ = probe(old, path, '--view')
    b, _ = probe(new, path, '--view')
    for pair in (a, b):
        assert pair[0].startswith('thumb ') and pair[1].startswith('viewer ')
    from stage90_colour import compare
    assert a[0].split()[-1] == b[0].split()[-1]
    before_hash, after_hash = a[1].split()[-1], b[1].split()[-1]
    assert compare(item['sha'], before_hash, after_hash), (item['id'], before_hash, after_hash)
    if before_hash != after_hash:
        scalar, _ = probe(new, path, '--scalar-view')
        assert scalar[1].split()[-1] == after_hash
        assert scalar[0].split()[-1] == b[0].split()[-1]
    before, after = a[0].split(), b[0].split()
    assert before[1] == after[1]
    if row['format'] in {'NEF', 'DNG'}:
        # The extended directory and optical-area paths can avoid a full file read.
        assert 0 < int(after[2]) <= int(before[2]), (item, before, after)
    else:
        assert before[2] == after[2]
    assert a[0].split()[4:] == b[0].split()[4:] and a[1].split()[1:3] == b[1].split()[1:3]
    expected = row['sensor_sha256_175'] or probe(old, path, '--samples')[1]
    assert digest == expected
    return dict(item, verified=True, same=a[1].split()[-1] == b[1].split()[-1], match=True, sensor=digest,
                log=log[:2], old=a[:2], build=b[:2])


def run(row, old, new):
    url = row['source']
    assert urlparse(url).scheme == 'https'
    assert urlparse(url).netloc in {'raw.githubusercontent.com', 'img.photographyblog.com', 'raw.pixls.us'}
    with TemporaryDirectory() as folder:
        p = Path(folder, 'camera.raw')
        code = subprocess.run(['curl', '--proto', '=https', '--max-time', '70',
                               '--max-filesize', row['bytes'], '-fsSL', '-o', p, url]).returncode
        if code or p.stat().st_size != int(row['bytes']):
            p = None
        return check(row, p, old, new)


if __name__ == '__main__':
    old, new, part, count = sys.argv[1:]
    with open('docs/stage80-sensors.csv') as f:
        records = list(csv.DictReader(f))
    # The RAW archive's verified captures are retained offline. Try the
    # missing archive entries here as well, from another network.
    online = [r for r in records if 'raw.pixls.us' not in r['source'] or r['status'] == 'unavailable']
    assert len(records) == 530 and len(online) == 230
    assert len({r['id'] for r in records}) == len(records)
    for r in online[int(part)::int(count)]:
        print(json.dumps(run(r, old, new)), flush=True)
