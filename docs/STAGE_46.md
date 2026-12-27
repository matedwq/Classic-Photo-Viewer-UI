# Stage 46 · Classic Photo Viewer UI 1.4.1

[Roadmap](ROADMAP_AFTER_1.4.0.md) · [Qualified revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/57b8235fd86513569fcb7601721239e15265069c2bd0c75688c59addb281d645) · [Three operating-system targets and portable tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52084359488) · [macOS 26 and shipping package](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52084359416) · [Standalone Windows sources](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52084359424) · [AppKit first display](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52084359420)

## Release results

All 21 HEIF conformance sequences completed their presentation timeline with 632 displayed frames. Version 1.4.0 handled 11 sequences with 105 frames. Ten additional sequences account for the other 527 frames. All five thumbnail sizes on every sequence agreed between memory and seekable stream paths.

The C044 predicted still now shows the 1280 × 720 primary image. All five thumbnail sizes use the same primary. The previous release showed its independent reference picture. The SHA-256 of the reconstructed YUV420P8 primary is `1d152a724e2d89e4bbd8dd9c17fa8770871e5b84480c1220e3f5d12f95ffbad8`. The BGRA CRC-32 is 1519926538.

### 12 MP RGBA PNG in the Mac thumbnail provider

| Test host | First 256 px | Repeated 256 px | Sum of repeat medians across five sizes |
| --- | ---: | ---: | ---: |
| macOS 26 arm64 | 55.13 → 37.84 ms (-31.4%) | 56.39 → 37.93 ms (-32.7%) | 278.95 → 192.71 ms (-30.9%) |
| macOS 15 arm64 | 56.94 → 39.49 ms (-30.6%) | 55.86 → 39.53 ms (-29.2%) | 281.12 → 196.49 ms (-30.1%) |

These comparisons include both run orders. The [per-host dataset](stage46-performance.json) records means, p95 and variation. The first Linux comparison below ran alongside the public corpus workers. The second and third ran after the workers exited. The single-CPU comparison gives the most stable results for these sequences. It shows 3.0% less CPU time to the first image and 2.0% less time for a 256 px thumbnail, with 2.3% more time to complete the first cycle. Only previously playable files contribute to the first-image and full-cycle comparisons. The per-size measurements and CPV-2 results below show the range and slower cases. No result is served from a new image cache.

### Reading the results

The sum of the 15 AppKit first-display medians rose 0.42% on macOS 15 and 4.41% on macOS 26 from the open request to the first display call. Large individual photo measurements varied considerably. The PNG thumbnail improvement does not imply faster photo opening, faster overall scores or identical gains on other Macs. The two Windows overall scores moved within 1% of the baseline. Check the individual timings and variance below.

## Scope

* The shared native C++23 decoder parses mixed intra and inter coding units, rectangular and asymmetric partitions, spatial merge and motion predictors, luma and chroma residuals, transform skip, prediction boundaries, deblocking and sample adaptive offsets. It reuses one immutable key picture for eligible sequences. Existing compact repeats, simple motion, weighting and B-picture paths stay available.
* The new full prediction path covers single-slice P pictures with one active L0 anchor, aligned 8-, 10- or 12-bit monochrome or 4:2:0 samples and up to 32 Mi pixels. The conformance sequences below use 8-bit 4:2:0. Complex reference chains, arbitrary B prediction, temporal motion from moving pictures, multiple slices, tiles, wavefronts, custom scaling matrices, per-CU QP deltas and other profiles remain outside this path. A supported still or poster may be available when timed playback cannot be reconstructed.
* C046 declares a burst with a primary IDR outside its four displayed samples. Recovery requires the track group, reference to POC zero, matching configuration, geometry, type and a separate validated extent. Unreferenced bytes between extents are ignored. The IDR consumes no display time. C044 uses the separate item-level pred relation, with two charged decodes in the shell.
* Large HEIF images can crop the source strips before area reduction. Grid detail inverts the ordered rotation, mirror and aperture transforms before choosing source tiles. A half-resolution overview requires an even origin and aperture dimensions. The 200 MP test compared overlapping full-resolution windows. Existing auxiliary opacity and SDR selection remain available on supported images. Layered enhancements, arbitrary gain maps, alpha on oversized grids and fractional clean apertures remain limited.
* On Apple silicon, native RGB/RGBA scanlines with 8 MiB or more of inflated data and a stride up to 64 KiB can use a spare decoder lane. Two 544 KiB buffers alternate with a 32 KiB history copy. Adler-32, unfiltering and exact area reduction run in order while the producer expands the next block. The path drains pending work on errors. The decoder uses NEON for eligible matches and dot-product instructions where enabled by the target. The serial and scalar policies still work. The test varies all five PNG filters and exercises short matches, fractional boundaries, callback exceptions and a failed final checksum. There is no external codec dependency or change to CPV-2 or CPV-3.

## HEIF evidence

[File URLs, sizes, input hashes and rendered checks](stage46-heif.jsonl) · [Sample order, delays and plane hashes](stage46-planes.jsonl) · [Replay script](../tests/stage46_tracks.py) · [HEVC implementation](../src/hevc_inter.inc)

The production replay checks dimensions, rendered CRCs, frame indices, delays and 96, 128, 256, 512 and 1,024 px thumbnails. Run `cmake --build build --config Release --target stage46_tracks` followed by `python tests/stage46_tracks.py build/stage46_tracks` or use the executable under `build/Release` on Windows.

For an independent Linux check, the original HEVC units and parameter sets were placed in Annex B order. FFmpeg 7.1.5 provided the reference samples offline. It is absent from the application, installers and benchmark. A test tap immediately before RGB conversion compared all 632 presentations against the corresponding decoded pictures in 8-bit planar Y, Cb, Cr order. SHA-256 matched across 328,458,240 bytes. There were 617 coded pictures including non-displayed references. The two aggregate hashes per file use SHA-256 over the concatenated lowercase hexadecimal frame hashes, with no separators. Presentation timestamps were checked separately against the time scales, sample deltas and edits, including the 500 ms hold, reverse segment, repeated prefix and the truncated final repetition. All 632 delays matched. These cases total 47,440 ms of presentation time.

| File | 1.4.0 frames | 1.4.1 frames | Sum of delays (ms) |
| --- | ---: | ---: | ---: |
| [C041.heic](https://raw.githubusercontent.com/imazen/codec-corpus/370c70db1afef36792b0234814801e5d9a0968b4/heic-conformance/valid/nokia-conformance/C041.heic) | 0 | 8 | 800 |
| [MIAF006.heic](https://raw.githubusercontent.com/imazen/codec-corpus/370c70db1afef36792b0234814801e5d9a0968b4/heic-conformance/valid/nokia-conformance/MIAF006.heic) | 0 | 3 | 3000 |
| [C036.heic](https://raw.githubusercontent.com/imazen/codec-corpus/370c70db1afef36792b0234814801e5d9a0968b4/heic-conformance/valid/nokia-conformance/C036.heic) | 8 | 8 | 800 |
| [C030.heic](https://raw.githubusercontent.com/imazen/codec-corpus/370c70db1afef36792b0234814801e5d9a0968b4/heic-conformance/valid/nokia-conformance/C030.heic) | 8 | 8 | 1300 |
| [C031.heic](https://raw.githubusercontent.com/imazen/codec-corpus/370c70db1afef36792b0234814801e5d9a0968b4/heic-conformance/valid/nokia-conformance/C031.heic) | 8 | 8 | 800 |
| [C029.heic](https://raw.githubusercontent.com/imazen/codec-corpus/370c70db1afef36792b0234814801e5d9a0968b4/heic-conformance/valid/nokia-conformance/C029.heic) | 13 | 13 | 1300 |
| [C028.heic](https://raw.githubusercontent.com/imazen/codec-corpus/370c70db1afef36792b0234814801e5d9a0968b4/heic-conformance/valid/nokia-conformance/C028.heic) | 0 | 16 | 320 |
| [13.heic](https://raw.githubusercontent.com/alexcorvi/heic2any/3428539e643e112323a5b8a2c77c6402cb1372f6/demo/13.heic) | 0 | 120 | 4800 |
| [MIAF005.heic](https://raw.githubusercontent.com/imazen/codec-corpus/370c70db1afef36792b0234814801e5d9a0968b4/heic-conformance/valid/nokia-conformance/MIAF005.heic) | 16 | 16 | 16000 |
| [C026.heic](https://raw.githubusercontent.com/imazen/codec-corpus/370c70db1afef36792b0234814801e5d9a0968b4/heic-conformance/valid/nokia-conformance/C026.heic) | 8 | 8 | 160 |
| [bird_burst.heic](https://raw.githubusercontent.com/bigcat88/pillow_heif/43c45d46a2f8d1fa89a47bedf9a988b3a684cc4e/tests/images/heif_other/nokia/bird_burst.heic) | 0 | 90 | 3000 |
| [14.heic](https://raw.githubusercontent.com/alexcorvi/heic2any/3428539e643e112323a5b8a2c77c6402cb1372f6/demo/14.heic) | 0 | 90 | 3000 |
| [15.heic](https://raw.githubusercontent.com/alexcorvi/heic2any/3428539e643e112323a5b8a2c77c6402cb1372f6/demo/15.heic) | 0 | 60 | 2400 |
| [12.heic](https://raw.githubusercontent.com/alexcorvi/heic2any/3428539e643e112323a5b8a2c77c6402cb1372f6/demo/12.heic) | 0 | 120 | 4800 |
| [C032.heic](https://raw.githubusercontent.com/nokiatech/heif_conformance/6ff1e33481d325296d8a787432453ef3fa91f591/conformance_files/C032.heic) | 8 | 8 | 800 |
| [C001.heic](https://raw.githubusercontent.com/nokiatech/heif_conformance/6ff1e33481d325296d8a787432453ef3fa91f591/conformance_files/C001.heic) | 8 | 8 | 1600 |
| [C037.heic](https://raw.githubusercontent.com/nokiatech/heif_conformance/6ff1e33481d325296d8a787432453ef3fa91f591/conformance_files/C037.heic) | 12 | 12 | 1200 |
| [C038.heic](https://raw.githubusercontent.com/nokiatech/heif_conformance/6ff1e33481d325296d8a787432453ef3fa91f591/conformance_files/C038.heic) | 8 | 8 | 800 |
| [C048.heic](https://raw.githubusercontent.com/nokiatech/heif_conformance/6ff1e33481d325296d8a787432453ef3fa91f591/conformance_files/C048.heic) | 8 | 8 | 160 |
| [C027.heic](https://raw.githubusercontent.com/nokiatech/heif_conformance/6ff1e33481d325296d8a787432453ef3fa91f591/conformance_files/C027.heic) | 0 | 16 | 320 |
| [C046.heic](https://raw.githubusercontent.com/nokiatech/heif_conformance/6ff1e33481d325296d8a787432453ef3fa91f591/conformance_files/C046.heic) | 0 | 4 | 80 |

## Public corpus replay

* All 2,736 distinct inputs in the [main corpus](../tests/compatibility_corpus.jsonl) matched the [current expectations](../tests/compatibility_updates.json) and pinned AVIF reference results. The inputs span 24 groups and 35,712,662,275 bytes. SHA-256 was checked for each file. The 2,718 accepted first images include 25 partial results, 2 posters and 4 base results. All 2,718 produced thumbnails. Eighteen expected rejections remain. The animation cases cover 12,123 frames.
* The HEIC subset includes the 21 sequences. Of 187 HEIC files, 182 produced a display result and a thumbnail. The five rejections cover an invalid extent, a malformed box, inconsistent item information, duplicate or unknown locations and a corrupted coefficient stream. The 200 MP grid uses an overview and full-resolution zoom. Two multi-layer examples still display the base layer.
* [Direct before/after comparison](../tools/stage42_replay.cpp) used 187 HEIC, 100 AVIF and 100 PNG files. The new version produced 380 strict display results and 1,910 seekable thumbnails at five sizes. All recorded dimensions, BGRA fingerprints and failure outcomes agreed except the intended C044 correction. The strict probe differs from the main display path, which permits previews and recovery.
* The [1,002-file set](../tests/p525_internet_corpus.jsonl) matched at all five sizes with 979 readable images, including partial and poster results. The [273-file set](../tests/p51_public_replay.csv) matched with 257 readable images and 16 rejections. All [300 animated WebP inputs](../tests/p52_webp.csv) passed display, thumbnail and playback checks over 17,403 frames. The [13 YTLR inputs](../tests/p52_ytlr.csv) passed, including seven animations with 337 frames. These sets overlap and should be counted separately.

| Group | Files | Display | Thumbnails |
| --- | ---: | ---: | ---: |
| animated-gif | 135 | 135 | 135 |
| animated-webp | 108 | 108 | 108 |
| apng | 100 | 99 | 99 |
| arw | 100 | 100 | 100 |
| avif | 100 | 100 | 100 |
| bigtiff | 120 | 120 | 120 |
| bmp | 100 | 100 | 100 |
| cr2 | 104 | 104 | 104 |
| cr3 | 100 | 100 | 100 |
| dng | 104 | 104 | 104 |
| gif | 100 | 97 | 97 |
| heic | 187 | 182 | 182 |
| jpg | 200 | 200 | 200 |
| jxl | 100 | 91 | 91 |
| nef | 104 | 104 | 104 |
| nrw | 174 | 174 | 174 |
| orf | 100 | 100 | 100 |
| pef | 100 | 100 | 100 |
| png | 100 | 100 | 100 |
| raf | 100 | 100 | 100 |
| rw2 | 100 | 100 | 100 |
| srw | 100 | 100 | 100 |
| tiff | 100 | 100 | 100 |
| webp | 100 | 100 | 100 |

## Native regression

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 197 | 0 |
| Windows ARM64 | 197 | 0 |
| macOS 26 arm64 | 193 | 0 |
| Linux x64 | 191 | 0 |
| Linux ARM64 | 191 | 0 |
| macOS 15 arm64 | 193 | 0 |
| **Total** | **1162** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

## Performance

The reference is 1.4.0. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.4.1. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V45 96-Core Processor | 18121.85 → 18172.00 (+0.3%) | 22003.26 → 22312.33 (+1.4%) | 76254.18 → 77530.32 (+1.7%) | 21329.98 → 21444.88 (+0.5%) | 584.12 → 584.14 (+0.0%) |
| Windows ARM64 | Cobalt 100 | 19274.94 → 19126.03 (-0.8%) | 21857.94 → 22337.17 (+2.2%) | 97441.79 → 97437.36 (-0.0%) | 22952.46 → 22859.92 (-0.4%) | 590.89 → 591.29 (+0.1%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 27818.26 → 26255.50 (-5.6%) | 31893.57 → 34116.97 (+7.0%) | 113066.10 → 116024.18 (+2.6%) | 32436.95 → 31256.88 (-3.6%) | 1097.87 → 1096.45 (-0.1%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 23671.02 → 22150.41 (-6.4%) | 31006.73 → 29557.22 (-4.7%) | 106237.08 → 113513.05 (+6.8%) | 28235.95 → 26826.94 (-5.0%) | 1086.24 → 1132.79 (+4.3%) |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The 12 MP HEIC has 8-bit samples. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 26 arm64 | PNG 96 px | 56.59 → 38.22 (-32.5%) | 56.60 → 38.40 (-32.2%) | 61.47 → 40.22 (-34.6%) | 5.66 → 2.62 |
| macOS 26 arm64 | PNG 128 px | 59.14 → 39.00 (-34.1%) | 56.76 → 37.54 (-33.9%) | 61.13 → 40.36 (-34.0%) | 8.86 → 2.97 |
| macOS 26 arm64 | PNG 256 px | 55.13 → 37.84 (-31.4%) | 56.39 → 37.93 (-32.7%) | 62.18 → 40.31 (-35.2%) | 7.04 → 2.85 |
| macOS 26 arm64 | PNG 512 px | 57.34 → 39.45 (-31.2%) | 55.53 → 37.25 (-32.9%) | 62.54 → 39.11 (-37.5%) | 6.22 → 1.94 |
| macOS 26 arm64 | PNG 1024 px | 53.48 → 38.59 (-27.8%) | 53.68 → 41.60 (-22.5%) | 57.01 → 44.49 (-22.0%) | 2.17 → 7.06 |
| macOS 26 arm64 | HEIC 96 px | 81.62 → 79.11 (-3.1%) | 85.19 → 73.94 (-13.2%) | 95.43 → 81.41 (-14.7%) | 8.12 → 3.18 |
| macOS 26 arm64 | HEIC 128 px | 86.43 → 74.28 (-14.1%) | 85.87 → 75.75 (-11.8%) | 95.68 → 83.38 (-12.9%) | 7.65 → 4.67 |
| macOS 26 arm64 | HEIC 256 px | 81.12 → 79.71 (-1.7%) | 80.41 → 71.40 (-11.2%) | 88.75 → 78.00 (-12.1%) | 1.66 → 2.12 |
| macOS 26 arm64 | HEIC 512 px | 81.89 → 76.64 (-6.4%) | 79.49 → 74.34 (-6.5%) | 92.18 → 83.59 (-9.3%) | 3.43 → 2.85 |
| macOS 26 arm64 | HEIC 1024 px | 90.19 → 82.44 (-8.6%) | 83.73 → 76.81 (-8.3%) | 90.29 → 95.23 (+5.5%) | 4.99 → 1.08 |
| macOS 15 arm64 | PNG 96 px | 60.37 → 41.71 (-30.9%) | 58.13 → 39.10 (-32.7%) | 66.11 → 45.54 (-31.1%) | 5.09 → 3.37 |
| macOS 15 arm64 | PNG 128 px | 63.89 → 40.38 (-36.8%) | 56.14 → 41.11 (-26.8%) | 61.82 → 46.57 (-24.7%) | 6.49 → 3.56 |
| macOS 15 arm64 | PNG 256 px | 56.94 → 39.49 (-30.6%) | 55.86 → 39.53 (-29.2%) | 64.72 → 44.30 (-31.6%) | 3.46 → 3.66 |
| macOS 15 arm64 | PNG 512 px | 57.65 → 38.20 (-33.7%) | 57.40 → 37.90 (-34.0%) | 64.22 → 41.28 (-35.7%) | 8.20 → 2.64 |
| macOS 15 arm64 | PNG 1024 px | 53.88 → 37.54 (-30.3%) | 53.59 → 38.85 (-27.5%) | 57.66 → 43.76 (-24.1%) | 2.55 → 2.27 |
| macOS 15 arm64 | HEIC 96 px | 92.56 → 89.39 (-3.4%) | 86.70 → 88.61 (+2.2%) | 99.95 → 92.66 (-7.3%) | 3.47 → 3.12 |
| macOS 15 arm64 | HEIC 128 px | 87.56 → 88.88 (+1.5%) | 91.98 → 87.82 (-4.5%) | 101.09 → 93.91 (-7.1%) | 6.53 → 2.91 |
| macOS 15 arm64 | HEIC 256 px | 97.93 → 86.12 (-12.1%) | 87.70 → 88.89 (+1.4%) | 94.40 → 108.35 (+14.8%) | 4.85 → 6.35 |
| macOS 15 arm64 | HEIC 512 px | 95.10 → 89.72 (-5.7%) | 87.92 → 85.40 (-2.9%) | 96.15 → 88.26 (-8.2%) | 4.43 → 3.05 |
| macOS 15 arm64 | HEIC 1024 px | 92.72 → 94.71 (+2.2%) | 93.19 → 91.71 (-1.6%) | 97.79 → 95.41 (-2.4%) | 4.24 → 3.20 |

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. The rate is MPix/s for photos, thumbnails per second for thumbnail cases and frames per second for animations. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | Rate |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 51.69 → 51.31 (-0.7%) | 54.76 → 51.65 (-5.7%) | 0.42 → 0.02 | 232.16 → 233.86 (+0.7%) |
| JPEG 24 MP progressive | 165.99 → 166.58 (+0.4%) | 175.58 → 174.87 (-0.4%) | 4.10 → 0.69 | 144.67 → 144.08 (-0.4%) |
| JPEG 48 MP baseline | 144.51 → 143.71 (-0.6%) | 157.40 → 158.41 (+0.6%) | 2.52 → 0.66 | 332.26 → 334.02 (+0.5%) |
| PNG 4 MP RGB | 10.65 → 10.69 (+0.4%) | 10.86 → 10.97 (+1.0%) | 0.03 → 0.09 | 375.62 → 374.04 (-0.4%) |
| PNG 12 MP RGBA | 59.43 → 62.65 (+5.4%) | 60.18 → 62.89 (+4.5%) | 0.09 → 0.20 | 201.93 → 191.53 (-5.2%) |
| WebP 4 MP lossless | 5.46 → 6.06 (+11.0%) | 5.62 → 6.14 (+9.2%) | 0.03 → 0.11 | 732.86 → 660.73 (-9.8%) |
| WebP 12 MP lossy | 161.78 → 162.08 (+0.2%) | 165.63 → 165.80 (+0.1%) | 0.80 → 0.66 | 74.18 → 74.04 (-0.2%) |
| HEIC 12 MP 8-bit | 115.54 → 107.30 (-7.1%) | 118.34 → 110.93 (-6.3%) | 13.45 → 0.25 | 105.29 → 111.84 (+6.2%) |
| HEIC 48 MP 10-bit | 494.78 → 460.14 (-7.0%) | 503.73 → 473.30 (-6.0%) | 54.64 → 1.74 | 98.21 → 104.32 (+6.2%) |
| AVIF 4 MP 8-bit | 193.80 → 197.59 (+2.0%) | 198.98 → 201.07 (+1.0%) | 0.35 → 3.81 | 20.64 → 20.25 (-1.9%) |
| AVIF 12 MP 10-bit | 643.20 → 658.01 (+2.3%) | 654.52 → 685.69 (+4.8%) | 0.37 → 4.25 | 18.66 → 18.24 (-2.2%) |
| JPEG XL 12 MP lossy | 163.29 → 160.91 (-1.5%) | 174.63 → 170.42 (-2.4%) | 2.15 → 1.50 | 73.50 → 74.58 (+1.5%) |
| JPEG XL 24 MP lossless | 391.30 → 379.80 (-2.9%) | 399.73 → 386.63 (-3.3%) | 0.96 → 5.71 | 61.33 → 63.20 (+3.0%) |
| BMP 12 MP | 7.24 → 6.68 (-7.7%) | 7.88 → 6.72 (-14.7%) | 0.28 → 0.01 | 1660.51 → 1795.82 (+8.1%) |
| BMP 48 MP | 26.34 → 25.87 (-1.8%) | 27.22 → 26.50 (-2.7%) | 0.04 → 0.41 | 1822.05 → 1855.67 (+1.8%) |
| JPEG 256 px | 18.13 → 17.91 (-1.2%) | 18.88 → 18.30 (-3.1%) | 0.06 → 0.17 | 55.16 → 55.84 (+1.2%) |
| PNG 256 px | 53.02 → 51.17 (-3.5%) | 55.20 → 51.37 (-6.9%) | 0.17 → 0.76 | 18.86 → 19.55 (+3.6%) |
| WebP 256 px | 169.14 → 166.33 (-1.7%) | 173.03 → 171.18 (-1.1%) | 0.02 → 1.54 | 5.91 → 6.01 (+1.7%) |
| HEIC 256 px | 111.28 → 113.51 (+2.0%) | 115.05 → 116.28 (+1.1%) | 0.05 → 1.13 | 8.99 → 8.81 (-2.0%) |
| AVIF 256 px | 200.55 → 195.97 (-2.3%) | 205.86 → 197.13 (-4.2%) | 0.09 → 0.03 | 4.99 → 5.10 (+2.3%) |
| JPEG XL 256 px | 169.86 → 164.32 (-3.3%) | 177.68 → 177.27 (-0.2%) | 4.50 → 0.12 | 5.89 → 6.09 (+3.3%) |
| GIF 256 px | 1.26 → 1.23 (-1.7%) | 1.36 → 1.34 (-1.5%) | 0.00 → 0.02 | 795.90 → 810.22 (+1.8%) |
| Animated WebP 256 px | 9.42 → 9.42 (+0.0%) | 9.60 → 9.55 (-0.5%) | 0.01 → 0.00 | 106.19 → 106.16 (-0.0%) |
| APNG 256 px | 7.37 → 7.36 (-0.2%) | 7.59 → 7.56 (-0.5%) | 0.08 → 0.03 | 135.70 → 135.96 (+0.2%) |
| BMP 256 px | 7.01 → 6.88 (-1.9%) | 7.22 → 7.12 (-1.3%) | 0.05 → 0.02 | 142.57 → 145.35 (+1.9%) |
| GIF 800 x 600 | 2.73 → 2.64 (-3.5%) | 2.91 → 2.89 (-0.6%) | 0.09 → 0.07 | 4395.41 → 4552.44 (+3.6%) |
| Animated WebP 1080p | 33.12 → 32.32 (-2.4%) | 36.58 → 35.73 (-2.3%) | 0.01 → 0.50 | 362.30 → 371.35 (+2.5%) |
| APNG 1080p | 30.39 → 30.68 (+1.0%) | 30.74 → 31.18 (+1.4%) | 0.49 → 0.14 | 394.94 → 391.09 (-1.0%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | Rate |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 62.29 → 63.19 (+1.4%) | 62.52 → 64.08 (+2.5%) | 0.04 → 0.07 | 192.63 → 189.92 (-1.4%) |
| JPEG 24 MP progressive | 150.84 → 150.19 (-0.4%) | 159.18 → 151.95 (-4.5%) | 0.03 → 0.41 | 159.11 → 159.80 (+0.4%) |
| JPEG 48 MP baseline | 116.86 → 121.92 (+4.3%) | 117.99 → 122.75 (+4.0%) | 0.03 → 0.10 | 410.74 → 393.71 (-4.1%) |
| PNG 4 MP RGB | 8.61 → 8.25 (-4.2%) | 8.91 → 8.61 (-3.4%) | 0.12 → 0.21 | 464.65 → 485.09 (+4.4%) |
| PNG 12 MP RGBA | 56.81 → 57.63 (+1.4%) | 57.38 → 58.77 (+2.4%) | 0.12 → 0.17 | 211.25 → 208.24 (-1.4%) |
| WebP 4 MP lossless | 5.41 → 5.33 (-1.4%) | 5.52 → 5.41 (-2.0%) | 0.09 → 0.02 | 740.26 → 750.73 (+1.4%) |
| WebP 12 MP lossy | 121.34 → 122.27 (+0.8%) | 122.69 → 122.93 (+0.2%) | 0.13 → 1.10 | 98.90 → 98.15 (-0.8%) |
| HEIC 12 MP 8-bit | 123.27 → 123.69 (+0.3%) | 124.13 → 124.54 (+0.3%) | 0.08 → 0.19 | 97.35 → 97.02 (-0.3%) |
| HEIC 48 MP 10-bit | 501.24 → 503.82 (+0.5%) | 502.76 → 512.84 (+2.0%) | 0.90 → 0.12 | 95.76 → 95.27 (-0.5%) |
| AVIF 4 MP 8-bit | 201.43 → 201.62 (+0.1%) | 203.39 → 201.85 (-0.8%) | 0.06 → 0.02 | 19.86 → 19.84 (-0.1%) |
| AVIF 12 MP 10-bit | 652.02 → 649.91 (-0.3%) | 654.65 → 650.80 (-0.6%) | 1.11 → 0.19 | 18.40 → 18.46 (+0.3%) |
| JPEG XL 12 MP lossy | 163.47 → 163.11 (-0.2%) | 167.13 → 163.98 (-1.9%) | 0.51 → 0.07 | 73.41 → 73.57 (+0.2%) |
| JPEG XL 24 MP lossless | 303.15 → 302.53 (-0.2%) | 309.18 → 306.07 (-1.0%) | 0.43 → 0.95 | 79.17 → 79.33 (+0.2%) |
| BMP 12 MP | 5.54 → 6.15 (+11.1%) | 6.21 → 6.75 (+8.7%) | 0.04 → 0.68 | 2167.84 → 1975.96 (-8.9%) |
| BMP 48 MP | 22.68 → 24.94 (+10.0%) | 23.63 → 27.76 (+17.5%) | 0.04 → 2.00 | 2116.45 → 1936.78 (-8.5%) |
| JPEG 256 px | 20.92 → 21.04 (+0.6%) | 21.01 → 21.10 (+0.4%) | 0.11 → 0.08 | 47.79 → 47.52 (-0.6%) |
| PNG 256 px | 56.42 → 56.73 (+0.6%) | 56.53 → 56.79 (+0.5%) | 0.01 → 0.08 | 17.72 → 17.63 (-0.6%) |
| WebP 256 px | 125.12 → 124.87 (-0.2%) | 125.93 → 125.49 (-0.3%) | 0.19 → 0.43 | 7.99 → 8.01 (+0.2%) |
| HEIC 256 px | 130.25 → 130.98 (+0.6%) | 130.80 → 132.00 (+0.9%) | 0.09 → 0.57 | 7.68 → 7.63 (-0.6%) |
| AVIF 256 px | 206.09 → 206.31 (+0.1%) | 207.49 → 207.57 (+0.0%) | 0.83 → 0.02 | 4.85 → 4.85 (-0.1%) |
| JPEG XL 256 px | 167.27 → 166.45 (-0.5%) | 167.89 → 167.07 (-0.5%) | 0.53 → 0.40 | 5.98 → 6.01 (+0.5%) |
| GIF 256 px | 0.94 → 0.84 (-10.1%) | 1.00 → 0.89 (-10.5%) | 0.04 → 0.01 | 1069.45 → 1187.57 (+11.0%) |
| Animated WebP 256 px | 10.78 → 10.73 (-0.5%) | 11.10 → 10.87 (-2.1%) | 0.06 → 0.05 | 92.74 → 93.21 (+0.5%) |
| APNG 256 px | 7.18 → 7.00 (-2.6%) | 7.34 → 7.61 (+3.6%) | 0.05 → 0.01 | 139.26 → 142.93 (+2.6%) |
| BMP 256 px | 8.38 → 7.65 (-8.7%) | 8.45 → 8.02 (-5.2%) | 0.08 → 0.04 | 119.36 → 130.76 (+9.5%) |
| GIF 800 x 600 | 1.98 → 1.96 (-0.8%) | 2.01 → 2.10 (+4.5%) | 0.01 → 0.03 | 6063.79 → 6112.21 (+0.8%) |
| Animated WebP 1080p | 26.72 → 26.91 (+0.7%) | 26.88 → 27.18 (+1.1%) | 0.01 → 0.04 | 449.03 → 445.94 (-0.7%) |
| APNG 1080p | 24.90 → 24.93 (+0.1%) | 25.18 → 25.23 (+0.2%) | 0.02 → 0.05 | 481.84 → 481.30 (-0.1%) |

### macOS 26 arm64

| Input | Median ms | p95 ms | SD ms | Rate |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 45.66 → 50.99 (+11.7%) | 51.02 → 68.63 (+34.5%) | 6.07 → 7.15 | 267.34 → 240.22 (-10.1%) |
| JPEG 24 MP progressive | 114.17 → 139.67 (+22.3%) | 126.99 → 182.52 (+43.7%) | 11.70 → 11.44 | 212.51 → 173.07 (-18.6%) |
| JPEG 48 MP baseline | 88.36 → 96.41 (+9.1%) | 99.89 → 115.19 (+15.3%) | 9.28 → 10.31 | 549.33 → 503.08 (-8.4%) |
| PNG 4 MP RGB | 5.83 → 6.22 (+6.7%) | 6.34 → 7.20 (+13.5%) | 0.32 → 0.59 | 688.33 → 648.89 (-5.7%) |
| PNG 12 MP RGBA | 59.17 → 60.04 (+1.5%) | 62.20 → 69.27 (+11.4%) | 5.76 → 6.01 | 204.71 → 201.89 (-1.4%) |
| WebP 4 MP lossless | 1.75 → 1.91 (+8.9%) | 1.90 → 2.50 (+31.5%) | 0.27 → 0.49 | 2332.53 → 2207.45 (-5.4%) |
| WebP 12 MP lossy | 89.33 → 95.64 (+7.1%) | 95.83 → 104.54 (+9.1%) | 5.73 → 9.13 | 134.86 → 126.60 (-6.1%) |
| HEIC 12 MP 8-bit | 86.05 → 94.83 (+10.2%) | 105.65 → 108.22 (+2.4%) | 5.76 → 18.49 | 140.09 → 131.28 (-6.3%) |
| HEIC 48 MP 10-bit | 327.84 → 354.21 (+8.0%) | 356.93 → 416.76 (+16.8%) | 12.49 → 40.91 | 146.62 → 137.33 (-6.3%) |
| AVIF 4 MP 8-bit | 124.01 → 137.21 (+10.6%) | 138.25 → 153.39 (+10.9%) | 8.88 → 12.53 | 32.41 → 29.39 (-9.3%) |
| AVIF 12 MP 10-bit | 440.24 → 423.56 (-3.8%) | 490.86 → 503.59 (+2.6%) | 47.67 → 51.58 | 27.58 → 28.73 (+4.2%) |
| JPEG XL 12 MP lossy | 117.32 → 115.39 (-1.6%) | 130.15 → 138.06 (+6.1%) | 26.35 → 13.12 | 107.13 → 105.25 (-1.8%) |
| JPEG XL 24 MP lossless | 322.18 → 302.24 (-6.2%) | 363.71 → 345.84 (-4.9%) | 54.21 → 21.07 | 76.37 → 79.79 (+4.5%) |
| BMP 12 MP | 3.99 → 3.82 (-4.3%) | 5.04 → 4.35 (-13.6%) | 0.38 → 0.50 | 3030.43 → 3188.64 (+5.2%) |
| BMP 48 MP | 12.78 → 11.97 (-6.3%) | 16.11 → 14.30 (-11.2%) | 1.39 → 1.65 | 3805.37 → 4090.20 (+7.5%) |
| JPEG 256 px | 18.58 → 18.70 (+0.6%) | 21.58 → 20.73 (-4.0%) | 1.02 → 2.29 | 53.97 → 54.25 (+0.5%) |
| PNG 256 px | 57.93 → 39.08 (-32.5%) | 62.65 → 44.77 (-28.5%) | 8.85 → 2.45 | 17.62 → 25.69 (+45.8%) |
| WebP 256 px | 93.90 → 91.68 (-2.4%) | 100.25 → 101.27 (+1.0%) | 10.50 → 12.94 | 10.77 → 11.11 (+3.2%) |
| HEIC 256 px | 79.36 → 88.51 (+11.5%) | 98.09 → 100.72 (+2.7%) | 8.51 → 14.53 | 12.73 → 11.60 (-8.9%) |
| AVIF 256 px | 126.32 → 135.84 (+7.5%) | 132.94 → 148.75 (+11.9%) | 21.95 → 23.26 | 8.12 → 7.55 (-7.1%) |
| JPEG XL 256 px | 118.25 → 108.25 (-8.5%) | 123.11 → 115.19 (-6.4%) | 12.69 → 7.41 | 8.55 → 9.28 (+8.6%) |
| GIF 256 px | 0.77 → 0.57 (-25.6%) | 1.00 → 0.84 (-15.3%) | 0.06 → 0.20 | 1307.35 → 1931.94 (+47.8%) |
| Animated WebP 256 px | 4.06 → 3.97 (-2.4%) | 5.00 → 4.77 (-4.5%) | 0.92 → 0.76 | 257.21 → 261.59 (+1.7%) |
| APNG 256 px | 6.13 → 5.74 (-6.3%) | 6.69 → 6.34 (-5.2%) | 0.86 → 0.64 | 166.27 → 176.36 (+6.1%) |
| BMP 256 px | 4.64 → 5.03 (+8.4%) | 5.31 → 5.51 (+3.8%) | 0.66 → 0.99 | 220.95 → 208.42 (-5.7%) |
| GIF 800 x 600 | 1.93 → 1.92 (-0.7%) | 2.37 → 2.09 (-12.0%) | 0.22 → 0.32 | 6300.35 → 6437.01 (+2.2%) |
| Animated WebP 1080p | 15.56 → 14.84 (-4.6%) | 17.20 → 17.58 (+2.2%) | 1.43 → 1.16 | 777.60 → 813.16 (+4.6%) |
| APNG 1080p | 28.60 → 28.42 (-0.6%) | 33.34 → 31.48 (-5.6%) | 1.40 → 3.02 | 420.56 → 426.54 (+1.4%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | Rate |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 49.41 → 49.16 (-0.5%) | 56.10 → 62.94 (+12.2%) | 2.28 → 8.78 | 243.40 → 252.71 (+3.8%) |
| JPEG 24 MP progressive | 140.83 → 160.09 (+13.7%) | 152.14 → 172.69 (+13.5%) | 4.30 → 21.38 | 170.57 → 152.72 (-10.5%) |
| JPEG 48 MP baseline | 108.30 → 120.57 (+11.3%) | 124.09 → 176.78 (+42.5%) | 10.37 → 18.21 | 447.81 → 408.05 (-8.9%) |
| PNG 4 MP RGB | 7.14 → 9.15 (+28.2%) | 7.78 → 9.72 (+24.9%) | 0.18 → 1.80 | 560.72 → 452.96 (-19.2%) |
| PNG 12 MP RGBA | 60.73 → 70.09 (+15.4%) | 63.66 → 77.91 (+22.4%) | 6.19 → 11.20 | 199.45 → 175.61 (-12.0%) |
| WebP 4 MP lossless | 2.26 → 2.78 (+22.6%) | 2.37 → 3.69 (+55.8%) | 0.10 → 0.55 | 1770.51 → 1488.53 (-15.9%) |
| WebP 12 MP lossy | 89.81 → 100.86 (+12.3%) | 123.09 → 117.68 (-4.4%) | 7.53 → 17.90 | 134.49 → 122.78 (-8.7%) |
| HEIC 12 MP 8-bit | 100.61 → 109.82 (+9.2%) | 114.12 → 124.37 (+9.0%) | 9.91 → 21.82 | 120.52 → 113.76 (-5.6%) |
| HEIC 48 MP 10-bit | 392.20 → 420.00 (+7.1%) | 429.51 → 483.55 (+12.6%) | 48.24 → 74.58 | 124.24 → 117.95 (-5.1%) |
| AVIF 4 MP 8-bit | 133.32 → 142.02 (+6.5%) | 142.59 → 157.12 (+10.2%) | 14.34 → 23.72 | 30.37 → 28.94 (-4.7%) |
| AVIF 12 MP 10-bit | 440.95 → 440.62 (-0.1%) | 496.81 → 490.00 (-1.4%) | 48.88 → 62.06 | 27.57 → 27.79 (+0.8%) |
| JPEG XL 12 MP lossy | 127.28 → 123.84 (-2.7%) | 149.96 → 150.67 (+0.5%) | 13.74 → 19.12 | 95.44 → 99.19 (+3.9%) |
| JPEG XL 24 MP lossless | 336.03 → 333.95 (-0.6%) | 380.43 → 369.98 (-2.7%) | 15.34 → 41.63 | 71.57 → 72.91 (+1.9%) |
| BMP 12 MP | 6.55 → 5.86 (-10.6%) | 8.03 → 6.40 (-20.4%) | 0.73 → 0.35 | 1855.57 → 2056.86 (+10.8%) |
| BMP 48 MP | 29.10 → 25.01 (-14.1%) | 51.79 → 42.33 (-18.3%) | 3.32 → 0.81 | 1671.69 → 1921.49 (+14.9%) |
| JPEG 256 px | 19.56 → 19.40 (-0.8%) | 22.17 → 20.91 (-5.7%) | 1.63 → 2.98 | 51.50 → 52.70 (+2.3%) |
| PNG 256 px | 54.13 → 37.99 (-29.8%) | 61.06 → 40.81 (-33.2%) | 5.10 → 3.39 | 18.63 → 26.52 (+42.4%) |
| WebP 256 px | 95.69 → 96.10 (+0.4%) | 100.61 → 107.17 (+6.5%) | 9.32 → 7.64 | 10.54 → 10.47 (-0.6%) |
| HEIC 256 px | 99.32 → 106.42 (+7.1%) | 108.05 → 121.24 (+12.2%) | 14.67 → 15.49 | 10.26 → 9.60 (-6.4%) |
| AVIF 256 px | 126.56 → 133.89 (+5.8%) | 137.80 → 138.68 (+0.6%) | 12.77 → 18.22 | 7.98 → 7.61 (-4.6%) |
| JPEG XL 256 px | 119.56 → 134.91 (+12.8%) | 141.29 → 149.02 (+5.5%) | 13.32 → 28.36 | 8.46 → 7.73 (-8.6%) |
| GIF 256 px | 0.85 → 1.27 (+49.3%) | 1.34 → 1.80 (+34.6%) | 0.35 → 0.20 | 1354.97 → 808.86 (-40.3%) |
| Animated WebP 256 px | 4.46 → 5.70 (+27.8%) | 5.09 → 6.23 (+22.5%) | 0.76 → 2.34 | 230.70 → 201.64 (-12.6%) |
| APNG 256 px | 6.13 → 6.71 (+9.4%) | 6.80 → 7.89 (+16.0%) | 0.84 → 1.73 | 166.01 → 159.05 (-4.2%) |
| BMP 256 px | 4.25 → 4.17 (-1.9%) | 4.67 → 4.69 (+0.4%) | 0.96 → 0.79 | 246.68 → 250.98 (+1.7%) |
| GIF 800 x 600 | 2.10 → 2.05 (-2.8%) | 2.39 → 2.28 (-4.8%) | 0.44 → 0.38 | 5918.51 → 6080.48 (+2.7%) |
| Animated WebP 1080p | 16.24 → 15.81 (-2.6%) | 19.59 → 21.61 (+10.3%) | 2.82 → 3.13 | 766.89 → 791.18 (+3.2%) |
| APNG 1080p | 32.11 → 27.41 (-14.6%) | 34.67 → 29.59 (-14.6%) | 3.82 → 0.59 | 378.47 → 438.01 (+15.7%) |

## Real HEIF sequences on Linux AMD64

The [timing probe](../tools/stage46_latency.cpp) uses the same native C++ decoder with serial scheduling, including SIMD. Each file ran in four fresh processes in the order 1.4.0, 1.4.1, 1.4.1, 1.4.0. The clock measures process CPU milliseconds and excludes input reads and pixel checks. This local comparison avoids mixing queue waits into the decoder cost. It does not measure display latency on Windows or Mac. The median and p95 are over the per-file means of the two runs. The first-frame measurement includes timeline indexing. The cycle includes the first image and the rest of the timeline. New playbacks have no previous timing.

| Case | Files | Median CPU ms | p95 CPU ms |
| --- | ---: | ---: | ---: |
| 256 px thumbnail | 21 | 108.619 → 121.237 (+11.6%) | 167.147 → 158.947 (-4.9%) |
| First image | 11 | 104.444 → 93.031 (-10.9%) | 140.128 → 128.828 (-8.1%) |
| Full first cycle | 11 | 906.247 → 890.159 (-1.8%) | 2068.560 → 1887.700 (-8.7%) |
| Additional first images | 10 | 1.4.1 only · 81.252 | 1.4.1 only · 288.084 |
| Additional full cycles | 10 | 1.4.1 only · 852.033 | 1.4.1 only · 2004.675 |

### Repeat after the public corpus workers exited

The [timing probe](../tools/stage46_latency.cpp) uses the same native C++ decoder with serial scheduling, including SIMD. Each file ran in four fresh processes in the order 1.4.1, 1.4.0, 1.4.0, 1.4.1. The clock measures process CPU milliseconds and excludes input reads and pixel checks. This local comparison avoids mixing queue waits into the decoder cost. It does not measure display latency on Windows or Mac. The median and p95 are over the per-file means of the two runs. The first-frame measurement includes timeline indexing. The cycle includes the first image and the rest of the timeline. New playbacks have no previous timing.

| Case | Files | Median CPU ms | p95 CPU ms |
| --- | ---: | ---: | ---: |
| 256 px thumbnail | 21 | 107.999 → 101.673 (-5.9%) | 157.060 → 215.207 (+37.0%) |
| First image | 11 | 86.377 → 86.333 (-0.1%) | 119.704 → 319.637 (+167.0%) |
| Full first cycle | 11 | 679.219 → 812.245 (+19.6%) | 1636.130 → 1511.520 (-7.6%) |
| Additional first images | 10 | 1.4.1 only · 64.532 | 1.4.1 only · 588.299 |
| Additional full cycles | 10 | 1.4.1 only · 659.687 | 1.4.1 only · 1882.250 |

### Single-CPU repeat with both run orders

The [timing probe](../tools/stage46_latency.cpp) uses the same native C++ decoder with serial scheduling, including SIMD. Each file ran in eight fresh processes pinned to one logical CPU, using both run orders. The clock measures process CPU milliseconds and excludes input reads and pixel checks. This local comparison avoids mixing queue waits into the decoder cost. It does not measure display latency on Windows or Mac. The median and p95 are over the per-file medians of four runs for each build. The first-frame measurement includes timeline indexing. The cycle includes the first image and the rest of the timeline. New playbacks have no previous timing.

| Case | Files | Median CPU ms | p95 CPU ms |
| --- | ---: | ---: | ---: |
| 256 px thumbnail | 21 | 85.910 → 84.186 (-2.0%) | 132.235 → 125.013 (-5.5%) |
| First image | 11 | 81.559 → 79.144 (-3.0%) | 97.326 → 93.306 (-4.1%) |
| Full first cycle | 11 | 609.907 → 623.673 (+2.3%) | 1064.915 → 1115.405 (+4.7%) |
| Additional first images | 10 | 1.4.1 only · 59.864 | 1.4.1 only · 270.297 |
| Additional full cycles | 10 | 1.4.1 only · 505.139 | 1.4.1 only · 1324.455 |

### macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.4.0 → 1.4.1. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 26 | 2012.4 → 2008.8 (-0.18%) | 895.4 → 830.4 (-7.26%) | 473.4 → 454.2 (-4.06%) | 2491.9 → 2354.0 (-5.53%) |
| macOS 15 | 2014.7 → 2048.3 (+1.67%) | 1001.3 → 988.0 (-1.33%) | 497.4 → 498.9 (+0.30%) | 2560.0 → 2520.9 (-1.53%) |

## Time to first display across all 15 still images

The [test entry point](../tools/stage45_paint.cpp) invokes the original viewer’s AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The [test builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52084359420) use a disposable checkout. The release app contains no timing entry point. Each file runs in eight fresh processes, alternating old, new, new, old and the reverse. Each cell is the median of four timings in ms per build. Tests use the CPV-2 files on disk with filesystem caching. The first column starts at the C++ entry point, excluding earlier loader work. The second starts at the open request. Both stop when AppKit’s display call returns. Compositor and monitor latency are outside the measurement.

### Full set on macOS 26 arm64

| Input | Entry to display | Open request to display |
| --- | ---: | ---: |
| JPEG 12 MP baseline | 743.63 → 757.22 (+1.83%) | 249.29 → 304.54 (+22.16%) |
| JPEG 24 MP progressive | 900.77 → 889.38 (-1.26%) | 498.93 → 414.11 (-17.00%) |
| JPEG 48 MP baseline | 1850.33 → 2546.93 (+37.65%) | 651.99 → 856.68 (+31.39%) |
| PNG 4 MP RGB | 543.91 → 476.02 (-12.48%) | 125.83 → 119.38 (-5.13%) |
| PNG 12 MP RGBA | 651.58 → 637.15 (-2.21%) | 276.84 → 234.40 (-15.33%) |
| WebP 4 MP lossless | 467.88 → 505.50 (+8.04%) | 125.73 → 128.09 (+1.88%) |
| WebP 12 MP lossy | 648.17 → 731.10 (+12.79%) | 361.82 → 373.92 (+3.34%) |
| HEIC 12 MP 8-bit | 682.93 → 711.17 (+4.14%) | 367.13 → 371.58 (+1.21%) |
| HEIC 48 MP 10-bit | 1999.41 → 2654.11 (+32.74%) | 1083.14 → 1144.76 (+5.69%) |
| AVIF 4 MP 8-bit | 965.63 → 866.25 (-10.29%) | 423.31 → 441.77 (+4.36%) |
| AVIF 12 MP 10-bit | 1578.64 → 1599.54 (+1.32%) | 1137.38 → 1296.04 (+13.95%) |
| JPEG XL 12 MP lossy | 712.81 → 667.79 (-6.32%) | 452.72 → 372.08 (-17.81%) |
| JPEG XL 24 MP lossless | 663.79 → 680.73 (+2.55%) | 450.55 → 432.49 (-4.01%) |
| GIF 800 x 600 | 273.90 → 291.96 (+6.59%) | 51.75 → 50.20 (-3.00%) |
| BMP 12 MP | 452.41 → 406.23 (-10.21%) | 150.33 → 166.35 (+10.66%) |
| BMP 48 MP | 834.15 → 1880.90 (+125.49%) | 457.75 → 456.97 (-0.17%) |
| **Sum of 15 still-image medians** | 13696.05 → 16010.01 (+16.90%) | 6812.75 → 7113.14 (+4.41%) |

### Full set on macOS 15 arm64

| Input | Entry to display | Open request to display |
| --- | ---: | ---: |
| JPEG 12 MP baseline | 320.68 → 312.13 (-2.67%) | 148.44 → 142.20 (-4.21%) |
| JPEG 24 MP progressive | 508.94 → 398.84 (-21.63%) | 343.87 → 227.90 (-33.72%) |
| JPEG 48 MP baseline | 438.42 → 449.85 (+2.61%) | 292.07 → 298.13 (+2.07%) |
| PNG 4 MP RGB | 197.32 → 218.73 (+10.85%) | 47.37 → 47.83 (+0.97%) |
| PNG 12 MP RGBA | 314.85 → 398.62 (+26.61%) | 108.60 → 159.61 (+46.98%) |
| WebP 4 MP lossless | 257.64 → 241.67 (-6.20%) | 60.65 → 57.65 (-4.95%) |
| WebP 12 MP lossy | 404.36 → 398.39 (-1.48%) | 234.15 → 228.22 (-2.53%) |
| HEIC 12 MP 8-bit | 420.56 → 408.49 (-2.87%) | 255.93 → 260.39 (+1.74%) |
| HEIC 48 MP 10-bit | 1119.31 → 1279.28 (+14.29%) | 959.57 → 1066.07 (+11.10%) |
| AVIF 4 MP 8-bit | 499.60 → 458.54 (-8.22%) | 339.20 → 319.11 (-5.92%) |
| AVIF 12 MP 10-bit | 1384.95 → 1453.47 (+4.95%) | 1191.34 → 1281.45 (+7.56%) |
| JPEG XL 12 MP lossy | 535.17 → 474.49 (-11.34%) | 325.91 → 312.47 (-4.12%) |
| JPEG XL 24 MP lossless | 629.62 → 591.70 (-6.02%) | 470.13 → 414.53 (-11.83%) |
| GIF 800 x 600 | 204.75 → 210.32 (+2.72%) | 54.42 → 41.48 (-23.79%) |
| BMP 12 MP | 206.84 → 197.21 (-4.66%) | 51.36 → 45.76 (-10.90%) |
| BMP 48 MP | 310.34 → 286.75 (-7.60%) | 136.48 → 124.80 (-8.55%) |
| **Sum of 15 still-image medians** | 7548.60 → 7568.17 (+0.26%) | 4965.07 → 4986.12 (+0.42%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.4.0 → 1.4.1 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 64.47 → 55.85 | 62.31 → 63.47 | 69.36 → 74.84 |
| Windows ARM64 | 65.84 → 58.63 | 54.87 → 56.20 | 62.71 → 66.07 |
| macOS arm64 | 1004.03 → 429.38 | 508.10 → 607.01 | 780.01 → 680.37 |

The native 1.4.1 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.85 | 7.89 | 7.89 | 772.972 |
| Windows ARM64 | 9.39 | 9.43 | 9.43 | 603.022 |
| macOS arm64 | 6.34 | 6.34 | 6.34 | 468.653 |

## Binary sizes

KiB, 1.4.0 → 1.4.1. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6933.0 → 6961.0 | 4821.5 → 4851.0 | 13229.5 → 13287.0 | 459.5 → 459.5 |
| Windows ARM64 | 6513.5 → 6537.5 | 4379.0 → 4405.5 | 12354.0 → 12404.5 | 459.5 → 459.5 |
| macOS arm64 | 6197.8 → 6235.6 | 5547.8 → 5585.5 | 5904.5 → 5941.0 | — |

## Distribution checks and limits

The Windows jobs exercise the native install protocol in isolated test locations, updater logic, shell integration, diagnostic report export and PE architecture. The macOS jobs verify application and extension architecture, AppKit, property lists and the Quick Look entry point. The installer is checked against the qualified application and extension. The three source kits are built separately. A release gate compares the unified production tree and source package payloads, checks the embedded Windows binaries and verifies upload hashes. The public release carries three installers and three platform-specific C++ source packages.

These runs used GitHub-hosted machines. They do not cover every physical camera, every processor family, a cold operating-system boot, monitor colour accuracy, or a manual install and removal on a personal machine. The Mac tests call the thumbnail provider directly for timing. Finder's cache and the physical display are outside that measurement. Windows installers have no publisher signature. The Mac app uses ad-hoc signing. The package has no Developer ID signature or notarisation.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.4.1) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52088500871)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files matched. The Windows updater selected the corresponding setup file for each architecture from 1.4.0 and skipped the update from 1.4.1.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.4.1-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.1/ClassicPhotoViewer-1.4.1-Windows-ARM64-source.zip) | 1728365 | `cc8d56154f31d23b66906985231778199b9b888ac07ba20a411bcd833e0687fb` |
| [ClassicPhotoViewer-1.4.1-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.1/ClassicPhotoViewer-1.4.1-Windows-x64-AMD64-source.zip) | 1730458 | `4339626fc3c2bffa0550ff19eeaa18c9d0318b2b95f2d446e2f71cf190d58bd7` |
| [ClassicPhotoViewer-1.4.1-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.1/ClassicPhotoViewer-1.4.1-macOS-Apple-silicon-arm64-source.zip) | 1573659 | `31b64d6a3694b2aa79915e0d3caacaf6088b264c7e69b136a204638118db1f23` |
| [ClassicPhotoViewer-1.4.1-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.1/ClassicPhotoViewer-1.4.1-macOS-Apple-silicon-arm64.pkg) | 6083563 | `bd7172ae1c56ea3d5e2b8afe897aba86a13837c376f7e0a4d9822ee2dd03d6a8` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.1/ClassicPhotoViewerSetup-arm64.exe) | 12702208 | `1290245a054cda3a40cdd30f12ec57789a181cac3e5b13273f6ef776c76d74ca` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.1/ClassicPhotoViewerSetup.exe) | 13605888 | `dbefccb83e86b31c1371ee3f84e66538df5fc1f9fa187e94cef5b5888e0fc666` |
