# Classic Photo Viewer UI 1.6.4 · Stage 69

[Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.6.4) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage69-1.6.4) · [Roadmap](ROADMAP_AFTER_1.6.0.md) · [Previous measurements](STAGE_68.md)

The same native C++23 code handles colour and thumbnails on Windows x64 (AMD64), Windows ARM64 and Apple silicon. The macOS viewer also reuses verified parts of retired animation surfaces. No new file association, third-party decoder or system imaging codec was added. CPV-2 remains the default and CPV-3 remains optional.

## Time and throughput

The table compares 1.6.4 with 1.6.3 on the same hosted machine in each row. CPV-2 Standard ran twice per version in A B B A order. Percentages compare the two arithmetic means of each group score. Higher throughput is better. We also checked the scalar mode on every shipping target. The [112 individual measurements](stage69-performance.csv) include GPix/s, median and p95 times averaged across the two runs. The [individual CPV-2 runs](stage69-scores.csv) show the variation between repetitions. The built-in score excludes presentation. Short runs on shared hosts are sensitive to scheduling and clock changes.

| Host | Photos | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | +2.71% | +7.13% | -2.25% | +2.64% |
| Windows ARM64 | -0.19% | +11.17% | +4.86% | +1.39% |
| macOS 15 arm64 | +4.03% | +13.15% | +10.56% | +5.55% |
| macOS 26 arm64 | -2.65% | -5.72% | +4.97% | -2.30% |

| Job | Reported processor | 1.6.3 mean peak, MiB | 1.6.4 mean peak, MiB |
| --- | --- | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V74 80-Core Processor | 538.2 | 538.6 |
| Windows ARM64 | Cobalt 100 | 543.8 | 543.9 |
| macOS 15 arm64 | Apple M1 (Virtual) | 807.9 | 818.4 |
| macOS 26 arm64 | Apple M1 (Virtual) | 898.1 | 902.9 |

The biggest Mac thumbnail gains came from APNG and animated WebP. On macOS 15 the time for a warm WebP poster fell from 3.218 to 1.966 ms, and for an APNG poster from 5.033 to 4.232 ms. The corresponding first-decode reductions were 29.0% and 11.2%. The aggregate CPV-2 thumbnail score on macOS 26 regressed by 5.72%, as did photo throughput by 2.65%. In the separate 40-repeat poster test on the same macOS 26 host, the geometric mean of per-format medians fell by 7.0%. GIF improved from 0.298 to 0.281 ms and animated WebP from 1.942 to 1.363 ms. APNG median time fell by 13.5% but its p95 rose by 31.5%. The built-in and standalone workloads differ in scheduling, scoring and repetitions. Windows ARM64 photo throughput was within 0.2% of the previous release. Windows x64 lost 2.25% in the animation group.

The Mac playback queue below measures the current frame and three successors. WebP and APNG median times improved on both Mac versions. GIF on macOS 26 took 1.745 ms instead of 1.634 ms and its p95 increased from 1.986 to 3.561 ms. Holding all twelve frames changes the cost of allocation and scheduling. In that test GIF was 5.8% faster on macOS 26. In the standalone motion test the largest slowdowns were GIF preparation and advancement on macOS 15 (+13.5%) and WebP on macOS 26 (+24.0%). The new span comparison applies to compact APNG and WebP surfaces. GIF uses a different presentation path.

In the camera set, macOS 15 K25 open time rose from 1.495 to 1.683 ms. The additional 26 RAW thumbnails on macOS 26 took 3.8% longer. The times include normal variation on virtual CPUs. The checks cannot predict a particular Mac's frame deadlines or a physical Snapdragon PC's performance.

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.6.3 and B is 1.6.4. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage69-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52818406128)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 16.295 → 16.449 (+0.9%) | 16.198 → 16.256 (+0.4%) | 23.218 → 17.065 (-26.5%) | 3 |
| PNG | 33.473 → 34.301 (+2.5%) | 33.160 → 33.749 (+1.8%) | 45.679 → 35.229 (-22.9%) | 2 |
| WebP | 77.622 → 77.485 (-0.2%) | 76.827 → 77.518 (+0.9%) | 88.413 → 79.727 (-9.8%) | 3 |
| HEIC | 68.191 → 68.717 (+0.8%) | 68.414 → 67.225 (-1.7%) | 77.278 → 70.412 (-8.9%) | 7 |
| AVIF | 83.022 → 82.694 (-0.4%) | 82.645 → 82.999 (+0.4%) | 95.090 → 93.661 (-1.5%) | 4 |
| JPEG XL | 25.907 → 26.197 (+1.1%) | 24.839 → 25.157 (+1.3%) | 31.027 → 26.722 (-13.9%) | 4 |
| GIF | 0.774 → 0.756 (-2.4%) | 0.536 → 0.519 (-3.0%) | 0.743 → 0.754 (+1.5%) | 3 |
| Animated WebP | 3.365 → 2.388 (-29.0%) | 3.218 → 1.966 (-38.9%) | 3.912 → 2.316 (-40.8%) | 8 |
| APNG | 4.977 → 4.421 (-11.2%) | 5.033 → 4.232 (-15.9%) | 5.336 → 5.722 (+7.2%) | 7 |
| BMP | 4.666 → 4.942 (+5.9%) | 4.256 → 4.242 (-0.3%) | 4.496 → 4.692 (+4.4%) | 5 |
| **Geometric mean** | 14.371 → 13.833 (-3.7%) | 13.584 → 12.703 (-6.5%) | 16.495 → 14.447 (-12.4%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52818406156)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 16.274 → 16.537 (+1.6%) | 16.041 → 16.447 (+2.5%) | 20.033 → 21.129 (+5.5%) | 2 |
| PNG | 33.166 → 32.423 (-2.2%) | 32.796 → 32.666 (-0.4%) | 39.452 → 49.337 (+25.1%) | 4 |
| WebP | 74.432 → 75.617 (+1.6%) | 69.791 → 70.230 (+0.6%) | 74.432 → 95.966 (+28.9%) | 2 |
| HEIC | 62.070 → 60.088 (-3.2%) | 52.883 → 52.947 (+0.1%) | 59.306 → 58.312 (-1.7%) | 5 |
| AVIF | 86.914 → 85.294 (-1.9%) | 87.804 → 79.080 (-9.9%) | 121.621 → 99.818 (-17.9%) | 5 |
| JPEG XL | 24.433 → 23.317 (-4.6%) | 22.434 → 21.055 (-6.1%) | 27.981 → 25.808 (-7.8%) | 6 |
| GIF | 0.403 → 0.397 (-1.4%) | 0.298 → 0.281 (-5.6%) | 0.574 → 0.300 (-47.7%) | 7 |
| Animated WebP | 2.444 → 1.566 (-35.9%) | 1.942 → 1.363 (-29.8%) | 3.367 → 1.444 (-57.1%) | 8 |
| APNG | 4.801 → 4.096 (-14.7%) | 4.704 → 4.066 (-13.5%) | 6.784 → 8.920 (+31.5%) | 7 |
| BMP | 4.557 → 4.584 (+0.6%) | 4.462 → 4.340 (-2.7%) | 7.021 → 7.155 (+1.9%) | 4 |
| **Geometric mean** | 12.756 → 11.892 (-6.8%) | 11.661 → 10.845 (-7.0%) | 15.992 → 14.519 (-9.2%) | |

## Paired frame handoff on macOS 15

The [macOS 15.8.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52818406128) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 40.345 → 39.734 (-1.5%) | 50.787 → 44.566 (-12.2%) | 4 |
| PNG 12 MP | 37.684 → 37.202 (-1.3%) | 52.591 → 44.721 (-15.0%) | 5 |
| WebP 12 MP | 76.543 → 75.648 (-1.2%) | 91.936 → 91.152 (-0.9%) | 3 |
| GIF | 2.383 → 2.258 (-5.2%) | 3.557 → 3.051 (-14.2%) | 6 |
| Animated WebP | 14.490 → 14.174 (-2.2%) | 17.653 → 16.222 (-8.1%) | 5 |
| APNG | 27.972 → 28.059 (+0.3%) | 33.898 → 38.006 (+12.1%) | 5 |
| GIF decoder | 1.206 → 1.191 (-1.3%) | 2.181 → 1.490 (-31.7%) | 6 |
| WebP animation decoder | 8.415 → 8.256 (-1.9%) | 9.659 → 8.792 (-9.0%) | 5 |
| APNG decoder | 22.181 → 21.505 (-3.1%) | 26.802 → 27.577 (+2.9%) | 5 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 2.362 → 2.237 (-5.3%) | 0.001 → 0.000 (-15.0%) | 0.022 → 0.020 (-7.1%) |
| Animated WebP | 5.443 → 5.442 (-0.0%) | 0.004 → 0.003 (-14.9%) | 9.113 → 8.954 (-1.7%) |
| APNG | 19.346 → 19.479 (+0.7%) | 0.003 → 0.003 (-23.3%) | 8.585 → 8.682 (+1.1%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Paired frame handoff on macOS 26

The [macOS 26.7.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52818406156) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 36.752 → 38.698 (+5.3%) | 43.861 → 90.073 (+105.4%) | 3 |
| PNG 12 MP | 37.883 → 40.494 (+6.9%) | 63.564 → 54.885 (-13.7%) | 2 |
| WebP 12 MP | 79.751 → 81.781 (+2.5%) | 110.696 → 93.677 (-15.4%) | 5 |
| GIF | 2.058 → 1.938 (-5.8%) | 4.293 → 3.394 (-20.9%) | 5 |
| Animated WebP | 9.433 → 9.024 (-4.3%) | 13.613 → 12.014 (-11.7%) | 6 |
| APNG | 27.819 → 24.082 (-13.4%) | 41.157 → 31.663 (-23.1%) | 6 |
| GIF decoder | 1.267 → 1.110 (-12.4%) | 2.180 → 1.926 (-11.7%) | 3 |
| WebP animation decoder | 5.729 → 5.009 (-12.6%) | 7.618 → 7.700 (+1.1%) | 5 |
| APNG decoder | 24.255 → 19.590 (-19.2%) | 33.780 → 25.544 (-24.4%) | 6 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 2.030 → 1.885 (-7.2%) | 0.001 → 0.001 (+15.3%) | 0.033 → 0.035 (+5.7%) |
| Animated WebP | 4.180 → 3.679 (-12.0%) | 0.005 → 0.005 (-8.8%) | 5.481 → 5.402 (-1.5%) |
| APNG | 21.353 → 18.957 (-11.2%) | 0.005 → 0.005 (-6.0%) | 5.474 → 5.041 (-7.9%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage69-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52818406128) | GIF | 2.378 → 2.326 (-2.2%) | 3.444 → 3.486 (+1.2%) | 0.028 → 0.029 (+1.9%) | 4 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52818406128) | WebP | 10.156 → 9.891 (-2.6%) | 13.273 → 10.831 (-18.4%) | 5.171 → 4.894 (-5.3%) | 7 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52818406128) | APNG | 24.074 → 24.029 (-0.2%) | 27.990 → 29.654 (+5.9%) | 4.972 → 4.644 (-6.6%) | 5 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52818406156) | GIF | 1.634 → 1.745 (+6.8%) | 1.986 → 3.561 (+79.4%) | 0.033 → 0.048 (+44.6%) | 1 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52818406156) | WebP | 7.351 → 7.171 (-2.4%) | 9.718 → 11.637 (+19.7%) | 3.997 → 3.722 (-6.9%) | 5 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52818406156) | APNG | 22.967 → 22.052 (-4.0%) | 31.331 → 30.082 (-4.0%) | 4.113 → 3.649 (-11.3%) | 6 |

### Preparation and frame advance without display surfaces

The [viewer probe](../tools/stage55_motion.cpp) reports the median combined time for preparation and advancement across 36 samples of each 12-frame input. The frame digests agree across builds. Times are in milliseconds and lower is better.

| Host | GIF | WebP | APNG |
| --- | ---: | ---: | ---: |
| macOS 15 | 2.511 → 2.850 (+13.5%) | 8.552 → 8.873 (+3.8%) | 27.481 → 23.008 (-16.3%) |
| macOS 26 | 1.883 → 1.812 (-3.8%) | 6.137 → 7.610 (+24.0%) | 23.172 → 21.403 (-7.6%) |

### Redrawing previously decoded frames

The [surface experiment](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52810605456) isolates the work between decoded rows and a Core Graphics image. The [probe](../tools/stage69_redraw.cpp) feeds 24 full 1,280 × 720 frames into the same premultiplication, storage and image-provider routines as the viewer, keeping four live pictures. Each frame has a moving overlay, a vertical wipe or a background that changes on every frame. This synthetic measurement excludes decoding and display refresh. It applies to compact full-replacement APNG and lossless WebP frames. GIF and photographic frames use different paths.

Every image was read back before release and compared in full against straight-to-premultiplied scalar conversion. Generation, reference conversion and readback are outside the timer. The first sample in each of eight processes per build was excluded from timing. Each row includes 40 measured iterations per version. [Raw timings](stage69-redraw.json) are in milliseconds per 24 frames. Lower is better.

| System | Frame content | Median, ms | p95, ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: |
| macOS 15.8.3 | Overlay | 3.491 → 2.525 (-27.7%) | 8.644 → 4.060 (-53.0%) | 7 |
| macOS 15.8.3 | Wipe | 3.858 → 3.066 (-20.5%) | 7.156 → 6.032 (-15.7%) | 6 |
| macOS 15.8.3 | Full change | 4.178 → 3.743 (-10.4%) | 7.511 → 7.184 (-4.4%) | 5 |
| macOS 26.7.3 | Overlay | 3.726 → 1.770 (-52.5%) | 5.217 → 3.661 (-29.8%) | 8 |
| macOS 26.7.3 | Wipe | 3.633 → 2.166 (-40.4%) | 6.683 → 5.010 (-25.0%) | 6 |
| macOS 26.7.3 | Full change | 4.389 → 3.681 (-16.1%) | 7.294 → 7.169 (-1.7%) | 4 |

## Motion and public file checks

The [Mac buffer owner](../ports/macos-arm64/animation_buffers.hpp) retains the previous row boundaries together with the released surface. The [row comparison](../src/animation_rows.hpp) treats each intersection of the current and previous runs separately. It checks the actual premultiplied bytes before reusing a horizontal span, including non-consecutive frames. It falls back to full rendering when the geometry or retained state cannot be used. The change does not alter frame selection, delays, disposal or alpha.

An [earlier Mac test](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52809483560) showed a regression when processing an indexed GIF one row at a time on Apple silicon. Its warm poster median on macOS 26 went from 0.245 to 0.508 ms. The Windows ARM64 GIF case also slowed. This led to restoring the ARM64 vectorized route and rerunning the shipping builds. Only the final runs contribute to the tables above.

The [thumbnail path](../src/thumbnail_decode.cpp) can reduce a full GIF poster from its indices on AMD64 and process eligible WebP and APNG posters as groups of identical rows. After an early GIF comparison, the ARM64 build retained the parallel NEON path. The area reducer counts exactly the overlap of each group with each destination row, including the fractional edges. Other inputs retain the full path. The [counterpart tests](../tests/stage69_tests.cpp) include non-integral reductions and a direct scalar comparison.

The [complete loop replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52809483463) verified 1,864 distinct animations on Linux x64 with 112,439 frames across 681 GIFs, 651 animated WebPs and 532 APNGs. It compared automatic and serial decoding, frame delays, the first loop boundary, full displayed pixels and recorded thumbnail fingerprints. A [second full replay on macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52818406104) exercised the Apple silicon viewer paths. All 1,864 verified files passed the same comparisons, including every frame and the retained thumbnail fingerprints.

The [retained compatibility set](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52809483632) has 2,736 entries. The hosted workers matched 2,422 records directly. Native retries matched 225 more after checking the original size and digest. In total 2,647 outcomes matched, with 89 originals still unavailable. The [retry ledger](stage69-public-rechecks.csv) separates unavailable transfers from results. A matching expectation can mean full display, a preview, a partial decode or an expected rejection. These sets overlap and are counted separately.

## PDF text and list symbols

In a large shared resource dictionary, resolving fonts again for every text fragment exhausted the page work budget. Later two-byte character codes fell through to a byte-based fallback, or the whole page failed. [The PDF renderer](../src/document_print.inc) now resolves the font dictionary once per content stream, respects nested form overrides and reuses cached CID widths. The existing work limits are unchanged. A bounded path interpreter renders simple self-contained Type 3 vector glyphs. Unsupported procedures still use the normal text fallback. [Synthetic tests](../tests/stage69_tests.cpp) exercise a large dictionary, Cyrillic mapping, nested font aliases, scaling, spacing and inherited colour.

A locally supplied document went from 424 to 545 rendered pages out of 545. Across the 424 pages that already rendered, mean absolute 8-bit grayscale difference from an independent rasterizer fell from 4.342 to 1.960. Zoomed regions on four pages were also checked against a second renderer. Differences in antialiasing and fine strokes remain. No document content, identifiers or extracts are included.

For the [120 public PDF fixtures](../tests/p524_pdf_corpus.jsonl), the direct scene probes produced 114 first pages and 114 posters before and after. The same six cases were unavailable through that API. Three output pairs changed. All three contain Type 3 fonts. Average absolute RGB error against the independent renderer fell in every changed case, for both the page and its 256 px poster.

## RAW and colour

* [DNG parsing](../src/dng.cpp) checks each optional forward matrix for bounded coefficients and row sums near D50. The [renderer](../src/raw.cpp) interpolates the two illuminants in reciprocal temperature, removes individual camera calibration and analog balance from the neutral, applies the forward transform and adapts the result for display. Invalid optional data falls back to the existing colour path. At an affected Bayer border a real pair of green neighbours replaces the duplicated reflected sample. These corrections apply to full and reduced sensor rendering.
* The [DNG target test](../tests/stage69_dng.py) covers 16 generated files with four Bayer layouts, both byte orders and single or dual illuminants. Across 384 patches and 903,168 interior RGB channel values, the mean absolute error against the independent calculation was 0.01042 of an 8-bit step. The maximum was one. The [native checks](../tests/stage69_tests.cpp) exercise edge interpolation, forward matrices, ICC intents, channel precision, alpha and storage reuse.
* The [sensor replay](stage69-sensors.csv) recovered 391 of 399 originals. All corresponding sensor digests matched, representing 364 distinct sample buffers. 22 display fingerprints and 7 thumbnail fingerprints changed, all for DNG. 89 files had the additional 96, 128, 256, 512 and 1,024 px checks. The source server returned HTTP 503 for 8 unavailable originals. Preview paths are marked separately. A generated target cannot establish physical camera colour accuracy.
* The [ICC renderer](../src/heif_icc.cpp) selects A2B0 for perceptual, A2B1 for media-relative and adapted absolute display, and A2B2 for saturation when available. Nine RGB profiles covering Display P3, Rec. 2020, Adobe-compatible RGB and ProPhoto were compared against an independent transform with 65,536 samples each. The largest difference was one 8-bit step. Alpha was preserved.
* A separate 65,536-swatch CMYK comparison used the Ghostscript default CMYK profile with SHA-256 8472fa1493a024b800b67dee9424835ec0c41ab79490200ae8ec4a689fd1b9a9. Against a Little CMS transform to sRGB without black point compensation, media-relative mean absolute error was 0.113 and maximum error was two steps. Perceptual and saturation transforms differed more, averaging 8.442 with a maximum of 33. This profile shares its three input tables. The viewer does not provide full output-profile print proofing.

## Camera timings

The [paired camera job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52809483553) tests the six [Kodak K25 captures](stage60-colour.json) and [26 additional RAW files](stage60-camera-inputs.jsonl). The latter cover nine formats using copies verified by size and SHA-256 against the [1.5.4 ledger](stage59-cameras.csv). This is the same 26-file set as in the 1.6.0 timing report. The measurements compare the two versions running on the same machine with the same samples. Comparing these absolute numbers with an earlier report would mix different files and hosts.

The camera probe runs A B B A B A A B on each file. Each value is the geometric mean of per-file medians, in ms. Lower values are faster. File transfer, loading the file into memory and output hashing are excluded. The thumbnail request uses a 256 px bound and precedes full display.

| System | K25 open | K25 thumbnail | Other RAW open | Other RAW thumbnail |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2.233 → 2.235 (+0.1%) | 3.233 → 3.199 (-1.0%) | 232.906 → 234.570 (+0.7%) | 16.043 → 15.975 (-0.4%) |
| Windows ARM64 | 2.072 → 2.071 (-0.1%) | 2.756 → 2.772 (+0.5%) | 144.921 → 145.528 (+0.4%) | 16.842 → 16.909 (+0.4%) |
| macOS 15 arm64 | 1.495 → 1.683 (+12.5%) | 2.184 → 2.261 (+3.5%) | 197.355 → 192.488 (-2.5%) | 14.833 → 14.906 (+0.5%) |
| macOS 26 arm64 | 1.866 → 1.555 (-16.7%) | 2.791 → 2.758 (-1.2%) | 250.500 → 252.862 (+0.9%) | 18.019 → 18.699 (+3.8%) |

All 26 sensor hashes agreed with the saved sensor buffers on all hosts. The six DNGs matched [separate expectations](stage69-dng.json) for each build. Four display fingerprints changed, as did one thumbnail. The other 20 files retained their display and thumbnail fingerprints. The six K25 captures matched the calibrated 1.6.0 reference for both versions. The [time and digest records](stage69-camera-timings.json) include the individual measurements.

## Linear HDR, alpha and high-bit-depth images

* The [gain map renderer](../src/professional.cpp) reuses an exact per-channel factor for equal RGB interpolation samples. Textured neighbourhoods keep the interpolated calculation. Full and quarter-resolution textured controls matched scalar output. With three real gain maps and five supported enhanced JPEG XT examples, the [headroom comparison](../tools/stage61_reference.cpp) checked full range and 1, 1.25, 2, 4 and 8 times reference white. Automatic and scalar linear buffers and display pixels were byte-identical.
* All 63 JPEG XT samples opened as SDR bases and produced thumbnails. Five could also render their enhancement data, leaving 58 base-only cases. [Per-input results](stage69-hdr.json) record the source digest and linear peak where available. The decoder keeps associated base data through residual reconstruction and removes opacity once. On the supported Part 9 alpha case, all 190,816 opacity values were within one code of the separate alpha stream. Additional refinement and alpha transforms remain unsupported.
* [JPEG XR](../src/jxr.cpp) now retains 16-bit CMYK precision until final rounding and removes premultiplication in linear light for supported PRGBAFloat data. The previous 1,300 cases and [51 additional checks](../tests/stage69_jxr.py) passed. The latter include 48 CMYK and CMYKA cases and full and reduced floating-point output with very low alpha.
* [JPEG 2000](../src/j2k.cpp) passed 100 JP2 and 100 J2K cases. For each of JHC and JPH, the [HTJ2K comparison](../tests/p522_htj2k_oracle.py) passed 192 lossless images exactly. Correcting high-pass scaling and green reconstruction reduced one-step differences from 4,192 to 28 among 2,026,734 lossy values in 48 images per container. A separate group of 675 larger differences per container was unchanged. The viewer returned 255 where the reference returned zero. The input was at maximum for 674 of those values and one below maximum for the other. They remain recorded as disagreements.
* [OpenEXR](../src/professional_exr.cpp) uses fixed ACES AP0 and AP1 coefficients only with the expected D60 white. Other declared whites use the chromaticity transform. All 32 image and thumbnail pairs per compression mode for B44, B44A, DWAA and DWAB stayed within one step. Multipart and named layers, deep scanline and tile ordering, alpha and ACES white adaptation passed.

Independent libraries and format generators were used only in offline tests. The release contains the project's own native implementations. The hosted machines did not offer a calibrated HDR or EDR panel. HDR checks cover numerical rendering, with physical brightness, colour and display timing still unmeasured.

## Native regression and package checks

| Job | Hosted targets | CTest executions | Failures | Skips |
| --- | --- | ---: | ---: | ---: |
| [Windows](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52818406239) | x64 and ARM64 | 221 + 221 | 0 | 0 |
| [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52818406128) | Apple silicon | 217 | 0 | 0 |
| [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52818406156) | Apple silicon | 217 | 0 | 0 |
| [Linux](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52818406239) | x64 and ARM64 | 215 + 215 | 0 | 0 |
| **All six jobs** | | **1,306** | **0** | **0** |

The [Windows shipping kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52818406088) and Mac kits compiled outside the development tree. The initial Mac build exposed a duplicate symbol in the scalar JPEG XT test library. A test-only definition fixes the collision and is excluded from the exported source. All jobs include the PDF corrections. The six CTest runs, standalone Windows kits, Mac packages and Apple animation replay used the final ARM64 GIF dispatch. The earlier camera, public x64 file, Linux animation and redraw checks cover code unchanged by this ARM64-only change. Each export was checked file by file. The Windows checks cover installation tests, architecture, version resources, diagnostic privacy and byte equality of the embedded viewer, thumbnail DLL and uninstaller. The macOS package was built on macOS 15 with a 15.0 minimum target. Its payload matches the tested application, including the arm64 Quick Look extension. No interactive installation on a physical device was performed.

The Windows installers are unsigned. The macOS app and extension have ad hoc signatures. The installer is not notarised.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.6.4) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52824898371)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.6.3 and skipped the update from 1.6.4.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.6.4-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.4/ClassicPhotoViewer-1.6.4-Windows-ARM64-source.zip) | 1905040 | `c2608fe7827585a9c21fa8a43612f028666e860e3b9a9788cbe4101626b98a6b` |
| [ClassicPhotoViewer-1.6.4-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.4/ClassicPhotoViewer-1.6.4-Windows-x64-AMD64-source.zip) | 1907663 | `c1ed79f332d1db0c5cbf32f8b0cb94c5b863cccb28dbe787f92a2bb4e5706a28` |
| [ClassicPhotoViewer-1.6.4-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.4/ClassicPhotoViewer-1.6.4-macOS-Apple-silicon-arm64-source.zip) | 1759501 | `238cf60466f8e47a0be832647c5f220f032e137dc5d5e80564fb819b47b69310` |
| [ClassicPhotoViewer-1.6.4-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.4/ClassicPhotoViewer-1.6.4-macOS-Apple-silicon-arm64.pkg) | 6259158 | `63cdfba0548f1fd8c5527c97350f51f6256624f37c9bcbdeb5a6d85d430b000d` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.4/ClassicPhotoViewerSetup-arm64.exe) | 13452800 | `8560033970bd3818bf851796709d183027277aee9cc8c08fd5932022dde59ae0` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.4/ClassicPhotoViewerSetup.exe) | 14167040 | `2ebcbcc8e2292aba4c905b232a9651b88c87a59a1889573af770df4beff6dfe5` |
