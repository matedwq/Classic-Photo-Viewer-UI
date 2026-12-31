# Classic Photo Viewer UI 1.6.5 · Stage 70

[Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.6.5) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage70-1.6.5) · [Roadmap](ROADMAP_AFTER_1.6.0.md) · [Previous measurements](STAGE_69.md)

The shared native C++23 code runs on Windows x64 (AMD64), Windows ARM64 and Apple silicon. The list of 259 registered extensions stays the same. This release improves rendering and playback within existing formats.

## Time and throughput

For each row, the same hosted machine ran CPV-2 Standard twice per version in the order 1.6.4, 1.6.5, 1.6.5, 1.6.4. The table shows percentage changes in the arithmetic means of the group scores. Higher throughput is better. CPV-2 inputs, measurement, scoring and the optional CPV-3 suite are unchanged. [Per-case measurements](stage70-performance.csv) include throughput in GPix/s and latency in milliseconds. [Individual runs](stage70-scores.csv) include peak process memory.

| Host | Photos | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | +2.23% | +0.43% | +1.36% | +1.97% |
| Windows ARM64 | +0.48% | -0.25% | +1.35% | +0.49% |
| macOS 15 arm64 | +3.77% | +0.58% | -2.22% | +2.83% |
| macOS 26 arm64 | +4.12% | -18.92% | -14.26% | -0.31% |

| Job | Reported processor | 1.6.4 mean peak, MiB | 1.6.5 mean peak, MiB |
| --- | --- | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 7763 64-Core Processor | 538.3 | 538.2 |
| Windows ARM64 | Cobalt 200 | 546.7 | 546.8 |
| macOS 15 arm64 | Apple M1 (Virtual) | 814.1 | 812.3 |
| macOS 26 arm64 | Apple M1 (Virtual) | 902.9 | 903.9 |

**macOS 26.** The photo score rose on both machines. In the first Mac’s direct 12 MP tests, median JPEG decode time fell from 39.210 to 37.849 ms, PNG from 41.565 to 40.859 ms and WebP from 81.099 to 79.687 ms. JPEG p95 increased from 50.754 to 65.969 ms. In CPV-2, baseline JPEG, progressive JPEG and PNG improved while 10-bit AVIF and both JPEG XL cases lost throughput.

The two Mac thumbnail scores moved in opposite directions. Even the two 1.6.4 runs on the first host scored 47,422 and 62,642. In the separate ten-format test, warm median time fell by 1.3% on that host and 6.3% on the other. First decode improved by 1.3% on the first host and took 4.4% longer on the other. Individual cases also vary. On the first host warm JPEG thumbnails took 11.3% less time and PNG took 2.9% longer. In the per-decode experiment on a third virtual Mac, the geometric mean for the same three 12 MP photos took 2.31% longer, with a faster JPEG and slower PNG and WebP. Its ten-format warm thumbnail time fell 1.21%. The most consistent improvement across the Mac tests was JPEG. The animation score also varied between hosts. The first host’s three-frame queue was faster for WebP and APNG and slower for GIF.

**Windows x64 (AMD64).** CPV-2 animation throughput increased by 1.36%. GIF gained 2.80% and APNG gained 1.71%, while animated WebP lost 0.54%. The shorter focus test on this machine measured changes in time of −1.12%, +0.56% and −1.14% respectively. On the second machine all three focus medians rose, including the unchanged WebP decoder. On a third host, the 32-pair test measured a 0.66% increase in the geometric mean of the median times, with lower p95 for GIF and WebP and a higher p95 for APNG. The additional tests did not reproduce a clear Windows animation speedup. Neither the changes to GIF nor those to APNG apply to WebP. Timing differences on a hosted processor do not establish a uniform gain on other processors.

**Other hosts.** On Windows ARM64 the overall score rose 0.49% and thumbnail throughput fell 0.25%. On macOS 15 the overall score rose 2.83%, while the animation score fell 2.22%. The five focus fingerprints match across all four qualification jobs and every before/after process. Both CPV suites retain their original generation and scoring rules.

## Additional paired measurements

The 1.6.4 thumbnail scores on the first macOS 26 machine differed by 32% between runs. The [repeat experiment](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52903067418) used another macOS 26 host and another Windows x64 host. It ran the new version first, then the previous version twice and the new version again. The next four processes reversed this order. The original qualification results above remain in the report.

### CPV-2 Standard on macOS 26.7.3 · Apple M1 (Virtual)

Mean group scores over four processes per version. Higher is better.

| Group | 1.6.4 | 1.6.5 | Change |
| --- | ---: | ---: | ---: |
| Photo | 38087.4 | 46133.2 | +21.12% |
| Thumbnail | 48118.1 | 55236.4 | +14.79% |
| Animation | 243165.5 | 249910.9 | +2.77% |
| Overall | 46880.1 | 55551.2 | +18.50% |

The ten-format thumbnail test on this second Mac kept the original ABBA BAAB order twice and the same pixel checks as the first Mac. The geometric means were 15.032 → 15.686 ms (+4.35%) on first decode, 14.165 → 13.274 ms (-6.29%) on warm decodes and 21.246 → 21.298 ms (+0.24%) for warm p95.

### Focused Windows x64 (AMD64) measurements

The [native probe](../tests/stage33_focus.cpp) uses the same generated inputs and decoder as CPV-2. Two blocks of eight processes give eight process medians per version. Each process checks the warm-up fingerprint and nine timed decodes per case. The table shows the median of those process medians in milliseconds. Lower is better.

| Case | 1.6.4 | 1.6.5 | Time change | Faster pairs out of 8 |
| --- | ---: | ---: | ---: | ---: |
| PNG thumbnail | 52.4545 | 57.1934 | +9.03% | 2 |
| HEIC thumbnail | 133.6510 | 131.3240 | -1.74% | 2 |
| GIF | 2.2580 | 2.7126 | +20.13% | 2 |
| Animated WebP | 12.2998 | 12.9470 | +5.26% | 5 |
| APNG | 30.8900 | 36.3702 | +17.74% | 2 |

[Individual timings, scores and fingerprints](stage70-repeat.json) are available for these additional comparisons. Host scheduling and changing CPU load can still affect short measurements.

## Alternating versions per input

We added a [short-interval comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52904745929) because the two Windows x64 jobs gave different results for animation and the two Mac jobs disagreed on CPV-2 thumbnail throughput. The [native worker](../tools/stage70_interleave.cpp) links separately to each version. The [driver](../tools/stage70_interleave.py) verifies the generated input length and fingerprint before timing. Each process stays alive and decodes twice for warm-up. The driver then collects eight blocks of AB BA BA AB, with A for 1.6.4 and B for 1.6.5. Only one decode runs at a time. It checks every output fingerprint, including warm-up and the complete 12-frame sequence for animations. This experiment measures warmed decoder latency, excluding process launch, generation, interprocess communication, fingerprinting, screen refresh and file I/O.

The first two columns of timings show the median of 32 observations per version. The next column shows the median of the 32 individual relative changes in time. These statistics need not give the same percentage. Lower is better. The final column counts pairs where 1.6.5 finished sooner. [Individual pairs](stage70-alternating.json) are in milliseconds, always ordered by version.

### Windows x64 (AMD64)

| Decoder | 1.6.4 median, ms | 1.6.5 median, ms | Paired change | p95, ms | Faster pairs out of 32 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF animation | 3.3699 | 3.3838 | +0.26% | 3.653 → 3.545 | 14 |
| Animated WebP animation | 14.3833 | 14.5184 | +0.50% | 17.860 → 16.081 | 13 |
| APNG animation | 26.8216 | 26.9887 | +1.19% | 32.796 → 34.755 | 10 |

The geometric mean of the per-format median times changed as follows for animations 10.914 → 10.986 ms (+0.66%).

### macOS 26 arm64

| Decoder | 1.6.4 median, ms | 1.6.5 median, ms | Paired change | p95, ms | Faster pairs out of 32 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF animation | 1.3215 | 1.3382 | -1.18% | 2.237 → 2.894 | 16 |
| Animated WebP animation | 9.4351 | 7.5430 | -18.69% | 22.255 → 12.422 | 21 |
| APNG animation | 30.0093 | 26.3369 | -7.96% | 54.968 → 50.594 | 19 |
| JPEG 12 MP | 42.5536 | 40.6220 | -9.57% | 62.128 → 60.575 | 19 |
| PNG 12 MP | 40.2394 | 43.1339 | +8.65% | 51.000 → 52.676 | 13 |
| WebP 12 MP | 85.1135 | 89.0805 | +3.91% | 122.764 → 118.927 | 12 |
| JPEG 256 px | 21.4065 | 17.0455 | -16.15% | 28.155 → 25.848 | 26 |
| PNG 256 px | 40.8173 | 43.1179 | +4.86% | 65.135 → 58.774 | 10 |
| WebP 256 px | 92.6553 | 88.6296 | -6.18% | 103.149 → 109.370 | 18 |
| HEIC 256 px | 77.3050 | 85.4565 | +6.51% | 123.500 → 113.732 | 12 |
| AVIF 256 px | 113.3107 | 119.3199 | +1.05% | 159.464 → 149.956 | 15 |
| JPEG XL 256 px | 23.6664 | 21.3538 | -8.14% | 44.983 → 32.927 | 20 |
| GIF 256 px | 0.2212 | 0.2266 | +1.26% | 0.402 → 0.413 | 12 |
| Animated WebP 256 px | 1.5185 | 1.5163 | -0.71% | 3.859 → 2.957 | 18 |
| APNG 256 px | 5.7702 | 5.8893 | +5.18% | 8.198 → 9.562 | 13 |
| BMP 256 px | 4.5377 | 4.5499 | +4.90% | 5.548 → 6.504 | 12 |

The geometric mean of the per-format median times changed as follows for animations 7.206 → 6.430 ms (-10.77%), photos 52.625 → 53.842 ms (+2.31%) and thumbnails 13.089 → 12.930 ms (-1.21%).

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.6.4 and B is 1.6.5. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage70-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52901350938)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 15.153 → 13.564 (-10.5%) | 15.024 → 13.385 (-10.9%) | 16.784 → 15.567 (-7.3%) | 7 |
| PNG | 30.539 → 30.085 (-1.5%) | 30.346 → 29.858 (-1.6%) | 31.628 → 33.775 (+6.8%) | 7 |
| WebP | 68.436 → 68.167 (-0.4%) | 67.071 → 67.224 (+0.2%) | 71.180 → 73.995 (+4.0%) | 4 |
| HEIC | 60.702 → 60.655 (-0.1%) | 59.998 → 60.544 (+0.9%) | 65.940 → 65.792 (-0.2%) | 3 |
| AVIF | 75.791 → 74.995 (-1.1%) | 75.168 → 74.918 (-0.3%) | 78.197 → 81.041 (+3.6%) | 7 |
| JPEG XL | 18.223 → 18.149 (-0.4%) | 17.328 → 17.411 (+0.5%) | 18.197 → 23.569 (+29.5%) | 3 |
| GIF | 0.565 → 0.607 (+7.5%) | 0.370 → 0.384 (+3.9%) | 0.615 → 0.625 (+1.6%) | 1 |
| Animated WebP | 2.107 → 2.129 (+1.0%) | 1.658 → 1.674 (+1.0%) | 2.096 → 1.922 (-8.3%) | 3 |
| APNG | 4.005 → 4.018 (+0.3%) | 3.877 → 3.880 (+0.1%) | 5.009 → 4.604 (-8.1%) | 4 |
| BMP | 3.396 → 3.305 (-2.7%) | 3.050 → 3.075 (+0.8%) | 3.511 → 3.300 (-6.0%) | 5 |
| **Geometric mean** | 11.570 → 11.471 (-0.9%) | 10.565 → 10.499 (-0.6%) | 12.317 → 12.445 (+1.0%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52901350941)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 16.115 → 14.328 (-11.1%) | 16.016 → 14.205 (-11.3%) | 16.657 → 18.581 (+11.6%) | 8 |
| PNG | 31.808 → 32.964 (+3.6%) | 31.827 → 32.735 (+2.9%) | 64.359 → 46.940 (-27.1%) | 2 |
| WebP | 75.862 → 73.106 (-3.6%) | 69.547 → 68.839 (-1.0%) | 92.808 → 72.402 (-22.0%) | 6 |
| HEIC | 60.152 → 60.747 (+1.0%) | 52.398 → 53.246 (+1.6%) | 68.275 → 62.844 (-8.0%) | 3 |
| AVIF | 87.007 → 82.013 (-5.7%) | 79.295 → 78.505 (-1.0%) | 103.930 → 96.991 (-6.7%) | 6 |
| JPEG XL | 22.635 → 22.407 (-1.0%) | 21.551 → 21.152 (-1.9%) | 28.805 → 25.317 (-12.1%) | 5 |
| GIF | 0.368 → 0.391 (+6.0%) | 0.288 → 0.286 (-0.5%) | 0.320 → 0.575 (+79.7%) | 4 |
| Animated WebP | 1.507 → 1.554 (+3.2%) | 1.348 → 1.347 (-0.0%) | 1.533 → 1.448 (-5.5%) | 5 |
| APNG | 4.101 → 4.086 (-0.4%) | 4.044 → 4.056 (+0.3%) | 4.389 → 4.288 (-2.3%) | 3 |
| BMP | 4.417 → 4.254 (-3.7%) | 4.234 → 4.161 (-1.7%) | 7.225 → 5.515 (-23.7%) | 6 |
| **Geometric mean** | 11.656 → 11.506 (-1.3%) | 10.774 → 10.629 (-1.3%) | 14.126 → 13.437 (-4.9%) | |

## Paired frame handoff on macOS 15

The [macOS 15.8.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52901350938) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 22.753 → 21.066 (-7.4%) | 25.174 → 21.957 (-12.8%) | 8 |
| PNG 12 MP | 31.810 → 30.450 (-4.3%) | 36.378 → 33.054 (-9.1%) | 8 |
| WebP 12 MP | 65.237 → 65.134 (-0.2%) | 78.754 → 71.952 (-8.6%) | 5 |
| GIF | 1.570 → 1.559 (-0.7%) | 2.097 → 1.645 (-21.5%) | 4 |
| Animated WebP | 9.219 → 9.213 (-0.1%) | 10.451 → 10.645 (+1.9%) | 6 |
| APNG | 19.636 → 19.502 (-0.7%) | 25.951 → 21.215 (-18.2%) | 4 |
| GIF decoder | 0.914 → 0.893 (-2.2%) | 1.023 → 0.925 (-9.6%) | 6 |
| WebP animation decoder | 5.817 → 5.793 (-0.4%) | 6.086 → 7.107 (+16.8%) | 6 |
| APNG decoder | 16.187 → 16.118 (-0.4%) | 21.774 → 16.817 (-22.8%) | 7 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 1.550 → 1.537 (-0.8%) | 0.000 → 0.000 (-9.6%) | 0.019 → 0.018 (-5.7%) |
| Animated WebP | 3.548 → 3.522 (-0.7%) | 0.004 → 0.003 (-13.9%) | 5.668 → 5.675 (+0.1%) |
| APNG | 13.914 → 13.852 (-0.4%) | 0.002 → 0.002 (-1.8%) | 5.771 → 5.611 (-2.8%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Paired frame handoff on macOS 26

The [macOS 26.7.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52901350941) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 39.210 → 37.849 (-3.5%) | 50.754 → 65.969 (+30.0%) | 4 |
| PNG 12 MP | 41.565 → 40.859 (-1.7%) | 55.771 → 54.014 (-3.2%) | 6 |
| WebP 12 MP | 81.099 → 79.687 (-1.7%) | 103.001 → 103.077 (+0.1%) | 4 |
| GIF | 1.974 → 1.928 (-2.3%) | 4.052 → 3.227 (-20.4%) | 5 |
| Animated WebP | 9.618 → 8.866 (-7.8%) | 11.595 → 13.201 (+13.8%) | 7 |
| APNG | 26.044 → 25.770 (-1.1%) | 32.942 → 35.055 (+6.4%) | 5 |
| GIF decoder | 1.134 → 1.165 (+2.8%) | 1.939 → 1.604 (-17.3%) | 5 |
| WebP animation decoder | 4.746 → 4.948 (+4.3%) | 6.303 → 7.818 (+24.0%) | 3 |
| APNG decoder | 21.923 → 21.922 (-0.0%) | 29.853 → 31.893 (+6.8%) | 5 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 1.914 → 1.897 (-0.9%) | 0.001 → 0.001 (-5.8%) | 0.036 → 0.033 (-9.1%) |
| Animated WebP | 4.111 → 3.672 (-10.7%) | 0.006 → 0.005 (-16.5%) | 5.461 → 5.296 (-3.0%) |
| APNG | 20.430 → 20.251 (-0.9%) | 0.005 → 0.005 (-9.9%) | 5.307 → 5.171 (-2.6%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage70-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52901350938) | GIF | 1.858 → 1.845 (-0.7%) | 2.165 → 3.145 (+45.3%) | 0.024 → 0.026 (+9.3%) | 3 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52901350938) | WebP | 7.345 → 7.484 (+1.9%) | 8.901 → 8.982 (+0.9%) | 3.605 → 3.658 (+1.5%) | 4 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52901350938) | APNG | 19.536 → 17.717 (-9.3%) | 32.116 → 25.115 (-21.8%) | 3.798 → 3.634 (-4.3%) | 7 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52901350941) | GIF | 1.632 → 1.865 (+14.2%) | 2.148 → 2.850 (+32.7%) | 0.035 → 0.051 (+45.3%) | 2 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52901350941) | WebP | 8.595 → 8.276 (-3.7%) | 12.577 → 12.072 (-4.0%) | 4.608 → 4.339 (-5.8%) | 4 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52901350941) | APNG | 24.823 → 24.210 (-2.5%) | 33.550 → 27.751 (-17.3%) | 4.165 → 4.459 (+7.1%) | 5 |

### Preparation and frame advance without display surfaces

The [viewer probe](../tools/stage55_motion.cpp) reports the median combined time for preparation and advancement across 36 samples of each 12-frame input. The frame digests agree across builds. Times are in milliseconds and lower is better.

| Host | GIF | WebP | APNG |
| --- | ---: | ---: | ---: |
| macOS 15 | 1.672 → 1.704 (+1.9%) | 5.916 → 5.823 (-1.6%) | 15.433 → 15.567 (+0.9%) |
| macOS 26 | 2.019 → 2.186 (+8.3%) | 6.648 → 8.784 (+32.1%) | 21.144 → 25.959 (+22.8%) |

## Changes and limits

* **SVG and SVGZ.** The [renderer](../src/svg.cpp) applies opacity after compositing a mask’s children. It adds hue, saturation, color and luminosity blend filters. Local CSS accepts grouped percentages, step timing and cubic Bézier easing. Numeric SMIL pacing uses distance between values. Complex CSS selectors, filter graphs, font shaping and general path interpolation remain limited. Scripts and remote content stay disabled.
* **Lottie, dotLottie and TGS.** The [shared sampler](../src/lottie.cpp) reads individual temporal handles for each vector component. A spatial path retains a single clock for its travelled distance. Expressions and some Adobe After Effects features remain unsupported.
* **SVGA.** The [player](../src/svga.inc) identifies unchanged frames across all sprites, including alpha mattes and shorter layers. It can retain the same surface without generating another SVG. Embedded frames and local artwork remain supported. Audio and external assets are excluded.
* **FLIF.** The [frame table](../src/flif.inc) keeps explicit integer delays and coalesces identical neighbouring decoded pictures after byte comparison, even without an encoded duplicate transform. The 1,024-frame and 16,777,216 aggregate pixel limits remain in force.
* **MNG.** The [object table](../src/scene.cpp) keeps hidden objects and immutable revisions for seeking. It implements range moves, clipping, discard and ordered SHOW commands, including reverse cycling. The Delta-PNG subset handles replacement, addition modulo 256 and independent colour and alpha blocks on supported concrete 8-bit PNG parents. Indexed and high-depth deltas, promotion, general cloning and magnification remain limited. A complete prefix can still be presented as a preview.
* **JNG.** The [JPEG decoder](../src/jpeg.cpp) checks the declared dimensions, channel count and precision. A standalone 12-bit stream works without an 8-bit companion. For dual files, the full view prefers the extended stream and can fall back to the independent 8-bit copy. Posters use the 8-bit rendition when available. Display output is still 8 bits per channel.
* **BPG.** The [picture parser](../src/bpg.inc) handles terminal non-reference predicted pictures in the colour and alpha layers. A following P picture cannot use that discarded reference. The native decoder still has limits on HEVC prediction modes, bit depth, chroma and reference arrangements.

[Stage tests](../tests/stage70_tests.cpp) cover a twelve-frame MNG with all eight delta operations, nonsequential access, invalid bounds, dual and standalone JNG, local SVG timing, compositing and the compressed animation containers. An additional [native JNG probe](../tools/stage70_jng.cpp) compared all pixels and dimensions at seven sizes for 256 synthetic files (1,792 comparisons). The fixtures mix sequential and progressive 12-bit JPEG, monochrome and colour, optional alpha, fragmented JDAT and partial edge blocks. The stage tests also compare large PNG images and thumbnails with the scalar path and check rejection of an incorrect Adler checksum after multiple buffer handoffs.

### Performance paths

Apple silicon can examine up to seven JPEG entropy bytes per lookup when the input contains no marker or escape in the candidate window. The short reader remains available at segment boundaries. A single ordered PNG consumer verifies equality of filtered rows across buffer handoffs. Only None and Sub rows can skip reconstruction. The [NEON thumbnail reducer](../src/arch/arm64/thumbnail_sums.hpp) processes groups of 16 neighbouring columns while retaining integer area weights and checking alpha.

On AMD64 the GIF LZW reader can extract codes from unaligned windows with a checked tail. Medium phrases use fixed-size copies. APNG can schedule up to six independent frames within the existing retained-byte budget. The DEFLATE reader handles full-length, non-overlapping 258-byte matches within the current row without crossing the output boundary.

### Rive assessment

The official [artboard guide](https://github.com/rive-app/rive-docs/blob/b6cc9eadfab88fb3aed6da9020dd821f1d1f8f97/runtimes/artboards.mdx) describes selectable boards. The [playback guide](https://github.com/rive-app/rive-docs/blob/b6cc9eadfab88fb3aed6da9020dd821f1d1f8f97/runtimes/animation-playback.mdx) directs users to platform runtimes. The [FileFormat protocol](https://github.com/rive-app/rive-docs/blob/b6cc9eadfab88fb3aed6da9020dd821f1d1f8f97/scripting/api-reference/file-format/file-format.mdx) covers custom editor imports. These materials do not establish a complete independent specification for binary object types, nested timelines, constraints, state transitions and their rendering order. The [eight official inputs](stage70-rive.json) cover multiple artboards, clipping, keyframes, layout and transitions. The native viewer and thumbnail reader both report unsupported signatures on all eight. The release leaves .riv unregistered and imports no Rive SDK.

## Reference checks

The [vector and animation replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52901747348) checked 1,443 cases including 1,000 SVG, 100 SVGZ, 46 SMIL, 113 Lottie, 100 TGS, 55 dotLottie, 12 JNG, nine MNG, five BPG and three FLIF inputs. Checks include expected rejections. The [SVGA replay](stage61-svga-all.jsonl) adds 111 pinned movies. Small public sets for MNG, JNG, BPG and FLIF limit claims about unusual encoders.

One retained Lottie input, Fireworks at index 111, changed its five posters. Its first raster and all 150 frame positions and total playback duration were checked separately. The [independent numeric check](../tools/stage70_tween.py) solves the timing curves with safeguarded Newton iteration and replaces four animated properties with per-frame hold values. The shared-axis control reproduces all five historical CRCs. Separate X and Y curves reproduce all five new CRCs at 96, 128, 256, 512 and 1,024 px. The historical fixture remains unchanged.

For [four real BPG files](stage51-bpg.json), the [native replay](../tools/stage70_bpg.cpp) checked all 115 frame CRCs and durations against retained records. Marking the final predicted picture in each available layer as non-reference reproduced every frame and the timings. Seeks to the middle, start, end, second frame and end again matched sequential decoding in both versions of each stream.

The [Linux animation run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52900938428) compared 681 GIF, 651 animated WebP and 532 APNG files. All 1,864 animations and 112,439 frames matched the automatic and serial checks, including frame timing, loop transitions and thumbnails. A [second full replay on macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52900938421) exercised the Apple silicon viewer paths. All 1,864 verified files passed the same comparisons, including every frame and the retained thumbnail fingerprints.

The [compatibility set](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52900938439) contains 2,736 files. The hosted jobs verified 2,385 records directly. Native rechecks of matching source bytes added 262 outcomes, bringing the total to 2,647. The [recheck ledger](stage70-public-rechecks.csv) identifies each additional result and the 89 unavailable files. The unavailable originals are the same 89 RAW files as in 1.6.4. Requests returned HTTP 503 and no matching mirrors were found for these files. They are excluded from successful tests. An expected result can be a full decode, preview, partial recovery or rejection.

## Native regression and package checks

| Job | Hosted targets | CTest executions | Failures | Skips |
| --- | --- | ---: | ---: | ---: |
| [Windows](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52901350999) | x64 and ARM64 | 222 + 222 | 0 | 0 |
| [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52901350938) | Apple silicon | 218 | 0 | 0 |
| [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52901350941) | Apple silicon | 218 | 0 | 0 |
| [Linux](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52901350999) | x64 and ARM64 | 216 + 216 | 0 | 0 |
| **All six jobs** | | **1,312** | **0** | **0** |

The [Windows source kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52901350965) and the Apple silicon kit compiled separately from the development tree. The first regression build exposed a duplicate JNG symbol in the test-only scalar JPEG library. Giving the test symbol its own name resolved the conflict. The [installer build](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/a120d6a3c314501abab23d64b58b627e9553853e43dbc90fde02b72a574eb838) and the [public replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/7ba42d9dd0e6e2cd9eb490657bcd7145addf8befcedd7b2581707f46b84bfafd) have identical product sources. The [vector comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/7527051506e527d9c232959ab63ac09162325f93497d9a3327b3da6826db44a6) adds independent test data generation. The release checks also cover 21 HEIF sequences, AV1 references, tiles and transparency, default and scalar CPV-2 dispatch, the CPV-3 suite, Windows installation checks and macOS app and Quick Look packaging.

The results come from hosted runners. Screen presentation, physical camera hardware and real Finder scheduling require separate checks. Windows installers are unsigned. The macOS application and extension use ad hoc signatures. The macOS package is not notarised.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.6.5) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52905648451)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.6.4 and skipped the update from 1.6.5.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.6.5-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.5/ClassicPhotoViewer-1.6.5-Windows-ARM64-source.zip) | 1910151 | `a883cc0575fcb4cff36fc574b453b06cd7572d24a2d104d84af485085c05128f` |
| [ClassicPhotoViewer-1.6.5-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.5/ClassicPhotoViewer-1.6.5-Windows-x64-AMD64-source.zip) | 1912510 | `c558502bf865be32d4b8bdedc9bd7dfa4fb7370b3ada1cd5107ef1f9f79d054f` |
| [ClassicPhotoViewer-1.6.5-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.5/ClassicPhotoViewer-1.6.5-macOS-Apple-silicon-arm64-source.zip) | 1764610 | `5741f593c39eb9871388183c831528f9f3e8d6fb7e53c7299e5d4342182b68c4` |
| [ClassicPhotoViewer-1.6.5-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.5/ClassicPhotoViewer-1.6.5-macOS-Apple-silicon-arm64.pkg) | 6280096 | `00fc2986937efb3b233a85a7bd73a08e0333123174289983f59bd3861321a9f9` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.5/ClassicPhotoViewerSetup-arm64.exe) | 13486592 | `4bdce81fea4f0526d0029af241db4f50449bc2a7df59a922ff0f9f22d72b3b8d` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.5/ClassicPhotoViewerSetup.exe) | 14212608 | `b21e7d52f814058454579b2d29089383294a9b08f1fd5bd84ab35e91f0c8d47b` |
