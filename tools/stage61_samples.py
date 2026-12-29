"""Check public SVGA movies against their pinned bytes and native renderer."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

extended = '--all' in sys.argv
manifest = 'docs/stage61-svga-all.jsonl' if extended else 'docs/stage61-svga.jsonl'
rows = [json.loads(line) for line in Path(manifest).read_text().splitlines()]
assert len(set(row['sha256'] for row in rows)) == len(rows) == (111 if extended else 35)
with tempfile.TemporaryDirectory(dir='.') as temp:
    for index, row in enumerate(rows):
        assert row['url'].startswith('https://raw.githubusercontent.com/')
        path = Path(temp) / f'{index}.svga'
        subprocess.run(['curl', '--proto', '=https', '-fsSL', '--retry', '3', '--max-time', '90',
                        '--max-filesize', str(row['bytes']), '-o', str(path), row['url']], check=True)
        assert path.stat().st_size == row['bytes']
        assert hashlib.sha256(path.read_bytes()).hexdigest() == row['sha256']
        subprocess.run([sys.argv[1], str(path)], check=True, timeout=90)
        path.unlink()
