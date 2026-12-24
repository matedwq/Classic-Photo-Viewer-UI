# Stage 22 · Classic Photo Viewer UI 0.9.2

This release covers motion, vector artwork and older graphics on Windows x64 (AMD64), Windows ARM64 and macOS on Apple silicon (arm64). All three builds use the project's C++23 decoders and renderers. Test tools and comparison datasets are separate from the installed application.

## 0.9.0 · Animation

* Windows uses one-shot frame deadlines. The Mac player also suspends playback when the window is occluded. Minimizing stops frame timers. Late playback avoids a burst of catch-up timers. APNG keeps the fractional part of frame durations for scheduling.
* GIF copies opaque spans directly. APNG skips unnecessary work on replacement frames. WebP can transfer a full replacement canvas without copying the pixels. Partial frames still need the previous canvas when the blend and disposal flags require it.
* AVIF suppresses advance work for serial decoding, long holds of at least one second and canvases over 32 MiB. HEIF can reuse independent samples that point to the same data. JPEG XL keeps the timing of adjacent identical pictures while sharing the decoded storage. The decoder still enforces the existing work limits.
* These changes reduce unnecessary wakeups and copying. No battery or power meter was used. Playback of very complex scenes may still be slower than their authored rate.

## 0.9.1 · Text and compositing

SVG and SVGZ gained numeric character references, UTF-8 text placement along paths, word and letter spacing, baseline controls and text length adjustments. The Lottie renderer shared by JSON, dotLottie and TGS now handles more combinations of additive, subtractive, inverted and intersecting masks with opacity. It handles selected blur and drop shadow effects, text tracking and stroke. The implementation does not run embedded scripts or request remote assets.

Text uses the available native glyph paths. Complex shaping, fonts, expressions, effect parameters and mask combinations can differ from the authoring tool. Blur uses bounded separable passes. Applying previously ignored effects can substantially increase work per frame, especially for overlapping shadows at full size.

## 0.9.2 · Legacy images and metafiles

* The registry now has 213 entries. WMZ and EMZ use bounded gzip decompression before the project's WMF and EMF parsers. Binary CGM supports an initial integer-coordinate picture with selected line, polygon, circle, rectangle, text and colour commands. Clear text CGM, arbitrary profiles and complete GDI playback are outside this subset.
* MNG uses grouped layers in FRAM modes 2 and 4 and carries fractional timing between presentations. FLIC adds packed high-colour copy and run data. ANIM handles literal data in blocks. FLIF reduces work on supported planes. BPG and TinyVG avoid incremental allocations on selected paths.
* Advanced MNG operations, some FLIC and IFF variants, interlaced and animated FLIF, predictive BPG sequences and some modern animation profiles remain limited. An available first image does not imply support for every frame. Compressed and binary formats are checked by their structure. Extension registration alone does not establish compatibility.

## Regression and release checks

The [native CI run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51576340345) built the [tested source revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/d2cd3d8e7a02a200924b8f982516b26f9e815b01649cac80bc0d61224e0b70df). Windows AMD64 and ARM64 each passed 172 tests, macOS 15 arm64 passed 167 and Linux x86-64 and arm64 each passed 166. Windows and Mac regression XML contained no skips. [Independent Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51576340292) and [Mac packaging](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51579119221) succeeded. The updater selection check used 0.8.9 rules for both Windows architectures. The Apple installer is unsigned. The application and Quick Look extension are ad hoc signed without Apple notarization.

The additional macOS 26 job did not have a runner at report time. Mac results below come from macOS 15 on Apple silicon.

The following extra checks ran on Linux x86-64. Sets overlap and include expected failures, malformed inputs and samples generated to exercise particular features. Passing an expectation is distinct from decoding a file. The external references are offline tests only.

| Area | Result |
| --- | --- |
| Compatibility | 2,736 matching results. 2,718 produced a first image and thumbnail, including 25 partial results, 5 base images and 2 posters. 18 known failures. 240 moving images with 12,123 frames. |
| Other collections | 1,002 outcomes checked at five thumbnail sizes, 979 readable. An independent public set had 257 readable files and 16 expected rejections. The professional set had 1,071 cases with 1,038 displays and 1,039 thumbnails. |
| Specialist images | 1,962 comparisons with 0.8.9 and five-size thumbnail fingerprints across 1,797 files. 1,200 specialist pixel cases, 900 scientific and medical cases, 63 JPEG XT SDR bases with thumbnails and 40 JP2 checks. 102 X3F and SRF files used supported preview paths. |
| PNG, JPEG and TIFF | 52 PNG signatures, 156 Adam7 and 26 depth and colour cases exact. 11,569 malformed PNG controls rejected. 144 JPEG groups. The final TIFF dispatch matrix matched 3,412 cases exactly and rejected 237 malformed cases. |
| Other raster and HDR | 49,868 thumbnail checks, 2,100 generated raster cases, JPEG XR suites including 66 linear images, ICC and transfer ramps, multipart EXR and colour adaptation. |
| Animation | 135 GIF and 100 APNG comparison logs unchanged from 0.8.9. Three sets of 100 AVIS sequences with pixel and timing checks, plus the 72-frame streaming test. Frame comparisons passed for 300 animated WebP files with 17,403 frames and seven additional YTLR animations with 337 frames. |
| Vectors and motion | 1,689 source files, 1,546 readable and the same 143 known failures. The playback probe visited 76,479 animation frames. Durations and frame counts matched 0.8.9. The first-frame or thumbnail fingerprint changed in 19 scenes with newly handled text, masks, shadows or blur (eight Lottie, five dotLottie, five SVG/SVGZ, one TGS). The TGS case retained 180 frames over 3,000 ms. Now 39 frames differ from the initial image, previously none. |
| Compressed metafiles | Repacked 89 supported WMF and 78 supported EMF inputs as gzip. All 167 matched their originals on both display and thumbnail fingerprints. |
| Historical formats | 15 prior FLIC, ANIM, TinyVG and BPG probe results matched. The 39-file legacy set still had 25 passes and 14 known failures, including unsupported FLIF variants and a truncated sample. Seven additional grayscale FLIF images matched their source pixels. |
| New cases | The stage suite exercises CGM with truncation, 15/16/24-bit FLIC copy and run decoding, vector text, subtract masks, blur, grouped MNG, compressed metafiles and animation timing. |

No end-to-end measurement of Finder scheduling, Explorer shell latency or physical display response was made. The automation exercises decoder output and playback state. It cannot verify the look of every artistic effect.

## Interpreting the measurements

CPV-2 Overall moved by +0.3% on Windows AMD64, −0.2% on Windows ARM64 and +3.8% on Apple silicon. Windows animation improved by 1.5% and 0.7% respectively. On the Mac, animation scored 4.7% below the reference. All three individual animation medians were slower there. Isolating the compositor shows where copies disappeared but does not predict the time spent in the whole decoder. The CPV-2 animation set covers GIF, WebP and APNG. It does not measure Lottie, AVIF, HEIF or JXL playback.

On macOS the synthetic thumbnail score rose 7.4%. The separate 256 px file test recorded a 9.8% decrease in first-call time and a 1.1% increase in warm latency. Both tests used the same output quality. The results do not establish a universal speedup.

## Isolated frame composition

The [composition test](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/stage22/0.9.2/tools/stage22_canvas.cpp) uses opaque 1920 × 1080 frames on the same Linux x86-64 host. The GIF case uses expanded pixels, APNG uses source replacement with background disposal and WebP uses a full unblended frame. It times only the canvas show call on an already decoded frame. The input copy, source generation, deferred cleanup, decoding, window presentation and I/O are outside this timer.

The table gives the median of four process medians in microseconds, with 31 timed iterations per process after four warm-ups. Process order was ABBA BAAB with A for 0.8.9. Final canvas checksums agreed. A WebP buffer swap approaches timer resolution and should not be read as the time to decode a WebP frame.

| Operation | 0.8.9 µs | 0.9.2 µs |
| --- | ---: | ---: |
| GIF | 3479.965 | 2965.965 |
| APNG | 954.003 | 545.725 |
| WebP | 579.515 | 0.075 |

## Mac file thumbnail latency

The [Apple silicon file test](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51576887670) ran the native Quick Look file path in the order 0.8.9, 0.9.2, 0.9.2, 0.8.9. The measurement includes opening, reading and decoding each file. Finder scheduling, IPC, extension launch and OS thumbnail cache lookups are outside its scope. All 50 file and size combinations were checked byte for byte. At 256 px the repeated-call median and nearest-rank p95 use 21 observations per case. At other sizes we used five calls and report the median. The first request for each size includes opening the file. OS page caches were not flushed.

| Edge | First calls 0.8.9 ms | First calls 0.9.2 ms | Warm 0.8.9 ms | Warm 0.9.2 ms | Warm change |
| --- | ---: | ---: | ---: | ---: | ---: |
| 96 | 1102.81 | 1068.10 | 1135.84 | 1099.93 | -3.2% |
| 128 | 1210.82 | 1020.06 | 1083.28 | 1103.44 | +1.9% |
| 256 | 1468.86 | 1324.51 | 1113.18 | 1125.54 | +1.1% |
| 512 | 1213.78 | 1094.39 | 1111.82 | 1167.42 | +5.0% |
| 1024 | 1235.25 | 1251.57 | 1220.52 | 1281.54 | +5.0% |

Each total is the sum of ten per-case times averaged across two processes for that version. Peak resident memory over the whole sequence was old1 307.2 MiB, new1 306.9 MiB, new2 307.0 MiB, old2 307.0 MiB. This includes retained output for pixel comparison.

| File at 256 px | Median 0.8.9 ms | Median 0.9.2 ms | Change | p95 0.8.9 ms | p95 0.9.2 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 28.89 | 26.66 | -7.7% | 37.31 | 36.41 |
| PNG 12 MP RGBA | 149.49 | 134.75 | -9.9% | 198.64 | 161.14 |
| WebP 12 MP lossy | 204.43 | 220.86 | +8.0% | 251.95 | 296.39 |
| HEIC 12 MP 8-bit | 275.35 | 281.27 | +2.1% | 377.06 | 347.35 |
| AVIF 4 MP 8-bit | 264.95 | 261.14 | -1.4% | 305.70 | 307.58 |
| JPEG XL 12 MP lossy | 133.55 | 142.85 | +7.0% | 174.33 | 190.50 |
| GIF 800 x 600 | 2.43 | 2.52 | +4.0% | 2.93 | 4.28 |
| Animated WebP 1080p | 20.39 | 21.59 | +5.9% | 23.62 | 47.04 |
| APNG 1080p | 14.39 | 15.24 | +5.9% | 16.92 | 20.18 |
| BMP 12 MP | 19.32 | 18.66 | -3.4% | 21.56 | 22.05 |

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 0.8.9 ports tree at [6f77d55](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/6f77d5521c225fba7b48b562f8e18fad6e90cd81f9da64edb432b8c86683ad94). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 0.8.9, 0.9.2, 0.9.2, 0.8.9. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 0.9.2 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 7647.81 → 7654.91 (+0.1%) | 8858.65 → 8886.44 (+0.3%) | 7821.81 → 7936.07 (+1.5%) | 7778.34 → 7798.02 (+0.3%) |
| Windows ARM64 | 13532.60 → 13476.28 (-0.4%) | 14034.35 → 14094.31 (+0.4%) | 9797.27 → 9864.54 (+0.7%) | 13150.25 → 13121.03 (-0.2%) |
| macOS Apple silicon (arm64) | 12010.22 → 12555.29 (+4.5%) | 12844.53 → 13798.31 (+7.4%) | 11889.16 → 11328.06 (-4.7%) | 12078.80 → 12542.99 (+3.8%) |

## Per-case results

### Windows x64 (AMD64)

[Actions run 51576340345](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51576340345) · INTEL(R) XEON(R) PLATINUM 8573C · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 7646.4, 7767.1, 7828.9, 7910.2.
Peak working set in MiB for the entire benchmark in that order was 584.3, 584.0, 584.2, 583.9. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.8.9 | Median 0.9.2 | Time change | p95 0.8.9 | p95 0.9.2 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 84.40 | 84.96 | +0.7% | 85.19 | 89.53 |
| JPEG 24 MP progressive | 298.09 | 296.75 | -0.5% | 305.97 | 311.15 |
| JPEG 48 MP baseline | 234.03 | 250.54 | +7.1% | 243.24 | 254.68 |
| PNG 4 MP RGB | 25.39 | 25.38 | -0.0% | 25.67 | 25.70 |
| PNG 12 MP RGBA | 100.58 | 101.60 | +1.0% | 105.50 | 101.87 |
| WebP 4 MP lossless | 34.21 | 34.30 | +0.3% | 35.93 | 37.63 |
| WebP 12 MP lossy | 436.07 | 451.65 | +3.6% | 445.38 | 457.43 |
| HEIC 12 MP 8-bit | 372.49 | 384.36 | +3.2% | 384.44 | 394.50 |
| HEIC 48 MP 10-bit | 1428.35 | 1439.68 | +0.8% | 1442.52 | 1461.54 |
| AVIF 4 MP 8-bit | 415.06 | 369.96 | -10.9% | 421.77 | 376.25 |
| AVIF 12 MP 10-bit | 1474.89 | 1335.75 | -9.4% | 1483.31 | 1352.53 |
| JPEG XL 12 MP lossy | 294.18 | 287.02 | -2.4% | 300.04 | 297.78 |
| JPEG XL 24 MP lossless | 843.14 | 839.71 | -0.4% | 857.49 | 850.37 |
| BMP 12 MP | 22.45 | 22.37 | -0.3% | 22.66 | 22.67 |
| BMP 48 MP | 90.18 | 89.28 | -1.0% | 91.31 | 91.75 |
| JPEG 256 px | 26.47 | 26.29 | -0.7% | 26.83 | 26.40 |
| PNG 256 px | 116.93 | 117.56 | +0.5% | 118.30 | 124.97 |
| WebP 256 px | 452.16 | 450.01 | -0.5% | 455.69 | 460.76 |
| HEIC 256 px | 399.64 | 403.84 | +1.1% | 411.13 | 416.87 |
| AVIF 256 px | 376.98 | 381.78 | +1.3% | 383.88 | 397.06 |
| JPEG XL 256 px | 291.75 | 295.29 | +1.2% | 298.88 | 312.43 |
| GIF 256 px | 4.85 | 4.69 | -3.2% | 5.17 | 4.75 |
| Animated WebP 256 px | 39.61 | 39.48 | -0.3% | 41.06 | 40.43 |
| APNG 256 px | 18.54 | 18.33 | -1.1% | 18.71 | 18.51 |
| BMP 256 px | 15.41 | 15.22 | -1.2% | 15.83 | 15.57 |
| GIF 800 x 600 | 38.45 | 37.43 | -2.6% | 41.44 | 40.22 |
| Animated WebP 1080p | 378.47 | 380.04 | +0.4% | 384.59 | 384.68 |
| APNG 1080p | 174.99 | 171.38 | -2.1% | 178.68 | 178.52 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read is one input transfer, not process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 90.7776 ms
200 MP, 600004112 bytes, peak read 480000, 256px 157.197 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 679.569 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 359.67 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51576340345](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51576340345) · Cobalt 200 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 13097.2, 13140.4, 13101.7, 13203.3.
Peak working set in MiB for the entire benchmark in that order was 590.9, 590.9, 591.5, 590.0. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.8.9 | Median 0.9.2 | Time change | p95 0.8.9 | p95 0.9.2 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 67.95 | 67.53 | -0.6% | 68.55 | 68.71 |
| JPEG 24 MP progressive | 148.72 | 149.30 | +0.4% | 150.18 | 152.66 |
| JPEG 48 MP baseline | 134.95 | 134.72 | -0.2% | 136.58 | 135.98 |
| PNG 4 MP RGB | 11.21 | 11.25 | +0.4% | 11.52 | 11.37 |
| PNG 12 MP RGBA | 69.73 | 69.08 | -0.9% | 70.56 | 69.81 |
| WebP 4 MP lossless | 26.71 | 26.84 | +0.5% | 27.08 | 26.99 |
| WebP 12 MP lossy | 260.99 | 260.96 | -0.0% | 261.48 | 261.20 |
| HEIC 12 MP 8-bit | 236.91 | 239.98 | +1.3% | 238.39 | 243.06 |
| HEIC 48 MP 10-bit | 908.65 | 903.46 | -0.6% | 913.47 | 909.96 |
| AVIF 4 MP 8-bit | 207.54 | 208.68 | +0.5% | 209.10 | 209.43 |
| AVIF 12 MP 10-bit | 717.03 | 724.91 | +1.1% | 718.60 | 725.55 |
| JPEG XL 12 MP lossy | 135.38 | 136.66 | +0.9% | 136.15 | 138.15 |
| JPEG XL 24 MP lossless | 378.28 | 381.07 | +0.7% | 382.31 | 383.43 |
| BMP 12 MP | 7.03 | 7.36 | +4.7% | 7.46 | 7.70 |
| BMP 48 MP | 31.94 | 33.04 | +3.4% | 32.16 | 34.18 |
| JPEG 256 px | 20.64 | 20.41 | -1.1% | 20.71 | 20.50 |
| PNG 256 px | 91.17 | 88.68 | -2.7% | 92.24 | 89.17 |
| WebP 256 px | 267.48 | 267.35 | -0.1% | 268.63 | 273.47 |
| HEIC 256 px | 282.71 | 285.44 | +1.0% | 283.53 | 286.76 |
| AVIF 256 px | 216.22 | 217.70 | +0.7% | 216.81 | 218.83 |
| JPEG XL 256 px | 142.18 | 142.87 | +0.5% | 143.96 | 145.25 |
| GIF 256 px | 4.05 | 4.16 | +2.6% | 4.13 | 4.25 |
| Animated WebP 256 px | 27.19 | 26.82 | -1.4% | 27.36 | 27.56 |
| APNG 256 px | 10.64 | 10.68 | +0.4% | 11.43 | 10.86 |
| BMP 256 px | 6.61 | 6.33 | -4.3% | 6.70 | 6.47 |
| GIF 800 x 600 | 47.24 | 46.73 | -1.1% | 47.49 | 46.86 |
| Animated WebP 1080p | 272.74 | 273.22 | +0.2% | 273.08 | 273.45 |
| APNG 1080p | 100.66 | 99.43 | -1.2% | 101.69 | 100.02 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read is one input transfer, not process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 54.1714 ms
200 MP, 600004112 bytes, peak read 480000, 256px 62.5706 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 181.896 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 90.1722 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51576340345](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51576340345) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 11538.6, 12544.7, 12541.3, 12619.0.
Peak working set in MiB for the entire benchmark in that order was 997.0, 1129.1, 1116.4, 1120.4. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.8.9 | Median 0.9.2 | Time change | p95 0.8.9 | p95 0.9.2 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 67.87 | 65.75 | -3.1% | 72.40 | 89.67 |
| JPEG 24 MP progressive | 172.98 | 167.31 | -3.3% | 206.20 | 173.93 |
| JPEG 48 MP baseline | 192.05 | 156.26 | -18.6% | 227.34 | 189.62 |
| PNG 4 MP RGB | 13.10 | 12.50 | -4.6% | 15.03 | 15.83 |
| PNG 12 MP RGBA | 112.83 | 107.81 | -4.5% | 167.75 | 126.21 |
| WebP 4 MP lossless | 19.25 | 14.72 | -23.5% | 27.67 | 16.42 |
| WebP 12 MP lossy | 214.08 | 193.82 | -9.5% | 231.58 | 216.94 |
| HEIC 12 MP 8-bit | 269.64 | 266.40 | -1.2% | 289.63 | 341.78 |
| HEIC 48 MP 10-bit | 967.25 | 984.55 | +1.8% | 1005.59 | 1030.23 |
| AVIF 4 MP 8-bit | 243.73 | 239.12 | -1.9% | 267.80 | 247.34 |
| AVIF 12 MP 10-bit | 864.61 | 854.54 | -1.2% | 916.20 | 884.89 |
| JPEG XL 12 MP lossy | 142.12 | 148.18 | +4.3% | 158.81 | 180.62 |
| JPEG XL 24 MP lossless | 542.09 | 527.39 | -2.7% | 609.82 | 565.18 |
| BMP 12 MP | 6.66 | 7.91 | +18.6% | 9.51 | 9.35 |
| BMP 48 MP | 36.04 | 40.42 | +12.2% | 77.84 | 65.95 |
| JPEG 256 px | 24.63 | 22.50 | -8.6% | 30.60 | 30.40 |
| PNG 256 px | 127.42 | 119.32 | -6.4% | 131.09 | 150.60 |
| WebP 256 px | 223.83 | 203.91 | -8.9% | 279.93 | 234.33 |
| HEIC 256 px | 287.62 | 276.20 | -4.0% | 298.61 | 300.56 |
| AVIF 256 px | 250.63 | 265.75 | +6.0% | 272.39 | 293.52 |
| JPEG XL 256 px | 150.16 | 153.66 | +2.3% | 183.85 | 177.72 |
| GIF 256 px | 3.44 | 3.01 | -12.5% | 4.64 | 4.30 |
| Animated WebP 256 px | 24.21 | 16.43 | -32.1% | 31.18 | 19.84 |
| APNG 256 px | 15.71 | 14.34 | -8.7% | 19.41 | 16.92 |
| BMP 256 px | 8.87 | 9.64 | +8.7% | 10.10 | 35.18 |
| GIF 800 x 600 | 28.50 | 30.39 | +6.7% | 36.39 | 33.97 |
| Animated WebP 1080p | 184.38 | 189.73 | +2.9% | 208.31 | 193.88 |
| APNG 1080p | 138.47 | 145.96 | +5.4% | 153.84 | 166.21 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read is one input transfer, not process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 32.9084 ms
200 MP, 600004112 bytes, peak read 480000, 256px 41.4194 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 172.694 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 85.6685 ms
Large raster tests passed
```
