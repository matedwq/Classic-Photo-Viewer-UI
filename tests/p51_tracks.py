"""Replay real AVIF tracks through AvifPlayback and check all displayed pixels."""
import argparse
import csv
import hashlib
from pathlib import Path
import subprocess
import tempfile

from p51_replay import fetch, verify


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('animation_probe', type=Path)
    parser.add_argument('cache', type=Path)
    parser.add_argument('--fetch', action='store_true')
    args = parser.parse_args()
    args.cache.mkdir(parents=True, exist_ok=True)
    with Path(__file__).with_suffix('.csv').open(encoding='utf-8') as f:
        tracks = {r['sample']: r for r in csv.DictReader(f)}
    with tempfile.TemporaryDirectory() as folder:
        output = Path(folder) / 'frame.bgra'
        with Path(__file__).with_name('p51_public_replay.csv').open(encoding='utf-8') as f:
            for row in csv.DictReader(f):
                if row['presentation'] != 'animation':
                    continue
                sample = row['sample']
                expected = tracks.pop(sample)
                path = fetch(args.cache, row) if args.fetch else args.cache / row['sha256']
                verify(path, row)
                result = subprocess.check_output([args.animation_probe.resolve(), path, output],
                                                 text=True, timeout=120)
                delays = list(map(int, result.split()))
                digest = hashlib.sha256(output.read_bytes()).hexdigest()
                if (len(delays) != int(expected['frames']) or sum(delays) != int(expected['milliseconds'])
                        or min(delays) <= 0 or digest != expected['bgra_sha256']):
                    raise ValueError('animation mismatch ' + sample)
                print(sample, len(delays), 'frames', sum(delays), 'ms')
    if tracks:
        raise ValueError('missing animation fixtures ' + str(sorted(tracks)))


if __name__ == '__main__':
    main()
