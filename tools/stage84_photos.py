"""Select the same originals as the Apple reader test and time the two native codecs."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import subprocess
import sys
import tempfile
from stage72_original import selection


def sample(worker, path, scalar=False):
    job = subprocess.run([worker, path] + (['scalar'] if scalar else []),
                         capture_output=True, text=True, timeout=60)
    if job.returncode == 2:
        return None, None
    job.check_returncode()
    fields = job.stdout.split()
    assert len(fields) == 8
    return fields[:3] + fields[4:7], [float(fields[3]), float(fields[7])]


def measure(index):
    item = files[index]
    result = dict(sha256=item['sha256'], fmt=item['fmt'], pairs=[])
    path = Path(root, str(index) + '.' + item['fmt'])
    subprocess.run(['curl', '--proto', '=https', '-fsSL', '--retry', '2', '--max-time', '80',
                    '--max-filesize', str(item['bytes']), '-o', str(path), item['url']], check=True)
    assert path.stat().st_size == item['bytes']
    assert hashlib.sha256(path.read_bytes()).hexdigest() == item['sha256']
    return path, result


if __name__ == '__main__':
    assert len(sys.argv) == 4 and sys.argv[1] == '--large'
    workers = sys.argv[2:]
    files, chosen = selection()
    indices = [i for i in chosen if files[i]['fmt'] in ('jpg', 'png')]
    assert len(indices) == 20
    with tempfile.TemporaryDirectory(dir='.') as root:
        with ThreadPoolExecutor(4) as pool:
            paths = list(pool.map(measure, indices))
        for path, result in paths:
            control, _ = sample(workers[1], path, True)
            result['control'] = control
            for i in range(8):
                times = [None, None]
                for j in (i % 2, 1 - i % 2):
                    image, times[j] = sample(workers[j], path)
                    assert image == control, (path, j, control, image)
                if control is None:
                    break
                result['pairs'].append(times)
            print(json.dumps(result), flush=True)
