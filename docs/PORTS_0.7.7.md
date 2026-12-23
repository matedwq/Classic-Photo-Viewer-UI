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
