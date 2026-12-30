"""Orchestrate the two native camera probes. Retain hashes and timings only."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile


def capture(exe, file, mode, arq=False):
    args = [exe, mode] + (["--arq"] if arq else [])
    with file.open("rb") as source, tempfile.TemporaryFile() as output:
        result = subprocess.run(args, stdin=source, stdout=output, stderr=subprocess.PIPE,
                                timeout=240, check=True)
        lines = [line.split() for line in result.stderr.decode().splitlines()]
        if mode == "--sizes":
            seeks = [t for t in lines if t[1] == "seek"]
            assert [int(t[0]) for t in seeks] == [96, 128, 256, 512, 1024]
            assert all(len(t) == 8 and max(map(int, t[5:7])) == int(t[0]) for t in seeks), seeks
            return seeks
        if mode == "--samples":
            assert lines[1][0] == "sensor" and output.tell()
            digest = hashlib.sha256()
            output.seek(0)
            for chunk in iter(lambda: output.read(1048576), b""):
                digest.update(chunk)
            return [digest.hexdigest(), *map(int, lines[1][1:])]
        t, image = lines
        assert image[0] == "viewer" and t[0] == "thumb", lines
        return [int(image[3]), int(t[3]), *image[1:3], image[4], *t[4:], t[1], int(t[2])]


def compare(row, old, new, same_colour=False):
    n = row["id"]
    if row.get("mirror"):
        assert row["url"].startswith("https://raw.githubusercontent.com/")
    else:
        assert row["url"].startswith(f"https://raw.pixls.us/getfile.php/{n}/")
    with tempfile.TemporaryDirectory() as folder:
        file = Path(folder) / ("sensor." + row["ext"])
        subprocess.run(["curl", "--proto", "=https", "-fsSL", "--retry", "2",
                        "--max-time", "120", "--max-filesize", "360000000",
                        "-o", str(file), row["url"]], check=True)
        assert hashlib.sha256(file.read_bytes()).hexdigest() == row["sha"]
        arq = row["ext"] == "ARQ"
        samples = capture(new, file, "--samples", arq)
        out = dict(id=n, sensor=samples, size=file.stat().st_size)
        if not row.get("mirror") and n in {885, 2204, 6949, 7273, 7282, 3472, 3721, 3255}:
            out["added"] = capture(new, file, "--view", arq)
            if n in {3472, 3721, 6949, 3255}:
                out["thumbnails"] = capture(new, file, "--sizes", arq)
            return out
        assert capture(old, file, "--samples")[:4] == samples[:4]
        a, b = [], []
        for exe in (old, new, new, old, new, old, old, new):
            result = capture(exe, file, "--view")
            if "--stage69" in sys.argv and row["ext"] == "DNG":
                # Six DNGs with separately recorded output for each version.
                # The underlying sensor plane and geometry must still match.
                pins = json.loads(Path("docs/stage69-dng.json").read_text())[str(n)]
                version = "163" if exe == old else "164"
                assert result[4] == pins["display_" + version], (n, version, result)
                assert result[7] == pins["thumbnail_" + version], (n, version, result)
                if a:
                    assert a[0][2:4] + a[0][5:7] == result[2:4] + result[5:7]
            elif n == 1111 and Path("docs/stage60-colour.json").exists():
                # The DP0 Quattro has an intentional display response change.
                # Both expected fingerprints come from the independent replay.
                data = json.loads(Path("docs/stage60-colour.json").read_text())
                ref = next(r for r in data if r["sha256"] == row["sha"])
                expected = ref["before"] if exe == old and not same_colour else ref["hashes"][0]
                assert result[4] == expected, (n, expected, result)
                assert result[7] == ref["hashes"][3]
                if a:
                    assert a[0][2:4] + a[0][5:8] == result[2:4] + result[5:8]
            elif a:
                assert a[0][2:8] == result[2:8], (n, a[0], result)
            (a if exe == old else b).append(result)
        out.update(before=a, after=b)
        return out


if __name__ == "__main__":
    mirrored = "--mirrors" in sys.argv[3:]
    manifest = "stage60-camera-inputs.jsonl" if mirrored else "stage59-camera-inputs.jsonl"
    rows = (Path("docs") / manifest).read_text().splitlines()
    errors = []
    for line in rows:
        row = json.loads(line)
        try:
            row["mirror"] = mirrored
            print(json.dumps(compare(row, *sys.argv[1:3], same_colour="--same-colour" in sys.argv[3:])), flush=True)
        except Exception as exc:
            errors.append((row["id"], str(exc)))
            print(row["id"], str(exc), file=sys.stderr, flush=True)
    if errors:
        raise SystemExit(f"{len(errors)} cases need inspection")
