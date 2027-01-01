"""Replay pinned public captures. Store only non-image measurements and hashes."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from stage59_cameras import capture


def view(exe, path, mode="--view"):
    with path.open('rb') as src:
        p = subprocess.run([exe, mode], stdin=src, capture_output=True, timeout=240, check=True)
    thumb, frame = [row.split() for row in p.stderr.decode().splitlines()]
    assert thumb[0] == 'thumb' and frame[0] in ('viewer', 'preview'), (thumb, frame)
    return dict(kind=frame[0], size=frame[1:3], display=frame[4],
                poster=thumb[4:], route=thumb[1], read=int(thumb[2]),
                us=[int(thumb[3]), int(frame[3])])


def test(row, old, new):
    assert row['url'].startswith(('https://raw.githubusercontent.com/', 'https://img.photographyblog.com/'))
    assert 0 < row['bytes'] <= 256 << 20
    with TemporaryDirectory() as tmp:
        path = Path(tmp) / 'sample'
        subprocess.run(['curl', '--proto', '=https', '-fsSL', '--retry', '3',
                        '--max-filesize', str(row['bytes']), '--max-time', '150',
                        '-o', path, row['url']], check=True)
        assert path.stat().st_size == row['bytes'] and hashlib.sha256(path.read_bytes()).hexdigest() == row['sha']
        sample = capture(new, path, '--samples')
        assert row['sensor'] == sample[0], sample
        trials = []
        for order in ((old, new), (new, old)):
            a, b = [view(exe, path) for exe in order]
            if order[0] == new:
                a, b = b, a
            assert a['kind'] == row['before'] and b['kind'] == 'viewer', (a, b)
            assert a['poster'][:2] == b['poster'][:2] and a['route']==b['route'], (a, b)
            if 'jpeg' in a['route']:
                assert a['poster'] == b['poster'], (a, b)
            if a['kind'] == 'viewer':
                assert a['size'] == b['size'], (a, b)
            if trials:
                for prev, now in zip(trials[0], (a, b)):
                    assert all(now[k] == prev[k] for k in prev if k != 'us'), row['id']
            trials.append([a, b])
        scalar = view(new, path, '--scalar-view')
        assert all(scalar[key] == trials[0][1][key] for key in ('kind','size','display','poster')), row['id']
        out = dict(id=row['id'], sensor=sample, trials=trials, scalar=scalar)
        if row.get('sizes'):
            out['sizes'] = capture(new, path, '--sizes')
            assert trials[0][1]['poster'] == out['sizes'][2][5:]
        return out


if __name__ == '__main__':
    failures = []
    for line in Path('docs/stage80-camera-inputs.jsonl').read_text().splitlines():
        item = json.loads(line)
        try:
            print(json.dumps(test(item, *sys.argv[1:3])), flush=True)
        except Exception as exc:
            failures.append(item['id'])
            print(item['id'], str(exc), file=sys.stderr, flush=True)
    if failures:
        raise SystemExit(f'Inspect {failures}')
