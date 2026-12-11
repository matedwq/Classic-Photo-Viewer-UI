#!/usr/bin/env bash
# Ubuntu 24.04 reference SDK and codecs, local to test workspace only.
set -euo pipefail
[[ $# == 1 ]]
build=$(realpath "$1")
sdk="$build/heif-test-sdk"
mkdir -p "$sdk/download" "$sdk/extracted"
version=$(apt-cache policy libheif1:amd64 | awk '/Candidate:/{print $2;exit}')
[[ -n "$version" && "$version" != "(none)" ]]
(
  cd "$sdk/download"
  apt-get download "libheif1:amd64=$version" "libheif-dev:amd64=$version" \
    "libheif-plugin-x265:amd64=$version" "libheif-plugin-libde265:amd64=$version" \
    libx265-199:amd64 libde265-0:amd64 libsharpyuv0:amd64 libnuma1:amd64
  sha256sum ./*.deb > "$sdk/package-sha256.txt"
  for p in ./*.deb; do
    [[ "$(dpkg-deb -f "$p" Architecture)" == amd64 ]]
    case "$(dpkg-deb -f "$p" Package)" in
      libheif*) [[ "$(dpkg-deb -f "$p" Version)" == "$version" ]];;
    esac
    dpkg-deb -x "$p" "$sdk/extracted"
  done
)
lib="$sdk/extracted/usr/lib/x86_64-linux-gnu"
include="$sdk/extracted/usr/include"
test -f "$lib/libheif.so.1"
plugin=$(find "$lib" -type f -name '*x265*.so' -printf '%h\n' | head -n1)
[[ -n "$plugin" ]]
export LD_LIBRARY_PATH="$lib"
export LIBHEIF_PLUGIN_PATH="$plugin"
c++ -std=c++17 -O2 -I"$include" -I"$include/x86_64-linux-gnu" \
  tests/heif_container_oracle.cpp -L"$lib" -Wl,-l:libheif.so.1 \
  -Wl,-rpath-link,"$lib" -o "$build/heif_container_oracle"
{
  echo "reference libheif $version"
  echo "plugins $plugin"
  ldd "$build/heif_container_oracle"
  for p in "$plugin"/*.so; do ldd "$p"; done
} | tee "$sdk/oracle-ldd.txt"
! grep -F 'not found' "$sdk/oracle-ldd.txt"
grep -F "libheif.so.1 => $lib/libheif.so.1" "$sdk/oracle-ldd.txt"
python3 tests/verify_heif_real.py "$build/heif_container_oracle" "$build/heif_real_probe" "$build/heif-real"
python3 tests/verify_heif_real.py "$build/heif_container_oracle" "$build/heif_real_probe" "$build/heif-real-extended" extended
python3 tests/verify_heif_real_negative.py "$build/heif_real_probe" "$build/heif-real" "$build/heif-real-extended" "$build/heif-real-negative"

python3 tests/generate_heif_deblock_corpus.py "$build/heif_container_oracle" "$build/heif_real_probe" "$build/heif-deblock-active"
