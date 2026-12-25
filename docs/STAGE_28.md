# Stage 28 · Classic Photo Viewer UI 1.0.9

[Release and sources](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.0.9) · [Roadmap](ROADMAP_AFTER_1.0.0.md) · [Previous comparison](STAGE_27.md)

Windows x64 (AMD64), Windows ARM64 and macOS Apple silicon (arm64) share the same C++23 playback, rendering and thumbnail code. All changes to the application use project-owned code. No system decoder, browser renderer, network fetch, new library or runtime asset pack is involved. External tools used for independent checks are restricted to testing.

## 1.0.7 · Damaged streams and compositing

- For a truncated first GIF frame the display path can preserve the available leading pixels even before the first complete row. The opaque indexed path copies validated palette entries directly.
- APNG retries a failed display decode sequentially to isolate the damaged tail. WebP can keep a verified prefix when a later compressed frame fails inside a structurally valid animation. Recovered sequences play once. Strict decoding continues to report errors. The viewer cannot recover missing pixels or guarantee playback past a bad frame in a large streamed animation.
- Consecutive APNG PREVIOUS frames with identical bounds reuse the saved rectangle. OVER still restores the correct background. The WebP compositor handles runs of four transparent or opaque pixels together and retains exact per-channel blending for mixed blocks.

## 1.0.8 · SVG and motion graphics

- SVG and SVGZ gained CSS colour names, HSL, hue rotation, lighting, local clip references, paint inheritance and support for more patterns and marker colours. Passive links can contain graphics. The renderer never follows them. A visible child can override inherited hidden visibility. An ancestor with display set to none still suppresses its whole subtree.
- The renderer respects finite animation endpoints, including frozen values. Playback reuses parsed geometry. During Lottie holds the player compares up to 256 KiB of exact drawing commands. An exact match lets it advance the timeline while keeping the current surface. A changed command causes a fresh render. The fast path retains no extra bitmap. Lottie, dotLottie and TGS share improved spatial Bézier interpolation, remapped composition time, isolated opacity, alpha and luminance track mattes with both polarities.
- The SVG subset still excludes scripts, arbitrary external resources and foreign content. It has limits on filter graphs, CSS, fonts, geometry and work per image. Animation expressions, all effects and every Lottie layer type are outside current coverage.

## 1.0.9 · Playback on the three platforms

- The Windows and macOS viewer front ends share the same scheduling rule. Small timer errors no longer accumulate over successive frames. After a substantial stall the clock resets to avoid a burst of late frames. APNG and supported scene formats retain fractional timing until the platform timer is armed. Actual presentation still depends on the operating system and rendering cost.
- The ANI parser accepts matching duplicate headers and rejects conflicting values. MNG can retain a displayable prefix before unsupported operations. Complex object composition remains limited. Thumbnail extraction validates the selected frame independently of later animation data.

## Regression coverage

[Native builds and test logs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51747435673) · [Apple silicon tests and packaging](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51749458972) · [Independent Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51747435594) · [Qualification sources](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/303cabfe7783e1adf25287eadca9a04998be9907113c70776379b003cc92c207)

All 873 test executions passed with zero skips. Windows AMD64 and Windows ARM64 ran 178 each, macOS arm64 ran 173, and the two Linux architectures ran 172 each. The initial Apple silicon job timed out in the runner queue. A separate [Mac qualification run](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/9982404e55a87a0eef8d464ebbe088ffcc9df0d4a0972eb90b30a94a982bb78c) used the identical application and tests. The only difference was a comment in the workflow. Each build ran its full registered test set. Added coverage includes a short first GIF scanline, a damaged APNG tail and a corrupt WebP frame inside a valid directory. Rendering tests exercise held Lottie frames against uncached draws across a loop, all four track matte modes, spatial interpolation, visibility in SVG, terminal animation samples, APNG disposal and recovery after a timer stall.

The independent readers and encoders used to produce reference data run only in the offline test environment. The compatibility replay checked the size and SHA-256 of 2,736 different inputs (35,712,662,275 bytes). The 2,718 readable results include 25 partial images, five base layers and two posters. Eighteen known rejections remain.

- Nine JPEG XL and five HEIC cases remain outside current decoding coverage.
- One APNG has no IDAT payload. Of three GIFs, one has no usable palette and frame descriptor, one supplies only LZW clear codes, and one contains repeated Unicode replacement sequences in the binary data. No verified first image could be recovered. These files remain negative tests.

The offline suites ran throughout the stage. The final optimisation affects Lottie playback, isolated groups and SVG compositing. The full vector and motion corpus ran again after that change. The raster results refer to the same raster implementation. The test matrix covers hosted machines. Physical high-refresh displays, every driver and interactive installation on end-user hardware were not tested.

These additional checks ran on Linux x86-64. The sets overlap. Some include deliberately invalid or unsupported data. A matching rejection counts toward compatibility, but does not count as an opened file.

| Suite | Result |
| --- | --- |
| General compatibility | The reference outcomes matched on all 2,736 inputs. 2,718 were readable and 18 were known failures. The animation probe visited 12,123 frames. A separate set of 1,002 inputs matched at five thumbnail sizes, with 979 readable including partial images and posters. Another public set retained 257 readable and 16 expected rejections. |
| Professional and scientific | 1,071 inputs produced 1,038 displays and 1,039 thumbnails. All 1,962 specialist comparisons and 1,797 five-size thumbnail comparisons matched 1.0.6. Further coverage included 1,200 specialist pixel cases, 900 scientific and medical cases, 63 JPEG XT base images with thumbnails, 40 JP2 checks and 102 X3F and SRF files. |
| Raster and HDR | 144 JPEG groups, 3,412 exact TIFF matches and 237 malformed TIFF rejections. 2,100 generated rasters checked for display and two thumbnail sizes. JPEG XR suites included 66 linear images. Other checks covered ICC and transfer ramps, EXR B44, B44A, DWAA and DWAB, multipart and deep data, ACES and exchange primaries. |
| Animation | 135 GIF and 100 APNG playback logs matched. Three suites of 100 AVIS sequences and a 72-frame streaming test passed pixel and timing checks. The WebP checks covered 300 animations with 17,403 frames and seven additional YTLR animations with 337 frames. |
| Documents and layered art | 668 documents retained 417 displays and 418 thumbnails. 536 layered files retained 501 full results and 32 previews. Recorded pixels and outcomes matched the reference. |
| Additional formats | 109 public historical files, 100 MIFF and 100 QTIF cases, and 100 CALS Type 1 round trips. The CALS comparison uses the reference palette's black and white polarity. Twelve HEIC, twelve AVIF and twelve JPEG XL pairs retained their image and thumbnail fingerprints. |
| Vectors and motion | 1,689 files. 1,573 opened with thumbnails, up from 1,546. No previously readable file was lost. The player visited 76,479 frames across 368 sequences. |

### Vectors and playback

The [offline corpus manifest](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/303cabfe7783e1adf25287eadca9a04998be9907113c70776379b003cc92c207/tests/p59_vector_corpus.jsonl) identifies the inputs. Their file digests were checked again. The native player was exercised through the complete first play of supported scene sequences. The probe checks frame index, positive delays and total duration. The static SVG pass checks first-image and thumbnail decoding. Separate tests exercise SVG motion.

- The SVG set increased from 994 to 1,021 readable files out of 1,100. All previous readable SVG and SVGZ inputs retained both fingerprints. The 20 additional SVG and seven additional SVGZ files had non-empty image data and nonzero alpha at 32, 64, 128, 256 and 512 px thumbnail requests. Offline comparison with librsvg showed differences in lighting, filters, text and the treatment of the CSS background and SVG solid colours. Opening a file does not imply browser-level fidelity.
- Seven Lottie inputs initially exceeded the work budget with isolated layers. The final renderer reuses cleared buffers, blends only touched rectangles and computes the first local blur over the source bounds with an outer margin covering all three passes. The work and live-layer limits remain in force. The test suite exercises overlapping siblings and compares cropped and full blur at four settings. Frame counts and total durations matched the reference. The new animation renderer changed 71 first-frame fingerprints and 79 thumbnail fingerprints in the JSON, dotLottie and TGS sets. Ten sequences changed their count of distinct consecutive frames. Two previously static sequences showed motion. No previously moving sequence became static. These comparisons describe the changes. There is no independent pixel reference for every Lottie asset.
- Of the remaining unsupported inputs, 50 are SVG, 29 SVGZ, 22 EMF, 10 WMF, two MNG and one each ANI, JSON and TGS. The TGS file has no layers and the JSON file requires an external image. No external content was loaded.

## Animation and thumbnail rendering

Mean of two medians in microseconds for 1.0.6 → 1.0.9. Lower times are better. Each process discarded a warm-up, then recorded nine samples. The same C++ benchmark was compiled against both versions and run in old, new, new, old order. Every case checked its pixel fingerprint outside the timer. All four runs on each platform agreed for every case.

The GIF case draws a 1280 × 720 opaque palette frame. APNG repeatedly draws a full-size SOURCE patch with PREVIOUS disposal. WebP draws a base and a patch with runs of transparent, opaque and intermediate alpha. These three cases exercise the canvas with data already in memory. The Lottie hold case advances a 512 × 512 timeline with identical layer commands. It represents a pause within a sequence and gives an upper bound on savings from avoiding a redraw. The SVG case advances a 512 × 512 animation with 16 translated curves and a fixed position to keep the pixels repeatable. The last column parses and renders a 128 px thumbnail of the same SVG. Disk I/O and entropy decoding are outside this test.

| Platform | GIF | APNG | WebP | Lottie hold | SVG | SVG thumbnail |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 801.8 → 519.4 (-35.2%) | 262.9 → 92.2 (-64.9%) | 1909.5 → 408.9 (-78.6%) | 262.4 → 4.8 (-98.2%) | 1064.7 → 1004.0 (-5.7%) | 180.0 → 177.7 (-1.3%) |
| Windows ARM64 | 2415.3 → 2304.1 (-4.6%) | 380.8 → 115.7 (-69.6%) | 1013.1 → 460.0 (-54.6%) | 30.7 → 2.8 (-91.0%) | 750.8 → 707.4 (-5.8%) | 183.6 → 174.3 (-5.0%) |
| macOS Apple silicon (arm64) | 2648.7 → 1769.6 (-33.2%) | 690.5 → 139.2 (-79.8%) | 1270.8 → 448.8 (-64.7%) | 93.3 → 13.7 (-85.3%) | 1016.5 → 1004.6 (-1.2%) | 123.2 → 132.7 (+7.7%) |

## Motion in real files

The Linux x86-64 comparison selected all TGS, Lottie and dotLottie entries in the prior vector log with more than ten reported changes, at most 120 frames and a recorded first-image time below 4 ms. This focuses on short animated files. It excludes long holds and complex, slow-to-start compositions. The test measured child CPU time for a complete invocation, including process launch, file reading, the thumbnail, opening and one sequential pass at original resolution. Each build used the same compiler on this host. Each file ran six times per build, in three groups of four, reversing the order in the second group. Runners can be affected by load.

The totals sum the per-file medians in seconds. The last column is the median relative time change across files. Expensive clips have more influence on the total. Some scenes now render mattes, opacity and curved motion that the reference missed.

| Format | Files | Frames | 1.0.6 (s) | 1.0.9 (s) | Total change | Median file change |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Lottie | 28 | 2347 | 2.361 | 2.756 | +16.7% | -8.3% |
| dotLottie | 3 | 241 | 0.526 | 0.615 | +17.0% | +16.8% |
| TGS | 20 | 1068 | 1.911 | 2.021 | +5.7% | +3.2% |
| All | 51 | 3656 | 4.798 | 5.392 | +12.4% | -1.1% |

For these 3,656 frames, the final sequential player matched the current uncached frame renderer, including dimensions, byte values and frame timing. The same frame bytes were compared with a build using the full blur extent. This checks the optimisation independently of the rendering changes since 1.0.6.

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.0.6 → 1.0.9 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 67.74 → 61.53 | 63.21 → 62.68 | 64.69 → 68.46 |
| Windows ARM64 | 48.15 → 38.33 | 38.71 → 37.56 | 48.27 → 39.32 |
| macOS arm64 | 937.03 → 487.63 | 502.33 → 384.51 | 677.65 → 766.13 |

The native 1.0.9 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.89 | 7.89 | 834.434 |
| Windows ARM64 | 9.38 | 9.42 | 9.42 | 668.703 |
| macOS arm64 | 6.33 | 6.33 | 6.33 | 681.359 |

## Binary sizes

KiB, 1.0.6 → 1.0.9. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6472.0 → 6512.0 | 4421.0 → 4459.5 | 12363.5 → 12442.0 | 457.5 → 457.5 |
| Windows ARM64 | 6041.5 → 6070.0 | 4006.5 → 4034.5 | 11504.5 → 11561.0 | 457.0 → 457.0 |
| macOS arm64 | 5583.0 → 5621.2 | 5030.6 → 5068.6 | 5377.9 → 5411.4 | — |

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.0.6 ports tree at [d02ac8c](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/d02ac8c0211d8232bf4ed91e8e8943da52bd9b62dba7deb2e2e9de70d7b7fa95). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.0.6, 1.0.9, 1.0.9, 1.0.6. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.0.9 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 11346.01 → 11584.07 (+2.1%) | 13805.84 → 13811.08 (+0.0%) | 21260.54 → 22686.15 (+6.7%) | 12320.23 → 12609.10 (+2.3%) |
| Windows ARM64 | 14811.95 → 14994.91 (+1.2%) | 15812.22 → 15870.47 (+0.4%) | 24298.81 → 24655.33 (+1.5%) | 15665.59 → 15849.09 (+1.2%) |
| macOS Apple silicon (arm64) | 14222.67 → 14443.85 (+1.6%) | 14843.41 → 14530.66 (-2.1%) | 25630.64 → 26112.35 (+1.9%) | 15141.89 → 15333.43 (+1.3%) |

## Per-case results

### Windows x64 (AMD64)

[Actions run 51747435673](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51747435673) · AMD EPYC 9V74 80-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 12038.4, 12675.9, 12542.3, 12602.1.
Peak working set in MiB for the entire benchmark in that order was 584.5, 584.0, 583.3, 584.2. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.0.6 | Median 1.0.9 | Time change | p95 1.0.6 | p95 1.0.9 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 55.02 | 55.48 | +0.8% | 60.58 | 60.10 |
| JPEG 24 MP progressive | 205.16 | 205.63 | +0.2% | 212.88 | 216.57 |
| JPEG 48 MP baseline | 148.57 | 147.99 | -0.4% | 157.74 | 149.44 |
| PNG 4 MP RGB | 20.39 | 20.34 | -0.3% | 22.37 | 20.47 |
| PNG 12 MP RGBA | 71.88 | 71.63 | -0.3% | 72.51 | 75.10 |
| WebP 4 MP lossless | 28.28 | 28.36 | +0.3% | 28.57 | 29.21 |
| WebP 12 MP lossy | 293.07 | 272.06 | -7.2% | 304.73 | 277.81 |
| HEIC 12 MP 8-bit | 267.53 | 244.57 | -8.6% | 270.09 | 250.40 |
| HEIC 48 MP 10-bit | 1015.04 | 934.75 | -7.9% | 1021.09 | 944.35 |
| AVIF 4 MP 8-bit | 283.23 | 282.87 | -0.1% | 287.47 | 290.26 |
| AVIF 12 MP 10-bit | 966.18 | 962.39 | -0.4% | 969.61 | 969.95 |
| JPEG XL 12 MP lossy | 186.60 | 185.96 | -0.3% | 192.93 | 195.76 |
| JPEG XL 24 MP lossless | 668.87 | 657.14 | -1.8% | 680.25 | 671.09 |
| BMP 12 MP | 8.11 | 8.00 | -1.4% | 8.68 | 8.22 |
| BMP 48 MP | 30.43 | 30.60 | +0.6% | 30.82 | 30.87 |
| JPEG 256 px | 18.71 | 18.70 | -0.0% | 19.73 | 18.80 |
| PNG 256 px | 62.78 | 62.64 | -0.2% | 64.74 | 63.08 |
| WebP 256 px | 274.58 | 276.01 | +0.5% | 281.74 | 279.96 |
| HEIC 256 px | 251.16 | 255.91 | +1.9% | 257.31 | 264.86 |
| AVIF 256 px | 287.66 | 287.12 | -0.2% | 290.21 | 292.78 |
| JPEG XL 256 px | 191.48 | 192.33 | +0.4% | 208.57 | 194.94 |
| GIF 256 px | 2.93 | 2.93 | +0.1% | 3.07 | 2.98 |
| Animated WebP 256 px | 28.16 | 28.48 | +1.2% | 28.43 | 29.97 |
| APNG 256 px | 10.69 | 10.28 | -3.8% | 12.11 | 10.39 |
| BMP 256 px | 10.12 | 10.12 | -0.0% | 10.25 | 10.32 |
| GIF 800 x 600 | 13.29 | 10.78 | -18.9% | 14.50 | 11.03 |
| Animated WebP 1080p | 143.82 | 147.31 | +2.4% | 147.73 | 151.46 |
| APNG 1080p | 66.34 | 65.77 | -0.9% | 68.50 | 68.14 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 71.22 ms
200 MP, 600004112 bytes, peak read 480000, 256px 106 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 477.819 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 238.381 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51747435673](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51747435673) · Cobalt 200 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 15697.2, 15803.7, 15894.4, 15634.0.
Peak working set in MiB for the entire benchmark in that order was 593.2, 591.5, 591.1, 589.9. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.0.6 | Median 1.0.9 | Time change | p95 1.0.6 | p95 1.0.9 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 64.04 | 64.53 | +0.8% | 64.37 | 64.99 |
| JPEG 24 MP progressive | 148.84 | 150.09 | +0.8% | 150.56 | 151.34 |
| JPEG 48 MP baseline | 127.66 | 128.36 | +0.5% | 129.32 | 129.83 |
| PNG 4 MP RGB | 9.01 | 8.93 | -0.9% | 9.10 | 9.28 |
| PNG 12 MP RGBA | 65.36 | 65.40 | +0.1% | 66.13 | 66.31 |
| WebP 4 MP lossless | 26.88 | 26.80 | -0.3% | 27.12 | 26.87 |
| WebP 12 MP lossy | 175.33 | 175.83 | +0.3% | 176.76 | 177.90 |
| HEIC 12 MP 8-bit | 231.15 | 220.31 | -4.7% | 231.94 | 225.60 |
| HEIC 48 MP 10-bit | 864.43 | 833.45 | -3.6% | 879.88 | 838.58 |
| AVIF 4 MP 8-bit | 208.80 | 206.37 | -1.2% | 209.44 | 206.82 |
| AVIF 12 MP 10-bit | 710.27 | 707.38 | -0.4% | 713.57 | 707.83 |
| JPEG XL 12 MP lossy | 139.56 | 138.50 | -0.8% | 140.86 | 138.90 |
| JPEG XL 24 MP lossless | 380.21 | 379.72 | -0.1% | 383.79 | 384.21 |
| BMP 12 MP | 4.75 | 4.75 | -0.0% | 5.61 | 5.31 |
| BMP 48 MP | 22.20 | 19.43 | -12.5% | 27.41 | 21.00 |
| JPEG 256 px | 18.55 | 18.46 | -0.5% | 18.64 | 18.52 |
| PNG 256 px | 69.83 | 69.23 | -0.9% | 70.02 | 69.49 |
| WebP 256 px | 181.54 | 183.64 | +1.2% | 182.18 | 185.22 |
| HEIC 256 px | 257.94 | 244.10 | -5.4% | 258.69 | 245.55 |
| AVIF 256 px | 213.94 | 214.11 | +0.1% | 214.50 | 214.62 |
| JPEG XL 256 px | 146.42 | 145.95 | -0.3% | 149.60 | 171.11 |
| GIF 256 px | 3.56 | 3.46 | -2.8% | 3.62 | 3.49 |
| Animated WebP 256 px | 26.65 | 26.85 | +0.7% | 26.89 | 27.03 |
| APNG 256 px | 8.60 | 8.62 | +0.3% | 8.73 | 8.63 |
| BMP 256 px | 6.63 | 6.92 | +4.4% | 6.97 | 7.11 |
| GIF 800 x 600 | 19.53 | 18.97 | -2.9% | 20.27 | 19.15 |
| Animated WebP 1080p | 95.25 | 95.31 | +0.1% | 95.65 | 95.83 |
| APNG 1080p | 45.66 | 44.97 | -1.5% | 46.84 | 46.23 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 55.0356 ms
200 MP, 600004112 bytes, peak read 480000, 256px 63.2365 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 180.836 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 90.3393 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51749458972](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51749458972) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 15506.5, 15191.1, 15475.8, 14777.2.
Peak working set in MiB for the entire benchmark in that order was 1107.6, 1112.9, 1097.1, 1112.9. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.0.6 | Median 1.0.9 | Time change | p95 1.0.6 | p95 1.0.9 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 64.22 | 59.50 | -7.4% | 71.62 | 71.61 |
| JPEG 24 MP progressive | 171.52 | 180.82 | +5.4% | 188.50 | 198.34 |
| JPEG 48 MP baseline | 128.02 | 135.11 | +5.5% | 141.43 | 143.59 |
| PNG 4 MP RGB | 8.51 | 9.22 | +8.3% | 9.74 | 10.07 |
| PNG 12 MP RGBA | 98.88 | 98.59 | -0.3% | 107.17 | 103.51 |
| WebP 4 MP lossless | 15.13 | 15.59 | +3.0% | 18.25 | 21.33 |
| WebP 12 MP lossy | 157.62 | 125.23 | -20.5% | 165.56 | 141.86 |
| HEIC 12 MP 8-bit | 247.12 | 229.73 | -7.0% | 276.42 | 258.97 |
| HEIC 48 MP 10-bit | 916.09 | 935.99 | +2.2% | 1040.19 | 1016.46 |
| AVIF 4 MP 8-bit | 255.72 | 250.16 | -2.2% | 320.58 | 334.59 |
| AVIF 12 MP 10-bit | 866.43 | 874.89 | +1.0% | 1037.43 | 963.17 |
| JPEG XL 12 MP lossy | 140.81 | 143.53 | +1.9% | 149.94 | 187.29 |
| JPEG XL 24 MP lossless | 588.34 | 558.27 | -5.1% | 843.08 | 583.68 |
| BMP 12 MP | 5.25 | 4.06 | -22.6% | 5.87 | 6.73 |
| BMP 48 MP | 15.22 | 14.36 | -5.7% | 16.69 | 17.94 |
| JPEG 256 px | 22.92 | 22.01 | -3.9% | 25.91 | 25.21 |
| PNG 256 px | 115.75 | 113.55 | -1.9% | 130.85 | 141.42 |
| WebP 256 px | 146.32 | 149.23 | +2.0% | 152.96 | 181.46 |
| HEIC 256 px | 243.97 | 251.41 | +3.0% | 275.94 | 293.73 |
| AVIF 256 px | 260.89 | 268.95 | +3.1% | 303.21 | 299.98 |
| JPEG XL 256 px | 147.59 | 141.67 | -4.0% | 169.17 | 157.41 |
| GIF 256 px | 2.69 | 3.74 | +38.9% | 3.41 | 4.98 |
| Animated WebP 256 px | 19.91 | 18.13 | -8.9% | 24.51 | 25.64 |
| APNG 256 px | 10.91 | 11.99 | +9.8% | 15.64 | 14.22 |
| BMP 256 px | 9.19 | 8.32 | -9.5% | 10.89 | 9.03 |
| GIF 800 x 600 | 15.50 | 15.17 | -2.1% | 19.23 | 16.98 |
| Animated WebP 1080p | 76.60 | 79.53 | +3.8% | 83.97 | 87.18 |
| APNG 1080p | 61.56 | 57.00 | -7.4% | 67.74 | 66.44 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 37.7811 ms
200 MP, 600004112 bytes, peak read 480000, 256px 47.8429 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 190.853 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 97.5755 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The [same Apple silicon runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51749458972) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.0.9, 1.0.6, 1.0.6, 1.0.9 order were 16900.8, 18501.9, 18537.9, 20220.0. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 17032.03 → 17923.17 (+5.2%) | 20255.71 → 16484.09 (-18.6%) | 33100.89 → 27799.26 (-16.0%) | 18519.93 → 18560.43 (+0.2%) |

| Case | Median 1.0.6 | Median 1.0.9 | Time change | p95 1.0.6 | p95 1.0.9 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 56.14 | 48.04 | -14.4% | 65.78 | 55.22 |
| JPEG 24 MP progressive | 148.43 | 131.54 | -11.4% | 159.61 | 136.73 |
| JPEG 48 MP baseline | 108.32 | 96.96 | -10.5% | 120.43 | 107.22 |
| PNG 4 MP RGB | 7.14 | 6.66 | -6.8% | 17.25 | 6.83 |
| PNG 12 MP RGBA | 84.28 | 81.45 | -3.4% | 89.09 | 88.36 |
| WebP 4 MP lossless | 13.06 | 12.75 | -2.4% | 14.49 | 14.84 |
| WebP 12 MP lossy | 119.30 | 109.60 | -8.1% | 138.26 | 114.80 |
| HEIC 12 MP 8-bit | 216.04 | 182.58 | -15.5% | 256.40 | 195.40 |
| HEIC 48 MP 10-bit | 724.25 | 838.55 | +15.8% | 812.55 | 958.45 |
| AVIF 4 MP 8-bit | 222.11 | 212.40 | -4.4% | 288.02 | 249.97 |
| AVIF 12 MP 10-bit | 742.62 | 684.97 | -7.8% | 833.54 | 809.00 |
| JPEG XL 12 MP lossy | 126.59 | 118.38 | -6.5% | 150.97 | 127.32 |
| JPEG XL 24 MP lossless | 468.30 | 534.54 | +14.1% | 544.22 | 691.70 |
| BMP 12 MP | 3.52 | 3.43 | -2.7% | 4.14 | 4.24 |
| BMP 48 MP | 11.09 | 14.72 | +32.7% | 13.80 | 17.13 |
| JPEG 256 px | 17.21 | 21.76 | +26.4% | 17.66 | 25.88 |
| PNG 256 px | 88.78 | 101.47 | +14.3% | 95.52 | 108.25 |
| WebP 256 px | 107.16 | 123.48 | +15.2% | 125.75 | 147.49 |
| HEIC 256 px | 190.39 | 233.10 | +22.4% | 204.09 | 251.09 |
| AVIF 256 px | 198.64 | 246.83 | +24.3% | 210.12 | 269.62 |
| JPEG XL 256 px | 111.37 | 148.33 | +33.2% | 120.55 | 159.07 |
| GIF 256 px | 1.78 | 2.35 | +32.5% | 2.26 | 3.77 |
| Animated WebP 256 px | 14.13 | 18.08 | +28.0% | 14.99 | 24.03 |
| APNG 256 px | 9.06 | 12.06 | +33.2% | 10.05 | 14.46 |
| BMP 256 px | 5.61 | 7.85 | +40.0% | 7.31 | 10.59 |
| GIF 800 x 600 | 13.34 | 15.80 | +18.5% | 14.21 | 18.94 |
| Animated WebP 1080p | 55.18 | 71.87 | +30.3% | 56.33 | 76.89 |
| APNG 1080p | 45.72 | 53.18 | +16.3% | 60.06 | 60.33 |

## Interpreting the measurements

The Windows Overall scores improved by 2.3% on AMD64 and 1.2% on ARM64. The strongest rendering gains were in repeated APNG disposal, mixed-alpha WebP and unchanged Lottie frames. Real scenes with additional opacity and matte work can take longer. On the virtual Apple M1 the Overall changes were +1.3% and +0.2%. The thumbnail scores fell by 2.1% and 18.6%. Animation changed by +1.9% and −16.0%. The focused SVG thumbnail took 7.7% longer. These are measured slowdowns. The repeat also varied on unchanged codecs, including HEIC, AVIF and JPEG XL. The measurements cannot separate host variability from changes in the viewer. Warm-file time on macOS changed by +1.0% for photos and +1.0% for thumbnails (summed times +1.7% and -1.2%) in the first pass and +4.6% for photos and +2.8% for thumbnails (summed times -2.7% and +1.8%) in the reverse pass. Negative changes indicate a shorter wait. The initial file test preceded the final SVG and Lottie changes. All 50 thumbnail cases matched byte for byte in both comparisons.

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51742903103) on a separate Apple silicon machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.0.6, 1.0.9, 1.0.9, 1.0.6 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.0.6 sum (ms) | 1.0.9 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 3401.50 | 3459.62 | +1.0% |
| 96 px | 10 | 882.22 | 886.05 | +2.5% |
| 128 px | 10 | 916.66 | 907.52 | +0.7% |
| 256 px | 10 | 962.83 | 893.64 | -3.8% |
| 512 px | 10 | 966.08 | 969.49 | +1.8% |
| 1024 px | 10 | 1029.89 | 1043.37 | +4.1% |
| All thumbnails | 50 | 4757.67 | 4700.09 | +1.0% |

Maximum individual process peak RSS in execution order (MiB) was 381.7, 381.8, 383.0, 381.7. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.0.6 → 1.0.9 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 72.47 → 78.37 | 21.40 → 22.00 | 23.35 → 26.74 | 25.79 → 19.24 | 34.78 → 40.51 | 71.93 → 78.27 |
| JPEG 24 MP progressive | 181.78 → 201.52 | — | — | — | — | — |
| JPEG 48 MP baseline | 132.26 → 148.85 | — | — | — | — | — |
| PNG 4 MP RGB | 7.47 → 6.55 | — | — | — | — | — |
| PNG 12 MP RGBA | 96.65 → 109.39 | 93.54 → 96.20 | 103.14 → 102.31 | 113.82 → 112.90 | 119.14 → 121.84 | 128.67 → 132.29 |
| WebP 4 MP lossless | 12.63 → 12.49 | — | — | — | — | — |
| WebP 12 MP lossy | 118.74 → 132.92 | 132.37 → 138.06 | 135.69 → 148.30 | 134.66 → 147.08 | 148.93 → 148.58 | 155.82 → 144.26 |
| HEIC 12 MP 8-bit | 229.86 → 201.72 | 253.06 → 217.44 | 257.05 → 218.82 | 268.66 → 225.52 | 226.41 → 211.17 | 246.79 → 251.15 |
| HEIC 48 MP 10-bit | 870.19 → 877.10 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 241.21 → 217.20 | 226.18 → 253.63 | 233.95 → 249.97 | 257.21 → 220.84 | 260.28 → 253.49 | 250.69 → 239.46 |
| AVIF 12 MP 10-bit | 789.16 → 798.98 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 121.99 → 123.06 | 124.48 → 126.25 | 129.48 → 127.27 | 125.15 → 128.68 | 133.78 → 151.05 | 129.27 → 146.50 |
| JPEG XL 24 MP lossless | 484.83 → 509.90 | — | — | — | — | — |
| GIF 800 x 600 | — | 1.96 → 2.12 | 2.09 → 1.89 | 2.21 → 2.13 | 2.65 → 2.58 | 1.62 → 1.51 |
| Animated WebP 1080p | — | 13.29 → 14.29 | 15.27 → 15.15 | 14.99 → 15.79 | 16.21 → 15.57 | 19.04 → 18.35 |
| APNG 1080p | — | 9.11 → 9.10 | 9.49 → 8.52 | 9.51 → 10.40 | 10.58 → 10.37 | 10.55 → 12.72 |
| BMP 12 MP | 9.49 → 8.68 | 6.82 → 6.96 | 7.14 → 8.56 | 10.82 → 11.05 | 13.33 → 14.33 | 15.51 → 18.87 |
| BMP 48 MP | 32.79 → 32.89 | — | — | — | — | — |

The first measurement used the code before the final SVG and Lottie changes. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51749458972) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.0.9, 1.0.6, 1.0.6, 1.0.9 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.0.6 sum (ms) | 1.0.9 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 3121.33 | 3037.47 | +4.6% |
| 96 px | 10 | 830.58 | 802.03 | -2.1% |
| 128 px | 10 | 810.23 | 825.89 | +4.4% |
| 256 px | 10 | 874.48 | 900.84 | +1.3% |
| 512 px | 10 | 875.29 | 889.23 | +8.1% |
| 1024 px | 10 | 917.42 | 965.77 | +2.4% |
| All thumbnails | 50 | 4307.99 | 4383.76 | +2.8% |

Maximum individual process peak RSS in execution order (MiB) was 381.7, 381.7, 381.9, 381.6. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.0.6 → 1.0.9 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 53.94 → 49.47 | 19.56 → 16.86 | 20.34 → 18.16 | 21.46 → 17.40 | 29.83 → 30.63 | 57.76 → 58.72 |
| JPEG 24 MP progressive | 133.31 → 130.98 | — | — | — | — | — |
| JPEG 48 MP baseline | 91.79 → 95.13 | — | — | — | — | — |
| PNG 4 MP RGB | 7.66 → 9.52 | — | — | — | — | — |
| PNG 12 MP RGBA | 78.64 → 87.97 | 84.75 → 90.29 | 86.60 → 95.91 | 92.15 → 111.72 | 107.35 → 104.83 | 108.17 → 122.10 |
| WebP 4 MP lossless | 15.44 → 19.03 | — | — | — | — | — |
| WebP 12 MP lossy | 106.49 → 120.68 | 124.51 → 139.68 | 119.74 → 135.36 | 120.24 → 142.81 | 122.54 → 163.29 | 123.58 → 145.65 |
| HEIC 12 MP 8-bit | 244.89 → 258.14 | 219.91 → 198.24 | 223.50 → 213.93 | 249.64 → 235.88 | 224.30 → 198.14 | 213.96 → 244.23 |
| HEIC 48 MP 10-bit | 812.46 → 702.15 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 217.96 → 250.73 | 229.47 → 218.47 | 219.86 → 218.70 | 238.52 → 242.43 | 237.30 → 224.26 | 253.70 → 223.90 |
| AVIF 12 MP 10-bit | 663.49 → 642.51 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 102.81 → 110.16 | 122.84 → 107.38 | 109.41 → 110.57 | 116.99 → 114.33 | 114.72 → 121.65 | 110.71 → 125.80 |
| JPEG XL 24 MP lossless | 549.91 → 516.14 | — | — | — | — | — |
| GIF 800 x 600 | — | 2.05 → 1.89 | 1.79 → 1.95 | 2.18 → 1.95 | 2.62 → 2.71 | 1.51 → 1.53 |
| Animated WebP 1080p | — | 13.71 → 15.68 | 13.53 → 13.69 | 16.09 → 15.36 | 15.01 → 15.25 | 16.55 → 16.66 |
| APNG 1080p | — | 8.59 → 7.96 | 8.24 → 8.37 | 8.95 → 8.99 | 9.77 → 14.08 | 11.20 → 12.29 |
| BMP 12 MP | 9.65 → 9.58 | 5.21 → 5.58 | 7.23 → 9.24 | 8.25 → 9.97 | 11.85 → 14.39 | 20.26 → 14.88 |
| BMP 48 MP | 32.87 → 35.27 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.
