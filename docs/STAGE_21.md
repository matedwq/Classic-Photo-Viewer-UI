# Stage 21 · Classic Photo Viewer UI 0.8.9

This release covers Windows x64 (AMD64), Windows ARM64 and macOS Apple silicon (arm64). The application and its thumbnail providers use the project's native C++23 implementation. Numerical reference libraries run only in separate development tests.

## 0.8.7 · Precision and profiles

* Windows scRGB and OpenEXR share the conversion between binary16 and binary32. The conversion rounds ties to even. The output path keeps signed primary contributions when a color falls outside sRGB, clamps to the supported range and filters non-finite display values.
* JPEG collects numbered ICC APP2 segments in sequence, even when they arrive out of order. The reader rejects incomplete or inconsistent sets and caps the assembled profile at 4 MiB. The full frame and reduced JPEG path apply the supported RGB profiles.
* PNG extends color management beyond 16-bit RGB and RGBA. The same conversion now handles supported grayscale, indexed and 8-bit inputs, including streamed thumbnails. The alpha channel does not pass through the color curve.

## 0.8.8 · Wide color and transfer functions

The RGB tests cover Display P3, Adobe RGB compatible primaries, ProPhoto RGB and Rec.2020 using ICC v2 and v4. The reader handles supported matrix and tone curve profiles and a subset of LUT transforms. It does not implement every ICC tag, device link, print workflow or rendering intent. A supported cICP signal selects the transfer function for linear, sRGB, PQ or HLG conversion. SDR previews can clip colors and luminance outside their output range.

## 0.8.9 · Display headroom and phone images

The gain map path interpolates the log gain using the image's minimum and maximum display capacity. It reads supported ISO and XMP parameters and resamples the auxiliary plane at pixel centers. At minimum capacity it keeps the base rendition. At maximum capacity it applies the full gain. Windows queries the output containing the window and relates reported peak luminance to 80-nit scRGB white. The Mac uses current EDR capacity when available and potential capacity during activation. It can open a supported HEIF gain plane directly and avoids a second SDR decode for supported HDR JPEG and PNG images.

Legacy Apple v1 maps without explicit headroom use an estimate of three stops. Inverse maps with an HDR base and some proprietary metadata or auxiliary codecs remain outside this path. The viewer can still display a readable base image. The headroom decision is made when opening the image. Display profiles, live monitor changes, vendor tone mapping and perceived brightness require independent checks on calibrated physical HDR and EDR monitors. The hosted runners have no such panels.

## Quality and performance checks

* The binary16 test enumerates all 65,536 bit patterns. Four 16-bit ramps, including alpha, cover 65,536 levels each. The maximum absolute linear RGB errors were below 3.0e-8 for linear and sRGB, 3.82e-6 for PQ and 4.77e-7 for HLG. The reference uses 80-nit white and 1,000-nit HLG peak.
* For each of nine profiles, PNG16, PNG8 and JPEG with three out-of-order ICC segments differed from the independent relative colorimetric reference by at most one 8-bit level per channel. The JPEG comparison uses the same decoded unprofiled pixels to isolate the transform. A missing segment left the unprofiled raster unchanged.
* A neutral Ultra HDR file with a three-stop limit produced gains of 1, 2, 4, 8 and 8 at display ratios of 1, 2, 4, 8 and 16. The standalone probe also checks the thumbnail path. OpenEXR tests covered 128 B44, B44A, DWAA and DWAB images and thumbnails, deep compositing and ACES white adaptation.
* AVIF uses constant divisors for common subsampled 8-bit matrices. JPEG XL skips trailing zero coefficients in eligible transforms. These paths retain the existing sample precision. The Mac file tests compare the produced pixels directly, including at sizes outside the built-in CPV-2 suite.

## Regression evidence

The checks below overlap. Counts describe each set separately. The large file replays used the AMD64 Linux development host. The native builds, application tests, timing runs and packaging checks used the hosted systems linked below.

| Test | Result |
| --- | --- |
| Public replay | 2,736/2,736 expected outcomes, including 12,123 animation frames. 2,718 files opened and produced thumbnails. These include 25 partial results, five base images and two posters. 18 known unsupported or malformed inputs remain failures. |
| Reviewed corpus | 1,002 matched at five sizes, including 979 readable files. |
| Professional corpus | 1,071 cases, 1,038 displayed and 1,039 produced thumbnails. This includes known limitations. |
| Specialist comparison against 0.8.6 | 1,962 inputs compared. No lost opens. Of 8,985 thumbnail hashes across 1,797 inputs, 8,980 were unchanged. All five changes came from one PNG with a display profile and a .pict suffix. Its corrected RGB raster matched the independent transform within one level, with exact alpha. |
| TIFF | All 3,412 results exact, 237 malformed files rejected, source hashes unchanged. |
| PNG and JPEG | 52 signature tests, 156 Adam7 comparisons and 26 color/depth cases exact. 11,569 invalid and truncated PNG controls rejected. 144 groups of 8-bit and 12-bit JPEG coding variants passed. |
| Other raster checks | 49,868 thumbnail checks, 2,100 generated raster cases at two thumbnail sizes, 900 scientific and medical inputs, and JPEG XR suites including 66 linear images. |
| Animation | 300 animated WebP files with 17,403 frames and 13 additional YTLR inputs with 337 frames. Comparison logs for 135 GIFs and 100 APNGs matched 0.8.6. |

| Additional checks | 102 SRF and X3F files opened and produced thumbnails. 1,689 vector and animated cases matched their pinned results. Three sets of 100 AVIF sequences passed pixel and timing comparisons. 1,200 specialist pixel cases and 63 JPEG XT SDR bases with thumbnails passed. |
| Native regression | [Windows x64, Windows ARM64, macOS 26 and Linux](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51565242987) passed 171, 171, 166, 165 (x64) and 165 (ARM64) tests. [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51566277970) passed the same 166 Mac checks on the minimum supported system. |
| Distribution | [Windows source kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51565243014) and both Apple source builds compiled independently. [The Mac package](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51568497571) uses the app and Quick Look extension tested on macOS 15. Binary architectures, bundle versions and 0.8.6 update selection were checked before release. |

The [qualification branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/5735c0983034745589f8776b21aa36b8a43c2d0b53ec2ce11d9d9911ec932ef7) contains the tests and benchmark harnesses. To repeat the profile tests on a little-endian development host, link tools/stage21_color_probe.cpp against cpv_thumbnail_core and cpv_codec, then pass the probe executable and an RGB ICC directory to tools/stage21_color_oracle.py. The profiles used here were AdobeCompat v2 and v4, DisplayP3 v2-magic and v4, ProPhoto v2-magic and v4, Rec2020 v2-magic, v4 and g24-v4.

The macOS app is ad hoc signed. Its installer is unsigned and has no Apple notarization. Gatekeeper can block installation.

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 0.8.6 ports tree at [bcdfabd](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/bcdfabd5ccc0f36e15986b0666cf2b111280e524310e0d6622e5e0895665248e). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 0.8.6, 0.8.9, 0.8.9, 0.8.6. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 0.8.9 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 7699.72 → 8004.29 (+4.0%) | 8825.59 → 9236.67 (+4.7%) | 8127.85 → 8098.18 (-0.4%) | 7847.84 → 8129.20 (+3.6%) |
| Windows ARM64 | 11431.52 → 11380.01 (-0.5%) | 11313.43 → 11631.21 (+2.8%) | 9003.82 → 8979.25 (-0.3%) | 11150.23 → 11137.69 (-0.1%) |
| macOS Apple silicon (arm64) | 10962.46 → 11004.04 (+0.4%) | 11558.38 → 12306.61 (+6.5%) | 10055.09 → 10426.05 (+3.7%) | 10925.10 → 11067.93 (+1.3%) |

## Repeat measurements on Apple silicon

Each row compares both versions on one virtual M1. The Mac package uses the macOS 15 build. The macOS 26 build was compiled and tested separately from the same production code. The timings measure the in-memory benchmark.

| Runner | Version | Photo | Thumbnail | Animation | Overall |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | 0.8.6 | 10962.46 | 11558.38 | 10055.09 | 10925.10 |
| macOS 15 | 0.8.9 | 11004.04 | 12306.61 | 10426.05 | 11067.93 |
| macOS 15 | Change | +0.4% | +6.5% | +3.7% | +1.3% |
| macOS 26 | 0.8.6 | 14988.44 | 17971.87 | 14444.99 | 15200.49 |
| macOS 26 | 0.8.9 | 16933.10 | 15333.19 | 12878.71 | 16308.17 |
| macOS 26 | Change | +13.0% | -14.7% | -10.8% | +7.3% |

The Mac thumbnail scores vary substantially between machines. The file measurements below time the streaming path separately. Neither set of measurements establishes a speedup on every OS, image or format.

## Mac file thumbnail latency

The [Apple silicon file test](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51566412308) ran the native Quick Look file path in the order 0.8.6, 0.8.9, 0.8.9, 0.8.6. The measurement includes opening, reading and decoding each file. Finder scheduling, IPC, extension launch and OS thumbnail cache lookups are outside its scope. All 50 file and size combinations were checked byte for byte. At 256 px the repeated-call median and nearest-rank p95 use 21 observations per case. At other sizes we used five calls and report the median. The first request for each size includes opening the file. OS page caches were not flushed.

| Edge | First calls 0.8.6 ms | First calls 0.8.9 ms | Warm 0.8.6 ms | Warm 0.8.9 ms | Warm change |
| --- | ---: | ---: | ---: | ---: | ---: |
| 96 | 1168.34 | 1050.62 | 1148.52 | 1043.37 | -9.2% |
| 128 | 1107.22 | 1153.75 | 1143.51 | 1104.65 | -3.4% |
| 256 | 1462.76 | 1356.65 | 1182.67 | 1053.37 | -10.9% |
| 512 | 1243.10 | 1143.32 | 1214.46 | 1107.77 | -8.8% |
| 1024 | 1287.69 | 1116.19 | 1282.98 | 1126.50 | -12.2% |

Each total is the sum of ten per-case times averaged across two processes for that version. Peak resident memory over the whole sequence was old1 307.0 MiB, new1 307.0 MiB, new2 307.1 MiB, old2 264.5 MiB. This includes retained output for pixel comparison.

| File at 256 px | Median 0.8.6 ms | Median 0.8.9 ms | Change | p95 0.8.6 ms | p95 0.8.9 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 23.12 | 29.03 | +25.5% | 28.03 | 49.62 |
| PNG 12 MP RGBA | 118.65 | 127.53 | +7.5% | 134.94 | 170.42 |
| WebP 12 MP lossy | 221.09 | 223.08 | +0.9% | 249.98 | 268.20 |
| HEIC 12 MP 8-bit | 260.40 | 281.77 | +8.2% | 315.28 | 356.03 |
| AVIF 4 MP 8-bit | 286.60 | 224.95 | -21.5% | 340.84 | 266.63 |
| JPEG XL 12 MP lossy | 217.08 | 116.77 | -46.2% | 257.47 | 147.30 |
| GIF 800 x 600 | 2.82 | 2.26 | -19.7% | 4.22 | 3.03 |
| Animated WebP 1080p | 19.80 | 18.26 | -7.8% | 24.90 | 22.54 |
| APNG 1080p | 13.26 | 12.72 | -4.1% | 17.78 | 14.38 |
| BMP 12 MP | 19.84 | 16.99 | -14.4% | 24.27 | 20.02 |

The two main Apple silicon runs produced different in-memory thumbnail scores. On macOS 15 the score rose 6.5%. On macOS 26 it fell 14.7%. The first file run reduced the sum of warm medians at all five sizes. At 256 px, AVIF and JPEG XL recorded the largest savings in milliseconds. JPEG, PNG, HEIC and static WebP took longer at that size. The first request at 128 px also took longer in that run. These timings describe the measured files on shared virtual machines.

### Repeated file tests

The [second comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51565350427) ran 0.8.9 first and last on another Apple silicon machine. Again the files and all 50 output buffers matched across versions. Each cell shows the time change, so negative values mean a shorter wait. The last column takes the geometric mean of the two time ratios. It gives each host equal weight.

| File or size | First run | Reverse order | Combined |
| --- | ---: | ---: | ---: |
| All files, 96 px | -9.2% | -8.5% | -8.8% |
| All files, 128 px | -3.4% | -10.7% | -7.1% |
| All files, 256 px | -10.9% | -9.8% | -10.4% |
| All files, 512 px | -8.8% | -7.3% | -8.1% |
| All files, 1024 px | -12.2% | -9.8% | -11.0% |
| JPEG 12 MP baseline, 256 px | +25.5% | +0.7% | +12.4% |
| PNG 12 MP RGBA, 256 px | +7.5% | +0.8% | +4.1% |
| WebP 12 MP lossy, 256 px | +0.9% | +4.3% | +2.6% |
| HEIC 12 MP 8-bit, 256 px | +8.2% | +0.2% | +4.1% |
| AVIF 4 MP 8-bit, 256 px | -21.5% | -4.9% | -13.6% |
| JPEG XL 12 MP lossy, 256 px | -46.2% | -41.8% | -44.0% |
| GIF 800 x 600, 256 px | -19.7% | -20.6% | -20.1% |
| Animated WebP 1080p, 256 px | -7.8% | -11.2% | -9.5% |
| APNG 1080p, 256 px | -4.1% | -5.0% | -4.5% |
| BMP 12 MP, 256 px | -14.4% | -7.0% | -10.8% |

## Per-case results

### Windows x64 (AMD64)

[Actions run 51565242987](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51565242987) · INTEL(R) XEON(R) PLATINUM 8573C · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 7785.3, 8111.6, 8146.9, 7910.4.
Peak working set in MiB for the entire benchmark in that order was 584.3, 583.9, 584.0, 583.8. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.8.6 | Median 0.8.9 | Time change | p95 0.8.6 | p95 0.8.9 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 84.23 | 84.58 | +0.4% | 87.75 | 89.27 |
| JPEG 24 MP progressive | 279.24 | 277.96 | -0.5% | 289.81 | 289.12 |
| JPEG 48 MP baseline | 240.90 | 241.71 | +0.3% | 257.02 | 254.57 |
| PNG 4 MP RGB | 24.75 | 24.27 | -2.0% | 26.13 | 24.60 |
| PNG 12 MP RGBA | 98.72 | 98.39 | -0.3% | 102.40 | 102.87 |
| WebP 4 MP lossless | 33.23 | 33.28 | +0.2% | 33.46 | 33.53 |
| WebP 12 MP lossy | 413.29 | 403.27 | -2.4% | 432.30 | 409.62 |
| HEIC 12 MP 8-bit | 375.43 | 355.33 | -5.4% | 380.72 | 361.30 |
| HEIC 48 MP 10-bit | 1433.90 | 1374.28 | -4.2% | 1443.15 | 1387.50 |
| AVIF 4 MP 8-bit | 415.27 | 362.46 | -12.7% | 421.87 | 364.83 |
| AVIF 12 MP 10-bit | 1441.02 | 1300.50 | -9.8% | 1446.48 | 1308.51 |
| JPEG XL 12 MP lossy | 389.06 | 266.28 | -31.6% | 397.52 | 274.84 |
| JPEG XL 24 MP lossless | 825.80 | 820.12 | -0.7% | 834.33 | 831.42 |
| BMP 12 MP | 21.71 | 21.59 | -0.6% | 22.38 | 21.72 |
| BMP 48 MP | 86.58 | 87.05 | +0.5% | 88.13 | 88.13 |
| JPEG 256 px | 25.84 | 25.95 | +0.4% | 26.07 | 26.34 |
| PNG 256 px | 117.43 | 116.90 | -0.4% | 119.61 | 118.07 |
| WebP 256 px | 416.37 | 416.63 | +0.1% | 424.71 | 427.92 |
| HEIC 256 px | 393.24 | 380.76 | -3.2% | 403.93 | 398.21 |
| AVIF 256 px | 374.35 | 363.67 | -2.9% | 386.24 | 375.30 |
| JPEG XL 256 px | 398.87 | 273.72 | -31.4% | 406.31 | 284.51 |
| GIF 256 px | 4.53 | 4.54 | +0.2% | 4.71 | 4.72 |
| Animated WebP 256 px | 37.83 | 38.01 | +0.5% | 38.16 | 38.15 |
| APNG 256 px | 18.55 | 18.15 | -2.1% | 18.98 | 18.94 |
| BMP 256 px | 14.82 | 14.77 | -0.4% | 15.13 | 15.07 |
| GIF 800 x 600 | 36.79 | 37.29 | +1.4% | 37.58 | 38.72 |
| Animated WebP 1080p | 368.18 | 367.89 | -0.1% | 377.30 | 370.72 |
| APNG 1080p | 167.57 | 167.28 | -0.2% | 172.45 | 170.63 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read is one input transfer, not process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 88.7006 ms
200 MP, 600004112 bytes, peak read 480000, 256px 144.261 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 670.013 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 333.99 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51565242987](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51565242987) · Cobalt 100 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 11127.0, 11159.2, 11116.2, 11173.4.
Peak working set in MiB for the entire benchmark in that order was 589.6, 588.7, 590.9, 582.3. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.8.6 | Median 0.8.9 | Time change | p95 0.8.6 | p95 0.8.9 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 73.80 | 74.52 | +1.0% | 74.76 | 75.45 |
| JPEG 24 MP progressive | 171.75 | 171.71 | -0.0% | 174.09 | 177.03 |
| JPEG 48 MP baseline | 152.61 | 158.56 | +3.9% | 153.85 | 160.65 |
| PNG 4 MP RGB | 12.04 | 12.73 | +5.7% | 12.10 | 12.87 |
| PNG 12 MP RGBA | 78.55 | 78.44 | -0.1% | 79.51 | 79.23 |
| WebP 4 MP lossless | 28.05 | 28.00 | -0.2% | 28.12 | 28.11 |
| WebP 12 MP lossy | 325.92 | 360.95 | +10.7% | 326.86 | 361.36 |
| HEIC 12 MP 8-bit | 281.33 | 279.17 | -0.8% | 285.20 | 280.71 |
| HEIC 48 MP 10-bit | 1057.54 | 1052.76 | -0.5% | 1067.59 | 1066.89 |
| AVIF 4 MP 8-bit | 267.94 | 264.67 | -1.2% | 268.31 | 266.95 |
| AVIF 12 MP 10-bit | 898.91 | 900.82 | +0.2% | 912.22 | 902.10 |
| JPEG XL 12 MP lossy | 241.24 | 175.90 | -27.1% | 242.66 | 176.56 |
| JPEG XL 24 MP lossless | 449.12 | 449.90 | +0.2% | 455.08 | 450.39 |
| BMP 12 MP | 10.20 | 10.37 | +1.7% | 10.56 | 10.96 |
| BMP 48 MP | 42.92 | 43.54 | +1.4% | 43.34 | 43.85 |
| JPEG 256 px | 22.95 | 23.04 | +0.4% | 23.11 | 23.13 |
| PNG 256 px | 104.47 | 104.72 | +0.2% | 104.58 | 104.87 |
| WebP 256 px | 333.31 | 368.60 | +10.6% | 334.48 | 369.73 |
| HEIC 256 px | 328.29 | 327.04 | -0.4% | 329.07 | 330.21 |
| AVIF 256 px | 279.19 | 273.78 | -1.9% | 280.22 | 274.71 |
| JPEG XL 256 px | 249.21 | 183.49 | -26.4% | 251.02 | 184.07 |
| GIF 256 px | 4.51 | 4.46 | -0.9% | 4.53 | 4.48 |
| Animated WebP 256 px | 31.59 | 30.89 | -2.2% | 31.64 | 31.73 |
| APNG 256 px | 12.31 | 11.78 | -4.2% | 12.39 | 11.86 |
| BMP 256 px | 9.13 | 9.33 | +2.1% | 9.53 | 9.43 |
| GIF 800 x 600 | 49.88 | 49.94 | +0.1% | 49.93 | 50.11 |
| Animated WebP 1080p | 318.50 | 318.60 | +0.0% | 320.08 | 319.99 |
| APNG 1080p | 105.13 | 105.84 | +0.7% | 106.77 | 106.37 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read is one input transfer, not process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 62.6941 ms
200 MP, 600004112 bytes, peak read 480000, 256px 77.8873 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 222.811 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 111.238 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51566277970](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51566277970) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 10789.6, 10760.1, 11375.8, 11060.6.
Peak working set in MiB for the entire benchmark in that order was 1004.6, 1129.8, 1125.0, 978.5. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.8.6 | Median 0.8.9 | Time change | p95 0.8.6 | p95 0.8.9 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 72.61 | 69.30 | -4.6% | 84.86 | 91.08 |
| JPEG 24 MP progressive | 185.02 | 204.42 | +10.5% | 228.61 | 246.91 |
| JPEG 48 MP baseline | 191.07 | 181.50 | -5.0% | 252.62 | 195.60 |
| PNG 4 MP RGB | 13.72 | 13.14 | -4.2% | 17.20 | 16.26 |
| PNG 12 MP RGBA | 120.64 | 123.40 | +2.3% | 136.44 | 195.12 |
| WebP 4 MP lossless | 16.14 | 16.68 | +3.3% | 19.99 | 22.58 |
| WebP 12 MP lossy | 233.58 | 248.97 | +6.6% | 261.64 | 342.88 |
| HEIC 12 MP 8-bit | 306.62 | 331.37 | +8.1% | 335.58 | 377.74 |
| HEIC 48 MP 10-bit | 1087.03 | 1051.97 | -3.2% | 1154.75 | 1192.86 |
| AVIF 4 MP 8-bit | 273.49 | 283.52 | +3.7% | 342.70 | 358.12 |
| AVIF 12 MP 10-bit | 833.23 | 987.85 | +18.6% | 1141.46 | 1083.91 |
| JPEG XL 12 MP lossy | 325.88 | 171.63 | -47.3% | 406.80 | 214.29 |
| JPEG XL 24 MP lossless | 619.30 | 580.77 | -6.2% | 1000.32 | 619.28 |
| BMP 12 MP | 8.84 | 8.06 | -8.8% | 10.71 | 10.26 |
| BMP 48 MP | 43.96 | 43.97 | +0.0% | 56.11 | 66.84 |
| JPEG 256 px | 23.25 | 27.69 | +19.1% | 28.48 | 32.56 |
| PNG 256 px | 151.13 | 129.48 | -14.3% | 166.79 | 149.89 |
| WebP 256 px | 229.39 | 236.99 | +3.3% | 245.63 | 283.28 |
| HEIC 256 px | 291.78 | 287.40 | -1.5% | 316.36 | 348.52 |
| AVIF 256 px | 281.59 | 309.69 | +10.0% | 307.03 | 354.78 |
| JPEG XL 256 px | 365.69 | 173.08 | -52.7% | 386.37 | 181.98 |
| GIF 256 px | 3.45 | 3.76 | +8.8% | 4.50 | 4.69 |
| Animated WebP 256 px | 21.51 | 21.65 | +0.6% | 28.26 | 27.39 |
| APNG 256 px | 13.96 | 14.57 | +4.4% | 17.62 | 16.45 |
| BMP 256 px | 9.87 | 8.39 | -14.9% | 12.70 | 10.24 |
| GIF 800 x 600 | 35.70 | 31.28 | -12.4% | 38.37 | 36.08 |
| Animated WebP 1080p | 205.88 | 215.93 | +4.9% | 215.77 | 262.16 |
| APNG 1080p | 163.36 | 159.59 | -2.3% | 179.25 | 213.69 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read is one input transfer, not process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 41.1511 ms
200 MP, 600004112 bytes, peak read 480000, 256px 63.0259 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 236.251 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 147.095 ms
Large raster tests passed
```
