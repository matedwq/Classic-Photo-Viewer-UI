"""Run two native workers sequentially, with a balanced order for each input."""
from pathlib import Path
import json
import math
import statistics
import subprocess
import sys

if len(sys.argv)!=3:
    raise SystemExit("Pass the baseline and candidate executable paths")
workers=[subprocess.Popen([str(Path(p).resolve())],stdin=subprocess.PIPE,stdout=subprocess.PIPE,
                          text=True,bufsize=1) for p in sys.argv[1:]]
cases=[(4,13),(4,14),(4,15)]
if sys.platform!='win32':
    cases+=[(1,k) for k in (0,4,6)]+[(2,k) for k in (0,4,6,7,9,11,13,14,15,16)]
records=[]
try:
    for task,key in cases:
        headers=[]
        for w in workers:
            print(key,task,file=w.stdin,flush=True)
            headers.append(list(map(int,w.stdout.readline().split())))
        assert headers[0]==headers[1] and len(headers[0])==2
        expected=None
        record=dict(task=task,key=key,bytes=headers[0][0],input=str(headers[0][1]),pairs=[])
        # Warm up both processes twice, then time eight blocks of AB BA BA AB.
        for i in range(-2,32):
            order=(1,0) if i%4 in (1,2) else (0,1)
            pair=[None,None]
            for index in order:
                w=workers[index]
                print(1,file=w.stdin,flush=True)
                digest,ms=w.stdout.readline().split()
                if expected is None:
                    expected=digest
                assert expected==digest
                pair[index]=float(ms)
                assert math.isfinite(pair[index]) and pair[index]>0
            if i>=0:
                record['pairs'].append(pair)
        for w in workers:
            print(0,file=w.stdin,flush=True)
        record['digest']=expected
        print(key,task,*map(statistics.median,zip(*record['pairs'])),flush=True)
        records.append(record)
    for w in workers:
        w.stdin.close()
        assert w.wait(timeout=30)==0
finally:
    for w in workers:
        if w.poll() is None:
            w.kill()
            w.wait()
Path('interleave.json').write_text(json.dumps(records,separators=(',',':'))+'\n')
