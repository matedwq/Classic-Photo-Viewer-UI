"""Replay a disjoint shard of the public corpus using the shipping C++ core."""
import argparse
import concurrent.futures
import csv
import json
from pathlib import Path
import random
import tempfile
from compatibility_replay import check

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('build', type=Path)
parser.add_argument('index', type=int, choices=range(4))
parser.add_argument('--cache', type=Path)
parser.add_argument('--fetch', action='store_true')
args = parser.parse_args()
base = Path(__file__).resolve().parent
records = list(map(json.loads, (base / 'compatibility_corpus.jsonl').read_text().splitlines()))
updates = json.loads((base / 'compatibility_updates.json').read_text())
with (base / 'p51_public_replay.csv').open() as manifest:
    avif = {r['sha256']: [r['first_image'], r['thumbnail_256']]
            for r in csv.DictReader(manifest) if r['sample'].endswith('.avif')}
assert len(records) == len({r['sha256'] for r in records}) == 2736

def replay(i):
    row = records[i]
    row.update(updates.get(row['sha256'], {}))
    if row['group'] == 'avif':
        row['result'] = avif[row['sha256']]
    try:
        with tempfile.TemporaryDirectory() as folder:
            check(args, row, Path(folder))
        outcome = 'OK'
    except Exception as exc:
        outcome = 'ERR ' + str(exc).replace('\n', ' ')[:130]
    print(i, row['group'], outcome, flush=True)

jobs = list(range(args.index, len(records), 4))
random.Random(57).shuffle(jobs)
with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
    list(pool.map(replay, jobs))
