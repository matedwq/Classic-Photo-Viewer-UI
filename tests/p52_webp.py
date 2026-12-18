"""Replay public animated WebPs through the viewer, shell and playback probes."""
import argparse, csv, hashlib, pathlib, subprocess, urllib.request, os
from concurrent.futures import ThreadPoolExecutor
from statistics import median

def replay(row):
    sha,url,size,count=row
    p=args.cache/(sha+'.webp')
    if not p.exists() and args.fetch:
        with urllib.request.urlopen(url,timeout=30) as response:
            data=response.read(int(size)+1)
        if hashlib.sha256(data).hexdigest()!=sha:
            raise ValueError('source changed '+url)
        p.write_bytes(data)
    data=p.read_bytes()
    if len(data)!=int(size) or hashlib.sha256(data).hexdigest()!=sha:
        raise ValueError('cache mismatch '+url)
    i=12
    frames=0
    while i+8<=len(data):
        frames+=data[i:i+4]==b'ANMF'
        i+=8+int.from_bytes(data[i+4:i+8],'little')
        i+=i%2
    if i!=len(data) or frames!=int(count) or frames==1:
        raise ValueError('bad frame count '+url)
    a=subprocess.run([args.build/'compatibility_probe',p],text=True,capture_output=True,timeout=90)
    b=None if not frames else subprocess.run([args.build/'webp_playback_probe',p,os.devnull],text=True,capture_output=True,timeout=90)
    parts=a.stdout.strip().split('\t')
    print(sha,a.stdout.strip(),b.returncode if b else "still",b.stderr.strip() if b else "",flush=True)
    if a.returncode or (b and b.returncode) or len(parts)!=4 or parts[0].startswith('!') or not parts[2].lower().startswith('webp:'):
        return None
    return int(parts[1]),int(parts[3]),frames

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('build',type=pathlib.Path)
    parser.add_argument('cache',type=pathlib.Path)
    parser.add_argument('--fetch',action='store_true')
    parser.add_argument("--ytlr",action="store_true")
    args=parser.parse_args()
    args.cache.mkdir(parents=True,exist_ok=True)
    with pathlib.Path(__file__).with_name('p52_ytlr.csv' if args.ytlr else 'p52_webp.csv').open() as f:
        rows=list(csv.reader(f))[1:]
    if len(rows)!=(13 if args.ytlr else 300) or len(set(r[0] for r in rows))!=len(rows) or sum(int(r[3])>1 for r in rows)!=(7 if args.ytlr else 300):
        raise ValueError('unexpected input count')
    with ThreadPoolExecutor(2)as pool:
        ok=list(filter(None,pool.map(replay,rows)))
    print(len(ok),'passed',sum(x[2]for x in ok),'frames')
    if ok:
        print('median display / thumbnail us',*[median(x[i]for x in ok)for i in (0,1)])
    raise SystemExit(len(ok)!=len(rows))
