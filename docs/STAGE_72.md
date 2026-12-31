# Classic Photo Viewer UI 1.6.7 · Stage 72

[Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.6.7) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage72-1.6.7) · [Roadmap](ROADMAP_AFTER_1.6.0.md) · [Previous measurements](STAGE_71.md)

The shared native C++23 code runs on Windows x64 (AMD64), Windows ARM64 and Apple silicon. The list of 259 registered extensions stays the same. In this stage the display code gains more accurate text and transparency in documents. Opening a full-size photo on macOS 15 was the main performance target.

## Time and throughput

For each row, the same hosted machine ran CPV-2 Standard twice per version in the order 1.6.6, 1.6.7, 1.6.7, 1.6.6. The table shows percentage changes in the arithmetic means of the group scores. Higher throughput is better. CPV-2 inputs, measurement, scoring and the optional CPV-3 suite are unchanged. [Per-case measurements](stage72-performance.csv) include throughput in GPix/s and latency in milliseconds. [Individual runs](stage72-scores.csv) include peak process memory.

| Host | Photos | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | +1.12% | -1.38% | +5.68% | +1.32% |
| Windows ARM64 | +0.52% | +0.06% | +0.59% | +0.48% |
| macOS 15 arm64 | +0.18% | -6.76% | -7.50% | -1.36% |
| macOS 26 arm64 | -4.35% | -0.18% | -10.31% | -4.15% |

| Job | Reported processor | 1.6.6 mean peak, MiB | 1.6.7 mean peak, MiB |
| --- | --- | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V74 80-Core Processor | 538.1 | 538.3 |
| Windows ARM64 | Cobalt 100 | 545.6 | 544.9 |
| macOS 15 arm64 | Apple M1 (Virtual) | 804.7 | 809.0 |
| macOS 26 arm64 | Apple M1 (Virtual) | 903.1 | 901.9 |

**Opening photos on macOS 15.** All 100 camera JPEGs from 6 to 16 MP opened at full resolution. The geometric mean of per-file medians fell from 89.89 to 86.48 ms (−3.80%). The 95th percentile fell from 157.08 to 143.40 ms (−8.70%). The 13 generated inputs improved by 1.39% on first open and 1.25% on repeated opens. Generated AVIF first-open latency increased by 5.07%. The broader public collection of 300 inputs improved by only 0.45% overall and its 95th percentile increased by 5.36%. Small changes can be within host variability.

**Benchmark variability.** On the primary macOS 15 machine the 1.6.6 photo score fell from 37,795 to 25,824 between its two runs. Both CPV-2 machines showed a small positive change for photos (+0.18% and +0.39%), lower thumbnail scores (−6.76% and −8.84%) and lower animation scores (−7.50% and −4.89%). The separate ten-format stream probe on macOS 15 measured lower first and warm thumbnail times by 2.8% and 4.5%. These measurements exercise different paths.

**macOS 26.** The CPV-2 photo result changed direction between the two hosts (−4.35% and +7.51%). The 13-image file probe recorded 1.04% lower first-open latency and 1.43% higher warm latency. Both CPV-2 animation results were lower, by 10.31% and 3.70%. There is no consistent speedup for every format or system.

## Additional paired measurements

The [repeat experiment](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766182) used another macOS 26 host and another Windows x64 host. It ran the new version first, then the previous version twice and the new version again. The next four processes reversed this order. The original qualification results above remain in the report.

### CPV-2 Standard on macOS 26.7.3 · Apple M1 (Virtual)

Mean group scores over four processes per version. Higher is better.

| Group | 1.6.6 | 1.6.7 | Change |
| --- | ---: | ---: | ---: |
| Photo | 42328.3 | 45505.7 | +7.51% |
| Thumbnail | 49384.7 | 48193.4 | -2.41% |
| Animation | 235764.5 | 227040.2 | -3.70% |
| Overall | 50892.9 | 53522.7 | +5.17% |

The ten-format thumbnail test on this second Mac kept the original ABBA BAAB order twice and the same pixel checks as the first Mac. The geometric means were 13.892 → 13.462 ms (-3.10%) on first decode, 12.691 → 13.159 ms (+3.69%) on warm decodes and 20.127 → 20.288 ms (+0.80%) for warm p95.

### Focused Windows x64 (AMD64) measurements

The [native probe](../tests/stage33_focus.cpp) uses the same generated inputs and decoder as CPV-2. Two blocks of eight processes give eight process medians per version. Each process checks the warm-up fingerprint and nine timed decodes per case. The table shows the median of those process medians in milliseconds. Lower is better.

| Case | 1.6.6 | 1.6.7 | Time change | Faster pairs out of 8 |
| --- | ---: | ---: | ---: | ---: |
| PNG thumbnail | 41.2015 | 41.0697 | -0.32% | 5 |
| HEIC thumbnail | 94.5708 | 97.7766 | +3.39% | 1 |
| GIF | 1.9322 | 1.9329 | +0.04% | 4 |
| Animated WebP | 8.0136 | 7.9724 | -0.51% | 6 |
| APNG | 21.6102 | 21.5851 | -0.12% | 6 |

[Individual timings, scores and fingerprints](stage72-repeat.json) are available for these additional comparisons. Host scheduling and changing CPU load can still affect short measurements.

## Alternating versions per input

The [short-interval comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766187) reduces the influence of host load on the comparison. The [native worker](../tools/stage70_interleave.cpp) links separately to each version. The [driver](../tools/stage70_interleave.py) verifies the generated input length and fingerprint before timing. Each process stays alive and decodes twice for warm-up. The driver then collects eight blocks of AB BA BA AB, with A for 1.6.6 and B for 1.6.7. Only one decode runs at a time. It checks every output fingerprint, including warm-up and the complete 12-frame sequence for animations. This experiment measures warmed decoder latency, excluding process launch, generation, interprocess communication, fingerprinting, screen refresh and file I/O.

The first two columns of timings show the median of 32 observations per version. The next column shows the median of the 32 individual relative changes in time. These statistics need not give the same percentage. Lower is better. The final column counts pairs where 1.6.7 finished sooner. [Individual pairs](stage72-alternating.json) are in milliseconds, always ordered by version.

### Windows x64 (AMD64)

| Decoder | 1.6.6 median, ms | 1.6.7 median, ms | Paired change | p95, ms | Faster pairs out of 32 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF animation | 3.2649 | 3.1432 | -3.81% | 3.748 → 3.403 | 24 |
| Animated WebP animation | 14.3628 | 14.5077 | +0.99% | 17.774 → 17.953 | 9 |
| APNG animation | 27.5373 | 27.3485 | -0.37% | 34.731 → 34.113 | 19 |

The geometric mean of the per-format median times changed as follows for animations 10.890 → 10.764 ms (-1.15%).

### macOS 26 arm64

| Decoder | 1.6.6 median, ms | 1.6.7 median, ms | Paired change | p95, ms | Faster pairs out of 32 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF animation | 0.9973 | 1.0079 | -0.94% | 1.937 → 1.560 | 17 |
| Animated WebP animation | 4.8351 | 4.9995 | +5.97% | 7.165 → 7.544 | 14 |
| APNG animation | 27.2483 | 28.2556 | +0.88% | 39.895 → 77.130 | 16 |
| JPEG 12 MP | 52.0325 | 44.1755 | -9.06% | 80.746 → 123.706 | 20 |
| PNG 12 MP | 43.2347 | 49.7853 | +5.48% | 82.540 → 71.634 | 13 |
| WebP 12 MP | 106.9741 | 100.4254 | -5.71% | 170.523 → 219.430 | 19 |
| JPEG 256 px | 20.4194 | 21.4093 | +8.70% | 25.313 → 26.962 | 9 |
| PNG 256 px | 48.0321 | 47.3339 | -4.10% | 71.432 → 63.736 | 20 |
| WebP 256 px | 95.6590 | 93.6205 | -4.36% | 220.484 → 128.695 | 20 |
| HEIC 256 px | 76.4193 | 78.7664 | -1.12% | 108.297 → 124.733 | 17 |
| AVIF 256 px | 107.4021 | 105.8758 | -1.10% | 140.047 → 156.275 | 17 |
| JPEG XL 256 px | 26.1405 | 24.1970 | -0.12% | 32.753 → 39.332 | 16 |
| GIF 256 px | 0.3018 | 0.3004 | -1.00% | 0.436 → 0.586 | 21 |
| Animated WebP 256 px | 1.7492 | 1.7462 | -1.47% | 3.856 → 3.932 | 19 |
| APNG 256 px | 5.7025 | 5.1655 | -9.71% | 9.695 → 8.651 | 21 |
| BMP 256 px | 4.9476 | 5.0386 | -1.42% | 6.353 → 6.815 | 18 |

The geometric mean of the per-format median times changed as follows for animations 5.084 → 5.222 ms (+2.71%), photos 62.201 → 60.447 ms (-2.82%) and thumbnails 14.050 → 13.859 ms (-1.36%).

## Opening files on Apple silicon

The [macOS run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766205) uses the actual [Media reader](../tools/stage72_open.cpp). The clock starts at the local file open and stops at the first decoded image. It excludes process launch, file generation, digest calculation and screen presentation. New processes get eight pairs per file. The warm run takes sixteen more pairs in persistent processes after two warm-up pairs. Three rotating paths avoid a hit in the two-item decoded cache. The system file cache is not flushed. Each pair alternates order in an ABBA cycle. Lower times are better.

Both versions generate byte-identical CPV-2 inputs. The comparison checks dimensions, preview status and a digest over all decoded BGRA bytes at every repetition. The bottom row uses the geometric mean of the thirteen per-case medians. P95 pools the samples of each version only within one case. See the [raw pairs](stage72-open.json).

### macOS 15 · 1.6.6 → 1.6.7

| Generated input | Fresh process, ms | Fresh p95, ms | Warm process, ms | Warm p95, ms |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP | 45.110 → 43.054 (-4.56%) | 78.784 → 49.826 (-36.76%) | 39.718 → 35.968 (-9.44%) | 65.980 → 45.748 (-30.66%) |
| JPEG 24 MP | 161.558 → 160.679 (-0.54%) | 181.865 → 211.615 (+16.36%) | 157.309 → 153.644 (-2.33%) | 208.906 → 204.587 (-2.07%) |
| JPEG 48 MP | 81.935 → 80.789 (-1.40%) | 104.645 → 108.027 (+3.23%) | 79.895 → 79.501 (-0.49%) | 102.788 → 98.686 (-3.99%) |
| PNG 4 MP | 5.117 → 5.065 (-1.02%) | 6.705 → 5.427 (-19.06%) | 3.382 → 3.574 (+5.67%) | 7.468 → 5.981 (-19.91%) |
| PNG 12 MP | 40.829 → 40.458 (-0.91%) | 59.114 → 52.517 (-11.16%) | 39.360 → 39.360 (-0.00%) | 50.637 → 55.440 (+9.49%) |
| WebP 4 MP | 2.222 → 2.131 (-4.10%) | 3.828 → 2.625 (-31.42%) | 2.421 → 2.339 (-3.37%) | 3.748 → 3.709 (-1.04%) |
| WebP 12 MP | 91.009 → 88.863 (-2.36%) | 95.553 → 103.722 (+8.55%) | 91.060 → 92.797 (+1.91%) | 110.715 → 112.344 (+1.47%) |
| HEIC 12 MP | 70.289 → 75.915 (+8.00%) | 77.692 → 93.973 (+20.96%) | 70.121 → 73.042 (+4.17%) | 105.694 → 91.977 (-12.98%) |
| HEIC 48 MP | 385.124 → 355.674 (-7.65%) | 424.853 → 437.568 (+2.99%) | 383.676 → 386.201 (+0.66%) | 542.665 → 445.720 (-17.86%) |
| AVIF 4 MP | 107.796 → 119.516 (+10.87%) | 129.838 → 132.088 (+1.73%) | 118.353 → 112.307 (-5.11%) | 166.870 → 149.158 (-10.61%) |
| AVIF 12 MP | 228.664 → 227.680 (-0.43%) | 271.149 → 242.862 (-10.43%) | 226.713 → 223.447 (-1.44%) | 295.582 → 259.514 (-12.20%) |
| JXL 12 MP | 21.974 → 23.059 (+4.93%) | 26.651 → 36.679 (+37.63%) | 24.652 → 23.148 (-6.10%) | 45.961 → 31.565 (-31.32%) |
| JXL 24 MP | 49.738 → 41.742 (-16.08%) | 69.830 → 67.209 (-3.75%) | 32.416 → 32.645 (+0.71%) | 46.454 → 47.034 (+1.25%) |
| **13 inputs** | 51.603 → 50.886 (-1.39%) | | 48.606 → 47.998 (-1.25%) | |

### macOS 26 · 1.6.6 → 1.6.7

| Generated input | Fresh process, ms | Fresh p95, ms | Warm process, ms | Warm p95, ms |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP | 58.027 → 74.647 (+28.64%) | 84.376 → 104.896 (+24.32%) | 44.555 → 45.844 (+2.89%) | 64.779 → 72.804 (+12.39%) |
| JPEG 24 MP | 223.876 → 220.001 (-1.73%) | 313.482 → 297.253 (-5.18%) | 156.953 → 159.721 (+1.76%) | 266.285 → 191.775 (-27.98%) |
| JPEG 48 MP | 111.139 → 102.001 (-8.22%) | 133.815 → 146.896 (+9.78%) | 60.945 → 66.169 (+8.57%) | 86.730 → 84.228 (-2.89%) |
| PNG 4 MP | 4.495 → 5.446 (+21.15%) | 6.327 → 7.808 (+23.41%) | 2.892 → 3.021 (+4.47%) | 4.647 → 4.309 (-7.27%) |
| PNG 12 MP | 51.624 → 47.509 (-7.97%) | 59.735 → 54.122 (-9.40%) | 35.690 → 32.342 (-9.38%) | 46.321 → 52.892 (+14.19%) |
| WebP 4 MP | 2.113 → 1.974 (-6.57%) | 2.539 → 2.969 (+16.95%) | 0.634 → 0.621 (-2.05%) | 1.612 → 1.788 (+10.92%) |
| WebP 12 MP | 74.148 → 75.335 (+1.60%) | 102.873 → 104.307 (+1.39%) | 80.493 → 83.723 (+4.01%) | 95.784 → 100.440 (+4.86%) |
| HEIC 12 MP | 71.736 → 67.852 (-5.41%) | 176.334 → 89.926 (-49.00%) | 62.215 → 61.280 (-1.50%) | 89.898 → 81.900 (-8.90%) |
| HEIC 48 MP | 324.221 → 278.573 (-14.08%) | 434.747 → 366.295 (-15.75%) | 293.126 → 324.879 (+10.83%) | 439.363 → 376.219 (-14.37%) |
| AVIF 4 MP | 102.604 → 109.225 (+6.45%) | 139.731 → 134.092 (-4.04%) | 98.239 → 99.654 (+1.44%) | 119.338 → 115.580 (-3.15%) |
| AVIF 12 MP | 194.055 → 178.992 (-7.76%) | 215.828 → 252.930 (+17.19%) | 224.984 → 216.281 (-3.87%) | 330.871 → 241.546 (-27.00%) |
| JXL 12 MP | 23.124 → 23.245 (+0.52%) | 36.682 → 31.948 (-12.90%) | 18.267 → 20.527 (+12.37%) | 32.420 → 38.202 (+17.83%) |
| JXL 24 MP | 35.260 → 31.246 (-11.38%) | 41.726 → 48.931 (+17.27%) | 26.352 → 24.162 (-8.31%) | 57.516 → 68.944 (+19.87%) |
| **13 inputs** | 51.899 → 51.359 (-1.04%) | | 38.691 → 39.244 (+1.43%) | |

### macOS 15 · public originals

A [separate run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52918150403) used the same reader on a [prespecified selection](../tools/stage72_original.py) of 300 files from the [public set](stage58-holdout.jsonl). Each file was selected by position in the sorted hash list for its format, from inputs with recorded full-size dimensions between 50,000 and 32 million pixels and size up to 16 MiB. Each downloaded file must match the recorded length and SHA-256 before timing. Each timed image requires four fresh-process pairs with the same pixel digest, dimensions and preview status. The summary excludes unavailable, partial and preview results. The two middle columns give geometric means of the per-file medians in milliseconds. The last column compares the 95th percentiles of these medians. See [all results](stage72-original.json).

| Format | Timed / selected | 1.6.6 | 1.6.7 | Change | p95, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG | 100 / 100 | 4.166 | 4.168 | +0.04% | 17.389 → 17.443 (+0.31%) |
| PNG | 100 / 100 | 1.861 | 1.867 | +0.33% | 7.379 → 8.303 (+12.52%) |
| WEBP | 100 / 100 | 4.864 | 4.780 | -1.72% | 37.724 → 37.250 (-1.26%) |
| TOTAL | 300 / 300 | 3.353 | 3.338 | -0.45% | 29.821 → 31.419 (+5.36%) |

Excluded from timing were 0 unavailable files, 0 shared failures or partial results and 0 previews. The measurements reflect these workloads and hosted systems. Small differences can be sensitive to scheduling and file cache behaviour.

### macOS 15 · camera JPEGs and CPV-2 on another host

The [camera run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52919715458) covers all 100 DPReview and Photography Blog JPEG entries in the [compatibility set](../tests/compatibility_corpus.jsonl), from 6 to 16 MP. The protocol matches the public original measurements above. 100 of 100 files qualified for timing. The geometric mean was 89.89 → 86.48 ms (-3.80%) and the 95th percentile of per-file medians was 157.08 → 143.40 ms (-8.70%). The [raw data](stage72-camera.json) includes every index.

The primary macOS 15 CPV-2 host showed substantial drift between its two reference runs. The camera host (Apple M1 (Virtual)) ran four processes per version, first in the order 1.6.7, 1.6.6, 1.6.6, 1.6.7 and then the reverse assignment. Both sets are reported. Higher group scores are better.

| CPV-2 group | 1.6.6 | 1.6.7 | Change |
| --- | ---: | ---: | ---: |
| Photo | 32,821.0 | 32,948.0 | +0.39% |
| Thumbnail | 40,870.3 | 37,258.8 | -8.84% |
| Animation | 167,665.9 | 159,459.0 | -4.89% |
| Overall | 39,372.7 | 38,897.3 | -1.21% |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.6.6 and B is 1.6.7. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage72-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766168)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 14.905 → 15.411 (+3.4%) | 14.820 → 14.999 (+1.2%) | 18.644 → 16.904 (-9.3%) | 3 |
| PNG | 32.639 → 33.018 (+1.2%) | 32.320 → 32.876 (+1.7%) | 36.133 → 46.107 (+27.6%) | 3 |
| WebP | 80.883 → 80.443 (-0.5%) | 78.562 → 79.688 (+1.4%) | 88.224 → 94.303 (+6.9%) | 2 |
| HEIC | 70.199 → 77.770 (+10.8%) | 70.212 → 70.035 (-0.3%) | 81.248 → 87.321 (+7.5%) | 3 |
| AVIF | 85.579 → 85.906 (+0.4%) | 86.735 → 85.069 (-1.9%) | 102.994 → 92.378 (-10.3%) | 5 |
| JPEG XL | 27.314 → 25.477 (-6.7%) | 25.453 → 22.686 (-10.9%) | 29.452 → 29.456 (+0.0%) | 5 |
| GIF | 0.884 → 0.782 (-11.5%) | 0.595 → 0.495 (-16.9%) | 1.384 → 0.768 (-44.5%) | 5 |
| Animated WebP | 2.860 → 2.625 (-8.2%) | 2.448 → 2.276 (-7.0%) | 3.169 → 3.099 (-2.2%) | 5 |
| APNG | 4.662 → 4.550 (-2.4%) | 4.516 → 4.460 (-1.2%) | 4.837 → 4.825 (-0.2%) | 5 |
| BMP | 5.298 → 4.655 (-12.1%) | 4.435 → 4.047 (-8.7%) | 7.066 → 4.605 (-34.8%) | 6 |
| **Geometric mean** | 14.472 → 14.066 (-2.8%) | 13.277 → 12.686 (-4.5%) | 17.146 → 15.722 (-8.3%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766122)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 14.541 → 15.977 (+9.9%) | 15.185 → 16.707 (+10.0%) | 20.462 → 19.436 (-5.0%) | 3 |
| PNG | 32.494 → 35.311 (+8.7%) | 32.890 → 32.616 (-0.8%) | 41.504 → 38.391 (-7.5%) | 6 |
| WebP | 79.778 → 75.339 (-5.6%) | 71.710 → 71.654 (-0.1%) | 84.877 → 90.815 (+7.0%) | 5 |
| HEIC | 63.172 → 72.747 (+15.2%) | 56.543 → 58.523 (+3.5%) | 79.149 → 86.845 (+9.7%) | 3 |
| AVIF | 100.210 → 92.669 (-7.5%) | 86.885 → 91.159 (+4.9%) | 100.503 → 122.777 (+22.2%) | 1 |
| JPEG XL | 21.622 → 24.459 (+13.1%) | 20.022 → 21.069 (+5.2%) | 27.282 → 29.483 (+8.1%) | 2 |
| GIF | 0.398 → 0.397 (-0.5%) | 0.288 → 0.275 (-4.6%) | 0.592 → 0.368 (-37.9%) | 4 |
| Animated WebP | 1.606 → 1.606 (-0.0%) | 1.416 → 1.447 (+2.2%) | 1.732 → 2.883 (+66.4%) | 2 |
| APNG | 4.590 → 4.416 (-3.8%) | 4.414 → 4.428 (+0.3%) | 6.268 → 7.700 (+22.8%) | 3 |
| BMP | 4.229 → 4.731 (+11.9%) | 4.107 → 4.171 (+1.6%) | 6.055 → 6.549 (+8.2%) | 3 |
| **Geometric mean** | 12.041 → 12.501 (+3.8%) | 11.006 → 11.243 (+2.1%) | 15.081 → 16.056 (+6.5%) | |

## Paired frame handoff on macOS 15

The [macOS 15.8.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766168) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 40.916 → 39.519 (-3.4%) | 47.654 → 45.701 (-4.1%) | 6 |
| PNG 12 MP | 35.606 → 36.345 (+2.1%) | 53.255 → 47.226 (-11.3%) | 4 |
| WebP 12 MP | 81.264 → 83.552 (+2.8%) | 93.931 → 106.268 (+13.1%) | 4 |
| GIF | 2.609 → 2.654 (+1.7%) | 3.778 → 4.338 (+14.8%) | 4 |
| Animated WebP | 15.746 → 16.510 (+4.9%) | 19.683 → 22.438 (+14.0%) | 3 |
| APNG | 29.801 → 29.791 (-0.0%) | 47.786 → 35.391 (-25.9%) | 4 |
| GIF decoder | 1.289 → 1.275 (-1.1%) | 1.839 → 2.384 (+29.6%) | 5 |
| WebP animation decoder | 9.179 → 9.320 (+1.5%) | 10.587 → 11.976 (+13.1%) | 4 |
| APNG decoder | 22.868 → 22.834 (-0.1%) | 30.887 → 27.594 (-10.7%) | 5 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 2.581 → 2.625 (+1.7%) | 0.001 → 0.001 (-7.1%) | 0.025 → 0.025 (-1.2%) |
| Animated WebP | 5.778 → 6.043 (+4.6%) | 0.005 → 0.005 (+10.6%) | 9.873 → 10.649 (+7.9%) |
| APNG | 19.701 → 19.539 (-0.8%) | 0.005 → 0.004 (-8.8%) | 9.782 → 10.280 (+5.1%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Paired frame handoff on macOS 26

The [macOS 26.7.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766122) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 33.624 → 32.848 (-2.3%) | 42.174 → 46.646 (+10.6%) | 6 |
| PNG 12 MP | 39.971 → 37.720 (-5.6%) | 55.322 → 44.929 (-18.8%) | 3 |
| WebP 12 MP | 80.045 → 75.282 (-6.0%) | 99.017 → 83.975 (-15.2%) | 6 |
| GIF | 1.760 → 1.645 (-6.6%) | 2.960 → 2.740 (-7.4%) | 5 |
| Animated WebP | 9.887 → 8.417 (-14.9%) | 14.740 → 10.413 (-29.4%) | 7 |
| APNG | 25.309 → 26.905 (+6.3%) | 36.413 → 35.413 (-2.7%) | 3 |
| GIF decoder | 1.002 → 0.941 (-6.1%) | 1.464 → 1.613 (+10.2%) | 5 |
| WebP animation decoder | 5.361 → 4.613 (-14.0%) | 7.297 → 6.707 (-8.1%) | 7 |
| APNG decoder | 20.890 → 21.309 (+2.0%) | 34.075 → 27.894 (-18.1%) | 4 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 1.736 → 1.606 (-7.5%) | 0.001 → 0.001 (-0.4%) | 0.029 → 0.031 (+6.4%) |
| Animated WebP | 3.995 → 3.609 (-9.7%) | 0.006 → 0.004 (-37.9%) | 5.957 → 4.700 (-21.1%) |
| APNG | 20.501 → 21.045 (+2.7%) | 0.004 → 0.005 (+21.3%) | 4.995 → 4.824 (-3.4%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage72-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766168) | GIF | 2.874 → 2.603 (-9.4%) | 4.501 → 4.151 (-7.8%) | 0.035 → 0.034 (-4.6%) | 5 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766168) | WebP | 11.985 → 10.917 (-8.9%) | 16.832 → 15.907 (-5.5%) | 5.877 → 5.555 (-5.5%) | 4 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766168) | APNG | 25.129 → 24.778 (-1.4%) | 31.617 → 29.670 (-6.2%) | 5.230 → 5.397 (+3.2%) | 3 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766122) | GIF | 1.372 → 1.597 (+16.4%) | 1.823 → 2.301 (+26.2%) | 0.033 → 0.039 (+17.6%) | 1 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766122) | WebP | 6.463 → 6.885 (+6.5%) | 9.133 → 10.576 (+15.8%) | 3.373 → 3.726 (+10.5%) | 4 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766122) | APNG | 20.230 → 20.189 (-0.2%) | 34.861 → 30.979 (-11.1%) | 3.302 → 3.238 (-1.9%) | 4 |

### Preparation and frame advance without display surfaces

The [viewer probe](../tools/stage55_motion.cpp) reports the median combined time for preparation and advancement across 36 samples of each 12-frame input. The frame digests agree across builds. Times are in milliseconds and lower is better.

| Host | GIF | WebP | APNG |
| --- | ---: | ---: | ---: |
| macOS 15 | 3.579 → 3.664 (+2.4%) | 9.658 → 12.747 (+32.0%) | 25.659 → 26.091 (+1.7%) |
| macOS 26 | 1.689 → 1.744 (+3.2%) | 6.576 → 7.257 (+10.4%) | 21.121 → 21.963 (+4.0%) |

## What changed

* **PDF and print files.** PDF, PostScript and EPS recognise explicit DOS CP866, KOI8-R/U, Mac Cyrillic and Windows Cyrillic selections. PDF Unicode maps and explicit glyph differences retain priority. A byte-by-byte check against the five code page tables covered all 1,280 entries. The PDF reader shares decoded non-stencil image objects within the same resource context and supports Form-based alpha and luminosity soft masks with an identity transfer function.
* **Zoom and navigation.** The PDF and print readers record conservative bounds for filled paths, including cubic control points. At high zoom only marks that could intersect the tile need drawing. Strokes keep their full joins and caps. During redraw the viewer retains the existing surface. Page Up and Page Down turn pages. Left and Right or the transport buttons select adjacent files.
* **DjVu and XPS.** Bundled DjVu documents resolve component aliases and bounded include chains locally. Up to four decoded symbol dictionaries share an 8 MiB cache. XPS paths support named matrix transforms and clip geometries, solid opacity and gradient masks.
* **Drawings.** DXF handles legacy Cyrillic code pages, Unicode escapes and transparency on layers and individual objects. EMF adds small text records and PolyDraw. Metafile text can have opaque or clipped backgrounds. Windows metafiles place supported 24- and 32-bit uncompressed DIBs alongside vector marks. EMF recognises per-pixel and constant alpha and colour keys.
* **Photos.** Apple silicon can decode short sequential JPEG blocks with a single window into the entropy stream and store complete 8 × 8 blocks directly. JPEG conversion avoids copying disjoint luminance spans. NEON code shares interpolation taps and processes RGB PNG Sub rows in groups of 16 pixels. A filter-free RGBA PNG can retain its predictor history in the displayed row.

The [native tests](../tests/stage72_tests.cpp) check glyphs, colour, mask coverage, image reuse, repeated text clips, DXF transparency and exact zoom crops. The first document replay exposed three large EMF pages whose repeated label clips exhausted the work budget. Representing rectangular clips as four corners lets the renderer intersect them in sample coordinates without allocating a page-sized mask per label. The final replay includes these pages.

## Documents and drawings

The [public manifest](stage53-documents.jsonl) pins the source URLs, lengths and SHA-256 digests. The local AMD64 replay compares a fresh read with the recorded 1.6.6 outputs for the same bytes. For every available first page and thumbnail the [native probe](../tools/stage42_replay.cpp) records the dimensions and a fingerprint of all BGRA bytes. At 96, 128, 256, 512 and 1,024 pixels the in-memory and streamed thumbnail paths must agree byte for byte. A changed output means a different size or fingerprint at one or more sizes. The [change list](stage72-document-changes.csv) records all such cases.

| Format | Files | First image 1.6.6 → 1.6.7 | All five thumbnails | Changed files | Lost outputs |
| --- | ---: | ---: | ---: | ---: | ---: |
| PDF | 2,047 | 1,892 → 1,893 | 1,892 → 1,893 | 17 | 0 |
| DjVu | 179 | 81 → 81 | 81 → 81 | 0 | 0 |
| JBIG2 | 50 | 42 → 42 | 42 → 42 | 0 | 0 |
| PS | 230 | 40 → 40 | 40 → 40 | 0 | 0 |
| EPS | 100 | 68 → 68 | 68 → 68 | 0 | 0 |
| XPS | 100 | 99 → 99 | 99 → 99 | 1 | 0 |
| DXF | 249 | 209 → 209 | 209 → 209 | 2 | 0 |
| EMF | 100 | 78 → 81 | 78 → 81 | 11 | 0 |
| WMF | 100 | 90 → 90 | 90 → 90 | 1 | 0 |
| **Total** | 3,155 | 2,599 → 2,603 | 2,599 → 2,603 | 32 | 0 |

The replay contains incomplete documents, unsupported features and format probes. 552 files still did not produce a first image. This check cannot establish visual accuracy on every page. It does not treat an unavailable result as a displayed page.

The [tile comparison](../tools/stage72_regions.cpp) replays four regions per indexed page at twice the display dimensions, alternating with and without culling. The [ledger](stage72-tiles.csv) covers 2,491 inputs, including every PDF, PS, EPS and XPS plus other changed documents. All 4,728 regions on 1,182 pages matched exactly. On 930 inputs the page had no usable index and 379 inputs could not complete the probe. Those 1,309 inputs do not count as comparisons. Together these draws took 9.14 s with all marks and 6.94 s with the index. These are single local AMD64 samples with concurrent work, separate from the release benchmarks. The control is the same decoder with culling disabled.

Rendering still has limits. The print reader covers a subset of PostScript and does not execute arbitrary programs. Complex font shaping, transfer functions, isolated transparency stacks, some XPS brushes and device-specific CAD or bitmap operations may differ from the source application. The DjVu renderer does not fetch external components. These changes do not add an external codec, interpreter or font engine.

## Reference checks

The [vector run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766112) compared 1,443 retained inputs and 111 SVGA files. Fingerprints and expected playback outcomes were checked against the archived records.
The [Linux animation run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766111) compared 681 GIF, 651 animated WebP and 532 APNG files. All 1,864 animations and 112,439 frames matched the automatic and serial checks, including frame timing, loop transitions and thumbnails. A [second full replay on macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766135) exercised the Apple silicon viewer paths. All 1,864 verified files passed the same comparisons, including every frame and the retained thumbnail fingerprints.

The [compatibility set](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766147) contains 2,736 files. The hosted jobs verified 2,410 records directly. Native rechecks of matching source bytes added 237 outcomes, bringing the total to 2,647. The [recheck ledger](stage72-public-rechecks.csv) identifies each additional result and the 89 unavailable files. The unavailable originals are the same 89 RAW files as in 1.6.6. The source returned HTTP 503 or timed out. No identical copies were available. They are excluded from successful tests. An expected result can be a full decode, preview, partial recovery or rejection.

## Native regression and package checks

| Job | Hosted targets | CTest executions | Failures | Skips |
| --- | --- | ---: | ---: | ---: |
| [Windows](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52919500223) | x64 and ARM64 | 224 + 224 | 0 | 0 |
| [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766168) | Apple silicon | 220 | 0 | 0 |
| [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766122) | Apple silicon | 220 | 0 | 0 |
| [Linux](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52919500223) | x64 and ARM64 | 218 + 218 | 0 | 0 |
| **All six jobs** | | **1,324** | **0** | **0** |

The [Windows source kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766189) and the Apple silicon kit compiled separately from the development tree. The table covers the full rerun after the EMF fix. The [first Windows test build](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766121) exposed inconsistent source decoding between the MSVC test program and the codec. The two document test targets now use the same UTF-8 setting as the shipping codec. The Windows and Linux jobs ran again with that change. The Apple builds use exactly the same shipping sources. The difference is confined to test configuration and extra timing tools. The [installer build](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/e1c4718aef71a93646ed5ea4701afa282d9307a3033f4c8ff305f246ec2cac2f) and [public replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52917766147) use the same candidate. The release checks also cover 21 HEIF sequences, AV1 references, tiles and transparency, default and scalar CPV-2 dispatch, the CPV-3 suite, Windows installation checks and macOS app and Quick Look packaging.

The application, extension and remaining files inside both macOS packages matched their respective qualified bundles. Both declare macOS 15.0 as the minimum system. The package built on macOS 15 is the one distributed for both systems.

The platform timings come from hosted runners. Screen presentation, physical camera hardware and real Finder scheduling require separate checks. Windows installers are unsigned. The macOS application and extension use ad hoc signatures. The macOS package is not notarised.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.6.7) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52922734914)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.6.6 and skipped the update from 1.6.7.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.6.7-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.7/ClassicPhotoViewer-1.6.7-Windows-ARM64-source.zip) | 1925778 | `b55f14579501aac701dc618925780d316bb56dda0bdbd92eb175b78f4838e8ff` |
| [ClassicPhotoViewer-1.6.7-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.7/ClassicPhotoViewer-1.6.7-Windows-x64-AMD64-source.zip) | 1927413 | `f1e117ff2da57be4d760e393762d10acfafd1929cc508f77ad8edfcb52f926da` |
| [ClassicPhotoViewer-1.6.7-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.7/ClassicPhotoViewer-1.6.7-macOS-Apple-silicon-arm64-source.zip) | 1780238 | `a87b09393682d7193d6ed533ad05dda58c476fb2c3518617a09b802907b173b6` |
| [ClassicPhotoViewer-1.6.7-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.7/ClassicPhotoViewer-1.6.7-macOS-Apple-silicon-arm64.pkg) | 6344428 | `21efc399205004f2b5f5cca33579a76047c79f2b3709e683102d25a783cc21f4` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.7/ClassicPhotoViewerSetup-arm64.exe) | 13597696 | `8a8f8cc7ac860d975f3b5f1aa4aaabced21b8d7a9d241eae606f51a814ae78b0` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.7/ClassicPhotoViewerSetup.exe) | 14322176 | `010036afd14448a4dc34dfa4ad10e22f3c2b219b12a8b4973fe9feb0640c08ae` |
