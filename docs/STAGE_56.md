# Classic Photo Viewer UI 1.5.1 · Stage 56

[Plan for stages 56–65](ROADMAP_AFTER_1.5.0.md) · [Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.5.1) · [Source build instructions](RELEASE_1.5.1_README.md#build-the-self-contained-source)

## What changed for users

Animated GIF, WebP and APNG frames reached the Mac viewer’s front image much closer to their target times. On the two hosted Apple M1 systems the median delay fell below one millisecond. The input delays, frame order and pixels stayed the same in the paired checks. Across 144 measured transitions per OS and version, the count more than five milliseconds late fell from 132 to zero on macOS 15 and from 136 to two on macOS 26.

| Hosted system | Median lateness, ms | 95th percentile, ms | First photo at launch, ms | First photo in a ready window, ms |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | 76.392 → 0.705 | 150.133 → 2.039 | 231.12 → 195.35 | 64.84 → 63.14 |
| macOS 26 arm64 | 128.969 → 0.415 | 150.575 → 1.738 | 325.31 → 292.70 | 111.90 → 117.43 |

All version comparisons run from 1.5.0 to 1.5.1 unless labelled otherwise. First-photo figures are geometric means of 15 file medians. The front image measurement stops before physical display refresh. It measures scheduling accuracy. The player retains the animation’s original timing instructions.

An additional 1.5.1 run on a different macOS 26 instance compared two scheduling methods. The timer won on median lateness and on the number of delays over 5 ms. The display link won on pooled p95. Both had outliers over 400 ms in that run. Occasional stalls remain possible.

### Costs and remaining variation

* The CPV-2 animation score rose 2.8% on macOS 15 and 2.4% on Windows ARM64. It fell 6.0% on macOS 26 and 2.1% on Windows AMD64. This benchmark measures decoder throughput separately from the viewer's scheduling. On macOS 26 the four overall CPV-2 scores ranged from 39,020 to 60,839 in 1.5.0 and from 35,458 to 62,517 in 1.5.1. The mean fell 6.0%. All runs enter the comparison.
* The short viewer test on macOS 26 used 14.8% less median active time for GIF and 2.6% less for WebP. APNG used 6.9% more. Opening a photo in an already running window took 4.95% longer on that host. PNG thumbnail results depended on request size and order. The individual results below include slower paths.
* The viewer moves some GIF, APNG and WebP decoding past initial display. Later passes can use more CPU. In the Linux core probe the median peak memory over two passes fell by 53.3% for GIF, 38.8% for WebP and 73.1% for APNG. The small vector cache trades first-pass time and memory for quicker repeats. In an additional paired test on macOS 26, preparing the 192-frame GIF dropped from 22.83 to 12.14 ms of CPU time. The next pass rose from 12.66 to 20.07 ms. For the 15-frame WebP and APNG, preparation fell from 18.33 to 1.80 ms and from 85.11 to 15.63 ms respectively. The second Lottie pass dropped from 0.249 to 0.007 ms for a short cached loop.
* All 1,228 registered tests passed in six build environments. The file checks below include 112,439 frames from 1,864 distinct animations. Their comparison found no changed pixels or skipped transitions against the native scalar path.

## Playback and first display

### Apple silicon

The [AppKit player](../ports/macos-arm64/main.cpp) uses a strict, one-shot dispatch timer on the main queue for animation. It checks the absolute deadline again at every wake-up. A process activity covering visible playback requests low latency while allowing idle system sleep. A pause, an occluded or minimised window, a new file request and the end of a timeline disarm playback. Still-image zoom and detail work retain the ordinary delayed timer. There is no polling loop in the production viewer.

The worker prepares frames serially. The queue targets three successors at delays up to 50 ms, two up to 100 ms and one up to 500 ms. It counts in-flight work and caps lookahead at the equivalent of 32 MiB of BGRA at the current canvas size. Large canvases, longer holds and images requiring detail rendering use deadline-driven preparation. This limit covers the queue only. The player, front image, composition scratch, retained frames and window server use additional memory.

Each surface carries its own frame index. Pause retains queued frames in order. A successful file switch drops the old queue, and an obsolete callback cannot publish into the new media session. A late frame leaves the last valid picture in place. The existing deadline calculation absorbs small delays and rebases after long stalls. The timer follows file timing independently of the refresh rate. Application publication and physical panel refresh remain separate measurements.

### Long animations on all three platforms

* The GIF viewer retains the first frame and a decoded prefix. Above a 40 MiB retained rectangle budget it can store LZW sub-blocks and palettes for subsequent rectangles. It expands indices and interlace passes on demand, then applies the original transparency and disposal rules.
* For APNG sequences longer than 12 frames the viewer can keep compressed frame data after a 32 MiB decoded prefix. It also defers rectangles that would cross the 128 MiB aggregate limit. It validates the chunk structure and CRCs, owns split data and verifies compressed samples before changing the current canvas. Full SOURCE replacements can use a single expansion surface. Mixed rectangles still use the disposal canvas.
* Complete WebP sequences longer than 12 frames with over 32 MiB of decoded rectangles can transfer their original input to the streaming player sooner. Damaged-prefix recovery keeps its previous policy. The short-loop paths retain their fast replacements and compact identical rows where applicable.
* Existing file, frame-count, per-image and canvas bounds still apply. Deferred entropy errors can surface during playback. A late failure stops at the last usable picture. Opening the first frame does not certify the remaining file. The strict raw decoders keep their previous limits. CPV-2 remains selected by default and the inputs and scoring rules for CPV-2 and CPV-3 are unchanged.

### Repeated vector samples, PNG and thumbnails

Short looping Lottie, TGS and dotLottie scenes can retain up to 256 samples if a complete uncompressed pass fits 24 MiB. Equal held samples share storage. The player releases the cache if allocation fails and continues drawing. SVG retains the first sample’s timeline information. Held samples advance the playback clock without redoing the window pixel transfer. SVG, SVGZ and Lottie keep their native renderers.

An intact RGB or grayscale PNG with no transparency key can carry a known-opaque flag to the Mac display path. This avoids an extra alpha scan. Recovery paths do not set the flag. Windows ARM64 can use the same NEON reduction for moderate PNG downscales as Apple silicon. For RGBA strips on both ARM64 targets, sample bytes only choose whether to try the opaque path. It must verify every alpha value before writing the result. Mixed alpha falls back to full weighted accumulation. The filter, bounds and rounding rules are unchanged.

All production changes use the project’s native C++23 code. The application still uses operating system APIs for windows, scheduling and presentation. No external image decoder, test corpus or runtime service was added.

## File-level regression

Tests in this section ran through the portable C++ core on Linux AMD64. They overlap, so adding the totals would count some files more than once. Size checks use 96, 128, 256, 512 and 1,024 pixel bounding boxes unless specified. Matching a recorded rejection means the input stayed unsupported or invalid.

| Motion family | Unique files | Frames per complete pass |
| --- | ---: | ---: |
| GIF | 681 | 39,771 |
| Animated WebP | 651 | 37,036 |
| APNG | 532 | 35,632 |
| **Total** | **1,864** | **112,439** |

[Playback verification](../tools/stage48_playback.cpp) compares the viewer path with the same project's serial scalar path at every frame and the first loop boundary. It checks dimensions, every BGRA byte, frame index, delay, presentation time, completed plays and finished state. The [image probe](../tools/stage42_replay.cpp) checks first display and thumbnail fingerprints, with the APNG player selected for animated PNGs. The [original set](stage48-motion.jsonl) and [prior additions](stage48-additional.jsonl) account for 1,485 files. The [Stage 55 manifest](stage55-motion.jsonl) adds 379, including 72 APNGs and 307 animated WebPs. Each file has a source URL, length and SHA-256. The six still images from the [WebP comparison page](../tests/p52_ytlr.csv) were decoded with thumbnails separately.

The scalar comparison checks agreement between the optimised viewer and the serial reference path. It does not establish conformance to an independent decoder for every possible animation.

* The [general corpus](../tests/compatibility_corpus.jsonl) matched all 2,736 expected outcomes for display or playback and a 256 px thumbnail. It covers 35,712,662,275 input bytes. Both paths returned images for 2,718 files. This includes 25 partial images, four base layers and two posters. The remaining 18 were expected rejections.
* For 100 JPEG XL inputs, the scalar and automatic paths matched at full size and the five thumbnail sizes, including 91 images and nine expected rejections. The scalar comparison allows up to 1,200 seconds for each file.
* [Nikon ND2](stage54-nd2.jsonl) matched the previous results across 106 distinct files totalling 12,561,171,475 bytes, including selected pages and five thumbnail sizes. The scientific, medical and texture replay matched all 1,193 sets of dimensions and fingerprints. Its main pass displayed 1,013 and produced 1,012 first-size thumbnails. The largest [XISF](stage43-xisf.jsonl) also passed the large-file thumbnail path.
* The [document comparison](stage53-documents.jsonl) preserved the expected output for 3,155 files, including 2,047 PDFs. It reproduced 2,599 displayed results and 556 rejections. This checks the recorded views of the files. It does not certify all pages or the fidelity of every font.
* The [vector and additional animation replay](stage51-vectors.jsonl) covered 1,443 records. The [artwork replay](stage52-artwork.jsonl) covered 256 inputs. The [layer set](stage52-layers.jsonl) covered 558 records and 773 original and derived cases, including recompressed and preview-stripped variants. There were 496 layered renders, 247 merged images, 21 previews, six regular images and three rejections.

## Native regression

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 208 | 0 |
| Windows ARM64 | 208 | 0 |
| macOS 15 arm64 | 204 | 0 |
| Linux x64 | 202 | 0 |
| Linux ARM64 | 202 | 0 |
| macOS 26 arm64 | 204 | 0 |
| **Total** | **1228** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

## Performance

The reference is 1.5.0. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.5.1. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V45 96-Core Processor | 28954.21 → 29981.66 (+3.5%) | 36077.01 → 36792.23 (+2.0%) | 151196.89 → 148012.29 (-2.1%) | 34913.56 → 35899.46 (+2.8%) | 538.12 → 538.31 (+0.0%) |
| Windows ARM64 | Cobalt 200 | 31561.61 → 31497.09 (-0.2%) | 36739.55 → 37230.88 (+1.3%) | 167345.18 → 171348.95 (+2.4%) | 37861.12 → 37939.11 (+0.2%) | 544.72 → 546.15 (+0.3%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 33404.52 → 34300.41 (+2.7%) | 38218.69 → 41363.43 (+8.2%) | 142351.36 → 146392.49 (+2.8%) | 39100.10 → 40383.39 (+3.3%) | 806.40 → 808.40 (+0.2%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 44422.85 → 41365.04 (-6.9%) | 49432.06 → 49823.92 (+0.8%) | 187369.78 → 176121.05 (-6.0%) | 51822.13 → 48688.93 (-6.0%) | 900.67 → 905.85 (+0.6%) |

## Animation presentation on Apple silicon

The [AppKit check](../tools/stage55_clock.cpp) records each assignment of the front image in an instrumented build. The 1.5.1 probe reads the index carried by the published surface since the worker can already be ahead of it. Pixel readback and checksums run after timing. It holds playback paused, then records when the front image changes relative to its scheduled deadline over two full loops. Both versions run twice each in A B B A order on each OS. Each row covers 48 transitions per version. The checks reject early transitions, missing frames, a changed frame while paused or mismatched frame CRCs across builds or loops. These are application publication times on hosted Macs. Physical panel scanout, refresh cadence and power use are outside this measurement. Lower is better.

| Host | Animation | Median lateness ms | p95 ms | Over 5 ms |
| --- | --- | ---: | ---: | ---: |
| macOS 15 | GIF | 55.076 → 0.559 (-99.0%) | 150.026 → 2.039 (-98.6%) | 37 → 0 |
| macOS 15 | WebP | 87.167 → 1.175 (-98.7%) | 150.351 → 2.083 (-98.6%) | 47 → 0 |
| macOS 15 | APNG | 83.920 → 0.551 (-99.3%) | 150.032 → 1.620 (-98.9%) | 48 → 0 |
| macOS 15 | **Combined** | 76.392 → 0.705 (-99.1%) | 150.133 → 2.039 (-98.6%) | 132 → 0 |
| macOS 26 | GIF | 111.510 → 0.373 (-99.7%) | 150.575 → 2.028 (-98.7%) | 43 → 2 |
| macOS 26 | WebP | 145.771 → 0.483 (-99.7%) | 151.180 → 1.208 (-99.2%) | 48 → 0 |
| macOS 26 | APNG | 108.912 → 0.379 (-99.7%) | 150.432 → 1.738 (-98.8%) | 45 → 0 |
| macOS 26 | **Combined** | 128.969 → 0.415 (-99.7%) | 150.575 → 1.738 (-98.8%) | 136 → 2 |

### Preparation and memory

The [split measurement](../tools/stage55_motion.cpp) uses the same three 12-frame CPV-2 sequences in native C++. Each version runs in four processes with nine measurements per sequence per process. The table compares the 1.5.0 and 1.5.1 viewer paths, including compact-frame expansion. Prepare includes the player and the first image. Active time sums preparation and the next eleven advances inside each run, with no waiting, drawing or hashing on the clock. RSS is the median resident size sampled with the player alive after the last frame. It includes allocator state from earlier sequences. CPV-2 timing in the separate table uses the public decoders and the unchanged benchmark rules. Both paths must match every recorded image digest. Expanding compact rows shifts some work to later frames on the worker queue. Percentage changes are omitted for baselines below 0.01 ms.

| Host | Sequence | Prepare ms | Eleven advances ms | Active median ms | Active p95 ms | RSS MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | GIF | 1.752 → 1.619 (-7.6%) | 0.734 → 0.758 (+3.3%) | 2.614 → 2.407 (-7.9%) | 4.649 → 5.959 (+28.2%) | 25.227 → 24.977 (-1.0%) |
| macOS 15 | WebP | 13.278 → 13.503 (+1.7%) | 2.121 → 2.048 (-3.4%) | 15.482 → 15.508 (+0.2%) | 22.606 → 20.951 (-7.3%) | 91.977 → 93.086 (+1.2%) |
| macOS 15 | APNG | 21.152 → 20.883 (-1.3%) | 2.116 → 2.155 (+1.9%) | 23.248 → 23.549 (+1.3%) | 29.521 → 36.802 (+24.7%) | 138.008 → 137.484 (-0.4%) |
| macOS 26 | GIF | 1.119 → 0.937 (-16.2%) | 0.482 → 0.435 (-9.7%) | 1.659 → 1.413 (-14.8%) | 3.894 → 3.269 (-16.1%) | 18.406 → 18.406 (+0.0%) |
| macOS 26 | WebP | 7.822 → 7.516 (-3.9%) | 1.776 → 1.633 (-8.1%) | 9.588 → 9.340 (-2.6%) | 14.916 → 11.249 (-24.6%) | 84.984 → 84.953 (-0.0%) |
| macOS 26 | APNG | 16.657 → 18.073 (+8.5%) | 1.748 → 1.925 (+10.2%) | 18.577 → 19.868 (+6.9%) | 31.881 → 32.954 (+3.4%) | 124.539 → 122.898 (-1.3%) |

### Display synchronisation compared with the release clock

One 1.5.1 test binary on [macOS 26.7.3 · Apple M1 (Virtual)](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52322962466) compared the [AppKit display link](../tools/stage56_refresh.inc) with the strict deadline timer. It used the same view, input bytes, activity, lookahead, worker completion and deadline checks. The run order was timer, link, link, timer. Only the scheduling source changed. All frame indices and CRCs agreed. Values below are milliseconds late at the front image assignment. The direction is **display link → release timer**, both on 1.5.1.

| Animation | Median ms | p95 ms | Over 5 ms |
| --- | ---: | ---: | ---: |
| GIF | 5.263 → 0.114 | 17.007 → 0.512 | 28 → 1 |
| WebP | 6.485 → 0.128 | 28.976 → 75.509 | 37 → 13 |
| APNG | 10.785 → 0.094 | 11.675 → 0.395 | 48 → 0 |
| **All inputs** | 10.435 → 0.111 | 20.692 → 42.533 | 113 → 14 |

The release keeps the timer. It reduced the number of frames delayed by more than 5 ms in all three inputs. WebP had a higher p95 with the timer. Eight of the ten WebP delays over 20 ms with the timer were in the first process. The worst single transition in this run was 448.9 ms late on the display link and 464.7 ms late on the timer. Both were GIF transitions. The paired 1.5.0 vs 1.5.1 run on the other macOS 26 instance above had a maximum of 45.3 ms for the release timer. These runs have different host conditions. No outliers were dropped.

An AppKit display callback is paced by the virtual display. A deadline timer can request a change between refreshes. The comparison measures readiness in the app. It cannot determine the instant a user sees that frame on a physical display.

## Time to first display

The [test entry point](../tools/stage52_paint.cpp) calls the original AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The test uses a disposable checkout. The release contains no timing entry point. The command-line test supplies a file at process entry. The deferred test supplies the name through a test environment variable and requests the file immediately after AppKit finishes launching. Earlier tests which passed the file on the command line could let AppKit request it ahead of the test callback. This version checks that there has been no earlier request. Compare versions within this run. It reports both the total time and the portion after the request. The ready-window test pumps the event loop for 350 ms before requesting the first file. For each scenario and input, eight fresh processes run in a balanced order. Each cell gives the median of four times in ms per version. Timing starts inside the C++ entry point and ends when the AppKit display call returns. The filesystem cache stays enabled. This excludes earlier loader work and physical monitor latency.

The summary is the geometric mean of 15 per-file medians. A separate pooled p95 uses the nearest rank across the 60 individual times per build and scenario. The additional GIF row covers its first frame and stays outside both aggregates. Lower times are better.

### macOS 15 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52317934628)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 261.83 → 219.97 (-15.99%) | 184.87 → 153.79 (-16.81%) | 59.25 → 46.04 (-22.29%) | 69.45 → 66.45 (-4.32%) |
| JPEG 24 MP progressive | 354.68 → 291.54 (-17.80%) | 224.52 → 205.33 (-8.55%) | 131.40 → 124.16 (-5.51%) | 209.47 → 181.07 (-13.56%) |
| JPEG 48 MP baseline | 243.44 → 202.15 (-16.96%) | 164.93 → 145.46 (-11.81%) | 64.86 → 64.78 (-0.13%) | 84.58 → 90.27 (+6.73%) |
| PNG 4 MP RGB | 218.77 → 170.41 (-22.11%) | 146.10 → 126.31 (-13.55%) | 37.93 → 36.79 (-3.02%) | 11.78 → 10.90 (-7.50%) |
| PNG 12 MP RGBA | 182.36 → 129.08 (-29.22%) | 151.56 → 125.25 (-17.36%) | 44.77 → 44.70 (-0.14%) | 56.71 → 54.92 (-3.16%) |
| WebP 4 MP lossless | 171.40 → 146.06 (-14.78%) | 191.53 → 160.94 (-15.97%) | 42.54 → 41.98 (-1.33%) | 12.66 → 10.16 (-19.73%) |
| WebP 12 MP lossy | 207.41 → 165.71 (-20.10%) | 247.00 → 223.84 (-9.38%) | 97.51 → 98.08 (+0.58%) | 95.44 → 94.25 (-1.24%) |
| HEIC 12 MP 8-bit | 188.84 → 163.01 (-13.68%) | 252.69 → 212.10 (-16.06%) | 97.59 → 100.24 (+2.71%) | 84.99 → 89.19 (+4.95%) |
| HEIC 48 MP 10-bit | 425.56 → 387.86 (-8.86%) | 475.24 → 450.54 (-5.20%) | 326.69 → 339.80 (+4.01%) | 304.80 → 317.54 (+4.18%) |
| AVIF 4 MP 8-bit | 238.14 → 209.30 (-12.11%) | 364.82 → 280.77 (-23.04%) | 156.26 → 139.46 (-10.75%) | 119.69 → 122.81 (+2.60%) |
| AVIF 12 MP 10-bit | 352.81 → 308.50 (-12.56%) | 476.55 → 431.34 (-9.49%) | 300.59 → 265.67 (-11.62%) | 243.32 → 247.07 (+1.54%) |
| JPEG XL 12 MP lossy | 178.21 → 174.56 (-2.05%) | 268.02 → 236.12 (-11.90%) | 69.93 → 76.73 (+9.71%) | 43.83 → 39.51 (-9.85%) |
| JPEG XL 24 MP lossless | 198.13 → 175.29 (-11.53%) | 301.31 → 277.35 (-7.95%) | 93.71 → 99.39 (+6.06%) | 44.18 → 50.35 (+13.98%) |
| GIF 800 x 600 | 177.04 → 176.13 (-0.51%) | 234.71 → 213.54 (-9.02%) | 49.20 → 58.06 (+17.99%) | 6.80 → 11.01 (+61.80%) |
| BMP 12 MP | 194.72 → 174.87 (-10.19%) | 236.57 → 197.35 (-16.58%) | 67.75 → 60.80 (-10.25%) | 21.09 → 20.97 (-0.53%) |
| BMP 48 MP | 192.61 → 152.77 (-20.68%) | 291.52 → 211.78 (-27.35%) | 82.44 → 70.34 (-14.67%) | 49.24 → 45.31 (-7.98%) |
| **Geometric mean** | 231.12 → 195.35 (-15.47%) | 248.16 → 212.77 (-14.26%) | 89.67 → 85.95 (-4.15%) | 64.84 → 63.14 (-2.62%) |
| **Pooled p95** | 400.06 → 377.90 (-5.54%) | 481.49 → 446.23 (-7.32%) | 324.52 → 311.92 (-3.88%) | 296.63 → 307.54 (+3.68%) |

The 64 launches with a command-line file generated 64 open requests in 1.5.0 and 64 in 1.5.1. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

### macOS 26 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52317934614)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 373.40 → 254.06 (-31.96%) | 392.27 → 349.80 (-10.83%) | 144.01 → 131.27 (-8.85%) | 87.72 → 88.10 (+0.43%) |
| JPEG 24 MP progressive | 322.63 → 287.42 (-10.91%) | 536.48 → 471.44 (-12.12%) | 301.49 → 249.43 (-17.27%) | 213.60 → 209.38 (-1.97%) |
| JPEG 48 MP baseline | 379.02 → 335.38 (-11.51%) | 1046.20 → 1128.87 (+7.90%) | 251.85 → 242.58 (-3.68%) | 234.22 → 213.60 (-8.80%) |
| PNG 4 MP RGB | 244.33 → 227.11 (-7.05%) | 265.27 → 256.41 (-3.34%) | 64.38 → 65.78 (+2.17%) | 30.78 → 35.95 (+16.80%) |
| PNG 12 MP RGBA | 299.92 → 231.99 (-22.65%) | 303.07 → 264.73 (-12.65%) | 115.54 → 102.47 (-11.31%) | 92.34 → 92.81 (+0.51%) |
| WebP 4 MP lossless | 209.25 → 197.04 (-5.83%) | 208.23 → 208.91 (+0.33%) | 51.55 → 50.13 (-2.76%) | 28.18 → 34.78 (+23.41%) |
| WebP 12 MP lossy | 244.91 → 241.78 (-1.28%) | 379.89 → 303.93 (-20.00%) | 161.83 → 129.73 (-19.84%) | 130.84 → 127.93 (-2.22%) |
| HEIC 12 MP 8-bit | 244.87 → 244.06 (-0.33%) | 328.16 → 304.32 (-7.27%) | 127.75 → 118.06 (-7.58%) | 113.35 → 118.00 (+4.10%) |
| HEIC 48 MP 10-bit | 1124.66 → 1032.99 (-8.15%) | 1114.60 → 1158.03 (+3.90%) | 404.47 → 388.52 (-3.94%) | 393.94 → 405.19 (+2.86%) |
| AVIF 4 MP 8-bit | 257.23 → 243.67 (-5.27%) | 349.57 → 269.73 (-22.84%) | 136.36 → 123.47 (-9.45%) | 128.24 → 138.50 (+8.00%) |
| AVIF 12 MP 10-bit | 382.96 → 340.32 (-11.13%) | 410.36 → 395.68 (-3.58%) | 240.24 → 238.41 (-0.76%) | 226.13 → 239.26 (+5.80%) |
| JPEG XL 12 MP lossy | 272.46 → 259.79 (-4.65%) | 246.26 → 246.48 (+0.09%) | 85.32 → 86.78 (+1.71%) | 67.81 → 79.17 (+16.75%) |
| JPEG XL 24 MP lossless | 341.21 → 293.68 (-13.93%) | 393.81 → 319.20 (-18.94%) | 174.56 → 142.59 (-18.32%) | 112.66 → 125.02 (+10.97%) |
| GIF 800 x 600 | 228.14 → 215.32 (-5.62%) | 226.70 → 192.56 (-15.06%) | 38.49 → 38.88 (+1.03%) | 21.18 → 23.69 (+11.85%) |
| BMP 12 MP | 272.34 → 279.41 (+2.59%) | 252.98 → 224.97 (-11.07%) | 79.79 → 77.83 (-2.46%) | 58.91 → 59.97 (+1.80%) |
| BMP 48 MP | 410.59 → 361.93 (-11.85%) | 414.19 → 399.47 (-3.56%) | 235.88 → 212.96 (-9.72%) | 201.46 → 202.48 (+0.51%) |
| **Geometric mean** | 325.31 → 292.70 (-10.02%) | 390.42 → 359.15 (-8.01%) | 146.95 → 135.60 (-7.72%) | 111.90 → 117.43 (+4.95%) |
| **Pooled p95** | 1086.77 → 842.51 (-22.48%) | 1066.99 → 1168.89 (+9.55%) | 366.39 → 380.07 (+3.73%) | 378.01 → 377.01 (-0.26%) |

The 64 launches with a command-line file generated 64 open requests in 1.5.0 and 64 in 1.5.1. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

## macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.5.0 → 1.5.1. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 | 1465.8 → 1459.9 (-0.40%) | 627.5 → 621.4 (-0.97%) | 241.0 → 240.6 (-0.15%) | 1301.5 → 1276.2 (-1.95%) |
| macOS 26 | 1107.7 → 1144.4 (+3.31%) | 434.7 → 437.9 (+0.72%) | 209.7 → 207.9 (-0.84%) | 1122.1 → 1110.3 (-1.05%) |

## Opening files through the Apple viewer

The [file probe](../tools/stage25_mac_io.cpp) opens each input through the viewer’s native Media constructor. Each case ran in both orders, one alternating group per input. This is a different measurement from decoding the entire in-memory CPV-2 suite or starting the viewer and drawing through AppKit. Times are in ms. SD is the population standard deviation across four run medians. The repeated p95 is the mean of the slowest of five opens in each run.

### macOS 15 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 67.51 → 71.98 (+6.6%) | 0.59 → 0.54 (-7.3%) | 0.83 → 0.98 (+17.7%) | 0.19 → 0.04 |
| JPEG 24 MP progressive | 195.59 → 198.20 (+1.3%) | 167.91 → 174.05 (+3.7%) | 189.14 → 185.39 (-2.0%) | 11.40 → 19.08 |
| JPEG 48 MP baseline | 78.24 → 80.01 (+2.3%) | 73.94 → 77.51 (+4.8%) | 85.77 → 81.73 (-4.7%) | 11.38 → 16.52 |
| PNG 4 MP RGB | 19.67 → 17.09 (-13.2%) | 0.07 → 0.07 (-0.2%) | 0.11 → 0.13 (+14.1%) | 0.01 → 0.01 |
| PNG 12 MP RGBA | 42.53 → 45.72 (+7.5%) | 0.75 → 0.84 (+11.6%) | 1.13 → 1.36 (+20.3%) | 0.08 → 0.21 |
| WebP 4 MP lossless | 15.22 → 11.30 (-25.7%) | 0.14 → 0.13 (-9.7%) | 0.23 → 0.24 (+7.7%) | 0.04 → 0.01 |
| WebP 12 MP lossy | 112.94 → 106.75 (-5.5%) | 0.26 → 0.29 (+12.7%) | 0.45 → 0.43 (-5.0%) | 0.08 → 0.13 |
| HEIC 12 MP 8-bit | 107.27 → 94.60 (-11.8%) | 0.09 → 0.08 (-11.2%) | 0.13 → 0.17 (+33.9%) | 0.02 → 0.01 |
| HEIC 48 MP 10-bit | 321.65 → 318.33 (-1.0%) | 319.69 → 305.31 (-4.5%) | 351.89 → 328.57 (-6.6%) | 35.38 → 18.39 |
| AVIF 4 MP 8-bit | 107.91 → 112.13 (+3.9%) | 0.07 → 0.06 (-16.8%) | 0.13 → 0.09 (-26.8%) | 0.01 → 0.01 |
| AVIF 12 MP 10-bit | 225.81 → 249.98 (+10.7%) | 0.16 → 0.15 (-6.2%) | 0.25 → 0.24 (-4.2%) | 0.01 → 0.00 |
| JPEG XL 12 MP lossy | 31.18 → 33.61 (+7.8%) | 0.14 → 0.13 (-11.5%) | 0.23 → 0.21 (-5.9%) | 0.04 → 0.01 |
| JPEG XL 24 MP lossless | 40.76 → 37.36 (-8.3%) | 29.23 → 28.60 (-2.1%) | 34.79 → 31.44 (-9.6%) | 0.95 → 0.99 |
| BMP 12 MP | 19.16 → 21.79 (+13.7%) | 7.68 → 7.25 (-5.7%) | 8.60 → 7.68 (-10.6%) | 0.52 → 0.56 |
| BMP 48 MP | 80.34 → 61.02 (-24.0%) | 26.75 → 26.37 (-1.4%) | 41.43 → 30.97 (-25.3%) | 0.81 → 0.88 |

### macOS 26 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 37.16 → 40.86 (+10.0%) | 0.30 → 0.34 (+11.7%) | 0.45 → 0.62 (+39.8%) | 0.01 → 0.02 |
| JPEG 24 MP progressive | 128.43 → 129.00 (+0.4%) | 109.67 → 108.24 (-1.3%) | 121.83 → 122.06 (+0.2%) | 4.26 → 4.23 |
| JPEG 48 MP baseline | 66.01 → 71.67 (+8.6%) | 48.08 → 51.73 (+7.6%) | 70.96 → 84.15 (+18.6%) | 5.84 → 9.64 |
| PNG 4 MP RGB | 26.79 → 6.03 (-77.5%) | 0.06 → 0.06 (-12.8%) | 0.08 → 0.08 (-3.4%) | 0.01 → 0.01 |
| PNG 12 MP RGBA | 35.43 → 42.72 (+20.6%) | 0.45 → 0.54 (+18.6%) | 0.65 → 0.76 (+16.9%) | 0.01 → 0.13 |
| WebP 4 MP lossless | 11.15 → 2.57 (-77.0%) | 0.13 → 0.12 (-3.3%) | 0.21 → 0.19 (-11.1%) | 0.02 → 0.01 |
| WebP 12 MP lossy | 76.97 → 77.26 (+0.4%) | 0.17 → 0.16 (-7.7%) | 0.19 → 0.23 (+24.2%) | 0.01 → 0.01 |
| HEIC 12 MP 8-bit | 75.06 → 64.76 (-13.7%) | 0.08 → 0.09 (+5.8%) | 0.11 → 0.11 (+1.5%) | 0.01 → 0.01 |
| HEIC 48 MP 10-bit | 244.50 → 265.69 (+8.7%) | 231.40 → 231.85 (+0.2%) | 295.81 → 246.25 (-16.8%) | 30.14 → 32.23 |
| AVIF 4 MP 8-bit | 110.37 → 100.72 (-8.7%) | 0.05 → 0.06 (+2.3%) | 0.08 → 0.07 (-5.5%) | 0.01 → 0.00 |
| AVIF 12 MP 10-bit | 183.86 → 190.15 (+3.4%) | 0.15 → 0.16 (+8.6%) | 0.16 → 0.18 (+10.0%) | 0.01 → 0.01 |
| JPEG XL 12 MP lossy | 23.43 → 19.97 (-14.8%) | 0.12 → 0.12 (+1.2%) | 0.14 → 0.14 (+4.8%) | 0.01 → 0.02 |
| JPEG XL 24 MP lossless | 34.77 → 35.20 (+1.2%) | 22.06 → 23.50 (+6.5%) | 28.84 → 27.31 (-5.3%) | 3.28 → 3.26 |
| BMP 12 MP | 13.69 → 23.40 (+70.9%) | 4.72 → 5.11 (+8.2%) | 5.50 → 5.79 (+5.3%) | 1.06 → 0.89 |
| BMP 48 MP | 40.09 → 74.41 (+85.6%) | 17.30 → 15.80 (-8.7%) | 21.61 → 19.36 (-10.4%) | 1.66 → 1.89 |

## Apple silicon file and thumbnail latency

The interleaved comparison uses the [desktop file interfaces](../tools/stage25_mac_io.cpp) in fresh processes. The four generated CPV-2 files are identical for both versions. No input generation, comparison, process start or drawing time is in these measurements. OS cache stays on. For each file the two builds alternate in a balanced order with six processes per version. The JPEG XL decoding changes in this run are identical to the release. Subsequent scientific container changes are included in full regression.

Each cell shows 1.5.0 → 1.5.1 in milliseconds unless noted. First open includes reading the file. Repeat uses the next five opens in the same process. A 64 MiB decoded-image budget means the large files generally require another decode. The first thumbnail measurement at each size is a cache miss. Repeat times include rereading and comparing the complete compressed file before returning a cached bitmap. A new Quick Look process or another file can prevent reuse.

### macOS 15

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52317934628)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 71.06 → 76.14 (+7.16%) | 78.03 → 107.30 (+37.50%) | 0.0704 → 0.0754 (+7.04%) | 179.20 → 179.45 (+0.14%) |
| HEIC 48 MP, 10-bit | 283.68 → 278.21 (-1.93%) | 295.95 → 315.83 (+6.72%) | 280.0955 → 273.6555 (-2.30%) | 356.98 → 357.02 (+0.01%) |
| JPEG XL 12 MP, VarDCT | 27.58 → 24.32 (-11.84%) | 35.63 → 25.36 (-28.83%) | 0.1577 → 0.1502 (-4.78%) | 122.94 → 124.20 (+1.02%) |
| JPEG XL 24 MP, Modular | 32.14 → 30.51 (-5.09%) | 38.26 → 32.10 (-16.11%) | 29.1527 → 29.0093 (-0.49%) | 108.88 → 108.36 (-0.48%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 76.70 → 72.80 (-5.09%) | 94.42 → 97.79 (+3.57%) | 0.0132 → 0.0136 (+3.16%) | 0.0813 → 0.0716 (-11.87%) |
| HEIC 12 MP, 8-bit | 128 | 76.24 → 69.89 (-8.32%) | 89.19 → 89.50 (+0.35%) | 0.0135 → 0.0141 (+4.33%) | 0.0674 → 0.0841 (+24.93%) |
| HEIC 12 MP, 8-bit | 256 | 70.71 → 73.88 (+4.48%) | 97.59 → 94.66 (-3.00%) | 0.0162 → 0.0162 (-0.26%) | 0.0856 → 0.1004 (+17.25%) |
| HEIC 12 MP, 8-bit | 512 | 72.75 → 76.17 (+4.70%) | 86.08 → 100.82 (+17.13%) | 0.0270 → 0.0276 (+2.16%) | 0.1484 → 0.1524 (+2.69%) |
| HEIC 12 MP, 8-bit | 1024 | 76.81 → 77.82 (+1.32%) | 86.70 → 96.46 (+11.26%) | 0.2743 → 0.2503 (-8.76%) | 0.3654 → 0.3825 (+4.67%) |
| JPEG XL 12 MP, VarDCT | 96 | 27.04 → 25.46 (-5.82%) | 32.36 → 28.60 (-11.62%) | 0.0364 → 0.0366 (+0.63%) | 0.1753 → 0.1480 (-15.54%) |
| JPEG XL 12 MP, VarDCT | 128 | 25.12 → 24.20 (-3.66%) | 33.30 → 28.04 (-15.80%) | 0.0418 → 0.0611 (+46.12%) | 0.1345 → 0.1513 (+12.45%) |
| JPEG XL 12 MP, VarDCT | 256 | 26.33 → 25.27 (-4.01%) | 32.21 → 28.05 (-12.89%) | 0.0386 → 0.0374 (-3.23%) | 0.2016 → 0.1410 (-30.06%) |
| JPEG XL 12 MP, VarDCT | 512 | 28.26 → 25.88 (-8.41%) | 32.59 → 34.00 (+4.31%) | 0.0534 → 0.0558 (+4.45%) | 0.2531 → 0.2009 (-20.60%) |
| JPEG XL 12 MP, VarDCT | 1024 | 34.54 → 30.16 (-12.67%) | 39.16 → 32.14 (-17.90%) | 0.3402 → 0.3164 (-7.00%) | 0.6292 → 0.4703 (-25.25%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### macOS 26

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52317934614)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 62.44 → 61.13 (-2.09%) | 84.52 → 73.09 (-13.52%) | 0.0809 → 0.0788 (-2.60%) | 136.55 → 136.52 (-0.02%) |
| HEIC 48 MP, 10-bit | 225.07 → 230.82 (+2.55%) | 241.10 → 253.84 (+5.28%) | 203.8180 → 199.9965 (-1.87%) | 346.64 → 346.57 (-0.02%) |
| JPEG XL 12 MP, VarDCT | 23.03 → 23.85 (+3.55%) | 26.94 → 28.71 (+6.57%) | 0.1432 → 0.1398 (-2.36%) | 111.24 → 111.22 (-0.02%) |
| JPEG XL 24 MP, Modular | 32.04 → 32.45 (+1.27%) | 32.61 → 41.04 (+25.85%) | 24.5566 → 25.4548 (+3.66%) | 108.43 → 108.38 (-0.04%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 52.93 → 54.29 (+2.56%) | 54.79 → 58.08 (+6.00%) | 0.0160 → 0.0159 (-0.52%) | 0.0966 → 0.0940 (-2.76%) |
| HEIC 12 MP, 8-bit | 128 | 51.87 → 52.40 (+1.02%) | 52.56 → 55.37 (+5.36%) | 0.0157 → 0.0157 (-0.13%) | 0.0860 → 0.0861 (+0.12%) |
| HEIC 12 MP, 8-bit | 256 | 54.28 → 56.82 (+4.68%) | 57.15 → 59.29 (+3.75%) | 0.0193 → 0.0179 (-7.33%) | 0.0982 → 0.0953 (-2.97%) |
| HEIC 12 MP, 8-bit | 512 | 51.79 → 53.48 (+3.26%) | 53.42 → 62.79 (+17.54%) | 0.0283 → 0.0319 (+12.43%) | 0.1718 → 0.1662 (-3.25%) |
| HEIC 12 MP, 8-bit | 1024 | 59.38 → 58.00 (-2.32%) | 65.44 → 63.65 (-2.74%) | 0.0958 → 0.0983 (+2.59%) | 0.1756 → 0.2026 (+15.35%) |
| JPEG XL 12 MP, VarDCT | 96 | 22.48 → 22.06 (-1.90%) | 28.89 → 24.58 (-14.92%) | 0.0441 → 0.0445 (+0.80%) | 0.1416 → 0.1181 (-16.62%) |
| JPEG XL 12 MP, VarDCT | 128 | 20.99 → 21.32 (+1.58%) | 23.55 → 25.18 (+6.93%) | 0.0359 → 0.0452 (+26.09%) | 0.1225 → 0.1461 (+19.28%) |
| JPEG XL 12 MP, VarDCT | 256 | 24.64 → 25.47 (+3.39%) | 30.29 → 26.57 (-12.30%) | 0.0391 → 0.0384 (-1.86%) | 0.1485 → 0.1447 (-2.58%) |
| JPEG XL 12 MP, VarDCT | 512 | 21.71 → 22.59 (+4.06%) | 24.21 → 24.59 (+1.55%) | 0.0525 → 0.1103 (+110.12%) | 0.1678 → 0.3549 (+111.59%) |
| JPEG XL 12 MP, VarDCT | 1024 | 26.46 → 29.98 (+13.28%) | 33.10 → 31.98 (-3.39%) | 0.1229 → 0.1227 (-0.12%) | 0.4139 → 0.4489 (+8.46%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### Public HEIC and JPEG XL files on macOS 15

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52317934628) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 129.28 → 134.32 (+3.90%) | 7.47 → 7.24 (-3.06%) | 0.2479 → 0.2015 (-18.69%) |
| HEIC 381c81913d9f | 8000×6000 | 1076.71 → 1012.90 (-5.93%) | 1092.67 → 1122.91 (+2.77%) | 1077.2900 → 1098.4300 (+1.96%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 299.06 → 277.26 (-7.29%) | 293.10 → 302.52 (+3.21%) | 0.2806 → 0.3527 (+25.69%) |
| HEIC d4ca85af5574 | 4032×3024 | 575.45 → 530.51 (-7.81%) | 8.07 → 8.33 (+3.24%) | 7.9260 → 8.2641 (+4.27%) |
| HEIC 183072b6bdb7 | 3024×4032 | 860.25 → 907.57 (+5.50%) | 850.12 → 883.39 (+3.91%) | 848.5265 → 854.8960 (+0.75%) |
| HEIC 4a604f5f28de | 3000×4000 | 112.08 → 111.76 (-0.29%) | 4.03 → 4.23 (+5.11%) | 3.5649 → 3.6658 (+2.83%) |
| HEIC 6a185aa94b51 | 7008×4672 | 2214.91 → 2069.36 (-6.57%) | 126.92 → 111.18 (-12.41%) | 130.1060 → 104.7475 (-19.49%) |
| HEIC 7d677d740f93 | 3024×4032 | 550.33 → 551.98 (+0.30%) | 540.59 → 594.23 (+9.92%) | 550.9185 → 615.4180 (+11.71%) |
| JXL 69d2f377330a | 2268×1512 | 410.76 → 444.44 (+8.20%) | 422.54 → 431.08 (+2.02%) | 0.6235 → 0.5731 (-8.08%) |
| JXL e1772c603a30 | 2268×1512 | 440.75 → 380.93 (-13.57%) | 456.23 → 388.86 (-14.77%) | 0.8091 → 0.7208 (-10.91%) |
| JXL a30abf0a98a7 | 2268×1512 | 467.47 → 440.36 (-5.80%) | 419.79 → 447.19 (+6.53%) | 1.0228 → 1.6438 (+60.71%) |
| JXL b86339533a63 | 2268×1512 | 530.95 → 531.06 (+0.02%) | 523.45 → 548.87 (+4.86%) | 0.6177 → 0.7882 (+27.60%) |
| JXL f626d866323d | 2268×1512 | 438.13 → 485.17 (+10.73%) | 449.99 → 508.15 (+12.92%) | 0.5634 → 0.5979 (+6.13%) |
| JXL fc2f06a2c3ef | 2268×1512 | 160.48 → 164.61 (+2.57%) | 15.91 → 16.34 (+2.68%) | 0.1371 → 0.1358 (-0.96%) |
| JXL 9ecb01bed20c | 2268×1512 | 141.69 → 143.29 (+1.13%) | 146.00 → 144.61 (-0.96%) | 0.2374 → 0.2144 (-9.67%) |
| JXL 0ff5da49a712 | 2268×1512 | 88.66 → 92.25 (+4.05%) | 89.46 → 90.52 (+1.18%) | 0.2128 → 0.2313 (+8.70%) |
| **HEIC geometric mean** | 8 inputs | 479.94 → 468.44 (-2.40%) | 90.57 → 91.83 (+1.39%) | 24.4749 → 24.5126 (+0.15%) |
| **JXL geometric mean** | 8 inputs | 281.73 → 283.56 (+0.65%) | 211.22 → 214.44 (+1.52%) | 0.4333 → 0.4642 (+7.12%) |

### Public HEIC and JPEG XL files on macOS 26

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52317934614) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 134.02 → 132.05 (-1.47%) | 7.34 → 7.43 (+1.23%) | 0.1184 → 0.1871 (+57.96%) |
| HEIC 381c81913d9f | 8000×6000 | 755.12 → 729.28 (-3.42%) | 796.79 → 762.00 (-4.37%) | 766.8860 → 788.0715 (+2.76%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 195.42 → 193.31 (-1.08%) | 188.51 → 191.99 (+1.84%) | 0.2510 → 0.2698 (+7.48%) |
| HEIC d4ca85af5574 | 4032×3024 | 461.71 → 468.26 (+1.42%) | 7.67 → 7.56 (-1.52%) | 7.4486 → 7.2561 (-2.58%) |
| HEIC 183072b6bdb7 | 3024×4032 | 773.90 → 774.51 (+0.08%) | 785.35 → 768.66 (-2.13%) | 766.6675 → 770.4415 (+0.49%) |
| HEIC 4a604f5f28de | 3000×4000 | 105.41 → 105.01 (-0.38%) | 3.78 → 3.71 (-2.03%) | 3.4861 → 3.4204 (-1.89%) |
| HEIC 6a185aa94b51 | 7008×4672 | 1798.30 → 1774.64 (-1.32%) | 101.88 → 94.80 (-6.94%) | 103.3250 → 94.4793 (-8.56%) |
| HEIC 7d677d740f93 | 3024×4032 | 474.57 → 463.57 (-2.32%) | 461.12 → 454.94 (-1.34%) | 458.0365 → 451.5740 (-1.41%) |
| JXL 69d2f377330a | 2268×1512 | 381.02 → 374.57 (-1.69%) | 377.87 → 372.77 (-1.35%) | 0.6194 → 0.5672 (-8.42%) |
| JXL e1772c603a30 | 2268×1512 | 378.83 → 450.97 (+19.04%) | 383.03 → 405.84 (+5.95%) | 0.7127 → 0.6527 (-8.42%) |
| JXL a30abf0a98a7 | 2268×1512 | 404.49 → 401.93 (-0.63%) | 412.88 → 393.90 (-4.60%) | 0.5774 → 0.5453 (-5.57%) |
| JXL b86339533a63 | 2268×1512 | 443.12 → 456.68 (+3.06%) | 443.77 → 442.96 (-0.18%) | 0.5740 → 0.5375 (-6.36%) |
| JXL f626d866323d | 2268×1512 | 390.60 → 383.29 (-1.87%) | 383.53 → 384.16 (+0.16%) | 0.5564 → 0.5269 (-5.31%) |
| JXL fc2f06a2c3ef | 2268×1512 | 125.39 → 125.54 (+0.12%) | 16.50 → 16.93 (+2.58%) | 0.1247 → 0.1256 (+0.74%) |
| JXL 9ecb01bed20c | 2268×1512 | 119.49 → 112.61 (-5.76%) | 111.83 → 108.43 (-3.04%) | 0.2309 → 0.2139 (-7.38%) |
| JXL 0ff5da49a712 | 2268×1512 | 75.98 → 75.86 (-0.17%) | 74.01 → 73.20 (-1.09%) | 0.2218 → 0.2327 (+4.89%) |
| **HEIC geometric mean** | 8 inputs | 398.48 → 394.21 (-1.07%) | 76.57 → 75.08 (-1.94%) | 19.5661 → 20.6014 (+5.29%) |
| **JXL geometric mean** | 8 inputs | 241.33 → 244.44 (+1.29%) | 185.28 → 184.83 (-0.24%) | 0.3886 → 0.3708 (-4.58%) |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The HEIC and AVIF thumbnail cases are 12 MP and 4 MP respectively, both 8-bit. JPEG XL is 12 MP lossy. The labels correspond to CPV-2 inputs 4, 7, 9 and 11. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | PNG 96 px | 34.02 → 32.17 (-5.4%) | 0.49 → 0.45 (-7.9%) | 0.86 → 0.66 (-23.4%) | 0.06 → 0.03 |
| macOS 15 arm64 | PNG 128 px | 37.16 → 33.10 (-10.9%) | 0.58 → 0.47 (-18.5%) | 0.79 → 1.20 (+51.8%) | 0.10 → 0.05 |
| macOS 15 arm64 | PNG 256 px | 30.36 → 35.19 (+15.9%) | 0.49 → 0.52 (+7.4%) | 1.87 → 0.89 (-52.4%) | 0.04 → 0.07 |
| macOS 15 arm64 | PNG 512 px | 39.89 → 34.54 (-13.4%) | 0.70 → 0.59 (-15.4%) | 1.01 → 0.85 (-16.4%) | 0.26 → 0.08 |
| macOS 15 arm64 | PNG 1024 px | 37.67 → 46.38 (+23.1%) | 0.99 → 1.46 (+47.6%) | 1.57 → 1.69 (+7.8%) | 0.18 → 0.42 |
| macOS 15 arm64 | HEIC 96 px | 80.47 → 79.51 (-1.2%) | 0.0199 → 0.0195 (-2.149%) | 0.0832 → 0.0960 (+15.397%) | 0.01 → 0.01 |
| macOS 15 arm64 | HEIC 128 px | 84.30 → 85.92 (+1.9%) | 0.0424 → 0.0195 (-54.104%) | 0.1868 → 0.0883 (-52.739%) | 0.02 → 0.01 |
| macOS 15 arm64 | HEIC 256 px | 87.57 → 90.29 (+3.1%) | 0.0320 → 0.0176 (-45.131%) | 0.1691 → 0.0919 (-45.629%) | 0.02 → 0.00 |
| macOS 15 arm64 | HEIC 512 px | 87.62 → 88.70 (+1.2%) | 0.0283 → 0.0319 (+12.459%) | 0.17 → 0.25 (+47.4%) | 0.00 → 0.01 |
| macOS 15 arm64 | HEIC 1024 px | 86.68 → 97.36 (+12.3%) | 0.33 → 0.37 (+12.0%) | 0.41 → 0.72 (+78.7%) | 0.07 → 0.18 |
| macOS 15 arm64 | AVIF 96 px | 100.55 → 100.37 (-0.2%) | 103.01 → 105.98 (+2.9%) | 112.62 → 113.75 (+1.0%) | 4.21 → 7.17 |
| macOS 15 arm64 | AVIF 128 px | 104.02 → 101.90 (-2.0%) | 105.02 → 102.91 (-2.0%) | 120.63 → 113.51 (-5.9%) | 7.33 → 4.69 |
| macOS 15 arm64 | AVIF 256 px | 106.24 → 113.18 (+6.5%) | 104.36 → 103.38 (-0.9%) | 117.67 → 114.03 (-3.1%) | 6.76 → 6.38 |
| macOS 15 arm64 | AVIF 512 px | 118.52 → 108.73 (-8.3%) | 116.35 → 101.93 (-12.4%) | 123.41 → 111.49 (-9.7%) | 17.95 → 1.43 |
| macOS 15 arm64 | AVIF 1024 px | 121.86 → 105.16 (-13.7%) | 116.95 → 107.89 (-7.7%) | 142.48 → 120.22 (-15.6%) | 17.09 → 4.28 |
| macOS 15 arm64 | JPEG XL 96 px | 24.52 → 27.28 (+11.2%) | 0.0395 → 0.0477 (+20.819%) | 0.14 → 0.16 (+11.4%) | 0.01 → 0.02 |
| macOS 15 arm64 | JPEG XL 128 px | 26.43 → 24.97 (-5.5%) | 0.0356 → 0.0449 (+25.973%) | 0.13 → 0.16 (+19.0%) | 0.00 → 0.01 |
| macOS 15 arm64 | JPEG XL 256 px | 26.23 → 36.77 (+40.2%) | 0.0365 → 0.0519 (+42.220%) | 0.17 → 0.24 (+42.8%) | 0.00 → 0.03 |
| macOS 15 arm64 | JPEG XL 512 px | 26.68 → 26.11 (-2.1%) | 0.0875 → 0.0766 (-12.506%) | 0.28 → 0.22 (-18.7%) | 0.06 → 0.05 |
| macOS 15 arm64 | JPEG XL 1024 px | 32.70 → 35.01 (+7.1%) | 0.29 → 0.41 (+41.2%) | 0.41 → 0.85 (+106.1%) | 0.03 → 0.16 |
| macOS 26 arm64 | PNG 96 px | 31.48 → 29.83 (-5.2%) | 0.28 → 0.26 (-6.0%) | 0.76 → 0.56 (-26.3%) | 0.08 → 0.03 |
| macOS 26 arm64 | PNG 128 px | 30.69 → 34.34 (+11.9%) | 0.24 → 0.30 (+22.4%) | 0.52 → 0.89 (+72.2%) | 0.03 → 0.13 |
| macOS 26 arm64 | PNG 256 px | 32.34 → 29.74 (-8.0%) | 0.30 → 0.26 (-14.0%) | 0.72 → 0.69 (-3.6%) | 0.06 → 0.06 |
| macOS 26 arm64 | PNG 512 px | 31.86 → 67.24 (+111.0%) | 0.33 → 0.33 (-0.5%) | 0.60 → 0.58 (-2.3%) | 0.05 → 0.05 |
| macOS 26 arm64 | PNG 1024 px | 32.59 → 48.71 (+49.5%) | 0.57 → 0.73 (+26.5%) | 1.31 → 1.24 (-5.2%) | 0.27 → 0.46 |
| macOS 26 arm64 | HEIC 96 px | 53.42 → 60.38 (+13.0%) | 0.0151 → 0.0164 (+8.353%) | 0.0891 → 0.1037 (+16.397%) | 0.00 → 0.00 |
| macOS 26 arm64 | HEIC 128 px | 53.37 → 52.01 (-2.5%) | 0.0229 → 0.0156 (-31.802%) | 0.0993 → 0.0785 (-20.936%) | 0.01 → 0.00 |
| macOS 26 arm64 | HEIC 256 px | 58.32 → 60.52 (+3.8%) | 0.0191 → 0.0220 (+14.978%) | 0.0850 → 0.0992 (+16.722%) | 0.00 → 0.01 |
| macOS 26 arm64 | HEIC 512 px | 54.79 → 52.25 (-4.6%) | 0.0373 → 0.0333 (-10.691%) | 0.19 → 0.17 (-12.4%) | 0.01 → 0.00 |
| macOS 26 arm64 | HEIC 1024 px | 59.20 → 57.25 (-3.3%) | 0.1131 → 0.0819 (-27.569%) | 0.19 → 0.19 (-4.5%) | 0.05 → 0.01 |
| macOS 26 arm64 | AVIF 96 px | 96.01 → 97.08 (+1.1%) | 98.24 → 100.04 (+1.8%) | 105.01 → 108.63 (+3.4%) | 10.22 → 11.23 |
| macOS 26 arm64 | AVIF 128 px | 95.33 → 94.85 (-0.5%) | 97.21 → 100.25 (+3.1%) | 109.76 → 105.87 (-3.5%) | 6.45 → 11.19 |
| macOS 26 arm64 | AVIF 256 px | 108.48 → 99.40 (-8.4%) | 106.22 → 100.55 (-5.3%) | 115.34 → 104.90 (-9.0%) | 15.03 → 11.03 |
| macOS 26 arm64 | AVIF 512 px | 98.38 → 95.53 (-2.9%) | 99.85 → 100.73 (+0.9%) | 109.91 → 108.50 (-1.3%) | 3.89 → 6.17 |
| macOS 26 arm64 | AVIF 1024 px | 100.38 → 101.47 (+1.1%) | 108.65 → 104.99 (-3.4%) | 117.09 → 112.84 (-3.6%) | 9.06 → 9.49 |
| macOS 26 arm64 | JPEG XL 96 px | 17.61 → 16.03 (-9.0%) | 0.0394 → 0.0388 (-1.402%) | 0.28 → 0.12 (-55.3%) | 0.01 → 0.01 |
| macOS 26 arm64 | JPEG XL 128 px | 18.50 → 15.61 (-15.6%) | 0.0371 → 0.0392 (+5.619%) | 0.14 → 0.13 (-7.8%) | 0.00 → 0.01 |
| macOS 26 arm64 | JPEG XL 256 px | 19.50 → 18.64 (-4.4%) | 0.0395 → 0.0526 (+32.964%) | 0.15 → 0.19 (+23.4%) | 0.00 → 0.03 |
| macOS 26 arm64 | JPEG XL 512 px | 17.30 → 17.28 (-0.1%) | 0.0533 → 0.0557 (+4.413%) | 0.19 → 0.17 (-7.6%) | 0.01 → 0.01 |
| macOS 26 arm64 | JPEG XL 1024 px | 23.30 → 21.51 (-7.7%) | 0.12 → 0.11 (-10.2%) | 0.45 → 0.40 (-11.7%) | 0.01 → 0.03 |

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. Throughput is in GPix/s. Both versions report the recorded rate directly in this unit. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 37.56 → 38.08 (+1.4%) | 38.14 → 38.87 (+1.9%) | 0.16 → 0.69 | 0.319470 → 0.315207 (-1.3%) |
| JPEG 24 MP progressive | 144.39 → 146.11 (+1.2%) | 150.17 → 154.55 (+2.9%) | 0.60 → 2.12 | 0.166215 → 0.164290 (-1.2%) |
| JPEG 48 MP baseline | 95.12 → 93.44 (-1.8%) | 101.01 → 100.41 (-0.6%) | 2.84 → 0.70 | 0.505054 → 0.513733 (+1.7%) |
| PNG 4 MP RGB | 9.17 → 8.99 (-2.0%) | 9.24 → 9.11 (-1.4%) | 0.13 → 0.06 | 0.436269 → 0.445039 (+2.0%) |
| PNG 12 MP RGBA | 49.51 → 49.11 (-0.8%) | 51.96 → 49.48 (-4.8%) | 0.22 → 0.35 | 0.242403 → 0.244347 (+0.8%) |
| WebP 4 MP lossless | 1.92 → 1.90 (-1.0%) | 2.00 → 1.99 (-0.5%) | 0.03 → 0.04 | 2.080082 → 2.101310 (+1.0%) |
| WebP 12 MP lossy | 91.26 → 90.08 (-1.3%) | 101.75 → 95.66 (-6.0%) | 1.92 → 0.38 | 0.131548 → 0.133212 (+1.3%) |
| HEIC 12 MP 8-bit | 79.11 → 69.56 (-12.1%) | 82.01 → 70.74 (-13.8%) | 10.80 → 0.45 | 0.154571 → 0.172518 (+11.6%) |
| HEIC 48 MP 10-bit | 347.16 → 309.33 (-10.9%) | 364.54 → 329.47 (-9.6%) | 48.77 → 0.53 | 0.141050 → 0.155175 (+10.0%) |
| AVIF 4 MP 8-bit | 137.47 → 135.61 (-1.3%) | 148.53 → 136.97 (-7.8%) | 3.46 → 0.98 | 0.029117 → 0.029497 (+1.3%) |
| AVIF 12 MP 10-bit | 307.00 → 276.23 (-10.0%) | 327.43 → 291.79 (-10.9%) | 28.33 → 8.70 | 0.039423 → 0.043485 (+10.3%) |
| JPEG XL 12 MP lossy | 22.64 → 22.49 (-0.6%) | 23.88 → 23.13 (-3.2%) | 0.45 → 0.01 | 0.530294 → 0.533491 (+0.6%) |
| JPEG XL 24 MP lossless | 61.31 → 56.94 (-7.1%) | 73.38 → 63.93 (-12.9%) | 0.96 → 0.40 | 0.391575 → 0.421535 (+7.7%) |
| BMP 12 MP | 6.74 → 6.41 (-4.9%) | 7.05 → 6.90 (-2.1%) | 0.57 → 0.38 | 1.791730 → 1.877872 (+4.8%) |
| BMP 48 MP | 23.52 → 23.45 (-0.3%) | 24.32 → 25.60 (+5.3%) | 0.15 → 0.12 | 2.041087 → 2.047159 (+0.3%) |
| JPEG 256 px | 14.30 → 13.25 (-7.4%) | 16.51 → 14.02 (-15.1%) | 0.60 → 0.40 | 0.003443 → 0.003714 (+7.9%) |
| PNG 256 px | 40.37 → 39.29 (-2.7%) | 41.06 → 40.49 (-1.4%) | 0.17 → 0.48 | 0.001218 → 0.001251 (+2.8%) |
| WebP 256 px | 95.47 → 94.91 (-0.6%) | 116.28 → 102.44 (-11.9%) | 1.21 → 2.29 | 0.000515 → 0.000518 (+0.6%) |
| HEIC 256 px | 74.76 → 74.80 (+0.0%) | 84.32 → 80.53 (-4.5%) | 0.31 → 1.43 | 0.000657 → 0.000657 (-0.0%) |
| AVIF 256 px | 138.03 → 137.63 (-0.3%) | 140.87 → 141.59 (+0.5%) | 0.39 → 1.15 | 0.000475 → 0.000476 (+0.3%) |
| JPEG XL 256 px | 26.42 → 25.72 (-2.7%) | 28.58 → 28.02 (-2.0%) | 0.31 → 0.20 | 0.001860 → 0.001911 (+2.7%) |
| GIF 256 px | 1.05 → 0.99 (-5.5%) | 1.12 → 1.03 (-7.8%) | 0.01 → 0.01 | 0.046996 → 0.049723 (+5.8%) |
| Animated WebP 256 px | 4.74 → 4.76 (+0.4%) | 4.83 → 4.99 (+3.3%) | 0.05 → 0.10 | 0.007772 → 0.007743 (-0.4%) |
| APNG 256 px | 5.76 → 5.71 (-0.8%) | 6.95 → 5.88 (-15.4%) | 0.08 → 0.07 | 0.006403 → 0.006454 (+0.8%) |
| BMP 256 px | 6.26 → 6.28 (+0.4%) | 6.54 → 6.47 (-1.0%) | 0.14 → 0.08 | 0.007855 → 0.007822 (-0.4%) |
| GIF 800 x 600 | 1.88 → 2.08 (+10.4%) | 2.02 → 2.26 (+11.5%) | 0.07 → 0.02 | 3.068444 → 2.775917 (-9.5%) |
| Animated WebP 1080p | 8.17 → 8.14 (-0.3%) | 8.34 → 8.34 (+0.0%) | 0.06 → 0.13 | 3.046080 → 3.056453 (+0.3%) |
| APNG 1080p | 23.02 → 22.25 (-3.4%) | 23.93 → 24.27 (+1.4%) | 1.08 → 0.32 | 1.083207 → 1.118788 (+3.3%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 53.30 → 53.12 (-0.3%) | 53.54 → 54.02 (+0.9%) | 0.08 → 0.12 | 0.225161 → 0.225916 (+0.3%) |
| JPEG 24 MP progressive | 141.29 → 139.72 (-1.1%) | 143.43 → 140.71 (-1.9%) | 0.38 → 0.95 | 0.169867 → 0.171778 (+1.1%) |
| JPEG 48 MP baseline | 70.94 → 70.78 (-0.2%) | 71.87 → 73.77 (+2.6%) | 0.05 → 0.92 | 0.676650 → 0.678314 (+0.2%) |
| PNG 4 MP RGB | 8.29 → 8.50 (+2.5%) | 8.90 → 9.21 (+3.4%) | 0.10 → 0.04 | 0.482385 → 0.470756 (-2.4%) |
| PNG 12 MP RGBA | 50.83 → 51.70 (+1.7%) | 51.64 → 52.34 (+1.3%) | 0.22 → 0.28 | 0.236081 → 0.232096 (-1.7%) |
| WebP 4 MP lossless | 1.76 → 1.71 (-2.8%) | 1.77 → 1.83 (+3.7%) | 0.01 → 0.01 | 2.273074 → 2.338437 (+2.9%) |
| WebP 12 MP lossy | 75.10 → 75.24 (+0.2%) | 76.52 → 75.89 (-0.8%) | 0.13 → 0.17 | 0.159784 → 0.159499 (-0.2%) |
| HEIC 12 MP 8-bit | 77.98 → 78.17 (+0.2%) | 78.50 → 79.02 (+0.7%) | 0.91 → 0.07 | 0.153908 → 0.153508 (-0.3%) |
| HEIC 48 MP 10-bit | 318.86 → 319.05 (+0.1%) | 321.51 → 320.49 (-0.3%) | 1.05 → 0.60 | 0.150538 → 0.150446 (-0.1%) |
| AVIF 4 MP 8-bit | 131.37 → 131.79 (+0.3%) | 131.82 → 132.56 (+0.6%) | 0.41 → 1.22 | 0.030450 → 0.030354 (-0.3%) |
| AVIF 12 MP 10-bit | 260.77 → 258.71 (-0.8%) | 262.88 → 261.11 (-0.7%) | 0.22 → 0.46 | 0.046018 → 0.046384 (+0.8%) |
| JPEG XL 12 MP lossy | 18.28 → 18.19 (-0.5%) | 18.86 → 18.60 (-1.4%) | 0.03 → 0.01 | 0.656421 → 0.659662 (+0.5%) |
| JPEG XL 24 MP lossless | 27.80 → 28.22 (+1.5%) | 28.50 → 28.47 (-0.1%) | 0.36 → 0.58 | 0.863450 → 0.850903 (-1.5%) |
| BMP 12 MP | 4.92 → 5.14 (+4.6%) | 5.50 → 5.75 (+4.6%) | 0.04 → 0.25 | 2.441361 → 2.339801 (-4.2%) |
| BMP 48 MP | 20.70 → 20.41 (-1.4%) | 22.73 → 21.05 (-7.4%) | 0.28 → 0.32 | 2.318751 → 2.351978 (+1.4%) |
| JPEG 256 px | 16.22 → 16.08 (-0.9%) | 16.28 → 16.16 (-0.7%) | 0.04 → 0.00 | 0.003030 → 0.003056 (+0.9%) |
| PNG 256 px | 46.29 → 46.36 (+0.2%) | 46.53 → 46.53 (-0.0%) | 0.13 → 0.01 | 0.001062 → 0.001060 (-0.2%) |
| WebP 256 px | 79.50 → 80.17 (+0.8%) | 80.47 → 81.55 (+1.3%) | 0.31 → 0.03 | 0.000618 → 0.000613 (-0.8%) |
| HEIC 256 px | 85.52 → 84.82 (-0.8%) | 87.15 → 85.48 (-1.9%) | 0.01 → 0.50 | 0.000575 → 0.000579 (+0.8%) |
| AVIF 256 px | 137.21 → 136.56 (-0.5%) | 137.87 → 137.82 (-0.0%) | 0.25 → 0.93 | 0.000478 → 0.000480 (+0.5%) |
| JPEG XL 256 px | 21.12 → 21.23 (+0.5%) | 21.74 → 21.50 (-1.1%) | 0.25 → 0.07 | 0.002327 → 0.002315 (-0.5%) |
| GIF 256 px | 0.83 → 0.69 (-16.8%) | 0.91 → 0.78 (-14.4%) | 0.12 → 0.02 | 0.060785 → 0.071499 (+17.6%) |
| Animated WebP 256 px | 5.15 → 5.29 (+2.7%) | 5.44 → 5.46 (+0.3%) | 0.25 → 0.28 | 0.007174 → 0.006989 (-2.6%) |
| APNG 256 px | 6.16 → 6.15 (-0.2%) | 6.42 → 6.27 (-2.3%) | 0.05 → 0.03 | 0.005985 → 0.005995 (+0.2%) |
| BMP 256 px | 5.84 → 6.00 (+2.7%) | 6.52 → 6.99 (+7.2%) | 0.18 → 0.57 | 0.008419 → 0.008262 (-1.9%) |
| GIF 800 x 600 | 1.67 → 1.55 (-7.4%) | 1.81 → 1.80 (-0.4%) | 0.04 → 0.03 | 3.441854 → 3.717014 (+8.0%) |
| Animated WebP 1080p | 5.42 → 5.45 (+0.5%) | 5.57 → 5.65 (+1.3%) | 0.03 → 0.01 | 4.590081 → 4.566862 (-0.5%) |
| APNG 1080p | 28.66 → 28.68 (+0.1%) | 31.42 → 30.22 (-3.8%) | 0.13 → 0.06 | 0.868248 → 0.867488 (-0.1%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 46.63 → 44.64 (-4.3%) | 79.28 → 47.98 (-39.5%) | 3.93 → 4.30 | 0.259077 → 0.271325 (+4.7%) |
| JPEG 24 MP progressive | 153.66 → 151.57 (-1.4%) | 172.44 → 170.81 (-0.9%) | 10.58 → 3.57 | 0.156881 → 0.158435 (+1.0%) |
| JPEG 48 MP baseline | 77.68 → 71.70 (-7.7%) | 103.40 → 86.80 (-16.1%) | 9.70 → 6.98 | 0.628251 → 0.675598 (+7.5%) |
| PNG 4 MP RGB | 5.93 → 5.12 (-13.7%) | 7.09 → 5.88 (-17.1%) | 0.25 → 0.51 | 0.675678 → 0.789146 (+16.8%) |
| PNG 12 MP RGBA | 32.25 → 33.06 (+2.5%) | 36.81 → 37.88 (+2.9%) | 0.48 → 1.75 | 0.372132 → 0.363984 (-2.2%) |
| WebP 4 MP lossless | 1.87 → 1.88 (+0.2%) | 11.23 → 2.45 (-78.1%) | 0.21 → 0.14 | 2.159865 → 2.143536 (-0.8%) |
| WebP 12 MP lossy | 80.48 → 81.18 (+0.9%) | 88.09 → 91.26 (+3.6%) | 3.26 → 4.70 | 0.149350 → 0.148312 (-0.7%) |
| HEIC 12 MP 8-bit | 71.83 → 87.98 (+22.5%) | 76.69 → 99.20 (+29.3%) | 5.76 → 16.76 | 0.168047 → 0.141512 (-15.8%) |
| HEIC 48 MP 10-bit | 320.85 → 323.63 (+0.9%) | 365.48 → 339.09 (-7.2%) | 38.76 → 33.41 | 0.151882 → 0.149866 (-1.3%) |
| AVIF 4 MP 8-bit | 110.29 → 108.14 (-1.9%) | 117.95 → 114.61 (-2.8%) | 12.16 → 11.65 | 0.036721 → 0.037423 (+1.9%) |
| AVIF 12 MP 10-bit | 237.42 → 221.15 (-6.9%) | 275.59 → 236.11 (-14.3%) | 11.61 → 21.12 | 0.050665 → 0.054797 (+8.2%) |
| JPEG XL 12 MP lossy | 23.24 → 21.01 (-9.6%) | 25.36 → 22.91 (-9.7%) | 2.13 → 2.32 | 0.520431 → 0.579221 (+11.3%) |
| JPEG XL 24 MP lossless | 32.60 → 26.54 (-18.6%) | 41.99 → 32.16 (-23.4%) | 6.87 → 1.04 | 0.764294 → 0.905711 (+18.5%) |
| BMP 12 MP | 6.39 → 6.09 (-4.8%) | 7.17 → 7.17 (-0.0%) | 0.61 → 0.32 | 1.892535 → 1.976477 (+4.4%) |
| BMP 48 MP | 33.08 → 27.34 (-17.4%) | 75.47 → 35.94 (-52.4%) | 7.61 → 4.21 | 1.519027 → 1.792391 (+18.0%) |
| JPEG 256 px | 17.41 → 17.79 (+2.2%) | 21.92 → 21.45 (-2.1%) | 1.39 → 1.88 | 0.002841 → 0.002792 (-1.7%) |
| PNG 256 px | 33.00 → 31.62 (-4.2%) | 36.30 → 38.30 (+5.5%) | 3.35 → 3.61 | 0.001505 → 0.001573 (+4.5%) |
| WebP 256 px | 95.71 → 84.43 (-11.8%) | 111.75 → 100.62 (-10.0%) | 8.03 → 5.99 | 0.000517 → 0.000585 (+13.2%) |
| HEIC 256 px | 88.12 → 81.84 (-7.1%) | 104.00 → 86.04 (-17.3%) | 12.41 → 13.47 | 0.000569 → 0.000617 (+8.5%) |
| AVIF 256 px | 115.76 → 109.34 (-5.5%) | 136.35 → 128.98 (-5.4%) | 20.29 → 13.13 | 0.000581 → 0.000608 (+4.6%) |
| JPEG XL 256 px | 25.53 → 24.61 (-3.6%) | 27.78 → 26.86 (-3.3%) | 0.88 → 0.35 | 0.001927 → 0.001997 (+3.6%) |
| GIF 256 px | 1.19 → 0.98 (-17.4%) | 1.45 → 1.10 (-24.6%) | 0.41 → 0.25 | 0.048852 → 0.053257 (+9.0%) |
| Animated WebP 256 px | 3.78 → 3.29 (-13.1%) | 4.84 → 3.67 (-24.3%) | 0.61 → 0.30 | 0.009986 → 0.011308 (+13.2%) |
| APNG 256 px | 5.82 → 5.53 (-5.0%) | 6.96 → 6.17 (-11.3%) | 0.73 → 0.73 | 0.006423 → 0.006773 (+5.5%) |
| BMP 256 px | 4.68 → 4.08 (-12.8%) | 5.94 → 4.72 (-20.6%) | 0.31 → 0.50 | 0.010547 → 0.012251 (+16.2%) |
| GIF 800 x 600 | 2.09 → 1.98 (-5.5%) | 2.72 → 2.55 (-6.2%) | 0.33 → 0.06 | 2.828828 → 2.918661 (+3.2%) |
| Animated WebP 1080p | 9.24 → 8.72 (-5.6%) | 10.64 → 9.46 (-11.1%) | 1.05 → 0.50 | 2.731356 → 2.862866 (+4.8%) |
| APNG 1080p | 22.54 → 22.71 (+0.8%) | 24.37 → 24.58 (+0.9%) | 0.90 → 1.53 | 1.105467 → 1.100593 (-0.4%) |

### macOS 26 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 37.27 → 51.54 (+38.3%) | 42.19 → 57.81 (+37.0%) | 3.94 → 15.11 | 0.325499 → 0.255460 (-21.5%) |
| JPEG 24 MP progressive | 114.15 → 125.67 (+10.1%) | 119.63 → 141.95 (+18.7%) | 19.59 → 24.01 | 0.215903 → 0.198244 (-8.2%) |
| JPEG 48 MP baseline | 57.64 → 63.43 (+10.0%) | 63.03 → 73.09 (+16.0%) | 21.25 → 18.97 | 0.926083 → 0.828741 (-10.5%) |
| PNG 4 MP RGB | 4.16 → 4.58 (+10.1%) | 4.83 → 6.74 (+39.6%) | 0.60 → 0.73 | 0.979510 → 0.898609 (-8.3%) |
| PNG 12 MP RGBA | 36.52 → 36.82 (+0.8%) | 43.87 → 42.44 (-3.3%) | 8.28 → 9.05 | 0.346072 → 0.345960 (-0.0%) |
| WebP 4 MP lossless | 0.98 → 0.90 (-8.1%) | 1.28 → 1.39 (+9.0%) | 0.23 → 0.26 | 4.390767 → 4.873996 (+11.0%) |
| WebP 12 MP lossy | 77.96 → 86.81 (+11.4%) | 84.94 → 92.16 (+8.5%) | 14.96 → 27.26 | 0.159676 → 0.151328 (-5.2%) |
| HEIC 12 MP 8-bit | 60.36 → 68.25 (+13.1%) | 85.20 → 75.74 (-11.1%) | 12.99 → 18.61 | 0.207420 → 0.188990 (-8.9%) |
| HEIC 48 MP 10-bit | 255.02 → 303.76 (+19.1%) | 295.85 → 369.63 (+24.9%) | 39.66 → 80.08 | 0.192581 → 0.169468 (-12.0%) |
| AVIF 4 MP 8-bit | 108.58 → 129.80 (+19.5%) | 120.11 → 140.61 (+17.1%) | 24.61 → 32.22 | 0.038594 → 0.032853 (-14.9%) |
| AVIF 12 MP 10-bit | 211.20 → 223.17 (+5.7%) | 245.15 → 232.17 (-5.3%) | 43.01 → 59.55 | 0.059279 → 0.057471 (-3.0%) |
| JPEG XL 12 MP lossy | 19.64 → 17.55 (-10.6%) | 23.11 → 19.93 (-13.8%) | 5.99 → 5.09 | 0.674575 → 0.733234 (+8.7%) |
| JPEG XL 24 MP lossless | 19.83 → 20.08 (+1.3%) | 21.40 → 24.27 (+13.4%) | 3.30 → 3.93 | 1.244318 → 1.242874 (-0.1%) |
| BMP 12 MP | 3.19 → 3.38 (+5.9%) | 3.37 → 3.87 (+15.0%) | 0.67 → 0.53 | 3.921313 → 3.641861 (-7.1%) |
| BMP 48 MP | 12.88 → 12.28 (-4.6%) | 15.28 → 13.66 (-10.6%) | 3.71 → 2.87 | 4.003498 → 4.112527 (+2.7%) |
| JPEG 256 px | 17.62 → 19.56 (+11.0%) | 20.49 → 22.90 (+11.8%) | 2.83 → 4.11 | 0.002853 → 0.002629 (-7.8%) |
| PNG 256 px | 31.78 → 32.56 (+2.5%) | 35.46 → 35.77 (+0.9%) | 5.21 → 5.31 | 0.001587 → 0.001549 (-2.4%) |
| WebP 256 px | 81.92 → 77.33 (-5.6%) | 86.01 → 82.07 (-4.6%) | 11.97 → 12.13 | 0.000613 → 0.000652 (+6.2%) |
| HEIC 256 px | 68.35 → 64.87 (-5.1%) | 82.19 → 70.04 (-14.8%) | 18.36 → 16.51 | 0.000763 → 0.000805 (+5.5%) |
| AVIF 256 px | 117.37 → 113.40 (-3.4%) | 126.20 → 115.63 (-8.4%) | 32.83 → 26.95 | 0.000595 → 0.000611 (+2.7%) |
| JPEG XL 256 px | 18.22 → 19.73 (+8.2%) | 22.44 → 20.77 (-7.4%) | 4.27 → 3.84 | 0.002822 → 0.002591 (-8.2%) |
| GIF 256 px | 0.77 → 0.55 (-29.1%) | 0.96 → 0.67 (-30.1%) | 0.26 → 0.11 | 0.074010 → 0.093933 (+26.9%) |
| Animated WebP 256 px | 1.80 → 1.84 (+2.1%) | 2.16 → 2.15 (-0.8%) | 0.25 → 0.36 | 0.020869 → 0.020764 (-0.5%) |
| APNG 256 px | 5.07 → 4.79 (-5.5%) | 5.78 → 5.77 (-0.1%) | 1.68 → 0.82 | 0.007928 → 0.007932 (+0.1%) |
| BMP 256 px | 3.98 → 4.49 (+12.8%) | 5.26 → 5.51 (+4.9%) | 1.11 → 1.16 | 0.013202 → 0.011741 (-11.1%) |
| GIF 800 x 600 | 1.67 → 1.70 (+1.9%) | 1.98 → 2.09 (+5.6%) | 0.34 → 0.34 | 3.581734 → 3.523036 (-1.6%) |
| Animated WebP 1080p | 6.14 → 6.67 (+8.7%) | 7.31 → 7.97 (+9.0%) | 0.83 → 0.98 | 4.120662 → 3.818354 (-7.3%) |
| APNG 1080p | 19.77 → 21.80 (+10.2%) | 22.97 → 24.33 (+5.9%) | 4.21 → 4.53 | 1.309827 → 1.193503 (-8.9%) |

## Navigation in large folders

The [folder test](../tools/stage53_folder.cpp) populates a separate temporary folder for each run with 10,000 supported file names in eight formats, 1,000 unsupported files and 100 directories named like images. The files are empty. The test measures the native selectors without file decoding. It checks both neighbours, wraparound in both directions and list updates after insertion and rename. Windows may reuse its directory index while the change watch remains valid. The Mac reader scans the folder and keeps the two nearest entries.

The [Windows job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52317934863) and both Apple jobs run the two versions twice each in balanced order. In milliseconds, the first column is the mean first lookup, followed by the median and nearest-rank p95 of the 80 following lookups per version. The last column averages the first lookup after each change. Neither selector changed in this release. These first lookups are too variable to establish a change in performance.

| Host | First | Following | Following p95 | After change |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 4.5631 → 32.2632 | 0.0009 → 0.0008 | 0.0012 → 0.0011 | 4.1851 → 4.2800 |
| Windows ARM64 | 4.8636 → 5.0854 | 0.0010 → 0.0010 | 0.0012 → 0.0012 | 4.1314 → 4.2801 |
| macOS 15 arm64 | 16.0367 → 18.9994 | 14.8289 → 15.1895 | 16.1119 → 21.2451 | 15.6896 → 20.0714 |
| macOS 26 arm64 | 17.5069 → 15.0328 | 13.6370 → 13.1851 | 15.0348 → 14.2836 | 14.3910 → 14.3575 |

## Large raster and animation checks

The [large raster test](../tests/large_raster_tests.cpp) streams generated 24-bit BMP input. The table shows a single 256 px thumbnail request per size and version in ms. Maximum read size did not increase and stayed at or below 510,000 bytes. The same suite verifies full-size crops, an overview and viewport access. These single timings indicate scale and can vary substantially.

| Host | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 34.33 → 42.34 | 42.95 → 42.43 | 69.46 → 69.17 | 139.65 → 138.77 |
| Windows ARM64 | 52.58 → 53.85 | 61.97 → 61.80 | 91.32 → 91.41 | 183.03 → 183.02 |
| macOS 15 arm64 | 35.45 → 50.33 | 42.50 → 48.07 | 69.43 → 88.12 | 148.01 → 159.75 |
| macOS 26 arm64 | 33.37 → 50.43 | 43.86 → 59.82 | 74.72 → 66.17 | 147.93 → 134.21 |

The [frame test](../tests/stage28_render.cpp) times in-memory rendering. Each value in ms is the average of the two per-run medians. Pixel fingerprints matched in every rendering, focus and colour probe. This measures rendering cost separately from playback pacing.

| Host | GIF | APNG | WebP | SVG motion | Lottie motion |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.187 → 0.188 | 0.090 → 0.089 | 0.260 → 0.247 | 0.643 → 0.680 | 0.193 → 0.195 |
| Windows ARM64 | 0.284 → 0.281 | 0.121 → 0.131 | 0.403 → 0.422 | 0.685 → 0.681 | 0.047 → 0.045 |
| macOS 15 arm64 | 0.380 → 0.391 | 0.160 → 0.266 | 0.473 → 0.505 | 0.591 → 0.854 | 0.094 → 0.131 |
| macOS 26 arm64 | 0.300 → 0.322 | 0.073 → 0.111 | 0.298 → 0.279 | 0.522 → 0.478 | 0.074 → 0.063 |

In the [Apple surface test](../tests/stage34_apple.cpp), the animation player advances through 12 GIF frames. The test retains the first 12 surfaces across 16 further loops, releases the player and verifies all retained pixels. Values are the median of four per-run medians and of four per-run maxima, in ms per loop.

| Host | Median | Maximum |
| --- | ---: | ---: |
| macOS 15 arm64 | 0.006 → 0.006 | 3.360 → 2.728 |
| macOS 26 arm64 | 0.007 → 0.006 | 3.317 → 3.071 |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.5.0 → 1.5.1 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 50.44 → 51.27 | 49.41 → 52.12 | 58.16 → 62.54 |
| Windows ARM64 | 49.59 → 42.52 | 39.97 → 41.47 | 50.50 → 50.92 |
| macOS 15 arm64 | 504.51 → 214.64 | 181.46 → 170.78 | 238.03 → 188.12 |
| macOS 26 arm64 | 573.63 → 297.84 | 283.44 → 259.09 | 448.41 → 393.98 |

The native 1.5.1 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.88 | 7.91 | 7.91 | 618.295 |
| Windows ARM64 | 9.38 | 9.43 | 9.43 | 484.401 |
| macOS 15 arm64 | 9.95 | 10.03 | 10.03 | 416.741 |
| macOS 26 arm64 | 6.30 | 6.30 | 6.30 | 302.335 |

## Binary sizes

KiB, 1.5.0 → 1.5.1. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism. The size comparison uses the 1.5.0 package from macOS 15 and the 1.5.1 package from macOS 15. Each startup comparison uses the same host and toolchain for both versions.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6892.5 → 6903.5 | 4790.5 → 4794.0 | 13161.5 → 13176.0 | 461.5 → 461.5 |
| Windows ARM64 | 6581.5 → 6592.0 | 4460.5 → 4465.5 | 12507.0 → 12522.5 | 461.0 → 461.0 |
| macOS 15 arm64 | 5898.0 → 5927.2 | 5254.6 → 5258.9 | 5720.4 → 5734.1 | — |

## Long sequences and short vector loops

The [native loop probe](../tools/stage56_loops.cpp) uses synthetic in-memory samples. Both builds run on the same Linux AMD64 host with the same GCC Release options, one decoding thread and automatic SIMD dispatch. It uses 1.5.0 headers with CPV_PRE_151 defined for the reference and 1.5.1 headers for the candidate. Link with cpv_benchmark_inputs, cpv_thumbnail_core and cpv_codec from the corresponding build. Each build runs four times, in ABBA then BAAB order. The rolling frame and timing fingerprints must match across all runs, including both wrap transitions.

Median process CPU milliseconds, 1.5.0 → 1.5.1. Setup ends when frame zero is ready. Each additional pass measures advances up to and including the next frame zero. Data generation, checksums, waiting and UI presentation are excluded. An image stored at its full decoded size can have almost zero advance cost. Streaming reduces initial work and memory at the cost of additional decoding in later passes. These measurements are separate from platform timings and CPV-2.

| Input | Setup | First pass | Second pass |
| --- | ---: | ---: | ---: |
| GIF, 192 frames | 113.368 → 28.876 | 47.400 → 209.004 | 56.011 → 81.088 |
| WebP, 15 frames | 51.956 → 7.906 | 10.319 → 51.601 | 10.809 → 40.965 |
| APNG, 15 frames | 127.579 → 22.733 | 0.038 → 69.725 | 0.057 → 72.728 |
| Lottie, 16 frames | 0.531 → 0.811 | 0.677 → 1.436 | 0.782 → 0.010 |
| TGS, 16 frames | 0.149 → 0.180 | 0.781 → 1.183 | 0.637 → 0.010 |

### Peak memory with long sequences

Linux AMD64 measures peak resident memory in MiB in a fresh process for each file. Inputs are generated by a different process to exclude the encoder. Both builds read exactly the same bytes. The first measurement is the high-water mark after reading the file and preparing the initial image. The second includes two full passes and both wraps. Four runs per version alternate in ABBA then BAAB order. The table uses medians. All 24 frame and timing fingerprints matched the loop probe. These measurements include codec buffers and the C++ test process. They exclude windowing and the Mac presentation queue.

| Sequence | Input bytes | Through first frame | Through two passes |
| --- | ---: | ---: | ---: |
| GIF | 1,537,281 | 98.76 → 46.33 (-53.1%) | 99.20 → 46.33 (-53.3%) |
| WebP | 14,233,814 | 52.21 → 31.77 (-39.2%) | 52.21 → 31.93 (-38.8%) |
| APNG | 4,124,960 | 125.42 → 23.10 (-81.6%) | 125.42 → 33.79 (-73.1%) |

For the [memory check](../tools/stage56_memory.inc), replace the Linux loop probe’s main function in a disposable source file. Compile it with the same options and libraries as the loop probe. Pass an input number (0 for GIF, 1 for WebP, 2 for APNG), an output path and `gen` to generate each file. Omit `gen` to measure it. The last two fields are Linux `ru_maxrss` values in KiB.

### Paired check on Apple silicon

The [same probe](../tools/stage56_loops.cpp) ran four times per version on [macOS 26.7.3 · Apple M1 (Virtual)](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52320814285). Units, order and inputs are the same as in the Linux check above. All frame and presentation fingerprints matched across both complete passes.

| Input | Setup ms | First pass ms | Second pass ms |
| --- | ---: | ---: | ---: |
| GIF, 192 frames | 22.828 → 12.139 | 12.660 → 20.065 | 11.078 → 18.535 |
| WebP, 15 frames | 18.328 → 1.802 | 2.391 → 13.325 | 2.139 → 12.663 |
| APNG, 15 frames | 85.114 → 15.631 | 0.025 → 42.806 | 0.026 → 45.922 |
| Lottie, 16 frames | 0.239 → 0.263 | 0.301 → 0.514 | 0.249 → 0.007 |
| TGS, 16 frames | 0.045 → 0.065 | 0.247 → 0.440 | 0.241 → 0.006 |

The short viewer sequences were also measured on this host. Three repetitions of ABBA then BAAB gave 12 processes per version and five samples per input in each process. Each sample measures elapsed preparation time plus the next eleven advances. All 180 output fingerprints per build agreed. These independent measurements illustrate run-to-run variation.

| Sequence | Median active ms | p95 active ms |
| --- | ---: | ---: |
| GIF | 1.882 → 1.922 (+2.1%) | 4.036 → 3.632 (-10.0%) |
| WebP | 12.486 → 11.345 (-9.1%) | 20.194 → 15.551 (-23.0%) |
| APNG | 24.632 → 23.201 (-5.8%) | 36.461 → 36.178 (-0.8%) |

## Qualification records

The [development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage56-1.5.1) carries the tests and provenance. The tested release sources are [71b6dd9a7bf9](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/71b6dd9a7bf999bd564059ea275079377dae8a264fda871026546eab6248f6d0). The 1.5.1 macOS installer comes from the minimum supported OS, macOS 15. Bundle contents matched the tested app and Quick Look extension. Both Apple jobs record frame indices and timestamps directly after the front image assignment and compute CRCs after playback. The paired baseline uses [36e0b8fcc5c3](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/36e0b8fcc5c36c0da25f2f01f2219e7ae82d64fc7ab41046de00c553c58e282f) (1.5.0). The [shipping tree](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.5.1) is a separate production export. It excludes the corpora, test tools and workflows.

[Windows and portable regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52317934647) · [Standalone Windows kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52317934640) · [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52317934628) · [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52317934614) · [Windows folder navigation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52317934863) · [Additional motion timings](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52320814285) · [Display link comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52322962466)

### How to repeat the checks

1. In the development tree use the [build instructions](RELEASE_1.5.1_README.md#build-the-self-contained-source) with testing enabled. The exact toolchain, baseline commits, invocations and alternating orders are preserved in [the Stage 56 jobs](../history/workflows). Run the complete registered suite in a Release build with `ctest --test-dir build -C Release --output-on-failure --no-tests=error`. For single-configuration builds choose Release during configuration.
2. The registered [long timeline test](../tests/stage56_tests.cpp) covers streamed tails, late failure, vector holds and looping. The [row test](../tests/stage55_tests.cpp) checks exact row restoration, palette handling and playback against scalar decoding. For the external motion sets fetch each HTTPS item as bytes, check the declared length and SHA-256 and pipe the bytes separately to [stage48_playback](../tools/stage48_playback.cpp) and [stage42_replay](../tools/stage42_replay.cpp) with `--motion` on the latter. Compare frame count, plays, wrap, sizes and image hashes. Timing fields depend on the host. The test entry points link against the project codec and thumbnail libraries. The release does not download a test corpus.
3. For the Apple timing runs, use the unmodified application builds for package and performance checks first. The clock and paint tests then replace only the entry point in two disposable copies. Never ship the instrumented app. Verify installer payloads, architectures and versions and compare the production export against the tag.

Windows installers are unsigned. The macOS application and Quick Look extension are ad hoc signed. The installer is unsigned and has no Apple notarisation. System policy can restrict installation or extension activation. Hosted checks do not cover physical Snapdragon hardware, panel latency, cold boot, manual Explorer or Finder interaction or an in-place macOS upgrade. Finder routing for specialised formats depends on its content-type classification. Known codec and document limitations are listed in the [product overview](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1.5.1/README.md#supported-files) and [Stage 54 report](STAGE_54.md).

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.5.1) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52326449539)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.5.0 and skipped the update from 1.5.1.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.5.1-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.1/ClassicPhotoViewer-1.5.1-Windows-ARM64-source.zip) | 1811081 | `cbfc80e6c755df0853ff315823556c7b993199fc0c006e7df965719532cfcf92` |
| [ClassicPhotoViewer-1.5.1-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.1/ClassicPhotoViewer-1.5.1-Windows-x64-AMD64-source.zip) | 1812691 | `cfeba252c5dfb1bba965f48d78a32d81743169991f1b2bb976460a2927518842` |
| [ClassicPhotoViewer-1.5.1-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.1/ClassicPhotoViewer-1.5.1-macOS-Apple-silicon-arm64-source.zip) | 1660404 | `671eef1c05ab2aa5c043cb239683e4e0b05afcf7b7da6e6c33d6c64a43bc4568` |
| [ClassicPhotoViewer-1.5.1-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.1/ClassicPhotoViewer-1.5.1-macOS-Apple-silicon-arm64.pkg) | 5871738 | `ee3b4313bb7017f5b3d0557ad847ac62b595c5ebf3de46f8a3cfcb5d43107d68` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.1/ClassicPhotoViewerSetup-arm64.exe) | 12823040 | `25b4bcb5058377b5ec59e410b227aaf4cae0edbeef7e21bda99023206100c7d5` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.1/ClassicPhotoViewerSetup.exe) | 13492224 | `45fd7623133d4b70f03e5beeb7f2e2d273a267b4a781f62cdb43db0dd529e63d` |
