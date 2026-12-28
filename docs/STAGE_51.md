# Stage 51 · Classic Photo Viewer UI 1.4.6

[Roadmap](ROADMAP_AFTER_1.4.0.md) · [Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.4.6) · [Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.4.6)

Windows x64 (AMD64), Windows ARM64 and macOS Apple silicon (arm64) use the same project-owned C++23 decoders. The application, thumbnail providers and benchmark have no new runtime dependencies.

## Performance against 1.4.5

Each pair compares 1.4.5 → 1.4.6 on the same host. Lower times are better. The AppKit figures are geometric means of per-file medians over 15 stills in fresh processes. The PNG results are medians across 16 processes per build, using the 12 MP RGBA file through the Quick Look code path. These filesystem tests allow OS caching.

| Apple silicon, ms | macOS 15 | macOS 26 |
| --- | ---: | ---: |
| File at launch to display | 245.93 → 231.80 (-5.7%) | 702.59 → 627.09 (-10.7%) |
| Deferred file including startup | 257.84 → 259.29 (+0.6%) | 675.98 → 723.15 (+7.0%) |
| After deferred request | 129.37 → 126.37 (-2.3%) | 306.04 → 308.14 (+0.7%) |
| PNG 256 px, first request | 45.04 → 41.02 (-8.9%) | 41.54 → 41.64 (+0.2%) |
| PNG 256 px, repeat | 41.26 → 0.54 (-98.7%) | 40.40 → 0.35 (-99.1%) |

When a file was supplied at launch, first display improved for 13 of 15 photos on macOS 15 and 11 of 15 on macOS 26. Results varied with the launch path. With a deferred request, total startup took 0.6% and 7.0% longer respectively. In a separate test excluding startup and drawing, the sum of first file-open times rose by 4.0% and 11.2%. The five first PNG thumbnail requests together took 3.1% and 1.9% less time, with some sizes slower. The much larger repeat gains require the same static PNG and size in the same provider process. The tests ran on shared hosts. GitHub could not allocate a runner for an additional macOS 15 memory-only comparison in three attempts. The scheduled regression, four CPV-2 runs per version, launch and Quick Look measurements on macOS 15 all completed.

For command-line launches, pooled p95 to first display fell from 790 to 760 ms on macOS 15 and from 2,062 to 1,781 ms on macOS 26. For deferred opens, pooled p95 rose from 529 to 784 ms and from 2,258 to 2,286 ms respectively. Each distribution mixes 15 different images. The deferred test measures a synthetic AppKit call after launch. Actual Finder delivery times may differ.

The first 256 px PNG request on macOS 26 varied by series. The 16-process comparison above was nearly flat. In the smaller four-run file test the mean rose from 44.34 to 50.23 ms. In memory, CPV-2 Standard mean times fell by 13.9% on macOS 15 and 13.6% on macOS 26, while the separate interleaved macOS 26 test had an 8.9% higher median. Only the same-process repeat improvement was consistent across every tested file-backed size on both Mac hosts.

The Mac app starts decoding a file supplied at launch while AppKit creates the window. It checks the actual screen headroom before displaying the result. Opaque BGRA surfaces skip blending. Transparent pixels retain premultiplied alpha and the normal interpolation quality. In the PNG inflater, the 9-bit lookup also records suffix masks and total token lengths. The worker accumulates Adler checksums over complete batches in order.

Quick Look retains at most one successfully decoded static PNG thumbnail per process. The input limit is 8 MiB and the bitmap limit is 4 MiB. Reuse requires the same requested edge, length and every byte of the input. The test rewrites the same path without changing file size or modification time. Changed bytes must produce new pixels. This optimisation does not apply to animated PNGs, interrupted images, different sizes or a different provider process.

### CPV-2 Standard scores

Higher scores are better. The benchmark workloads, units, default suite and scoring rules are unchanged. In-memory runs measure decode performance separately from file and startup costs.

| Host | Overall | Photos | Thumbnails | Animation |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 19060.58 → 19264.92 (+1.1%) | 16359.20 → 16653.31 (+1.8%) | 19927.07 → 19630.19 (-1.5%) | 61925.83 → 60650.18 (-2.1%) |
| Windows ARM64 | 28288.20 → 26978.33 (-4.6%) | 23462.54 → 23479.37 (+0.1%) | 27010.70 → 21877.54 (-19.0%) | 132359.93 → 106617.47 (-19.4%) |
| macOS 26 arm64 | 36371.70 → 39346.23 (+8.2%) | 31283.80 → 33603.60 (+7.4%) | 34950.48 → 38431.01 (+10.0%) | 127138.16 → 143593.19 (+12.9%) |
| macOS 15 arm64 | 33410.13 → 33669.63 (+0.8%) | 28409.54 → 28009.01 (-1.4%) | 32977.55 → 36233.12 (+9.9%) | 124916.67 → 138476.31 (+10.9%) |

Windows ARM64 varied substantially between runs. A separate four-pair repeat gave 28,114.80 → 28,637.33 (+1.9%) for Overall. Both series are reported separately.

## Vector and animation support

* SVG and SVGZ recognise local CSS variables with fallbacks, root selectors, additional compound and child selectors, styled text spans, decorations, alpha and luminance masks and bounded convolution kernels. SMIL timing handles clock offsets, local begin and end references, anchored restart chains, grouped transforms, dash patterns, repeat duration, end time, colour changes and set operations. Scripts and remote loads stay disabled. The viewer has no browser runtime.
* Lottie and TGS handle supported shape repeaters. dotLottie reads the active animation and its loop setting.
* FLIF adds interlaced refinement, palette transforms, ColorBuckets, FrameLookback and higher sample precision. Reconstruction and the optional first-image checksum use source values before rounding to 8-bit display channels. The decoder caps total area across frames at 16,777,216 pixels and caps frame count at 1,024.
* BPG retains one preceding picture per layer, including separate alpha and temporal motion vectors. Wavefront decoding restores the row context. Prefix SEI 257 can adjust the following frame duration. A backwards seek restarts from an independently decodable picture. Thumbnail requests stop at the first frame.
* MNG accepts bounded LOOP and ENDL runs and clips signed layer positions against the canvas. Hidden or dependent objects that cannot be composed reliably can still produce a poster.

### External corpus

[Input provenance, hashes and results](stage51-vectors.jsonl) cover 1,443 distinct files. The [replay tool](../tools/stage51_replay.cpp) checks the first image and compares thumbnail pixels from memory and a seekable stream at 96, 128, 256, 512 and 1,024 px. The first digest belongs to the display image. The other five follow edge order. FLIF uses unsigned 64-bit base-131 accumulation stored as decimal strings. The other entries use CRC32. The files themselves stay outside the repository.

| Type | Files | Opened | All five sizes | Cycles | Steps | Over time | Rejected |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| SVG | 1,000 | 950 | 950 | 0 | 0 | 0 | 50 |
| SVGZ | 100 | 71 | 71 | 0 | 0 | 0 | 29 |
| SVG-SMIL | 46 | 46 | 46 | 0 | 11,500 | 0 | 0 |
| MNG | 9 | 8 | 8 | 6 | 132 | 0 | 1 |
| TGS | 100 | 99 | 99 | 99 | 12,675 | 2,215 | 1 |
| FLIF | 3 | 3 | 3 | 2 | 32 | 0 | 0 |
| dotLottie | 55 | 55 | 55 | 55 | 9,962 | 2,297 | 0 |
| JNG | 12 | 12 | 12 | 0 | 0 | 0 | 0 |
| Lottie | 113 | 112 | 112 | 112 | 50,737 | 3,192 | 1 |
| BPG | 5 | 5 | 5 | 4 | 115 | 0 | 0 |
| **Total** | 1,443 | 1,361 | 1,361 | 278 | 85,153 | 7,704 | 82 |

A cycle checks frame indexes, positive presentation durations, the play count and either the stop condition or a pixel-identical return to the initial frame. The playback array records the mode, steps, total presentation time in nanoseconds, advances longer than the current frame interval and the declared play count. The [open-ended SMIL probe](../tools/stage51_smil.cpp) instead records 250 advances at 40 ms each, whether any frame changed and the over-budget count. All 46 of these animations changed visibly at the pixel level. Only 16 opened in 1.4.5. The general SVG and SVGZ sets retained the previous 950 and 71 accepted entries respectively.

The local Linux replay ran concurrent tasks. It recorded 7,704 over-budget advances in 85,153 steps, all in the Lottie, dotLottie and TGS sets. These are decode intervals on a shared CPU. The test cannot count physical display drops. Each of six MNG cycles completed. The set also contained one still, one poster and one malformed file. BPG and FLIF each included one still. The JNG set covers first images.

The SVG rejections include documents with scripts, foreign content, video, unsupported gradients and filters, nested markup and a truncated gzip member. The other three rejections are the tiny TGS, the corrupt MNG and the Lottie file named `we_accept.json`. A successful open alone cannot establish full authoring fidelity. CSS, shaping, masks, animation events, Lottie effects, multi-reference video coding and MNG object operations remain partial. BPG, FLIF, JNG, MNG, dotLottie and the dedicated animated SVG set fell short of the roadmap's 100-file target. The APNG and WebP sets are smaller than the 500-animation target.

### Pixel and timing verification

* All 224 generated FLIF trials passed with greyscale, RGB and alpha, scanline and interlaced layouts, small palettes, 8-bit and 16-bit samples, and one or three frames. Separate checks covered 112 grey and 24 colour animation cases. All 32 frames of the two public 800 × 600 animations matched independent FLIF output byte for byte.
* The [BPG measurements](stage51-bpg.json) cover 115 frames in four real animations. Every plane hash, including alpha where present, and every frame duration matched an independent libbpg 0.9.8 reference. Repeated random access at the middle, start, end and second frame reproduced the sequential render checksums. Independent codec tools were used only for offline comparisons.
* [Stage-specific tests](../tests/stage51_tests.cpp) include exact pixel checks, SMIL forward references, an unanchored cycle, late seeks, finite loops, fractional durations, compositing and rejected external loads. A local C++ check also compared the packed DEFLATE lookup and scalar reference with original input bytes in 160 stream decodes.

## Qualification

[Windows, macOS 15 and Linux](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52227792276) · [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52227792143) · [Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52227792184) · [First display](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52227792174) · [Quick Look path](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52227792215) · [Interleaved codecs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52227792182)

All 1,198 registered executions passed on six builds of [the tested revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/adbaaf3d0ea48587a965bba1264d8ad5602af937c1d50858ad8e28aaad1e1c5f). The shipping source kits update the accompanying manual after testing. Their production code matches the tested export. The [clean production revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/8fd7a9a71dbe7d96c8722ce96379f3b5c4d43692581ea97b0e0c383492ea1d37) contains only shipping files and the English overview.

* The [compatibility replay](stage51-replay.json) verified the SHA-256 and expected outcomes of 2,736 inputs. Of those, 2,718 yielded an image and thumbnail. These include 25 partial displays, four base layers and two posters. All 18 expected rejections remained unchanged.
* [Independent playback verification](stage51-motion.json) covers 681 GIFs, 460 APNGs and 344 WebPs. All 89,885 frames matched single-thread scalar output. The checks included delay, loop boundaries, alpha and both thumbnail paths at all five sizes. Some regression sets overlap.
* The prior image-recovery cases retained their results. Both PDFs opened. The private archives yielded 89 of 90 AVIF, 46 of 48 BMP and two of 29 PNG images, including partial displays. The remaining entries reproduced the previous rejections. No private input data is published.
* The test suite covered 1,300 JPEG XR cases and 63 JPEG XT SDR bases. Independent checks included 100 JP2 and 100 J2K images, and 192 lossless and 48 lossy HTJ2K streams per container. The existing lossy HTJ2K difference was unchanged at 675 of 2,026,734 samples outside one code value in each container. OpenEXR checks covered B44, B44A, DWAA and DWAB, multipart layers, deep pixels and ACES.
* Native checks cover installation and removal on Windows, shell and updater tests, Mac bundle structure, AppKit, the Quick Look provider and benchmark controls. Windows ARM64 ran on Cobalt 100. Physical Snapdragon hardware was unavailable. There was no manual Finder or Explorer session, physical display measurement, cold boot or exhaustive CPU model coverage. The Windows installers are unsigned. The macOS app has an ad hoc signature. Its installer is unsigned and unnotarised.

[Benchmark data](stage51-performance.json) · [First display](stage51-first.json) · [Interleaved file requests](stage51-streams.json) · [Interleaved memory tests](stage51-paired.json)

## Windows ARM64 repeat measurements

The first 1.4.6 run in qualification returned a much lower score for thumbnails and animation than the second run. A [separate job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52231478236) rebuilt both pinned revisions with a single compiler and measured four additional pairs. Both jobs used CPV-2 Standard. The host instances may differ. Each row below compares arithmetic means on one host. Both series include every run. Higher scores are better.

| Series | Overall | Photos | Thumbnails | Animation |
| --- | ---: | ---: | ---: | ---: |
| Qualification · Cobalt 100 | 28,288.20 → 26,978.33 (-4.6%) | 23,462.54 → 23,479.37 (+0.1%) | 27,010.70 → 21,877.54 (-19.0%) | 132,359.93 → 106,617.47 (-19.4%) |
| Follow-up · Cobalt 100 | 28,114.80 → 28,637.33 (+1.9%) | 23,157.49 → 23,562.77 (+1.8%) | 27,680.33 → 28,705.96 (+3.7%) | 134,816.85 → 136,059.90 (+0.9%) |

[Individual runs](stage51-arm.json) in execution order

| Series | Run | Build | Overall | Photos | Thumbnails | Animation |
| --- | ---: | --- | ---: | ---: | ---: | ---: |
| Qualification | 1 | 1.4.5 | 28,260.34 | 23,554.74 | 26,231.32 | 130,715.48 |
| Qualification | 2 | 1.4.6 | 25,593.05 | 23,493.29 | 16,213.83 | 80,128.05 |
| Qualification | 3 | 1.4.6 | 28,363.61 | 23,465.45 | 27,541.24 | 133,106.88 |
| Qualification | 4 | 1.4.5 | 28,316.07 | 23,370.35 | 27,790.08 | 134,004.38 |
| Follow-up | 1 | 1.4.6 | 28,828.84 | 23,767.80 | 28,537.94 | 136,438.74 |
| Follow-up | 2 | 1.4.5 | 26,878.82 | 22,142.83 | 26,335.82 | 129,327.19 |
| Follow-up | 3 | 1.4.5 | 27,700.30 | 22,738.44 | 27,255.55 | 136,553.92 |
| Follow-up | 4 | 1.4.6 | 27,598.64 | 22,558.35 | 28,101.81 | 136,045.23 |
| Follow-up | 5 | 1.4.5 | 29,018.36 | 23,891.41 | 28,959.62 | 137,721.41 |
| Follow-up | 6 | 1.4.6 | 29,070.92 | 23,993.48 | 28,611.43 | 137,183.35 |
| Follow-up | 7 | 1.4.6 | 29,050.92 | 23,931.45 | 29,572.67 | 134,572.29 |
| Follow-up | 8 | 1.4.5 | 28,861.74 | 23,857.27 | 28,170.32 | 135,664.88 |

## Time to first display

The [test entry point](../tools/stage51_paint.cpp) calls the original AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The [run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52227792174) uses a disposable checkout. The release contains no timing entry point. The command-line test supplies a file at process entry. The deferred test supplies it immediately after AppKit finishes launching. It reports both the total time and the portion after the request. For each scenario and input, eight fresh processes run in a balanced order. Each cell gives the median of four times in ms per version. Timing starts inside the C++ entry point and ends when the AppKit display call returns. The filesystem cache stays enabled. This excludes earlier loader work and physical monitor latency.

The summary is the geometric mean of 15 per-file medians. A separate pooled p95 uses the nearest rank across the 60 individual times per build and scenario. The additional GIF row covers its first frame and stays outside both aggregates. Lower times are better.

### macOS 15 arm64

| Input | File at launch | Deferred file, full startup | Deferred file, after request |
| --- | ---: | ---: | ---: |
| JPEG 12 MP baseline | 158.34 → 167.86 (+6.01%) | 225.54 → 229.64 (+1.82%) | 97.49 → 104.41 (+7.10%) |
| JPEG 24 MP progressive | 510.84 → 377.62 (-26.08%) | 300.95 → 276.72 (-8.05%) | 185.91 → 155.23 (-16.50%) |
| JPEG 48 MP baseline | 214.22 → 198.18 (-7.49%) | 221.38 → 237.08 (+7.09%) | 128.10 → 139.12 (+8.60%) |
| PNG 4 MP RGB | 125.23 → 120.65 (-3.66%) | 149.34 → 131.75 (-11.78%) | 43.19 → 34.53 (-20.05%) |
| PNG 12 MP RGBA | 151.43 → 137.80 (-9.00%) | 179.85 → 208.50 (+15.93%) | 76.23 → 83.83 (+9.97%) |
| WebP 4 MP lossless | 124.84 → 120.52 (-3.46%) | 142.98 → 153.70 (+7.49%) | 36.14 → 38.21 (+5.74%) |
| WebP 12 MP lossy | 232.64 → 198.13 (-14.83%) | 241.25 → 238.04 (-1.33%) | 144.51 → 145.53 (+0.71%) |
| HEIC 12 MP 8-bit | 277.50 → 242.30 (-12.68%) | 259.68 → 269.61 (+3.82%) | 169.31 → 171.29 (+1.17%) |
| HEIC 48 MP 10-bit | 821.02 → 816.78 (-0.52%) | 786.59 → 825.48 (+4.94%) | 684.43 → 715.17 (+4.49%) |
| AVIF 4 MP 8-bit | 313.96 → 275.38 (-12.29%) | 328.41 → 314.86 (-4.12%) | 222.75 → 211.08 (-5.24%) |
| AVIF 12 MP 10-bit | 457.83 → 446.14 (-2.55%) | 510.11 → 508.06 (-0.40%) | 407.42 → 394.13 (-3.26%) |
| JPEG XL 12 MP lossy | 175.23 → 171.24 (-2.28%) | 221.43 → 207.72 (-6.19%) | 93.71 → 88.11 (-5.97%) |
| JPEG XL 24 MP lossless | 527.84 → 496.00 (-6.03%) | 410.01 → 439.35 (+7.16%) | 267.89 → 289.33 (+8.00%) |
| GIF 800 x 600 | 129.87 → 130.58 (+0.55%) | 163.92 → 158.64 (-3.22%) | 39.93 → 41.92 (+4.99%) |
| BMP 12 MP | 144.03 → 141.00 (-2.10%) | 164.33 → 164.14 (-0.11%) | 44.25 → 38.18 (-13.73%) |
| BMP 48 MP | 174.83 → 206.33 (+18.02%) | 208.25 → 199.37 (-4.27%) | 102.00 → 93.02 (-8.81%) |
| **Geometric mean** | 245.93 → 231.80 (-5.75%) | 257.84 → 259.29 (+0.56%) | 129.37 → 126.37 (-2.31%) |
| **Pooled p95** | 789.87 → 760.50 (-3.72%) | 528.70 → 784.15 (+48.32%) | 422.10 → 685.79 (+62.47%) |

### macOS 26 arm64

| Input | File at launch | Deferred file, full startup | Deferred file, after request |
| --- | ---: | ---: | ---: |
| JPEG 12 MP baseline | 634.28 → 586.59 (-7.52%) | 568.98 → 543.44 (-4.49%) | 212.28 → 243.22 (+14.57%) |
| JPEG 24 MP progressive | 912.96 → 791.40 (-13.31%) | 759.82 → 797.21 (+4.92%) | 487.58 → 458.56 (-5.95%) |
| JPEG 48 MP baseline | 1797.78 → 1188.97 (-33.86%) | 1126.15 → 1698.88 (+50.86%) | 398.90 → 462.05 (+15.83%) |
| PNG 4 MP RGB | 374.10 → 409.48 (+9.46%) | 450.70 → 379.84 (-15.72%) | 114.00 → 113.55 (-0.40%) |
| PNG 12 MP RGBA | 437.11 → 471.80 (+7.94%) | 529.16 → 523.60 (-1.05%) | 236.36 → 225.15 (-4.74%) |
| WebP 4 MP lossless | 369.92 → 347.65 (-6.02%) | 357.75 → 368.85 (+3.10%) | 112.96 → 103.98 (-7.95%) |
| WebP 12 MP lossy | 474.38 → 476.73 (+0.49%) | 593.70 → 620.03 (+4.44%) | 305.68 → 278.90 (-8.76%) |
| HEIC 12 MP 8-bit | 917.33 → 546.17 (-40.46%) | 591.32 → 633.01 (+7.05%) | 326.92 → 324.47 (-0.75%) |
| HEIC 48 MP 10-bit | 2261.03 → 2017.47 (-10.77%) | 2477.49 → 2170.45 (-12.39%) | 1123.21 → 1012.48 (-9.86%) |
| AVIF 4 MP 8-bit | 476.13 → 411.06 (-13.66%) | 510.38 → 556.98 (+9.13%) | 303.46 → 303.85 (+0.13%) |
| AVIF 12 MP 10-bit | 879.64 → 750.44 (-14.69%) | 658.74 → 657.87 (-0.13%) | 448.96 → 464.01 (+3.35%) |
| JPEG XL 12 MP lossy | 459.89 → 434.90 (-5.43%) | 383.61 → 358.61 (-6.52%) | 167.38 → 161.72 (-3.38%) |
| JPEG XL 24 MP lossless | 937.88 → 792.14 (-15.54%) | 774.39 → 838.67 (+8.30%) | 488.32 → 523.74 (+7.25%) |
| GIF 800 x 600 | 266.07 → 279.25 (+4.95%) | 519.52 → 489.14 (-5.85%) | 86.89 → 100.75 (+15.95%) |
| BMP 12 MP | 342.52 → 344.31 (+0.52%) | 763.96 → 661.87 (-13.36%) | 250.31 → 187.97 (-24.90%) |
| BMP 48 MP | 1308.91 → 1279.83 (-2.22%) | 1020.11 → 2305.53 (+126.01%) | 492.06 → 761.11 (+54.68%) |
| **Geometric mean** | 702.59 → 627.09 (-10.75%) | 675.98 → 723.15 (+6.98%) | 306.04 → 308.14 (+0.69%) |
| **Pooled p95** | 2061.76 → 1781.49 (-13.59%) | 2258.24 → 2285.69 (+1.22%) | 961.28 → 885.42 (-7.89%) |

## Further file-backed PNG measurements

The [interleaved test](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52227792215) measures a 12 MP RGBA PNG on disk. The first request at each size cannot use the prior thumbnail because the edge changes. Subsequent requests for the same size in 1.4.6 check the complete compressed file against the cached bytes and return identical pixels on a match. It uses the same Quick Look entry point in [stage25_mac_io.cpp](../tools/stage25_mac_io.cpp). Each of 16 processes per version opens the file then requests thumbnails at five sizes. The order of 1.4.5 and 1.4.6 alternates in balanced blocks of eight processes. Every thumbnail matches the reference bytes at its size. This measures file access and decoding, excluding Finder and its thumbnail cache.

Cells show the median of the first request times, median of the warm process medians and range of the warm medians, in ms. Each process records nine warm requests at 256 px and five for other sizes. The win count compares warm medians in adjacent process pairs. Lower time is better.

| Host | Edge | First request | Warm median | Warm range in 1.4.5 | Warm range in 1.4.6 | Faster pairs |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 96 | 37.60 → 37.65 (+0.1%) | 40.27 → 0.65 (-98.4%) | 31.54–45.92 | 0.43–3.57 | 16/16 |
| macOS 15 | 128 | 39.95 → 38.43 (-3.8%) | 38.33 → 0.68 (-98.2%) | 30.50–45.01 | 0.43–1.22 | 16/16 |
| macOS 15 | 256 | 45.04 → 41.02 (-8.9%) | 41.26 → 0.54 (-98.7%) | 32.86–47.61 | 0.47–1.30 | 16/16 |
| macOS 15 | 512 | 38.33 → 39.10 (+2.0%) | 38.90 → 0.69 (-98.2%) | 30.89–51.18 | 0.43–1.38 | 16/16 |
| macOS 15 | 1024 | 41.62 → 43.14 (+3.7%) | 41.85 → 1.05 (-97.5%) | 34.75–50.89 | 0.83–2.07 | 16/16 |
| macOS 26 | 96 | 35.84 → 38.78 (+8.2%) | 38.58 → 0.34 (-99.1%) | 34.83–90.32 | 0.27–0.79 | 16/16 |
| macOS 26 | 128 | 40.80 → 38.22 (-6.3%) | 39.32 → 0.33 (-99.2%) | 34.32–52.24 | 0.26–0.92 | 16/16 |
| macOS 26 | 256 | 41.54 → 41.64 (+0.2%) | 40.40 → 0.35 (-99.1%) | 35.91–50.44 | 0.28–0.85 | 16/16 |
| macOS 26 | 512 | 39.00 → 38.53 (-1.2%) | 39.82 → 0.39 (-99.0%) | 33.97–46.33 | 0.29–0.92 | 16/16 |
| macOS 26 | 1024 | 44.17 → 41.80 (-5.4%) | 41.53 → 0.60 (-98.6%) | 37.83–57.75 | 0.46–1.23 | 16/16 |

For each process, the following table sums its five edge times and then takes the median of those sums over the 16 processes for each build. This aggregate is sensitive to sustained host load.

| Host | Five first requests | Five warm medians |
| --- | ---: | ---: |
| macOS 15 | 205.30 → 198.96 (-3.1%) | 200.38 → 4.20 (-97.9%) |
| macOS 26 | 203.71 → 199.79 (-1.9%) | 206.39 → 2.30 (-98.9%) |

## Interleaved Apple silicon measurements

Both builds run on the same runner within each comparison. Each of eight process starts per build and input includes one warm-up and seven timed samples. The process order alternates in both directions. All 56 samples per build check a digest of every decoded byte against the same CPV-2 reference. Numbers are milliseconds for one image or one thumbnail or the sum of all twelve animation frame times. Lower is better.

| Host | Case | Median ms | p95 ms |
| --- | --- | ---: | ---: |
| macOS 26 | PNG 12 MP RGBA | 41.216 → 41.255 (+0.1%) | 53.586 → 52.322 (-2.4%) |
| macOS 26 | WebP lossless | 1.570 → 1.604 (+2.2%) | 2.370 → 2.697 (+13.8%) |
| macOS 26 | WebP lossy | 86.491 → 87.273 (+0.9%) | 108.484 → 115.322 (+6.3%) |
| macOS 26 | GIF | 1.700 → 1.615 (-5.0%) | 2.512 → 2.482 (-1.2%) |
| macOS 26 | Animated WebP | 12.415 → 11.652 (-6.1%) | 18.407 → 15.216 (-17.3%) |
| macOS 26 | APNG | 21.329 → 21.152 (-0.8%) | 30.435 → 28.301 (-7.0%) |
| macOS 26 | PNG 12 MP thumbnail, 256 px | 42.526 → 46.327 (+8.9%) | 73.052 → 64.698 (-11.4%) |

GitHub could not assign a runner for the supplementary macOS 15 interleaved in-memory measurements in three attempts. macOS 15 completed all 199 regression tests, four CPV-2 runs per build, direct file comparisons, the separate interleaved Quick Look measurements and AppKit comparisons. The CPV-2 Standard entry for 256 px PNG thumbnails on macOS 15 averaged 44.72 → 38.51 ms across four run medians.

### macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.4.5 → 1.4.6. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 26 | 1853.8 → 2061.0 (+11.18%) | 849.3 → 826.0 (-2.75%) | 430.8 → 377.6 (-12.35%) | 2271.1 → 1933.1 (-14.88%) |
| macOS 15 | 1705.2 → 1772.6 (+3.96%) | 907.0 → 906.2 (-0.08%) | 415.3 → 397.1 (-4.37%) | 2192.8 → 2054.5 (-6.31%) |

## Opening files through the Apple viewer

The [file probe](../tools/stage25_mac_io.cpp) opens each input through the viewer’s native Media constructor. Each case ran in both orders, one alternating group per input. This is a different measurement from decoding the entire in-memory CPV-2 suite or starting the viewer and drawing through AppKit. Times are in ms. SD is the population standard deviation across four run medians. The repeated p95 is the mean of the slowest of five opens in each run.

### macOS 15 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 57.66 → 72.00 (+24.9%) | 0.48 → 0.51 (+6.5%) | 0.64 → 0.74 (+15.8%) | 0.02 → 0.03 |
| JPEG 24 MP progressive | 169.95 → 154.31 (-9.2%) | 139.94 → 151.33 (+8.1%) | 148.81 → 168.00 (+12.9%) | 7.11 → 15.69 |
| JPEG 48 MP baseline | 69.83 → 67.04 (-4.0%) | 65.88 → 65.10 (-1.2%) | 68.66 → 70.52 (+2.7%) | 3.96 → 4.04 |
| PNG 4 MP RGB | 19.65 → 18.99 (-3.4%) | 0.08 → 0.08 (+0.0%) | 0.16 → 0.12 (-23.0%) | 0.01 → 0.01 |
| PNG 12 MP RGBA | 35.86 → 39.71 (+10.7%) | 0.78 → 0.75 (-4.5%) | 0.90 → 0.92 (+2.7%) | 0.04 → 0.01 |
| WebP 4 MP lossless | 13.60 → 13.25 (-2.6%) | 0.13 → 0.15 (+17.6%) | 0.24 → 0.27 (+14.8%) | 0.01 → 0.03 |
| WebP 12 MP lossy | 87.09 → 90.21 (+3.6%) | 0.17 → 0.22 (+31.7%) | 0.26 → 0.28 (+10.3%) | 0.02 → 0.04 |
| HEIC 12 MP 8-bit | 107.69 → 112.71 (+4.7%) | 0.09 → 0.11 (+15.7%) | 0.16 → 0.15 (-6.9%) | 0.02 → 0.04 |
| HEIC 48 MP 10-bit | 374.24 → 417.21 (+11.5%) | 400.45 → 384.78 (-3.9%) | 447.56 → 400.80 (-10.4%) | 33.58 → 7.36 |
| AVIF 4 MP 8-bit | 118.02 → 111.30 (-5.7%) | 0.10 → 0.08 (-14.9%) | 0.30 → 0.14 (-54.6%) | 0.01 → 0.01 |
| AVIF 12 MP 10-bit | 259.69 → 263.30 (+1.4%) | 0.18 → 0.18 (+1.7%) | 0.27 → 0.24 (-10.6%) | 0.01 → 0.05 |
| JPEG XL 12 MP lossy | 47.93 → 56.03 (+16.9%) | 0.15 → 0.16 (+4.9%) | 0.26 → 0.23 (-10.5%) | 0.01 → 0.02 |
| JPEG XL 24 MP lossless | 233.12 → 235.37 (+1.0%) | 223.54 → 226.31 (+1.2%) | 234.16 → 234.07 (-0.0%) | 0.52 → 0.70 |
| BMP 12 MP | 27.81 → 26.88 (-3.3%) | 15.80 → 15.28 (-3.3%) | 18.69 → 17.42 (-6.8%) | 1.26 → 0.66 |
| BMP 48 MP | 83.01 → 94.28 (+13.6%) | 59.23 → 61.19 (+3.3%) | 64.99 → 67.96 (+4.6%) | 2.80 → 2.98 |

### macOS 26 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 80.34 → 83.05 (+3.4%) | 0.60 → 0.51 (-14.7%) | 0.87 → 0.94 (+7.3%) | 0.06 → 0.10 |
| JPEG 24 MP progressive | 211.38 → 276.24 (+30.7%) | 146.83 → 159.36 (+8.5%) | 165.11 → 183.41 (+11.1%) | 24.82 → 33.78 |
| JPEG 48 MP baseline | 101.75 → 120.84 (+18.8%) | 74.71 → 77.42 (+3.6%) | 88.38 → 98.14 (+11.0%) | 22.19 → 21.32 |
| PNG 4 MP RGB | 19.21 → 21.24 (+10.6%) | 0.11 → 0.13 (+11.6%) | 0.30 → 0.19 (-35.6%) | 0.04 → 0.03 |
| PNG 12 MP RGBA | 51.63 → 54.82 (+6.2%) | 0.84 → 0.68 (-19.6%) | 1.41 → 1.13 (-19.9%) | 0.20 → 0.18 |
| WebP 4 MP lossless | 15.12 → 16.56 (+9.5%) | 0.19 → 0.18 (-5.7%) | 0.37 → 0.28 (-23.4%) | 0.03 → 0.02 |
| WebP 12 MP lossy | 118.00 → 103.46 (-12.3%) | 0.22 → 0.22 (+1.2%) | 0.32 → 0.36 (+14.3%) | 0.02 → 0.01 |
| HEIC 12 MP 8-bit | 115.01 → 125.30 (+8.9%) | 0.07 → 0.11 (+60.2%) | 0.10 → 0.14 (+43.7%) | 0.02 → 0.01 |
| HEIC 48 MP 10-bit | 399.00 → 466.11 (+16.8%) | 369.96 → 342.39 (-7.5%) | 436.38 → 416.33 (-4.6%) | 28.57 → 24.06 |
| AVIF 4 MP 8-bit | 120.54 → 113.71 (-5.7%) | 0.10 → 0.08 (-19.3%) | 0.16 → 0.13 (-15.4%) | 0.01 → 0.02 |
| AVIF 12 MP 10-bit | 226.54 → 233.22 (+2.9%) | 0.18 → 0.17 (-3.8%) | 0.22 → 0.21 (-6.7%) | 0.02 → 0.02 |
| JPEG XL 12 MP lossy | 53.07 → 49.04 (-7.6%) | 0.14 → 0.15 (+8.8%) | 0.22 → 0.24 (+7.6%) | 0.02 → 0.02 |
| JPEG XL 24 MP lossless | 243.77 → 288.81 (+18.5%) | 193.69 → 183.41 (-5.3%) | 200.06 → 202.77 (+1.4%) | 10.67 → 15.88 |
| BMP 12 MP | 18.81 → 26.69 (+41.9%) | 12.46 → 12.10 (-2.9%) | 13.15 → 12.77 (-2.9%) | 0.77 → 0.42 |
| BMP 48 MP | 79.59 → 81.90 (+2.9%) | 49.22 → 49.09 (-0.3%) | 59.48 → 50.65 (-14.8%) | 3.77 → 4.38 |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.4.5 → 1.4.6 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 81.10 → 76.73 | 81.56 → 81.90 | 84.24 → 87.83 |
| Windows ARM64 | 72.92 → 77.21 | 53.55 → 52.22 | 56.15 → 56.38 |
| macOS arm64 | 1012.39 → 400.81 | 521.64 → 398.31 | 774.08 → 782.00 |

The native 1.4.6 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.89 | 7.89 | 1063.38 |
| Windows ARM64 | 9.39 | 9.43 | 9.43 | 612.485 |
| macOS arm64 | 6.33 | 6.33 | 6.33 | 548.065 |

## Binary sizes

KiB, 1.4.5 → 1.4.6. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7059.5 → 7100.5 | 4938.5 → 4979.5 | 13474.5 → 13556.5 | 460.5 → 460.5 |
| Windows ARM64 | 6622.0 → 6661.5 | 4483.5 → 4522.5 | 12567.5 → 12646.0 | 459.5 → 459.5 |
| macOS arm64 | 6228.3 → 6308.1 | 5593.0 → 5654.7 | 5966.0 → 6032.3 | — |

## Native regression

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 203 | 0 |
| Windows ARM64 | 203 | 0 |
| macOS 26 arm64 | 199 | 0 |
| Linux x64 | 197 | 0 |
| Linux ARM64 | 197 | 0 |
| macOS 15 arm64 | 199 | 0 |
| **Total** | **1198** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

## Performance

The reference is 1.4.5. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.4.6. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 7763 64-Core Processor | 16359.20 → 16653.31 (+1.8%) | 19927.07 → 19630.19 (-1.5%) | 61925.83 → 60650.18 (-2.1%) | 19060.58 → 19264.92 (+1.1%) | 584.44 → 584.22 (-0.0%) |
| Windows ARM64 | Cobalt 100 | 23462.54 → 23479.37 (+0.1%) | 27010.70 → 21877.54 (-19.0%) | 132359.93 → 106617.47 (-19.4%) | 28288.20 → 26978.33 (-4.6%) | 583.00 → 586.55 (+0.6%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 31283.80 → 33603.60 (+7.4%) | 34950.48 → 38431.01 (+10.0%) | 127138.16 → 143593.19 (+12.9%) | 36371.70 → 39346.23 (+8.2%) | 1089.23 → 1091.08 (+0.2%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 28409.54 → 28009.01 (-1.4%) | 32977.55 → 36233.12 (+9.9%) | 124916.67 → 138476.31 (+10.9%) | 33410.13 → 33669.63 (+0.8%) | 1039.02 → 1025.80 (-1.3%) |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The HEIC and AVIF thumbnail cases are 12 MP and 4 MP respectively, both 8-bit. JPEG XL is 12 MP lossy. The labels correspond to CPV-2 inputs 4, 7, 9 and 11. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 26 arm64 | PNG 96 px | 40.82 → 43.46 (+6.5%) | 39.69 → 0.47 (-98.8%) | 45.00 → 0.68 (-98.5%) | 6.64 → 0.24 |
| macOS 26 arm64 | PNG 128 px | 72.55 → 43.27 (-40.4%) | 45.82 → 0.75 (-98.4%) | 55.75 → 1.06 (-98.1%) | 9.43 → 0.23 |
| macOS 26 arm64 | PNG 256 px | 44.34 → 50.23 (+13.3%) | 43.52 → 0.73 (-98.3%) | 57.03 → 1.41 (-97.5%) | 7.82 → 0.22 |
| macOS 26 arm64 | PNG 512 px | 41.82 → 44.57 (+6.6%) | 58.68 → 0.53 (-99.1%) | 89.93 → 0.78 (-99.1%) | 32.01 → 0.20 |
| macOS 26 arm64 | PNG 1024 px | 53.72 → 48.10 (-10.5%) | 42.86 → 0.74 (-98.3%) | 51.07 → 1.69 (-96.7%) | 7.13 → 0.31 |
| macOS 26 arm64 | HEIC 96 px | 83.42 → 89.49 (+7.3%) | 85.18 → 86.72 (+1.8%) | 105.23 → 103.63 (-1.5%) | 11.27 → 5.98 |
| macOS 26 arm64 | HEIC 128 px | 77.81 → 87.05 (+11.9%) | 85.82 → 94.47 (+10.1%) | 91.79 → 99.36 (+8.2%) | 11.21 → 16.20 |
| macOS 26 arm64 | HEIC 256 px | 90.80 → 92.17 (+1.5%) | 84.38 → 94.44 (+11.9%) | 102.78 → 117.78 (+14.6%) | 10.21 → 15.33 |
| macOS 26 arm64 | HEIC 512 px | 80.31 → 83.42 (+3.9%) | 85.28 → 88.60 (+3.9%) | 98.71 → 93.06 (-5.7%) | 8.50 → 10.76 |
| macOS 26 arm64 | HEIC 1024 px | 88.90 → 96.62 (+8.7%) | 100.28 → 100.90 (+0.6%) | 108.24 → 109.32 (+1.0%) | 15.67 → 12.16 |
| macOS 26 arm64 | AVIF 96 px | 113.16 → 117.95 (+4.2%) | 131.33 → 116.39 (-11.4%) | 156.56 → 135.57 (-13.4%) | 25.51 → 17.45 |
| macOS 26 arm64 | AVIF 128 px | 112.26 → 112.29 (+0.0%) | 134.93 → 111.18 (-17.6%) | 141.42 → 134.03 (-5.2%) | 31.34 → 11.31 |
| macOS 26 arm64 | AVIF 256 px | 110.84 → 114.69 (+3.5%) | 125.46 → 117.75 (-6.1%) | 145.70 → 136.68 (-6.2%) | 25.15 → 15.94 |
| macOS 26 arm64 | AVIF 512 px | 112.69 → 119.69 (+6.2%) | 131.64 → 123.37 (-6.3%) | 178.20 → 148.72 (-16.5%) | 27.40 → 28.00 |
| macOS 26 arm64 | AVIF 1024 px | 110.17 → 108.72 (-1.3%) | 122.81 → 108.10 (-12.0%) | 135.95 → 113.46 (-16.5%) | 20.54 → 8.92 |
| macOS 26 arm64 | JPEG XL 96 px | 66.19 → 39.31 (-40.6%) | 53.23 → 45.55 (-14.4%) | 68.64 → 51.96 (-24.3%) | 17.27 → 7.94 |
| macOS 26 arm64 | JPEG XL 128 px | 53.55 → 44.61 (-16.7%) | 50.19 → 39.55 (-21.2%) | 63.83 → 47.50 (-25.6%) | 14.93 → 4.87 |
| macOS 26 arm64 | JPEG XL 256 px | 50.70 → 47.15 (-7.0%) | 49.77 → 41.33 (-16.9%) | 61.86 → 53.00 (-14.3%) | 14.20 → 6.87 |
| macOS 26 arm64 | JPEG XL 512 px | 51.39 → 43.46 (-15.4%) | 46.17 → 43.34 (-6.1%) | 52.19 → 47.08 (-9.8%) | 12.65 → 2.68 |
| macOS 26 arm64 | JPEG XL 1024 px | 50.98 → 49.19 (-3.5%) | 56.51 → 47.77 (-15.5%) | 61.49 → 54.12 (-12.0%) | 11.79 → 5.23 |
| macOS 15 arm64 | PNG 96 px | 33.50 → 31.54 (-5.9%) | 31.94 → 0.48 (-98.5%) | 33.21 → 0.66 (-98.0%) | 0.16 → 0.06 |
| macOS 15 arm64 | PNG 128 px | 32.08 → 30.74 (-4.2%) | 30.80 → 0.47 (-98.5%) | 32.50 → 0.68 (-97.9%) | 1.04 → 0.03 |
| macOS 15 arm64 | PNG 256 px | 32.50 → 31.38 (-3.4%) | 31.79 → 0.48 (-98.5%) | 36.02 → 0.77 (-97.9%) | 0.34 → 0.06 |
| macOS 15 arm64 | PNG 512 px | 34.45 → 30.50 (-11.5%) | 32.54 → 0.56 (-98.3%) | 36.91 → 0.74 (-98.0%) | 1.04 → 0.07 |
| macOS 15 arm64 | PNG 1024 px | 36.62 → 33.32 (-9.0%) | 33.73 → 1.00 (-97.0%) | 36.05 → 1.20 (-96.7%) | 1.65 → 0.07 |
| macOS 15 arm64 | HEIC 96 px | 107.38 → 103.07 (-4.0%) | 100.31 → 104.17 (+3.8%) | 108.74 → 111.03 (+2.1%) | 5.40 → 12.60 |
| macOS 15 arm64 | HEIC 128 px | 112.71 → 96.82 (-14.1%) | 105.38 → 103.31 (-2.0%) | 110.37 → 107.38 (-2.7%) | 9.15 → 9.91 |
| macOS 15 arm64 | HEIC 256 px | 100.96 → 102.48 (+1.5%) | 102.01 → 111.40 (+9.2%) | 114.22 → 131.35 (+15.0%) | 4.23 → 13.41 |
| macOS 15 arm64 | HEIC 512 px | 100.94 → 98.90 (-2.0%) | 100.50 → 101.78 (+1.3%) | 107.38 → 106.06 (-1.2%) | 4.68 → 7.17 |
| macOS 15 arm64 | HEIC 1024 px | 107.31 → 105.73 (-1.5%) | 108.80 → 108.99 (+0.2%) | 117.04 → 116.12 (-0.8%) | 8.25 → 7.26 |
| macOS 15 arm64 | AVIF 96 px | 113.78 → 109.25 (-4.0%) | 110.91 → 109.90 (-0.9%) | 117.43 → 118.38 (+0.8%) | 3.38 → 1.42 |
| macOS 15 arm64 | AVIF 128 px | 112.84 → 117.34 (+4.0%) | 111.93 → 114.57 (+2.4%) | 122.19 → 125.42 (+2.6%) | 3.86 → 9.32 |
| macOS 15 arm64 | AVIF 256 px | 110.31 → 109.22 (-1.0%) | 112.94 → 109.47 (-3.1%) | 122.77 → 112.55 (-8.3%) | 6.33 → 0.21 |
| macOS 15 arm64 | AVIF 512 px | 116.88 → 125.50 (+7.4%) | 115.00 → 110.33 (-4.1%) | 125.90 → 116.39 (-7.6%) | 7.74 → 0.82 |
| macOS 15 arm64 | AVIF 1024 px | 115.91 → 114.51 (-1.2%) | 114.04 → 114.38 (+0.3%) | 117.69 → 117.25 (-0.4%) | 0.75 → 1.28 |
| macOS 15 arm64 | JPEG XL 96 px | 46.89 → 48.83 (+4.1%) | 48.20 → 48.63 (+0.9%) | 50.24 → 55.25 (+10.0%) | 1.37 → 3.99 |
| macOS 15 arm64 | JPEG XL 128 px | 46.57 → 46.15 (-0.9%) | 48.15 → 46.09 (-4.3%) | 51.48 → 51.59 (+0.2%) | 4.25 → 2.26 |
| macOS 15 arm64 | JPEG XL 256 px | 45.42 → 50.70 (+11.6%) | 45.73 → 49.50 (+8.2%) | 50.47 → 58.87 (+16.6%) | 0.61 → 6.33 |
| macOS 15 arm64 | JPEG XL 512 px | 48.04 → 47.74 (-0.6%) | 46.04 → 48.50 (+5.3%) | 49.63 → 54.60 (+10.0%) | 2.18 → 3.53 |
| macOS 15 arm64 | JPEG XL 1024 px | 54.82 → 55.44 (+1.1%) | 58.40 → 54.72 (-6.3%) | 60.38 → 62.77 (+4.0%) | 8.70 → 3.39 |

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. Throughput is in GPix/s. Both versions report the recorded rate directly in this unit. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 67.68 → 66.68 (-1.5%) | 69.11 → 67.52 (-2.3%) | 0.08 → 0.30 | 0.177297 → 0.179979 (+1.5%) |
| JPEG 24 MP progressive | 234.46 → 232.94 (-0.6%) | 241.08 → 239.41 (-0.7%) | 2.22 → 5.14 | 0.102373 → 0.103080 (+0.7%) |
| JPEG 48 MP baseline | 135.92 → 135.37 (-0.4%) | 145.24 → 149.42 (+2.9%) | 0.40 → 0.76 | 0.353140 → 0.354602 (+0.4%) |
| PNG 4 MP RGB | 12.17 → 12.20 (+0.2%) | 13.67 → 12.52 (-8.4%) | 0.19 → 0.08 | 0.328646 → 0.327821 (-0.3%) |
| PNG 12 MP RGBA | 70.94 → 69.58 (-1.9%) | 74.75 → 75.07 (+0.4%) | 0.20 → 0.55 | 0.169155 → 0.172476 (+2.0%) |
| WebP 4 MP lossless | 6.34 → 6.37 (+0.4%) | 6.51 → 6.67 (+2.6%) | 0.02 → 0.06 | 0.630429 → 0.628136 (-0.4%) |
| WebP 12 MP lossy | 138.26 → 138.17 (-0.1%) | 154.36 → 143.92 (-6.8%) | 0.35 → 0.63 | 0.086791 → 0.086851 (+0.1%) |
| HEIC 12 MP 8-bit | 171.42 → 157.96 (-7.9%) | 179.29 → 167.92 (-6.3%) | 10.05 → 1.94 | 0.070245 → 0.075980 (+8.2%) |
| HEIC 48 MP 10-bit | 732.13 → 678.06 (-7.4%) | 740.35 → 686.40 (-7.3%) | 40.33 → 6.94 | 0.065762 → 0.070798 (+7.7%) |
| AVIF 4 MP 8-bit | 221.62 → 222.76 (+0.5%) | 227.81 → 229.41 (+0.7%) | 2.08 → 0.07 | 0.018050 → 0.017957 (-0.5%) |
| AVIF 12 MP 10-bit | 449.10 → 453.55 (+1.0%) | 459.44 → 469.84 (+2.3%) | 3.79 → 1.23 | 0.026722 → 0.026458 (-1.0%) |
| JPEG XL 12 MP lossy | 65.08 → 65.51 (+0.6%) | 73.35 → 72.46 (-1.2%) | 0.15 → 0.14 | 0.184378 → 0.183190 (-0.6%) |
| JPEG XL 24 MP lossless | 220.32 → 221.66 (+0.6%) | 230.32 → 233.25 (+1.3%) | 1.62 → 4.18 | 0.108937 → 0.108314 (-0.6%) |
| BMP 12 MP | 8.38 → 8.41 (+0.4%) | 8.66 → 8.59 (-0.8%) | 0.13 → 0.03 | 1.433122 → 1.426420 (-0.5%) |
| BMP 48 MP | 34.78 → 33.46 (-3.8%) | 36.53 → 38.14 (+4.4%) | 1.73 → 0.06 | 1.383458 → 1.434585 (+3.7%) |
| JPEG 256 px | 21.53 → 21.67 (+0.6%) | 21.79 → 21.84 (+0.2%) | 0.09 → 0.07 | 0.002283 → 0.002268 (-0.6%) |
| PNG 256 px | 56.71 → 58.42 (+3.0%) | 57.46 → 59.08 (+2.8%) | 0.00 → 0.14 | 0.000867 → 0.000841 (-2.9%) |
| WebP 256 px | 145.21 → 145.72 (+0.4%) | 149.30 → 151.60 (+1.5%) | 0.36 → 0.29 | 0.000338 → 0.000337 (-0.4%) |
| HEIC 256 px | 168.00 → 170.24 (+1.3%) | 176.03 → 180.99 (+2.8%) | 0.73 → 1.03 | 0.000293 → 0.000289 (-1.3%) |
| AVIF 256 px | 227.62 → 227.13 (-0.2%) | 233.05 → 236.49 (+1.5%) | 4.39 → 0.55 | 0.000288 → 0.000289 (+0.2%) |
| JPEG XL 256 px | 72.65 → 72.54 (-0.1%) | 77.05 → 79.28 (+2.9%) | 1.13 → 0.40 | 0.000677 → 0.000678 (+0.1%) |
| GIF 256 px | 1.83 → 1.82 (-0.3%) | 1.86 → 1.88 (+1.3%) | 0.01 → 0.02 | 0.026917 → 0.026991 (+0.3%) |
| Animated WebP 256 px | 12.24 → 12.96 (+5.9%) | 12.42 → 13.26 (+6.8%) | 0.08 → 0.67 | 0.003012 → 0.002852 (-5.3%) |
| APNG 256 px | 8.76 → 9.08 (+3.7%) | 8.88 → 9.41 (+5.9%) | 0.02 → 0.21 | 0.004209 → 0.004060 (-3.5%) |
| BMP 256 px | 10.53 → 10.66 (+1.2%) | 11.05 → 11.02 (-0.3%) | 0.09 → 0.30 | 0.004666 → 0.004613 (-1.1%) |
| GIF 800 x 600 | 4.10 → 4.21 (+2.6%) | 4.21 → 4.40 (+4.4%) | 0.04 → 0.10 | 1.403961 → 1.369113 (-2.5%) |
| Animated WebP 1080p | 34.21 → 34.53 (+0.9%) | 36.98 → 36.16 (-2.2%) | 0.19 → 0.09 | 0.727411 → 0.720635 (-0.9%) |
| APNG 1080p | 36.56 → 37.59 (+2.8%) | 39.96 → 42.19 (+5.6%) | 0.03 → 0.16 | 0.680557 → 0.661920 (-2.7%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 57.85 → 58.08 (+0.4%) | 59.03 → 58.54 (-0.8%) | 0.19 → 0.37 | 0.207448 → 0.206634 (-0.4%) |
| JPEG 24 MP progressive | 158.45 → 159.03 (+0.4%) | 159.91 → 159.84 (-0.0%) | 1.55 → 0.50 | 0.151484 → 0.150915 (-0.4%) |
| JPEG 48 MP baseline | 85.76 → 86.51 (+0.9%) | 87.62 → 91.57 (+4.5%) | 0.63 → 0.34 | 0.559731 → 0.554858 (-0.9%) |
| PNG 4 MP RGB | 8.46 → 8.54 (+1.0%) | 8.55 → 8.58 (+0.4%) | 0.03 → 0.04 | 0.472818 → 0.468236 (-1.0%) |
| PNG 12 MP RGBA | 56.64 → 57.00 (+0.6%) | 57.49 → 57.66 (+0.3%) | 0.31 → 0.32 | 0.211881 → 0.210549 (-0.6%) |
| WebP 4 MP lossless | 2.66 → 2.68 (+0.7%) | 2.78 → 2.73 (-1.7%) | 0.00 → 0.03 | 1.503731 → 1.494167 (-0.6%) |
| WebP 12 MP lossy | 83.84 → 82.40 (-1.7%) | 89.09 → 82.66 (-7.2%) | 0.42 → 0.13 | 0.143136 → 0.145640 (+1.7%) |
| HEIC 12 MP 8-bit | 130.93 → 126.61 (-3.3%) | 135.29 → 127.60 (-5.7%) | 2.33 → 0.20 | 0.091679 → 0.094782 (+3.4%) |
| HEIC 48 MP 10-bit | 512.13 → 512.16 (+0.0%) | 518.89 → 513.88 (-1.0%) | 0.56 → 0.15 | 0.093726 → 0.093721 (-0.0%) |
| AVIF 4 MP 8-bit | 174.51 → 174.11 (-0.2%) | 174.79 → 174.69 (-0.1%) | 0.24 → 0.23 | 0.022921 → 0.022974 (+0.2%) |
| AVIF 12 MP 10-bit | 329.03 → 329.61 (+0.2%) | 330.31 → 334.45 (+1.3%) | 0.67 → 0.59 | 0.036471 → 0.036407 (-0.2%) |
| JPEG XL 12 MP lossy | 39.83 → 39.57 (-0.7%) | 40.15 → 39.79 (-0.9%) | 0.00 → 0.28 | 0.301286 → 0.303305 (+0.7%) |
| JPEG XL 24 MP lossless | 156.49 → 157.45 (+0.6%) | 157.61 → 175.97 (+11.7%) | 0.08 → 1.04 | 0.153365 → 0.152434 (-0.6%) |
| BMP 12 MP | 6.47 → 6.56 (+1.4%) | 6.80 → 7.26 (+6.8%) | 0.08 → 0.16 | 1.854472 → 1.829070 (-1.4%) |
| BMP 48 MP | 26.26 → 26.11 (-0.6%) | 27.42 → 26.82 (-2.2%) | 0.61 → 0.50 | 1.828922 → 1.838712 (+0.5%) |
| JPEG 256 px | 18.49 → 18.60 (+0.6%) | 18.64 → 18.69 (+0.2%) | 0.06 → 0.07 | 0.002658 → 0.002642 (-0.6%) |
| PNG 256 px | 54.00 → 53.07 (-1.7%) | 54.22 → 53.15 (-2.0%) | 0.24 → 0.01 | 0.000910 → 0.000926 (+1.7%) |
| WebP 256 px | 94.11 → 86.24 (-8.4%) | 102.16 → 87.89 (-14.0%) | 8.43 → 0.29 | 0.000527 → 0.000570 (+8.2%) |
| HEIC 256 px | 143.54 → 133.79 (-6.8%) | 153.66 → 134.16 (-12.7%) | 9.89 → 0.26 | 0.000344 → 0.000367 (+6.8%) |
| AVIF 256 px | 180.78 → 181.24 (+0.3%) | 182.31 → 186.29 (+2.2%) | 0.03 → 1.46 | 0.000363 → 0.000362 (-0.2%) |
| JPEG XL 256 px | 43.29 → 54.39 (+25.6%) | 44.18 → 66.86 (+51.3%) | 0.48 → 11.74 | 0.001136 → 0.000948 (-16.5%) |
| GIF 256 px | 0.91 → 3.64 (+300.3%) | 1.03 → 5.64 (+447.6%) | 0.01 → 2.73 | 0.053990 → 0.030612 (-43.3%) |
| Animated WebP 256 px | 7.76 → 14.68 (+89.2%) | 8.18 → 17.02 (+108.1%) | 0.27 → 7.01 | 0.004758 → 0.003256 (-31.6%) |
| APNG 256 px | 7.52 → 9.10 (+21.1%) | 7.60 → 9.38 (+23.5%) | 0.12 → 1.70 | 0.004906 → 0.004197 (-14.5%) |
| BMP 256 px | 8.77 → 23.90 (+172.7%) | 9.76 → 42.17 (+332.2%) | 0.46 → 15.17 | 0.005622 → 0.003444 (-38.7%) |
| GIF 800 x 600 | 1.90 → 3.13 (+64.9%) | 2.01 → 11.30 (+462.3%) | 0.06 → 1.26 | 3.037854 → 2.199352 (-27.6%) |
| Animated WebP 1080p | 11.24 → 14.42 (+28.2%) | 11.69 → 18.72 (+60.2%) | 0.00 → 3.19 | 2.213237 → 1.814603 (-18.0%) |
| APNG 1080p | 24.64 → 27.64 (+12.2%) | 24.92 → 32.80 (+31.6%) | 0.07 → 2.97 | 1.009715 → 0.910729 (-9.8%) |

### macOS 26 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 45.45 → 42.81 (-5.8%) | 54.36 → 46.89 (-13.7%) | 8.80 → 7.42 | 0.274108 → 0.289034 (+5.4%) |
| JPEG 24 MP progressive | 141.30 → 130.27 (-7.8%) | 159.46 → 152.96 (-4.1%) | 28.63 → 23.26 | 0.175861 → 0.190481 (+8.3%) |
| JPEG 48 MP baseline | 67.15 → 62.37 (-7.1%) | 110.24 → 71.10 (-35.5%) | 7.25 → 16.37 | 0.723176 → 0.826959 (+14.4%) |
| PNG 4 MP RGB | 5.05 → 5.75 (+13.8%) | 6.73 → 7.48 (+11.0%) | 0.57 → 2.54 | 0.802960 → 0.800874 (-0.3%) |
| PNG 12 MP RGBA | 37.89 → 34.50 (-9.0%) | 42.80 → 37.13 (-13.3%) | 2.51 → 1.64 | 0.318075 → 0.348666 (+9.6%) |
| WebP 4 MP lossless | 1.91 → 1.58 (-17.6%) | 2.27 → 2.28 (+0.7%) | 0.39 → 0.13 | 2.167914 → 2.555519 (+17.9%) |
| WebP 12 MP lossy | 81.05 → 75.56 (-6.8%) | 111.73 → 80.50 (-28.0%) | 3.94 → 6.87 | 0.148425 → 0.160128 (+7.9%) |
| HEIC 12 MP 8-bit | 92.64 → 90.50 (-2.3%) | 129.06 → 105.08 (-18.6%) | 12.84 → 20.11 | 0.132015 → 0.139279 (+5.5%) |
| HEIC 48 MP 10-bit | 387.55 → 363.81 (-6.1%) | 409.85 → 388.70 (-5.2%) | 52.95 → 63.89 | 0.126249 → 0.135678 (+7.5%) |
| AVIF 4 MP 8-bit | 115.78 → 126.58 (+9.3%) | 124.21 → 134.85 (+8.6%) | 12.29 → 28.84 | 0.034956 → 0.033036 (-5.5%) |
| AVIF 12 MP 10-bit | 230.00 → 213.29 (-7.3%) | 275.84 → 253.87 (-8.0%) | 12.64 → 29.22 | 0.052330 → 0.057392 (+9.7%) |
| JPEG XL 12 MP lossy | 46.22 → 46.92 (+1.5%) | 53.89 → 64.31 (+19.3%) | 5.99 → 6.74 | 0.263511 → 0.261012 (-0.9%) |
| JPEG XL 24 MP lossless | 242.89 → 206.59 (-14.9%) | 281.18 → 227.02 (-19.3%) | 37.56 → 4.36 | 0.101231 → 0.116222 (+14.8%) |
| BMP 12 MP | 4.27 → 3.73 (-12.5%) | 5.08 → 4.50 (-11.4%) | 0.40 → 0.35 | 2.837599 → 3.242541 (+14.3%) |
| BMP 48 MP | 15.87 → 13.51 (-14.8%) | 19.01 → 16.76 (-11.9%) | 1.62 → 1.08 | 3.057270 → 3.573667 (+16.9%) |
| JPEG 256 px | 20.49 → 20.77 (+1.4%) | 24.92 → 26.28 (+5.5%) | 0.94 → 1.41 | 0.002404 → 0.002378 (-1.1%) |
| PNG 256 px | 39.80 → 34.37 (-13.6%) | 49.34 → 35.59 (-27.9%) | 4.75 → 1.45 | 0.001252 → 0.001433 (+14.4%) |
| WebP 256 px | 80.48 → 80.63 (+0.2%) | 86.66 → 93.47 (+7.9%) | 5.17 → 7.55 | 0.000613 → 0.000615 (+0.2%) |
| HEIC 256 px | 91.07 → 90.79 (-0.3%) | 99.65 → 103.78 (+4.2%) | 6.48 → 9.67 | 0.000543 → 0.000548 (+0.9%) |
| AVIF 256 px | 122.94 → 122.78 (-0.1%) | 160.59 → 136.62 (-14.9%) | 12.89 → 26.07 | 0.000540 → 0.000555 (+2.7%) |
| JPEG XL 256 px | 48.02 → 41.32 (-14.0%) | 54.57 → 45.98 (-15.8%) | 8.36 → 5.38 | 0.001056 → 0.001209 (+14.5%) |
| GIF 256 px | 0.83 → 0.74 (-11.1%) | 0.96 → 0.93 (-3.6%) | 0.16 → 0.09 | 0.061253 → 0.067758 (+10.6%) |
| Animated WebP 256 px | 4.06 → 3.60 (-11.3%) | 4.74 → 3.82 (-19.4%) | 0.75 → 0.63 | 0.009378 → 0.010565 (+12.7%) |
| APNG 256 px | 6.76 → 4.87 (-27.9%) | 7.83 → 5.72 (-26.9%) | 1.43 → 0.68 | 0.005707 → 0.007696 (+34.8%) |
| BMP 256 px | 5.40 → 4.77 (-11.6%) | 7.07 → 5.39 (-23.6%) | 1.45 → 0.73 | 0.009665 → 0.010542 (+9.1%) |
| GIF 800 x 600 | 1.97 → 1.66 (-15.4%) | 2.52 → 1.90 (-24.6%) | 0.45 → 0.27 | 3.086546 → 3.544395 (+14.8%) |
| Animated WebP 1080p | 13.37 → 11.53 (-13.8%) | 14.60 → 12.80 (-12.3%) | 1.27 → 0.52 | 1.878124 → 2.163173 (+15.2%) |
| APNG 1080p | 24.00 → 21.96 (-8.5%) | 26.78 → 24.37 (-9.0%) | 2.53 → 1.48 | 1.048856 → 1.138173 (+8.5%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 46.02 → 42.96 (-6.7%) | 57.29 → 46.89 (-18.2%) | 7.66 → 7.38 | 0.268146 → 0.286624 (+6.9%) |
| JPEG 24 MP progressive | 151.34 → 146.95 (-2.9%) | 187.40 → 157.20 (-16.1%) | 21.41 → 10.49 | 0.161831 → 0.164120 (+1.4%) |
| JPEG 48 MP baseline | 85.50 → 80.52 (-5.8%) | 107.01 → 101.64 (-5.0%) | 24.86 → 14.03 | 0.613899 → 0.612678 (-0.2%) |
| PNG 4 MP RGB | 5.60 → 6.09 (+8.7%) | 6.08 → 6.90 (+13.4%) | 1.23 → 0.55 | 0.749958 → 0.662639 (-11.6%) |
| PNG 12 MP RGBA | 37.11 → 35.00 (-5.7%) | 41.85 → 39.68 (-5.2%) | 5.92 → 2.71 | 0.330962 → 0.345070 (+4.3%) |
| WebP 4 MP lossless | 2.26 → 2.43 (+7.2%) | 2.81 → 2.99 (+6.2%) | 0.08 → 0.15 | 1.770308 → 1.655786 (-6.5%) |
| WebP 12 MP lossy | 84.04 → 87.75 (+4.4%) | 120.12 → 100.62 (-16.2%) | 12.02 → 8.76 | 0.145613 → 0.138147 (-5.1%) |
| HEIC 12 MP 8-bit | 118.57 → 100.51 (-15.2%) | 159.67 → 123.55 (-22.6%) | 29.84 → 10.40 | 0.107751 → 0.120586 (+11.9%) |
| HEIC 48 MP 10-bit | 435.81 → 430.91 (-1.1%) | 484.45 → 517.87 (+6.9%) | 75.72 → 40.09 | 0.113320 → 0.112297 (-0.9%) |
| AVIF 4 MP 8-bit | 116.67 → 132.13 (+13.2%) | 134.56 → 172.53 (+28.2%) | 17.31 → 30.37 | 0.035059 → 0.031717 (-9.5%) |
| AVIF 12 MP 10-bit | 232.10 → 253.63 (+9.3%) | 249.61 → 283.85 (+13.7%) | 24.11 → 5.37 | 0.052220 → 0.047334 (-9.4%) |
| JPEG XL 12 MP lossy | 41.97 → 44.76 (+6.7%) | 46.83 → 49.77 (+6.3%) | 4.53 → 2.19 | 0.289568 → 0.268686 (-7.2%) |
| JPEG XL 24 MP lossless | 237.96 → 229.35 (-3.6%) | 276.05 → 236.89 (-14.2%) | 10.64 → 12.18 | 0.101058 → 0.104936 (+3.8%) |
| BMP 12 MP | 6.33 → 6.57 (+3.9%) | 7.38 → 7.42 (+0.6%) | 0.77 → 0.58 | 1.923377 → 1.840290 (-4.3%) |
| BMP 48 MP | 30.70 → 30.42 (-0.9%) | 47.27 → 48.30 (+2.2%) | 3.88 → 2.81 | 1.587912 → 1.590627 (+0.2%) |
| JPEG 256 px | 23.97 → 17.91 (-25.3%) | 36.57 → 27.50 (-24.8%) | 4.81 → 1.20 | 0.002127 → 0.002758 (+29.6%) |
| PNG 256 px | 44.72 → 38.51 (-13.9%) | 62.57 → 43.89 (-29.8%) | 8.12 → 7.67 | 0.001142 → 0.001329 (+16.3%) |
| WebP 256 px | 93.98 → 84.33 (-10.3%) | 103.33 → 88.08 (-14.8%) | 6.05 → 6.52 | 0.000525 → 0.000586 (+11.7%) |
| HEIC 256 px | 105.56 → 106.16 (+0.6%) | 116.51 → 117.83 (+1.1%) | 8.26 → 14.98 | 0.000468 → 0.000472 (+0.8%) |
| AVIF 256 px | 120.45 → 111.89 (-7.1%) | 127.66 → 125.34 (-1.8%) | 15.93 → 5.00 | 0.000554 → 0.000587 (+6.0%) |
| JPEG XL 256 px | 46.61 → 41.52 (-10.9%) | 56.32 → 49.82 (-11.5%) | 2.39 → 4.65 | 0.001057 → 0.001197 (+13.2%) |
| GIF 256 px | 1.00 → 0.84 (-16.8%) | 1.37 → 0.95 (-30.3%) | 0.19 → 0.19 | 0.050820 → 0.063095 (+24.2%) |
| Animated WebP 256 px | 5.17 → 4.79 (-7.4%) | 5.49 → 5.74 (+4.5%) | 0.34 → 0.35 | 0.007157 → 0.007741 (+8.2%) |
| APNG 256 px | 5.68 → 6.13 (+7.9%) | 7.14 → 7.37 (+3.2%) | 0.50 → 1.35 | 0.006542 → 0.006278 (-4.0%) |
| BMP 256 px | 4.29 → 4.23 (-1.5%) | 5.27 → 5.01 (-5.0%) | 0.77 → 0.94 | 0.011927 → 0.012386 (+3.8%) |
| GIF 800 x 600 | 1.87 → 1.81 (-3.3%) | 2.21 → 2.14 (-3.2%) | 0.28 → 0.26 | 3.135461 → 3.245441 (+3.5%) |
| Animated WebP 1080p | 14.10 → 12.74 (-9.6%) | 17.96 → 14.24 (-20.7%) | 0.53 → 1.14 | 1.767810 → 1.970052 (+11.4%) |
| APNG 1080p | 24.01 → 20.71 (-13.8%) | 27.88 → 22.09 (-20.8%) | 1.02 → 2.52 | 1.038101 → 1.221014 (+17.6%) |

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.4.6) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52234926760)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.4.5 and skipped the update from 1.4.6.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.4.6-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.6/ClassicPhotoViewer-1.4.6-Windows-ARM64-source.zip) | 1769346 | `745b6c5b4ef916b7c30f4caa605ba8f6c4273fd75c071240fd61b7982d748dcd` |
| [ClassicPhotoViewer-1.4.6-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.6/ClassicPhotoViewer-1.4.6-Windows-x64-AMD64-source.zip) | 1771032 | `b0fe2d7b52463535a94e3054ace1c23bdfb68157fc8951d304ac4a4033fafe64` |
| [ClassicPhotoViewer-1.4.6-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.6/ClassicPhotoViewer-1.4.6-macOS-Apple-silicon-arm64-source.zip) | 1615811 | `e06610e3c360d68ae4a66f87ccb1b7776dd22342a86d94aacfa68c8f3fbafcc2` |
| [ClassicPhotoViewer-1.4.6-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.6/ClassicPhotoViewer-1.4.6-macOS-Apple-silicon-arm64.pkg) | 6177114 | `666a72a835cb411b925fcd55f3ed39216794e526c608ff288575b3dc40eca263` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.6/ClassicPhotoViewerSetup-arm64.exe) | 12949504 | `55ccbc2cf49fab42fcac9ed2596746e5d66a1b4d218e38ff8d7c56d4b8f4b3cc` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.6/ClassicPhotoViewerSetup.exe) | 13881856 | `70b43362bea0f763128654faf3d2525c8958b2bc50b91680c3fc08266a9c018a` |
