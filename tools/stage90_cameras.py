"""Measure first development and seekable thumbnails on the stage 90 cases."""
from pathlib import Path
import hashlib
import json
import subprocess
import sys
import tempfile
from stage59_cameras import capture
from stage81_cameras import view


def measure(row, old, new):
    url = row['url']
    assert url.startswith(('https://raw.githubusercontent.com/', 'https://img.photographyblog.com/'))
    assert 0 < row['bytes'] <= 256 << 20
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / 'capture'
        subprocess.run(['curl', '-fsSL', '--proto', '=https', '--retry', '3',
                        '--max-filesize', str(row['bytes']), '--max-time', '150',
                        '-o', path, url], check=True)
        assert path.stat().st_size == row['bytes']
        assert hashlib.sha256(path.read_bytes()).hexdigest() == row['sha']
        sample = capture(new, path, '--samples')
        assert sample[0] == row['sensor']
        assert capture(old, path, '--samples')[:4] == sample[:4]
        trials = []
        for order in [(old, new), (new, old)] * 2:
            pair = {exe: view(exe, path) for exe in order} if row['before'] else {new: view(new, path)}
            current = pair[new]
            assert current['kind'] == 'viewer' and current['size'] == row['size']
            if old in pair:
                assert pair[old]['kind'] == row['before']
                assert all(pair[old][k] == current[k] for k in ('kind', 'size', 'display', 'poster'))
            trials.append([pair.get(old), current])
        scalar = view(new, path, '--scalar-view')
        for _, frame in trials:
            assert all(frame[k] == scalar[k] for k in ('kind', 'size', 'display', 'poster'))
        sizes = capture(new, path, '--sizes')
        assert sizes[2][5:] == scalar['poster']
        return dict(id=row['id'], sensor=sample, trials=trials, sizes=sizes)


if __name__ == '__main__':
    for line in Path('tests/stage90-cameras.jsonl').read_text().splitlines():
        print(json.dumps(measure(json.loads(line), *sys.argv[1:3])), flush=True)
