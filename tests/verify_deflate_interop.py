"""Test-only independent oracle; no Python dependency in the viewer."""
import pathlib
import sys
import zlib

prefix = sys.argv[1]
count = 0
for case in ("pattern", "empty", "repeat", "random", "alphabet", "dynamic"):
    name = prefix + "." + case
    raw = pathlib.Path(name + ".raw").read_bytes()
    for mode in range(4):
        encoded = pathlib.Path(name + f".{mode}.z").read_bytes()
        decoder = zlib.decompressobj()
        decoded = decoder.decompress(encoded) + decoder.flush()
        if decoded != raw or not decoder.eof or decoder.unused_data or decoder.unconsumed_tail:
            raise RuntimeError(f"Independent zlib mismatch: {case}, mode {mode}")
        if mode < 3 and ((encoded[2] >> 1) & 3) != mode:
            raise RuntimeError(f"Wrong forced block mode: {case}, mode {mode}")
        count += 1
        print(f"Independent zlib {case} mode {mode}: PASS, {len(encoded)} bytes")
print(f"Independent zlib interoperability: {count}/24 PASS")
