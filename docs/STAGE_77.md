# Classic Photo Viewer UI 1.7.2 · Stage 77

[Roadmap](ROADMAP_AFTER_1.7.0.md) · [Previous stage](STAGE_76.md) · [Reference code](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/44c6b664235f6a824949bb3d5c0e66dc899caf6aaad95685ff9f0128085b68df) · [Tested code](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/b34e0f8aeb95a0cf4a90b5659c0fe06afe12fe55f5e44e656a3e7a10803770d8) · [Stable 1.7.2](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.7.2)

Windows x64 (AMD64), Windows ARM64 and macOS Apple silicon (arm64). The comparison is 1.7.1 → 1.7.2. Lower times and memory are better. Higher CPV scores are better. The application, codecs, thumbnail providers and benchmarks use the project's own native C++23. The benchmark workloads and scoring are unchanged. CPV-2 is still the default.

## What changed in practice

* **Windows ARM64 animation.** On the Cobalt 100 runner the CPV-2 animation score rose 8.86%. On 72 real animations the first frame took 12.116 → 11.691 ms (−3.51%) and a complete loop took 26.418 → 25.972 ms (−1.69%). The per-file median improved on 61 of 72 first frames and 50 of 72 loops. GIF and APNG loops took 2.13% and 3.24% less time. Animated WebP took 0.34% longer. On Windows AMD64 the WebP group took 3.67% longer and its thumbnails took 13.32% longer. AMD64 code for this WebP path did not change.
* **JPEG XL in Quick Look.** For eight real files, the first 256 px request took 186.804 → 176.695 ms on macOS 15 and 163.651 → 158.550 ms on macOS 26. Four further sizes in the same process took 752.988 → 227.481 ms and 651.421 → 191.883 ms respectively. Peak process memory for those files fell 8.96% and 4.04%. The p95 of first requests on macOS 26 rose 0.92%. A fixed 12 MP JPEG XL file in the same provider took 8.9% longer on macOS 26. Images above the cache limit do not get the multi-size reuse benefit.
* **Other Apple measurements.** The first request across all 40 originals improved 1.91% on macOS 15 and 0.77% on macOS 26. Aggregate CPV-2 thumbnail scores fell 13.38% and 3.36%. The macOS 15 CPV-2 animation score fell 17.11%, while real-file loop times on the separate 72-file sample rose 0.17%. On macOS 26 the 72 real loops took 0.98% longer overall. GIF took 4.10% longer, with smaller improvements for WebP and APNG. Both Mac runners report a virtual Apple M1. These are individual workloads on shared machines. Repeat runs, full scores and percentiles follow below.
* **Run-to-run variation.** In the 32 alternating pairs, the fixed JPEG XL thumbnail took 0.74% longer on macOS 15 and 9.50% less time on macOS 26. The geometric mean time for ten thumbnail cases fell 2.21% and 1.88% respectively. On macOS 26 the generated GIF took 22.27% longer in this comparison. The same system showed lower rolling-queue median time. These tests cover different parts of playback.
* **Test retries.** One AMD64 download failed before decoding GIF 488. The full native AMD64 replay ran again with extra transport retries. The first macOS 26 animation job expired in the queue without starting. Its replacement ran separately. The file checks and decoder expectations stayed the same.

## Raster compatibility

We compared the [2,653 original files](stage58-holdout.jsonl) from [Stage 66](stage66-raster.tsv) using both versions of the C++ engine. The [driver](../tools/stage77_raster.py) checks length and SHA-256 before passing identical input to the two [native probes](../tools/stage77_raster.cpp). The [ledger](stage77-raster.tsv) uses the original zero-based index. It records the first image, how the viewer produced it, a separate animation fingerprint when applicable and the output at 96, 128, 256, 512 and 1,024 px. Output fingerprints cover dimensions and BGRA bytes. Animation fingerprints also include delays. A dash means that a field does not apply.

| Input group | Files | 1.7.1 displayed | 1.7.2 displayed | Full | Partial | Overview | Refused | All five sizes |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| jpeg | 863 | 856 | 858 | 854 | 4 | 0 | 5 | 858 |
| tiff | 291 | 258 | 291 | 268 | 5 | 18 | 0 | 291 |
| bmp | 108 | 107 | 107 | 101 | 6 | 0 | 1 | 107 |
| png | 1000 | 1000 | 1000 | 998 | 2 | 0 | 0 | 1000 |
| gif | 196 | 196 | 196 | 190 | 6 | 0 | 0 | 196 |
| webp | 195 | 195 | 195 | 195 | 0 | 0 | 0 | 195 |
| Total | 2653 | 2612 | 2647 | 2606 | 23 | 18 | 6 | 2647 |

Of 41 previous refusals, **35 now display an image at all five thumbnail sizes**. There are 11 complete images, 6 partial recoveries and 18 overviews with native-resolution detail. The 2,612 previously readable files retained their display, timeline and thumbnail fingerprints. The stream and memory interfaces agreed byte for byte on 13,235 thumbnails. An expected refusal never counts as a successful render.

### Newly readable inputs

* **TIFF.** All 33 former TIFF refusals now display. Ten render completely, five use recovery and eighteen use a reduced overview. The [reader](../src/tiff.cpp) handles additional planar YCbCr layouts, padded palette tiles, scanner JPEG and legacy ZIP strips, SGILog LogLuv32 and ThunderScan. The viewer can recover a damaged page and still turn to the next one. The display path reports partial output separately.
* **Large TIFF.** The [sparse LZW path](../src/tiff_lzw.cpp) walks the dictionary and preserves the byte offsets of nonzero samples without allocating a full, mostly empty image. It checks strip boundaries, size and sparsity. This exception to the usual pixel budget is limited to eligible layouts. A [separate check](../tools/stage77_regions.cpp) expanded each dictionary interval with the ordinary dense decoder. It compared 25,767,936,000 logical bytes across the 18 files, including nonzero offsets and values. Three 64 × 64 native crops per file matched, or 221,184 pixels in total. The ledger marks the initial surface PREVIEW with source overview. Zoom reads the original data.
* **Damaged pages.** All six 644 × 1,010 pages in TIFF 613 have a padded compressed stream with an invalid trailer. Recovery requires a complete raw member with the expected padding. TIFF 726 yielded 236 complete fax rows. TIFF 780 yielded 356 ThunderScan rows on the first page and a complete second page. On TIFF 785 the T.4 reader recovered 2,323 of 2,328 rows and left five holes transparent. Broken reference rows cannot become predictors for the next two-dimensional fax line.
* **JPEG.** Input 1357 has an Adobe four-component frame with a reused black channel identifier. The display decoder accepts this only in a single unambiguous ordered scan. Input 1600 has a truncated trailer after image data. It opens as partial.
* **PNG.** Two distinct additional Apple CgBI originals are listed in the [focused cases](stage77-focus.json). Native decoding handles non-interlaced 8-bit BGR and premultiplied BGRA. Row prediction uses the original channel order, followed by conversion to straight alpha with explicit handling of zero alpha. Both originals passed all five sizes outside the 2,653-file count.

### Six remaining refusals

| Index | Input | Reason |
| --- | --- | --- |
| 237 | BMP | Invalid minimum signed 32-bit height |
| 861 | JPEG | Invalid Huffman table selector |
| 881 | JPEG | Invalid progressive scan parameters |
| 943 | JPEG | Broken marker sequence |
| 960 | JPEG | Invalid DC category before the first complete MCU row |
| 1117 | JPEG | 64,250 × 64,250 frame exceeds the image budget. Classified as unsupported because dimensions alone do not prove damage. |

## Performance changes

* Windows ARM64 uses the bounded GIF code reader and short phrase copies with checked palette expansion. The APNG batch size follows ARM execution capacity. PNG checksums can use the processor CRC instructions when supported. For animated WebP the first complete lossless replacement can seed the existing row expansion buffer.
* JPEG XL modular prediction shares integer error sums and skips unused properties. Sparse 8 × 8 inverse transforms skip trailing zeros while retaining the arithmetic order of active coefficients. Eligible VarDCT thumbnails can process two group rows together inside the band budget. [Regression tests](../tests/stage77_tests.cpp) include bitwise comparison with the full inverse transform.
* The [Quick Look provider](../ports/macos-arm64/media.hpp) can reuse the native image of a small JPEG XL still across edge requests. Each size is filtered from the original pixels. Embedded previews, animations and band output stay on the ordinary path. Reuse requires an exact match of input length and bytes. The native image is capped at 12 MiB and counts toward the shared 16 MiB cache budget.
* A [cache comparison](../tools/stage77_jxl_cache.cpp) on [100 JPEG XL inputs](stage77-jxl-cache.csv) found 91 readable thumbnails and nine expected refusals. Of the 91, 21 qualified for reuse. All 105 comparisons with fresh decoding matched in dimensions, alpha and every pixel. The remaining 70 used the original path.

## Real animation files

The [selector](../tools/stage77_motion.py) took 24 evenly spaced files from each of three collections before timing. The [C++ worker](../tools/stage77_motion.cpp) prepares the actual stream thumbnail and then a new viewer player. Timing includes the work to produce frame one. Loop time includes that frame once and every advance. File transfer, scheduled sleeps, pixel verification and screen refresh are outside the timer. The two versions run in alternating order for eight pairs after one warmup per file. Each number is the geometric mean of the per-file medians. File weights are equal, regardless of frame count.

[Windows runs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53005523895) · [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53005034033) · [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53007315052) · [All 72 files and measurements](stage77-real-motion.json)

| Host and input | Frames | Thumbnail, ms | First frame, ms | Loop, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 GIF | 1233 | 0.422 → 0.422 (-0.01%) | 3.593 → 3.499 (-2.61%) | 8.770 → 8.258 (-5.83%) |
| Windows AMD64 WEBP | 1267 | 5.942 → 6.734 (+13.32%) | 18.157 → 19.861 (+9.38%) | 102.525 → 106.287 (+3.67%) |
| Windows AMD64 APNG | 1692 | 0.642 → 0.636 (-0.85%) | 39.356 → 38.953 (-1.02%) | 39.999 → 39.597 (-1.00%) |
| Windows AMD64 ALL | 4192 | 1.172 → 1.218 (+3.96%) | 13.694 → 13.937 (+1.78%) | 33.008 → 32.635 (-1.13%) |
| Windows ARM64 GIF | 1233 | 0.542 → 0.513 (-5.30%) | 3.154 → 2.931 (-7.08%) | 5.554 → 5.435 (-2.13%) |
| Windows ARM64 WEBP | 1267 | 5.364 → 5.363 (-0.01%) | 12.881 → 12.879 (-0.01%) | 74.459 → 74.714 (+0.34%) |
| Windows ARM64 APNG | 1692 | 0.894 → 0.847 (-5.22%) | 43.777 → 42.328 (-3.31%) | 44.585 → 43.139 (-3.24%) |
| Windows ARM64 ALL | 4192 | 1.374 → 1.326 (-3.54%) | 12.116 → 11.691 (-3.51%) | 26.418 → 25.972 (-1.69%) |
| macOS 15 GIF | 1233 | 0.243 → 0.239 (-1.65%) | 1.975 → 1.968 (-0.34%) | 4.466 → 4.451 (-0.34%) |
| macOS 15 WEBP | 1267 | 3.450 → 3.447 (-0.07%) | 10.743 → 10.459 (-2.65%) | 64.395 → 64.169 (-0.35%) |
| macOS 15 APNG | 1692 | 0.658 → 0.642 (-2.46%) | 42.125 → 42.682 (+1.32%) | 42.724 → 43.246 (+1.22%) |
| macOS 15 ALL | 4192 | 0.820 → 0.808 (-1.40%) | 9.632 → 9.577 (-0.57%) | 23.075 → 23.116 (+0.17%) |
| macOS 26 GIF | 1233 | 0.309 → 0.324 (+4.91%) | 2.921 → 3.026 (+3.57%) | 7.082 → 7.372 (+4.10%) |
| macOS 26 WEBP | 1267 | 3.236 → 3.089 (-4.53%) | 10.820 → 10.616 (-1.88%) | 62.116 → 61.838 (-0.45%) |
| macOS 26 APNG | 1692 | 0.685 → 0.679 (-0.83%) | 48.731 → 48.460 (-0.56%) | 49.473 → 49.159 (-0.64%) |
| macOS 26 ALL | 4192 | 0.881 → 0.879 (-0.22%) | 11.549 → 11.589 (+0.35%) | 27.919 → 28.193 (+0.98%) |

## Quick Look and additional thumbnail sizes

Each row uses four balanced pairs per original. The new process starts with an empty provider cache. The last time column sums four further requests at 96, 128, 512 and 1,024 px in that process, excluding the initial request and its immediate repeat. p95 uses the nearest rank over all first calls in the group. A few large files dominate the upper tail.

| Host and format | Files | First 256 px, ms | First p95, ms | Repeat, ms | Four other sizes, ms | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 JXL | 8 | 186.804 → 176.695 (-5.41%) | 634.293 → 492.407 (-22.37%) | 0.248 → 0.253 (+1.74%) | 752.988 → 227.481 (-69.79%) | 80.664 → 73.434 (-8.96%) |
| macOS 15 HEIC | 8 | 57.240 → 58.271 (+1.80%) | 1037.528 → 1227.367 (+18.30%) | 23.465 → 23.171 (-1.25%) | 1004.273 → 979.800 (-2.44%) | 126.669 → 123.728 (-2.32%) |
| macOS 15 APNG | 12 | 0.758 → 0.730 (-3.68%) | 1.608 → 0.913 (-43.22%) | 0.035 → 0.033 (-5.70%) | 2.585 → 2.534 (-1.99%) | 20.579 → 20.680 (+0.49%) |
| macOS 15 WEBP | 12 | 2.837 → 2.832 (-0.16%) | 8.591 → 5.705 (-33.59%) | 0.123 → 0.108 (-12.23%) | 8.916 → 8.865 (-0.57%) | 28.598 → 28.300 (-1.04%) |
| macOS 26 JXL | 8 | 163.651 → 158.550 (-3.12%) | 457.619 → 461.831 (+0.92%) | 0.261 → 0.261 (-0.04%) | 651.421 → 191.883 (-70.54%) | 73.393 → 70.429 (-4.04%) |
| macOS 26 HEIC | 8 | 55.995 → 56.837 (+1.50%) | 914.836 → 887.260 (-3.01%) | 22.900 → 22.885 (-0.06%) | 847.422 → 895.389 (+5.66%) | 102.628 → 102.638 (+0.01%) |
| macOS 26 APNG | 12 | 0.720 → 0.711 (-1.16%) | 1.729 → 0.827 (-52.14%) | 0.029 → 0.028 (-2.84%) | 2.510 → 2.521 (+0.40%) | 21.784 → 21.807 (+0.11%) |
| macOS 26 WEBP | 12 | 2.172 → 2.165 (-0.30%) | 4.431 → 4.386 (-1.02%) | 0.077 → 0.074 (-3.32%) | 6.505 → 6.565 (+0.93%) | 23.851 → 23.937 (+0.36%) |

## Apple file provider and viewer on original files

The [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181593) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181550) jobs launched a fresh native helper for each input, build and trial in balanced order. The [probe](../tools/stage76_mac.cpp) calls the same file provider as the Quick Look extension. It times 256 px, an immediate repeat, then 96, 128, 512 and 1,024 px. File reads are included. The operating system file cache was not flushed. Finder, extension start-up and physical scanout are outside these numbers. Each animation then goes through the viewer with native row packing. Timing includes preparing and advancing one entire loop, excluding scheduled sleeps and verification. All six thumbnails and every displayed frame and delay contribute to the digest.

The [input selector](../tools/stage76_mac.py) checks lengths and SHA-256 on the 40 public inputs. The table uses geometric means of four-trial per-file medians in ms. The p95 column pools all first requests in the row. Peak resident memory in MiB covers the entire process for that file. [Per-file results](stage77-provider.json) include all timed sizes.

| Host | Public files | First 256 px, ms | First p95, ms | Repeat, ms | First frame, ms | Loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 8 HEIC | 57.240 → 58.271 (+1.8%) | 1037.528 → 1227.367 (+18.3%) | 23.465 → 23.171 (-1.3%) | — | — | 126.7 → 123.7 (-2.3%) |
| macOS 15 | 8 JPEG XL | 186.804 → 176.695 (-5.4%) | 634.293 → 492.407 (-22.4%) | 0.248 → 0.253 (+1.7%) | — | — | 80.7 → 73.4 (-9.0%) |
| macOS 15 | 12 WebP | 2.837 → 2.832 (-0.2%) | 8.591 → 5.705 (-33.6%) | 0.123 → 0.108 (-12.2%) | 7.912 → 7.719 (-2.4%) | 55.694 → 55.245 (-0.8%) | 28.6 → 28.3 (-1.0%) |
| macOS 15 | 12 APNG | 0.758 → 0.730 (-3.7%) | 1.608 → 0.913 (-43.2%) | 0.035 → 0.033 (-5.7%) | 37.809 → 38.173 (+1.0%) | 38.310 → 38.644 (+0.9%) | 20.6 → 20.7 (+0.5%) |
| macOS 26 | 8 HEIC | 55.995 → 56.837 (+1.5%) | 914.836 → 887.260 (-3.0%) | 22.900 → 22.885 (-0.1%) | — | — | 102.6 → 102.6 (+0.0%) |
| macOS 26 | 8 JPEG XL | 163.651 → 158.550 (-3.1%) | 457.619 → 461.831 (+0.9%) | 0.261 → 0.261 (-0.0%) | — | — | 73.4 → 70.4 (-4.0%) |
| macOS 26 | 12 WebP | 2.172 → 2.165 (-0.3%) | 4.431 → 4.386 (-1.0%) | 0.077 → 0.074 (-3.3%) | 5.822 → 5.861 (+0.7%) | 40.922 → 41.413 (+1.2%) | 23.9 → 23.9 (+0.4%) |
| macOS 26 | 12 APNG | 0.720 → 0.711 (-1.2%) | 1.729 → 0.827 (-52.1%) | 0.029 → 0.028 (-2.8%) | 38.041 → 38.008 (-0.1%) | 38.656 → 38.607 (-0.1%) | 21.8 → 21.8 (+0.1%) |

### Fixed inputs in the same file provider

The four CPV-2 inputs were generated in a separate process and used as files in the same test. A new helper was launched for each trial. Values are medians.

| Host | Input | First 256 px, ms | Immediate repeat, ms | Whole loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | HEIC | 70.126 → 71.969 (+2.6%) | 0.127 → 0.128 (+0.6%) | — | 101.5 → 99.7 (-1.8%) |
| macOS 15 | JPEG XL | 23.898 → 23.262 (-2.7%) | 0.142 → 0.137 (-3.6%) | — | 41.8 → 51.1 (+22.2%) |
| macOS 15 | WebP | 3.067 → 2.962 (-3.4%) | 1.471 → 1.491 (+1.3%) | 3.702 → 3.764 (+1.7%) | 58.7 → 58.7 (-0.1%) |
| macOS 15 | APNG | 4.981 → 4.581 (-8.0%) | 0.108 → 0.126 (+16.6%) | 18.407 → 19.437 (+5.6%) | 44.8 → 44.1 (-1.6%) |
| macOS 26 | HEIC | 57.496 → 66.046 (+14.9%) | 0.097 → 0.069 (-28.7%) | — | 57.2 → 57.2 (+0.0%) |
| macOS 26 | JPEG XL | 18.882 → 20.556 (+8.9%) | 0.131 → 0.138 (+5.4%) | — | 25.8 → 29.5 (+14.3%) |
| macOS 26 | WebP | 2.677 → 2.654 (-0.9%) | 1.577 → 1.567 (-0.6%) | 3.340 → 3.428 (+2.6%) | 59.5 → 59.6 (+0.2%) |
| macOS 26 | APNG | 4.287 → 4.186 (-2.4%) | 0.098 → 0.078 (-20.4%) | 15.273 → 15.926 (+4.3%) | 43.6 → 43.7 (+0.1%) |

## Alternating decoder measurements

The [test runner](../tools/stage70_interleave.py) generated identical CPV-2 inputs before measurement and verified the output digest after each call. Two warmups precede 32 pairs per case, balanced in blocks of AB BA BA AB. The two [C++ workers](../tools/stage70_interleave.cpp) are built independently against the two versions. Times exclude the file system and display. The last column counts individual pairs with lower elapsed time for 1.7.2.

[Windows](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181456) · [Measurements](stage77-interleave.json)

| Host and input | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| Windows AMD64 GIF | 2.032 → 2.063 (+1.55%) | 2.194 → 2.325 (+5.94%) | 12 |
| Windows AMD64 WebP | 9.796 → 9.746 (-0.50%) | 10.328 → 12.637 (+22.36%) | 13 |
| Windows AMD64 APNG | 24.969 → 25.263 (+1.18%) | 32.141 → 32.512 (+1.16%) | 9 |
| Windows ARM64 GIF | 1.558 → 1.505 (-3.39%) | 1.772 → 1.669 (-5.83%) | 26 |
| Windows ARM64 WebP | 5.586 → 5.580 (-0.11%) | 7.097 → 7.420 (+4.55%) | 15 |
| Windows ARM64 APNG | 24.336 → 22.762 (-6.47%) | 30.606 → 28.754 (-6.05%) | 28 |

[Apple silicon](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53006421931) · [Measurements](stage77-applepairs.json). The summary rows use the geometric mean of 3 photo, 10 thumbnail or 3 animation case medians. Only the individual cases have a p95.

| Host and task | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| macOS 15 GIF animation | 1.318 → 1.281 (-2.79%) | 1.962 → 1.963 (+0.06%) | 17 |
| macOS 15 Animated WebP animation | 9.095 → 9.006 (-0.98%) | 11.122 → 12.228 (+9.95%) | 16 |
| macOS 15 APNG animation | 24.771 → 25.534 (+3.08%) | 54.193 → 39.738 (-26.67%) | 15 |
| macOS 15 JPEG XL thumbnail | 21.528 → 21.688 (+0.74%) | 32.701 → 33.069 (+1.13%) | 16 |
| macOS 15 all animation cases | 6.672 → 6.654 (-0.26%) | — | — |
| macOS 15 all photo cases | 57.035 → 59.622 (+4.53%) | — | — |
| macOS 15 all thumbnail cases | 12.590 → 12.313 (-2.21%) | — | — |
| macOS 26 GIF animation | 1.062 → 1.299 (+22.27%) | 1.752 → 2.176 (+24.23%) | 10 |
| macOS 26 Animated WebP animation | 4.878 → 5.235 (+7.31%) | 6.918 → 7.399 (+6.94%) | 11 |
| macOS 26 APNG animation | 23.031 → 22.449 (-2.53%) | 39.929 → 41.265 (+3.35%) | 16 |
| macOS 26 JPEG XL thumbnail | 23.412 → 21.188 (-9.50%) | 32.029 → 32.232 (+0.63%) | 25 |
| macOS 26 all animation cases | 4.924 → 5.344 (+8.55%) | — | — |
| macOS 26 all photo cases | 58.941 → 60.265 (+2.24%) | — | — |
| macOS 26 all thumbnail cases | 12.311 → 12.080 (-1.88%) | — | — |

## CPV-2 Standard

Two independent runs of each version used the order 1.7.1, 1.7.2, 1.7.2, 1.7.1 on each hosted system. These score changes use arithmetic means of the reported scores. The last column is mean peak resident memory during the benchmark, including generation. [Scores and instruction selection](stage77-scores.csv) · [All 28 cases per system including GPix/s and p95](stage77-performance.csv). The per-file, streaming and fixed-input measurements answer different questions. Hosted hardware load and scheduling can affect small changes.

| Host | Reported CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 7763 64-Core Processor | +1.56% | -0.04% | -1.79% | +1.06% | 538.2 → 538.6 (+0.07%) |
| Windows ARM64 | Cobalt 100 | -0.07% | -0.33% | +8.86% | +0.76% | 543.4 → 544.2 (+0.16%) |
| macOS 15 arm64 | Apple M1 (Virtual) | +7.98% | -13.38% | -17.11% | +2.71% | 809.9 → 810.9 (+0.13%) |
| macOS 26 arm64 | Apple M1 (Virtual) | +3.07% | -3.36% | +4.74% | +2.55% | 904.1 → 903.9 (-0.02%) |

## Regression and release checks

| System | CTest passes | Run |
| --- | ---: | --- |
| Windows x64 (AMD64) | 229 | [Log](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181587) |
| Windows ARM64 | 229 | [Log](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181587) |
| macOS 15 arm64 | 225 | [Log](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181593) |
| Linux x64 | 223 | [Log](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181587) |
| Linux ARM64 | 223 | [Log](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181587) |
| macOS 26 arm64 | 225 | [Log](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181550) |

All **1,354 test executions** in the six CTest reports passed without skips. Linux provides extra regression coverage. The shipping targets are the two Windows architectures and Apple silicon.

* [Windows ARM64 checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53005523895), the [Windows AMD64 repeat](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53007730661) and the [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53005034033) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53007315052) checks replayed all 41 previous refusals and two additional CgBI originals including the independent dense TIFF comparisons on each target. [Reference fingerprints](stage77-focus.json) · [Per-system results](stage77-systems.json).
* The [Linux replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181655) and the four target-host checks each verified 1,864 distinct animations comprising 112,439 frames. The collection contains 681 GIFs, 651 animated WebPs and 532 APNGs. Frame order, playback, loop boundaries and five shell sizes are covered. All 72 files used for paired timing had matching thumbnail, frame and timing fingerprints on the four target hosts.
* The [vector runs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181625) verified 1,443 inputs and 111 SVGA timelines. Platform tests also exercised HEIF sequences, AV1, alpha, scalar comparisons, benchmarks, navigation and diagnostics. The dedicated Stage 77 raster suite passed on Linux x64 with AddressSanitizer and UndefinedBehaviorSanitizer on the TIFF, fax, LZW, PNG, inflate and inverse-transform units.
* The [compatibility run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181562) reproduced 2,410 expected results directly, with 240 more after length and SHA-256 verification and a local native replay. **2,650 of 2,736** reference outcomes matched, including expected refusals and partial images. The same 86 RAW files were unavailable as in 1.7.1. The raw.pixls.us server returned HTTP 503. We excluded 55 DNG, 15 CR3, 4 NEF, 3 ORF, 3 RW2, 2 ARW, 2 RAF, 1 CR2 and 1 PEF from pass counts. [Recheck ledger](stage77-public-rechecks.csv).
* The [inventory](stage76-inventory.json) still has 259 registered extensions. Individual format limits outside this change remain in effect. The [Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181559) and both Apple jobs built the independent kits. Additional measurements used separate test-only commits with the same production code.
* [Package qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53008437622) used the same installer hashes as publication. Windows installed 1.7.1, upgraded to 1.7.2, verified the extracted viewer, thumbnail DLL and small uninstaller, removed them, then repeated a clean installation and removal with thumbnails disabled. Both Mac jobs used the macOS 15 package, checked application and extension versions after upgrade, then removed the bundle and receipt. [Lifecycle checks](stage77-lifecycle.json).
* Windows installers lack Authenticode signatures. The Mac application uses an ad hoc signature without Developer ID or Apple notarization. Hosted ARM64 tests do not establish physical Snapdragon or Mac frame deadlines, Finder scheduling, energy consumption or panel colour accuracy.

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.7.1 and B is 1.7.2. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage77-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181593)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 14.863 → 15.054 (+1.3%) | 14.832 → 14.726 (-0.7%) | 18.826 → 20.858 (+10.8%) | 7 |
| PNG | 31.122 → 34.875 (+12.1%) | 31.557 → 33.089 (+4.9%) | 39.153 → 45.701 (+16.7%) | 2 |
| WebP | 79.133 → 85.727 (+8.3%) | 78.415 → 80.964 (+3.3%) | 86.715 → 104.749 (+20.8%) | 2 |
| HEIC | 67.892 → 67.746 (-0.2%) | 66.385 → 71.746 (+8.1%) | 91.513 → 94.514 (+3.3%) | 4 |
| AVIF | 84.714 → 88.625 (+4.6%) | 85.287 → 86.843 (+1.8%) | 106.185 → 104.915 (-1.2%) | 4 |
| JPEG XL | 24.663 → 24.534 (-0.5%) | 24.481 → 23.783 (-2.9%) | 34.239 → 30.584 (-10.7%) | 7 |
| GIF | 0.190 → 0.291 (+53.1%) | 0.090 → 0.100 (+11.5%) | 0.174 → 0.510 (+192.6%) | 2 |
| Animated WebP | 2.604 → 2.514 (-3.5%) | 2.549 → 2.586 (+1.4%) | 3.444 → 3.108 (-9.8%) | 2 |
| APNG | 4.817 → 4.978 (+3.3%) | 4.915 → 4.906 (-0.2%) | 7.989 → 6.689 (-16.3%) | 5 |
| BMP | 4.939 → 4.768 (-3.5%) | 4.504 → 4.637 (+2.9%) | 6.684 → 6.268 (-6.2%) | 4 |
| **Geometric mean** | 11.983 → 12.766 (+6.5%) | 10.992 → 11.315 (+2.9%) | 15.253 → 16.996 (+11.4%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181550)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 14.884 → 15.002 (+0.8%) | 14.733 → 14.689 (-0.3%) | 17.994 → 17.775 (-1.2%) | 6 |
| PNG | 32.335 → 31.553 (-2.4%) | 32.047 → 31.418 (-2.0%) | 38.936 → 41.097 (+5.5%) | 6 |
| WebP | 68.595 → 68.326 (-0.4%) | 65.449 → 65.167 (-0.4%) | 76.563 → 73.623 (-3.8%) | 5 |
| HEIC | 56.494 → 56.879 (+0.7%) | 48.971 → 48.544 (-0.9%) | 63.660 → 61.793 (-2.9%) | 6 |
| AVIF | 81.698 → 80.961 (-0.9%) | 77.044 → 76.953 (-0.1%) | 83.000 → 87.513 (+5.4%) | 5 |
| JPEG XL | 16.582 → 15.625 (-5.8%) | 15.751 → 15.033 (-4.6%) | 19.828 → 18.866 (-4.8%) | 5 |
| GIF | 0.148 → 0.152 (+2.9%) | 0.097 → 0.092 (-5.4%) | 0.113 → 0.104 (-8.6%) | 8 |
| Animated WebP | 1.417 → 1.404 (-0.9%) | 1.181 → 1.214 (+2.8%) | 1.461 → 1.467 (+0.4%) | 4 |
| APNG | 4.031 → 4.100 (+1.7%) | 3.922 → 4.028 (+2.7%) | 4.161 → 4.562 (+9.6%) | 2 |
| BMP | 3.202 → 3.145 (-1.8%) | 3.081 → 3.089 (+0.3%) | 4.316 → 3.591 (-16.8%) | 4 |
| **Geometric mean** | 9.626 → 9.565 (-0.6%) | 8.720 → 8.648 (-0.8%) | 10.528 → 10.318 (-2.0%) | |

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in balanced process order. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage77-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181593) | GIF | 2.081 → 2.177 (+4.6%) | 5.455 → 2.682 (-50.8%) | 0.038 → 0.032 (-15.9%) | 3 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181593) | WebP | 9.962 → 9.732 (-2.3%) | 14.358 → 13.081 (-8.9%) | 5.842 → 5.699 (-2.5%) | 3 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181593) | APNG | 26.089 → 25.256 (-3.2%) | 33.156 → 35.815 (+8.0%) | 5.686 → 5.624 (-1.1%) | 5 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181550) | GIF | 0.831 → 0.706 (-15.0%) | 0.990 → 0.971 (-1.9%) | 0.037 → 0.033 (-11.7%) | 5 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181550) | WebP | 6.088 → 5.644 (-7.3%) | 10.668 → 8.038 (-24.7%) | 3.057 → 2.824 (-7.6%) | 6 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53003181550) | APNG | 21.978 → 19.020 (-13.5%) | 28.846 → 30.771 (+6.7%) | 2.933 → 2.873 (-2.1%) | 5 |

## Viewer launch and focused timing

The [launch test](../tools/stage25_startup.py) opens the same generated 1920 × 1080 BMP in a fresh viewer process each time. Each job records the first launch of 1.7.1 and 1.7.2, then alternates them in five blocks of old, new, new, old. Windows measures the time to the window title containing the file name. The macOS measurement includes the full application self-test and exit. These are different operations. Compare versions only within a row. The first invocation can benefit from filesystem caching and is a single observation. [All launches](stage77-startup.json) are in milliseconds.

| Host | First, ms | Subsequent median, ms | Subsequent maximum, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 78.76 → 77.97 (-1.00%) | 79.37 → 78.36 (-1.27%) | 87.62 → 86.97 (-0.75%) |
| Windows ARM64 | 65.69 → 57.57 (-12.35%) | 55.16 → 54.77 (-0.70%) | 63.43 → 57.38 (-9.55%) |
| macOS 15 arm64 | 634.03 → 318.37 (-49.79%) | 195.81 → 163.19 (-16.66%) | 454.96 → 224.49 (-50.66%) |
| macOS 26 arm64 | 478.90 → 336.70 (-29.69%) | 370.59 → 295.46 (-20.27%) | 696.64 → 640.61 (-8.04%) |

The [focused decoder test](../tests/stage33_focus.cpp) ran twice per build. Each entry is the mean of the two process medians in milliseconds. Each workload produced one fingerprint across versions and architectures. [Inputs and fingerprints](stage77-repeat.json) accompany the table.

| Host | PNG thumbnail | HEIC thumbnail | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 51.064 → 51.202 (+0.27%) | 121.359 → 122.770 (+1.16%) | 2.399 → 2.430 (+1.33%) | 10.555 → 10.289 (-2.51%) | 26.673 → 28.245 (+5.89%) |
| Windows ARM64 | 64.070 → 62.348 (-2.69%) | 102.945 → 103.306 (+0.35%) | 1.594 → 1.522 (-4.49%) | 5.298 → 5.323 (+0.48%) | 24.511 → 23.151 (-5.55%) |
| macOS 15 arm64 | 42.846 → 33.822 (-21.06%) | 82.011 → 75.445 (-8.01%) | 1.458 → 1.340 (-8.05%) | 8.973 → 8.590 (-4.27%) | 24.645 → 24.237 (-1.66%) |
| macOS 26 arm64 | 34.505 → 35.211 (+2.05%) | 57.979 → 58.874 (+1.54%) | 0.776 → 0.767 (-1.11%) | 3.628 → 3.458 (-4.67%) | 20.311 → 16.223 (-20.13%) |

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.7.2) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53011042661)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.7.1 and skipped the update from 1.7.2.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.7.2-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.2/ClassicPhotoViewer-1.7.2-Windows-ARM64-source.zip) | 1944756 | `7a0dc268fc94d046fe8824cf52ae626e6833971ac3078a652384741ac5d7caef` |
| [ClassicPhotoViewer-1.7.2-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.2/ClassicPhotoViewer-1.7.2-Windows-x64-AMD64-source.zip) | 1946402 | `47e14f88fd3f4f45398be8bd9c0bb92e183ceef3fa1d90c9edc1fb41eaf7cf5f` |
| [ClassicPhotoViewer-1.7.2-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.2/ClassicPhotoViewer-1.7.2-macOS-Apple-silicon-arm64-source.zip) | 1799944 | `0a3952ca8dc56037157a63fef1efb04eb48ec50d7e71a4f0d75db9260658618e` |
| [ClassicPhotoViewer-1.7.2-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.2/ClassicPhotoViewer-1.7.2-macOS-Apple-silicon-arm64.pkg) | 6217578 | `85e96c0f6a0019fe80b623867374b750680f4a264541ed58fe0d36562b9dff0e` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.2/ClassicPhotoViewerSetup-arm64.exe) | 13684736 | `050ec32b5fd566aab3b7a1611dae30cb98225d73b471eeed451ba5edf6779386` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.2/ClassicPhotoViewerSetup.exe) | 14380544 | `aa60ef60e99fd186ce7c64ea330351dae9de63858ad18aad37a65ea2eb96649b` |
