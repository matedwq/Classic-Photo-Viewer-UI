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

## Qualification of the 0.7.7 ARM64 release

The [ARM64 production sources](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/0ba11cc51d332a03f59b8a2d52a871606ae79b0a21098bfc29d05e7880d70391/arm64) derive from the [tested C++ revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/16faf1729aa49aa367d8d97426847dba28aaeb329e4b06df856b2851f2f65e62). The root x64 project and tag remain at `bd74e52`. Separate ARM64 source archives omit the other platform's front end. [Windows source build](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51393086811) · [Mac source build](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51394759011).

| Release suite | Passed / registered | Environment |
| --- | ---: | --- |
| [Windows ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51392526493/job/158790596507) | 167 / 167 | Windows 11 ARM64 |
| [Windows x64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51392526493/job/158790596105) | 167 / 167 | Regression on the development tree |
| [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51396389615) | 162 / 162 | Apple M1 virtual machine, isolated Mac source build and development suite |
| [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51396310116) | 162 / 162 | Apple M1 virtual machine, exact release archive and development suite |
| [Linux ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51392181060/job/158789399717) | 161 / 161 | Portable suite |
| [Linux x64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51392181060/job/158789399386) | 161 / 161 | Portable suite |

There were 980 successful test executions across the six configurations. Several suites exercise the same application logic. The additional [Windows integration job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51392181011) checked the executable machine types, setup, thumbnail COM server, updater, benchmark UI and report export. The Mac tests checked the AppKit event loop, four orientations, visible detail, rotated TIFF pixels, a 6016 × 3384 viewport, CPV-2, thumbnail output and the signed Quick Look provider.

A direct invocation of the sandboxed extension initially failed to read a source file outside its bundle. The check now supplies the same SVG within a test copy signed with the release entitlements. The provider returned a Quick Look reply. This exercises the callback independently of Finder's provider selection and file access grant. The unmodified archive was checked separately by SHA-256, strict code signature verification and viewer launch. It is ad hoc signed, without Developer ID or notarization. The Mac release archive SHA-256 is `3751ee66306f05a7c180cf22fa376be7021226f4e7a7cea36be727d75a5f2c91`.

### CPV-2 Standard

Each pair used Auto (Viewer) threads on the same runner, automatic SIMD first, then scalar. Each run verified the pinned results for all 28 workloads. Values below are rounded to the nearest point. Higher scores mean higher throughput.

| Machine | Scalar overall | Auto overall | Change | Scalar thumbnails | Auto thumbnails |
| --- | ---: | ---: | ---: | ---: | ---: |
| [Cobalt 100, Windows 11](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51392181011/job/158789400396) | 7,619 | 10,934 | +43.5% | 8,560 | 10,033 |
| [M1 VM, macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51396389615/job/158814925157) | 12,545 | 15,457 | +23.2% | 13,392 | 14,671 |
| [M1 VM, macOS 26, first pair](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51397938092/job/158809376862) | 10,912 | 10,329 | −5.3% | 11,053 | 12,865 |
| [M1 VM, macOS 26, second pair](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51396310116/job/158814884322) | 9,258 | 12,060 | +30.3% | 10,648 | 11,609 |

The two macOS 26 runners varied substantially. The first pair took 7.82 s and 3.94 s for the excluded preparation step. JPEG 12 MP took 144.42 ms in Auto and 85.52 ms in Scalar on that runner. The second runner recorded 71.68 ms and 111.37 ms respectively. Individual formats can regress even when a category improves. These virtual machine results cannot establish a guaranteed speedup or an energy budget on physical devices.

Physical display HDR and P3 output, energy use, Finder registration on a clean machine and model-specific timings on Snapdragon, NVIDIA and newer Apple silicon remain unverified.
