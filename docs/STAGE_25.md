# Stage 25 · Classic Photo Viewer UI 1.0.0

## 0.9.9 · Audit and hot paths

The [format matrix](FORMAT_AUDIT_1.0.0.md) covers every registered suffix, the available public sample inventory and a [snapshot of six published format lists](FORMAT_SOURCES_1.0.0.json). The registry contains 222 distinct suffixes. The inventory falls short of the long-term corpus target. No new decoder is claimed solely because another viewer advertises an extension.

* Windows previously listed JIF, JFI, MPO, HIF and AVIFS under Supported images but omitted them in the corresponding family filters. The family groups now include all registered suffixes. A regression check covers their union, the two explicit extra patterns and the final NULs.
* JPEG and lossy WebP now share a centred 2:1 chroma expansion kernel. On AMD64 it processes eight chroma samples at a time with SSE2. On ARM64 the NEON implementation writes interleaved sample pairs. Vertical and horizontal weights keep full intermediate precision until the final shift. The edge path handles single samples, odd tails and cropped rows without reading padding. Existing JPEG narrow-plane handling stays in place.
* The streaming zlib path used by PNG now stores a contiguous run of scanlines. Completed rows are available as match history. At compaction it retains the last 32 KiB. Short repeating matches can double the valid prefix on each copy. The decoder keeps its distance, total output, row length and checksum checks. Relative to one row plus a 32 KiB history ring, the new buffer can use up to 32 KiB more to reduce copying. It is capped by the actual output length.
* The thumbnail pipeline reduces large oriented sources in storage order, using the existing exact box integration. It applies EXIF rotation or mirroring to the reduced result. The extra bitmap is limited to 1 MiB and used only when the output is less than one quarter of the source pixel count. At larger output sizes the direct path remains in use.
* The shipping application, codecs and thumbnail handlers remain project-owned native C++23. No runtime dependencies on third-party image readers, external processes or downloaded models have been introduced. Test orchestration and independent references stay outside the delivered application.

## 1.0.0 · Qualification

The reference is the 0.9.8 release. All release targets were built on hosted native runners. There was no physical-device lab, signing identity or notarization service available for this run. The macOS bundle and Quick Look extension have ad hoc signatures. The installer lacks Developer ID signing and Apple notarization, so Gatekeeper may intervene. No Windows publisher certificate was used.

The tests cover decoded pixels, internal frame timings, view and thumbnail results, cancellation, setup and update selection. They cannot certify every camera, every monitor, hardware HDR behaviour, actual Finder cache latency or screen presentation deadlines. The target millisecond values in the roadmap are goals for fixed hardware. The paired results below show actual variation on the hosts used here.

## Verification

The [release code](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/802f4823cd833529fdacec135cdd73be1a14e8ba722282ea9b8c45b86d644fb9) is shared across the selected runs. Later workflow edits schedule the same product code on separate hosts. All 858 test executions in these five JUnit reports passed with no skips. The combined workflow reports a queue timeout for its macos-latest job. The separate macOS 15 run completed the Apple silicon checks.

| Platform | Tests | Job |
| --- | ---: | --- |
| Windows x64 (AMD64) | 175 | [Native suite](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51612026360/job/159526394496) |
| Windows ARM64 | 175 | [Native suite](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51612026360/job/159526394983) |
| macOS Apple silicon arm64 | 170 | [Native suite and 100 MP viewer test](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51613632100/job/159531799764) |
| Linux x86-64 and arm64 | 169 each | [x86-64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51612026360/job/159526394936) and [arm64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51612026360/job/159526395168) |

The [Windows source kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51612026305) and the Apple silicon source kit were compiled independently. The [macOS package](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51616269039) uses the verified arm64 application and Quick Look extension. Update selection from 0.9.8 was checked against both Windows installer names and architectures.

### Additional cases

* The [109 public stills](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/802f4823cd833529fdacec135cdd73be1a14e8ba722282ea9b8c45b86d644fb9/tests/stage24_corpus.jsonl) included 102 MIFFs, six MPOs and one JPS. Every first image and thumbnail was available. Four MPOs contained a valid second picture. In two others the offsets were invalid and only the first picture was usable.
* In generated fixtures, 100 MIFFs and 100 QTIFs matched their source or the native decoder on the extracted payload. Another 100 Type 1 CALS files matched both their source and GDAL. A separate CALS writer inverted bilevel data relative to its inputs. The viewer agreed with the independent reader on the inspected sample.
* The 668-file document comparison retained 417 readable documents and 418 thumbnails. No display or thumbnail fingerprint changed. Display results by format were PDF 92/100, AI 69/73, XPS 96/100, DjVu 30/32, EPS 68/100, PS 40/230, CBZ 19/27 and CBR 3/6. These sets include unsupported and invalid files.

These additional checks ran on Linux x86-64. The sets overlap. Some include deliberately invalid or unsupported data. A matching rejection counts toward compatibility, but does not count as an opened file.

| Suite | Result |
| --- | --- |
| General compatibility | The reference outcomes matched on all 2,736 inputs. 2,718 were readable and 18 were known failures. The animation probe visited 12,123 frames. A separate set of 1,002 inputs matched at five thumbnail sizes, with 979 readable including partial images and posters. Another public set retained 257 readable and 16 expected rejections. |
| Layers and painting | All 536 files retained their display and thumbnail outcomes and reported pixel fingerprints, including the same three failures. |
| Professional and scientific | 1,071 inputs produced 1,038 displays and 1,039 thumbnails. All 1,962 specialist comparisons and 1,797 five-size thumbnail comparisons matched 0.9.8. Further coverage included 1,200 specialist pixel cases, 900 scientific and medical cases, 63 JPEG XT base images with thumbnails, 40 JP2 checks and 102 X3F and SRF files. |
| Raster and HDR | 144 JPEG groups, 3,412 exact TIFF matches and 237 malformed TIFF rejections. 2,100 generated rasters checked for display and two thumbnail sizes. JPEG XR suites included 66 linear images. Other checks covered ICC and transfer ramps, EXR B44, B44A, DWAA and DWAB, multipart and deep data, ACES and exchange primaries. |
| Animation | 135 GIF and 100 APNG playback logs matched. Three suites of 100 AVIS sequences and a 72-frame streaming test passed pixel and timing checks. The WebP checks covered 300 animations with 17,403 frames and seven additional YTLR animations with 337 frames. |
| Vectors and motion | 1,689 inputs yielded 1,546 matching readable files and the same 143 known failures. The playback probe visited 76,479 frames. Frame counts, durations and reported image and thumbnail fingerprints matched 0.9.8. |

### Cost of resizing an oriented photo

This isolated Linux x86-64 comparison used the 0.9.8 and 1.0.0 thumbnail implementations with the same supporting code, compiled with GCC 14.2 at -O3 on an AMD EPYC 9V74 host. The input was a generated, already decoded 4000×3000 opaque BGRA bitmap. Each execution made one untimed thumbnail and seven timed thumbnails per case. The table gives the mean of two medians per version in 0.9.8, 1.0.0, 1.0.0, 0.9.8 order. Each output matched the reference bytes. The host was also running regression checks. These times isolate scaling and orientation and exclude file reading, decoding and shell overhead.

| EXIF | Long edge (px) | 0.9.8 (ms) | 1.0.0 (ms) |
| --- | ---: | ---: | ---: |
| 6 · rotate 90° clockwise | 96 | 14.97 | 5.55 |
| 6 · rotate 90° clockwise | 128 | 36.74 | 5.17 |
| 6 · rotate 90° clockwise | 256 | 17.94 | 8.53 |
| 6 · rotate 90° clockwise | 512 | 30.40 | 19.38 |
| 2 · mirror horizontally | 96 | 11.36 | 5.76 |
| 2 · mirror horizontally | 128 | 38.05 | 5.54 |
| 2 · mirror horizontally | 256 | 17.56 | 7.43 |
| 2 · mirror horizontally | 512 | 27.82 | 12.14 |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 0.9.8 → 1.0.0 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 93.34 → 87.81 | 84.83 → 86.57 | 96.15 → 89.87 |
| Windows ARM64 | 61.17 → 50.38 | 49.63 → 49.48 | 102.05 → 53.77 |
| macOS arm64 | 422.79 → 177.31 | 205.66 → 149.55 | 245.05 → 248.66 |

The native 1.0.0 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.87 | 7.91 | 7.91 | 1018.28 |
| Windows ARM64 | 9.38 | 9.43 | 9.43 | 777.764 |
| macOS arm64 | 9.23 | 10.03 | 10.03 | 483.452 |

## Binary sizes

KiB, 0.9.8 → 1.0.0. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6422.5 → 6424.0 | 4374.5 → 4375.5 | 12266.0 → 12268.5 | 457.5 → 457.5 |
| Windows ARM64 | 5999.0 → 6000.5 | 3966.0 → 3967.5 | 11420.5 → 11423.5 | 457.0 → 457.0 |
| macOS arm64 | 5510.6 → 5226.5 | 4958.8 → 4675.2 | 5327.3 → 5209.5 | — |

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 0.9.8 ports tree at [b33f9f0](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/b33f9f006d6026cc7c6ab8cc6e72421903fe5d95438e84f3816534d65b80d4f5). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 0.9.8, 1.0.0, 1.0.0, 0.9.8. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.0.0 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 8826.47 → 9287.04 (+5.2%) | 10038.91 → 11044.14 (+10.0%) | 17985.25 → 17798.43 (-1.0%) | 9600.24 → 10084.46 (+5.0%) |
| Windows ARM64 | 12649.72 → 12904.32 (+2.0%) | 12755.62 → 13403.74 (+5.1%) | 22469.58 → 22909.75 (+2.0%) | 13408.43 → 13718.69 (+2.3%) |
| macOS Apple silicon (arm64) | 13933.40 → 12832.90 (-7.9%) | 15227.62 → 14042.14 (-7.8%) | 26119.17 → 25654.11 (-1.8%) | 14953.56 → 13869.25 (-7.3%) |

## Per-case results

### Windows x64 (AMD64)

[Actions run 51612026360](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51612026360) · AMD EPYC 7763 64-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2

Individual Overall scores in execution order were 9411.5, 10065.5, 10103.4, 9789.0.
Peak working set in MiB for the entire benchmark in that order was 584.5, 583.8, 583.9, 583.9. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.9.8 | Median 1.0.0 | Time change | p95 0.9.8 | p95 1.0.0 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 80.96 | 75.98 | -6.2% | 88.15 | 78.07 |
| JPEG 24 MP progressive | 248.21 | 241.89 | -2.5% | 266.55 | 262.41 |
| JPEG 48 MP baseline | 229.53 | 196.71 | -14.3% | 241.58 | 201.99 |
| PNG 4 MP RGB | 20.83 | 20.36 | -2.2% | 23.69 | 20.53 |
| PNG 12 MP RGBA | 80.90 | 80.03 | -1.1% | 84.38 | 84.28 |
| WebP 4 MP lossless | 35.62 | 35.41 | -0.6% | 35.92 | 37.19 |
| WebP 12 MP lossy | 359.04 | 326.26 | -9.1% | 362.46 | 331.01 |
| HEIC 12 MP 8-bit | 402.64 | 360.73 | -10.4% | 407.46 | 366.79 |
| HEIC 48 MP 10-bit | 1535.35 | 1374.97 | -10.4% | 1546.88 | 1386.71 |
| AVIF 4 MP 8-bit | 373.18 | 370.56 | -0.7% | 382.88 | 376.44 |
| AVIF 12 MP 10-bit | 1279.24 | 1282.43 | +0.2% | 1291.00 | 1293.91 |
| JPEG XL 12 MP lossy | 240.81 | 238.78 | -0.8% | 249.21 | 246.52 |
| JPEG XL 24 MP lossless | 806.96 | 813.07 | +0.8% | 827.25 | 825.02 |
| BMP 12 MP | 7.86 | 7.83 | -0.4% | 8.32 | 7.90 |
| BMP 48 MP | 31.73 | 30.85 | -2.8% | 32.95 | 31.37 |
| JPEG 256 px | 23.91 | 23.61 | -1.2% | 24.00 | 26.39 |
| PNG 256 px | 116.38 | 72.41 | -37.8% | 120.05 | 72.62 |
| WebP 256 px | 367.91 | 331.43 | -9.9% | 379.44 | 334.69 |
| HEIC 256 px | 400.60 | 385.29 | -3.8% | 414.99 | 408.66 |
| AVIF 256 px | 376.02 | 377.47 | +0.4% | 384.85 | 381.28 |
| JPEG XL 256 px | 243.49 | 250.53 | +2.9% | 247.22 | 259.99 |
| GIF 256 px | 3.95 | 3.81 | -3.5% | 5.11 | 4.02 |
| Animated WebP 256 px | 33.65 | 33.76 | +0.3% | 34.02 | 34.58 |
| APNG 256 px | 14.59 | 11.00 | -24.6% | 14.73 | 11.29 |
| BMP 256 px | 13.35 | 12.72 | -4.7% | 13.49 | 12.96 |
| GIF 800 x 600 | 16.80 | 17.11 | +1.8% | 16.99 | 18.62 |
| Animated WebP 1080p | 175.86 | 179.81 | +2.2% | 186.79 | 190.25 |
| APNG 1080p | 70.89 | 70.28 | -0.9% | 73.29 | 73.26 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 100.823 ms
200 MP, 600004112 bytes, peak read 480000, 256px 134.506 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 597.544 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 298.738 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51612026360](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51612026360) · Cobalt 100 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 13422.2, 13707.6, 13729.8, 13394.6.
Peak working set in MiB for the entire benchmark in that order was 586.7, 588.8, 589.3, 588.4. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.9.8 | Median 1.0.0 | Time change | p95 0.9.8 | p95 1.0.0 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 71.68 | 67.68 | -5.6% | 72.97 | 68.09 |
| JPEG 24 MP progressive | 169.68 | 169.19 | -0.3% | 171.02 | 170.71 |
| JPEG 48 MP baseline | 154.16 | 137.99 | -10.5% | 155.22 | 138.94 |
| PNG 4 MP RGB | 9.29 | 9.38 | +1.0% | 9.38 | 9.46 |
| PNG 12 MP RGBA | 71.04 | 71.03 | -0.0% | 71.53 | 72.55 |
| WebP 4 MP lossless | 27.90 | 27.99 | +0.3% | 28.17 | 28.13 |
| WebP 12 MP lossy | 229.73 | 217.97 | -5.1% | 232.86 | 218.63 |
| HEIC 12 MP 8-bit | 278.99 | 276.94 | -0.7% | 281.94 | 278.06 |
| HEIC 48 MP 10-bit | 1049.67 | 1047.36 | -0.2% | 1051.76 | 1052.88 |
| AVIF 4 MP 8-bit | 261.16 | 262.41 | +0.5% | 261.52 | 263.20 |
| AVIF 12 MP 10-bit | 895.57 | 898.10 | +0.3% | 896.63 | 903.12 |
| JPEG XL 12 MP lossy | 175.65 | 174.41 | -0.7% | 177.33 | 175.62 |
| JPEG XL 24 MP lossless | 447.63 | 448.32 | +0.2% | 476.20 | 449.32 |
| BMP 12 MP | 6.57 | 6.09 | -7.2% | 6.67 | 6.21 |
| BMP 48 MP | 26.14 | 25.60 | -2.1% | 26.65 | 25.99 |
| JPEG 256 px | 21.22 | 21.11 | -0.5% | 21.30 | 21.19 |
| PNG 256 px | 97.64 | 80.08 | -18.0% | 97.78 | 80.25 |
| WebP 256 px | 237.03 | 225.24 | -5.0% | 239.23 | 225.83 |
| HEIC 256 px | 325.32 | 321.93 | -1.0% | 328.32 | 322.25 |
| AVIF 256 px | 270.36 | 271.39 | +0.4% | 270.79 | 272.86 |
| JPEG XL 256 px | 185.58 | 182.35 | -1.7% | 189.38 | 183.00 |
| GIF 256 px | 3.72 | 3.67 | -1.4% | 3.87 | 3.70 |
| Animated WebP 256 px | 31.91 | 31.48 | -1.3% | 32.00 | 31.59 |
| APNG 256 px | 11.37 | 9.63 | -15.3% | 11.74 | 9.69 |
| BMP 256 px | 8.14 | 7.94 | -2.5% | 8.73 | 8.42 |
| GIF 800 x 600 | 22.20 | 20.41 | -8.0% | 22.89 | 20.66 |
| Animated WebP 1080p | 109.83 | 109.81 | -0.0% | 110.16 | 110.21 |
| APNG 1080p | 44.23 | 45.21 | +2.2% | 45.83 | 46.07 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 63.1299 ms
200 MP, 600004112 bytes, peak read 480000, 256px 79.2018 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 229.171 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 113.832 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51613632100](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51613632100) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 15434.0, 13931.7, 13806.8, 14473.1.
Peak working set in MiB for the entire benchmark in that order was 977.8, 1118.3, 1131.0, 1125.6. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.9.8 | Median 1.0.0 | Time change | p95 0.9.8 | p95 1.0.0 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 64.36 | 66.82 | +3.8% | 72.94 | 90.61 |
| JPEG 24 MP progressive | 190.32 | 205.68 | +8.1% | 204.43 | 219.48 |
| JPEG 48 MP baseline | 158.22 | 153.15 | -3.2% | 196.42 | 196.56 |
| PNG 4 MP RGB | 8.90 | 10.50 | +18.0% | 9.74 | 11.03 |
| PNG 12 MP RGBA | 84.62 | 90.99 | +7.5% | 94.26 | 101.49 |
| WebP 4 MP lossless | 12.69 | 13.49 | +6.3% | 19.25 | 19.78 |
| WebP 12 MP lossy | 169.67 | 149.77 | -11.7% | 186.94 | 162.76 |
| HEIC 12 MP 8-bit | 261.50 | 286.76 | +9.7% | 314.52 | 318.79 |
| HEIC 48 MP 10-bit | 908.01 | 1001.87 | +10.3% | 963.88 | 1074.32 |
| AVIF 4 MP 8-bit | 247.87 | 261.39 | +5.5% | 265.17 | 290.89 |
| AVIF 12 MP 10-bit | 821.94 | 906.29 | +10.3% | 877.80 | 991.08 |
| JPEG XL 12 MP lossy | 134.11 | 153.56 | +14.5% | 146.30 | 200.22 |
| JPEG XL 24 MP lossless | 502.33 | 588.63 | +17.2% | 573.71 | 617.64 |
| BMP 12 MP | 5.55 | 8.12 | +46.2% | 6.59 | 8.89 |
| BMP 48 MP | 24.83 | 33.80 | +36.1% | 59.87 | 74.01 |
| JPEG 256 px | 19.58 | 22.68 | +15.8% | 20.88 | 27.11 |
| PNG 256 px | 105.44 | 109.70 | +4.0% | 126.05 | 119.85 |
| WebP 256 px | 161.48 | 152.93 | -5.3% | 168.47 | 209.87 |
| HEIC 256 px | 259.69 | 281.72 | +8.5% | 284.06 | 305.15 |
| AVIF 256 px | 247.65 | 274.22 | +10.7% | 256.50 | 322.33 |
| JPEG XL 256 px | 141.37 | 165.30 | +16.9% | 161.65 | 197.01 |
| GIF 256 px | 2.77 | 4.38 | +58.1% | 3.21 | 7.31 |
| Animated WebP 256 px | 18.07 | 17.83 | -1.3% | 19.94 | 24.49 |
| APNG 256 px | 13.34 | 11.67 | -12.5% | 15.83 | 15.48 |
| BMP 256 px | 7.72 | 8.16 | +5.6% | 8.42 | 9.46 |
| GIF 800 x 600 | 15.32 | 15.27 | -0.3% | 18.95 | 16.83 |
| Animated WebP 1080p | 69.24 | 70.82 | +2.3% | 75.83 | 75.14 |
| APNG 1080p | 65.67 | 67.42 | +2.7% | 69.55 | 80.54 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 32.3494 ms
200 MP, 600004112 bytes, peak read 480000, 256px 41.2979 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 145.549 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 71.7989 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The first macOS run showed a lower score even for unchanged paths such as BMP. A [second runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51618879621) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.0.0, 0.9.8, 0.9.8, 1.0.0 order were 14131.0, 13345.0, 12773.1, 14669.7. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 12338.83 → 13460.39 (+9.1%) | 13540.88 → 14268.06 (+5.4%) | 19891.97 → 24956.36 (+25.5%) | 13059.03 → 14400.33 (+10.3%) |

| Case | Median 0.9.8 | Median 1.0.0 | Time change | p95 0.9.8 | p95 1.0.0 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 81.72 | 61.36 | -24.9% | 88.93 | 83.34 |
| JPEG 24 MP progressive | 191.13 | 177.74 | -7.0% | 224.50 | 203.19 |
| JPEG 48 MP baseline | 169.33 | 153.02 | -9.6% | 177.27 | 179.42 |
| PNG 4 MP RGB | 10.13 | 8.58 | -15.3% | 10.45 | 10.02 |
| PNG 12 MP RGBA | 100.14 | 98.71 | -1.4% | 110.09 | 112.08 |
| WebP 4 MP lossless | 16.89 | 18.56 | +9.9% | 21.07 | 21.35 |
| WebP 12 MP lossy | 200.35 | 134.14 | -33.0% | 223.90 | 154.59 |
| HEIC 12 MP 8-bit | 287.78 | 295.06 | +2.5% | 355.38 | 331.75 |
| HEIC 48 MP 10-bit | 1161.66 | 1081.07 | -6.9% | 1269.79 | 1166.54 |
| AVIF 4 MP 8-bit | 279.25 | 266.78 | -4.5% | 343.30 | 389.64 |
| AVIF 12 MP 10-bit | 959.48 | 911.50 | -5.0% | 1017.10 | 1014.39 |
| JPEG XL 12 MP lossy | 146.37 | 138.93 | -5.1% | 156.34 | 172.82 |
| JPEG XL 24 MP lossless | 598.61 | 675.24 | +12.8% | 676.65 | 799.65 |
| BMP 12 MP | 5.42 | 4.30 | -20.7% | 6.95 | 5.12 |
| BMP 48 MP | 14.10 | 15.38 | +9.1% | 15.33 | 18.31 |
| JPEG 256 px | 26.95 | 21.77 | -19.2% | 30.84 | 23.62 |
| PNG 256 px | 124.37 | 118.26 | -4.9% | 133.26 | 129.01 |
| WebP 256 px | 171.51 | 143.00 | -16.6% | 178.45 | 159.00 |
| HEIC 256 px | 328.73 | 277.93 | -15.5% | 363.40 | 316.34 |
| AVIF 256 px | 282.99 | 269.25 | -4.9% | 311.47 | 289.54 |
| JPEG XL 256 px | 153.90 | 147.42 | -4.2% | 168.22 | 162.88 |
| GIF 256 px | 2.44 | 2.90 | +18.9% | 3.22 | 4.67 |
| Animated WebP 256 px | 18.96 | 19.24 | +1.5% | 23.62 | 22.47 |
| APNG 256 px | 13.23 | 13.01 | -1.6% | 16.14 | 15.37 |
| BMP 256 px | 9.68 | 10.07 | +4.0% | 10.79 | 11.81 |
| GIF 800 x 600 | 21.02 | 17.27 | -17.9% | 25.91 | 19.60 |
| Animated WebP 1080p | 114.80 | 75.22 | -34.5% | 165.86 | 86.89 |
| APNG 1080p | 66.29 | 60.50 | -8.7% | 72.03 | 69.61 |

On macOS, the separate warm-file test showed geometric mean time changes of +0.2% for photos and +1.5% for thumbnails (summed times +7.0% and +2.6%). Repeating with the two versions interleaved per input gave -2.9% for photos and +1.4% for thumbnails (summed times -1.4% and -1.9%). Lower times are better. The two Apple silicon CPV-2 runs disagree on direction. They do not establish a consistent overall speedup. Results depend on format and host load. All 50 thumbnail combinations matched byte for byte in both comparisons.

## macOS file reads and Quick Look

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51611224704) on a separate Apple silicon machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 0.9.8, 1.0.0, 1.0.0, 0.9.8 order. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 0.9.8 sum (ms) | 1.0.0 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 3247.61 | 3475.31 | +0.2% |
| 96 px | 10 | 866.23 | 897.74 | +3.7% |
| 128 px | 10 | 902.90 | 870.82 | -6.9% |
| 256 px | 10 | 894.70 | 924.05 | +4.1% |
| 512 px | 10 | 961.04 | 1010.23 | +4.7% |
| 1024 px | 10 | 990.35 | 1031.80 | +2.2% |
| All thumbnails | 50 | 4615.22 | 4734.63 | +1.5% |

Process peak RSS in execution order (MiB) was 969.3, 913.1, 877.4, 1013.7. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 0.9.8 → 1.0.0 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 63.15 → 47.75 | 17.10 → 16.61 | 18.75 → 16.29 | 17.39 → 18.58 | 33.58 → 27.50 | 63.54 → 49.95 |
| JPEG 24 MP progressive | 157.48 → 161.47 | — | — | — | — | — |
| JPEG 48 MP baseline | 153.21 → 136.60 | — | — | — | — | — |
| PNG 4 MP RGB | 6.63 → 6.47 | — | — | — | — | — |
| PNG 12 MP RGBA | 93.93 → 85.59 | 94.41 → 81.53 | 106.66 → 87.29 | 112.63 → 87.66 | 119.50 → 95.08 | 127.76 → 100.64 |
| WebP 4 MP lossless | 12.85 → 12.38 | — | — | — | — | — |
| WebP 12 MP lossy | 146.47 → 126.75 | 155.98 → 146.12 | 149.14 → 118.34 | 159.68 → 120.83 | 150.63 → 124.91 | 163.33 → 126.16 |
| HEIC 12 MP 8-bit | 231.73 → 212.55 | 240.14 → 229.05 | 250.08 → 234.21 | 227.90 → 249.32 | 250.73 → 281.84 | 231.06 → 264.50 |
| HEIC 48 MP 10-bit | 813.24 → 897.29 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 195.45 → 212.38 | 193.22 → 248.92 | 206.97 → 241.87 | 205.79 → 255.88 | 223.69 → 272.76 | 215.23 → 281.60 |
| AVIF 12 MP 10-bit | 695.70 → 775.94 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 128.38 → 169.46 | 132.86 → 139.50 | 135.47 → 138.51 | 131.84 → 145.91 | 141.01 → 162.89 | 142.71 → 157.94 |
| JPEG XL 24 MP lossless | 468.15 → 551.09 | — | — | — | — | — |
| GIF 800 x 600 | — | 2.86 → 3.63 | 2.95 → 2.33 | 2.53 → 2.70 | 2.75 → 4.53 | 1.69 → 2.10 |
| Animated WebP 1080p | — | 14.26 → 18.23 | 16.32 → 14.92 | 16.59 → 21.82 | 16.59 → 17.53 | 18.62 → 18.99 |
| APNG 1080p | — | 10.16 → 8.93 | 9.40 → 9.44 | 11.50 → 10.91 | 12.29 → 12.33 | 14.18 → 12.04 |
| BMP 12 MP | 15.96 → 17.73 | 5.25 → 5.24 | 7.17 → 7.62 | 8.82 → 10.44 | 10.27 → 10.87 | 12.23 → 17.87 |
| BMP 48 MP | 65.27 → 61.88 | — | — | — | — | — |

The file comparison used the [performance build](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/fbd6ba4de200315e946ca31de78fb83f9fb6564d8def98f1d0f48f79fda92374). The subsequent dialog changes affect Windows only. The geometric mean gives each case equal weight. Summed time gives higher weight to large images. Neither predicts a gain on every file.

## Repeat on Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51616247704) on a separate Apple silicon machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 0.9.8, 1.0.0, 1.0.0, 0.9.8 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 0.9.8 sum (ms) | 1.0.0 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 2709.75 | 2672.93 | -2.9% |
| 96 px | 10 | 733.70 | 714.35 | +3.3% |
| 128 px | 10 | 739.20 | 742.37 | +0.7% |
| 256 px | 10 | 753.14 | 737.74 | +4.1% |
| 512 px | 10 | 792.12 | 763.06 | +0.5% |
| 1024 px | 10 | 831.29 | 819.44 | -1.7% |
| All thumbnails | 50 | 3849.46 | 3776.97 | +1.4% |

Maximum individual process peak RSS in execution order (MiB) was 383.6, 383.8, 384.1, 383.1. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 0.9.8 → 1.0.0 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 47.44 → 42.38 | 15.88 → 15.67 | 15.79 → 15.52 | 16.94 → 16.24 | 25.88 → 24.84 | 47.24 → 46.28 |
| JPEG 24 MP progressive | 125.06 → 124.83 | — | — | — | — | — |
| JPEG 48 MP baseline | 109.48 → 93.41 | — | — | — | — | — |
| PNG 4 MP RGB | 5.71 → 5.24 | — | — | — | — | — |
| PNG 12 MP RGBA | 78.36 → 75.18 | 80.67 → 71.66 | 80.53 → 75.15 | 83.63 → 80.33 | 91.73 → 85.89 | 102.39 → 93.57 |
| WebP 4 MP lossless | 11.29 → 11.81 | — | — | — | — | — |
| WebP 12 MP lossy | 114.52 → 100.43 | 115.98 → 105.18 | 117.21 → 104.14 | 119.30 → 102.79 | 122.61 → 107.55 | 124.52 → 110.21 |
| HEIC 12 MP 8-bit | 182.71 → 177.53 | 203.74 → 201.18 | 197.49 → 220.83 | 205.21 → 205.10 | 212.17 → 205.72 | 209.89 → 210.26 |
| HEIC 48 MP 10-bit | 690.97 → 698.36 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 180.50 → 179.68 | 178.53 → 178.78 | 188.28 → 184.54 | 182.20 → 186.68 | 188.86 → 183.12 | 186.38 → 197.21 |
| AVIF 12 MP 10-bit | 602.86 → 590.08 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 107.99 → 109.55 | 111.89 → 112.49 | 111.74 → 112.75 | 115.07 → 113.48 | 115.65 → 118.59 | 118.30 → 120.90 |
| JPEG XL 24 MP lossless | 387.30 → 397.74 | — | — | — | — | — |
| GIF 800 x 600 | — | 1.75 → 2.27 | 1.74 → 1.77 | 1.87 → 2.79 | 2.03 → 2.35 | 1.47 → 1.66 |
| Animated WebP 1080p | — | 13.04 → 13.18 | 12.92 → 13.51 | 14.21 → 14.11 | 14.46 → 14.62 | 15.90 → 16.19 |
| APNG 1080p | — | 8.02 → 8.97 | 8.09 → 8.21 | 8.89 → 8.80 | 9.58 → 9.94 | 11.19 → 11.58 |
| BMP 12 MP | 11.94 → 12.47 | 4.18 → 4.98 | 5.42 → 5.97 | 5.81 → 7.42 | 9.15 → 10.44 | 14.02 → 11.57 |
| BMP 48 MP | 53.60 → 54.23 | — | — | — | — | — |

The second comparison used the release decoders. Both sets are retained to show machine-to-machine variation.
