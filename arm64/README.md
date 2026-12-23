# Classic Photo Viewer UI 0.7.7 for ARM64

[Download version 0.7.7](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.7.7)

| Platform | Download | Integration |
| --- | --- | --- |
| Windows 11 ARM64 | `ClassicPhotoViewerSetup-arm64.exe` | Viewer, optional Explorer thumbnails and small uninstaller |
| Windows 11 ARM64, portable | `ClassicPhotoViewer-0.7.7-windows-arm64.exe` | Viewer only |
| macOS 15 or later on an Apple M-series Mac | `ClassicPhotoViewer-0.7.7-macos-arm64.zip` | Viewer and bundled Quick Look extension |

Use `SHA256SUMS-arm64.txt` for these downloads. The original 0.7.7 tag, source archive, Windows x64 files and their checksum list remain unchanged. The ARM64 sources are in `main/arm64` and the two platform source archives attached to the same release.

## Design and controls

The two ARM64 applications share project C++23 decoders, metadata, animation, native thumbnails and the in-memory CPV-2 benchmark. CPU-specific routines are in `src/arch/arm64`. Interactive scheduling takes core classes and memory size into account. ARM64 builds use NEON and keep a scalar benchmark mode for pixel comparisons. Neither binary requires external image codecs.

Use Left and Right for adjacent files with wraparound. Page Up and Page Down navigate document pages. F9 opens Benchmark. On macOS you can also use Command-B, Command-O to open a file, Command-1 for actual size and Command-0 to fit. Pinch to zoom around the pointer and drag to pan. Space toggles animation playback. The context menu offers properties, checksums and diagnostics.

The macOS front end uses AppKit through typed C++ runtime calls. It refines visible document regions and large TIFF scans at the display's backing resolution after zoom or rotation. The initial image stays visible while the serial worker draws the detail. The main file loader currently accepts individual inputs up to 256 MiB. The OS decides which thumbnail provider handles a type. Finder may continue to use the built-in provider.

**Mac distribution** — The bundle uses an ad hoc signature. It has no Developer ID signature or Apple notarization. Gatekeeper may block the downloaded app, and system-wide Quick Look activation depends on macOS policy. For an independently built copy, follow the commands below. The release notes describe the hardware actually tested.

## Building from source

Run the commands from this directory, or from the root of the extracted source package for the chosen platform. Use CMake 3.24 or later and a fresh build directory. The repository root remains the original Windows x64 project.

### Windows on ARM64

Use Windows 11 ARM64, the Visual Studio v143 C++ ARM64 tools and Windows SDK. The icon, controls and payload generators run during the build.

```powershell
cmake -S . -B build -T v143 -A ARM64
cmake --build build --config Release --parallel 2 --target ClassicPhotoViewerSetup ClassicPhotoDiagnostic
```

The binaries are in `build/Release`. The installer and updater select the ARM64-specific setup asset. The viewer and thumbnail provider retain their standard installed filenames.

### Apple silicon

Use Xcode with C++23 support and the macOS SDK. Build a single-architecture release and sign the nested extension before the outer bundle.

```sh
cmake -S . -B build -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4 --target ClassicPhotoViewer
app=build/ClassicPhotoViewer.app
ext="$app/Contents/PlugIns/ClassicPhotoThumbnail.appex"
codesign --force --sign - --entitlements ports/macos-arm64/thumbnail.entitlements "$ext"
codesign --force --sign - "$app"
codesign --verify --deep --strict "$app"
```

The [development tree](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/ports/0.7.7) contains the full test suite, pixel references, build workflows and export tool. Release source packages omit test fixtures. The Windows and macOS platform directories contain only the files required by their respective targets.
