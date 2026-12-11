"""Test-only table oracle from the existing hash-pinned FFmpeg 7.1.1 SDK."""
import itertools
import json
from pathlib import Path
import re
import subprocess
import sys
probe, source, output = sys.argv[1:]
text = re.sub(r"//[^\n]*|/\*.*?\*/", "", Path(source).read_text(), flags=re.S)
def table(name, n):
    match = re.search(r"\b" + name + r"\s*\[\s*\d*\s*\]\s*=\s*\{([^}]+)\}", text)
    assert match, name
    values = list(map(int, re.findall(r"\d+", match[1])))
    assert len(values) == n, (name, len(values))
    return values
beta, tc, chroma = table("betatable", 52), table("tctable", 54), table("qp_c", 14)
def clip(x, hi):
    return max(0, min(hi, x))
def reference(row):
    depth, c, p, q, bs, b, t, o = row
    if not bs or (c and bs != 2):
        return 0, 0
    avg = (p + q + 1) // 2
    if c:
        i = clip(avg + o, 57)
        mapped = i if i < 30 else chroma[i-30] if i <= 43 else i-6
        return 0, tc[clip(mapped + 2 + 2*t, 53)]
    return beta[clip(avg + 2*b, 51)], tc[clip(avg + 2*(bs-1) + 2*t, 53)]
rows = []
for depth in (8, 10):
    qp = range(-6*(depth-8), 52)
    rows.extend((depth,0,p,q,s,-t,t,0) for p,q,s,t in itertools.product(qp,qp,range(3),range(-6,7)))
    rows.extend((depth,0,p,p,s,b,t,0) for p,s,b,t in itertools.product(qp,range(3),range(-6,7),range(-6,7)))
    rows.extend((depth,c,p,p,s,0,t,o) for c,p,s,t,o in itertools.product((1,2),qp,range(3),range(-6,7),range(-12,13)))
result = subprocess.run([probe], input="".join(" ".join(map(str,r))+"\n" for r in rows),
                        text=True,capture_output=True,check=True)
lines = result.stdout.splitlines()
assert len(lines) == len(rows), (len(lines),len(rows))
failures = []
failed = 0
for row, line in zip(rows,lines):
    expected = reference(row)
    actual = tuple(map(int,line.split()))
    if actual != expected:
        failed += 1
        if len(failures)<16:
            failures.append(dict(row=row,expected=expected,actual=actual))
report = dict(vectors=len(rows),failed=failed,first_mismatches=failures,
              reference="FFmpeg 7.1.1 filter.c normative tables; independent Python threshold equations")
out=Path(output)
out.mkdir(parents=True,exist_ok=True)
(out/"report.json").write_text(json.dumps(report,indent=2)+"\n")
assert not failed, failures
print(f"HEVC independent deblock thresholds: {len(rows)}/{len(rows)} exact PASS")
