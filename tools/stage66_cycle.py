"""CI only. Compare the same native builds in both launch orders."""
import hashlib
import json
from pathlib import Path
import subprocess as sp
import sys

out = Path("measurements")
out.mkdir(exist_ok=True)
versions = {"cycle": "1.5.0", "previous": "1.6.0", "candidate": "1.6.1"}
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
for i, key in enumerate("012210120021"):
    tree = list(versions)[int(key)]
    path = out / f"cpv-{i:02d}.json"
    sp.run([binary(tree, "benchmark_tests"), path], check=True)
    data = json.loads(path.read_bytes())
    assert data["viewer"] == versions[tree] and data["complete"]
    assert data["suite"] == "CPV-2" and len(data["results"]) == 28
    print(i, data["viewer"], data["scores"], data["peak_bytes"], flush=True)

# Same three public DICOM controls as in stage 64. Verify the content
# and retain no image data in the report.
def read(file):
    return [json.loads(x) for x in Path(file).read_text(encoding="utf-8").splitlines()]

manifest = {r["sha256"]: r for r in read("tests/p66_scientific_corpus.jsonl")}
inputs = [r["sha256"] for r in read("docs/stage64-paired-images.jsonl") if r["format"] == "dcm"]
assert len(set(inputs)) == 3
for digest in inputs:
    row = manifest[digest]
    b = sp.check_output(["curl", "--proto", "=https", "-fsSL", "--retry", "3", "--max-time",
                         "100", "--max-filesize", str(row["bytes"]), row["url"]])
    assert len(b) == row["bytes"] and hashlib.sha256(b).hexdigest() == digest
    results = {"sha256": digest, "runs": []}
    for i in "12212112" * 2:
        tree = list(versions)[int(i)]
        values = sp.check_output([binary(tree, "medical65"), "--compare-memory"], input=b).decode().split()
        assert len(values) == 18 and "-" not in values
        identity = list(zip(values[0::3], values[1::3]))
        assert results.setdefault("pixels", identity) == identity
        results["runs"].append([versions[tree], *map(int, values[2::3])])
    print("DICOM", digest, len(results["runs"]), flush=True)
    save(digest + ".json", results)
