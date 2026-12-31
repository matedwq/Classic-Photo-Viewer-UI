"""Compare first file opens and opens that miss the two-item decoded cache."""
import hashlib
import json
import math
import os
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile

versions = [str(Path(p).resolve()) for p in sys.argv[1:]]
assert len(versions) == 2
photos = ['jpg','jpg','jpg','png','png','webp','webp','heic','heic','avif','avif','jxl','jxl']
result = []
with tempfile.TemporaryDirectory() as folder:
    for i, suffix in enumerate(photos):
        paths = [str(Path(folder, str(n)+'.'+suffix)) for n in range(3)]
        for exe, file in zip(versions, paths):
            subprocess.run([exe, str(i), file], check=True)
        hashes = [hashlib.sha256(Path(f).read_bytes()).hexdigest() for f in paths[:2]]
        assert hashes[0] == hashes[1]
        os.link(paths[0], paths[2])
        record = dict(key=i, sha256=hashes[0], first=[], warm=[])
        for first in (True, False):
            workers = []
            try:
                if not first:
                    workers = [subprocess.Popen([exe], stdin=subprocess.PIPE,
                               stdout=subprocess.PIPE, text=True) for exe in versions]
                for j in range(0 if first else -2, 8 if first else 16):
                    pair = [0., 0.]
                    for k in ((1,0) if j%4 in (1,2) else (0,1)):
                        path = paths[j%3]
                        if first:
                            line = subprocess.check_output([versions[k]], input=path+'\n', text=True)
                        else:
                            print(path, file=workers[k].stdin, flush=True)
                            line = workers[k].stdout.readline()
                        w,h,preview,digest,ms = line.split()
                        pixels = [int(w),int(h),int(preview),digest]
                        assert record.setdefault('output', pixels) == pixels
                        pair[k] = float(ms)
                        assert math.isfinite(pair[k]) and pair[k] > 0
                    if j >= 0:
                        record['first' if first else 'warm'].append(pair)
            finally:
                for worker in workers:
                    worker.stdin.close()
                    assert worker.wait(timeout=30) == 0
        print(i, record['output'], *[list(map(statistics.median, zip(*record[k]))) for k in ('first','warm')], flush=True)
        for file in paths:
            Path(file).unlink()
        result.append(record)
Path('open.json').write_text(json.dumps(result,separators=(',',':'))+'\n')
