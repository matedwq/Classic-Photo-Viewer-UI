# Stage 33 · Classic Photo Viewer UI 1.2.4

This stage covers 1.2.2–1.2.4 for Windows x64 (AMD64), Windows ARM64 and macOS on Apple silicon. The viewer and thumbnail extensions use the same project-owned C++23 code. All 229 registered suffixes remain available. The CPV-2 inputs, score weights and pixel references are unchanged.

## 1.2.2 · PNG and HEIC

* **PNG**. One bounded 64-bit load covers short DEFLATE codes and their extra bits. The canonical reader handles long codes and the end of the stream. Scanlines share a sliding history with direct copies for non-overlapping runs and a repeated four-byte pattern for short-distance runs. CRC, Adler, output length, distance, window and row filter checks still apply. The larger sliding buffer adds up to 64 KiB per streaming decoder.
* **AMD64**. SSE2 computes the PNG Sub prefix within each 16-byte block before adding the preceding block's final pixel. This includes RGB triples that span block boundaries. Paired word multiplies accumulate BGRA × alpha thumbnail contributions without rounding before the final area division.
* **HEIC and AVIF**. For 8-bit SDR BT.601 and BT.709 subsampled rows, the AMD64 path uses AVX2 only when enabled and available. Chroma positioning and interpolation stay in integer units. Scaling each coefficient by 2²¹ introduces at most half a scaled unit of error per term. The maximum luma magnitude is 255 and each weighted chroma magnitude is at most 2,048. The sum of the coefficient errors is bounded by 2,175.5 scaled units. Any group within 2,176 units of a half-integer boundary is evaluated with the original rational calculation. Narrow rows, unsupported processors, high bit depths and HDR retain their original paths.

## 1.2.3 · Animation and memory

* APNG can schedule the first independent IDAT frame together with the following rectangles. Large non-interlaced frames now use a row decoder instead of retaining the full decompressed filter stream beside the output surface. For 1,920 × 1,080 RGBA the 8,295,480-byte filter buffer becomes a 138,753-byte history and scanline buffer. Adam7 and serial recovery retain their own handling.
* WebP can present full, independent retained frames directly. A 1,920 × 1,080 animation avoids an extra 8,294,400-byte canvas and one full-frame copy per presentation. Transparent and blended subrectangles, disposal, finite loops and streaming playback retain their validated composition paths. The lossless decoder copies single-pixel runs directly.
* macOS updates the title on file changes and the size indicator on geometry changes. Normal frame advances avoid rebuilding labels, setting the window title and updating the size field. Frame delays, composition order, display resolution and interpolation quality stay unchanged.

## 1.2.4 · Startup, navigation and large rasters

* Windows asks for batched directory enumeration without short-name aliases and retains the old fallback. Filtering a rejected filename needs no temporary string. On macOS the extension check uses a bounded stack buffer, and only potential neighbours need a file-type check. The viewer still searches in both directions, wraps and preserves separate document-page navigation.
* Large opaque rasters use an integer reciprocal with exact correction for area normalization. AMD64 sums 16 packed BGR pixels in 48-byte groups. A tightly packed top-down 32-bit region can read directly into the result, retaining the same read limits and cancellation checks. Temporary buffers for small regions are sized to the actual request.
* Opening a file uses the same new decoder paths as navigation. The startup tests below include full process launch. A separate test measures directory search. Shell cache behaviour and the time to paint a physical screen remain outside the test.

## Correctness checks

[Stage 33 tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/4a14f0cc361cd82bb29e8507988640a326386e9534d25a71e72973bfe8a36895/tests/stage33_tests.cpp) compare native and scalar pixels across odd row lengths, colour matrices, full and limited ranges, chroma phases, reduction ratios and alpha. They check 1, 2, 3, 4, 6 and 8 byte PNG filter strides, stored and Huffman blocks, row boundaries, checksum failures, direct WebP playback, blended fallback and finite loop termination.

Additional Linux replay covers the [Stage 32 camera and specialist files](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/4a14f0cc361cd82bb29e8507988640a326386e9534d25a71e72973bfe8a36895/docs/STAGE_32_SAMPLES.csv), including 138 PGX tests against an independent integer mapping. The previous format-specific coverage and limitations are documented in [Stage 32](STAGE_32.md). External readers used for test comparisons are absent from the product.

## Release qualification

[Development revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/4a14f0cc361cd82bb29e8507988640a326386e9534d25a71e72973bfe8a36895) · [Windows and Linux tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51809808852) · [Windows source rebuilds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51809808848)

[Apple silicon tests and installer](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51811014133) used the [same sources](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/e18cf12d6c91c863710d1ba0583928867aebc696f7c7dc8208014fd5c852189b) on macOS 15, the deployment target. The original macOS 26 job expired in the runner queue. All Apple results are from the completed macOS 15 run. The only changes since the Windows build were in CI workflows.

| Runner | Registered tests | Failed | Skipped |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 183 | 0 | 0 |
| Windows ARM64 | 183 | 0 | 0 |
| macOS arm64 | 178 | 0 | 0 |
| Linux x86-64 | 177 | 0 | 0 |
| Linux ARM64 | 177 | 0 | 0 |
| **Total executions** | **898** | **0** | **0** |

All three platform-specific source trees were built independently. The Windows package checks inspect the AMD64 and ARM64 PE machine types. The 1.2.1 updater selection logic chose the correct installer for each Windows architecture and rejected an update to the same version. The macOS package check inspects application and extension versions and Mach-O targets. The Windows EXE filenames remain compatible with the updater. The architecture is shown in each release asset label.

The macOS PKG is unsigned and the app is ad hoc signed without Apple notarization. Gatekeeper or local Finder policy can prevent installation or Quick Look activation. These hosted tests do not prove installation under every desktop policy.

### Offline and public replay

These additional checks ran on Linux x86-64. The sets overlap. Some include deliberately invalid or unsupported data. A matching rejection counts toward compatibility, but does not count as an opened file.

| Suite | Result |
| --- | --- |
| General compatibility | All 2,736 source files were size and SHA-256 checked. The local and [hosted camera](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51810297513) replays together matched all 2,736 reference outcomes. The two camera inputs unavailable to the hosted job passed locally. 2,718 produced both a display and a thumbnail, including 25 partial, five base-layer and two poster results. There were 18 known failures. The animation probe visited 12,123 frames. A separate set of 1,002 inputs matched at five thumbnail sizes, with 979 readable including partial images and posters. Another public set retained 257 readable and 16 expected rejections. |
| Professional and scientific | 1,071 inputs produced 1,038 displays and 1,039 thumbnails. Image and thumbnail results for 1,962 specialist files matched 1.2.1. Five-size thumbnail checks covered another 1,797 cases. Further coverage included 1,200 specialist pixel cases, 900 scientific and medical cases, 63 JPEG XT base images with thumbnails, 40 JP2 checks and 102 X3F and SRF files. |
| Raster and HDR | 144 JPEG groups, 3,412 exact TIFF matches and 237 malformed TIFF rejections. 2,100 generated rasters checked for display and two thumbnail sizes. JPEG XR suites included 66 linear images. Other checks covered ICC and transfer ramps, EXR B44, B44A, DWAA and DWAB, multipart and deep data, ACES and exchange primaries. |
| Animation | 135 GIF and 100 APNG playback logs matched. Three suites of 100 AVIS sequences and a 72-frame streaming test passed pixel and timing checks. The WebP checks covered 300 animations with 17,403 frames and seven additional YTLR animations with 337 frames. |
| Documents and layered art | 668 inputs retained 421 displays and 422 thumbnails. The page and viewport replay across 232 PDF, DjVu and XPS inputs matched 1.2.1, including the known failures. Another 120 PDF inputs retained their image and thumbnail results. Additional replays covered 536 layered documents and 17 Procreate files. |
| Additional formats | 109 public historical files, 100 MIFF and 100 QTIF cases, and 100 CALS Type 1 round trips. The CALS comparison uses the reference palette's black and white polarity. Twelve HEIC, twelve AVIF and twelve JPEG XL pairs retained their image and thumbnail fingerprints. |
| Vectors and motion | 1,689 files. 1,573 opened with thumbnails. The player visited 76,479 frames across 368 sequences. |

## Targeted decoder timings

Times in milliseconds, 1.2.1 → 1.2.4. Lower times are better. The [targeted run](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/4a14f0cc361cd82bb29e8507988640a326386e9534d25a71e72973bfe8a36895/tests/stage33_focus.cpp) used unchanged CPV-2 inputs in memory. PNG and 8-bit HEIC use 12 MP sources. Each animation has 12 frames at 800 × 600 for GIF and 1,920 × 1,080 for WebP and APNG. Each entry is the average of two nine-sample medians in baseline, candidate, candidate, baseline order. Each process warmed the decoder first and compared the pixel fingerprint of every measured result with its warm-up. The four fingerprints also had to match between processes for each case on each platform. Image generation, verification and display are outside the timed intervals. The animation tests measure the decoder workload, including compositing, rather than wall-clock playback duration.

| Platform | PNG 256 px | HEIC 256 px | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 62.36 → 48.28 (-22.6%) | 265.24 → 233.24 (-12.1%) | 6.32 → 6.38 (+1.0%) | 57.68 → 49.30 (-14.5%) | 58.62 → 36.30 (-38.1%) |
| Windows ARM64 | 78.00 → 60.25 (-22.8%) | 282.36 → 284.01 (+0.6%) | 5.24 → 5.24 (-0.1%) | 46.44 → 34.14 (-26.5%) | 38.37 → 25.75 (-32.9%) |
| macOS arm64 | 108.67 → 72.56 (-33.2%) | 246.57 → 254.38 (+3.2%) | 5.91 → 7.83 (+32.5%) | 58.88 → 35.26 (-40.1%) | 76.82 → 40.05 (-47.9%) |

## Large streaming thumbnails

Elapsed time in milliseconds for a single native 256-pixel thumbnail of generated 24-bit BMP data, 1.2.1 → 1.2.4. The reader generated constant scanlines in memory. These tests exercise the complete reduction, check every output byte and enforce a 512 KiB limit per read. They exclude physical disk latency. The single timing pair is indicative only.

| Platform | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 68.48 → 53.93 (-21.2%) | 113.46 → 68.33 (-39.8%) | 239.84 → 110.51 (-53.9%) | 480.98 → 223.47 (-53.5%) |
| Windows ARM64 | 62.51 → 66.35 (+6.1%) | 79.02 → 78.96 (-0.1%) | 113.36 → 114.46 (+1.0%) | 227.08 → 228.08 (+0.4%) |
| macOS arm64 | 34.95 → 36.44 (+4.3%) | 45.10 → 47.32 (+4.9%) | 80.40 → 69.39 (-13.7%) | 153.76 → 153.05 (-0.5%) |

## Folder navigation

The [native comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51812117847) took the directory selection code from each revision and ran it in one executable. The folder held 2,048 names, including 512 supported files, plus a directory with a PNG suffix. The test verified the next and read-ahead filenames for every selection in both directions, including wraparound. Two warm-ups preceded 24 timed calls per version with balanced ordering. The times include directory enumeration and candidate selection. Reading image data, starting the prefetch thread and displaying the image are excluded. The p95 is the 23rd ordered observation. All times are milliseconds on hosted file systems.

| Platform | Median 1.2.1 → 1.2.4 | p95 1.2.1 → 1.2.4 |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 0.540 → 0.654 (+21.2%) | 0.563 → 0.773 (+37.3%) |
| Windows ARM64 | 0.793 → 0.737 (-7.1%) | 0.841 → 0.831 (-1.2%) |
| macOS arm64 | 2.159 → 1.954 (-9.5%) | 2.407 → 2.435 (+1.1%) |

In the earlier [Windows runs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51811394144), AMD64 medians were 0.767 → 0.860 ms and ARM64 medians were 0.812 → 0.782 ms. The absolute changes were small, with the same direction in both runs per platform. The initial isolated Apple test lacked the application's C++ library flag. The table uses the corrected workflow.

## Animation and thumbnail rendering

Times in microseconds, 1.2.1 → 1.2.4. Lower is better. Both versions ran the same [timing code](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/4a14f0cc361cd82bb29e8507988640a326386e9534d25a71e72973bfe8a36895/tests/stage28_render.cpp) on the same host in old, new, new, old order. Each entry averages two process medians after a warm-up. Every displayed pixel contributed to the verification hash outside the timed intervals. Sequence fingerprints agreed across the four runs on each system. These tests exclude file I/O, entropy decoding, display uploads, scheduling and monitor refresh.

### Changing frames

Each process advanced 32 frames and recorded the last 31 execution times. APNG used three different 1280 × 720 full-size SOURCE frames with PREVIOUS disposal and loop resets. The Lottie solid layer changed position on a 512 × 512 canvas. SVG translated 16 quadratic paths on the same canvas size. Direct APNG presentation reuses the existing pixel buffers. Sub-microsecond results primarily reflect control flow and timer resolution. Where the measured time rounded to zero the percentage is omitted.

| Platform | APNG playback | Lottie motion | SVG motion |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.150 → 0.100 (-33.33%) | 417.400 → 424.600 (+1.72%) | 886.300 → 860.350 (-2.93%) |
| Windows ARM64 | 0.100 → 0.100 (+0.00%) | 228.250 → 226.950 (-0.57%) | 763.250 → 765.300 (+0.27%) |
| macOS Apple silicon (arm64) | 0.562 → 0.459 (-18.49%) | 152.042 → 144.562 (-4.92%) | 712.917 → 529.188 (-25.77%) |

### Canvas, holds and thumbnails

The six historical cases use nine measured samples per process. The APNG canvas test copies into an independent canvas, even when the source is full-size. GIF uses an opaque palette frame. WebP overlays a mixed-alpha patch on a base frame. Lottie and SVG advance the clock through fixed positions. These hold times illustrate avoided work and do not predict continuous motion. The SVG thumbnail case parses and renders a fresh 128-pixel image.

| Platform | GIF | APNG canvas | WebP | Lottie hold | SVG hold | SVG thumbnail |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 286.650 → 285.500 (-0.40%) | 141.400 → 140.350 (-0.74%) | 370.800 → 377.400 (+1.78%) | 0.100 → 0.100 (+0.00%) | 0.050 → 0.050 (+0.00%) | 175.150 → 172.600 (-1.46%) |
| Windows ARM64 | 282.150 → 292.250 (+3.58%) | 129.700 → 124.750 (-3.82%) | 442.550 → 492.150 (+11.21%) | 0.100 → 0.100 (+0.00%) | 0.000 → 0.000 (timer limit) | 219.950 → 219.050 (-0.41%) |
| macOS Apple silicon (arm64) | 372.438 → 681.083 (+82.87%) | 186.417 → 116.896 (-37.29%) | 551.917 → 318.583 (-42.28%) | 0.167 → 0.230 (+37.84%) | 0.167 → 0.250 (+49.70%) | 192.188 → 96.520 (-49.78%) |

### Opaque thumbnail reduction

The 12 MP cases reduce 4,000 × 3,000 rows to 256 × 192 using the shell area filter. The timing includes accumulator setup and filtering of padded BGR and BGRX rows. It excludes decoding and IO. Lower times in microseconds are better.

| Platform | BGR | BGRX |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 5260.550 → 5134.550 (-2.40%) | 5437.500 → 5579.200 (+2.61%) |
| Windows ARM64 | 4323.450 → 4248.200 (-1.74%) | 4220.450 → 4260.250 (+0.94%) |
| macOS Apple silicon (arm64) | 3564.042 → 3403.021 (-4.52%) | 6061.312 → 4804.042 (-20.74%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.2.1 → 1.2.4 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 72.73 → 63.00 | 61.33 → 64.10 | 69.47 → 68.06 |
| Windows ARM64 | 67.97 → 58.06 | 56.40 → 56.80 | 73.75 → 59.52 |
| macOS arm64 | 829.82 → 498.64 | 191.24 → 154.92 | 266.48 → 184.14 |

The native 1.2.4 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.90 | 7.90 | 956.694 |
| Windows ARM64 | 9.37 | 9.41 | 9.41 | 691.037 |
| macOS arm64 | 9.05 | 9.05 | 9.83 | 371.251 |

## Binary sizes

KiB, 1.2.1 → 1.2.4. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6642.0 → 6648.0 | 4579.0 → 4584.0 | 12693.5 → 12704.5 | 458.5 → 458.5 |
| Windows ARM64 | 6193.5 → 6197.0 | 4146.0 → 4148.5 | 11797.5 → 11803.5 | 458.0 → 458.0 |
| macOS arm64 | 5798.9 → 5490.0 | 5244.7 → 4937.2 | 5581.0 → 5449.6 | — |

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.2.1 ports tree at [d1abb03](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/d1abb03e41041bd7d17a35f68474bbeee0bb6adf044586adf588a75242ed11f8). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.2.1, 1.2.4, 1.2.4, 1.2.1. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.2.4 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 12493.57 → 13678.66 (+9.5%) | 15646.52 → 16672.74 (+6.6%) | 38826.58 → 48724.73 (+25.5%) | 14312.04 → 15841.97 (+10.7%) |
| Windows ARM64 | 14409.65 → 14613.42 (+1.4%) | 15907.75 → 17041.90 (+7.1%) | 52719.43 → 65993.58 (+25.2%) | 16568.39 → 17254.54 (+4.1%) |
| macOS Apple silicon (arm64) | 17471.62 → 18005.33 (+3.1%) | 20640.55 → 21045.02 (+2.0%) | 51761.04 → 66570.86 (+28.6%) | 19803.34 → 20793.85 (+5.0%) |

## Per-case results

### Windows x64 (AMD64)

[Actions run 51809808852](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51809808852) · AMD EPYC 9V74 80-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 14168.3, 15873.8, 15810.1, 14455.8.
Peak working set in MiB for the entire benchmark in that order was 584.5, 584.3, 584.1, 584.3. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.2.1 | Median 1.2.4 | Time change | p95 1.2.1 | p95 1.2.4 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 56.46 | 56.51 | +0.1% | 57.93 | 63.96 |
| JPEG 24 MP progressive | 206.04 | 206.91 | +0.4% | 232.37 | 218.28 |
| JPEG 48 MP baseline | 149.06 | 150.95 | +1.3% | 151.42 | 158.16 |
| PNG 4 MP RGB | 17.19 | 10.84 | -36.9% | 19.07 | 10.91 |
| PNG 12 MP RGBA | 71.81 | 59.09 | -17.7% | 73.30 | 59.78 |
| WebP 4 MP lossless | 8.10 | 7.46 | -7.9% | 8.63 | 12.96 |
| WebP 12 MP lossy | 269.81 | 270.12 | +0.1% | 274.30 | 275.25 |
| HEIC 12 MP 8-bit | 265.00 | 215.09 | -18.8% | 272.96 | 219.57 |
| HEIC 48 MP 10-bit | 1018.64 | 938.95 | -7.8% | 1022.40 | 948.94 |
| AVIF 4 MP 8-bit | 283.17 | 279.32 | -1.4% | 285.86 | 285.89 |
| AVIF 12 MP 10-bit | 963.61 | 976.25 | +1.3% | 977.71 | 980.82 |
| JPEG XL 12 MP lossy | 188.12 | 187.36 | -0.4% | 193.84 | 192.87 |
| JPEG XL 24 MP lossless | 669.41 | 663.87 | -0.8% | 696.61 | 675.26 |
| BMP 12 MP | 7.95 | 8.27 | +4.0% | 8.31 | 8.45 |
| BMP 48 MP | 30.95 | 31.19 | +0.8% | 32.66 | 31.40 |
| JPEG 256 px | 19.21 | 19.33 | +0.7% | 19.35 | 19.51 |
| PNG 256 px | 62.35 | 48.21 | -22.7% | 64.64 | 49.53 |
| WebP 256 px | 280.32 | 274.71 | -2.0% | 288.37 | 279.66 |
| HEIC 256 px | 256.03 | 224.51 | -12.3% | 268.86 | 231.92 |
| AVIF 256 px | 286.81 | 280.48 | -2.2% | 289.23 | 282.75 |
| JPEG XL 256 px | 190.70 | 192.24 | +0.8% | 198.75 | 198.99 |
| GIF 256 px | 2.04 | 2.06 | +0.9% | 2.06 | 2.09 |
| Animated WebP 256 px | 14.12 | 13.82 | -2.2% | 14.20 | 15.73 |
| APNG 256 px | 10.61 | 8.85 | -16.6% | 10.65 | 8.90 |
| BMP 256 px | 7.95 | 7.75 | -2.5% | 8.40 | 7.87 |
| GIF 800 x 600 | 6.17 | 6.08 | -1.5% | 6.34 | 6.38 |
| Animated WebP 1080p | 58.09 | 49.56 | -14.7% | 58.31 | 51.26 |
| APNG 1080p | 58.09 | 34.97 | -39.8% | 59.57 | 35.85 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 53.9315 ms
200 MP, 600004112 bytes, peak read 480000, 256px 68.3273 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 223.473 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 110.506 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51809808852](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51809808852) · Cobalt 100 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 16539.0, 17300.6, 17208.5, 16597.8.
Peak working set in MiB for the entire benchmark in that order was 592.5, 591.4, 589.2, 590.0. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.2.1 | Median 1.2.4 | Time change | p95 1.2.1 | p95 1.2.4 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 67.65 | 68.58 | +1.4% | 68.53 | 69.24 |
| JPEG 24 MP progressive | 166.50 | 165.97 | -0.3% | 171.22 | 168.04 |
| JPEG 48 MP baseline | 137.22 | 141.34 | +3.0% | 140.03 | 144.63 |
| PNG 4 MP RGB | 9.28 | 9.46 | +1.9% | 9.36 | 10.02 |
| PNG 12 MP RGBA | 70.40 | 61.39 | -12.8% | 71.13 | 62.32 |
| WebP 4 MP lossless | 7.45 | 6.51 | -12.6% | 7.62 | 6.53 |
| WebP 12 MP lossy | 217.55 | 217.23 | -0.1% | 219.08 | 219.35 |
| HEIC 12 MP 8-bit | 255.82 | 258.00 | +0.9% | 257.58 | 260.84 |
| HEIC 48 MP 10-bit | 958.73 | 962.53 | +0.4% | 960.14 | 965.85 |
| AVIF 4 MP 8-bit | 258.60 | 256.74 | -0.7% | 259.39 | 257.21 |
| AVIF 12 MP 10-bit | 877.22 | 872.10 | -0.6% | 878.98 | 878.31 |
| JPEG XL 12 MP lossy | 172.27 | 172.47 | +0.1% | 172.92 | 172.89 |
| JPEG XL 24 MP lossless | 446.90 | 442.99 | -0.9% | 449.88 | 452.83 |
| BMP 12 MP | 5.67 | 6.07 | +7.0% | 7.02 | 6.86 |
| BMP 48 MP | 23.25 | 23.28 | +0.1% | 25.26 | 24.01 |
| JPEG 256 px | 21.29 | 21.04 | -1.2% | 21.39 | 21.09 |
| PNG 256 px | 77.69 | 60.88 | -21.6% | 77.93 | 60.98 |
| WebP 256 px | 224.00 | 223.27 | -0.3% | 225.98 | 223.59 |
| HEIC 256 px | 280.31 | 284.04 | +1.3% | 280.81 | 284.92 |
| AVIF 256 px | 264.13 | 262.26 | -0.7% | 265.30 | 262.94 |
| JPEG XL 256 px | 183.74 | 180.68 | -1.7% | 185.06 | 185.56 |
| GIF 256 px | 1.55 | 1.38 | -10.8% | 1.61 | 1.48 |
| Animated WebP 256 px | 14.64 | 13.10 | -10.5% | 15.13 | 13.28 |
| APNG 256 px | 9.85 | 8.17 | -17.0% | 9.91 | 8.36 |
| BMP 256 px | 8.60 | 8.53 | -0.9% | 8.92 | 8.60 |
| GIF 800 x 600 | 4.79 | 4.80 | +0.3% | 4.89 | 4.91 |
| Animated WebP 1080p | 46.72 | 33.99 | -27.2% | 47.06 | 34.49 |
| APNG 1080p | 37.18 | 25.97 | -30.1% | 37.54 | 26.19 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 66.3542 ms
200 MP, 600004112 bytes, peak read 480000, 256px 78.9607 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 228.084 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 114.464 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51811014133](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51811014133) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 18991.0, 21350.2, 20237.5, 20615.7.
Peak working set in MiB for the entire benchmark in that order was 955.3, 1099.6, 1124.9, 941.0. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.2.1 | Median 1.2.4 | Time change | p95 1.2.1 | p95 1.2.4 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 50.96 | 47.98 | -5.9% | 64.08 | 56.59 |
| JPEG 24 MP progressive | 135.21 | 136.34 | +0.8% | 164.51 | 170.16 |
| JPEG 48 MP baseline | 106.04 | 128.46 | +21.1% | 132.43 | 158.62 |
| PNG 4 MP RGB | 7.52 | 6.81 | -9.4% | 8.30 | 8.47 |
| PNG 12 MP RGBA | 81.78 | 70.01 | -14.4% | 97.15 | 78.14 |
| WebP 4 MP lossless | 6.03 | 4.24 | -29.8% | 6.24 | 4.55 |
| WebP 12 MP lossy | 116.42 | 113.59 | -2.4% | 136.44 | 118.88 |
| HEIC 12 MP 8-bit | 202.38 | 200.36 | -1.0% | 223.14 | 224.71 |
| HEIC 48 MP 10-bit | 759.08 | 903.82 | +19.1% | 813.31 | 1089.50 |
| AVIF 4 MP 8-bit | 216.78 | 219.87 | +1.4% | 238.30 | 230.93 |
| AVIF 12 MP 10-bit | 667.48 | 699.14 | +4.7% | 678.41 | 767.39 |
| JPEG XL 12 MP lossy | 149.14 | 131.98 | -11.5% | 166.55 | 162.31 |
| JPEG XL 24 MP lossless | 440.69 | 460.31 | +4.5% | 474.35 | 533.11 |
| BMP 12 MP | 6.12 | 5.24 | -14.4% | 9.00 | 6.34 |
| BMP 48 MP | 28.54 | 25.42 | -10.9% | 39.22 | 56.14 |
| JPEG 256 px | 17.31 | 19.24 | +11.1% | 20.99 | 24.07 |
| PNG 256 px | 82.82 | 57.42 | -30.7% | 104.66 | 62.41 |
| WebP 256 px | 116.54 | 118.23 | +1.4% | 125.06 | 126.56 |
| HEIC 256 px | 181.64 | 194.60 | +7.1% | 217.61 | 213.96 |
| AVIF 256 px | 198.00 | 191.11 | -3.5% | 210.41 | 208.12 |
| JPEG XL 256 px | 142.34 | 155.08 | +9.0% | 168.66 | 173.44 |
| GIF 256 px | 1.45 | 1.49 | +2.6% | 1.64 | 4.01 |
| Animated WebP 256 px | 13.39 | 11.29 | -15.7% | 15.39 | 12.74 |
| APNG 256 px | 10.71 | 9.76 | -8.8% | 12.61 | 10.88 |
| BMP 256 px | 4.17 | 5.40 | +29.7% | 4.99 | 7.35 |
| GIF 800 x 600 | 4.41 | 4.67 | +6.0% | 4.97 | 5.85 |
| Animated WebP 1080p | 41.73 | 28.69 | -31.2% | 52.00 | 30.44 |
| APNG 1080p | 48.07 | 32.38 | -32.6% | 58.01 | 44.51 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 36.4409 ms
200 MP, 600004112 bytes, peak read 480000, 256px 47.3191 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 153.052 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 69.3868 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The [same Apple silicon runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51811014133) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.2.4, 1.2.1, 1.2.1, 1.2.4 order were 19742.8, 17010.9, 18726.0, 21235.3. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 15673.11 → 17512.17 (+11.7%) | 20018.82 → 22946.98 (+14.6%) | 45548.21 → 64311.40 (+41.2%) | 17868.48 → 20489.08 (+14.7%) |

| Case | Median 1.2.1 | Median 1.2.4 | Time change | p95 1.2.1 | p95 1.2.4 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 57.94 | 50.52 | -12.8% | 63.86 | 57.00 |
| JPEG 24 MP progressive | 155.96 | 159.66 | +2.4% | 173.98 | 180.50 |
| JPEG 48 MP baseline | 122.01 | 130.58 | +7.0% | 192.44 | 220.76 |
| PNG 4 MP RGB | 9.32 | 7.12 | -23.6% | 11.05 | 9.73 |
| PNG 12 MP RGBA | 89.49 | 70.76 | -20.9% | 116.18 | 76.59 |
| WebP 4 MP lossless | 7.15 | 4.91 | -31.3% | 9.52 | 6.91 |
| WebP 12 MP lossy | 129.07 | 123.47 | -4.3% | 150.49 | 139.15 |
| HEIC 12 MP 8-bit | 193.15 | 173.44 | -10.2% | 229.73 | 196.37 |
| HEIC 48 MP 10-bit | 794.86 | 723.59 | -9.0% | 862.39 | 787.39 |
| AVIF 4 MP 8-bit | 301.24 | 196.56 | -34.8% | 330.56 | 238.58 |
| AVIF 12 MP 10-bit | 668.48 | 648.63 | -3.0% | 800.44 | 699.21 |
| JPEG XL 12 MP lossy | 128.29 | 160.55 | +25.2% | 154.22 | 212.70 |
| JPEG XL 24 MP lossless | 606.75 | 660.09 | +8.8% | 651.28 | 789.83 |
| BMP 12 MP | 7.20 | 7.31 | +1.5% | 7.88 | 9.57 |
| BMP 48 MP | 29.22 | 29.20 | -0.1% | 68.15 | 45.78 |
| JPEG 256 px | 18.11 | 17.88 | -1.2% | 20.63 | 19.05 |
| PNG 256 px | 89.00 | 60.97 | -31.5% | 97.08 | 71.22 |
| WebP 256 px | 122.85 | 128.74 | +4.8% | 127.53 | 134.72 |
| HEIC 256 px | 189.08 | 187.80 | -0.7% | 201.07 | 210.16 |
| AVIF 256 px | 205.47 | 189.32 | -7.9% | 250.48 | 204.53 |
| JPEG XL 256 px | 139.51 | 122.73 | -12.0% | 190.73 | 126.11 |
| GIF 256 px | 1.84 | 1.23 | -33.0% | 2.04 | 1.67 |
| Animated WebP 256 px | 11.28 | 8.53 | -24.4% | 11.66 | 8.63 |
| APNG 256 px | 9.57 | 7.96 | -16.7% | 9.65 | 8.35 |
| BMP 256 px | 4.89 | 4.84 | -0.9% | 5.07 | 5.69 |
| GIF 800 x 600 | 4.72 | 4.42 | -6.4% | 6.22 | 4.58 |
| Animated WebP 1080p | 50.51 | 29.89 | -40.8% | 54.19 | 32.38 |
| APNG 1080p | 54.09 | 34.68 | -35.9% | 57.23 | 37.08 |

## Interpreting the measurements

The targeted 12 MP thumbnail test on Windows x64 (AMD64) took 48.28 ms for PNG (down from 62.36 ms) and 233.24 ms for HEIC (down from 265.24 ms). CPV-2 Standard measured similar changes of −22.7% and −12.3%. A generated 1,000 MP BMP thumbnail took 223.47 ms instead of 480.98 ms in a single AMD64 comparison. The large raster gains varied by platform. In the targeted test, HEIC thumbnails took 0.6% longer on Windows ARM64 and 3.2% longer on the Mac.

Apple silicon animation throughput rose 28.6% in Standard and 41.2% in the reverse-order repeat. For the 12-frame WebP and APNG cases, both Standard runs reduced time by at least 31%. The separate nine-sample test measured 58.88 → 35.26 ms for WebP and 76.82 → 40.05 ms for APNG. GIF was inconsistent. Its targeted time rose 32.5%, while Standard took 6.0% longer in one order and 6.4% less in the other. These numbers refer to processing time, with the original frame delays preserved.

The measurements come from hosted hardware. Individual results varied between runs, especially on macOS. The median warm launch on AMD64 increased from 61.33 to 64.10 ms even though the slowest warm launch improved. In a 2,048-file folder the median selection time fell 9.5% on macOS and 7.1% on Windows ARM64. Windows AMD64 took 0.114 ms longer (+21.2%). The geometric mean of warm-file times on macOS changed by -4.0% for photos and -8.1% for thumbnails (summed times +0.9% and -2.0%) in the baseline-first pass and -7.3% for photos and -8.5% for thumbnails (summed times -0.7% and -2.8%) in the reverse pass. Negative changes indicate a shorter wait.

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51811014133) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.2.1, 1.2.4, 1.2.4, 1.2.1 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.2.1 sum (ms) | 1.2.4 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 2890.32 | 2916.39 | -4.0% |
| 96 px | 10 | 743.87 | 738.21 | -11.5% |
| 128 px | 10 | 763.63 | 730.61 | -11.6% |
| 256 px | 10 | 767.86 | 757.25 | -7.1% |
| 512 px | 10 | 779.29 | 748.33 | -7.9% |
| 1024 px | 10 | 836.92 | 838.21 | -2.0% |
| All thumbnails | 50 | 3891.58 | 3812.61 | -8.1% |

Maximum individual process peak RSS in execution order (MiB) was 384.6, 384.3, 383.9, 383.6. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.2.1 → 1.2.4 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 50.13 → 49.39 | 17.26 → 18.98 | 18.58 → 19.11 | 16.74 → 17.49 | 27.70 → 27.88 | 48.53 → 49.67 |
| JPEG 24 MP progressive | 160.71 → 154.05 | — | — | — | — | — |
| JPEG 48 MP baseline | 115.41 → 129.43 | — | — | — | — | — |
| PNG 4 MP RGB | 6.58 → 5.47 | — | — | — | — | — |
| PNG 12 MP RGBA | 77.25 → 53.23 | 76.77 → 55.44 | 78.50 → 58.05 | 80.57 → 59.20 | 80.46 → 55.99 | 88.97 → 65.16 |
| WebP 4 MP lossless | 6.18 → 4.46 | — | — | — | — | — |
| WebP 12 MP lossy | 107.10 → 109.05 | 115.38 → 119.79 | 118.17 → 114.40 | 117.47 → 117.30 | 126.53 → 115.29 | 121.45 → 120.82 |
| HEIC 12 MP 8-bit | 177.49 → 171.98 | 186.49 → 192.26 | 185.31 → 188.97 | 186.71 → 212.39 | 187.45 → 194.47 | 192.02 → 205.69 |
| HEIC 48 MP 10-bit | 676.36 → 687.18 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 197.32 → 206.18 | 197.61 → 194.14 | 209.94 → 202.53 | 210.62 → 204.66 | 193.35 → 204.05 | 202.32 → 224.80 |
| AVIF 12 MP 10-bit | 615.68 → 636.87 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 114.49 → 122.27 | 119.19 → 132.35 | 120.91 → 121.28 | 124.29 → 119.21 | 127.10 → 120.13 | 134.84 → 127.16 |
| JPEG XL 24 MP lossless | 520.44 → 521.03 | — | — | — | — | — |
| GIF 800 x 600 | — | 1.92 → 1.02 | 1.48 → 0.99 | 1.53 → 1.39 | 1.72 → 1.92 | 0.60 → 0.78 |
| Animated WebP 1080p | — | 12.85 → 10.27 | 14.75 → 11.47 | 12.85 → 10.52 | 15.99 → 11.51 | 16.68 → 14.22 |
| APNG 1080p | — | 9.75 → 7.46 | 9.63 → 7.46 | 9.63 → 7.97 | 10.84 → 9.17 | 13.17 → 11.53 |
| BMP 12 MP | 13.64 → 14.74 | 6.64 → 6.49 | 6.37 → 6.35 | 7.45 → 7.11 | 8.16 → 7.91 | 18.34 → 18.38 |
| BMP 48 MP | 51.53 → 51.08 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51811014133) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.2.4, 1.2.1, 1.2.1, 1.2.4 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.2.1 sum (ms) | 1.2.4 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 3097.32 | 3074.71 | -7.3% |
| 96 px | 10 | 768.31 | 794.43 | -5.9% |
| 128 px | 10 | 804.45 | 801.59 | -5.3% |
| 256 px | 10 | 817.17 | 742.55 | -14.0% |
| 512 px | 10 | 833.19 | 809.55 | -6.7% |
| 1024 px | 10 | 910.29 | 869.49 | -10.2% |
| All thumbnails | 50 | 4133.41 | 4017.60 | -8.5% |

Maximum individual process peak RSS in execution order (MiB) was 384.8, 384.2, 384.1, 384.4. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.2.1 → 1.2.4 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 50.04 → 51.05 | 16.88 → 19.50 | 19.99 → 17.83 | 18.68 → 18.41 | 32.49 → 32.21 | 49.61 → 49.89 |
| JPEG 24 MP progressive | 177.79 → 151.18 | — | — | — | — | — |
| JPEG 48 MP baseline | 101.01 → 101.94 | — | — | — | — | — |
| PNG 4 MP RGB | 6.09 → 5.09 | — | — | — | — | — |
| PNG 12 MP RGBA | 76.29 → 55.53 | 72.84 → 59.15 | 76.61 → 53.82 | 76.24 → 55.81 | 81.62 → 58.04 | 94.04 → 65.40 |
| WebP 4 MP lossless | 5.71 → 4.39 | — | — | — | — | — |
| WebP 12 MP lossy | 120.63 → 123.70 | 117.50 → 112.62 | 127.23 → 120.59 | 116.48 → 110.16 | 135.57 → 123.42 | 144.38 → 144.28 |
| HEIC 12 MP 8-bit | 217.38 → 186.72 | 192.67 → 208.84 | 192.89 → 200.77 | 205.97 → 188.55 | 201.21 → 221.31 | 198.12 → 197.35 |
| HEIC 48 MP 10-bit | 728.20 → 758.23 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 217.71 → 213.84 | 201.56 → 227.99 | 216.72 → 233.77 | 223.18 → 217.18 | 202.94 → 213.54 | 241.24 → 218.70 |
| AVIF 12 MP 10-bit | 643.94 → 633.81 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 123.86 → 115.96 | 133.88 → 141.15 | 138.33 → 146.87 | 141.09 → 125.42 | 139.71 → 126.53 | 129.07 → 146.66 |
| JPEG XL 24 MP lossless | 553.90 → 600.70 | — | — | — | — | — |
| GIF 800 x 600 | — | 1.04 → 1.01 | 1.02 → 1.49 | 1.72 → 1.55 | 1.97 → 2.30 | 1.03 → 0.73 |
| Animated WebP 1080p | — | 14.17 → 9.34 | 12.36 → 12.21 | 14.86 → 10.29 | 15.66 → 13.68 | 16.22 → 13.89 |
| APNG 1080p | — | 11.02 → 7.83 | 11.83 → 7.70 | 10.76 → 8.07 | 13.12 → 10.08 | 15.93 → 13.76 |
| BMP 12 MP | 15.29 → 13.48 | 6.74 → 7.00 | 7.46 → 6.54 | 8.19 → 7.11 | 8.89 → 8.45 | 20.64 → 18.83 |
| BMP 48 MP | 59.46 → 59.10 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.
