"""Real-file RAW regression. Test data and independent decoders are not shipped."""
import argparse
import hashlib
import json
import subprocess
import tempfile
from pathlib import Path


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('build', type=Path)
    parser.add_argument('cache', type=Path)
    parser.add_argument('--fetch', action='store_true')
    parser.add_argument('--com', action='store_true')
    parser.add_argument('--cr3-thumbnails', action='store_true')
    args = parser.parse_args()
    build = args.build.resolve()
    cache = args.cache.resolve()
    cache.mkdir(parents=True, exist_ok=True)
    rows = [json.loads(line) for line in Path(__file__).with_name(
        'compatibility_corpus.jsonl').read_text('utf-8').splitlines()]
    cases = json.loads(Path(__file__).with_suffix('.json').read_text('utf-8'))
    with tempfile.TemporaryDirectory(dir=cache) as work:
        sensor = Path(work) / 'sensor'
        for case in cases:
            if args.cr3_thumbnails and not case['crx']:
                continue
            i = case['index']
            row = rows[i]
            require(row['sha256'] == case['source'], 'changed corpus entry')
            original = cache / f"{i}.{row['group']}"
            if args.fetch and not original.exists():
                tmp = Path(work) / 'download'
                subprocess.run(['curl', '-fsSL', '--retry', '2', '--max-time', '180',
                                '--max-filesize', str(row['bytes']), '-o', tmp, row['url']], check=True)
                require(digest(tmp) == case['source'], row['url'])
                tmp.replace(original)
            require(digest(original) == case['source'], str(original))
            def run(name, *extra):
                return subprocess.check_output([build / name, original, *extra],
                                               timeout=120, text=True).strip()
            info = run('camera_raw_tests', sensor).split()
            require(digest(sensor) == case['sensor'], f'{i} sensor')
            display, _, thumb, _ = run('compatibility_probe').split('\t')
            print(i, display, thumb, flush=True)
            require(display == 'x'.join(info[8:10]), f'{i} preview or wrong dimensions')
            if not case['crx']:
                continue
            require(thumb == 'CR3:camera-crx-preview', f'{i} CRX thumbnail')
            if args.com:
                target = Path(work) / 'bitmap'
                for edge in (96, 256, 512):
                    target.unlink(missing_ok=True)
                    data = json.loads(subprocess.check_output([
                        build / 'thumbnail_com_probe.exe', build / 'ClassicPhotoThumbnail.dll',
                        original, str(edge), target], timeout=60))
                    w, h = data['width'], data['height']
                    require(data['status'] == 'PASS' and max(w, h) == edge and
                            min(w, h) > edge // 2 and target.stat().st_size == w*h*4 and
                            len(set(target.read_bytes())) > 32, f'{i} COM {edge}')
                    print(i, edge, data, flush=True)
                require(digest(original) == case['source'], 'provider changed source')


if __name__ == '__main__':
    main()
