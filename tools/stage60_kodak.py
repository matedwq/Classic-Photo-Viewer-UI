"""Check native K25 colour and 256 px thumbnails against the saved renders."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

from stage59_cameras import capture


def compare(row, old, new, same_colour=False):
    assert row["source"].startswith("https://sembiance.com/fileFormatSamples/image/kodakK25/")
    with tempfile.TemporaryDirectory() as folder:
        file = Path(folder) / "sensor.K25"
        subprocess.run(["curl", "--proto", "=https", "-fsSL", "--retry", "2",
                        "--max-time", "40", "--max-filesize", str(row["bytes"]),
                        "-o", str(file), row["source"]], check=True)
        assert hashlib.sha256(file.read_bytes()).hexdigest() == row["sha256"]
        a, b = [], []
        for exe in (old, new, new, old, new, old, old, new):
            result = capture(exe, file, "--view")
            bucket = a if exe == old else b
            if bucket:
                assert result[2:] == bucket[0][2:]
            bucket.append(result)
        record = dict(sha256=row["sha256"], before=a, after=b)
        if "--quick-look" in sys.argv:
            first, second = sys.argv[sys.argv.index("--quick-look")+1:]
            record["quicklook"] = {"before": [], "after": []}
            for probe in (first, second, second, first, second, first, first, second):
                values = list(map(int, subprocess.check_output([probe, file], timeout=20).split()))
                assert len(values) == 9 and min(values) > 0 and values[-1] == int(a[0][7])
                record["quicklook"]["before" if probe == first else "after"].append(values[:-1])
        print(json.dumps(record), flush=True)
        assert a[0][2:4] == b[0][2:4] and a[0][5:7] == b[0][5:7]
        assert a[0][4] == (row["hashes"][0] if same_colour else row["before"])
        if same_colour:
            assert a[0][2:] == b[0][2:]
        assert b[0][4] == row["hashes"][0] and b[0][7] == row["hashes"][3]


if __name__ == "__main__":
    cases = json.loads(Path("docs/stage60-colour.json").read_text())
    errors = []
    for row in cases:
        if "holdout_mae" in row:
            try:
                compare(row, *sys.argv[1:3], same_colour="--same-colour" in sys.argv[3:])
            except Exception as exc:
                errors.append((row["sha256"], repr(exc)))
    if errors:
        raise SystemExit(str(errors))
