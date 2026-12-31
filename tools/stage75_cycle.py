"""CI only. Compare the same native builds in both launch orders."""
import json
from pathlib import Path
import subprocess as sp
import sys

out = Path("measurements")
out.mkdir(exist_ok=True)
versions = {"cycle": "1.6.0", "previous": "1.6.9", "candidate": "1.7.0"}
windows = sys.platform == "win32"

def binary(tree, name):
    root = Path(tree, "out")
    return root / "Release" / (name + ".exe") if windows else root / name

def sizes(tree):
    if windows:
        app = binary(tree, "ClassicPhotoViewer")
        extension = app.with_name("ClassicPhotoThumbnail.dll")
    else:
        root = Path(tree, "out/ClassicPhotoViewer.app/Contents")
        app = root / "MacOS/ClassicPhotoViewer"
        extension = root / "PlugIns/ClassicPhotoThumbnail.appex/Contents/MacOS/ClassicPhotoThumbnail"
    return [f.stat().st_size for f in (app, extension)]

def save(file, data):
    (out / file).write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")

# Reverse every block of three before switching the middle version.
save("sizes.json", {v: sizes(k) for k, v in versions.items()})
for i, key in enumerate("012210120021201102"):
    tree = list(versions)[int(key)]
    path = out / f"cpv-{i:02d}.json"
    sp.run([binary(tree, "benchmark_tests"), path], check=True)
    data = json.loads(path.read_bytes())
    assert data["viewer"] == versions[tree] and data["complete"]
    assert data["suite"] == "CPV-2" and len(data["results"]) == 28
    print(i, data["viewer"], data["scores"], data["peak_bytes"], flush=True)
