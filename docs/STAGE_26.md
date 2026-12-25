# Stage 26 · Classic Photo Viewer UI 1.0.3

[Roadmap](ROADMAP_AFTER_1.0.0.md) · [Previous qualification](STAGE_25.md) · [Format inventory](FORMAT_AUDIT_1.0.0.md)

Windows x64 (AMD64), Windows ARM64 and macOS Apple silicon (arm64) share the same project-owned native C++23 implementation. Independent readers and encoders were used to make and check test cases. They are absent from the shipping viewer, thumbnail handlers and installers.

## 1.0.1 · HEIC and HEIF

* The HEVC sample-track reader follows picture order counts, including wraparound. It can reuse zero-motion references for skipped P and B pictures when the permitted candidates produce the same samples. Weighted P predictions apply scale, rounding, offset and clipping in the source precision. Composition offsets can reorder display frames on a contiguous timeline.
* The local playback checks used seven independently encoded sequences with 46 frames at 250 ms per frame, including fades, repeated frames and two groups of pictures with B frames. Three of those sequences are regression fixtures. They check all four output channels of every pixel, presentation order, delay and end of playback.
* Unsupported motion, residuals, filter modes or incompatible references can still require a poster. The poster path does not require a complete playback timeline. An early check caught a lost poster on C041. The corrected reader again returns 1920×1080 and a thumbnail. C044 still uses a poster. The moving-sequence negative control still rejects unsupported prediction.

## 1.0.2 · AVIF and AV1

* Playback can display read-only prediction planes without duplicating them. Colour overrides apply to the display operation. Film grain and limited-range alpha retain private working data when needed.
* Selected monochrome and 4:2:0 AV1 frames can reach 16 × 1,048,576 pixels. Other layouts retain the 12 × 1,048,576 limit. The decoder counts distinct live reference and output pictures against an aggregate of 36 × 1,048,576 pixels and keeps the cumulative work limit. More demanding streams can still hit these limits.
* A lossless 4096×3200 two-frame monochrome AVIF previously hit the pixel budget. Both 500 ms frames now match every expected BGRA byte. The test runs on all architectures.
* Layered images can retain quarter turns and reflections at the enhanced resolution. In a separate check we added an AVIF rotation and both mirror modes individually to a public 2048×1536 multi-layer image (apple_animals_00_multilayer_grid_lsel). The previous version rejected all three variants. In 1.0.3 all three generated thumbnails and the full-resolution pixels matched the expected permutations of the original. Clean aperture coordinates across spatial scales remain restricted.

## 1.0.3 · JPEG XL and shared colour conversion

* Added resampling for eligible direct modular sRGB frames at 2×, 4× and 8×. The 2× fixture decodes a 7×5 source into a 14×10 image and compares all RGB values to an independent reference with a tolerance of one 8-bit level. The larger factors do not have the same independent fixture coverage. Straight 8-bit RGB and RGBA have a direct packing path.
* Selected full-frame converted XYB references can be retained for composition. Complex patches, extra channels, some encoded references and resampled frames with additional tools still have restrictions.
* AV1 and HEVC now share a row converter for common 4:2:0 and 4:2:2 SDR pictures. It reuses interpolated chroma between adjacent pixels and rounds once. A direct formula checks 384 combinations of row widths, sample alignment, bit depth, matrix and range. HDR colour mapping retains its separate path.

### Known rejections

We replayed all 18 previously rejected files in the 2,736-input compatibility set. All 18 are still rejected. The results below describe observed failures. They do not establish that every rejected input is irreparable.

| Inputs | Findings |
| --- | --- |
| 5 HEIC | A zero-column palette case, three malformed container or item records and a deliberately bit-flipped HEVC stream. The parser retains bounds checks. |
| 9 JPEG XL | Directory, size, prefix, converted reference, split and brand checks failed. An independent JPEG XL reader also failed to obtain the frame count in all nine. This does not prove all nine bitstreams are invalid. |
| 3 GIF and 1 APNG | Three existing GIF regression cases and an APNG declaring zero frames. The animation readers retain their previous outcomes. |

Large images can still use a bounded base layer. Examples include the 200 MP HEIC at 6120×8160 and the 17000×17000 AVIF at 4096×4096. Posters, base layers, previews and partially recovered images count as readable in the compatibility totals.

### Windows installation

The final Default apps dialog offers **Done** by default and an optional **Check again**. The Russian buttons read **Готово** and **Проверить ещё раз**. Closing the dialog leaves the installation and the user's choices in place. The list of other and unverified extensions is collapsed until requested. Setup registers the selected types. Only the user can confirm personal defaults in Windows Settings. Rechecking queries the effective defaults without reopening Settings or writing UserChoice. Native installer tests exercise both languages and both actions.

## Qualification conditions

The reference release is 1.0.0. Hosted runners exercised all three native targets. The results do not cover a physical device lab, every monitor and HDR mode, live Finder or Explorer caching, or display deadlines under real desktop load. Windows installers lack a publisher certificate. The macOS bundle and Quick Look extension have ad hoc signatures. The PKG lacks Developer ID signing and Apple notarization, so Gatekeeper may intervene.

## Verification

The [shared decoder revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/ce034d604be96c0ecaccba0a0b9961aa91032f33942d2e66431fa72db2c8cde8) was tested on macOS and Linux. The [final Windows revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/5c3a4df617370d128f5b37446b7e28040e16c53aaada46aa8731aff5b475d66e) changes only Windows Setup, its tests and CI scheduling. Both Windows suites and Windows source builds were repeated on this revision. The five JUnit reports recorded 863 passing test executions and no skips.

| Platform | Tests | Job |
| --- | ---: | --- |
| Windows x64 (AMD64) | 176 | [Native suite](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51726092533/job/159903963526) |
| Windows ARM64 | 176 | [Native suite](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51726092533/job/159903963856) |
| macOS Apple silicon arm64 | 171 | [Native suite and 100 MP viewer test](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51724360062/job/159898344649) |
| Linux x86-64 and arm64 | 170 each | [x86-64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51724360062/job/159898344648) and [arm64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51724360062/job/159898344178) |

The [Windows source kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51726092485) and the Apple silicon source kit were compiled independently. The [macOS package](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51726174256) uses the verified arm64 application and Quick Look extension. Update selection from 1.0.0 was checked against both Windows installer names and architectures.

The [first AMD64 run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51724360062/job/159898344663) left the temporary staging directory after both verified files had gone. The worker now waits briefly for delete-pending entries to disappear. It can retry disposal of the original, verified directory handle. It never enumerates or removes other entries. The updated integration test retains a shared marker handle for 300 ms after Setup exits and requires the directory to disappear.

### Additional cases

* The 668-file document comparison retained 417 readable documents and 418 thumbnails. No display or thumbnail fingerprint changed. Display results by format were PDF 92/100, AI 69/73, XPS 96/100, DjVu 30/32, EPS 68/100, PS 40/230, CBZ 19/27 and CBR 3/6. These sets include unsupported and invalid files.
* The 536-file layer and painting comparison retained all 533 readable files and thumbnails including 32 previews. The reported display and thumbnail fingerprints matched 1.0.0.
* The public MIFF, MPO and JPS set returned an image and thumbnail for all 109 inputs. Additional generated tests exercised 100 MIFFs, 100 QTIFs and 100 Type 1 CALS files.
* For the 300 WebP playback checks one process exceeded a 90-second harness timeout under concurrent regression load. The remaining 165 cases were run again with a 600-second harness limit. All 300 file hashes and outcomes were verified. The independent frame-by-frame comparison ran separately.
* For 12 public HEIC, 12 AVIF and 12 JPEG XL files we also compared dimensions and full-image and 256 px thumbnail pixel fingerprints between 1.0.0 and 1.0.3. All 36 matched. Corpus line numbers (one-based) were 1897, 1905, 1910, 1929, 1927, 1896, 1898, 1920, 1903, 1904, 1856, 1902, 2021, 1999, 1984, 2016, 1997, 2041, 2031, 1992, 1978, 2068, 1976, 2012, 2107, 2154, 2156, 2157, 2086, 2106, 2120, 2144, 2153, 2128, 2100, 2079 in the [compatibility manifest](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/ce034d604be96c0ecaccba0a0b9961aa91032f33942d2e66431fa72db2c8cde8/tests/compatibility_corpus.jsonl).

These additional checks ran on Linux x86-64. The sets overlap. Some include deliberately invalid or unsupported data. A matching rejection counts toward compatibility, but does not count as an opened file.

| Suite | Result |
| --- | --- |
| General compatibility | The reference outcomes matched on all 2,736 inputs. 2,718 were readable and 18 were known failures. The animation probe visited 12,123 frames. A separate set of 1,002 inputs matched at five thumbnail sizes, with 979 readable including partial images and posters. Another public set retained 257 readable and 16 expected rejections. |
| Professional and scientific | 1,071 inputs produced 1,038 displays and 1,039 thumbnails. All 1,962 specialist comparisons and 1,797 five-size thumbnail comparisons matched 1.0.0. Further coverage included 1,200 specialist pixel cases, 900 scientific and medical cases, 63 JPEG XT base images with thumbnails, 40 JP2 checks and 102 X3F and SRF files. |
| Raster and HDR | 144 JPEG groups, 3,412 exact TIFF matches and 237 malformed TIFF rejections. 2,100 generated rasters checked for display and two thumbnail sizes. JPEG XR suites included 66 linear images. Other checks covered ICC and transfer ramps, EXR B44, B44A, DWAA and DWAB, multipart and deep data, ACES and exchange primaries. |
| Animation | 135 GIF and 100 APNG playback logs matched. Three suites of 100 AVIS sequences and a 72-frame streaming test passed pixel and timing checks. The WebP checks covered 300 animations with 17,403 frames and seven additional YTLR animations with 337 frames. |
| Vectors and motion | 1,689 inputs yielded 1,546 matching readable files and the same 143 known failures. The playback probe visited 76,479 frames. Frame counts, durations and reported image and thumbnail fingerprints matched 1.0.0. |

### Isolated SDR conversion

Linux x86-64, GCC 14.2, release flags, one worker. We converted an already decoded deterministic 1920×1080 4:2:0 raster with identical input planes in each build. The 8-bit input uses BT.601 limited range, 10-bit uses BT.709 full range and 12-bit uses BT.709 limited range. The reduced HEVC output is 480×270 with box filtering. These times include plane validation, output allocation and conversion. They exclude decompression, file I/O and the shell.

Each process used one warm-up and seven timed calls per row. Values are averages of two medians in 1.0.0, 1.0.3, 1.0.3, 1.0.0 order. We used thread CPU milliseconds to reduce scheduling noise during other regression tests. Repeated outputs matched byte for byte within each process and the pixel fingerprints matched between versions. Lower is faster.

| Operation | Bits | 1.0.0 (ms) | 1.0.3 (ms) | Change |
| --- | ---: | ---: | ---: | ---: |
| HEVC | 8 | 85.54 | 36.35 | -57.5% |
| HEVC reduced | 8 | 76.87 | 64.37 | -16.3% |
| AV1 | 8 | 87.89 | 53.22 | -39.4% |
| HEVC | 10 | 83.89 | 49.11 | -41.5% |
| HEVC reduced | 10 | 82.03 | 40.35 | -50.8% |
| AV1 | 10 | 76.66 | 47.67 | -37.8% |
| HEVC | 12 | 77.79 | 44.76 | -42.5% |
| HEVC reduced | 12 | 80.13 | 48.58 | -39.4% |
| AV1 | 12 | 93.68 | 59.05 | -37.0% |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.0.0 → 1.0.3 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 96.61 → 78.40 | 79.06 → 79.71 | 92.37 → 90.42 |
| Windows ARM64 | 66.17 → 59.55 | 54.82 → 55.16 | 57.74 → 58.59 |
| macOS arm64 | 472.16 → 247.83 | 220.79 → 191.69 | 260.25 → 232.73 |

The native 1.0.3 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.90 | 7.90 | 1278.08 |
| Windows ARM64 | 9.38 | 9.42 | 9.42 | 793.823 |
| macOS arm64 | 6.45 | 8.23 | 9.89 | 518.706 |

## Binary sizes

KiB, 1.0.0 → 1.0.3. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6424.0 → 6448.5 | 4375.5 → 4397.0 | 12268.5 → 12316.0 | 457.5 → 457.5 |
| Windows ARM64 | 6000.5 → 6020.5 | 3967.5 → 3985.0 | 11423.5 → 11462.0 | 457.0 → 457.0 |
| macOS arm64 | 5226.5 → 5262.7 | 4675.2 → 4710.7 | 5209.5 → 5231.9 | — |

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.0.0 ports tree at [802f482](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/802f4823cd833529fdacec135cdd73be1a14e8ba722282ea9b8c45b86d644fb9). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.0.0, 1.0.3, 1.0.3, 1.0.0. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.0.3 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 7968.85 → 8309.58 (+4.3%) | 9888.49 → 10079.72 (+1.9%) | 14540.99 → 14192.60 (-2.4%) | 8647.27 → 8937.47 (+3.4%) |
| Windows ARM64 | 12805.78 → 12928.95 (+1.0%) | 13082.86 → 13360.37 (+2.1%) | 22070.66 → 22371.15 (+1.4%) | 13550.96 → 13702.53 (+1.1%) |
| macOS Apple silicon (arm64) | 13228.45 → 15210.26 (+15.0%) | 16656.63 → 15608.99 (-6.3%) | 29839.83 → 25875.56 (-13.3%) | 14649.86 → 16060.57 (+9.6%) |

## Per-case results

### Windows x64 (AMD64)

[Actions run 51726092533](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51726092533) · Intel(R) Xeon(R) Platinum 8370C CPU @ 2.80GHz · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 8580.1, 8956.9, 8918.0, 8714.5.
Peak working set in MiB for the entire benchmark in that order was 584.5, 584.2, 584.0, 583.8. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.0.0 | Median 1.0.3 | Time change | p95 1.0.0 | p95 1.0.3 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 80.28 | 78.82 | -1.8% | 94.39 | 82.57 |
| JPEG 24 MP progressive | 281.55 | 285.52 | +1.4% | 290.40 | 295.21 |
| JPEG 48 MP baseline | 235.97 | 222.53 | -5.7% | 258.37 | 233.53 |
| PNG 4 MP RGB | 23.98 | 25.03 | +4.4% | 28.72 | 25.66 |
| PNG 12 MP RGBA | 94.83 | 96.16 | +1.4% | 100.39 | 100.80 |
| WebP 4 MP lossless | 41.10 | 41.26 | +0.4% | 42.17 | 43.89 |
| WebP 12 MP lossy | 315.94 | 312.89 | -1.0% | 332.92 | 323.37 |
| HEIC 12 MP 8-bit | 379.30 | 327.66 | -13.6% | 385.50 | 344.27 |
| HEIC 48 MP 10-bit | 1454.65 | 1244.08 | -14.5% | 1481.98 | 1293.65 |
| AVIF 4 MP 8-bit | 410.40 | 363.08 | -11.5% | 421.86 | 379.12 |
| AVIF 12 MP 10-bit | 1460.76 | 1287.02 | -11.9% | 1469.57 | 1305.79 |
| JPEG XL 12 MP lossy | 278.94 | 280.30 | +0.5% | 286.97 | 293.35 |
| JPEG XL 24 MP lossless | 1128.33 | 1136.36 | +0.7% | 1136.85 | 1150.95 |
| BMP 12 MP | 15.65 | 16.06 | +2.6% | 16.96 | 16.77 |
| BMP 48 MP | 61.35 | 62.66 | +2.1% | 64.47 | 64.43 |
| JPEG 256 px | 22.84 | 22.70 | -0.6% | 23.03 | 23.11 |
| PNG 256 px | 82.19 | 81.71 | -0.6% | 85.88 | 86.69 |
| WebP 256 px | 331.23 | 324.61 | -2.0% | 333.01 | 338.72 |
| HEIC 256 px | 398.22 | 348.44 | -12.5% | 423.92 | 364.24 |
| AVIF 256 px | 380.69 | 368.39 | -3.2% | 387.75 | 388.74 |
| JPEG XL 256 px | 292.95 | 285.07 | -2.7% | 299.83 | 299.16 |
| GIF 256 px | 4.09 | 4.16 | +1.7% | 4.30 | 4.19 |
| Animated WebP 256 px | 42.68 | 43.13 | +1.1% | 43.98 | 43.57 |
| APNG 256 px | 14.58 | 14.66 | +0.6% | 14.71 | 14.88 |
| BMP 256 px | 15.97 | 15.98 | +0.1% | 16.98 | 16.79 |
| GIF 800 x 600 | 18.23 | 19.47 | +6.8% | 18.34 | 21.83 |
| Animated WebP 1080p | 226.95 | 228.63 | +0.7% | 234.68 | 231.20 |
| APNG 1080p | 95.81 | 95.76 | -0.1% | 99.32 | 102.13 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 100.39 ms
200 MP, 600004112 bytes, peak read 480000, 256px 161.141 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 740.807 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 375.794 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51726092533](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51726092533) · Cobalt 100 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 13558.4, 13714.2, 13690.9, 13543.5.
Peak working set in MiB for the entire benchmark in that order was 591.1, 590.6, 592.1, 588.1. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.0.0 | Median 1.0.3 | Time change | p95 1.0.0 | p95 1.0.3 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 68.11 | 69.09 | +1.4% | 69.57 | 69.76 |
| JPEG 24 MP progressive | 169.68 | 170.64 | +0.6% | 174.20 | 173.53 |
| JPEG 48 MP baseline | 140.58 | 143.93 | +2.4% | 146.42 | 154.31 |
| PNG 4 MP RGB | 9.44 | 9.62 | +1.9% | 9.48 | 9.66 |
| PNG 12 MP RGBA | 72.61 | 72.90 | +0.4% | 73.33 | 73.12 |
| WebP 4 MP lossless | 27.88 | 28.01 | +0.4% | 27.90 | 28.11 |
| WebP 12 MP lossy | 218.75 | 219.05 | +0.1% | 221.72 | 223.28 |
| HEIC 12 MP 8-bit | 278.02 | 258.98 | -6.8% | 278.51 | 260.05 |
| HEIC 48 MP 10-bit | 1048.15 | 971.52 | -7.3% | 1049.97 | 972.50 |
| AVIF 4 MP 8-bit | 263.41 | 259.27 | -1.6% | 264.13 | 259.98 |
| AVIF 12 MP 10-bit | 899.13 | 879.42 | -2.2% | 901.42 | 884.99 |
| JPEG XL 12 MP lossy | 174.80 | 174.79 | -0.0% | 175.27 | 175.37 |
| JPEG XL 24 MP lossless | 450.83 | 451.05 | +0.1% | 459.13 | 453.45 |
| BMP 12 MP | 6.37 | 6.37 | +0.1% | 6.52 | 6.57 |
| BMP 48 MP | 25.90 | 26.19 | +1.2% | 26.82 | 26.68 |
| JPEG 256 px | 20.97 | 21.25 | +1.3% | 21.04 | 21.38 |
| PNG 256 px | 80.28 | 80.73 | +0.6% | 80.37 | 80.87 |
| WebP 256 px | 226.52 | 226.93 | +0.2% | 228.51 | 227.87 |
| HEIC 256 px | 324.28 | 284.64 | -12.2% | 325.04 | 285.58 |
| AVIF 256 px | 273.34 | 265.49 | -2.9% | 273.92 | 265.79 |
| JPEG XL 256 px | 182.67 | 183.14 | +0.3% | 183.35 | 183.75 |
| GIF 256 px | 3.88 | 3.74 | -3.6% | 3.90 | 3.83 |
| Animated WebP 256 px | 30.24 | 31.65 | +4.7% | 32.14 | 32.08 |
| APNG 256 px | 8.90 | 9.76 | +9.6% | 9.27 | 9.83 |
| BMP 256 px | 10.71 | 8.89 | -17.0% | 11.47 | 8.99 |
| GIF 800 x 600 | 21.65 | 20.84 | -3.8% | 24.18 | 21.46 |
| Animated WebP 1080p | 111.03 | 110.70 | -0.3% | 113.24 | 111.32 |
| APNG 1080p | 47.22 | 47.19 | -0.1% | 47.63 | 48.15 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 63.0392 ms
200 MP, 600004112 bytes, peak read 480000, 256px 78.7753 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 227.357 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 114.089 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51724360062](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51724360062) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 14771.7, 15860.1, 16261.0, 14528.0.
Peak working set in MiB for the entire benchmark in that order was 969.2, 1128.0, 1114.2, 1131.9. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.0.0 | Median 1.0.3 | Time change | p95 1.0.0 | p95 1.0.3 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 62.93 | 51.96 | -17.4% | 91.71 | 54.63 |
| JPEG 24 MP progressive | 179.65 | 149.48 | -16.8% | 203.83 | 199.39 |
| JPEG 48 MP baseline | 171.07 | 124.22 | -27.4% | 204.47 | 134.64 |
| PNG 4 MP RGB | 11.11 | 8.55 | -23.1% | 12.43 | 10.62 |
| PNG 12 MP RGBA | 101.54 | 86.95 | -14.4% | 115.79 | 91.86 |
| WebP 4 MP lossless | 14.95 | 14.32 | -4.2% | 20.46 | 16.63 |
| WebP 12 MP lossy | 134.94 | 117.45 | -13.0% | 152.95 | 127.97 |
| HEIC 12 MP 8-bit | 268.72 | 198.62 | -26.1% | 318.89 | 228.77 |
| HEIC 48 MP 10-bit | 942.93 | 823.59 | -12.7% | 1017.33 | 870.48 |
| AVIF 4 MP 8-bit | 220.91 | 251.74 | +14.0% | 234.64 | 275.84 |
| AVIF 12 MP 10-bit | 830.13 | 850.25 | +2.4% | 891.33 | 901.38 |
| JPEG XL 12 MP lossy | 140.71 | 160.04 | +13.7% | 150.28 | 176.98 |
| JPEG XL 24 MP lossless | 526.79 | 537.41 | +2.0% | 595.54 | 608.41 |
| BMP 12 MP | 6.98 | 6.35 | -9.1% | 7.65 | 7.25 |
| BMP 48 MP | 32.79 | 32.21 | -1.8% | 56.77 | 65.56 |
| JPEG 256 px | 21.10 | 20.05 | -5.0% | 22.28 | 25.99 |
| PNG 256 px | 96.57 | 104.91 | +8.6% | 116.68 | 110.47 |
| WebP 256 px | 135.07 | 142.59 | +5.6% | 146.54 | 151.35 |
| HEIC 256 px | 250.33 | 259.08 | +3.5% | 264.46 | 292.98 |
| AVIF 256 px | 243.27 | 281.97 | +15.9% | 267.40 | 336.40 |
| JPEG XL 256 px | 142.47 | 154.25 | +8.3% | 153.58 | 205.05 |
| GIF 256 px | 2.30 | 2.80 | +22.0% | 2.81 | 3.04 |
| Animated WebP 256 px | 16.80 | 20.42 | +21.6% | 18.99 | 23.63 |
| APNG 256 px | 12.03 | 11.35 | -5.6% | 13.51 | 11.97 |
| BMP 256 px | 6.86 | 6.35 | -7.4% | 16.11 | 6.79 |
| GIF 800 x 600 | 14.38 | 18.56 | +29.1% | 21.50 | 27.62 |
| Animated WebP 1080p | 60.91 | 70.34 | +15.5% | 70.98 | 76.42 |
| APNG 1080p | 54.89 | 54.80 | -0.2% | 60.68 | 64.58 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 29.7268 ms
200 MP, 600004112 bytes, peak read 480000, 256px 38.6331 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 134.155 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 78.317 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The first macOS run showed a higher Overall score with lower thumbnail and animation scores. A [second runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51728057038) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.0.3, 1.0.0, 1.0.0, 1.0.3 order were 17483.9, 16432.4, 15688.7, 17268.5. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 14987.54 → 16468.79 (+9.9%) | 15681.20 → 16160.33 (+3.1%) | 28606.52 → 28695.49 (+0.3%) | 16060.55 → 17376.20 (+8.2%) |

| Case | Median 1.0.0 | Median 1.0.3 | Time change | p95 1.0.0 | p95 1.0.3 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 58.48 | 56.61 | -3.2% | 62.38 | 66.01 |
| JPEG 24 MP progressive | 166.98 | 149.32 | -10.6% | 190.10 | 165.83 |
| JPEG 48 MP baseline | 124.62 | 126.14 | +1.2% | 147.94 | 163.43 |
| PNG 4 MP RGB | 8.25 | 6.47 | -21.6% | 19.61 | 8.88 |
| PNG 12 MP RGBA | 91.38 | 89.94 | -1.6% | 103.46 | 120.01 |
| WebP 4 MP lossless | 15.54 | 14.06 | -9.6% | 18.46 | 18.56 |
| WebP 12 MP lossy | 127.71 | 127.37 | -0.3% | 137.51 | 137.07 |
| HEIC 12 MP 8-bit | 250.41 | 200.29 | -20.0% | 305.72 | 212.57 |
| HEIC 48 MP 10-bit | 972.22 | 799.51 | -17.8% | 1036.04 | 848.01 |
| AVIF 4 MP 8-bit | 236.48 | 205.00 | -13.3% | 259.15 | 264.07 |
| AVIF 12 MP 10-bit | 861.36 | 733.25 | -14.9% | 888.19 | 756.23 |
| JPEG XL 12 MP lossy | 138.68 | 123.53 | -10.9% | 169.63 | 130.02 |
| JPEG XL 24 MP lossless | 482.86 | 504.16 | +4.4% | 606.43 | 525.02 |
| BMP 12 MP | 3.67 | 4.26 | +16.0% | 5.03 | 5.47 |
| BMP 48 MP | 14.28 | 14.36 | +0.5% | 14.81 | 16.37 |
| JPEG 256 px | 20.15 | 22.58 | +12.1% | 23.79 | 27.46 |
| PNG 256 px | 107.84 | 110.92 | +2.9% | 118.91 | 132.03 |
| WebP 256 px | 135.76 | 124.03 | -8.6% | 149.84 | 129.19 |
| HEIC 256 px | 281.09 | 208.14 | -26.0% | 435.61 | 226.46 |
| AVIF 256 px | 248.40 | 234.70 | -5.5% | 258.76 | 268.64 |
| JPEG XL 256 px | 142.78 | 142.83 | +0.0% | 152.12 | 148.47 |
| GIF 256 px | 2.47 | 2.57 | +4.1% | 3.22 | 2.81 |
| Animated WebP 256 px | 18.16 | 16.66 | -8.3% | 21.12 | 22.40 |
| APNG 256 px | 10.98 | 11.54 | +5.1% | 12.38 | 13.07 |
| BMP 256 px | 7.80 | 8.05 | +3.2% | 10.13 | 9.41 |
| GIF 800 x 600 | 15.49 | 14.52 | -6.2% | 18.39 | 16.57 |
| Animated WebP 1080p | 65.89 | 64.89 | -1.5% | 68.94 | 82.26 |
| APNG 1080p | 51.04 | 54.80 | +7.4% | 55.10 | 64.21 |

Both Apple silicon comparisons showed a higher Overall score. Thumbnail and animation scores dropped on the first runner and increased on the second. JPEG XL 24 MP lossless took longer on both. On a separate Apple silicon runner we interleaved 1.0.0 and 1.0.3 by input. Geometric mean warm-file time changed by -0.6% for photos and -2.1% for thumbnails (summed times -3.9% and -5.2%). Lower times are better. All 50 thumbnail combinations matched byte for byte. Results vary with format, machine and host load.

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51724360101) on a separate Apple silicon machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.0.0, 1.0.3, 1.0.3, 1.0.0 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.0.0 sum (ms) | 1.0.3 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 3072.18 | 2952.34 | -0.6% |
| 96 px | 10 | 807.32 | 776.66 | -2.0% |
| 128 px | 10 | 821.04 | 781.40 | -2.1% |
| 256 px | 10 | 841.38 | 801.52 | -1.8% |
| 512 px | 10 | 875.97 | 837.62 | -0.8% |
| 1024 px | 10 | 941.72 | 865.89 | -3.7% |
| All thumbnails | 50 | 4287.43 | 4063.09 | -2.1% |

Maximum individual process peak RSS in execution order (MiB) was 383.9, 383.6, 383.4, 384.7. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.0.0 → 1.0.3 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 44.17 → 44.55 | 16.50 → 16.44 | 16.45 → 17.15 | 16.86 → 16.80 | 26.48 → 27.02 | 46.22 → 47.54 |
| JPEG 24 MP progressive | 137.96 → 136.16 | — | — | — | — | — |
| JPEG 48 MP baseline | 103.09 → 104.97 | — | — | — | — | — |
| PNG 4 MP RGB | 6.13 → 6.09 | — | — | — | — | — |
| PNG 12 MP RGBA | 86.56 → 88.42 | 80.97 → 82.68 | 90.24 → 85.45 | 93.43 → 89.72 | 100.37 → 100.24 | 108.57 → 111.57 |
| WebP 4 MP lossless | 12.51 → 12.56 | — | — | — | — | — |
| WebP 12 MP lossy | 114.30 → 114.43 | 113.46 → 122.00 | 119.99 → 116.90 | 119.45 → 118.21 | 117.36 → 121.05 | 121.25 → 120.32 |
| HEIC 12 MP 8-bit | 206.24 → 190.42 | 223.96 → 195.76 | 221.45 → 192.29 | 230.75 → 195.80 | 239.79 → 202.29 | 252.75 → 198.37 |
| HEIC 48 MP 10-bit | 786.24 → 695.26 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 186.52 → 211.87 | 215.00 → 209.08 | 212.05 → 210.88 | 215.87 → 219.43 | 224.02 → 213.59 | 230.88 → 206.69 |
| AVIF 12 MP 10-bit | 712.17 → 701.22 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 131.32 → 134.14 | 126.77 → 120.47 | 128.86 → 126.10 | 129.49 → 125.66 | 128.13 → 131.92 | 137.23 → 136.64 |
| JPEG XL 24 MP lossless | 469.26 → 434.64 | — | — | — | — | — |
| GIF 800 x 600 | — | 2.18 → 2.01 | 2.13 → 2.00 | 2.86 → 2.91 | 2.64 → 2.45 | 1.65 → 1.54 |
| Animated WebP 1080p | — | 14.87 → 14.30 | 15.27 → 15.85 | 15.52 → 15.48 | 16.55 → 17.88 | 18.04 → 18.39 |
| APNG 1080p | — | 8.71 → 8.93 | 9.00 → 9.19 | 10.00 → 10.34 | 10.78 → 10.86 | 12.21 → 12.10 |
| BMP 12 MP | 13.64 → 13.45 | 4.88 → 5.00 | 5.59 → 5.59 | 7.15 → 7.19 | 9.85 → 10.32 | 12.93 → 12.73 |
| BMP 48 MP | 62.07 → 64.16 | — | — | — | — | — |

The comparison used the release decoders. Individual timings depend on host load.
