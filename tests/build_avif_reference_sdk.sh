#!/usr/bin/env bash
# Reference tools only: resolve exact Ubuntu repository packages, download and
# extract in the per-run build tree. No sudo, apt install, or runner mutation.
set -euo pipefail
export LC_ALL=C
[[ $# == 1 ]]
build=$(realpath "$1")
sdk="$build/avif-reference-sdk"
mkdir -p "$sdk/download" "$sdk/extracted"
arch=$(dpkg --print-architecture)
[[ "$arch" == amd64 ]]
version=$(apt-cache policy ffmpeg:amd64 | awk '/Candidate:/{print $2;exit}')
[[ -n "$version" && "$version" != "(none)" ]]
printf '%s\n' "ffmpeg:amd64=$version" > "$sdk/reference-version.txt"
# The simulated transaction includes missing dependencies and required upgrades.
# Reject system-core upgrades: this is not a chroot or a system upgrade.
apt-get -s --no-install-recommends --no-remove install "ffmpeg:amd64=$version" | tee "$sdk/apt-plan.txt"
python3 - "$sdk" "$version" <<'PY'
import pathlib,re,sys
root=pathlib.Path(sys.argv[1])
packages={"ffmpeg:amd64":sys.argv[2]}
for line in (root/"apt-plan.txt").read_text().splitlines():
    if line.startswith(("Remv ","Purg ")):
        raise SystemExit("reference package resolution requires removal")
    if not line.startswith("Inst "):
        continue
    match=re.match(r"Inst (\S+)(?: \[[^\]]+\])? \((\S+)",line)
    if not match:
        raise SystemExit("unrecognized apt simulation line: "+line)
    name,version=match.groups()
    bare=name.split(":")[0]
    if bare in {"libc6","libc-bin","libgcc-s1","libstdc++6","libc6-dev","dpkg","apt"}:
        raise SystemExit("reference SDK would require system-core change: "+name)
    if bare=="ffmpeg":
        name="ffmpeg:amd64"
    if name in packages and packages[name]!=version:
        raise SystemExit("conflicting package versions: "+name)
    packages[name]=version
(root/"packages.txt").write_text("".join(f"{name}={version}\n" for name,version in sorted(packages.items())))
PY
(
  cd "$sdk/download"
  mapfile -t packages < "$sdk/packages.txt"
  apt-get download "${packages[@]}"
  sha256sum ./*.deb > "$sdk/package-sha256.txt"
  for package in ./*.deb; do
    package_arch=$(dpkg-deb -f "$package" Architecture)
    [[ "$package_arch" == amd64 || "$package_arch" == all ]]
    dpkg-deb -f "$package" Package Version Architecture
    dpkg-deb -x "$package" "$sdk/extracted"
  done
) | tee "$sdk/package-metadata.txt"
bin="$sdk/extracted/usr/bin"
lib="$sdk/extracted/usr/lib/x86_64-linux-gnu:$sdk/extracted/lib/x86_64-linux-gnu"
test -x "$bin/ffmpeg"
test -x "$bin/ffprobe"
export PATH="$bin:$PATH"
export LD_LIBRARY_PATH="$lib"
{
  ffmpeg -version
  ffprobe -version
  ldd "$bin/ffmpeg"
  ldd "$bin/ffprobe"
} | tee "$sdk/toolchain.txt"
! grep -F 'not found' "$sdk/toolchain.txt"
ffmpeg -hide_banner -encoders > "$sdk/encoders.txt"
ffmpeg -hide_banner -decoders > "$sdk/decoders.txt"
ffmpeg -hide_banner -muxers > "$sdk/muxers.txt"
grep -E '[[:space:]]libaom-av1[[:space:]]' "$sdk/encoders.txt"
grep -E '[[:space:]]libaom-av1[[:space:]]' "$sdk/decoders.txt"
grep -E '[[:space:]]libdav1d[[:space:]]' "$sdk/decoders.txt"
grep -E '[[:space:]]avif[[:space:]]' "$sdk/muxers.txt"
python3 tests/verify_avif_real.py "$build/avif_container_probe" "$build/avif-real"
