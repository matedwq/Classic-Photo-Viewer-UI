# Classic Photo Viewer UI 1.6.6 · Stage 71

[Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.6.6) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage71-1.6.6) · [Roadmap](ROADMAP_AFTER_1.6.0.md) · [Previous measurements](STAGE_70.md)

The shared native C++23 code runs on Windows x64 (AMD64), Windows ARM64 and Apple silicon. The list of 259 registered extensions stays the same. Stage 71 adds native rendering paths for layered artwork and optimises thumbnails and animation on Apple silicon. With saved resources disabled, the viewer rendered 250 layer stacks, up from 214. The [artwork ledger](stage71-artwork.csv) distinguishes rendered stacks, saved composites and previews.

## Time and throughput

For each row, the same hosted machine ran CPV-2 Standard twice per version in the order 1.6.5, 1.6.6, 1.6.6, 1.6.5. The table shows percentage changes in the arithmetic means of the group scores. Higher throughput is better. CPV-2 inputs, measurement, scoring and the optional CPV-3 suite are unchanged. [Per-case measurements](stage71-performance.csv) include throughput in GPix/s and latency in milliseconds. [Individual runs](stage71-scores.csv) include peak process memory.

| Host | Photos | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | +2.23% | +1.54% | +3.53% | +2.29% |
| Windows ARM64 | -0.67% | +2.59% | +0.97% | -0.18% |
| macOS 15 arm64 | -5.03% | +2.43% | +5.58% | -3.26% |
| macOS 26 arm64 | +1.54% | +11.17% | +40.59% | +6.03% |

| Job | Reported processor | 1.6.5 mean peak, MiB | 1.6.6 mean peak, MiB |
| --- | --- | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 7763 64-Core Processor | 538.2 | 538.5 |
| Windows ARM64 | Cobalt 200 | 544.6 | 546.0 |
| macOS 15 arm64 | Apple M1 (Virtual) | 815.2 | 811.5 |
| macOS 26 arm64 | Apple M1 (Virtual) | 901.6 | 901.9 |

**macOS 26.** The primary CPV-2 run recorded higher scores for thumbnails (+11.17%) and animation (+40.59%). The two thumbnail scores for 1.6.5 on this machine alone ranged from 36,758 to 53,409. A second machine measured −4.12% and +0.88%, respectively. The large primary gains did not repeat consistently.

In the ten-format thumbnail probe the first Mac's warm median improved for six formats. PNG dropped from 33.954 to 32.413 ms, JPEG from 15.960 to 15.492 ms and GIF from 0.218 to 0.206 ms. These three also improved on the second machine. The geometric mean of all ten warm medians took 0.9% longer on the first Mac and 4.2% longer on the second. The corresponding first decodes took 3.2% and 6.2% longer. The first machine's aggregate warm p95 fell 8.3%, while the second machine's rose 7.0%. In the separate 32-pair experiment, the ten-format mean increased 0.41%. The JPEG and JPEG XL thumbnail medians increased on that host.

The 32-pair animation comparison measured 3.686 → 3.615 ms (−1.93%), with lower medians for GIF, animated WebP and APNG. The three-frame lookahead probe on the primary Mac reduced total GIF and WebP processing time by 4.2% and 2.5% respectively. APNG took 2.5% longer. The separate preparation test without display surfaces recorded slower medians for all three. These experiments measure different parts of playback. They cannot predict actual frame deadlines in a foreground application.

**Public animations on macOS 26.** In the first experiment with 36 files, thumbnail time rose 0.19% and animation time rose 1.27%. A second machine repeated those 36 cases and included 72 more. Across 108 distinct files the geometric mean of median times fell from 0.7706 to 0.7690 ms for thumbnails (−0.21%) and from 19.1782 to 19.0679 ms for animation (−0.58%). GIF improved in both tasks. APNG thumbnails took 2.71% longer and animated WebP decoding took 0.16% longer. These small differences and the variation between machines leave the magnitude of any general speedup uncertain.

**Other systems.** CPV-2 overall rose 2.29% on Windows x64. In the separate 32-pair animation comparison the x64 geometric mean of median times increased 0.52%. GIF was faster and APNG took longer. On Windows ARM64, thumbnails and animation improved in CPV-2 while photos lost 0.67%. The overall change was −0.18%. On macOS 15 the thumbnail and animation scores rose, while photo throughput fell 5.03%. The direct thumbnail probe recorded a 0.4% increase in warm median time and a 7.2% drop in p95 on that machine.

All five focused pixel fingerprints matched across the four qualification hosts and all compared versions. The [raw records](stage71-repeat.json) include the short focus runs, where timing changes sometimes differed in direction from CPV-2.

## Additional paired measurements

The [repeat experiment](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327982) used another macOS 26 host and another Windows x64 host. It ran the new version first, then the previous version twice and the new version again. The next four processes reversed this order. The original qualification results above remain in the report.

### CPV-2 Standard on macOS 26.7.3 · Apple M1 (Virtual)

Mean group scores over four processes per version. Higher is better.

| Group | 1.6.5 | 1.6.6 | Change |
| --- | ---: | ---: | ---: |
| Photo | 37751.2 | 36274.3 | -3.91% |
| Thumbnail | 43850.7 | 42044.2 | -4.12% |
| Animation | 193645.9 | 195344.8 | +0.88% |
| Overall | 45096.5 | 43537.1 | -3.46% |

The ten-format thumbnail test on this second Mac kept the original ABBA BAAB order twice and the same pixel checks as the first Mac. The geometric means were 14.575 → 15.475 ms (+6.18%) on first decode, 13.183 → 13.733 ms (+4.17%) on warm decodes and 19.829 → 21.223 ms (+7.03%) for warm p95.

### Focused Windows x64 (AMD64) measurements

The [native probe](../tests/stage33_focus.cpp) uses the same generated inputs and decoder as CPV-2. Two blocks of eight processes give eight process medians per version. Each process checks the warm-up fingerprint and nine timed decodes per case. The table shows the median of those process medians in milliseconds. Lower is better.

| Case | 1.6.5 | 1.6.6 | Time change | Faster pairs out of 8 |
| --- | ---: | ---: | ---: | ---: |
| PNG thumbnail | 41.1103 | 40.9540 | -0.38% | 7 |
| HEIC thumbnail | 93.3218 | 94.1410 | +0.88% | 2 |
| GIF | 1.8078 | 1.8498 | +2.32% | 1 |
| Animated WebP | 7.7561 | 7.7321 | -0.31% | 7 |
| APNG | 21.2694 | 21.2395 | -0.14% | 5 |

[Individual timings, scores and fingerprints](stage71-repeat.json) are available for these additional comparisons. Host scheduling and changing CPU load can still affect short measurements.

## Alternating versions per input

The [short-interval comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327864) reduces the influence of host load on the comparison. The [native worker](../tools/stage70_interleave.cpp) links separately to each version. The [driver](../tools/stage70_interleave.py) verifies the generated input length and fingerprint before timing. Each process stays alive and decodes twice for warm-up. The driver then collects eight blocks of AB BA BA AB, with A for 1.6.5 and B for 1.6.6. Only one decode runs at a time. It checks every output fingerprint, including warm-up and the complete 12-frame sequence for animations. This experiment measures warmed decoder latency, excluding process launch, generation, interprocess communication, fingerprinting, screen refresh and file I/O.

The first two columns of timings show the median of 32 observations per version. The next column shows the median of the 32 individual relative changes in time. These statistics need not give the same percentage. Lower is better. The final column counts pairs where 1.6.6 finished sooner. [Individual pairs](stage71-alternating.json) are in milliseconds, always ordered by version.

### Windows x64 (AMD64)

| Decoder | 1.6.5 median, ms | 1.6.6 median, ms | Paired change | p95, ms | Faster pairs out of 32 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF animation | 3.3772 | 3.3274 | -1.04% | 4.277 → 4.075 | 20 |
| Animated WebP animation | 14.4091 | 14.5528 | +0.35% | 18.136 → 17.541 | 15 |
| APNG animation | 27.0303 | 27.5892 | +1.68% | 35.542 → 34.255 | 10 |

The geometric mean of the per-format median times changed as follows for animations 10.957 → 11.014 ms (+0.52%).

### macOS 26 arm64

| Decoder | 1.6.5 median, ms | 1.6.6 median, ms | Paired change | p95, ms | Faster pairs out of 32 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF animation | 0.8146 | 0.8006 | -1.50% | 1.213 → 1.040 | 18 |
| Animated WebP animation | 3.7138 | 3.6256 | -1.42% | 4.066 → 4.061 | 20 |
| APNG animation | 16.5536 | 16.2725 | -1.54% | 20.966 → 18.567 | 17 |
| JPEG 12 MP | 25.7178 | 26.3834 | -2.42% | 51.723 → 39.845 | 18 |
| PNG 12 MP | 31.9350 | 30.9730 | -2.62% | 39.105 → 33.315 | 23 |
| WebP 12 MP | 66.1774 | 66.6618 | -0.31% | 82.442 → 141.781 | 18 |
| JPEG 256 px | 17.1585 | 19.0145 | +6.69% | 22.438 → 40.531 | 7 |
| PNG 256 px | 36.2848 | 35.0713 | -2.71% | 41.548 → 42.336 | 19 |
| WebP 256 px | 75.1615 | 75.5188 | +1.92% | 79.979 → 100.689 | 11 |
| HEIC 256 px | 69.1019 | 66.7972 | -1.90% | 86.069 → 93.758 | 19 |
| AVIF 256 px | 96.7388 | 101.5378 | +2.07% | 121.010 → 126.585 | 14 |
| JPEG XL 256 px | 21.2971 | 22.2577 | +7.74% | 35.808 → 32.456 | 11 |
| GIF 256 px | 0.3878 | 0.3663 | -12.34% | 0.818 → 0.719 | 21 |
| Animated WebP 256 px | 1.3913 | 1.3792 | +0.41% | 1.546 → 1.465 | 15 |
| APNG 256 px | 4.2205 | 4.2141 | -0.14% | 5.130 → 5.063 | 17 |
| BMP 256 px | 3.3769 | 3.2980 | +0.38% | 4.271 → 4.403 | 15 |

The geometric mean of the per-format median times changed as follows for animations 3.686 → 3.615 ms (-1.93%), photos 37.879 → 37.908 ms (+0.08%) and thumbnails 11.775 → 11.823 ms (+0.41%).

## Timings for public animations on macOS 26

The [additional run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52911103464) used the [same native decode timers](../tools/stage71_real.cpp) on public files. The [selection script](../tools/stage71_real.py) sorted the eligible inputs by SHA-256 and took twelve evenly spaced samples per format before collecting any timings. Inputs are square, 256 or 512 px, with 2–120 frames. GIF and WebP are from Google and APNG from Microsoft. Download, disk I/O and output checks are outside the timer. The native workers compared all decoded pixel fingerprints across versions, including warm-up. Each of the 36 files has eight pairs for a 256 px thumbnail and eight for decoding and advancing the animation. The table gives geometric means of per-file median times. A negative time change means faster decoding.

| Task | Format | 1.6.5 ms | 1.6.6 ms | Change | Files faster |
| --- | --- | ---: | ---: | ---: | ---: |
| Thumbnail | GIF | 0.4030 | 0.4030 | +0.00% | 6/12 |
| Thumbnail | WEBP | 2.1079 | 2.0891 | -0.89% | 8/12 |
| Thumbnail | APNG | 0.5444 | 0.5525 | +1.48% | 5/12 |
| Thumbnail | ALL | 0.7733 | 0.7748 | +0.19% | 19/36 |
| Animation | GIF | 7.1925 | 7.1544 | -0.53% | 6/12 |
| Animation | WEBP | 30.0617 | 30.9127 | +2.83% | 5/12 |
| Animation | APNG | 36.0376 | 36.5901 | +1.53% | 3/12 |
| Animation | ALL | 19.8252 | 20.0767 | +1.27% | 14/36 |

[Per-file timings and fingerprints](stage71-public-timings.json) include the slower cases. These small public animations and the synthetic CPV-2 workloads have different resolutions and compression patterns.

### Repeat on a second macOS 26 host

The [extended run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52911945460) kept the same source revisions for the viewer. Taking 36 evenly spaced files per format repeats all 36 originals and adds 72 new files. All fingerprints agreed between versions and across hosts where samples overlap. The [full timing data](stage71-extended-timings.json) include all 108 files. Each table entry uses the geometric mean of per-file medians, with equal weight per file. These timings exclude drawing to the screen.

| Task | Sample | 1.6.5 ms | 1.6.6 ms | Change | Files faster |
| --- | --- | ---: | ---: | ---: | ---: |
| Thumbnail | Original 36 | 0.7568 | 0.7652 | +1.11% | 21/36 |
| Thumbnail | New 72 | 0.7776 | 0.7709 | -0.86% | 45/72 |
| Thumbnail | GIF | 0.3890 | 0.3792 | -2.51% | 32/36 |
| Thumbnail | WEBP | 2.1287 | 2.1128 | -0.75% | 27/36 |
| Thumbnail | APNG | 0.5526 | 0.5676 | +2.71% | 7/36 |
| Thumbnail | All 108 | 0.7706 | 0.7690 | -0.21% | 66/108 |
| Animation | Original 36 | 18.7201 | 18.5081 | -1.13% | 21/36 |
| Animation | New 72 | 19.4114 | 19.3541 | -0.30% | 44/72 |
| Animation | GIF | 6.3094 | 6.2429 | -1.05% | 22/36 |
| Animation | WEBP | 29.9839 | 30.0306 | +0.16% | 22/36 |
| Animation | APNG | 37.2861 | 36.9791 | -0.82% | 21/36 |
| Animation | All 108 | 19.1782 | 19.0679 | -0.58% | 65/108 |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.6.5 and B is 1.6.6. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage71-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327895)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 14.193 → 14.481 (+2.0%) | 13.929 → 14.040 (+0.8%) | 15.278 → 15.602 (+2.1%) | 3 |
| PNG | 31.310 → 31.483 (+0.6%) | 31.156 → 30.774 (-1.2%) | 33.561 → 33.618 (+0.2%) | 5 |
| WebP | 73.952 → 74.604 (+0.9%) | 70.470 → 70.689 (+0.3%) | 87.759 → 79.596 (-9.3%) | 4 |
| HEIC | 63.985 → 65.000 (+1.6%) | 63.485 → 63.088 (-0.6%) | 80.614 → 71.380 (-11.5%) | 7 |
| AVIF | 79.424 → 78.697 (-0.9%) | 78.673 → 79.003 (+0.4%) | 94.172 → 88.999 (-5.5%) | 4 |
| JPEG XL | 19.405 → 19.903 (+2.6%) | 18.528 → 18.859 (+1.8%) | 24.792 → 24.678 (-0.5%) | 3 |
| GIF | 0.702 → 0.714 (+1.7%) | 0.414 → 0.436 (+5.5%) | 0.677 → 0.701 (+3.4%) | 3 |
| Animated WebP | 2.041 → 2.134 (+4.6%) | 1.709 → 1.702 (-0.4%) | 2.540 → 2.294 (-9.7%) | 4 |
| APNG | 4.153 → 4.152 (-0.0%) | 4.036 → 3.982 (-1.3%) | 5.772 → 4.594 (-20.4%) | 7 |
| BMP | 3.270 → 3.188 (-2.5%) | 2.863 → 2.835 (-1.0%) | 4.657 → 3.822 (-17.9%) | 5 |
| **Geometric mean** | 12.022 → 12.145 (+1.0%) | 10.874 → 10.918 (+0.4%) | 14.430 → 13.386 (-7.2%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327908)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 15.929 → 15.405 (-3.3%) | 15.960 → 15.492 (-2.9%) | 26.530 → 18.054 (-31.9%) | 5 |
| PNG | 35.956 → 31.569 (-12.2%) | 33.954 → 32.413 (-4.5%) | 68.418 → 36.259 (-47.0%) | 7 |
| WebP | 77.007 → 74.422 (-3.4%) | 71.849 → 71.208 (-0.9%) | 150.812 → 88.782 (-41.1%) | 4 |
| HEIC | 62.769 → 61.348 (-2.3%) | 55.093 → 53.820 (-2.3%) | 123.655 → 70.086 (-43.3%) | 5 |
| AVIF | 91.007 → 88.391 (-2.9%) | 83.001 → 82.488 (-0.6%) | 106.349 → 102.978 (-3.2%) | 5 |
| JPEG XL | 16.950 → 17.103 (+0.9%) | 16.380 → 16.703 (+2.0%) | 19.201 → 28.144 (+46.6%) | 5 |
| GIF | 0.304 → 0.370 (+21.7%) | 0.218 → 0.206 (-5.9%) | 0.372 → 0.327 (-11.9%) | 6 |
| Animated WebP | 1.522 → 1.633 (+7.3%) | 1.399 → 1.425 (+1.9%) | 1.742 → 3.309 (+90.0%) | 4 |
| APNG | 4.425 → 4.667 (+5.5%) | 4.342 → 4.383 (+0.9%) | 5.051 → 7.834 (+55.1%) | 5 |
| BMP | 3.160 → 3.991 (+26.3%) | 3.064 → 3.804 (+24.1%) | 8.348 → 7.886 (-5.5%) | 3 |
| **Geometric mean** | 11.068 → 11.420 (+3.2%) | 10.171 → 10.262 (+0.9%) | 16.887 → 15.479 (-8.3%) | |

## Paired frame handoff on macOS 15

The [macOS 15.8.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327895) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 22.865 → 23.955 (+4.8%) | 37.904 → 32.185 (-15.1%) | 2 |
| PNG 12 MP | 33.418 → 32.923 (-1.5%) | 36.770 → 38.414 (+4.5%) | 5 |
| WebP 12 MP | 70.452 → 72.000 (+2.2%) | 82.676 → 89.686 (+8.5%) | 3 |
| GIF | 2.170 → 2.120 (-2.3%) | 2.918 → 3.468 (+18.8%) | 2 |
| Animated WebP | 13.207 → 12.360 (-6.4%) | 22.723 → 20.940 (-7.8%) | 5 |
| APNG | 22.920 → 24.175 (+5.5%) | 34.520 → 40.242 (+16.6%) | 5 |
| GIF decoder | 1.073 → 0.946 (-11.8%) | 1.516 → 1.720 (+13.5%) | 6 |
| WebP animation decoder | 6.862 → 6.807 (-0.8%) | 9.374 → 11.965 (+27.6%) | 3 |
| APNG decoder | 17.796 → 17.175 (-3.5%) | 24.254 → 36.331 (+49.8%) | 4 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 2.144 → 2.102 (-1.9%) | 0.001 → 0.000 (-3.9%) | 0.023 → 0.022 (-6.3%) |
| Animated WebP | 4.361 → 4.420 (+1.4%) | 0.004 → 0.003 (-17.1%) | 8.465 → 7.691 (-9.1%) |
| APNG | 15.330 → 15.289 (-0.3%) | 0.003 → 0.003 (-9.2%) | 7.623 → 7.559 (-0.8%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Paired frame handoff on macOS 26

The [macOS 26.7.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327908) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 26.961 → 24.346 (-9.7%) | 45.135 → 47.614 (+5.5%) | 5 |
| PNG 12 MP | 33.979 → 32.547 (-4.2%) | 42.053 → 38.513 (-8.4%) | 7 |
| WebP 12 MP | 66.000 → 68.809 (+4.3%) | 79.346 → 91.719 (+15.6%) | 1 |
| GIF | 1.330 → 1.551 (+16.6%) | 1.835 → 2.477 (+35.0%) | 2 |
| Animated WebP | 6.815 → 6.573 (-3.5%) | 12.577 → 10.528 (-16.3%) | 3 |
| APNG | 20.115 → 20.968 (+4.2%) | 31.410 → 27.103 (-13.7%) | 4 |
| GIF decoder | 0.844 → 0.917 (+8.7%) | 1.372 → 1.565 (+14.0%) | 3 |
| WebP animation decoder | 3.699 → 4.369 (+18.1%) | 5.741 → 5.642 (-1.7%) | 3 |
| APNG decoder | 17.869 → 17.266 (-3.4%) | 26.252 → 24.375 (-7.1%) | 4 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 1.302 → 1.521 (+16.8%) | 0.001 → 0.001 (+7.7%) | 0.029 → 0.027 (-8.9%) |
| Animated WebP | 2.843 → 2.877 (+1.2%) | 0.002 → 0.003 (+35.5%) | 4.098 → 3.707 (-9.5%) |
| APNG | 16.481 → 16.668 (+1.1%) | 0.003 → 0.002 (-11.2%) | 3.903 → 3.966 (+1.6%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage71-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327895) | GIF | 1.892 → 1.943 (+2.7%) | 2.331 → 2.725 (+16.9%) | 0.026 → 0.027 (+1.4%) | 3 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327895) | WebP | 8.054 → 7.755 (-3.7%) | 12.298 → 11.703 (-4.8%) | 3.992 → 3.846 (-3.7%) | 4 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327895) | APNG | 18.137 → 18.165 (+0.2%) | 23.658 → 23.318 (-1.4%) | 3.800 → 3.989 (+5.0%) | 3 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327908) | GIF | 1.405 → 1.346 (-4.2%) | 1.740 → 1.795 (+3.1%) | 0.042 → 0.037 (-10.1%) | 4 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327908) | WebP | 6.315 → 6.157 (-2.5%) | 8.971 → 8.354 (-6.9%) | 3.141 → 3.064 (-2.5%) | 6 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327908) | APNG | 20.219 → 20.727 (+2.5%) | 28.337 → 29.848 (+5.3%) | 3.076 → 3.214 (+4.5%) | 5 |

### Preparation and frame advance without display surfaces

The [viewer probe](../tools/stage55_motion.cpp) reports the median combined time for preparation and advancement across 36 samples of each 12-frame input. The frame digests agree across builds. Times are in milliseconds and lower is better.

| Host | GIF | WebP | APNG |
| --- | ---: | ---: | ---: |
| macOS 15 | 2.159 → 2.495 (+15.6%) | 7.346 → 6.744 (-8.2%) | 17.265 → 18.433 (+6.8%) |
| macOS 26 | 1.936 → 2.784 (+43.8%) | 6.062 → 6.547 (+8.0%) | 20.009 → 29.140 (+45.6%) |

## Layer reconstruction

The same [525 test cases](stage71-artwork.csv) as the [stage 62 comparison](stage62-artwork.csv) contain 521 unique original file hashes. In each case a native C++ [replay](../tools/stage42_replay.cpp) decoded the original and a copy with the same saved resources disabled as in stage 62. All modified bytes were checked against the earlier SHA-256 list. The ledger gives the route and rolling BGRA fingerprints for display and 96, 128, 256, 512 and 1024 px thumbnails. An unavailable rendering means the decoder could not produce an image. Some modified copies contain no remaining image data.

* **With the original files**, 523 of 525 cases opened in both versions and produced all five thumbnails. The new build rendered 32 layer stacks, read 247 full composites and displayed 244 saved previews. Of 523 display fingerprints, 522 stayed identical. All 2,615 thumbnail fingerprints matched. One CLIP document switched from the stored PNG to a 200 × 200 layer rendering. Its mean grid difference from the PNG is 4.62 on a 0–255 scale. Both failed PSDs lack usable pixel data. One has only folder records with empty bounds and a short composite. The other ends just after the compression field.
* **With saved representations disabled**, the number of rendered stacks rose from 214 to 250. All 36 additional cases produced five thumbnails. Another eight used saved full composites that the original transformation leaves intact, six CLIP and two SAI2. The results below count these separately. No previously successful case lost a display or thumbnail.
* **With those composites disabled as well**, the [additional replay](stage71-stack.csv) removed CLIP root surface references and SAI2 integrated canvas entries from in-memory copies. Seven of twelve CLIP and one of two SAI2 documents rendered from layers with five thumbnails. The 3000 × 3000 SAI2 project averaged 0.73 levels of grid error against its full composite. The other SAI2 file includes text.

| Type | Cases | Layer renderings in 1.6.5 | Layer renderings in 1.6.6 | Saved composites in 1.6.6 | Unavailable in 1.6.6 |
| --- | ---: | ---: | ---: | ---: | ---: |
| AFDESIGN | 100 | 2 | 2 | 0 | 98 |
| AFPHOTO | 2 | 1 | 2 | 0 | 0 |
| CDR | 7 | 0 | 0 | 0 | 7 |
| CLIP | 12 | 2 | 3 | 6 | 3 |
| CPT | 11 | 9 | 9 | 0 | 2 |
| KRA | 59 | 50 | 57 | 0 | 2 |
| ORA | 29 | 28 | 28 | 0 | 1 |
| PROCREATE | 15 | 15 | 15 | 0 | 0 |
| PSB | 55 | 43 | 43 | 0 | 12 |
| PSD | 100 | 61 | 62 | 0 | 38 |
| PXD | 3 | 0 | 0 | 0 | 3 |
| PXM | 15 | 2 | 2 | 0 | 13 |
| SAI2 | 2 | 0 | 0 | 2 | 0 |
| SKETCH | 115 | 1 | 27 | 0 | 88 |

### Fidelity and coverage

The [grid comparison](../tools/stage62_colours.cpp) measures mean absolute RGB difference over 32 × 32 area averages on white. It is a diagnostic for colour and layout. It cannot certify pixel equality, fonts or small details. The 39 changed outputs on modified copies include 36 new renders and three PSD corrections. Of these, 36 have mean grid error below 0.5 against the original path. The other three are a CMYK selective colour stack (91.67), an Affinity gradient (44.60) and a Sketch page (14.36). Those three originals keep the earlier saved result. The Photoshop channel mixer case that previously differed by 255 now agrees on the grid. The CMYK selective colour case improved from 141. For the CLIP file with hash prefix `6e6ffb800e90`, the ledger reports zero because both paths in 1.6.6 render the same layers. The separate comparison against its stored PNG gives the 4.62 difference reported above.

* **Photoshop** uses a grayscale proof for PSD and PSB duotones, applies selected RGB and CMYK channel mixers and keeps a black plate for selective CMYK adjustments. Complex ink, blend and profile interactions remain approximate. Adjustment records alone supply no source pixels.
* **Krita** resolves local paint and SVG clones by UUID, renders embedded vector layers in the document viewport and uses the selection plane for solid generators. Unsupported filters, fonts, colour profiles and masks may require a composite.
* **Sketch** can derive bounds for a free page, rasterise uniform corner radii and handle solid inside, centre and outside borders. Larger JSON trees use a separate bounded document limit. Update metadata retains the old limits. Text and symbol-heavy boards may still need the preview.
* **Pixelmator, Procreate and Clip Studio Paint** share clipping logic. A clipped sibling changes the base colour while the base coverage stays fixed. Group opacity is applied once. The intermediate canvas is allocated only for a clipping run. The native check exercises the shared operation. The corpus does not establish support for every file variant. PXD still requires an embedded image. PXM text, CLIP vectors and Procreate masks are examples of limitations.
* **Affinity and CorelDRAW** add local colour stops and selected gradient transforms for Affinity shapes, plus CMYK, grayscale and tint fills on supported CDR objects. The original drawing checks still compare against a saved rendering when present. No additional complex AFDesign or CDR example in this set rendered independently. Curves, effects, strokes and text remain limited.
* **PaintTool SAI 2** has a fallback for unprotected paint layers stored as sparse constant or differential 32 × 32 tiles. Tile predictors keep the 14-bit channel scale until compositing. Thumbnail requests visit sampled tiles. A validated JSSF-only file is a preview. SAI 1 and protected projects remain outside this decoder.

### Performance changes

Apple silicon uses interleaved alpha-weighted area sums and bounded row buffering. The PNG and APNG inflater retains the filter byte in equality tests and reuses checksum deltas on identical rows. Opaque and transparent APNG spans avoid extra work. GIF dirty bounds and repeated lossless WebP rows process more pixels together. The benchmark definitions, scaling kernels and frame timing rules stay unchanged. A [preliminary timing run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52907423138) informed the changes. All tables use the final candidate.

## Reference checks

The [vector run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327847) compared 1,443 retained inputs and 111 SVGA files. Fingerprints and expected playback outcomes were checked against the archived records.
The [Linux animation run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327857) compared 681 GIF, 651 animated WebP and 532 APNG files. All 1,864 animations and 112,439 frames matched the automatic and serial checks, including frame timing, loop transitions and thumbnails. A [second full replay on macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910328003) exercised the Apple silicon viewer paths. All 1,864 verified files passed the same comparisons, including every frame and the retained thumbnail fingerprints.

The [compatibility set](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327943) contains 2,736 files. The hosted jobs verified 2,408 records directly. Native rechecks of matching source bytes added 239 outcomes, bringing the total to 2,647. The [recheck ledger](stage71-public-rechecks.csv) identifies each additional result and the 89 unavailable files. The unavailable originals are the same 89 RAW files as in 1.6.5. The source returned HTTP 503 or timed out. No identical copies were available. They are excluded from successful tests. An expected result can be a full decode, preview, partial recovery or rejection.

## Native regression and package checks

| Job | Hosted targets | CTest executions | Failures | Skips |
| --- | --- | ---: | ---: | ---: |
| [Windows](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327845) | x64 and ARM64 | 223 + 223 | 0 | 0 |
| [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327895) | Apple silicon | 219 | 0 | 0 |
| [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327908) | Apple silicon | 219 | 0 | 0 |
| [Linux](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327845) | x64 and ARM64 | 217 + 217 | 0 | 0 |
| **All six jobs** | | **1,318** | **0** | **0** |

The [Windows source kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327951) and the Apple silicon kit compiled separately from the development tree. The [first macOS 15 run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52909665866) caught incorrect recognition of SAI2 projects containing only a JSSF preview. The parser now validates such previews at scene creation and retains their true dimensions. The table covers the full rerun after the fix. The [installer build](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/32c1d009f568b80a32f7253271c23bb4ea880eeaec7fc5654ba33bec9efdc068) and [public replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52910327943) use the same candidate. The release checks also cover 21 HEIF sequences, AV1 references, tiles and transparency, default and scalar CPV-2 dispatch, the CPV-3 suite, Windows installation checks and macOS app and Quick Look packaging.

The application, extension and remaining files inside both macOS packages matched their respective qualified bundles. Both declare macOS 15.0 as the minimum system. The package built on macOS 15 is the one distributed for both systems.

The platform timings come from hosted runners. Screen presentation, physical camera hardware and real Finder scheduling require separate checks. Windows installers are unsigned. The macOS application and extension use ad hoc signatures. The macOS package is not notarised.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.6.6) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52913915686)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.6.5 and skipped the update from 1.6.6.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.6.6-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.6/ClassicPhotoViewer-1.6.6-Windows-ARM64-source.zip) | 1918254 | `8402863a18b1d8e901f8451e17d3c12f68e6a7e0bb324d25f1ef6904c270dea5` |
| [ClassicPhotoViewer-1.6.6-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.6/ClassicPhotoViewer-1.6.6-Windows-x64-AMD64-source.zip) | 1920258 | `5fc603ade25da121da65a8d32faa25e4e9e6e04612dce91b4a9b9171ccf01695` |
| [ClassicPhotoViewer-1.6.6-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.6/ClassicPhotoViewer-1.6.6-macOS-Apple-silicon-arm64-source.zip) | 1772713 | `1883255814eef19665b1743d59ec58072e6adf1608f761d493ea5f35520a5d88` |
| [ClassicPhotoViewer-1.6.6-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.6/ClassicPhotoViewer-1.6.6-macOS-Apple-silicon-arm64.pkg) | 6310181 | `577d9ebd426e7c54a585a9a766d595f8a678afd8db5f05e52f2964b8efe5c7f7` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.6/ClassicPhotoViewerSetup-arm64.exe) | 13534720 | `d9c3b69905063aaa4abdfa3e4019366a0e1a67e82967879f51af28fa653299ec` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.6/ClassicPhotoViewerSetup.exe) | 14262784 | `993bf5b4a9363657ce377627f9451ed85b5ec0d938def06747f31e10476f597b` |
