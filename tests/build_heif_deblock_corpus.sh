#!/usr/bin/env bash
# Isolate new fixture generation from existing regression gates.
set -euo pipefail
[[ $# == 1 ]]
build=$(realpath "$1")
sdk="$build/heif-test-sdk"
lib="$sdk/extracted/usr/lib/x86_64-linux-gnu"
plugin=$(find "$lib" -type f -name '*x265*.so' -printf '%h\n' | head -n1)
[[ -n "$plugin" ]]
export LD_LIBRARY_PATH="$lib"
export LIBHEIF_PLUGIN_PATH="$plugin"
x265="$sdk/extracted/usr/bin/x265"
test -x "$x265"
mkdir -p "$build/heif-deblock-active"
ldd "$x265" | tee "$build/heif-deblock-active/x265-ldd.txt"
! grep -F 'not found' "$build/heif-deblock-active/x265-ldd.txt"
grep -F "libx265.so.199 => $lib/libx265.so.199" "$build/heif-deblock-active/x265-ldd.txt"
"$x265" --version 2>&1 | tee "$build/heif-deblock-active/x265-version.txt"
sha256sum "$x265" "$lib/libx265.so.199" > "$build/heif-deblock-active/x265-sha256.txt"
python3 tests/generate_heif_deblock_corpus.py "$build/heif_container_oracle" "$build/heif_real_probe" "$x265" "$build/heif-deblock-active"
