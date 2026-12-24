#!/bin/bash
# Package the qualified app unchanged. Use a fresh build directory on macOS.
set -euo pipefail
app="$1"
version="$2"
out="$3"
test -d "$app/Contents"
test ! -e "$out"
test "$(plutil -extract CFBundleShortVersionString raw "$app/Contents/Info.plist")" = "$version"
test "$(plutil -extract CFBundleIdentifier raw "$app/Contents/Info.plist")" = io.github.matedwq.cpv
for exe in MacOS/ClassicPhotoViewer PlugIns/ClassicPhotoThumbnail.appex/Contents/MacOS/ClassicPhotoThumbnail; do
    test "$(lipo -archs "$app/Contents/$exe")" = arm64
done
codesign --verify --deep --strict "$app"
work="$(mktemp -d)"
mkdir "$work/root"
ditto "$app" "$work/root/ClassicPhotoViewer.app"
pkgbuild --analyze --root "$work/root" "$work/components.plist"
# Ensure upgrades replace the complete app and its own Quick Look extension
# in /Applications, even when an old copy is present in Downloads.
test "$(plutil -extract 0.RootRelativeBundlePath raw "$work/components.plist")" = ClassicPhotoViewer.app
plutil -replace 0.BundleIsRelocatable -bool NO "$work/components.plist"
plutil -replace 0.BundleOverwriteAction -string upgrade "$work/components.plist"
pkgbuild --root "$work/root" --component-plist "$work/components.plist" \
    --install-location /Applications --ownership recommended \
    --identifier io.github.matedwq.cpv.installer --version "$version" "$out"
pkgutil --expand-full "$out" "$work/expanded"
installed="$work/expanded/Payload/ClassicPhotoViewer.app"
test -d "$installed"
test ! -e "$work/expanded/Scripts"
grep -q 'install-location="/Applications"' "$work/expanded/PackageInfo"
diff -qr "$app" "$installed"
codesign --verify --deep --strict "$installed"
shasum -a 256 "$out"
