# Stage 18 · Classic Photo Viewer UI 0.8.0

The same release number covers Windows x64 (AMD64), Windows ARM64 and macOS Apple silicon (arm64). 0.7.8 and 0.7.9 were development checkpoints. The prior 0.7.7 downloads and tag are preserved.

## 0.7.8 · Shared source and validation

There is one C++23 decoder tree in `src`. Processor kernels live in `src/arch/amd64` or `src/arch/arm64` and OS targets in `ports`. Select the native toolchain at configure time. The per-platform source archives omit the other architectures. Native Win32 and AppKit front ends use the same region math, interpolation footprint, full-resolution crop and cancellation protocol. Explorer and Quick Look use the same read-only thumbnail stream. No third-party runtime decoders were added.

This is a source consolidation. Windows retains Setup, Explorer integration and the native update client. The Apple bundle has a Quick Look extension and an ad hoc signature. It lacks Developer ID signing and notarization. Gatekeeper and extension activation depend on the individual Mac. The Finder host, physical HDR displays and every CPU model are outside the automated coverage.

## 0.7.9 · CPU and navigation work

* The quantized JPEG transform checks every coefficient outside the top-left 4×4 frequencies in the AVX2, AVX-512 and NEON implementations. The shorter transform is used only when all omitted terms are zero. The two passes preserve accumulation order and the existing rounding behavior.
* Horizontal integration of 24-bit and 32-bit thumbnail pixels uses SSE2 on AMD64 and NEON on ARM64. Exact integer weights, alpha and edge coverage stay in the scalar contract. The 24-bit loads stay in the valid row and the ARM64 path handles eight extra samples before falling back to scalar tails.
* Existing SSSE3, SSE4.1, BMI2, AVX2 and AVX-512 dispatch stays capability-gated. Floating point contraction remains disabled for exact transforms. The ARM64 scheduler uses physical cores, available performance classes and memory size. The benchmark still runs only on request.
* macOS navigation retains the nearest two candidates during one folder scan. A cancellable read hint requests up to 4 MiB from one subsequent local file. The application keeps the current image visible while the serial worker refines the viewport. Manual wraparound and document page keys are unchanged.

## 0.8.0 · Large rasters

Plain 24/32-bit BI_RGB BMP, 8-bit binary PGM/PPM with maximum value 255 and eligible contiguous TIFF strips can use bounded random reads. Normal extensions are used to select the viewer's file-backed path. Headers, strides, ranges and directory consistency are validated before rendering. An input is limited to 65,536 on either axis and 2³⁰ pixels. The existing whole-file, compressed format and thumbnail budgets still apply to other paths.

* Eligible BMP/PNM images above 16 Mi pixels through 64 Mi pixels stream straight into the final full-resolution display buffer. The first prototype downscaled these unnecessarily. A 48 MP measurement exposed the slowdown, so the release keeps every pixel resident for this size class and eliminates the input-sized copy.
* Larger BMP/PNM images open with an exact area-filtered overview up to 4,096 pixels on the long edge. A request at native scale fetches the original pixels. Large TIFF pages retain their existing pyramid selection and 2,048-pixel overview policy. The new TIFF fast path requires uncompressed, contiguous, orientation-1, 8-bit unsigned grayscale or RGB strips without a predictor or nodata correction. Other TIFF layouts keep the ordinary tiled/strip decoder and its limits.
* Read batches of plain pixel data are bounded by 512 KiB. This is separate from output storage, metadata and thumbnail accumulators. An exact thumbnail still reads all source pixels if there is no useful reduced level. Storage throughput and shell deadlines can limit very large inputs. There is no blanket removal of file limits or claim that all gigapixel files open.
* Generated 100, 200, 500 and 1,000 MP BMP layouts cover whole-source thumbnail reads and direct 127×61 native crops. Each requested crop reads 23,241 pixel bytes after the header. A generated 100 MP grayscale BigTIFF exercises the overview and thumbnail paths, including rejection of a mismatched strip size. Independent small-image tests cover exact fractional areas, odd widths, missing final padding, top-down and bottom-up layouts, cancellation, bounds and sparse JPEG coefficients.

## Reproduction

The [development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage18/0.8.0) contains the full tests and workflows. Use the Release configuration, CTest, `large_raster_tests`, `benchmark_tests` and `tools/stage18_io.cpp`. The CPV-2 scene generator, format fingerprints and calibration are unchanged. The application and the test data generator are project C++. External tools used for independent reference comparisons stay outside the application and all release binaries.

## Regression evidence

Counts refer to independent suites. Some files appear in multiple suites. The public compatibility outcome includes recovery modes and expected rejections.

| Suite | Result |
| --- | --- |
| [Native Windows and portable regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51413306490) | Windows x64 (AMD64) 168/168 and Windows ARM64 168/168. Linux AMD64 and Linux ARM64 162/162 each. Both Windows jobs also checked the benchmark window and the machine type of the four executables and one DLL per target. The two Apple jobs in this initial run expired in the queue. |
| [Standalone Windows source builds and file checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51413306454) | Both architectures built from the stripped source ZIPs. Exact crops and manual file cycling passed. |
| [Apple silicon cross-build](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51415449585) | The standalone arm64 project built on an Intel Mac. Architecture and ad hoc signature checks passed for the application and Quick Look. |
| [Apple silicon validation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51418533445) | macOS 15 on an Apple M1 virtual machine passed 163/163 tests. AppKit and the sandboxed Quick Look reply passed, including a 100 MP image checked in AppKit at native scale across four rotations. The native app and extension passed the arm64 and ad hoc signature checks. The separate macOS 26 runner expired in the queue. |
| Public compatibility | 2,736 distinct samples, 35,712,662,275 bytes. All 2,736 expected results matched. Display and thumbnail each succeeded on 2,711 inputs, including 20 partial images, 3 base layers and 2 posters. The 25 known failure cases comprise 9 JXL, 6 HEIC, 5 BMP, 3 GIF, 1 APNG and 1 AVIF. |
| Additional internet samples | All 1,002 outcomes matched, including 977 readable at five sizes. |
| Professional survey | 1,071 inputs. Display succeeded for 1,038 and thumbnail for 1,039. |
| Specialist inputs | 1,962 matched, including 1,717 full, 1 preview and 244 rejections. 57 pinned cases matched, including 51 successes. All 8,985 thumbnail hashes across 1,797 rows including repeats matched 0.7.7. |
| Animation and vector | 1,689 matched. Native WebP playback passed 300 files and 17,403 frames. The separate YTLR set passed 13 entries with 337 frames. Independent frame comparisons matched 17,740 frames, including 7 animated YTLR WebPs. |
| TIFF | 3,412 exact matches, 237 malformed rejections, unchanged source hashes. |
| Additional checks | 102 SRF and X3F samples, 63 JPEG XT SDR bases and thumbnails, AVIF sequences, JPEG XR, camera probes, APNG and GIF checks. The large-raster test driver also ran with address and undefined-behavior sanitizers on Linux. |

The Linux corpus replays ran during development. The final Windows stream size check and choice of resident or file-backed view were exercised separately on the native builds. These changes do not alter the general in-memory thumbnail budgets. A Darwin-only type deduction error in the test input generator was corrected using an explicit size conversion after the Windows runs. All platform builds use the same production sources.

## What changed in the measurements

CPV-2 Overall moved **+1.3% on Windows x64 (AMD64)**, **+0.8% on Windows ARM64** and **−1.5% on macOS Apple silicon (arm64)** versus 0.7.7. Thumbnail scores rose 2.7%, 2.5% and 7.8% respectively. Windows x64 animation scored 2.5% lower. On macOS the photo score fell 3.0%, including higher median JPEG times. The two 0.7.7 Overall scores on the virtual M1 ranged from 10,886 to 12,244. Small changes need confirmation on dedicated hardware.

Native regression passed on Windows x64 (168/168), Windows ARM64 (168/168) and macOS arm64 (163/163). Linux AMD64 and ARM64 each passed 162/162. The comparison with 0.7.7 matched 8,985 thumbnail hashes. Independent comparisons matched 17,740 WebP frames.

For a generated 48 MP BMP, median time to prepare the full image fell from 147.32 to 117.33 ms on Windows x64, 178.72 to 143.56 ms on Windows ARM64 and 106.18 to 71.51 ms on macOS. A 256 px thumbnail of a 12 MP BMP took 9.3%, 11.8% and 13.6% less time respectively. These 11-trial measurements exclude application startup and the shell. Some operations took longer, including the sub-millisecond 48 MP crop on both Windows machines.

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 0.7.7 ports tree at [c4866b9](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/c4866b9c386bbac27b5666078dd172dd3c326a88bfcf66342f5ebcace6320673). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 0.7.7, 0.8.0, 0.8.0, 0.7.7. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 0.8.0 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows ARM64 | 11418.33 → 11489.37 (+0.6%) | 10161.80 → 10412.21 (+2.5%) | 8648.64 → 8719.46 (+0.8%) | 10976.75 → 11067.23 (+0.8%) |
| Windows x64 (AMD64) | 8377.88 → 8507.89 (+1.6%) | 8249.62 → 8474.40 (+2.7%) | 8015.78 → 7815.93 (-2.5%) | 8328.05 → 8432.70 (+1.3%) |
| macOS Apple silicon (arm64) | 11760.48 → 11402.56 (-3.0%) | 10899.58 → 11745.65 (+7.8%) | 10732.60 → 10984.43 (+2.3%) | 11565.02 → 11393.29 (-1.5%) |

## File-backed measurements

The standalone kits were also tested using the same file adapter around the native decoder on each OS. This measures the application media path and thumbnail stream, excluding window creation, OS shell scheduling and installation. It is not a stopwatch for Explorer or Finder. The native C++ test generated local 24-bit BMPs, reopened each file 11 times, read a 1024×768 crop at different positions, checked every crop pixel and requested four thumbnail sizes. Files can be in the OS cache even on first access. There is no claim of a physically cold disk. The p95 of eleven observations is the largest observed value.

| Platform | Task | First call, ms | Median, ms | p95, ms |
| --- | --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 12MP display | 39.99 → 38.48 (-3.8%) | 37.67 → 37.89 (+0.6%) | 39.99 → 39.81 (-0.4%) |
| Windows x64 (AMD64) | 12MP crop | 0.74 → 0.88 (+18.4%) | 0.86 → 0.86 (+0.1%) | 0.91 → 0.88 (-3.6%) |
| Windows x64 (AMD64) | 12MP 96px | 27.98 → 26.48 (-5.4%) | 27.99 → 26.30 (-6.0%) | 28.76 → 27.46 (-4.5%) |
| Windows x64 (AMD64) | 12MP 256px | 30.99 → 28.60 (-7.7%) | 31.30 → 28.40 (-9.3%) | 32.83 → 29.39 (-10.5%) |
| Windows x64 (AMD64) | 12MP 512px | 35.75 → 35.48 (-0.8%) | 36.83 → 35.39 (-3.9%) | 128.69 → 128.35 (-0.3%) |
| Windows x64 (AMD64) | 12MP 1024px | 42.64 → 43.62 (+2.3%) | 44.06 → 44.45 (+0.9%) | 70.85 → 53.61 (-24.3%) |
| Windows x64 (AMD64) | 48MP display | 145.45 → 114.66 (-21.2%) | 147.32 → 117.33 (-20.4%) | 339.81 → 124.46 (-63.4%) |
| Windows x64 (AMD64) | 48MP crop | 0.78 → 0.93 (+19.5%) | 0.81 → 0.93 (+15.1%) | 0.86 → 0.96 (+11.1%) |
| Windows x64 (AMD64) | 48MP 96px | unavailable → 105.22 | unavailable → 107.25 | unavailable → 126.16 |
| Windows x64 (AMD64) | 48MP 256px | unavailable → 115.59 | unavailable → 117.02 | unavailable → 141.32 |
| Windows x64 (AMD64) | 48MP 512px | unavailable → 254.89 | unavailable → 135.50 | unavailable → 254.89 |
| Windows x64 (AMD64) | 48MP 1024px | unavailable → 511.67 | unavailable → 252.17 | unavailable → 511.67 |
| Windows ARM64 | 12MP display | 44.46 → 43.92 (-1.2%) | 43.13 → 42.62 (-1.2%) | 44.46 → 43.92 (-1.2%) |
| Windows ARM64 | 12MP crop | 0.57 → 0.59 (+2.7%) | 0.56 → 0.57 (+3.1%) | 0.64 → 0.61 (-4.3%) |
| Windows ARM64 | 12MP 96px | 30.94 → 28.85 (-6.8%) | 30.33 → 28.13 (-7.3%) | 32.32 → 28.85 (-10.7%) |
| Windows ARM64 | 12MP 256px | 38.27 → 33.53 (-12.4%) | 37.52 → 33.08 (-11.8%) | 38.34 → 33.53 (-12.5%) |
| Windows ARM64 | 12MP 512px | 42.47 → 41.91 (-1.3%) | 41.49 → 39.73 (-4.2%) | 42.47 → 41.91 (-1.3%) |
| Windows ARM64 | 12MP 1024px | 51.05 → 49.30 (-3.4%) | 50.09 → 49.05 (-2.1%) | 51.05 → 49.30 (-3.4%) |
| Windows ARM64 | 48MP display | 178.43 → 143.56 (-19.5%) | 178.72 → 143.56 (-19.7%) | 180.69 → 154.54 (-14.5%) |
| Windows ARM64 | 48MP crop | 0.79 → 0.78 (-1.0%) | 0.74 → 0.77 (+4.6%) | 0.82 → 0.81 (-1.6%) |
| Windows ARM64 | 48MP 96px | unavailable → 110.11 | unavailable → 111.18 | unavailable → 122.14 |
| Windows ARM64 | 48MP 256px | unavailable → 133.95 | unavailable → 134.25 | unavailable → 141.48 |
| Windows ARM64 | 48MP 512px | unavailable → 170.88 | unavailable → 171.29 | unavailable → 178.55 |
| Windows ARM64 | 48MP 1024px | unavailable → 225.62 | unavailable → 225.90 | unavailable → 233.52 |
| macOS Apple silicon (arm64) | 12MP display | 27.41 → 22.40 (-18.3%) | 23.94 → 22.55 (-5.8%) | 33.00 → 33.10 (+0.3%) |
| macOS Apple silicon (arm64) | 12MP crop | 0.65 → 0.56 (-14.1%) | 0.70 → 0.55 (-21.1%) | 1.24 → 0.83 (-33.2%) |
| macOS Apple silicon (arm64) | 12MP 96px | 11.80 → 12.88 (+9.2%) | 16.69 → 14.35 (-14.1%) | 21.11 → 22.54 (+6.8%) |
| macOS Apple silicon (arm64) | 12MP 256px | 16.46 → 16.69 (+1.4%) | 21.16 → 18.28 (-13.6%) | 29.88 → 31.10 (+4.1%) |
| macOS Apple silicon (arm64) | 12MP 512px | 24.29 → 20.29 (-16.5%) | 27.83 → 25.39 (-8.8%) | 35.64 → 61.49 (+72.5%) |
| macOS Apple silicon (arm64) | 12MP 1024px | 25.45 → 29.45 (+15.7%) | 33.65 → 36.11 (+7.3%) | 62.21 → 50.20 (-19.3%) |
| macOS Apple silicon (arm64) | 48MP display | 189.67 → 76.07 (-59.9%) | 106.18 → 71.51 (-32.7%) | 189.67 → 114.00 (-39.9%) |
| macOS Apple silicon (arm64) | 48MP crop | 1.16 → 0.62 (-46.8%) | 1.09 → 0.77 (-29.8%) | 1.95 → 2.61 (+33.5%) |
| macOS Apple silicon (arm64) | 48MP 96px | unavailable → 47.69 | unavailable → 53.78 | unavailable → 76.81 |
| macOS Apple silicon (arm64) | 48MP 256px | unavailable → 67.24 | unavailable → 67.24 | unavailable → 75.50 |
| macOS Apple silicon (arm64) | 48MP 512px | unavailable → 113.00 | unavailable → 82.85 | unavailable → 113.00 |
| macOS Apple silicon (arm64) | 48MP 1024px | unavailable → 149.93 | unavailable → 115.92 | unavailable → 149.93 |

The new 48 MP file-backed thumbnail path reads the full source sequentially with a bounded scratch buffer. The 0.7.7 shell stream rejected this input. The new kit also checked a 100 MP PGM overview and a full-resolution crop against the original pixel formula.

## Per-case results

### Windows ARM64

[Actions run 51413306490](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51413306490) · Cobalt 100 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 10958.5, 11049.1, 11085.4, 10995.0.
Peak working set in MiB for the entire benchmark in that order was 593.2, 593.3, 593.2, 593.2. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.7.7 | Median 0.8.0 | Time change | p95 0.7.7 | p95 0.8.0 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 75.83 | 73.30 | -3.3% | 78.71 | 74.15 |
| JPEG 24 MP progressive | 173.59 | 166.70 | -4.0% | 176.15 | 167.97 |
| JPEG 48 MP baseline | 154.98 | 154.05 | -0.6% | 156.72 | 154.57 |
| PNG 4 MP RGB | 11.51 | 11.59 | +0.8% | 11.82 | 12.22 |
| PNG 12 MP RGBA | 76.28 | 75.77 | -0.7% | 77.12 | 76.20 |
| WebP 4 MP lossless | 27.83 | 27.74 | -0.3% | 27.91 | 27.97 |
| WebP 12 MP lossy | 323.45 | 358.91 | +11.0% | 324.75 | 359.24 |
| HEIC 12 MP 8-bit | 281.08 | 279.01 | -0.7% | 290.16 | 279.84 |
| HEIC 48 MP 10-bit | 1054.77 | 1054.72 | -0.0% | 1066.03 | 1072.24 |
| AVIF 4 MP 8-bit | 267.31 | 266.10 | -0.5% | 272.94 | 266.46 |
| AVIF 12 MP 10-bit | 894.74 | 892.36 | -0.3% | 895.07 | 894.43 |
| JPEG XL 12 MP lossy | 243.11 | 237.42 | -2.3% | 244.77 | 239.53 |
| JPEG XL 24 MP lossless | 624.36 | 625.27 | +0.1% | 638.31 | 629.19 |
| BMP 12 MP | 8.93 | 8.38 | -6.1% | 9.44 | 8.53 |
| BMP 48 MP | 41.74 | 39.13 | -6.3% | 42.39 | 39.82 |
| JPEG 256 px | 23.19 | 23.08 | -0.5% | 23.27 | 23.19 |
| PNG 256 px | 107.37 | 104.40 | -2.8% | 107.52 | 104.94 |
| WebP 256 px | 338.81 | 372.66 | +10.0% | 339.79 | 373.80 |
| HEIC 256 px | 333.37 | 331.62 | -0.5% | 336.03 | 332.57 |
| AVIF 256 px | 281.44 | 280.05 | -0.5% | 281.63 | 280.43 |
| JPEG XL 256 px | 259.40 | 250.50 | -3.4% | 260.08 | 251.09 |
| GIF 256 px | 5.76 | 5.74 | -0.5% | 5.77 | 5.76 |
| Animated WebP 256 px | 36.46 | 36.37 | -0.2% | 37.47 | 36.47 |
| APNG 256 px | 14.47 | 14.48 | +0.1% | 14.56 | 14.73 |
| BMP 256 px | 13.67 | 10.60 | -22.5% | 13.78 | 10.64 |
| GIF 800 x 600 | 57.91 | 57.06 | -1.5% | 57.96 | 57.37 |
| Animated WebP 1080p | 317.32 | 316.27 | -0.3% | 317.76 | 317.78 |
| APNG 1080p | 102.54 | 101.89 | -0.6% | 103.18 | 102.53 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read is one input transfer, not process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 63.2572 ms
200 MP, 600004112 bytes, peak read 480000, 256px 77.4086 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 222.309 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 111.087 ms
Large raster tests passed
```

### Windows x64 (AMD64)

[Actions run 51413306490](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51413306490) · AMD EPYC 7763 64-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2

Individual Overall scores in execution order were 8217.7, 8436.9, 8428.5, 8438.4.
Peak working set in MiB for the entire benchmark in that order was 584.2, 583.8, 583.9, 583.9. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.7.7 | Median 0.8.0 | Time change | p95 0.7.7 | p95 0.8.0 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 82.77 | 83.08 | +0.4% | 86.88 | 89.96 |
| JPEG 24 MP progressive | 246.04 | 241.53 | -1.8% | 253.76 | 247.12 |
| JPEG 48 MP baseline | 211.32 | 218.25 | +3.3% | 228.47 | 233.83 |
| PNG 4 MP RGB | 21.10 | 21.58 | +2.3% | 21.24 | 21.86 |
| PNG 12 MP RGBA | 83.98 | 84.04 | +0.1% | 85.36 | 86.57 |
| WebP 4 MP lossless | 36.57 | 36.29 | -0.8% | 38.75 | 38.21 |
| WebP 12 MP lossy | 440.80 | 438.77 | -0.5% | 446.26 | 449.48 |
| HEIC 12 MP 8-bit | 406.49 | 370.68 | -8.8% | 410.36 | 372.40 |
| HEIC 48 MP 10-bit | 1551.21 | 1404.38 | -9.5% | 1569.62 | 1423.78 |
| AVIF 4 MP 8-bit | 375.74 | 376.88 | +0.3% | 382.80 | 393.13 |
| AVIF 12 MP 10-bit | 1266.07 | 1263.14 | -0.2% | 1278.56 | 1275.07 |
| JPEG XL 12 MP lossy | 363.79 | 360.97 | -0.8% | 374.19 | 368.50 |
| JPEG XL 24 MP lossless | 1044.38 | 1053.53 | +0.9% | 1064.26 | 1068.99 |
| BMP 12 MP | 10.41 | 10.19 | -2.1% | 10.82 | 10.48 |
| BMP 48 MP | 39.78 | 39.39 | -1.0% | 40.72 | 39.94 |
| JPEG 256 px | 26.72 | 26.92 | +0.7% | 27.05 | 30.06 |
| PNG 256 px | 121.75 | 115.91 | -4.8% | 126.80 | 118.59 |
| WebP 256 px | 472.96 | 453.58 | -4.1% | 482.80 | 459.20 |
| HEIC 256 px | 410.23 | 401.06 | -2.2% | 421.98 | 415.41 |
| AVIF 256 px | 392.85 | 387.45 | -1.4% | 402.88 | 396.64 |
| JPEG XL 256 px | 383.24 | 375.63 | -2.0% | 399.70 | 381.08 |
| GIF 256 px | 6.97 | 7.04 | +1.0% | 7.08 | 7.11 |
| Animated WebP 256 px | 41.13 | 41.16 | +0.1% | 42.69 | 41.34 |
| APNG 256 px | 17.95 | 18.06 | +0.6% | 18.08 | 18.15 |
| BMP 256 px | 14.05 | 12.13 | -13.6% | 14.31 | 12.36 |
| GIF 800 x 600 | 50.92 | 53.92 | +5.9% | 53.42 | 54.53 |
| Animated WebP 1080p | 349.72 | 351.23 | +0.4% | 355.58 | 354.70 |
| APNG 1080p | 132.90 | 134.76 | +1.4% | 134.78 | 137.55 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read is one input transfer, not process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 86.8643 ms
200 MP, 600004112 bytes, peak read 480000, 256px 134.367 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 601.603 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 297.221 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51418533445](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51418533445) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 10885.6, 11161.6, 11624.9, 12244.4.
Peak working set in MiB for the entire benchmark in that order was 995.8, 1112.7, 1122.6, 1125.8. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.7.7 | Median 0.8.0 | Time change | p95 0.7.7 | p95 0.8.0 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 69.39 | 75.75 | +9.2% | 81.55 | 88.96 |
| JPEG 24 MP progressive | 175.27 | 199.03 | +13.6% | 206.77 | 245.26 |
| JPEG 48 MP baseline | 151.16 | 183.77 | +21.6% | 188.64 | 207.04 |
| PNG 4 MP RGB | 11.96 | 13.79 | +15.4% | 15.12 | 17.89 |
| PNG 12 MP RGBA | 103.74 | 113.72 | +9.6% | 112.62 | 132.84 |
| WebP 4 MP lossless | 14.85 | 16.18 | +9.0% | 50.03 | 18.69 |
| WebP 12 MP lossy | 208.49 | 198.08 | -5.0% | 248.51 | 233.20 |
| HEIC 12 MP 8-bit | 273.34 | 257.33 | -5.9% | 301.35 | 298.45 |
| HEIC 48 MP 10-bit | 1073.07 | 996.79 | -7.1% | 1173.89 | 1171.56 |
| AVIF 4 MP 8-bit | 269.45 | 274.11 | +1.7% | 295.35 | 329.57 |
| AVIF 12 MP 10-bit | 906.02 | 859.90 | -5.1% | 989.24 | 1071.06 |
| JPEG XL 12 MP lossy | 286.24 | 262.26 | -8.4% | 333.06 | 306.10 |
| JPEG XL 24 MP lossless | 782.45 | 678.97 | -13.2% | 824.09 | 797.70 |
| BMP 12 MP | 8.38 | 8.97 | +7.1% | 9.16 | 13.33 |
| BMP 48 MP | 55.25 | 38.60 | -30.1% | 92.45 | 70.41 |
| JPEG 256 px | 31.08 | 25.51 | -17.9% | 35.48 | 29.25 |
| PNG 256 px | 143.16 | 117.83 | -17.7% | 162.92 | 133.26 |
| WebP 256 px | 241.13 | 217.12 | -10.0% | 260.82 | 229.29 |
| HEIC 256 px | 324.91 | 284.94 | -12.3% | 354.44 | 329.67 |
| AVIF 256 px | 291.44 | 274.15 | -5.9% | 317.58 | 284.49 |
| JPEG XL 256 px | 301.55 | 278.58 | -7.6% | 358.78 | 294.72 |
| GIF 256 px | 3.52 | 5.11 | +44.9% | 7.44 | 8.40 |
| Animated WebP 256 px | 25.44 | 21.99 | -13.5% | 39.19 | 30.22 |
| APNG 256 px | 17.18 | 14.67 | -14.6% | 22.72 | 20.74 |
| BMP 256 px | 9.48 | 8.67 | -8.6% | 14.19 | 17.12 |
| GIF 800 x 600 | 33.62 | 34.48 | +2.5% | 35.49 | 38.54 |
| Animated WebP 1080p | 192.12 | 185.54 | -3.4% | 235.52 | 216.75 |
| APNG 1080p | 153.63 | 145.20 | -5.5% | 175.57 | 155.30 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read is one input transfer, not process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 33.7327 ms
200 MP, 600004112 bytes, peak read 480000, 256px 42.3098 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 150.333 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 77.7034 ms
Large raster tests passed
```
