# Classic Photo Viewer UI 1.6.9 · Stage 74

[Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.6.9) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage74-1.6.9) · [Roadmap](ROADMAP_AFTER_1.6.0.md) · [Previous measurements](STAGE_73.md)

The shared native C++23 code runs on Windows x64 (AMD64), Windows ARM64 and Apple silicon. The list of 259 registered extensions stays the same. Measurements cover thumbnail generation and animation on both supported macOS generations. Time spent in the decoder is separate from Finder scheduling and display refresh.

## Time and throughput

For each row, the same hosted machine ran CPV-2 Standard twice per version in the order 1.6.8, 1.6.9, 1.6.9, 1.6.8. The table shows percentage changes in the arithmetic means of the group scores. Higher throughput is better. CPV-2 inputs, measurement, scoring and the optional CPV-3 suite are unchanged. [Per-case measurements](stage74-performance.csv) include throughput in GPix/s and latency in milliseconds. [Individual runs](stage74-scores.csv) include peak process memory.

| Host | Photos | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | +2.66% | +23.92% | +3.50% | +4.70% |
| Windows ARM64 | +0.91% | +14.15% | +0.19% | +2.09% |
| macOS 15 arm64 | +1.82% | +22.36% | -5.21% | +2.90% |
| macOS 26 arm64 | -1.36% | +16.78% | -13.03% | -0.77% |

| Job | Reported processor | 1.6.8 mean peak, MiB | 1.6.9 mean peak, MiB |
| --- | --- | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V74 80-Core Processor | 538.2 | 538.5 |
| Windows ARM64 | Cobalt 200 | 544.5 | 547.5 |
| macOS 15 arm64 | Apple M1 (Virtual) | 812.4 | 810.3 |
| macOS 26 arm64 | Apple M1 (Virtual) | 902.9 | 903.0 |

On the two virtual Macs, first thumbnail time across ten inputs fell by 16.8% and 11.6% on macOS 15 and 26 respectively. Warm time fell by 19.1% and 10.2%. The largest gain was the opaque GIF poster. The improvements differ by format. For example, the macOS 15 warm PNG median fell by 7.8% while the p95 rose by 32.2%. In the repeat on different hosts, first thumbnail time changed by −0.9% and +0.9%, while warm time fell by 7.4% and 2.0%.

On the 24 public GIFs, the corresponding changes in thumbnail time were -57.4% and -45.2%. Full cycle times changed by -7.4% and -9.6%. This set covers 1,233 frames and includes transparent background disposal. The synthetic opaque loop behaves differently. With twelve display surfaces retained, median time fell by 2.4% on each system. With four surfaces in the queue, median time rose by 6.1% and 6.9% and p95 rose by 38.9% and 17.5%. In the pooled alternating comparison the synthetic GIF decoder took 1.0% and 6.5% longer. These remaining slowdowns are measurable in this sample.

Animation throughput on the Macs fell in the first CPV-2 comparison and rose in the independent repeat by 8.0% and 25.3%. The two sets of hosts differ in scheduling and absolute speed. Neither result establishes a universal change in playback speed. The application preserves encoded delays and frame order. All timing comparisons below report work done per input or cycle and exclude intentional waits between frames.

## Additional paired measurements

The [repeat experiment](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026874) used separate macOS 15, macOS 26 and Windows x64 hosts. It ran the new version first, then the previous version twice and the new version again. The next four processes reversed this order. The original qualification results above remain in the report.

### CPV-2 Standard on macOS 15.8.3 · Apple M1 (Virtual)

Mean group scores over four processes per version. Higher is better.

| Group | 1.6.8 | 1.6.9 | Change |
| --- | ---: | ---: | ---: |
| Photo | 30707.8 | 33213.7 | +8.16% |
| Thumbnail | 37319.3 | 41676.1 | +11.67% |
| Animation | 138171.4 | 149254.2 | +8.02% |
| Overall | 36328.2 | 39397.4 | +8.45% |

The ten-format thumbnail test on this host used the original ABBA BAAB order twice with matching pixel checks. The geometric means were 17.820 → 17.658 ms (-0.91%) on first decode, 16.203 → 14.999 ms (-7.43%) on warm decodes and 25.315 → 22.381 ms (-11.59%) for warm p95.
### CPV-2 Standard on macOS 26.7.3 · Apple M1 (Virtual)

Mean group scores over four processes per version. Higher is better.

| Group | 1.6.8 | 1.6.9 | Change |
| --- | ---: | ---: | ---: |
| Photo | 42727.2 | 42224.7 | -1.18% |
| Thumbnail | 40178.8 | 53066.8 | +32.08% |
| Animation | 182041.1 | 228148.1 | +25.33% |
| Overall | 48956.0 | 50989.4 | +4.15% |

The ten-format thumbnail test on this host used the original ABBA BAAB order twice with matching pixel checks. The geometric means were 13.541 → 13.662 ms (+0.89%) on first decode, 12.310 → 12.064 ms (-2.00%) on warm decodes and 19.316 → 19.888 ms (+2.96%) for warm p95.

### Focused Windows x64 (AMD64) measurements

The [native probe](../tests/stage33_focus.cpp) uses the same generated inputs and decoder as CPV-2. Two blocks of eight processes give eight process medians per version. Each process checks the warm-up fingerprint and nine timed decodes per case. The table shows the median of those process medians in milliseconds. Lower is better.

| Case | 1.6.8 | 1.6.9 | Time change | Faster pairs out of 8 |
| --- | ---: | ---: | ---: | ---: |
| PNG thumbnail | 49.4430 | 50.6673 | +2.48% | 5 |
| HEIC thumbnail | 114.5490 | 114.4875 | -0.05% | 5 |
| GIF | 2.1658 | 2.2339 | +3.15% | 3 |
| Animated WebP | 9.2073 | 9.5262 | +3.46% | 2 |
| APNG | 25.3595 | 27.1901 | +7.22% | 1 |

[Individual timings, scores and fingerprints](stage74-repeat.json) are available for these additional comparisons. Host scheduling and changing CPU load can still affect short measurements.

## Alternating versions per input

The [short-interval comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026841) reduces the influence of host load on the comparison. The [native worker](../tools/stage70_interleave.cpp) links separately to each version. The [driver](../tools/stage70_interleave.py) verifies the generated input length and fingerprint before timing. Each process stays alive and decodes twice for warm-up. The driver then collects eight blocks of AB BA BA AB, with A for 1.6.8 and B for 1.6.9. Only one decode runs at a time. It checks every output fingerprint, including warm-up and the complete 12-frame sequence for animations. This experiment measures warmed decoder latency, excluding process launch, generation, interprocess communication, fingerprinting, screen refresh and file I/O.

The first two columns of timings show the median of 32 observations per version. The next column shows the median of the 32 individual relative changes in time. These statistics need not give the same percentage. Lower is better. The final column counts pairs where 1.6.9 finished sooner. [Individual pairs](stage74-alternating.json) are in milliseconds, always ordered by version.

### Windows x64 (AMD64)

| Decoder | 1.6.8 median, ms | 1.6.9 median, ms | Paired change | p95, ms | Faster pairs out of 32 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF animation | 2.8151 | 3.0489 | +5.20% | 3.536 → 3.430 | 7 |
| Animated WebP animation | 16.1445 | 15.7596 | -2.04% | 25.262 → 24.029 | 22 |
| APNG animation | 37.0486 | 36.4962 | +1.37% | 39.330 → 45.863 | 14 |

The geometric mean of the per-format median times changed as follows for animations 11.897 → 12.059 ms (+1.36%).

### macOS 15 arm64

| Decoder | 1.6.8 median, ms | 1.6.9 median, ms | Paired change | p95, ms | Faster pairs out of 32 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF animation | 1.7662 | 1.5941 | -4.30% | 2.251 → 2.415 | 17 |
| Animated WebP animation | 8.8108 | 8.7608 | -0.71% | 12.286 → 17.679 | 16 |
| APNG animation | 24.8772 | 23.8042 | -1.58% | 33.897 → 44.134 | 18 |
| JPEG 12 MP | 39.0748 | 37.5011 | -2.87% | 48.142 → 52.050 | 18 |
| PNG 12 MP | 42.7246 | 42.1457 | -2.62% | 56.250 → 64.112 | 18 |
| WebP 12 MP | 89.0859 | 89.0191 | -0.16% | 104.178 → 116.644 | 17 |
| JPEG 256 px | 17.8836 | 18.9777 | -1.51% | 27.671 → 33.866 | 17 |
| PNG 256 px | 39.8229 | 41.6044 | +0.72% | 51.068 → 55.218 | 16 |
| WebP 256 px | 93.8248 | 93.0831 | -2.36% | 127.632 → 107.408 | 18 |
| HEIC 256 px | 86.9022 | 88.1395 | -1.31% | 114.241 → 101.773 | 16 |
| AVIF 256 px | 109.3080 | 108.6639 | -2.62% | 131.097 → 135.599 | 18 |
| JPEG XL 256 px | 29.9265 | 30.3462 | +7.54% | 35.737 → 39.280 | 12 |
| GIF 256 px | 0.8813 | 0.1121 | -85.40% | 1.390 → 0.247 | 32 |
| Animated WebP 256 px | 2.4618 | 2.8191 | +7.39% | 3.781 → 4.517 | 10 |
| APNG 256 px | 5.3473 | 5.4059 | -3.32% | 9.895 → 8.970 | 18 |
| BMP 256 px | 4.5360 | 4.4151 | +1.69% | 9.121 → 7.676 | 16 |

The geometric mean of the per-format median times changed as follows for animations 7.288 → 6.927 ms (-4.95%), photos 52.982 → 52.011 ms (-1.83%) and thumbnails 15.848 → 13.204 ms (-16.68%).

### macOS 26 arm64

| Decoder | 1.6.8 median, ms | 1.6.9 median, ms | Paired change | p95, ms | Faster pairs out of 32 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF animation | 0.8839 | 0.8688 | +1.51% | 1.394 → 1.999 | 15 |
| Animated WebP animation | 4.3710 | 4.5805 | -1.70% | 10.659 → 8.768 | 17 |
| APNG animation | 22.1740 | 20.9969 | -2.11% | 44.610 → 42.509 | 17 |
| JPEG 12 MP | 40.2674 | 39.1720 | -6.39% | 121.059 → 59.221 | 18 |
| PNG 12 MP | 45.7441 | 44.9797 | -2.48% | 62.279 → 57.576 | 17 |
| WebP 12 MP | 96.1452 | 89.8815 | -3.01% | 135.486 → 116.488 | 18 |
| JPEG 256 px | 22.5263 | 21.8119 | -5.11% | 40.662 → 29.141 | 20 |
| PNG 256 px | 52.2911 | 50.1069 | -1.50% | 76.702 → 97.589 | 18 |
| WebP 256 px | 105.9492 | 108.4913 | -2.87% | 140.702 → 136.060 | 18 |
| HEIC 256 px | 104.0815 | 99.3867 | -4.97% | 131.521 → 113.484 | 20 |
| AVIF 256 px | 118.0071 | 121.1269 | +0.09% | 165.047 → 155.976 | 16 |
| JPEG XL 256 px | 26.4175 | 27.3183 | +6.23% | 38.630 → 46.669 | 14 |
| GIF 256 px | 0.4414 | 0.1396 | -60.45% | 0.691 → 0.312 | 31 |
| Animated WebP 256 px | 1.9058 | 1.6204 | -7.53% | 3.395 → 23.180 | 18 |
| APNG 256 px | 5.5135 | 5.4441 | +0.19% | 10.062 → 9.450 | 16 |
| BMP 256 px | 4.2719 | 4.1581 | +2.99% | 6.729 → 7.201 | 14 |

The geometric mean of the per-format median times changed as follows for animations 4.408 → 4.372 ms (-0.83%), photos 56.157 → 54.103 ms (-3.66%) and thumbnails 15.504 → 13.491 ms (-12.98%).

## Repeatability on Apple silicon

The [pilot](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52938279685) pre-expanded all replacements in short opaque loops in the generic decoder. It increased memory traffic and made the GIF playback workload slower on both machines. That change was dropped. The [next experiment](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52939051348) kept compact indexed frames and wrote newly allocated surfaces once. The final version also combines disposal and replacement on known blank GIF canvases. The two pilot runs are excluded from the pooled estimates below. The [release candidate](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026841) and [repeat](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026823) each alternate 32 pairs on the same host per workload. The [timing records](stage74-tune.json) include both pilots and the independent repeat.

The first four time changes compare per-case medians for each experiment. Pooled estimates combine the 64 observations per version in the two final runs. Group times are geometric means of the per-format medians. Lower is better. These are elapsed times, so a decrease means the decoder was faster.

| Host | Case | Full expansion | Indexed pilot | Final run | Final repeat | Pooled 1.6.8 → 1.6.9, ms | Pooled change |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | Thumbnails | -23.43% | -13.46% | -16.68% | -20.22% | 16.5418 → 13.5261 | -18.23% |
| macOS 15 | GIF thumbnail | -90.98% | -77.27% | -87.28% | -89.33% | 1.0771 → 0.1246 | -88.43% |
| macOS 15 | Animation | +31.91% | +0.64% | -4.95% | +1.08% | 6.4242 → 6.4967 | +1.13% |
| macOS 15 | GIF animation | +115.83% | +0.64% | -9.75% | -1.59% | 1.2358 → 1.2475 | +0.95% |
| macOS 15 | Animated WebP | -3.17% | +1.13% | -0.57% | +1.27% | 8.6898 → 8.7412 | +0.59% |
| macOS 15 | APNG | +9.83% | +0.17% | -4.31% | +3.61% | 24.6892 → 25.1463 | +1.85% |
| macOS 15 | Photos | +2.68% | -0.15% | -1.83% | +1.23% | 54.9634 → 55.1895 | +0.41% |
| macOS 26 | Thumbnails | -7.39% | -5.33% | -12.98% | -11.59% | 14.6426 → 13.0452 | -10.91% |
| macOS 26 | GIF thumbnail | -48.35% | -46.70% | -68.37% | -64.34% | 0.3781 → 0.1306 | -65.46% |
| macOS 26 | Animation | +16.64% | +7.89% | -0.83% | +0.25% | 4.6638 → 4.7671 | +2.21% |
| macOS 26 | GIF animation | +62.08% | +13.95% | -1.71% | +10.34% | 0.9506 → 1.0128 | +6.54% |
| macOS 26 | Animated WebP | -0.40% | +3.70% | +4.79% | -6.62% | 4.6108 → 4.6621 | +1.11% |
| macOS 26 | APNG | -1.69% | +6.29% | -5.31% | -2.21% | 23.1439 → 22.9431 | -0.87% |
| macOS 26 | Photos | +5.37% | -1.03% | -3.66% | +1.94% | 56.3506 → 55.1215 | -2.18% |

## Public GIF timing sample

The [preliminary macOS 26 comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52940071720) showed 10.4% less thumbnail time and 1.1% more time for a complete GIF cycle. This motivated the change to background disposal. The [next experiment](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52942121086) reduced cycle times by 8.1% and 9.9% on macOS 15 and 26, but transparent poster times rose by 6.4% and 2.4%. This led to the exact half-size palette path. These preliminary measurements are excluded from the table. The [paired run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026896) used 24 distinct public animations selected at equal intervals from the 681 GIFs in the replay corpus. The [driver](../tools/stage74_gif.py) checks each original against its archived byte length and SHA-256. The [C++ worker](../tools/stage74_gif.cpp) reads and verifies every decoded frame and the native 256 px thumbnail. The timer excludes I/O and fingerprinting. Each build warms up once and then takes eight measurements in counterbalanced order. The table reports geometric means of file medians in milliseconds. Cycle time includes preparation and all advances, with no scheduled delays or display time. The [individual samples](stage74-original-timing.json) contain no images.

| Host | Workload | 1.6.8 ms | 1.6.9 ms | Time change | Files faster |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | Thumbnail | 0.6232 | 0.2653 | -57.42% | 24/24 |
| macOS 15 | Preparation | 2.4575 | 2.4459 | -0.47% | 9/24 |
| macOS 15 | Full cycle | 6.2517 | 5.7872 | -7.43% | 14/24 |
| macOS 26 | Thumbnail | 0.3835 | 0.2101 | -45.21% | 23/24 |
| macOS 26 | Preparation | 1.9879 | 1.9581 | -1.50% | 14/24 |
| macOS 26 | Full cycle | 5.3838 | 4.8654 | -9.63% | 18/24 |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.6.8 and B is 1.6.9. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage74-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026928)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 17.077 → 16.628 (-2.6%) | 16.626 → 16.467 (-1.0%) | 18.154 → 22.126 (+21.9%) | 5 |
| PNG | 38.543 → 34.605 (-10.2%) | 35.973 → 33.157 (-7.8%) | 42.141 → 55.720 (+32.2%) | 4 |
| WebP | 90.840 → 90.975 (+0.1%) | 87.334 → 84.067 (-3.7%) | 104.699 → 103.271 (-1.4%) | 5 |
| HEIC | 83.788 → 77.195 (-7.9%) | 80.787 → 75.744 (-6.2%) | 98.093 → 98.878 (+0.8%) | 5 |
| AVIF | 99.323 → 92.123 (-7.2%) | 96.401 → 96.187 (-0.2%) | 114.260 → 111.995 (-2.0%) | 4 |
| JPEG XL | 31.641 → 26.254 (-17.0%) | 25.621 → 25.910 (+1.1%) | 34.338 → 33.317 (-3.0%) | 5 |
| GIF | 0.909 → 0.246 (-72.9%) | 0.605 → 0.103 (-82.9%) | 0.842 → 0.200 (-76.3%) | 8 |
| Animated WebP | 2.618 → 2.461 (-6.0%) | 2.624 → 2.186 (-16.7%) | 4.054 → 3.375 (-16.7%) | 5 |
| APNG | 4.892 → 5.027 (+2.8%) | 5.138 → 5.032 (-2.1%) | 7.036 → 5.670 (-19.4%) | 4 |
| BMP | 5.176 → 5.088 (-1.7%) | 4.197 → 4.341 (+3.4%) | 6.040 → 5.409 (-10.4%) | 4 |
| **Geometric mean** | 15.766 → 13.123 (-16.8%) | 14.298 → 11.564 (-19.1%) | 18.410 → 15.801 (-14.2%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026833)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 14.995 → 14.888 (-0.7%) | 14.712 → 14.834 (+0.8%) | 16.794 → 15.889 (-5.4%) | 2 |
| PNG | 32.479 → 32.088 (-1.2%) | 32.323 → 31.754 (-1.8%) | 36.056 → 45.483 (+26.1%) | 6 |
| WebP | 73.523 → 74.180 (+0.9%) | 69.772 → 71.591 (+2.6%) | 77.767 → 85.822 (+10.4%) | 2 |
| HEIC | 62.738 → 61.296 (-2.3%) | 53.512 → 56.105 (+4.8%) | 71.471 → 65.140 (-8.9%) | 1 |
| AVIF | 86.400 → 86.609 (+0.2%) | 82.818 → 80.568 (-2.7%) | 99.741 → 99.268 (-0.5%) | 5 |
| JPEG XL | 21.440 → 23.035 (+7.4%) | 21.502 → 22.071 (+2.6%) | 24.532 → 26.751 (+9.0%) | 4 |
| GIF | 0.386 → 0.158 (-59.0%) | 0.297 → 0.094 (-68.3%) | 0.568 → 0.132 (-76.7%) | 8 |
| Animated WebP | 1.771 → 1.750 (-1.2%) | 1.594 → 1.632 (+2.4%) | 2.055 → 2.930 (+42.6%) | 4 |
| APNG | 4.560 → 4.307 (-5.5%) | 4.378 → 4.564 (+4.2%) | 7.510 → 6.790 (-9.6%) | 3 |
| BMP | 6.218 → 4.553 (-26.8%) | 4.674 → 4.431 (-5.2%) | 7.703 → 5.045 (-34.5%) | 5 |
| **Geometric mean** | 12.323 → 10.894 (-11.6%) | 11.183 → 10.041 (-10.2%) | 14.946 → 13.043 (-12.7%) | |

## Paired frame handoff on macOS 15

The [macOS 15.8.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026928) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 22.073 → 22.067 (-0.0%) | 31.637 → 24.411 (-22.8%) | 4 |
| PNG 12 MP | 33.681 → 33.797 (+0.3%) | 35.770 → 35.266 (-1.4%) | 3 |
| WebP 12 MP | 71.271 → 71.326 (+0.1%) | 75.924 → 75.626 (-0.4%) | 5 |
| GIF | 1.817 → 1.774 (-2.4%) | 2.144 → 2.268 (+5.8%) | 6 |
| Animated WebP | 8.791 → 8.760 (-0.4%) | 14.757 → 10.240 (-30.6%) | 4 |
| APNG | 20.016 → 20.154 (+0.7%) | 31.495 → 27.349 (-13.2%) | 1 |
| GIF decoder | 0.945 → 0.956 (+1.2%) | 1.085 → 1.070 (-1.4%) | 4 |
| WebP animation decoder | 6.351 → 6.324 (-0.4%) | 11.360 → 6.938 (-38.9%) | 6 |
| APNG decoder | 17.480 → 17.733 (+1.5%) | 21.675 → 24.766 (+14.3%) | 0 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 1.796 → 1.746 (-2.8%) | 0.000 → 0.001 (+26.8%) | 0.022 → 0.026 (+17.6%) |
| Animated WebP | 2.563 → 2.578 (+0.6%) | 0.002 → 0.002 (-1.8%) | 6.178 → 6.171 (-0.1%) |
| APNG | 13.862 → 13.998 (+1.0%) | 0.004 → 0.002 (-44.6%) | 6.116 → 6.167 (+0.8%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Paired frame handoff on macOS 26

The [macOS 26.7.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026833) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 34.885 → 36.003 (+3.2%) | 42.359 → 46.764 (+10.4%) | 2 |
| PNG 12 MP | 37.881 → 42.822 (+13.0%) | 50.489 → 57.934 (+14.7%) | 2 |
| WebP 12 MP | 76.958 → 76.677 (-0.4%) | 91.506 → 100.514 (+9.8%) | 5 |
| GIF | 1.685 → 1.644 (-2.4%) | 2.785 → 2.810 (+0.9%) | 3 |
| Animated WebP | 8.187 → 8.356 (+2.1%) | 10.521 → 11.170 (+6.2%) | 3 |
| APNG | 23.594 → 24.500 (+3.8%) | 27.267 → 35.318 (+29.5%) | 3 |
| GIF decoder | 1.083 → 0.968 (-10.6%) | 1.470 → 1.980 (+34.7%) | 5 |
| WebP animation decoder | 4.650 → 4.793 (+3.1%) | 5.672 → 5.816 (+2.5%) | 4 |
| APNG decoder | 20.588 → 20.557 (-0.2%) | 24.504 → 28.963 (+18.2%) | 5 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 1.646 → 1.617 (-1.8%) | 0.001 → 0.001 (+12.2%) | 0.034 → 0.034 (+0.1%) |
| Animated WebP | 3.173 → 3.303 (+4.1%) | 0.004 → 0.004 (+11.5%) | 4.678 → 4.857 (+3.8%) |
| APNG | 18.431 → 19.720 (+7.0%) | 0.004 → 0.003 (-8.4%) | 4.783 → 4.732 (-1.1%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage74-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026928) | GIF | 2.418 → 2.566 (+6.1%) | 3.735 → 5.189 (+38.9%) | 0.033 → 0.049 (+46.6%) | 2 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026928) | WebP | 8.812 → 9.102 (+3.3%) | 31.140 → 11.603 (-62.7%) | 5.111 → 5.043 (-1.3%) | 3 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026928) | APNG | 23.402 → 24.674 (+5.4%) | 36.509 → 32.539 (-10.9%) | 4.906 → 4.954 (+1.0%) | 5 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026833) | GIF | 1.541 → 1.647 (+6.9%) | 2.240 → 2.632 (+17.5%) | 0.030 → 0.037 (+21.0%) | 2 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026833) | WebP | 7.043 → 6.732 (-4.4%) | 9.221 → 8.996 (-2.4%) | 4.066 → 3.807 (-6.4%) | 5 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026833) | APNG | 22.316 → 22.438 (+0.5%) | 28.571 → 26.164 (-8.4%) | 3.871 → 3.893 (+0.6%) | 3 |

### Preparation and frame advance without display surfaces

The [viewer probe](../tools/stage55_motion.cpp) reports the median combined time for preparation and advancement across 36 samples of each 12-frame input. The frame digests agree across builds. The timer stops before each image() call. With direct row presentation enabled from frame zero, some BGRA expansion can happen in that untimed call. These values describe player preparation and state changes only. Use the retained-frame and queue tables above for the cost of producing displayable frames. Times are in milliseconds and lower is better.

| Host | GIF | WebP | APNG |
| --- | ---: | ---: | ---: |
| macOS 15 | 1.981 → 2.024 (+2.2%) | 3.632 → 3.784 (+4.2%) | 15.210 → 13.736 (-9.7%) |
| macOS 26 | 1.605 → 1.618 (+0.8%) | 3.464 → 3.843 (+10.9%) | 20.693 → 18.465 (-10.8%) |

## What changed

* **GIF thumbnails.** An opaque indexed first frame can be reduced directly to its destination size. A new colour contributes its exact horizontal coverage at the left boundary and its remaining weight to following columns. Repeated source lines share one change list. The reducer rounds once after combining both axes. No full BGRA source allocation is needed on this path. At exactly half width and height the decoder adds four palette samples in independent 16-bit lanes including alpha. Transparent colours contribute zero, with one rounding step for each output channel. This works for dense and transparent GIFs. The source limit is eight mebipixels and each axis must shrink by at least two. Other transparent images, dense arbitrary scales and small reductions use the regular colour reducer.
* **GIF playback on Apple silicon.** A new indexed presentation surface starts with the verified palette colours, avoiding an initial full clear. Repeated lines reuse the expanded row after a complete comparison of the indices. The decoder checks the alpha of larger independent opaque frame sets in parallel. It keeps disposal, delays, loop counts, transparency and retained display surfaces intact. The generic decoder keeps large replacement frames indexed.
* **Transparent GIF frames.** When a background disposal leaves a known blank canvas, the compositor clears only the part of the old rectangle that remains exposed. It writes all pixels of the next rectangle, converting hidden RGB to transparent black. A retained layer invalidates this assumption until a full transparent clear. Restore-previous requests preserve their exact saved pixels. The macOS display provider takes its own copy of an already premultiplied binary-alpha canvas, avoiding a redundant conversion.
* **Diagnostics.** A direct scan can identify specific ECW and MrSID headers after the viewer and thumbnail paths both fail. This produces a fixed unsupported-format result. Folder scans, file associations and the benchmark inputs and scoring remain unchanged.

The [native tests](../tests/stage74_tests.cpp) compare every output byte with the serial reference across odd sizes and fractional boundaries. They include a dense final row after partial work, palette bounds, cancellation, alpha fallback, three animation cycles with a retained surface, 128 additional transitions with partial overlaps, background and restore-previous disposal, and positive and incomplete header controls. On Linux x64, 576 additional trials compared the indexed path against independent integer overlap sums. They included 64 binary-alpha half-size reductions, source axes of 65,535 pixels, a frame at the eight-mebipixel limit and solid white rounded to one pixel. All bytes matched with the test harness and indexed reducer built under AddressSanitizer and UndefinedBehaviorSanitizer.

## Format investigation

The [roadmap](ROADMAP_AFTER_1.6.0.md) calls for evidence of original inputs, sufficient technical documentation for an independent decoder and terms permitting the intended distribution. An extension is eligible for registration only after a native decoder produces verifiable pixels for display and thumbnails. The registered list remains at 259.

### Public inputs

The [manifest](stage74-formats.jsonl) contains 20 unique SHA-256 values, public URLs, byte counts, six output checks per file and the 1.6.9 diagnostic outcome. No original artwork or map data is redistributed. On Linux x64 the [replay worker](../tools/stage42_replay.cpp) ran against the pinned 1.6.8 development tree and the release candidate. For each original it requested a display image and stream thumbnails at 96, 128, 256, 512 and 1,024 pixels. It also compared the stream result against the in-memory decoder for each size. All 240 display and stream requests across both versions declined these inputs. These are expected negative controls and count separately from successful decodes.

| Input family | Originals | Diagnostic with 1.6.9 | Status |
| --- | ---: | --- | --- |
| ECW | 5 v2, 1 v3 | ECW, V2 or V3 | Header only |
| MrSID | 3 MG2, 3 MG3 | MrSID, MG2 or MG3 | Header only |
| PaintTool SAI 1 | 8 | UNKNOWN | No reliable identification |

The tests used [OSGeo sample data](https://download.osgeo.org/gdal/data/), [GDAL raster fixtures](https://github.com/OSGeo/gdal/tree/f8eab7348ce7305b8d86a43dadd00f705f767d6f/autotest/gdrivers/data) and [SAI test artwork](https://github.com/UserIsntAvailable/saire/tree/dfcd8e13441040dca1cec48c0e99167efdd06d45/res). The [test executable](../tests/stage74_tests.cpp) accepts a single path for reproducing the Diagnostic result. To reproduce the six size checks, pass the verified file bytes to the standard input of stage42_replay with --compare-memory. A dash in the manifest means there were no output pixels.

Diagnostic only applies the new map labels after both native paths fail. It checks several header fields, including geometry and band or level fields for the observed v2 and SID layouts, or matching signature and file type boxes for ECW v3. A match indicates a known layout and supplies no assurance about the rest of the file. A suffix alone cannot produce this result. Resource limits and I/O errors keep their own codes. Individual files can be checked directly on Windows. Recursive directory scans still follow the registered list. The private report includes fixed tokens only.

### Technical and distribution review

| Format | Findings and next evidence required |
| --- | --- |
| JPEG AI | The [JPEG committee](https://jpeg.org/jpegai/) identifies ISO/IEC 6048-1 and ITU-T T.840.1 as the coding specification. [T.840.4](https://www.itu.int/rec/T-REC-T.840.4-202606-I/en) covers conformance. The June 2026 edition was listed for TIES users at review time. The [software page](https://jpeg.org/jpegai/software.html) links the reference project. No complete, pinned combination of conformance streams, expected pixels and permission to ship the required parameter data was established. Independent fixed-precision inference and memory bounds remain open. |
| ECW | The [Library of Congress](https://www.loc.gov/preservation/digital/formats/fdd/fdd000648.shtml) describes partial disclosure. [GDAL](https://gdal.org/en/stable/drivers/raster/ecw.html) documents the vendor SDK and licensing conditions. A complete independent specification for reconstructing the tested wavelet data and applicable distribution terms remain unresolved. No SDK is linked. |
| MrSID | The [format description](https://www.loc.gov/preservation/digital/formats/fdd/fdd000031.shtml) and [Extensis developer information](https://www.extensis.com/support/developers) describe the proprietary format and separately licensed developer kits. This review found insufficient standalone detail to implement and verify the MG2 and MG3 transforms. No SDK or runtime is included. |
| SAI 1 | The [vendor FAQ](https://www.systemax.jp/en/sai/faq_spec.html) discusses file integrity. The [SAI2 description](https://github.com/photopea/SAI2-specification) applies to a different layout. The eight originals stayed opaque. No independently usable v1 composite specification or reference renderings were established. Two separate [SAI2 controls](stage71-artwork.csv) rendered at 3,000 × 3,000 and 2,550 × 3,300 in both versions. Each display fingerprint and all five thumbnail fingerprints matched the retained records. |

No third-party codec, vendor SDK, trained parameters or external service is part of the application. Distribution decisions above concern material available for this release. They make no claim that future independent implementations are prohibited.

### Legacy camera originals

The live raw.pixls.us index returned HTTP 503. The retained [catalogue](https://raw.pixls.us/json/getrepository.php) contains 2,020 records and has SHA-256 7f5832461c703641e377ed53f37597049efbe40e535b9eea1f4cf3a00255b169. None of the six requested extensions appeared in it. Checks of [RAWSamples](https://rawsamples.ch/index.php/en/), the [file format sample directory](https://sembiance.com/fileFormatSamples/image/), camera-specific descriptions and public repository listings did not establish additional genuine originals. These searches cannot exclude private archives. No reference pixels or grant to redistribute sample captures was established for the six formats.

| Requested format | Evidence still needed |
| --- | --- |
| Casio BAY | The [Casio capture notes](https://www.inweb.ch/foto/rawformat.html) describe NOCOMP.BAY from QV-2000UX, QV-3000EX and QV-3500EX cameras. A camera original with matching dimensions and colour reference is needed. QV CAM does not validate this layout. |
| Phase One CAP | [PRONOM fmt/1060](https://pronom.nationalarchives.gov.uk/fmt/1060) records CAP and CAPTURE with two byte orders. A capture with sensor pixels and a verified rendering is still missing. Existing IIQ coverage does not establish CAP compatibility. |
| OBM | No verified camera model, original or sensor layout could be matched to this label. |
| Pentax PTX | The [Pentax RAW description](https://www.panix.com/~johnf/raw/) documents PEF and DNG. A genuine PTX camera file and packing details are required. GPU assembly with the same suffix was excluded. |
| PXN | No verified camera file with a reference frame and corresponding description of sample packing was identified. |
| Rawzor RWZ | The [vendor](https://rawzor.com/rawzor/) describes lossless RAW compression. The public [signature example](https://github.com/theseus-rs/file-type/blob/main/test_data/wikidata/wikidata-28205424-signature-0.rwz) is only six bytes. A complete stream, its byte-identical uncompressed counterpart and a usable coding description are required. |

## Reference checks

The [vector run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026813) compared 1,443 retained inputs and 111 SVGA files. Fingerprints and expected playback outcomes were checked against the archived records.
The [Linux animation run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026829) compared 681 GIF, 651 animated WebP and 532 APNG files. All 1,864 animations and 112,439 frames matched the automatic and serial checks, including frame timing, loop transitions and thumbnails. A [second full replay on macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026876) exercised the Apple silicon viewer paths. All 1,864 verified files passed the same comparisons, including every frame and the retained thumbnail fingerprints.

The [compatibility set](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026712) contains 2,736 files. The hosted jobs verified 2,422 records directly. Native rechecks of matching source bytes added 228 outcomes, bringing the total to 2,650. The [recheck ledger](stage74-public-rechecks.csv) identifies each additional result and the 86 unavailable files. Of the 89 RAW files unavailable in 1.6.8, 3 were obtained from additional public sources with identical byte counts and SHA-256 digests. The remaining 86 originals returned HTTP 503 or timed out and no verified alternative was available. These are excluded from successful tests. An expected result can be a full decode, preview, partial recovery or rejection.

## Native regression and package checks

| Job | Hosted targets | CTest executions | Failures | Skips |
| --- | --- | ---: | ---: | ---: |
| [Windows](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026769) | x64 and ARM64 | 226 + 226 | 0 | 0 |
| [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026928) | Apple silicon | 222 | 0 | 0 |
| [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026833) | Apple silicon | 222 | 0 | 0 |
| [Linux](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026769) | x64 and ARM64 | 220 + 220 | 0 | 0 |
| **All six jobs** | | **1,336** | **0** | **0** |

The [Windows source kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026835) and the Apple silicon kit compiled separately from the development tree. The [installer build](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/4e0e3963f527caf882796a68a7772cda1a64a83a2cb140edebf8caa591ef39d5) and [public replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52946026712) use the same candidate. The release checks also cover 21 HEIF sequences, AV1 references, tiles and transparency, default and scalar CPV-2 dispatch, the CPV-3 suite, Windows installation checks and macOS app and Quick Look packaging.

The application, extension and remaining files inside both macOS packages matched their respective qualified bundles. Both declare macOS 15.0 as the minimum system. The package built on macOS 15 is the one distributed for both systems.

The platform timings come from hosted runners. Screen presentation, physical camera hardware and real Finder scheduling require separate checks. Windows installers are unsigned. The macOS application and extension use ad hoc signatures. The macOS package is not notarised.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.6.9) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52959561281)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.6.8 and skipped the update from 1.6.9.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.6.9-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.9/ClassicPhotoViewer-1.6.9-Windows-ARM64-source.zip) | 1935148 | `06e35cffc918489dfcdafa305768eff6a20d2295263bbbd743cde78ce00b0cd3` |
| [ClassicPhotoViewer-1.6.9-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.9/ClassicPhotoViewer-1.6.9-Windows-x64-AMD64-source.zip) | 1936782 | `52464bd540832d04b2038d7533c5f0a5c368de572521f0a1b847e3bac78fe011` |
| [ClassicPhotoViewer-1.6.9-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.9/ClassicPhotoViewer-1.6.9-macOS-Apple-silicon-arm64-source.zip) | 1789631 | `d2481c619e6e1390f1791299e6ae69e22deb1e46ae77f0dcd20ddf26c5a2a0b0` |
| [ClassicPhotoViewer-1.6.9-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.9/ClassicPhotoViewer-1.6.9-macOS-Apple-silicon-arm64.pkg) | 6369302 | `82a08307717adfce196aad55438775f4a0f417caf7ebb4f0673a9b64ea24b5a1` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.9/ClassicPhotoViewerSetup-arm64.exe) | 13630976 | `c4e1d28a842a73e1b0906b220e61d9a2fe89689c71d16673d3ce28df15e9eccb` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.9/ClassicPhotoViewerSetup.exe) | 14359040 | `a1dcb06282aba243f1f586b542bb3edbdc4c7a394e2af2ed36632a6aefe35cbe` |
