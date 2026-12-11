#!/usr/bin/env bash
# Reuse pinned local test SDK; never link into production.
set -euo pipefail
build=$(realpath "$1")
sdk="$build/heif-test-sdk"
lib="$sdk/extracted/usr/lib/x86_64-linux-gnu"
include="$sdk/extracted/usr/include"
plugin=$(find "$lib" -type f -name '*libde265*.so' -printf '%h\n' | head -n1)
[[ -n "$plugin" ]]
export LD_LIBRARY_PATH="$lib"
export LIBHEIF_PLUGIN_PATH="$plugin"
mkdir -p "$build/heif-full-container"
c++ -std=c++17 -O2 -I"$include" -I"$include/x86_64-linux-gnu" \
  tests/heif_full_container_oracle.cpp -L"$lib" -Wl,-l:libheif.so.1 \
  -Wl,-rpath-link,"$lib" -o "$build/heif_full_container_oracle"
ldd "$build/heif_full_container_oracle" | tee "$build/heif-full-container/oracle-ldd.txt"
grep -F "libheif.so.1 => $lib/libheif.so.1" "$build/heif-full-container/oracle-ldd.txt"
! grep -F 'not found' "$build/heif-full-container/oracle-ldd.txt"
cp "$sdk/package-sha256.txt" "$build/heif-full-container/package-sha256.txt"
python3 tests/verify_heif_full_container.py "$build/heif_alpha_probe" "$build/heif_full_container_oracle" "$build/hevc_visible_probe" "$build/heif_items_probe" "$build" "$build/heif-full-container"
