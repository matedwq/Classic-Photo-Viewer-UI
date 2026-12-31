"""Feed hash-verified Stage 58 originals to two local C++ probes without retaining the images."""
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import threading

before, after, output = map(Path, sys.argv[1:4])
records = [json.loads(line) for line in Path("docs/stage58-holdout.jsonl").read_text().splitlines()]
active = threading.BoundedSemaphore(3)
done = {int(line.split()[0]) for line in output.read_text().splitlines()} if output.exists() else set()
lock = threading.Lock()

def check(i):
    row = records[i]
    url = row["url"]
    if not url.startswith("https://raw.githubusercontent.com/"):
        raise ValueError("unexpected origin")
    try:
        data = subprocess.check_output(["curl", "-fsSL", "--max-time", "40", "--retry", "2", url])
        if hashlib.sha256(data).hexdigest() != row["sha256"] or len(data) != row["bytes"]:
            raise ValueError("changed input")
        with active:
            columns = [str(i), row["fmt"], row["sha256"]]
            for exe in [before, after]:
                r = subprocess.run([str(exe.resolve())], input=data, capture_output=True, timeout=120)
                values = r.stdout.decode().strip().split("\t")
                if r.returncode or len(values) != 9:
                    raise ValueError((exe.name, r.returncode, r.stderr[:120]))
                columns.extend(values)
            with lock, output.open("a", encoding="utf8") as f:
                print("\t".join(columns), file=f)
    except Exception as e:
        print(i, e, file=sys.stderr, flush=True)

with ThreadPoolExecutor(7) as pool:
    list(pool.map(check, (i for i in range(len(records)) if i not in done)))
if len(output.read_text().splitlines()) != len(records):
    sys.exit("Some inputs were unavailable or disagreed. Rerun to retry remaining records.")
