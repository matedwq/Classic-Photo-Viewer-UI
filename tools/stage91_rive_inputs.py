"""Pin bytes before testing. Only the C++ executable parses the images."""
import concurrent.futures
import csv
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile


def fetch(root, row):
    url = row['url']
    assert url.startswith('https://raw.githubusercontent.com/rive-app/')
    target = root / (row['sha256'] + '.riv')
    n = int(row['bytes'])
    assert 0 < n <= 4096
    subprocess.run(['curl', '--proto', '=https', '-fsSL', '--max-filesize', str(n),
                    '--max-time', '45', '--retry', '3', '-o', target, url], check=True)
    assert target.stat().st_size == n
    assert hashlib.sha256(target.read_bytes()).hexdigest() == row['sha256']
    return target


rows = [r for r in csv.DictReader(Path('docs/stage90-research.csv').read_text().splitlines())
        if r['format'] == 'riv']
assert len(rows) == len({r['sha256'] for r in rows}) == 57
with tempfile.TemporaryDirectory() as directory:
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        paths = list(pool.map(lambda row: fetch(Path(directory), row), rows))
    expected = {r['sha256'] for r in csv.DictReader(Path('docs/stage91-rive.csv').read_text().splitlines())}
    assert {r['sha256'] for r in rows if r['display'] == '1'} <= expected
    accepted = [p for p in paths if p.stem in expected]
    rejected = [p for p in paths if p not in accepted]
    assert len(accepted) == 39 and len(rejected) == 18
    subprocess.run([sys.argv[1], '--reject', *rejected], check=True)
    result = subprocess.check_output([sys.argv[1], *accepted], text=True)
    cases = list(csv.DictReader(result.splitlines()))
    assert [r['sha256'] for r in cases] == [p.stem for p in accepted]
    assert sum(int(r['frames']) * int(r['plays_checked']) for r in cases) == 1961
    assert all(int(r['visible_thumbnails']) == 5 for r in cases)
    Path('rive.csv').write_text(result)
