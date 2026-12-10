#!/usr/bin/env bash
# Test-only: acquire exactly the installed runtime's development headers
# without sudo, package installation, or modifying the host apt configuration.
set -euo pipefail
if [[ $# != 1 ]]; then
    echo 'Usage: bash tests/build_webp_lossless_encoder.sh build-dir' >&2
    exit 2
fi
build_dir=$(realpath "$1")
mkdir -p "$build_dir/webp-test-sdk"
sdk="$build_dir/webp-test-sdk"
runtime_version=$(dpkg-query -W -f='${Version}' libwebp7:amd64)
echo "Installed libwebp7:amd64: $runtime_version"
headers=()
dev_version=$(dpkg-query -W -f='${Version}' libwebp-dev:amd64 2>/dev/null || true)
if [[ "$dev_version" == "$runtime_version" && -f /usr/include/webp/encode.h ]]; then
    echo "Using matching installed libwebp-dev:amd64 $dev_version"
else
    # APT verifies downloaded packages against the configured trusted indexes.
    # Do not silently mix header/runtime versions or skip the mandatory gate.
    mkdir -p "$sdk/download" "$sdk/extracted"
    (
        cd "$sdk/download"
        apt-get download "libwebp-dev:amd64=$runtime_version"
    )
    shopt -s nullglob
    packages=("$sdk/download/"libwebp-dev_*.deb)
    [[ ${#packages[@]} == 1 ]]
    [[ "$(dpkg-deb -f "${packages[0]}" Package)" == libwebp-dev ]]
    [[ "$(dpkg-deb -f "${packages[0]}" Version)" == "$runtime_version" ]]
    [[ "$(dpkg-deb -f "${packages[0]}" Architecture)" == amd64 ]]
    sha256sum "${packages[0]}"
    dpkg-deb -x "${packages[0]}" "$sdk/extracted"
    test -f "$sdk/extracted/usr/include/webp/encode.h"
    headers=(-I"$sdk/extracted/usr/include")
    echo "Using workspace-local libwebp-dev:amd64 $runtime_version"
fi
# Link the installed SONAME, not the unversioned development symlink.
c++ -std=c++17 -O2 "${headers[@]}" tests/webp_lossless_encoder.cpp \
    -Wl,-l:libwebp.so.7 -o "$build_dir/webp_lossless_encoder"
ldd "$build_dir/webp_lossless_encoder" | tee "$sdk/encoder-ldd.txt"
grep -F 'libwebp.so.7 =>' "$sdk/encoder-ldd.txt"
echo "Test-only encoder build PASS"
