"""Cross-host recheck of every prior raster refusal and the additional Apple PNG originals."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import hashlib
import json
import re
import struct
import subprocess as sp
import sys

raster, regions = sys.argv[1:]
cases = list(map(json.loads, open('docs/stage58-holdout.jsonl')))
focus = json.load(open('docs/stage77-focus.json'))
inputs = [(k, cases[int(k)], ref) for k, ref in focus['raster'].items()]
inputs += [(r['sha256'][:10], r, r['result']) for r in focus['apple']]
assert len(inputs) == len({r['sha256'] for _, r, _ in inputs}) == 43

def verify(item):
    key, r, ref = item
    assert r['url'].startswith('https://raw.githubusercontent.com/')
    b = sp.check_output(['curl', '--proto', '=https', '-fsSL', '--retry', '3', '--max-time', '120',
                         '--max-filesize', str(r['bytes']), r['url']])
    assert len(b) == r['bytes'] and hashlib.sha256(b).hexdigest() == r['sha256']
    z = sp.run([raster], input=b, timeout=120, capture_output=True, check=True).stdout.decode().strip()
    assert z == ref, (key, ref, z)
    record = [key, z.split()[0]]
    m = re.search(r'CV_(8|16)UC([134])_', r['url'])
    if m and 'sparse-lzw-tiff' in z:
        directory, = struct.unpack_from('<I', b, 4)
        count, = struct.unpack_from('<H', b, directory)
        tags = {t: value for t, _, _, value in
                struct.iter_unpack('<HHII', b[directory+2:directory+2+count*12])}
        args = [tags[273], tags[279], int(m[1])//8, int(m[2])]
        summary = sp.check_output([regions] + list(map(str, args)), input=b, timeout=180)
        record.extend(summary.decode().split())
    return record

with ThreadPoolExecutor(2) as pool:
    records = list(pool.map(verify, inputs))
assert sum(len(r) == 5 for r in records) == 18
for r in records:
    print(*r)
