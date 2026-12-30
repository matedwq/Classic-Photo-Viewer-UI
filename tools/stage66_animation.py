"""Time original public animations on Apple silicon. Do not ship any input data."""
import hashlib
import json
from pathlib import Path
import subprocess as sp
import sys

out = Path("actual.jsonl")
hosts = ["https://fonts.gstatic.com/", "https://media.githubusercontent.com/"]
for fmt in ["gif", "apng", "webp"]:
    pool = []
    for group in ["48-motion", "48-additional", "55-motion"]:
        for r in map(json.loads, Path("docs/stage" + group + ".jsonl").read_bytes().splitlines()):
            if (r["format"] == fmt and 8 <= r["frames"] <= 100 and
                    r.get("url", "").startswith(tuple(hosts)) and 150000 <= r["bytes"] <= 2000000):
                pool.append(r)
    pool.sort(key=lambda r: (r["bytes"], r["sha256"]))
    # Reproduce the first eight inputs exactly, then take 92 separate
    # size quantiles. No choice depends on decode or timing results.
    same = [pool[i * len(pool) // 9] for i in range(1, 9)]
    remaining = [r for r in pool if r not in same]
    assert len(remaining) >= 92
    batch = same + [remaining[(2*i+1)*len(remaining)//184] for i in range(92)]
    assert len({r['sha256'] for r in batch}) == 100
    for i, row in enumerate(batch):
        data = sp.check_output(["curl", "-fsSL", "--proto", "=https", "--retry", "3",
                                "--max-time", "90", "--max-filesize", str(row["bytes"]), row["url"]])
        assert len(data) == row["bytes"] and hashlib.sha256(data).hexdigest() == row["sha256"]
        result = dict(sha256=row["sha256"], format=fmt, runs=[])
        for variant in ("01101001" if len(sys.argv) == 1 else "0"):
            path = ["old/out/actual65", "out/actual65"][int(variant)] if len(sys.argv) == 1 else sys.argv[1]
            line = list(map(int, sp.check_output([path], input=data, timeout=120).split()))
            assert len(line) == 6 and min(line[3:]) > 0 and line[0] == row["frames"]
            assert result.setdefault("identity", line[:3]) == line[:3]
            result["runs"].append([int(variant), *line[3:]])
        print(fmt, i, row["frames"], "matched", flush=True)
        if len(sys.argv) == 1:
            with out.open("a", encoding="utf-8") as target:
                print(json.dumps(result), file=target)
