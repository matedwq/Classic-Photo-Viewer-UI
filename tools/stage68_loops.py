"""Replay verified animations, including loop timing and five shell sizes."""
from pathlib import Path
import hashlib,concurrent.futures as cf,subprocess as sp,json,random,sys,threading
root=Path('build')
rows=[r for f in ['motion','additional']for r in map(json.loads,open('docs/stage48-'+f+'.jsonl')) if r.get('url') and r['format']in('gif','apng','webp')]
rows+=list(map(json.loads,open('docs/stage55-motion.jsonl')))
assert len(rows)==len(set(r['sha256'] for r in rows))==1864
gate=threading.Semaphore(2)
def check(i):
 r=rows[i]
 try:
  assert r['url'].startswith('https://')
  b=sp.check_output(['curl','--proto','=https','-fsSL','--retry','5','--retry-all-errors','--retry-delay','2','--max-time','120','--max-filesize',str(r['bytes']),r['url']])
  assert len(b)==r['bytes'] and hashlib.sha256(b).hexdigest()==r['sha256'],'input digest'
  with gate:
   v=sp.check_output([root/'play'],input=b,timeout=360).split()
   assert tuple(map(int,v))==(r['frames'],1,int(r['wrap'])),v
   z=sp.check_output([root/'replay','--motion'],input=b,timeout=240).decode().split()
   n=len(r['sizes'])
   assert len(z)==18 and z[::3][-n:]==r['sizes']and z[1::3][-n:]==r['hashes'],z[:6]
  print(i,r['format'],r['frames'],'OK',flush=True)
 except Exception as e:print(i,r['format'],r['frames'],'ERR',str(e)[:100],flush=True)
idx=list(range(int(sys.argv[1]),len(rows),int(sys.argv[2])))
random.Random(41).shuffle(idx)
with cf.ThreadPoolExecutor(5)as pool:list(pool.map(check,idx))
