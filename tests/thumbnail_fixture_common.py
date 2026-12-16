"""Independent thumbnail fixture/oracle helpers; test-only, never production."""
from fractions import Fraction
import hashlib
import json
import os
from pathlib import Path
import subprocess


def sha(data):
    return hashlib.sha256(data).hexdigest()


def area_rgba(raw, width, height, edge):
    """Exact rational rectangle intersections and one final premultiplied round.

    Uses source-space Fraction boundaries; no native resizer/parser or encoded
    decoder is used. Input is independently known straight RGBA8.
    """
    assert len(raw) == width * height * 4 and 1 <= edge <= 1024
    if max(width, height) <= edge:
        ow, oh = width, height
    elif width >= height:
        ow, oh = edge, max(1, (height * edge + width // 2) // width)
    else:
        ow, oh = max(1, (width * edge + height // 2) // height), edge
    out = bytearray()
    for y in range(oh):
        y0, y1 = Fraction(y * height, oh), Fraction((y + 1) * height, oh)
        for x in range(ow):
            x0, x1 = Fraction(x * width, ow), Fraction((x + 1) * width, ow)
            sums = [Fraction(0) for _ in range(4)]
            for sy in range(int(y0), (y1.numerator + y1.denominator - 1) // y1.denominator):
                wy = min(y1, sy + 1) - max(y0, sy)
                for sx in range(int(x0), (x1.numerator + x1.denominator - 1) // x1.denominator):
                    weight = wy * (min(x1, sx + 1) - max(x0, sx))
                    r, g, b, a = raw[4 * (sy * width + sx):4 * (sy * width + sx + 1)]
                    for c, value in enumerate((b, g, r)):
                        sums[c] += Fraction(value * a, 255) * weight
                    sums[3] += a * weight
            cell = (x1 - x0) * (y1 - y0)
            for total in sums:
                value = total / cell + Fraction(1, 2)
                out.append(value.numerator // value.denominator)
    return ow, oh, bytes(out)


class Qualification:
    def __init__(self, probe, out, family, reference_kind):
        self.probe, self.out = Path(probe).resolve(), Path(out).resolve()
        self.out.mkdir(parents=True, exist_ok=True)
        revision = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()
        self.manifest = dict(schema=1, family=family, status="IN_PROGRESS",
                             revision=os.environ.get("GITHUB_SHA", revision),
                             run_id=os.environ.get("GITHUB_RUN_ID", "local"),
                             run_attempt=os.environ.get("GITHUB_RUN_ATTEMPT", "0"),
                             reference_kind=reference_kind,
                             probe_sha256=sha(self.probe.read_bytes()),
                             registration_enabled=False, positive=0, negative=0,
                             rows=[], negative_rows=[])

    def positive(self, id, suffix, encoded, width, height, rgba, edge, expected_path):
        w, h, expected = area_rgba(rgba, width, height, edge)
        return self.expected(id, suffix, encoded, edge, w, h, expected, expected_path)

    def expected(self, id, suffix, encoded, edge, width, height, expected, expected_path):
        file, reference = self.out / (id + suffix), self.out / (id + ".reference.bgra")
        file.write_bytes(encoded)
        reference.write_bytes(expected)
        actual = self.out / (id + ".native.bgra")
        actual.unlink(missing_ok=True)
        q = subprocess.run([str(self.probe), str(file), str(edge), str(actual)],
                           text=True, capture_output=True, timeout=30)
        (self.out / (id + ".native.log")).write_text(q.stdout + q.stderr)
        assert q.returncode == 0, (id, q.stderr)
        meta = json.loads(q.stdout)
        assert meta["status"] == "PASS" and meta["path"] == expected_path, (id, meta)
        assert meta["width"] == width and meta["height"] == height
        assert meta["bytes"] == len(expected) == width * height * 4
        assert actual.read_bytes() == expected, (id, "independent premultiplied BGRA mismatch")
        assert file.read_bytes() == encoded and reference.read_bytes() == expected
        alpha = any(expected[i] != 255 for i in range(3, len(expected), 4))
        assert meta["alpha"] is alpha
        row = dict(id=id, file=file.name, sha256=sha(encoded), edge=edge, width=width, height=height,
                   alpha=alpha, reference_file=reference.name, reference_sha256=sha(expected),
                   native_sha256=sha(actual.read_bytes()), path=expected_path, native_metadata=meta)
        self.manifest["rows"].append(row)
        self.manifest["positive"] += 1
        self.save()
        print("thumbnail", self.manifest["family"], id, "PASS", flush=True)
        return row

    def negative(self, id, suffix, encoded, edge=256):
        file, output = self.out / (id + suffix), self.out / (id + ".rejected.bgra")
        file.write_bytes(encoded)
        output.unlink(missing_ok=True)
        q = subprocess.run([str(self.probe), str(file), str(edge), str(output)],
                           text=True, capture_output=True, timeout=30)
        (self.out / (id + ".native.log")).write_text(q.stdout + q.stderr)
        assert q.returncode == 1 and not q.stdout.strip() and q.stderr.strip(), (id, q)
        assert not output.exists() and file.read_bytes() == encoded
        self.manifest["negative_rows"].append(dict(id=id, file=file.name, sha256=sha(encoded),
                                                  edge=edge, expected_exit=1))
        self.manifest["negative"] += 1
        self.save()

    def save(self):
        (self.out / "manifest.json").write_text(json.dumps(self.manifest, indent=2) + "\n")

    def finish(self, positive, negative):
        assert self.manifest["positive"] == positive and self.manifest["negative"] == negative
        ids = [r["id"] for group in ("rows", "negative_rows") for r in self.manifest[group]]
        assert len(ids) == len(set(ids))
        self.manifest["status"] = "PASS"
        self.save()
