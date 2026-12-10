#!/usr/bin/env bash
# Test-only SDK/runtime acquisition. No sudo, host installs or apt config changes.
set -euo pipefail
if [[ $# != 1 ]]; then
    echo 'Usage: bash tests/build_webp_canvas_oracle.sh build-dir' >&2
    exit 2
fi
build_dir=$(realpath "$1")
sdk="$build_dir/webp-test-sdk"
version=$(dpkg-query -W -f='${Version}' libwebp7:amd64)
headers=()
if [[ -f "$sdk/extracted/usr/include/webp/demux.h" ]]; then
    headers=(-I"$sdk/extracted/usr/include")
else
    [[ "$(dpkg-query -W -f='${Version}' libwebp-dev:amd64)" == "$version" ]]
    test -f /usr/include/webp/demux.h
fi
# Match the libwebp7 runtime and the SDK used by the earlier encoder gate.
# Acquire only the reference demux runtime, not a host-wide dependency.
mkdir -p "$sdk/demux/download" "$sdk/demux/extracted"
(
    cd "$sdk/demux/download"
    apt-get download "libwebpdemux2:amd64=$version"
)
shopt -s nullglob
packages=("$sdk/demux/download/"libwebpdemux2_*.deb)
[[ ${#packages[@]} == 1 ]]
[[ "$(dpkg-deb -f "${packages[0]}" Package)" == libwebpdemux2 ]]
[[ "$(dpkg-deb -f "${packages[0]}" Version)" == "$version" ]]
[[ "$(dpkg-deb -f "${packages[0]}" Architecture)" == amd64 ]]
sha256sum "${packages[0]}" | tee "$sdk/demux/package-sha256.txt"
dpkg-deb -x "${packages[0]}" "$sdk/demux/extracted"
libdir="$sdk/demux/extracted/usr/lib/x86_64-linux-gnu"
test -f "$libdir/libwebpdemux.so.2"
# Explicit local SONAME and relative RUNPATH keep this dependency isolated
# to the test oracle. The shipped application and native probes are unchanged.
c++ -std=c++17 -O2 "${headers[@]}" tests/webp_canvas_oracle.cpp \
    -L"$libdir" -Wl,-l:libwebpdemux.so.2 -Wl,-l:libwebp.so.7 \
    '-Wl,-rpath,$ORIGIN/webp-test-sdk/demux/extracted/usr/lib/x86_64-linux-gnu' \
    -o "$build_dir/webp_canvas_oracle"
ldd "$build_dir/webp_canvas_oracle" | tee "$sdk/demux/oracle-ldd.txt"
grep -F "libwebpdemux.so.2 => $libdir/libwebpdemux.so.2" "$sdk/demux/oracle-ldd.txt"
grep -F 'libwebp.so.7 =>' "$sdk/demux/oracle-ldd.txt"
if grep -F 'not found' "$sdk/demux/oracle-ldd.txt"; then exit 1; fi
echo "Test-only animation oracle build PASS (matching libwebp $version)"
