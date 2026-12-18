"""Replay full sensor digests, Properties and thumbnail paths for additional cameras."""
import argparse
import csv
import hashlib
from pathlib import Path
import subprocess
import tempfile
from p51_replay import fetch, verify


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('camera_raw_tests', type=Path)
    parser.add_argument('cache', type=Path)
    parser.add_argument('--fetch', action='store_true')
    args = parser.parse_args()
    args.cache.mkdir(parents=True, exist_ok=True)
    probe = args.camera_raw_tests.resolve()
    with tempfile.TemporaryDirectory() as folder:
        sensor = Path(folder) / 'sensor.raw'
        with Path(__file__).with_suffix('.csv').open(encoding='utf-8') as stream:
            for row in csv.DictReader(stream):
                sample = row['sample']
                path = args.cache / sample
                if not path.is_file():
                    path = fetch(args.cache, row) if args.fetch else args.cache / row['sha256']
                verify(path, row)
                subprocess.run([probe, path, sensor], check=True, timeout=60, stdout=subprocess.DEVNULL)
                if hashlib.sha256(sensor.read_bytes()).hexdigest() != row['sensor_sha256']:
                    raise ValueError('sensor mismatch ' + sample)
                result = subprocess.check_output([probe, path, 'thumb'], text=True, timeout=30)
                print(sample, result.strip())


if __name__ == '__main__':
    main()
