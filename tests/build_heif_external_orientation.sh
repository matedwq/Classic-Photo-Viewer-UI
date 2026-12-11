#!/usr/bin/env bash
set -euo pipefail
build=$(realpath "$1")
sdk="$build/heif-test-sdk"
lib="$sdk/extracted/usr/lib/x86_64-linux-gnu"
include="$sdk/extracted/usr/include"
plugin=$(find "$lib" -type f -name '*x265*.so' -printf '%h\n' | head -n1)
[[ -n "$plugin" ]]
export LD_LIBRARY_PATH="$lib"
export LIBHEIF_PLUGIN_PATH="$plugin"
out="$build/heif-external-orientation"
mkdir -p "$out"
cp "$sdk/package-sha256.txt" "$out/package-sha256.txt"
sha256sum tests/heif_orientation_encoder.cpp >"$out/encoder-source-sha256.txt"
c++ -std=c++17 -Wall -Wextra -Werror -O2 -I"$include" -I"$include/x86_64-linux-gnu" \
 tests/heif_orientation_encoder.cpp -L"$lib" -Wl,-l:libheif.so.1 -Wl,-rpath-link,"$lib" -o "$build/heif_orientation_encoder" 2>&1 | tee "$out/compiler.log"
ldd "$build/heif_orientation_encoder" | tee "$out/encoder-ldd.txt"
grep -F "libheif.so.1 => $lib/libheif.so.1" "$out/encoder-ldd.txt"
! grep -F 'not found' "$out/encoder-ldd.txt"
if grep -R -E 'heif_context_(encode_grid|add_grid_image)' "$include/libheif" "$include/x86_64-linux-gnu/libheif" >"$out/grid-authoring-api.txt" 2>/dev/null; then
 echo "grid authoring API declaration found; not exercised by this orientation test" >>"$out/grid-authoring-api.txt"
else
 echo "grid authoring API declaration not found in pinned SDK headers" >>"$out/grid-authoring-api.txt"
fi
python3 tests/verify_heif_external_orientation.py "$build/hevc_visible_probe" "$build/hevc_ffmpeg_quant_oracle" "$build" "$out"
