# Classic Photo Viewer 0.7.7 on three native targets

Keep the product version at **0.7.7** throughout both phases. This plan supersedes any proposed renumbering of the ports. The Windows AMD64 baseline is tag [0.7.7](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/bd74e52c1aa0d4562ffd8a5a9aa43052b7863264683c3f904056ced4b66a6ee3). Preserve its existing downloads and checksums. Target suffixes distinguish the packages. Track candidate builds by source commit and CI run.

## Source layout

Use three separate build profiles. Keep project C++23 decoders, thumbnail generation, animation, metadata and CPV-2 in one shared source base. Select exactly one CPU implementation and one OS front end at configure time. Ship self-contained target sources and executables without the other platform's implementation. Keep reference readers in test environments only.

| Target | CPU | Front end | Integration |
|---|---|---|---|
| windows-x64 | AMD64 | Win32 | Explorer, installer and updater |
| windows-arm64 | AArch64 | Win32 | Native ARM64 Explorer provider, installer and updater |
| macos-arm64 | Apple silicon | AppKit through C++ runtime bindings | Finder, Quick Look, Retina and wide color |

## Phase 1 · Windows ARM64

- Build native ARM64 PE files. Verify the machine type of the viewer, provider, setup, diagnostic and uninstaller. Separate update assets by target and reject mixed payloads.
- Support Windows ARM64 systems from Snapdragon 8cx and Microsoft SQ through Snapdragon X and X2 and NVIDIA RTX Spark. Use the ARM64 baseline and detect optional features at runtime. Keep a reference path and avoid assumptions based on marketing names. Tune CPU and memory use on small and heterogeneous systems.
- Optimize pixel conversion, JPEG, PNG, TIFF, JPEG XR and thumbnail paths. Preserve exact integer results, boundaries, alpha, frame order and timings. Keep test input preparation out of ordinary photo opening.
- Require native ARM64 runs, AMD64 regression, real Explorer and installation checks, CPV-2 verification and per-device timings. Report the actual processor under test. A hosted runner does not qualify other hardware.

## Phase 2 · macOS on M-series

- Build a separate native arm64 app with the same codecs and SIMD core. Use system interfaces only for operating-system services and presentation. Keep image decoding and scaling in project C++.
- Target Retina, trackpad, navigation, animation, inspection, checksums, CPV-2, Finder and Quick Look. Measure performance and energy use on base and larger M-series processors. Validate P3 and HDR on supported displays.
- Verify native launch, pixels, local files, signing and distribution. Mark unsigned development builds and untested hardware explicitly.

## Acceptance

Run the existing 0.7.7 tests and compare actual outcomes, including the documented partial results and rejections. Measure cold and warm time to first paint, full decode, thumbnail sizes 96 through 1024, median and p95, bytes read and peak memory. Compare scalar and optimized paths on the same hardware. Preserve AMD64 downloads and the original tag. Keep the next feature and format work queued until both platform phases are qualified.

## Building the candidates

The ports branch includes development fixtures and tools. To generate the three standalone trees, run `python3 tools/port_sources.py stage` from a clean checkout. The exporter only prepares sources. Building a generated tree and running the program require no Python. The export contains a per-target BUILD.md, CMake files, product sources, license and notices. The source archive job records checksums for the three archives. The original stable AMD64 downloads remain pinned to the original release tree.

### Windows

Use the Visual Studio v143 C++ tools, including native ARM64 support for the ARM build, and a Windows SDK. Run the build on the matching host. Icon, control and installer resource generation executes target programs during the build. MSVC 19.52 in the initial 2026 image encountered an internal compiler error in resize_thumbnail. The v143 selection keeps release optimization enabled.

```
cmake -S . -B build -A ARM64 -T v143
cmake --build build --config Release --parallel 2 --target ClassicPhotoViewerSetup ClassicPhotoDiagnostic
```

On AMD64 use `-A x64`. ARM64 setup is named `ClassicPhotoViewerSetup-arm64.exe`. The installed executable names stay compatible with the existing file associations. Use one architecture per installation. The updater selects the architecture-specific release asset and validates the downloaded PE machine type. A CI artifact alone does not make an update available to the existing installation.

### macOS

The target is macOS 15 or later on Apple silicon. Use Xcode with C++23, CMake and an arm64 target. The app calls AppKit through typed C++ runtime bindings. The thumbnail extension uses the Quick Look request and drawing callback ABI. Core Graphics presents the resulting buffers. All container parsing, decoding, animation and thumbnail generation run in project code. The build tool generates the icon locally.

```
cmake -S . -B build -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4 --target ClassicPhotoViewer
```

Open a local file from Finder, drop it onto the window or press Command-O. Use Left and Right for adjacent files with wraparound. Page Up and Page Down change document pages. Space toggles animation. Pinch to zoom, drag to pan and double-click to switch between fit and actual size. Command-I opens properties, the context menu also provides checksums, and Command-B opens CPV-2.

The CI bundle is ad hoc signed. A Developer ID certificate, notarization and validation of Finder registration on a clean Mac are still required for general distribution. macOS chooses the active thumbnail provider for each content type. System handlers may retain priority. The Mac front end is a separate implementation. Windows installation, registry and updating code stays on Windows.

### Validation scope

The portable suite includes per-pixel comparisons against the original CPV-2 fingerprints, checks the presentation order of every generated animation and tests streaming thumbnail input at edges 96, 256, 512 and 1024. Only the 256-pixel benchmark has pinned thumbnail fingerprints. Separate synthetic cases verify extremely wide rows and EXIF transforms against scalar output.

For device measurements record CPU, memory, OS, compiler, thermal and power mode. Run Standard with Auto threads in both Scalar and Auto SIMD modes on the same device. Repeat in reversed order for final device qualification. Record the photo, thumbnail, animation and overall scores with median and p95 wall times. The benchmark measures decoding throughput. File system access, shell caches and time to first paint need separate end-to-end measurements.

## Evidence from the port branch

The product source snapshot for the candidates is [0f32a70](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/0f32a70b0660). Later CI-only changes separate console and GUI report directories. The [three source packages](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51375631111) include their SHA-256 checksums. Unpacked packages contain one target profile and one CPU implementation each.

The [portable Release suite](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51375788229) passed 161 of 161 tests on x86-64 Linux and 161 of 161 on AArch64 Linux. The Linux ARM64 [CPV-2 run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51375630003/artifacts/17681395828) used four logical CPUs with Auto threads, five measured samples per task and a separate scalar run. The CPU model was unavailable. These are single-host measurements.

| CPV-2 Standard | Scalar | Auto with NEON |
|---|---:|---:|
| Photo | 11,751 | 15,510 |
| Thumbnail | 13,398 | 16,270 |
| Animation | 9,239 | 13,208 |
| Overall | 11,623 | 15,336 |

The 12 MP JPEG median was 84.18 ms in Scalar and 62.42 ms in Auto. The 12 MP PNG to 256 px thumbnail took 167.35 ms and 69.04 ms respectively. The GIF thumbnail was effectively unchanged at 3.23 ms and 3.22 ms. A single overall score cannot predict every format or device.

### Windows ARM64 measurements

The [Windows ARM64 package and reports](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51381182267/artifacts/17684946324) were checked on a four-logical-processor Microsoft Cobalt 100. All five PE headers reported machine 0xAA64. Both CPV-2 console runs completed and validated the expected pixels. The [Windows jobs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51381182267) passed all 17 selected tests on each architecture, including installer, updater and thumbnail COM tests. The interactive probe passed report exports, comparison, cancellation, benchmark launch from the menu and F9, invalid JSON and window close during Extended. The ARM64 setup SHA-256 is `b035b68cb241059a57c84715930e45824954449df089e137b734a2e8a1d916a7`.

| Windows 11 ARM64 | Scalar | Auto with NEON |
|---|---:|---:|
| Photo | 7,766 | 11,273 |
| Thumbnail | 8,579 | 10,043 |
| Animation | 5,835 | 8,665 |
| Overall | 7,622 | 10,854 |
| JPEG 12 MP median | 166.03 ms | 76.17 ms |
| JPEG 24 MP progressive median | 323.08 ms | 177.44 ms |
| PNG 12 MP median | 188.31 ms | 78.07 ms |
| PNG thumbnail 256 px median | 218.92 ms | 107.26 ms |
| GIF thumbnail 256 px median | 5.78 ms | 5.71 ms |

These data compare explicit SIMD dispatch with the scalar setting on the same ARM64 machine. They cannot establish the speed advantage over x64 emulation on Snapdragon or over another device. Individual GIF results were flat or slightly slower.

### macOS build checks

The [Xcode cross-build](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51375630014/artifacts/17682083392) produced a single-architecture arm64 app and Quick Look executable. Both Mach-O headers reported CPU type 0x0100000c. Both property lists passed validation, the main bundle declares 208 filename extensions, and the deployment target is macOS 15. The local signature passed deep strict verification. The app uses only macOS frameworks and system runtime libraries. The SHA-256 of the inner ClassicPhotoViewer-0.7.7-macos-arm64.zip is `3165f6bae92db56a1aead3c11b28909ac126049855f4523ba370438b3045710e`.

### Candidate status

The [final Windows verification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51381182267) and [repeat portable regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51381182754) passed. The original main branch and 0.7.7 release are unchanged. GitHub Actions downloads are temporary development artifacts and require a signed-in GitHub session.

The final package has yet to run on M-series hardware. GitHub cancelled the [macOS 26 native job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51375630014) and both [macOS 15 package verification attempts](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51383107174) after queue timeouts caused by unavailable hosted ARM64 capacity. This leaves native AppKit launch, CPV-2 scores on Apple silicon, Finder extension selection, display color and HDR, power measurements and physical-device timing open. The Mac app currently offers local file viewing, navigation, basic inspection and benchmark controls. Hardware qualification and full parity with Windows remain open. No stable port release has been published.
