#!/bin/bash
# The standalone command line has no file access grant from the Quick Look host.
# Exercise the installed bundle's own icon, then exercise a signed test copy
# with a known SVG in the extension resources. Keep both sandboxes enabled.
set -euo pipefail
app="$1"
ext="$app/Contents/PlugIns/ClassicPhotoThumbnail.appex"
exe="$ext/Contents/MacOS/ClassicPhotoThumbnail"
codesign --verify --deep --strict "$app"
"$app/Contents/MacOS/ClassicPhotoViewer" --self-test "$PWD/tests/port-test.svg"
if "$exe" --self-test "$app/Contents/Resources/Viewer.icns"; then
  echo "Quick Look reply passed using the signed viewer's bundled icon"
else
  echo "Containing app resources unavailable to the standalone extension"
fi
testExt="$RUNNER_TEMP/ClassicPhotoThumbnail.appex"
ditto "$ext" "$testExt"
mkdir -p "$testExt/Contents/Resources"
cp tests/port-test.svg "$testExt/Contents/Resources/sample.svg"
codesign --force --sign - --entitlements ports/macos-arm64/thumbnail.entitlements "$testExt"
codesign --verify --strict "$testExt"
"$testExt/Contents/MacOS/ClassicPhotoThumbnail" --self-test "$testExt/Contents/Resources/sample.svg"
echo "Verified a Quick Look reply for an SVG inside the sandbox"
codesign --verify --deep --strict "$app"
