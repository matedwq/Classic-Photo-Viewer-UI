# Classic Photo Viewer UI 1.6.8 · Stage 73

[Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.6.8) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage73-1.6.8) · [Roadmap](ROADMAP_AFTER_1.6.0.md) · [Previous measurements](STAGE_72.md)

The shared native C++23 code runs on Windows x64 (AMD64), Windows ARM64 and Apple silicon. The list of 259 registered extensions stays the same. Measurements cover thumbnail generation and animation on both supported macOS generations. Time spent in the decoder is separate from Finder scheduling and display refresh.

## Time and throughput

For each row, the same hosted machine ran CPV-2 Standard twice per version in the order 1.6.7, 1.6.8, 1.6.8, 1.6.7. The table shows percentage changes in the arithmetic means of the group scores. Higher throughput is better. CPV-2 inputs, measurement, scoring and the optional CPV-3 suite are unchanged. [Per-case measurements](stage73-performance.csv) include throughput in GPix/s and latency in milliseconds. [Individual runs](stage73-scores.csv) include peak process memory.

| Host | Photos | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | +0.80% | +3.60% | +1.75% | +1.18% |
| Windows ARM64 | -0.49% | +1.73% | +0.13% | -0.21% |
| macOS 15 arm64 | -2.22% | -6.51% | -5.38% | -2.85% |
| macOS 26 arm64 | -0.80% | -2.66% | +1.74% | -0.77% |

| Job | Reported processor | 1.6.7 mean peak, MiB | 1.6.8 mean peak, MiB |
| --- | --- | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 7763 64-Core Processor | 538.2 | 538.7 |
| Windows ARM64 | Cobalt 100 | 543.9 | 544.0 |
| macOS 15 arm64 | Apple M1 (Virtual) | 787.1 | 816.0 |
| macOS 26 arm64 | Apple M1 (Virtual) | 902.0 | 903.0 |

The Windows builds improved thumbnail and animation throughput in this comparison. On the virtual Macs the results depend on the workload. The primary CPV-2 run shows lower thumbnail throughput on both hosts, and lower animation throughput on macOS 15. In the independent eight-process repeats, both group scores fell on both Macs. In the two short-interval runs combined, thumbnail time increased by 3.12% on macOS 15 and decreased by 1.88% on macOS 26. The decoder animation times increased by 1.74% and 4.61%, respectively. In the dedicated ten-format thumbnail test, the geometric mean of the warm medians increased by 1.9% on macOS 15 and 5.1% on macOS 26. The first animated WebP thumbnail was 15.3% faster on macOS 15 and 14.5% faster on macOS 26. Improvements in the display path do not establish a general speedup in the decoder benchmarks.

In the viewer test retaining twelve display surfaces, WebP and APNG took 11.0% and 6.1% less time on macOS 15. GIF took 5.5% more time. On macOS 26 all three medians moved by 1% or less, with worse p95. With a queue holding the current frame and three successors, WebP time fell 19.8% on macOS 15 and 4.9% on macOS 26. In that same test GIF time increased by 2.1% and 17.0%. APNG took 1.3% more time on macOS 15 and 3.1% less time on macOS 26. These are hosted M1 measurements. GIF, thumbnail latency and the slower tails still need attention on physical Macs.

The 42-surface KTX2 workload took 49.9% less elapsed time in the final Linux comparison. In the longer DICOM repeat, two workloads took 17.4% and 23.0% less time. The largest differed by +0.6%. See the scientific replay for the input hashes, test procedure and all measurements.

## Additional paired measurements

The [repeat experiment](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058765) used separate macOS 15, macOS 26 and Windows x64 hosts. It ran the new version first, then the previous version twice and the new version again. The next four processes reversed this order. The original qualification results above remain in the report.

### CPV-2 Standard on macOS 15.8.3 · Apple M1 (Virtual)

Mean group scores over four processes per version. Higher is better.

| Group | 1.6.7 | 1.6.8 | Change |
| --- | ---: | ---: | ---: |
| Photo | 33349.4 | 32700.7 | -1.95% |
| Thumbnail | 43847.9 | 36159.2 | -17.53% |
| Animation | 176686.6 | 164284.7 | -7.02% |
| Overall | 40463.0 | 38783.8 | -4.15% |

The ten-format thumbnail test on this host used the original ABBA BAAB order twice with matching pixel checks. The geometric means were 17.838 → 17.443 ms (-2.22%) on first decode, 16.533 → 16.927 ms (+2.38%) on warm decodes and 22.986 → 23.103 ms (+0.51%) for warm p95.
### CPV-2 Standard on macOS 26.7.3 · Apple M1 (Virtual)

Mean group scores over four processes per version. Higher is better.

| Group | 1.6.7 | 1.6.8 | Change |
| --- | ---: | ---: | ---: |
| Photo | 54185.6 | 52747.0 | -2.65% |
| Thumbnail | 58942.2 | 56811.4 | -3.62% |
| Animation | 293340.0 | 241922.5 | -17.53% |
| Overall | 64630.5 | 61684.6 | -4.56% |

The ten-format thumbnail test on this host used the original ABBA BAAB order twice with matching pixel checks. The geometric means were 11.624 → 11.421 ms (-1.75%) on first decode, 10.644 → 10.487 ms (-1.47%) on warm decodes and 13.609 → 13.045 ms (-4.14%) for warm p95.

### Focused Windows x64 (AMD64) measurements

The [native probe](../tests/stage33_focus.cpp) uses the same generated inputs and decoder as CPV-2. Two blocks of eight processes give eight process medians per version. Each process checks the warm-up fingerprint and nine timed decodes per case. The table shows the median of those process medians in milliseconds. Lower is better.

| Case | 1.6.7 | 1.6.8 | Time change | Faster pairs out of 8 |
| --- | ---: | ---: | ---: | ---: |
| PNG thumbnail | 41.0637 | 41.2062 | +0.35% | 2 |
| HEIC thumbnail | 98.4181 | 96.6452 | -1.80% | 5 |
| GIF | 1.8687 | 2.2091 | +18.21% | 4 |
| Animated WebP | 11.0212 | 10.8954 | -1.14% | 3 |
| APNG | 26.3396 | 25.8426 | -1.89% | 5 |

[Individual timings, scores and fingerprints](stage73-repeat.json) are available for these additional comparisons. Host scheduling and changing CPU load can still affect short measurements.

## Alternating versions per input

The [short-interval comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058545) reduces the influence of host load on the comparison. The [native worker](../tools/stage70_interleave.cpp) links separately to each version. The [driver](../tools/stage70_interleave.py) verifies the generated input length and fingerprint before timing. Each process stays alive and decodes twice for warm-up. The driver then collects eight blocks of AB BA BA AB, with A for 1.6.7 and B for 1.6.8. Only one decode runs at a time. It checks every output fingerprint, including warm-up and the complete 12-frame sequence for animations. This experiment measures warmed decoder latency, excluding process launch, generation, interprocess communication, fingerprinting, screen refresh and file I/O.

The first two columns of timings show the median of 32 observations per version. The next column shows the median of the 32 individual relative changes in time. These statistics need not give the same percentage. Lower is better. The final column counts pairs where 1.6.8 finished sooner. [Individual pairs](stage73-alternating.json) are in milliseconds, always ordered by version.

### Windows x64 (AMD64)

| Decoder | 1.6.7 median, ms | 1.6.8 median, ms | Paired change | p95, ms | Faster pairs out of 32 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF animation | 2.6450 | 2.5739 | -2.96% | 3.063 → 3.030 | 22 |
| Animated WebP animation | 11.7270 | 11.4989 | -1.23% | 13.541 → 14.909 | 18 |
| APNG animation | 27.6794 | 28.0779 | +0.88% | 34.762 → 34.871 | 14 |

The geometric mean of the per-format median times changed as follows for animations 9.504 → 9.402 ms (-1.08%).

### macOS 15 arm64

| Decoder | 1.6.7 median, ms | 1.6.8 median, ms | Paired change | p95, ms | Faster pairs out of 32 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF animation | 1.1830 | 1.2641 | +5.10% | 1.619 → 2.106 | 14 |
| Animated WebP animation | 8.9639 | 8.4826 | -4.31% | 12.024 → 10.481 | 20 |
| APNG animation | 21.7170 | 23.6932 | +8.39% | 25.108 → 32.621 | 6 |
| JPEG 12 MP | 36.5465 | 34.5263 | -1.71% | 40.267 → 46.390 | 17 |
| PNG 12 MP | 41.0113 | 41.1768 | +4.69% | 54.141 → 56.639 | 12 |
| WebP 12 MP | 89.4555 | 86.3856 | -3.78% | 97.995 → 97.060 | 20 |
| JPEG 256 px | 16.8865 | 18.3380 | +5.39% | 23.618 → 22.738 | 14 |
| PNG 256 px | 35.9798 | 39.2265 | +3.35% | 52.002 → 54.199 | 12 |
| WebP 256 px | 90.4425 | 93.7674 | +1.44% | 105.686 → 110.249 | 12 |
| HEIC 256 px | 90.5273 | 82.2001 | -4.70% | 122.405 → 109.587 | 22 |
| AVIF 256 px | 105.5243 | 102.4308 | -1.09% | 128.736 → 135.618 | 18 |
| JPEG XL 256 px | 29.3322 | 30.0012 | +3.44% | 35.425 → 33.783 | 14 |
| GIF 256 px | 1.1630 | 1.2857 | +24.04% | 1.905 → 2.074 | 12 |
| Animated WebP 256 px | 2.7095 | 3.0056 | -5.04% | 7.424 → 5.821 | 18 |
| APNG 256 px | 5.1505 | 5.1906 | -0.69% | 10.130 → 9.998 | 17 |
| BMP 256 px | 4.8929 | 4.4813 | -6.86% | 6.037 → 6.843 | 19 |

The geometric mean of the per-format median times changed as follows for animations 6.129 → 6.334 ms (+3.33%), photos 51.182 → 49.707 ms (-2.88%) and thumbnails 16.171 → 16.539 ms (+2.28%).

### macOS 26 arm64

| Decoder | 1.6.7 median, ms | 1.6.8 median, ms | Paired change | p95, ms | Faster pairs out of 32 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF animation | 0.8856 | 1.0229 | +6.30% | 2.147 → 1.822 | 13 |
| Animated WebP animation | 5.3498 | 5.4195 | +7.89% | 9.630 → 9.995 | 15 |
| APNG animation | 26.2354 | 28.2142 | +2.74% | 59.157 → 50.637 | 15 |
| JPEG 12 MP | 46.9375 | 50.6165 | +13.87% | 75.547 → 138.643 | 11 |
| PNG 12 MP | 45.4974 | 49.9395 | +8.86% | 58.947 → 66.444 | 12 |
| WebP 12 MP | 84.7656 | 91.0170 | +4.27% | 105.689 → 111.404 | 13 |
| JPEG 256 px | 20.3399 | 19.3009 | -1.78% | 28.035 → 49.301 | 17 |
| PNG 256 px | 37.0034 | 38.5835 | +3.93% | 54.455 → 50.889 | 12 |
| WebP 256 px | 88.0055 | 93.9338 | +2.56% | 159.256 → 117.622 | 13 |
| HEIC 256 px | 68.2400 | 73.2160 | +7.70% | 89.835 → 90.688 | 10 |
| AVIF 256 px | 98.8891 | 104.8348 | +2.75% | 117.124 → 123.417 | 12 |
| JPEG XL 256 px | 22.3147 | 22.0052 | -8.82% | 41.100 → 27.761 | 21 |
| GIF 256 px | 0.1977 | 0.2004 | +1.38% | 0.325 → 0.397 | 13 |
| Animated WebP 256 px | 1.6189 | 1.5923 | -8.10% | 3.673 → 2.256 | 21 |
| APNG 256 px | 4.7931 | 4.6107 | -5.74% | 9.237 → 6.519 | 22 |
| BMP 256 px | 4.6672 | 4.4704 | -5.15% | 6.008 → 6.161 | 22 |

The geometric mean of the per-format median times changed as follows for animations 4.991 → 5.388 ms (+7.96%), photos 56.569 → 61.275 ms (+8.32%) and thumbnails 12.173 → 12.276 ms (+0.85%).

## Repeatability on Apple silicon

The [first candidate](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52925927152) raised median paired time for animated WebP on macOS 26 by more than 20%. A second pass bounded the row allocation, reused the first display buffer and tested indexed GIF posters. Two independent macOS 26 checks of the second candidate ([first run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52927497248), [repeat](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52927497450)) showed a regression on GIF thumbnails. The final revision restored the parallel ARM64 palette reducer, reused complete output lines of compact posters and enabled direct presentation of independent first frames. The final comparison above is accompanied by an [independent repeat](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058630) on both macOS versions. Each run compares its own build of 1.6.7 and the candidate on the same hosted machine. Timing varies across machines. Each case uses the same generated input and output fingerprints throughout. [Supporting data](stage73-tune.json) covers the pilot and the repeat.

Each cell below reports the change in time, with lower values indicating faster decoding. Group values compare the geometric means of per-format median times. The pooled column takes 64 observations per version for each workload across the two final runs. It excludes the first candidate.

| Host | Case | First candidate | Final run | Final repeat | Pooled 1.6.7 → 1.6.8, ms | Pooled change |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | Thumbnails | -6.84% | +2.28% | +4.40% | 17.6505 → 18.2009 | +3.12% |
| macOS 15 | Animation | +2.38% | +3.33% | +0.55% | 6.2586 → 6.3675 | +1.74% |
| macOS 15 | GIF | +7.16% | +6.86% | -4.78% | 1.1897 → 1.1774 | -1.03% |
| macOS 15 | Animated WebP | -5.70% | -5.37% | +3.09% | 8.7244 → 8.6938 | -0.35% |
| macOS 15 | APNG | +6.21% | +9.10% | +3.56% | 23.6199 → 25.2203 | +6.78% |
| macOS 15 | Photos | +2.08% | -2.88% | -1.89% | 55.6499 → 54.9918 | -1.18% |
| macOS 26 | Thumbnails | +1.17% | +0.85% | -2.01% | 11.5612 → 11.3433 | -1.88% |
| macOS 26 | Animation | +10.22% | +7.96% | +0.53% | 3.8943 → 4.0739 | +4.61% |
| macOS 26 | GIF | +9.24% | +15.51% | -0.51% | 0.7517 → 0.7937 | +5.58% |
| macOS 26 | Animated WebP | +16.76% | +1.30% | +0.69% | 4.1332 → 4.3787 | +5.94% |
| macOS 26 | APNG | +4.98% | +7.54% | +1.41% | 19.0085 → 19.4551 | +2.35% |
| macOS 26 | Photos | +5.13% | +8.32% | +1.83% | 47.2428 → 48.9995 | +3.72% |

The second candidate measured the following times for the macOS 26 GIF poster. Both runs were excluded from the pooled comparison.

* interleave-macos-26 measured 0.3591 → 0.6144 ms. Median paired change was +113.14%.
* tuned-macos-26 measured 0.2371 → 0.5348 ms. Median paired change was +123.68%.

* The first run of the shipping version measured 0.1977 → 0.2004 ms. Median paired change was +1.38%.
* The repeat of the shipping version measured 0.2129 → 0.2057 ms. Median paired change was -0.48%.

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.6.7 and B is 1.6.8. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage73-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058526)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 14.829 → 14.824 (-0.0%) | 14.667 → 14.606 (-0.4%) | 16.951 → 14.866 (-12.3%) | 7 |
| PNG | 31.810 → 31.484 (-1.0%) | 31.369 → 30.891 (-1.5%) | 40.989 → 32.276 (-21.3%) | 7 |
| WebP | 79.076 → 77.980 (-1.4%) | 78.453 → 78.390 (-0.1%) | 86.964 → 81.443 (-6.3%) | 5 |
| HEIC | 68.873 → 69.342 (+0.7%) | 69.041 → 68.767 (-0.4%) | 80.319 → 80.757 (+0.5%) | 5 |
| AVIF | 84.265 → 83.785 (-0.6%) | 83.624 → 83.954 (+0.4%) | 86.478 → 98.748 (+14.2%) | 2 |
| JPEG XL | 26.614 → 27.765 (+4.3%) | 25.884 → 26.450 (+2.2%) | 27.635 → 34.644 (+25.4%) | 3 |
| GIF | 0.790 → 0.855 (+8.2%) | 0.674 → 0.752 (+11.6%) | 0.851 → 1.465 (+72.0%) | 3 |
| Animated WebP | 2.910 → 2.465 (-15.3%) | 2.380 → 2.405 (+1.1%) | 2.641 → 3.936 (+49.0%) | 4 |
| APNG | 4.473 → 4.640 (+3.7%) | 4.373 → 4.637 (+6.0%) | 4.600 → 6.713 (+45.9%) | 0 |
| BMP | 5.040 → 5.053 (+0.3%) | 4.444 → 4.462 (+0.4%) | 8.581 → 6.692 (-22.0%) | 4 |
| **Geometric mean** | 14.043 → 14.003 (-0.3%) | 13.261 → 13.507 (+1.9%) | 15.895 → 17.565 (+10.5%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058538)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 16.629 → 16.647 (+0.1%) | 16.618 → 19.421 (+16.9%) | 21.362 → 25.830 (+20.9%) | 2 |
| PNG | 34.651 → 36.317 (+4.8%) | 37.373 → 37.205 (-0.4%) | 48.564 → 52.370 (+7.8%) | 4 |
| WebP | 83.948 → 83.506 (-0.5%) | 76.330 → 81.052 (+6.2%) | 106.269 → 130.031 (+22.4%) | 2 |
| HEIC | 69.540 → 80.126 (+15.2%) | 66.360 → 58.830 (-11.3%) | 80.883 → 109.123 (+34.9%) | 3 |
| AVIF | 107.598 → 103.311 (-4.0%) | 98.147 → 94.792 (-3.4%) | 127.867 → 160.828 (+25.8%) | 3 |
| JPEG XL | 22.789 → 22.173 (-2.7%) | 20.970 → 21.694 (+3.5%) | 28.678 → 32.588 (+13.6%) | 2 |
| GIF | 0.372 → 0.432 (+16.1%) | 0.248 → 0.316 (+27.3%) | 0.625 → 0.584 (-6.6%) | 2 |
| Animated WebP | 2.237 → 1.912 (-14.5%) | 1.532 → 1.822 (+19.0%) | 2.942 → 3.130 (+6.4%) | 2 |
| APNG | 4.579 → 5.098 (+11.3%) | 4.738 → 4.804 (+1.4%) | 8.574 → 8.240 (-3.9%) | 3 |
| BMP | 5.261 → 4.397 (-16.4%) | 4.549 → 4.459 (-2.0%) | 8.429 → 8.136 (-3.5%) | 5 |
| **Geometric mean** | 13.239 → 13.288 (+0.4%) | 11.816 → 12.421 (+5.1%) | 18.358 → 20.375 (+11.0%) | |

## Paired frame handoff on macOS 15

The [macOS 15.8.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058526) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 39.446 → 39.919 (+1.2%) | 49.621 → 53.703 (+8.2%) | 3 |
| PNG 12 MP | 40.543 → 38.153 (-5.9%) | 50.633 → 58.635 (+15.8%) | 5 |
| WebP 12 MP | 84.165 → 80.245 (-4.7%) | 118.583 → 98.639 (-16.8%) | 5 |
| GIF | 2.551 → 2.691 (+5.5%) | 4.124 → 4.550 (+10.3%) | 4 |
| Animated WebP | 16.667 → 14.835 (-11.0%) | 22.940 → 25.624 (+11.7%) | 6 |
| APNG | 31.573 → 29.649 (-6.1%) | 40.723 → 37.946 (-6.8%) | 6 |
| GIF decoder | 1.182 → 1.308 (+10.7%) | 1.985 → 2.152 (+8.4%) | 4 |
| WebP animation decoder | 9.368 → 9.185 (-2.0%) | 12.460 → 17.405 (+39.7%) | 4 |
| APNG decoder | 23.718 → 23.563 (-0.7%) | 31.654 → 30.208 (-4.6%) | 3 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 2.530 → 2.665 (+5.4%) | 0.001 → 0.001 (+6.9%) | 0.022 → 0.022 (-0.2%) |
| Animated WebP | 6.114 → 3.803 (-37.8%) | 0.007 → 0.004 (-32.0%) | 10.029 → 10.467 (+4.4%) |
| APNG | 21.086 → 19.521 (-7.4%) | 0.007 → 0.008 (+7.8%) | 11.181 → 10.014 (-10.4%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Paired frame handoff on macOS 26

The [macOS 26.7.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058538) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 24.974 → 29.519 (+18.2%) | 43.548 → 45.819 (+5.2%) | 3 |
| PNG 12 MP | 34.183 → 34.429 (+0.7%) | 40.875 → 50.735 (+24.1%) | 4 |
| WebP 12 MP | 69.154 → 69.406 (+0.4%) | 77.429 → 94.284 (+21.8%) | 4 |
| GIF | 1.371 → 1.358 (-1.0%) | 2.125 → 2.599 (+22.3%) | 5 |
| Animated WebP | 6.995 → 6.949 (-0.7%) | 10.331 → 13.043 (+26.3%) | 5 |
| APNG | 21.282 → 21.083 (-0.9%) | 31.943 → 36.418 (+14.0%) | 4 |
| GIF decoder | 0.777 → 0.810 (+4.3%) | 1.014 → 1.599 (+57.7%) | 2 |
| WebP animation decoder | 3.822 → 4.541 (+18.8%) | 6.616 → 8.890 (+34.4%) | 4 |
| APNG decoder | 18.141 → 17.785 (-2.0%) | 32.088 → 33.208 (+3.5%) | 5 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 1.338 → 1.307 (-2.3%) | 0.001 → 0.001 (+8.2%) | 0.029 → 0.032 (+11.4%) |
| Animated WebP | 2.975 → 2.735 (-8.1%) | 0.002 → 0.002 (-7.8%) | 3.960 → 4.184 (+5.7%) |
| APNG | 16.887 → 16.929 (+0.2%) | 0.002 → 0.002 (-22.6%) | 4.303 → 4.222 (-1.9%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage73-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058526) | GIF | 2.577 → 2.631 (+2.1%) | 3.582 → 4.093 (+14.3%) | 0.030 → 0.029 (-5.0%) | 2 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058526) | WebP | 11.465 → 9.198 (-19.8%) | 13.585 → 11.236 (-17.3%) | 5.933 → 5.352 (-9.8%) | 8 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058526) | APNG | 24.572 → 24.893 (+1.3%) | 30.976 → 28.031 (-9.5%) | 5.451 → 5.599 (+2.7%) | 5 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058538) | GIF | 1.506 → 1.761 (+17.0%) | 2.298 → 3.521 (+53.2%) | 0.035 → 0.048 (+34.7%) | 4 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058538) | WebP | 7.396 → 7.035 (-4.9%) | 9.811 → 9.310 (-5.1%) | 3.757 → 4.016 (+6.9%) | 5 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058538) | APNG | 23.708 → 22.974 (-3.1%) | 31.283 → 30.660 (-2.0%) | 3.695 → 3.551 (-3.9%) | 2 |

### Preparation and frame advance without display surfaces

The [viewer probe](../tools/stage55_motion.cpp) reports the median combined time for preparation and advancement across 36 samples of each 12-frame input. The frame digests agree across builds. The timer stops before each image() call. With direct row presentation enabled from frame zero, some BGRA expansion can now happen in that untimed call. These values describe player preparation and state changes only. Use the retained-frame and queue tables above for the cost of producing displayable frames. Times are in milliseconds and lower is better.

| Host | GIF | WebP | APNG |
| --- | ---: | ---: | ---: |
| macOS 15 | 3.227 → 3.392 (+5.1%) | 9.360 → 5.109 (-45.4%) | 27.183 → 19.332 (-28.9%) |
| macOS 26 | 2.574 → 2.589 (+0.6%) | 8.286 → 5.294 (-36.1%) | 29.772 → 22.937 (-23.0%) |

## What changed

* **DICOM and JPEG-LS.** Complete objects without top-level pixels receive a dedicated message and an anonymous NO_PIXEL_DATA result. The diagnostic skips their thumbnail and counts them separately. Short reads, broken frames and unsupported coding remain failures. The reader handles RGB SOF3 samples and a missing final sequence delimiter following a complete predictive frame. The JPEG-LS decoder also accepts nonstandard full-range HP transforms at intermediate precision.
* **FITS and XISF.** Compressed FITS images can span axes 4 to 9 with independent unit tiles along the page dimensions. XISF can recover an empty sample type only for a single uncompressed grayscale UInt16 block with matching BITPIX, NAXIS, dimensions and length.
* **Microscopy and textures.** The transfer table for narrow right-aligned integer samples repeats the exact mapping of the significant bits. A KTX2 scene can reuse one fully expanded level of up to 8 MiB across faces and slices. The cache is local to that scene and respects the existing bounds on compressed data. The existing Basis, KTX and ASTC modes were replayed at every indexed surface and mip.
* **NITF.** C1 supports T.4 scanline fill and mixed one- and two-dimensional modes. The JPEG reader handles tiled C3 and masked M3 blocks and can rebuild omitted default Huffman tables for abbreviated baseline NITF JPEG. Missing masked blocks remain transparent.
* **Animation and thumbnails.** Compact APNG and WebP posters integrate repeated rows once per output band with full precision until the last division. Apple silicon can keep repeated rows of independent lossless WebP frames in the playback path. On Apple silicon the surface renderer accepts independent APNG and WebP frame runs from frame zero. Raw playback callers still receive complete pixels on demand. The compact poster path copies an output row only when the entire next footprint falls inside the same source run. GIF playback skips intact regions of indexed frames. GIF thumbnails keep the parallel ARM64 reducer. The PNG inflater recognises consecutive matches covering an entire scanline. The changes retain all channel, timing, disposal and checksum checks.

The [native tests](../tests/stage73_tests.cpp) include a truncated object, an anonymous report, colour lossless JPEG, a 4D Rice cube, legacy XISF, T.4 fill and exact reference comparisons for alpha-weighted posters. The viewer is intended for visual inspection and has no medical certification.

### Scientific, geospatial and texture replay

The scientific and texture replay covered 1,444 files. 1,225 opened with thumbnails at all five sizes, up from 1,212. All 30,515 previously rendered planes retained their pixels. The new version rendered 30,530 planes, including all 15,303 ND2 planes. 26 DICOM objects had no image pixels. The remaining 193 inputs include non-image controls, damaged data and unsupported encodings.

| Family | Inputs | Opened 1.6.7 | Opened 1.6.8 | DICOM without pixels | Complete planes 1.6.7 | Complete planes 1.6.8 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| ASTC | 100 | 83 | 83 | 0 | 148 | 148 |
| BASIS | 87 | 52 | 52 | 0 | 171 | 171 |
| CZI | 4 | 4 | 4 | 0 | 5 | 5 |
| DCM | 147 | 114 | 116 | 26 | 146 | 148 |
| DDS | 115 | 112 | 112 | 0 | 1,049 | 1,049 |
| FITS | 154 | 111 | 111 | 0 | 957 | 957 |
| ICS | 4 | 4 | 4 | 0 | 20 | 20 |
| JLS | 29 | 23 | 24 | 0 | 23 | 24 |
| KTX | 104 | 104 | 104 | 0 | 653 | 653 |
| KTX2 | 104 | 93 | 93 | 0 | 805 | 805 |
| LIF | 3 | 3 | 3 | 0 | 361 | 361 |
| MAP | 19 | 2 | 2 | 0 | 45 | 45 |
| ND2 | 106 | 106 | 106 | 0 | 15,303 | 15,303 |
| NII | 10 | 10 | 10 | 0 | 255 | 255 |
| NII.GZ | 100 | 100 | 100 | 0 | 7,767 | 7,767 |
| NITF | 135 | 80 | 89 | 0 | 114 | 125 |
| NRRD | 15 | 15 | 15 | 0 | 2,422 | 2,422 |
| OME.TIF | 1 | 1 | 1 | 0 | 15 | 15 |
| OME.TIFF | 3 | 3 | 3 | 0 | 56 | 56 |
| PGF | 1 | 1 | 1 | 0 | 1 | 1 |
| SVS | 3 | 2 | 2 | 0 | 2 | 2 |
| WSQ | 2 | 2 | 2 | 0 | 2 | 2 |
| XISF | 198 | 187 | 188 | 0 | 195 | 196 |
| **Total** | **1,444** | **1,212** | **1,225** | **26** | **30,515** | **30,530** |

The [per-file ledger](stage73-planes.csv) keys each input by SHA-256. The [plane probe](../tools/stage73_planes.cpp) requested each available page, band, surface, volume slice or mip at full size and again at 96, 128, 256, 512 and 1024 pixels. This amounts to 152,650 reduced plane checks in 1.6.8. A complete plane must pass all six requests. The indexed column can include a nominal page whose raster did not decode. Each fingerprint combines the page index, dimensions and all BGRA bytes in display order. Hash agreement checks regression against 1.6.7. Colour calibration and clinical interpretation require independent validation.

For the 1,338 ordinary inputs, the [stream probe](../tools/stage42_replay.cpp) also ran the first image and five independent shell thumbnail requests in each version. The large raw XISF case that exceeded the ordinary stream limit passed with the provider's existing admitted large-stream setting in both versions. Paired ICS/IDS fixtures were joined locally. A single file with a missing companion is not equivalent. The [ND2 file probe](../tools/stage54_planes.cpp) verified the first, middle and last images and five independent shell thumbnails against the stored references for all 106 stacks. For the six legacy multi-frame ND2 files, the plane probe ran in memory to enumerate the full JPEG 2000 directory. The file-backed thumbnail parser stops at its first image by design.

**New successes.** Two DICOM files, one JPEG-LS, one XISF and nine NITF/NSIF files now open. One further NITF moved from three readable segments to five. A separate comparison of its three previous segments (indices 0, 2 and 3) matched the old aggregate at every size.

**Coverage limits.** The 147 DICOM cases include 116 rendered images, 26 objects without pixel data and five unresolved inputs. These include truncated or unusual sequences and unsupported compressed payloads. The astronomical set includes tables without image planes, an all-blank plane, a compressed HCOMPRESS image, damaged data and nine XML signature files. MapInfo vector tables, empty NITF containers, unsupported JPEG 2000 profiles, headerless ASTC blocks, XUASTC, XUBC7 and intermediate Basis profiles account for further exclusions. The figures do not imply complete support for all files with these suffixes.

The inputs are indexed by the [scientific](../tests/p66_scientific_corpus.jsonl), [legacy](../tests/p64_legacy_corpus.jsonl), [texture](../tests/p63_texture_corpus.jsonl), [XISF](stage43-xisf.jsonl), [microscopy](stage54-nd2.jsonl), [geospatial](stage64-images.jsonl) and [paired file](stage64-paired-images.jsonl) manifests. The full plane replay ran on Linux x64 with the same native core. Platform jobs separately verify the supported applications, CPU paths and thumbnail integration.

### DICOM and KTX2 elapsed time on the common core

The [native plane probe](../tools/stage73_planes.cpp) decoded every plane and each of the five reduced sizes in a fresh process with a memory-backed input. The measurement includes process startup, rendering, fingerprinting, writing the results and exit. It excludes downloads. Both builds used GCC 14.2 on Linux x64. Each workload ran once per build to warm up, followed by ten blocks of ABBA with 1.6.7 as A. Each result had to match the complete stored plane fingerprints for both versions. The pilot and shipping builds use the same DICOM and KTX2 code. The [individual measurements](stage73-benchplanes.json) contain both elapsed time and process CPU time. These samples exercise narrow sensor transfer tables and reuse of a previously decoded texture level. They are not estimates of Finder or Explorer latency.

| File | SHA-256 prefix | Planes | Pilot change | Final median 1.6.7 → 1.6.8, ms | Final change |
| --- | --- | ---: | ---: | ---: | ---: |
| KTX2 | 6fd640aa5b00 | 42 | -42.13% | 2638.569 → 1321.812 | -49.90% |
| DICOM | 42d6c33d6666 | 1 | -14.96% | 30.333 → 23.536 | -22.41% |
| DICOM | 112539bc17c0 | 1 | -38.47% | 18.348 → 15.215 | -17.08% |
| DICOM | 356102082486 | 1 | -17.04% | 113.578 → 134.791 | +18.68% |

The largest DICOM result changed sign between runs. To check the influence of scheduling, a longer repeat of all three DICOM cases used the shipping build and 60 blocks of ABBA, with 120 observations per version and case. All three series are included in the data.

| SHA-256 prefix | Extended median 1.6.7 → 1.6.8, ms | Change |
| --- | ---: | ---: |
| 42d6c33d6666 | 27.275 → 22.533 | -17.39% |
| 112539bc17c0 | 19.830 → 15.276 | -22.96% |
| 356102082486 | 115.622 → 116.294 | +0.58% |

## Reference checks

The [vector run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058513) compared 1,443 retained inputs and 111 SVGA files. Fingerprints and expected playback outcomes were checked against the archived records.
The [Linux animation run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058572) compared 681 GIF, 651 animated WebP and 532 APNG files. All 1,864 animations and 112,439 frames matched the automatic and serial checks, including frame timing, loop transitions and thumbnails. A [second full replay on macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058584) exercised the Apple silicon viewer paths. All 1,864 verified files passed the same comparisons, including every frame and the retained thumbnail fingerprints.

The [compatibility set](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058594) contains 2,736 files. The hosted jobs verified 2,422 records directly. Native rechecks of matching source bytes added 225 outcomes, bringing the total to 2,647. The [recheck ledger](stage73-public-rechecks.csv) identifies each additional result and the 89 unavailable files. The unavailable originals are the same 89 RAW files as in 1.6.7. The source returned HTTP 503 or timed out. No identical copies were available. They are excluded from successful tests. An expected result can be a full decode, preview, partial recovery or rejection.

## Native regression and package checks

| Job | Hosted targets | CTest executions | Failures | Skips |
| --- | --- | ---: | ---: | ---: |
| [Windows](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058591) | x64 and ARM64 | 225 + 225 | 0 | 0 |
| [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058526) | Apple silicon | 221 | 0 | 0 |
| [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058538) | Apple silicon | 221 | 0 | 0 |
| [Linux](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058591) | x64 and ARM64 | 219 + 219 | 0 | 0 |
| **All six jobs** | | **1,330** | **0** | **0** |

The [Windows source kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058573) and the Apple silicon kit compiled separately from the development tree. The [installer build](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/04b1683aae2fbbc2bfc0bba4dc622b38b94401b2182c93829c9bb52a696ae3d4) and [public replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52929058594) use the same candidate. The release checks also cover 21 HEIF sequences, AV1 references, tiles and transparency, default and scalar CPV-2 dispatch, the CPV-3 suite, Windows installation checks and macOS app and Quick Look packaging.

The application, extension and remaining files inside both macOS packages matched their respective qualified bundles. Both declare macOS 15.0 as the minimum system. The package built on macOS 15 is the one distributed for both systems.

The platform timings come from hosted runners. Screen presentation, physical camera hardware and real Finder scheduling require separate checks. Windows installers are unsigned. The macOS application and extension use ad hoc signatures. The macOS package is not notarised.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.6.8) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52934920850)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.6.7 and skipped the update from 1.6.8.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.6.8-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.8/ClassicPhotoViewer-1.6.8-Windows-ARM64-source.zip) | 1931338 | `2270ff68d8661bd8c34a35e9e025f4180bee9547e6875b6294b60ff820ddd601` |
| [ClassicPhotoViewer-1.6.8-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.8/ClassicPhotoViewer-1.6.8-Windows-x64-AMD64-source.zip) | 1932971 | `f7cc11aa67f9cff0abb1348e31bbd6781af22e9cd7fefdf15385a5272f61e2c1` |
| [ClassicPhotoViewer-1.6.8-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.8/ClassicPhotoViewer-1.6.8-macOS-Apple-silicon-arm64-source.zip) | 1785711 | `478b6edaae094d1891c634a1651ee355c0c52065289af39a24c9050d91d0687c` |
| [ClassicPhotoViewer-1.6.8-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.8/ClassicPhotoViewer-1.6.8-macOS-Apple-silicon-arm64.pkg) | 6358443 | `c59385ce682e335b072a79919c169f0fd7f28b5d766a00e8195be949d0017397` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.8/ClassicPhotoViewerSetup-arm64.exe) | 13620736 | `fe19ed32a5ebc1fd18c3fb19de4711dec09598ef1528ce5154d441a1d8970a4a` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.8/ClassicPhotoViewerSetup.exe) | 14348288 | `bc267e627fce484434ba38d9c18630d8fa5e4271208f6a38996e196347681aa1` |
