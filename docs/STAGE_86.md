# Stage 86 · Classic Photo Viewer UI 1.8.1

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.8.1) · [Plan for stages 86–95](ROADMAP_AFTER_1.8.0.md) · [Code under test](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/43e4bf39a676b80173fc1adc642df074f9de18a80cc02c0d889a38efc7b722fd) · [1.8.0 baseline](STAGE_85.md)

All comparisons read **1.8.0 → 1.8.1**. Lower time and peak memory are better. Higher benchmark scores and GPix/s are better. Both Apple hosts were virtual Apple silicon runners. The measurements describe these runs. File caches, runner load and CPU frequency can vary.

## First display of JPEG files

| Apple host | 100 JPEGs, ms | Faster files | 10 large JPEGs, ms | Faster large files |
| --- | ---: | ---: | ---: | ---: |
| macOS 26 | 5.320 → 5.005 (-5.91%) | 69/100 | 165.610 → 165.982 (+0.22%) | 4/10 |
| macOS 15 | 4.003 → 3.720 (-7.05%) | 85/100 | 131.803 → 126.876 (-3.74%) | 5/10 |

Each entry covers file access and decoding through selection of the first image. The timer excludes process startup and display refresh. The same original files ran on both versions. All 110 JPEGs on each Mac produced matching dimensions and pixel fingerprints at full resolution. The earlier [prototype run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169233958) is excluded from all comparisons below.

On macOS 26.7.3, ordinary JPEGs took 5.91% less time. The [independent replay](stage86-apple-jpeg.csv) measured 7.23% less time for the same files and 4.32% less for 100 other JPEGs from camera sites. The ten largest files varied between runs (+0.22% and −4.77%). Tail latency also varied. The 95th percentile across the 100 ordinary file medians went from 23.326 to 26.887 ms in the first session and from 22.100 to 21.822 ms in the repeat. Neither test guarantees faster opening for every image.

The 256 px thumbnail time on ten large JPEGs was close to 1.8.0 on Windows and macOS 26 and decreased 5.87% on macOS 15. The aggregate CPV-2 thumbnail score fell 1.67% on macOS 26, 0.63% on macOS 15 and 1.93% on Windows ARM64. Overall CPV-2 moved +2.36% on Windows AMD64, −0.69% on Windows ARM64 and +3.01% on macOS 15. It was nearly flat on macOS 26. Neither Windows host showed faster initial folder enumeration. Subsequent path selection on Apple silicon took a few more microseconds. See the tables below for the other workloads, including slower cases.

In a separate [Quick Look test](stage86-first.json) on 40 HEIC, JPEG XL, WebP and APNG files, the typical first thumbnail took 0.22% less time on macOS 26. The pooled p95 increased from 346 to 450 ms (+29.78%). The macOS 15 p95 also increased (+5.31%). On macOS 26, rank 304 of 320 moved from a JPEG XL sample (digest prefix `69d2f3773`) to a HEIC sample (`7d677d740`). Their individual medians changed by −0.61% and −0.33%. Taking one median per file instead gives a p95 of 324.950 → 324.559 ms. The pooled result is sensitive to the boundary between these two files.

## Changes in the native C++23 code

* The Apple silicon JPEG decoder reuses even and odd frequency terms for dense 8 × 8 transforms. It checks the platform cosine basis, retains double precision and repeats the ordered transform for extreme coefficients or values near a rounding boundary. The [test](../tests/stage86_tests.cpp) compares 16,384 blocks against the scalar transform, including half-integer results and large coefficients.
* The shared sequential JPEG reader uses its existing prefix table to identify longer amplitudes when the code fits in the lookahead. Insufficient bits retain the original decoding path. Eligible medium images can place luma in the destination rows before colour expansion. Seekable JPEG thumbnail streams avoid an intermediate copy. Cancellation, short reads and advertised length changes have regression tests.
* Windows validates the previous folder position before reusing it. Apple silicon can match a filename suffix without widening it and reuse regular-file status during a scan. The [folder checks](stage86-folders.json) include renames, insertion and wraparound.
* The diagnostic tool reports thumbnail dimensions, a fixed source category, reduced JPEG scale, saved composites and input read time when available. It omits filenames, paths, image content and embedded metadata. The release retains 259 registered extensions and 258 eligible for thumbnails. It adds no new format claims.

## Quality and memory checks

The [native full-image probe](../tools/stage86_jpeg.cpp) compared the geometry, reduction, recovery status and every BGRA byte across 1.8.0, 1.8.1 and the 1.8.1 scalar policy on Linux AMD64. [All 200 originals](stage86-full.csv) matched, including one partially recoverable file. All used a scale denominator of one. The [1,000 thumbnail results](stage86-jpeg.csv) at 96, 128, 256, 512 and 1,024 px also matched byte for byte in all three runs. The five-size digests equal the [1.8.0 record](stage85-jpeg.csv).

The [memory sample](stage86-jpeg-memory.csv) includes all seven complete images from that set with 1,048,576 to 4,194,303 output pixels. Four fresh processes per version used the order ABBA BAAB, with A denoting 1.8.0. Linux VmHWM was read while the worker wrote its output, after decoding. All output hashes were rechecked. The median change across the seven per-file peak medians was -14.10%, ranging from -15.03% to +1.14%. Storage reuse saves one byte per pixel when the layout permits. This small sample cannot establish a general memory reduction for the application.

## Regression

| System | Passed / registered |
| --- | ---: |
| [Windows x64 (AMD64)](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727339) | 237 / 237 |
| [Windows ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727339) | 237 / 237 |
| [macOS 15 arm64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727302) | 233 / 233 |
| [Linux x64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727339) | 231 / 231 |
| [Linux ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727339) | 231 / 231 |
| [macOS 26 arm64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727312) | 233 / 233 |

**1,402 test executions**, with zero failures or skips. The count includes platform repeats. The [instrumented runs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727301) passed another 18 cases on each Linux architecture with AddressSanitizer and UndefinedBehaviorSanitizer. The Windows jobs exercise the diagnostic UI, CPV-3, 21 HEIF sequences, AV1 references, alpha and thumbnail sizes.

* [Public compatibility](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727396). The first pass matched 2,422 of 2,736 records. Of 314 unavailable sources, a [second pass](stage86-public-rechecks.csv) recovered 229 verified originals. In total 2,651 expected results matched, including intentional refusals and partial images. The same 85 RAW inputs missing in 1.8.0 remained unavailable. No previously verified file was lost.
* [Animation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727342). Each of the four Windows and macOS test systems verified 681 GIF, 651 WebP and 532 APNG files, 112,439 frames per host and five thumbnail sizes. The [Windows verification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727351) and both Apple jobs also cover the focused image and crop cases. [Per-host totals and controls](stage86-systems.json).
* [Vectors and other codecs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727340). All 1,443 indexed cases and 111 SVGA cases matched. The [78 negative controls](stage86-research.csv) for Rive, SAI, VVC, ECW and MrSID remain unsupported. Both versions declined them.
* [Camera comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727333). The [49 timed originals](stage86-camera-comparison.csv) were verified on all four hosts. The [additional set](stage86-additional.csv) contains 57 other files with matching images and thumbnails in the comparison builds and the scalar control.

The [sensor inventory](stage86-sensors.csv) covers 530 camera records. **522 records** (521 distinct inputs in 13 formats) matched the sensor reference and produced identical full-image and 256 px thumbnail fingerprints in 1.8.0 and 1.8.1. These include 103 DNGs. The 8 unavailable sources remain unverified. The original host returned HTTP 503 for seven DNG files and one PEF. This inventory overlaps the timed and public sets.

Files were checked by length and SHA-256 against the [original inventory](stage80-sensors.csv). The native probe recorded SHA-256 of unpacked samples against the stored sensor reference. Separate display checks compared dimensions, thumbnail source and rolling pixel digests. These checks used offline captures and a 230-record [supplementary replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727357) with the [same two camera probes](../tools/stage82_sensors.py). They test consistency on available inputs.

The [technical image replay](stage86-planes.csv) covered 1,444 inputs, including 106 ND2 files. The decoder rendered all indexed planes on 1,226 inputs. Among the others, 26 had no pixel data and 192 did not render. These outcomes are unchanged. The 30,531 rendered planes and their full and scaled fingerprints matched the stored [1.8.0 run](stage85-planes.csv). The [separate stream replay](stage86-stream.csv) matched the [prior records](stage85-stream.csv) on 1,443 inputs. This includes 105 GeoTIFFs also compared against a freshly built 1.8.0.

## Photo and thumbnail timings

| Host | Large JPEG decode, ms | Large JPEG 256 px, ms | RAW image, ms | RAW 256 px, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 191.557 → 186.930 (-2.42%) | 42.842 → 42.923 (+0.19%) | 248.241 → 250.872 (+1.06%) | 15.996 → 16.046 (+0.31%) |
| Windows ARM64 | 176.086 → 175.851 (-0.13%) | 29.928 → 29.973 (+0.15%) | 156.606 → 157.428 (+0.52%) | 13.294 → 13.259 (-0.26%) |
| macOS 15 arm64 | 149.479 → 141.466 (-5.36%) | 45.639 → 42.959 (-5.87%) | 189.633 → 184.397 (-2.76%) | 10.662 → 10.770 (+1.01%) |
| macOS 26 arm64 | 95.609 → 92.408 (-3.35%) | 33.351 → 33.368 (+0.05%) | 251.762 → 258.678 (+2.75%) | 13.439 → 13.405 (-0.25%) |

The table uses geometric means of per-file medians. JPEG decoding here starts with compressed bytes in memory, whereas the first-display test starts with the file. RAW image timing covers 49 full views. The thumbnail column can include the camera's own embedded preview.

### First display with public originals

The [Apple replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727350) used separate processes for every request. Timing starts inside the [native helper](../tools/stage72_open.cpp) just before the viewer opens the file and ends when it has selected the first image. This includes reads and decoding. Process startup, hashing and display refresh are excluded. The OS file cache was left intact. Dimensions, the preview flag and a digest over all pixel bytes must match in both versions on the same host.

The [selection script](../tools/stage72_original.py) took the ten largest eligible files by byte length for each of six formats from the compatibility list. It timed eight alternating pairs per file. The second panel uses 100 JPEG, 100 PNG and 100 WebP originals from the existing holdout, with four alternating pairs per file. Both panels were fixed before timing. Rows show geometric means of file medians. A preview counts as a first image only. Downloads that failed digest or size verification cannot contribute to timings. [File-level comparisons](stage86-open.csv) identify each input and its outcome.

The two panels contain 360 distinct files. On both systems 358 opened with matching full-frame fingerprints, with no initial previews. The other two have expected partial results in the [compatibility updates](../tests/compatibility_updates.json). Both versions returned a partial image for tiger_3layer_3res_layer1.png and lossless_color_transform.webp, so both files are excluded from the timings. The WebP is three bytes shorter than the length recorded in its RIFF header.

| Apple host | Panel | File type | Timed / selected | Initial previews | First display, ms | Faster |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| 15.8.3 | large | JPG | 10/10 | 0 | 131.803 → 126.876 (-3.74%) | 5 |
| 15.8.3 | large | PNG | 9/10 | 0 | 10.092 → 10.076 (-0.16%) | 5 |
| 15.8.3 | large | WEBP | 9/10 | 0 | 9.643 → 9.581 (-0.65%) | 6 |
| 15.8.3 | large | HEIC | 10/10 | 0 | 668.617 → 690.755 (+3.31%) | 3 |
| 15.8.3 | large | AVIF | 10/10 | 0 | 269.431 → 273.955 (+1.68%) | 3 |
| 15.8.3 | large | JXL | 10/10 | 0 | 185.660 → 187.865 (+1.19%) | 3 |
| 15.8.3 | large | ALL | 58/60 | 0 | 93.610 → 93.863 (+0.27%) | 25 |
| 15.8.3 | original | JPEG | 100/100 | 0 | 4.003 → 3.720 (-7.05%) | 85 |
| 15.8.3 | original | PNG | 100/100 | 0 | 1.661 → 1.657 (-0.22%) | 52 |
| 15.8.3 | original | WEBP | 100/100 | 0 | 4.720 → 4.730 (+0.21%) | 44 |
| 15.8.3 | original | ALL | 300/300 | 0 | 3.154 → 3.078 (-2.41%) | 181 |
| 26.7.3 | large | JPG | 10/10 | 0 | 165.610 → 165.982 (+0.22%) | 4 |
| 26.7.3 | large | PNG | 9/10 | 0 | 13.220 → 13.152 (-0.51%) | 3 |
| 26.7.3 | large | WEBP | 9/10 | 0 | 9.754 → 9.757 (+0.02%) | 3 |
| 26.7.3 | large | HEIC | 10/10 | 0 | 822.820 → 805.300 (-2.13%) | 5 |
| 26.7.3 | large | AVIF | 10/10 | 0 | 317.439 → 317.191 (-0.08%) | 5 |
| 26.7.3 | large | JXL | 10/10 | 0 | 212.778 → 212.841 (+0.03%) | 7 |
| 26.7.3 | large | ALL | 58/60 | 0 | 111.022 → 110.560 (-0.42%) | 27 |
| 26.7.3 | original | JPEG | 100/100 | 0 | 5.320 → 5.005 (-5.91%) | 69 |
| 26.7.3 | original | PNG | 100/100 | 0 | 2.166 → 2.148 (-0.84%) | 53 |
| 26.7.3 | original | WEBP | 100/100 | 0 | 5.620 → 5.558 (-1.11%) | 48 |
| 26.7.3 | original | ALL | 300/300 | 0 | 4.016 → 3.909 (-2.65%) | 170 |

### Independent JPEG replay on macOS 26.7.3

A [second job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53174761187) repeated the first-display measurement with the same production code and more pairs. It covered the original 100 ordinary JPEG files and a separate set of 100 JPEGs from camera sites. The ten largest JPEGs are part of the camera set. They are shown separately to compare with the original run. We kept the two jobs separate. The p95 column is the nearest-rank 95th percentile across file medians. [Results and fingerprints](stage86-apple-jpeg.csv).

| JPEG set | Timed | Paired trials per file | Time, ms | p95 of file medians, ms | Faster files |
| --- | ---: | ---: | ---: | ---: | ---: |
| Original | 100/100 | 12 | 5.432 → 5.040 (-7.23%) | 22.100 → 21.822 (-1.26%) | 71 |
| Camera | 100/100 | 8 | 114.952 → 109.988 (-4.32%) | 162.090 → 153.552 (-5.27%) | 74 |
| Large | 10/10 | 8 | 151.007 → 143.809 (-4.77%) | 171.408 → 165.085 (-3.69%) | 7 |

### Large JPEG and PNG buffers

The [four-host comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727314) uses the same 20 large JPEG and PNG originals. The [native probe](../tools/stage84_photos.cpp) decodes bytes in memory, checks the full image and separately measures a 256 px thumbnail from the source bytes. The time excludes disk I/O, process startup and fingerprinting. Results are geometric means of per-file medians from eight alternating pairs per input. Complete inputs must agree in both versions and with the scalar control on all four hosts. Cases with no complete result in either build are excluded. See the [measurements and pixel fingerprints](stage86-photo-codecs.csv). These are separate tests from first display.

| Host | Format | Complete | Decode, ms | 256 px thumbnail, ms |
| --- | --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | JPG | 10/10 | 191.557 → 186.930 (-2.42%) | 42.842 → 42.923 (+0.19%) |
| Windows x64 (AMD64) | PNG | 9/10 | 14.739 → 14.581 (-1.08%) | 14.080 → 14.122 (+0.29%) |
| Windows ARM64 | JPG | 10/10 | 176.086 → 175.851 (-0.13%) | 29.928 → 29.973 (+0.15%) |
| Windows ARM64 | PNG | 9/10 | 12.255 → 12.286 (+0.25%) | 11.630 → 11.652 (+0.19%) |
| macOS 15 arm64 | JPG | 10/10 | 149.479 → 141.466 (-5.36%) | 45.639 → 42.959 (-5.87%) |
| macOS 15 arm64 | PNG | 9/10 | 12.025 → 11.532 (-4.10%) | 11.451 → 11.717 (+2.32%) |
| macOS 26 arm64 | JPG | 10/10 | 95.609 → 92.408 (-3.35%) | 33.351 → 33.368 (+0.05%) |
| macOS 26 arm64 | PNG | 9/10 | 9.694 → 9.628 (-0.68%) | 9.266 → 9.479 (+2.29%) |

## Long sessions and folder navigation

The [native session test](../tests/stage85_tests.cpp) alternated 5,000 full opens and 5,000 thumbnails of JPEG, GIF, PNG and BMP images with 100 invalid requests. It compared dimensions and pixels across five thumbnail sizes. The [folder test](../tools/stage85_folder.cpp) created 10,000 supported names, 1,000 unrelated files and 100 directories with image suffixes. It checked both neighbours in both directions, wraparound, insertion and renaming.

The [navigation job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727299) ran 1.8.0, 1.8.1, 1.8.1, 1.8.0 on each runner. The paired columns give the medians of two first selections and 80 subsequent selections per version. The longer 1.8.1 session adds 10,000 selections after the initial 41. Times include selecting the next two paths. They exclude image loading. [Measurements](stage86-folders.json)

| Host | First selection, ms | Subsequent selections, ms | 1.8.1 long session median / p95, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 5.46885 → 7.02510 | 0.00100 → 0.00100 | 0.00090 / 0.00100 |
| Windows ARM64 | 4.88155 → 5.15700 | 0.00100 → 0.00100 | 0.00080 / 0.00090 |
| macOS 15 arm64 | 22.76495 → 23.20665 | 0.02965 → 0.03946 | 0.04602 / 0.07321 |
| macOS 26 arm64 | 18.54275 → 17.58660 | 0.02796 → 0.03225 | 0.04169 / 0.08204 |

On Apple silicon the viewer keeps one directory list for at most five seconds with a limit of 32,768 filenames and 1 MiB of name bytes. The first lookup still enumerates the directory. A file system event, directory identity change or expiry invalidates the list. Oversize or unwatched directories use the original bounded scan. The viewer avoids caching folders containing supported symbolic links.

## CPV-2

| Host | CPU reported by worker | Photo score | Thumbnail score | Animation score | Overall score | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V74 80-Core Processor | 24143.2 → 24783.6 (+2.65%) | 43892.6 → 44197.2 (+0.69%) | 159857.0 → 162643.1 (+1.74%) | 30963.1 → 31693.2 (+2.36%) | 538.3 → 538.7 (+0.07%) |
| Windows ARM64 | Cobalt 100 | 28130.8 → 27995.8 (-0.48%) | 40423.0 → 39641.9 (-1.93%) | 204118.0 → 201815.7 (-1.13%) | 35562.9 → 35317.1 (-0.69%) | 543.0 → 542.7 (-0.05%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 41746.8 → 43333.5 (+3.80%) | 63339.2 → 62942.9 (-0.63%) | 221516.4 → 222271.4 (+0.34%) | 51422.6 → 52971.2 (+3.01%) | 809.1 → 812.8 (+0.46%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 62191.6 → 62335.1 (+0.23%) | 73369.1 → 72141.2 (-1.67%) | 331968.4 → 331246.0 (-0.22%) | 74748.4 → 74747.9 (-0.00%) | 884.2 → 903.9 (+2.23%) |

The [observed scores](stage86-scores.csv) average two runs per version in ABBA order. The [28 individual workloads](stage86-performance.csv) include GPix/s, mean median and mean p95 times. The scalar run checks dispatch separately. CPV-2 remains the default, with CPV-3 optional. No benchmark definition, scoring rule or instruction label changed.

## Viewer launch and focused timing

The [launch test](../tools/stage25_startup.py) opens the same generated 1920 × 1080 BMP in a fresh viewer process each time. Each job records the first launch of 1.8.0 and 1.8.1, then alternates them in five blocks of old, new, new, old. Windows measures the time to the window title containing the file name. The macOS measurement includes the full application self-test and exit. These are different operations. Compare versions only within a row. The first invocation can benefit from filesystem caching and is a single observation. [All launches](stage86-startup.json) are in milliseconds.

| Host | First, ms | Subsequent median, ms | Subsequent maximum, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 59.71 → 64.31 (+7.72%) | 59.73 → 58.02 (-2.86%) | 65.10 → 62.57 (-3.90%) |
| Windows ARM64 | 65.96 → 74.26 (+12.59%) | 55.07 → 56.69 (+2.93%) | 58.22 → 66.11 (+13.55%) |
| macOS 15 arm64 | 568.19 → 430.67 (-24.20%) | 182.37 → 161.23 (-11.59%) | 252.80 → 222.09 (-12.15%) |
| macOS 26 arm64 | 365.46 → 259.20 (-29.07%) | 272.32 → 246.30 (-9.56%) | 635.75 → 558.06 (-12.22%) |

The [focused decoder test](../tests/stage33_focus.cpp) ran twice per build. Each entry is the mean of the two process medians in milliseconds. Each workload produced one fingerprint across versions and architectures. [Inputs and fingerprints](stage86-repeat.json) accompany the table.

| Host | PNG thumbnail | HEIC thumbnail | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 41.222 → 41.389 (+0.40%) | 87.778 → 86.972 (-0.92%) | 1.793 → 1.860 (+3.79%) | 9.263 → 8.006 (-13.57%) | 21.455 → 21.529 (+0.35%) |
| Windows ARM64 | 62.910 → 62.683 (-0.36%) | 104.707 → 104.248 (-0.44%) | 1.582 → 1.613 (+1.97%) | 5.643 → 5.631 (-0.22%) | 22.794 → 22.860 (+0.29%) |
| macOS 15 arm64 | 33.178 → 32.515 (-2.00%) | 67.619 → 68.179 (+0.83%) | 1.209 → 1.107 (-8.47%) | 7.444 → 7.116 (-4.39%) | 17.381 → 17.761 (+2.19%) |
| macOS 26 arm64 | 31.341 → 31.897 (+1.78%) | 47.999 → 49.314 (+2.74%) | 0.620 → 0.634 (+2.24%) | 3.002 → 3.319 (+10.58%) | 13.864 → 13.964 (+0.72%) |

### WebP and JPEG XL

The lossless WebP decoder reuses signed colour coefficients across each block. It can process independent scanlines in parallel. On ARM64 it uses NEON for the green additions and for saturating JPEG XL modular channels to bytes. For compatible integer JPEG XL planes the viewer computes the final transfer value once per possible code. Matrix ICC, HDR and associated-alpha processing still follow their own paths.

The [C++ probe](../tools/stage83_transforms.cpp) uses three deterministic 1,603 × 1,001 inputs. The first two measure decoding a VP8L payload with two colour transforms and a modular JPEG XL codestream. The last one isolates conversion from decoded 12-bit planes. It excludes entropy decoding. Each comparison uses the same input and complete output digest for 32 alternating pairs after two warm-ups. The table gives the median on each system. The [raw measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727334) and [digests](stage86-transforms.csv) are independent of CPV-2.

| Host | VP8L, ms | Modular JPEG XL, ms | 12-bit JPEG XL colour only, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 5.985 → 5.943 (-0.70%) | 10.793 → 10.618 (-1.62%) | 7.371 → 7.309 (-0.85%) |
| Windows ARM64 | 2.634 → 2.590 (-1.67%) | 4.259 → 4.095 (-3.84%) | 4.017 → 4.158 (+3.53%) |
| macOS 15 arm64 | 2.373 → 2.359 (-0.60%) | 3.036 → 3.130 (+3.08%) | 3.319 → 3.315 (-0.13%) |
| macOS 26 arm64 | 2.548 → 2.497 (-1.97%) | 3.598 → 4.320 (+20.08%) | 5.400 → 5.261 (-2.58%) |

The fixed modular JPEG XL control on macOS 26 took 3.598 → 4.320 ms (+20.08%). The candidate won 7 of 32 paired trials. The public large JPEG XL first-display test changed by +0.03%. These are different operations. JPEG XL is a separate codec from JPEG. No JPEG XL code changed in this release.

## Animation timing

The [72-file test](stage86-real-motion.json) covers 24 public originals of each type. Each file used eight paired observations. Loop times exclude presentation sleeps. The separate [interleaved measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727338) cover [32 pairs](stage86-interleave.json) per workload on the same host.

| Host and input | Frames | Thumbnail, ms | First frame, ms | Loop, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 GIF | 1233 | 0.313 → 0.315 (+0.56%) | 2.682 → 2.690 (+0.31%) | 6.352 → 6.057 (-4.64%) |
| Windows AMD64 WEBP | 1267 | 4.646 → 4.620 (-0.55%) | 14.270 → 14.255 (-0.10%) | 60.547 → 60.608 (+0.10%) |
| Windows AMD64 APNG | 1692 | 0.525 → 0.531 (+1.20%) | 33.163 → 32.518 (-1.94%) | 33.626 → 32.968 (-1.96%) |
| Windows AMD64 ALL | 4192 | 0.914 → 0.917 (+0.40%) | 10.827 → 10.764 (-0.58%) | 23.472 → 22.959 (-2.19%) |
| Windows ARM64 GIF | 1233 | 0.494 → 0.494 (+0.01%) | 2.839 → 2.844 (+0.19%) | 5.284 → 5.315 (+0.60%) |
| Windows ARM64 WEBP | 1267 | 4.984 → 4.988 (+0.08%) | 12.801 → 12.838 (+0.29%) | 46.486 → 46.622 (+0.29%) |
| Windows ARM64 APNG | 1692 | 0.869 → 0.848 (-2.37%) | 42.281 → 42.296 (+0.04%) | 43.094 → 43.102 (+0.02%) |
| Windows ARM64 ALL | 4192 | 1.289 → 1.279 (-0.77%) | 11.539 → 11.559 (+0.17%) | 21.957 → 22.023 (+0.30%) |
| macOS 15 GIF | 1233 | 0.239 → 0.234 (-1.88%) | 1.223 → 1.203 (-1.63%) | 3.965 → 3.932 (-0.84%) |
| macOS 15 WEBP | 1267 | 2.894 → 2.873 (-0.72%) | 9.240 → 9.252 (+0.13%) | 40.422 → 40.400 (-0.05%) |
| macOS 15 APNG | 1692 | 0.595 → 0.556 (-6.46%) | 34.378 → 34.323 (-0.16%) | 34.861 → 34.802 (-0.17%) |
| macOS 15 ALL | 4192 | 0.743 → 0.721 (-3.05%) | 7.297 → 7.256 (-0.56%) | 17.745 → 17.682 (-0.36%) |
| macOS 26 GIF | 1233 | 0.206 → 0.206 (-0.26%) | 0.985 → 0.982 (-0.31%) | 3.809 → 3.804 (-0.14%) |
| macOS 26 WEBP | 1267 | 2.276 → 2.278 (+0.08%) | 7.747 → 7.780 (+0.43%) | 32.772 → 32.657 (-0.35%) |
| macOS 26 APNG | 1692 | 0.526 → 0.528 (+0.33%) | 34.723 → 34.738 (+0.04%) | 35.204 → 35.217 (+0.04%) |
| macOS 26 ALL | 4192 | 0.628 → 0.628 (+0.05%) | 6.424 → 6.427 (+0.06%) | 16.380 → 16.355 (-0.15%) |

| Host and input | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| Windows AMD64 GIF | 1.394 → 1.363 (-2.22%) | 1.523 → 1.619 (+6.31%) | 15 |
| Windows AMD64 WebP | 7.170 → 7.263 (+1.30%) | 10.371 → 8.940 (-13.80%) | 14 |
| Windows AMD64 APNG | 17.379 → 17.542 (+0.94%) | 24.019 → 24.585 (+2.36%) | 15 |
| Windows ARM64 GIF | 1.569 → 1.592 (+1.48%) | 1.617 → 1.636 (+1.16%) | 8 |
| Windows ARM64 WebP | 5.588 → 5.621 (+0.58%) | 7.121 → 7.259 (+1.93%) | 11 |
| Windows ARM64 APNG | 22.762 → 22.773 (+0.05%) | 25.662 → 28.927 (+12.72%) | 14 |

## Apple file provider and viewer on original files

The [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727302) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727312) jobs launched a fresh native helper for each input, build and trial in balanced order. The [probe](../tools/stage76_mac.cpp) calls the same file provider as the Quick Look extension. It times 256 px, an immediate repeat, then 96, 128, 512 and 1,024 px. File reads are included. The operating system file cache was not flushed. Finder, extension start-up and physical scanout are outside these numbers. Each animation then goes through the viewer with native row packing. Timing includes preparing and advancing one entire loop, excluding scheduled sleeps and verification. All six thumbnails and every displayed frame and delay contribute to the digest.

The [input selector](../tools/stage76_mac.py) checks lengths and SHA-256 on the 40 public inputs. The table uses geometric means of four-trial per-file medians in ms. The p95 column pools all first requests in the row. Peak resident memory in MiB covers the entire process for that file. [Per-file results](stage86-provider.json) include all timed sizes.

| Host | Public files | First 256 px, ms | First p95, ms | Repeat, ms | First frame, ms | Loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 8 HEIC | 54.819 → 53.043 (-3.2%) | 854.457 → 823.128 (-3.7%) | 23.064 → 22.586 (-2.1%) | — | — | 120.4 → 117.4 (-2.5%) |
| macOS 15 | 8 JPEG XL | 137.053 → 132.807 (-3.1%) | 379.465 → 348.649 (-8.1%) | 0.241 → 0.239 (-0.7%) | — | — | 73.2 → 72.9 (-0.4%) |
| macOS 15 | 12 WebP | 2.256 → 2.172 (-3.7%) | 7.626 → 4.546 (-40.4%) | 0.066 → 0.055 (-17.3%) | 6.586 → 6.769 (+2.8%) | 36.677 → 37.662 (+2.7%) | 25.4 → 25.6 (+0.9%) |
| macOS 15 | 12 APNG | 0.692 → 0.670 (-3.3%) | 1.456 → 0.797 (-45.3%) | 0.027 → 0.025 (-8.0%) | 33.880 → 34.059 (+0.5%) | 34.447 → 34.640 (+0.6%) | 20.5 → 20.5 (-0.2%) |
| macOS 26 | 8 HEIC | 52.842 → 52.567 (-0.5%) | 788.606 → 789.471 (+0.1%) | 21.722 → 21.467 (-1.2%) | — | — | 102.8 → 102.7 (-0.1%) |
| macOS 26 | 8 JPEG XL | 127.634 → 131.386 (+2.9%) | 327.289 → 368.280 (+12.5%) | 0.234 → 0.236 (+0.8%) | — | — | 70.9 → 70.8 (-0.0%) |
| macOS 26 | 12 WebP | 1.922 → 1.894 (-1.5%) | 4.003 → 3.962 (-1.0%) | 0.050 → 0.049 (-2.1%) | 5.459 → 5.434 (-0.5%) | 28.234 → 28.327 (+0.3%) | 23.2 → 23.1 (-0.3%) |
| macOS 26 | 12 APNG | 0.676 → 0.661 (-2.2%) | 1.301 → 0.778 (-40.2%) | 0.026 → 0.025 (-6.8%) | 34.157 → 34.183 (+0.1%) | 34.760 → 34.776 (+0.0%) | 21.5 → 21.6 (+0.1%) |

### Fixed inputs in the same file provider

The four CPV-2 inputs were generated in a separate process and used as files in the same test. A new helper was launched for each trial. Values are medians.

| Host | Input | First 256 px, ms | Immediate repeat, ms | Whole loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | HEIC | 66.514 → 65.578 (-1.4%) | 0.081 → 0.081 (+0.7%) | — | 100.0 → 104.7 (+4.7%) |
| macOS 15 | JPEG XL | 16.341 → 17.720 (+8.4%) | 0.135 → 0.130 (-3.3%) | — | 51.8 → 59.1 (+14.0%) |
| macOS 15 | WebP | 2.869 → 2.807 (-2.2%) | 1.498 → 1.480 (-1.2%) | 3.732 → 3.274 (-12.3%) | 57.5 → 57.5 (-0.1%) |
| macOS 15 | APNG | 4.308 → 4.408 (+2.3%) | 0.096 → 0.091 (-5.5%) | 14.070 → 14.312 (+1.7%) | 40.7 → 40.7 (+0.0%) |
| macOS 26 | HEIC | 57.764 → 56.288 (-2.6%) | 0.079 → 0.088 (+11.8%) | — | 57.2 → 57.1 (-0.0%) |
| macOS 26 | JPEG XL | 17.776 → 17.534 (-1.4%) | 0.149 → 0.147 (-1.2%) | — | 29.6 → 29.5 (-0.2%) |
| macOS 26 | WebP | 2.590 → 2.575 (-0.6%) | 1.526 → 1.536 (+0.6%) | 2.662 → 2.636 (-1.0%) | 58.4 → 58.5 (+0.1%) |
| macOS 26 | APNG | 4.157 → 4.091 (-1.6%) | 0.055 → 0.055 (-1.7%) | 13.261 → 13.279 (+0.1%) | 41.0 → 41.0 (+0.1%) |

### Isolated first request

The [fresh-process test](../tools/stage78_first.py) made one 256 px request in each new [native worker](../tools/stage78_first.cpp). Timing begins inside the process before opening the file. It excludes executable launch, Finder scheduling and display. Each version ran eight times per file in balanced order. The result includes file access and decoding, with no previous thumbnails in the process. The operating system may have cached file bytes. The two versions agreed on the dimensions, alpha and pixel digest of every pair. The [same test](../tools/stage78_first.py) compared eight cached sizes with fresh stream decodes byte for byte. See the [per-file measurements](stage86-first.json).

The figures use the geometric mean of per-file medians. The 95th percentile pools all observations in each row. This set contains HEIC, JPEG XL, animated WebP and APNG.

| System and input | Files | First request, ms | p95, ms | Faster file medians |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 HEIC | 8 | 57.507 → 59.237 (+3.01%) | 1179.829 → 1179.470 (-0.03%) | 2 |
| macOS 15 JXL | 8 | 165.308 → 162.167 (-1.90%) | 455.333 → 422.466 (-7.22%) | 5 |
| macOS 15 WEBP | 12 | 2.400 → 2.277 (-5.10%) | 6.620 → 8.015 (+21.09%) | 6 |
| macOS 15 APNG | 12 | 0.710 → 0.712 (+0.27%) | 0.855 → 0.864 (+1.13%) | 6 |
| macOS 15 ALL | 40 | 7.329 → 7.235 (-1.27%) | 463.454 → 488.068 (+5.31%) | 19 |
| macOS 26 HEIC | 8 | 53.172 → 52.726 (-0.84%) | 790.499 → 791.550 (+0.13%) | 7 |
| macOS 26 JXL | 8 | 128.325 → 127.234 (-0.85%) | 325.287 → 344.687 (+5.96%) | 7 |
| macOS 26 WEBP | 12 | 1.905 → 1.904 (-0.06%) | 4.250 → 4.262 (+0.29%) | 6 |
| macOS 26 APNG | 12 | 0.643 → 0.646 (+0.44%) | 0.780 → 1.253 (+60.68%) | 6 |
| macOS 26 ALL | 40 | 6.212 → 6.198 (-0.22%) | 346.377 → 449.534 (+29.78%) | 26 |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.8.0 and B is 1.8.1. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage86-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727302)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 12.876 → 13.799 (+7.2%) | 12.680 → 13.102 (+3.3%) | 13.604 → 14.583 (+7.2%) | 2 |
| PNG | 32.781 → 34.222 (+4.4%) | 32.428 → 33.480 (+3.2%) | 37.157 → 38.100 (+2.5%) | 2 |
| WebP | 75.006 → 76.833 (+2.4%) | 75.055 → 76.216 (+1.5%) | 85.716 → 85.913 (+0.2%) | 2 |
| HEIC | 65.271 → 66.799 (+2.3%) | 65.446 → 65.817 (+0.6%) | 77.112 → 77.268 (+0.2%) | 4 |
| AVIF | 84.851 → 85.040 (+0.2%) | 84.277 → 86.554 (+2.7%) | 97.307 → 99.965 (+2.7%) | 2 |
| JPEG XL | 18.765 → 19.665 (+4.8%) | 18.152 → 17.700 (-2.5%) | 31.868 → 23.798 (-25.3%) | 7 |
| GIF | 0.225 → 0.206 (-8.6%) | 0.136 → 0.108 (-20.5%) | 0.418 → 0.146 (-65.1%) | 5 |
| Animated WebP | 2.096 → 2.117 (+1.0%) | 2.025 → 1.947 (-3.9%) | 3.186 → 3.021 (-5.2%) | 3 |
| APNG | 4.618 → 4.586 (-0.7%) | 4.504 → 4.397 (-2.4%) | 4.823 → 5.281 (+9.5%) | 6 |
| BMP | 4.306 → 3.663 (-14.9%) | 3.605 → 3.661 (+1.6%) | 4.606 → 4.602 (-0.1%) | 5 |
| **Geometric mean** | 11.194 → 11.150 (-0.4%) | 10.326 → 10.132 (-1.9%) | 14.080 → 12.512 (-11.1%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727312)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 12.646 → 12.573 (-0.6%) | 12.537 → 12.528 (-0.1%) | 12.761 → 12.645 (-0.9%) | 5 |
| PNG | 30.406 → 30.438 (+0.1%) | 30.353 → 30.316 (-0.1%) | 31.000 → 30.634 (-1.2%) | 6 |
| WebP | 66.776 → 65.597 (-1.8%) | 63.511 → 63.648 (+0.2%) | 68.176 → 68.649 (+0.7%) | 2 |
| HEIC | 56.723 → 55.579 (-2.0%) | 48.867 → 48.863 (-0.0%) | 50.468 → 52.119 (+3.3%) | 4 |
| AVIF | 79.483 → 80.004 (+0.7%) | 75.759 → 75.580 (-0.2%) | 76.871 → 78.890 (+2.6%) | 5 |
| JPEG XL | 14.401 → 14.324 (-0.5%) | 13.855 → 13.798 (-0.4%) | 14.057 → 15.774 (+12.2%) | 5 |
| GIF | 0.146 → 0.145 (-1.0%) | 0.096 → 0.098 (+1.8%) | 0.108 → 0.108 (-0.3%) | 2 |
| Animated WebP | 1.752 → 1.770 (+1.0%) | 1.626 → 1.624 (-0.2%) | 1.950 → 1.750 (-10.3%) | 3 |
| APNG | 4.375 → 4.384 (+0.2%) | 4.323 → 4.330 (+0.2%) | 4.731 → 4.635 (-2.0%) | 2 |
| BMP | 2.885 → 2.867 (-0.6%) | 2.770 → 2.803 (+1.2%) | 3.444 → 3.411 (-1.0%) | 2 |
| **Geometric mean** | 9.402 → 9.360 (-0.5%) | 8.640 → 8.660 (+0.2%) | 9.342 → 9.358 (+0.2%) | |

## Retained images on Apple silicon

The [retention test](stage86-held.json) measures decoder work and frame handoff while retaining published images. It checks the output digest on both Apple systems. Frame preparation excludes waits for playback deadlines. There are 40 timed observations per format and build.

| System | Input | Decode, ms | Advance and publish, ms | Total median, ms | Total p95, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | JPEG | 25.138 → 24.509 (-2.50%) | — | 25.138 → 24.509 (-2.50%) | 30.938 → 36.039 (+16.49%) |
| macOS 15 | PNG | 35.281 → 37.480 (+6.23%) | — | 35.281 → 37.480 (+6.23%) | 39.684 → 42.138 (+6.18%) |
| macOS 15 | WebP | 73.492 → 75.861 (+3.22%) | — | 73.492 → 75.861 (+3.22%) | 98.631 → 88.004 (-10.77%) |
| macOS 15 | GIF | 1.449 → 1.434 (-1.07%) | 0.025 → 0.024 (-1.86%) | 1.478 → 1.457 (-1.38%) | 2.248 → 2.963 (+31.83%) |
| macOS 15 | Animated WebP | 2.784 → 2.889 (+3.75%) | 6.890 → 7.618 (+10.57%) | 9.774 → 10.828 (+10.78%) | 16.304 → 14.606 (-10.42%) |
| macOS 15 | APNG | 14.560 → 15.205 (+4.43%) | 7.286 → 7.532 (+3.38%) | 22.360 → 23.076 (+3.20%) | 29.567 → 39.207 (+32.61%) |
| macOS 26 | JPEG | 20.744 → 20.214 (-2.56%) | — | 20.744 → 20.214 (-2.56%) | 25.441 → 22.220 (-12.66%) |
| macOS 26 | PNG | 31.508 → 31.529 (+0.07%) | — | 31.508 → 31.529 (+0.07%) | 34.510 → 36.622 (+6.12%) |
| macOS 26 | WebP | 67.326 → 62.773 (-6.76%) | — | 67.326 → 62.773 (-6.76%) | 76.110 → 73.777 (-3.07%) |
| macOS 26 | GIF | 0.604 → 0.573 (-5.21%) | 0.029 → 0.025 (-11.25%) | 0.639 → 0.603 (-5.54%) | 0.906 → 0.717 (-20.79%) |
| macOS 26 | Animated WebP | 4.154 → 3.968 (-4.47%) | 3.181 → 3.245 (+2.01%) | 7.405 → 7.261 (-1.95%) | 8.856 → 8.739 (-1.33%) |
| macOS 26 | APNG | 15.492 → 14.856 (-4.10%) | 3.193 → 3.234 (+1.28%) | 18.673 → 18.111 (-3.01%) | 24.805 → 18.894 (-23.83%) |

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage86-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727302) | GIF | 1.559 → 1.488 (-4.6%) | 2.228 → 4.913 (+120.5%) | 0.031 → 0.031 (-1.1%) | 5 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727302) | WebP | 7.458 → 7.244 (-2.9%) | 13.238 → 19.369 (+46.3%) | 4.316 → 4.235 (-1.9%) | 4 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727302) | APNG | 21.806 → 19.022 (-12.8%) | 27.304 → 27.478 (+0.6%) | 4.693 → 4.293 (-8.5%) | 6 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727312) | GIF | 0.660 → 0.678 (+2.7%) | 0.926 → 0.922 (-0.4%) | 0.034 → 0.031 (-9.0%) | 3 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727312) | WebP | 6.980 → 7.642 (+9.5%) | 9.059 → 9.896 (+9.2%) | 2.614 → 2.693 (+3.0%) | 4 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727312) | APNG | 19.838 → 17.746 (-10.5%) | 26.584 → 21.462 (-19.3%) | 2.648 → 2.612 (-1.4%) | 5 |

## Installer verification

Both Windows kits were [built from the standalone source packages](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53169727328). The Apple jobs independently compiled the arm64 export on macOS 15 and 26 and verified the bundle contents. The shipped package comes from the macOS 15 build. Both Windows setups were checked for architecture, version and exact embedded viewer, thumbnail provider and uninstaller bytes.

The [installation tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53177021004) verified the published 1.8.0 installer, upgrade to the exact 1.8.1 candidate and removal on all four hosts. The Windows tests also covered a clean install and removal through setup. [Observed versions, package hashes and cases](stage86-lifecycle.json). Windows setups and the macOS installer are unsigned. The Mac binaries use ad hoc signatures. The package has no Apple notarization. OS security settings may prevent setup or Finder integration.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.8.1) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53181956165)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.8.0 and skipped the update from 1.8.1.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.8.1-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.1/ClassicPhotoViewer-1.8.1-Windows-ARM64-source.zip) | 1995936 | `782891024644cfa117e46f6051eff6210b077bba5732e87d0381b7eda845b03d` |
| [ClassicPhotoViewer-1.8.1-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.1/ClassicPhotoViewer-1.8.1-Windows-x64-AMD64-source.zip) | 1995706 | `8cc27f202f6d2baa92669dee0007f58246792efedf5043111658df62f82584e8` |
| [ClassicPhotoViewer-1.8.1-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.1/ClassicPhotoViewer-1.8.1-macOS-Apple-silicon-arm64-source.zip) | 1852310 | `5b9afad2a6bb8355f3de88886b0a7246a9a0864ed164427a3cbe319806d0947c` |
| [ClassicPhotoViewer-1.8.1-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.1/ClassicPhotoViewer-1.8.1-macOS-Apple-silicon-arm64.pkg) | 6360796 | `9e08f0646be6a3414c9437995e36c3c62689108424adb415effc39788455133b` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.1/ClassicPhotoViewerSetup-arm64.exe) | 13919744 | `52f540cd2d13a09d19391167eab117665e56d49cacf7be6d40079c081a9aed99` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.1/ClassicPhotoViewerSetup.exe) | 14642176 | `f37be1e70db25cf0c4a475eba80bc3a78b428ff001575d8e8a708dd3afad78dd` |
