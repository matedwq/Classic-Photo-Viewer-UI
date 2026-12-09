"""Test-only independent oracle; no Python dependency in the viewer."""
import pathlib
import sys
import zlib

prefix = sys.argv[1]
raw = pathlib.Path(prefix + ".raw").read_bytes()
for mode in range(4):
    encoded = pathlib.Path(prefix + f".{mode}.z").read_bytes()
    decoder = zlib.decompressobj()
    decoded = decoder.decompress(encoded) + decoder.flush()
    if decoded != raw or not decoder.eof or decoder.unused_data or decoder.unconsumed_tail:
        raise RuntimeError(f"Independent zlib mismatch: mode {mode}")
    print(f"Independent zlib mode {mode}: PASS, {len(encoded)} bytes")
