# Classic Photo Viewer UI 1.5.0

Stage 55 closes the 1.4.0 development cycle for Windows x64 (AMD64), Windows ARM64 and macOS on Apple silicon. Its focus is the visible delay between animation frames, memory used by long sequences, unnecessary copies, speculative I/O and release size.

## Results at a glance

* On macOS 26.7.3, the CPV-2 animation score rose **14.2%** from 1.4.9. Animated WebP reduced median time from 10.84 to 6.69 ms. GIF increased from 1.41 to 1.51 ms and APNG from 18.71 to 19.59 ms. The benchmark times decoding. The AppKit test below also checks when the viewer actually publishes the picture.
* Direct observation of 144 AppKit transitions per version on macOS 26 gave a median delay past the target of 147.7 → 145.2 ms and p95 of 156.7 → 150.6 ms. GIF alone went from 95.0 to 146.2 ms. macOS 15 also recorded higher combined median delay, 51.1 → 71.1 ms. These figures include substantial scheduling and window-server variation. In the two baseline macOS 15 processes mean lateness was 42.6 and 89.5 ms. The test proves frame order and content. It does not demonstrate smooth presentation on a physical display.
* In the separate macOS 26 viewer test, median resident memory fell 38.3% for animated WebP and 27.2% for APNG. Median total active time rose 22.9% for APNG, but the 95th percentile fell from 36.00 to 28.81 ms. The CPV-2 process peak changed by +0.1%. Memory savings depend heavily on the image and how it is displayed.
* CPV-2 Overall rose 6.4% on Windows AMD64, 2.2% on Windows ARM64, 15.7% on macOS 15 and 4.8% on macOS 26. The application executables shrank 6.0%, 4.3% and 5.6% respectively on Windows AMD64, Windows ARM64 and macOS (packaged on macOS 15).
* Regressions remain in individual workloads. The thumbnail score fell 4.6% on macOS 26 and 0.4% on Windows ARM64. When the viewer was launched with a file, time to first display fell 12.9% on macOS 26 and 14.2% on macOS 15. The file-backed test of 50 repeated thumbnail requests took 2.2% less time on macOS 26 and 0.4% more on macOS 15. Total first file-open time for 15 photos increased 4.0% on macOS 26 and 5.2% on macOS 15, excluding process launch and drawing. A warmed Windows ARM64 launch reached 245 ms in one of ten trials.
* All 1,222 registered tests passed, with no skipped tests. Supplemental file, timing and packaging probes are separate. These hosted measurements describe these runs. They cannot guarantee the same performance for other images, hardware or background load.

## What changed

### Scheduling on macOS

Previously the timer fired at the frame deadline and only then dispatched the next decode. The worker, composition and transfer time all landed after the intended presentation time. The new viewer can prepare one frame in advance on its serial worker. The existing clock still decides when to present it. The previous image stays visible if work runs late. Pause keeps the pending frame and a successful change of file discards the old result. Neither a new timer nor a stream of background jobs runs for an idle photo.

Lookahead applies to animation canvases of at most 8,388,608 pixels with delays of at most 500 ms and no pending detail rendering. Other cases keep the deadline-driven path. The player preserves the declared frame order, loop count, disposal, blending, transparency and delays. The one-frame allowance can increase the live display memory for some animations.

### Fewer copies and retained pixels

* Windows can draw immutable replacements from their owner for as long as it is active. Rotation and mutable canvases still use independent pixels. The reusable matte buffer is capped at 16 MiB.
* GIF expansion compares whole index rows within a palette and avoids redundant palette lookups. PNG can reuse a Sub-filtered RGBA animation row after an exact comparison. VP8L checks for identical bit sequences on complete row boundaries only in a restricted, independent literal and horizontal-run case.
* Large eligible WebP and APNG timelines can store a repeated run of identical full-width rows once. This applies to batches of independent replacement frames at a retained-data threshold of 24 MiB or more. The first frame stays directly accessible. One reusable buffer expands later frames. High-variation frames, partial rectangles, composition snapshots and raw decoder APIs retain their normal representation. The full uncompressed size still counts against decoder limits.
* The [row-storage test](../tests/stage55_tests.cpp) retained 25,032,704 bytes for the WebP sequence and 29,932,544 for APNG, down from 99,532,800 bytes each. Eleven out of twelve frames were compacted in each generated Full HD sequence. This comparison covers retained frame data only. It excludes the shared expansion buffer, display surfaces, worker scratch and allocator overhead. The frame checks span two loops, including colour bytes beneath zero alpha.

### I/O and package size

On fixed Windows drives, speculative reads of a neighbouring file are capped at 4 MiB, down from 16 MiB. The reader checks for obsolete work between chunks. macOS coalesces requests for 30 ms before advising the filesystem about at most 2 MiB, down from 4 MiB. A newer request cancels the older hint. These limits affect read-ahead only. They do not cap the size or precision of the opened picture.

Release builds favour smaller code in selected document, container, scene and reporting units. Photo pixel kernels, entropy processing and benchmark timing paths retain speed-oriented optimisation. The production sources use project-owned native C++23 on all three platforms. There are no new runtime libraries or system image decoders. CPV-2 is still the default. Both benchmark suites keep their inputs and scoring rules.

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
* For 100 JPEG XL inputs, the scalar and automatic paths matched at full size and the five thumbnail sizes, including 91 images and nine expected rejections. Two long-running spline cases required a longer timeout during concurrent testing.
* [Nikon ND2](stage54-nd2.jsonl) matched the previous results across 106 distinct files totalling 12,561,171,475 bytes, including selected pages and five thumbnail sizes. The scientific, medical and texture replay matched all 1,193 sets of dimensions and fingerprints. Its main pass displayed 1,013 and produced 1,012 first-size thumbnails. The largest [XISF](stage43-xisf.jsonl) also passed the large-file thumbnail path.
* The [document comparison](stage53-documents.jsonl) preserved the expected output for 3,155 files, including 2,047 PDFs. It reproduced 2,599 displayed results and 556 rejections. This checks the recorded views of the files. It does not certify all pages or the fidelity of every font.
* The [vector and additional animation replay](stage51-vectors.jsonl) covered 1,443 records. The [artwork replay](stage52-artwork.jsonl) covered 256 inputs. The [layer set](stage52-layers.jsonl) covered 558 records and 773 original and derived cases, including recompressed and preview-stripped variants. There were 496 layered renders, 247 merged images, 21 previews, six regular images and three rejections.

## Native regression

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 207 | 0 |
| Windows ARM64 | 207 | 0 |
| macOS 15 arm64 | 203 | 0 |
| Linux x64 | 201 | 0 |
| Linux ARM64 | 201 | 0 |
| macOS 26 arm64 | 203 | 0 |
| **Total** | **1222** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

## Performance

The reference is 1.4.9. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.5.0. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V74 80-Core Processor | 22514.92 → 23323.35 (+3.6%) | 27281.17 → 27985.30 (+2.6%) | 74808.60 → 102373.67 (+36.8%) | 25878.75 → 27538.74 (+6.4%) | 538.17 → 538.40 (+0.0%) |
| Windows ARM64 | Cobalt 200 | 31665.35 → 32224.07 (+1.8%) | 36519.58 → 36389.37 (-0.4%) | 156043.82 → 170026.19 (+9.0%) | 37673.39 → 38520.26 (+2.2%) | 546.81 → 547.49 (+0.1%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 32206.46 → 36776.13 (+14.2%) | 36258.93 → 41703.82 (+15.0%) | 112442.54 → 146663.71 (+30.4%) | 36921.99 → 42720.64 (+15.7%) | 808.07 → 799.75 (-1.0%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 42309.31 → 44446.48 (+5.1%) | 50264.47 → 47949.65 (-4.6%) | 163284.42 → 186441.36 (+14.2%) | 49232.45 → 51577.21 (+4.8%) | 907.29 → 908.62 (+0.1%) |

## Animation presentation on Apple silicon

A first probe that polled the front image and read back pixels during playback produced a loop mismatch on macOS 15. We discarded that measurement. The [replacement check](../tools/stage55_clock.cpp) observes each assignment inside the actual viewer, records the index and time, keeps the surface alive and reads its pixels after the clock stops. The hook is only in the test copy. It runs the AppKit viewer with a test entry point. The main run-loop and window service on these virtual machines exhibit considerable jitter, including delays longer than a full frame. The original polling check could conflate multiple assignments in one iteration. The mismatch did not recur in the direct checks. The original polling test completed on macOS 26 and reported 148.93 → 88.75 ms median delay. We keep those estimates separate from the direct measurements. It holds playback paused, then records when the front image changes relative to its scheduled deadline over two full loops. Both versions run twice each in A B B A order on each OS. Each row covers 48 transitions per version. The checks reject early transitions, missing frames, a changed frame while paused or mismatched frame CRCs across builds or loops. These are application publication times on hosted Macs. Physical panel scanout, refresh cadence and power use are outside this measurement. Lower is better.

| Host | Animation | Median lateness ms | p95 ms | Over 5 ms |
| --- | --- | ---: | ---: | ---: |
| macOS 15 | GIF | 36.457 → 70.010 (+92.0%) | 150.402 → 150.333 (-0.0%) | 40 → 41 |
| macOS 15 | WebP | 48.601 → 77.144 (+58.7%) | 152.031 → 150.021 (-1.3%) | 48 → 45 |
| macOS 15 | APNG | 63.800 → 67.659 (+6.0%) | 151.308 → 149.996 (-0.9%) | 48 → 44 |
| macOS 15 | **Combined** | 51.082 → 71.137 (+39.3%) | 151.175 → 150.047 (-0.7%) | 136 → 130 |
| macOS 26 | GIF | 94.989 → 146.186 (+53.9%) | 150.844 → 150.875 (+0.0%) | 45 → 44 |
| macOS 26 | WebP | 147.972 → 143.447 (-3.1%) | 154.946 → 150.205 (-3.1%) | 48 → 48 |
| macOS 26 | APNG | 150.154 → 144.958 (-3.5%) | 164.663 → 150.701 (-8.5%) | 48 → 45 |
| macOS 26 | **Combined** | 147.705 → 145.233 (-1.7%) | 156.679 → 150.576 (-3.9%) | 141 → 137 |

### Preparation and memory

The [split measurement](../tools/stage55_motion.cpp) uses the same three 12-frame CPV-2 sequences in native C++. Each version runs in four processes with nine measurements per sequence per process. The table compares 1.4.9 with the 1.5.0 viewer path, including compact-frame expansion. Prepare includes the player and the first image. Active time sums preparation and the next eleven advances inside each run, with no waiting, drawing or hashing on the clock. RSS is the median resident size sampled with the player alive after the last frame. It includes allocator state from earlier sequences. CPV-2 timing in the separate table uses the public decoders and the unchanged benchmark rules. Both paths must match every recorded image digest. Expanding compact rows shifts some work to later frames on the worker queue. Percentage changes are omitted for baselines below 0.01 ms.

| Host | Sequence | Prepare ms | Eleven advances ms | Active median ms | Active p95 ms | RSS MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | GIF | 1.798 → 1.646 (-8.4%) | 0.781 → 0.587 (-24.8%) | 2.609 → 2.210 (-15.3%) | 6.710 → 4.145 (-38.2%) | 25.305 → 24.039 (-5.0%) |
| macOS 15 | WebP | 18.397 → 13.894 (-24.5%) | 0.004 → 2.326 | 18.400 → 16.279 (-11.5%) | 47.676 → 32.589 (-31.6%) | 153.172 → 96.117 (-37.2%) |
| macOS 15 | APNG | 27.755 → 21.659 (-22.0%) | 0.002 → 2.727 | 27.758 → 24.251 (-12.6%) | 42.574 → 38.323 (-10.0%) | 205.977 → 136.203 (-33.9%) |
| macOS 26 | GIF | 0.980 → 0.961 (-1.9%) | 0.367 → 0.443 (+20.7%) | 1.358 → 1.417 (+4.3%) | 4.059 → 2.632 (-35.1%) | 18.578 → 18.453 (-0.7%) |
| macOS 26 | WebP | 10.436 → 7.750 (-25.7%) | 0.002 → 1.767 | 10.438 → 9.411 (-9.8%) | 43.843 → 12.769 (-70.9%) | 138.000 → 85.078 (-38.3%) |
| macOS 26 | APNG | 18.127 → 20.454 (+12.8%) | 0.002 → 1.846 | 18.129 → 22.280 (+22.9%) | 36.001 → 28.810 (-20.0%) | 170.656 → 124.281 (-27.2%) |

## Time to first display

The [test entry point](../tools/stage52_paint.cpp) calls the original AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The test uses a disposable checkout. The release contains no timing entry point. The command-line test supplies a file at process entry. The deferred test supplies the name through a test environment variable and requests the file immediately after AppKit finishes launching. Earlier tests which passed the file on the command line could let AppKit request it ahead of the test callback. This version checks that there has been no earlier request. Compare versions within this run. It reports both the total time and the portion after the request. The ready-window test pumps the event loop for 350 ms before requesting the first file. For each scenario and input, eight fresh processes run in a balanced order. Each cell gives the median of four times in ms per version. Timing starts inside the C++ entry point and ends when the AppKit display call returns. The filesystem cache stays enabled. This excludes earlier loader work and physical monitor latency.

The summary is the geometric mean of 15 per-file medians. A separate pooled p95 uses the nearest rank across the 60 individual times per build and scenario. The additional GIF row covers its first frame and stays outside both aggregates. Lower times are better.

### macOS 15 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52299633873)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 236.83 → 198.60 (-16.14%) | 250.73 → 216.61 (-13.61%) | 68.36 → 76.01 (+11.19%) | 55.23 → 62.59 (+13.33%) |
| JPEG 24 MP progressive | 273.73 → 233.51 (-14.69%) | 358.71 → 320.44 (-10.67%) | 192.69 → 178.54 (-7.34%) | 169.19 → 180.96 (+6.95%) |
| JPEG 48 MP baseline | 247.19 → 199.35 (-19.35%) | 257.23 → 221.06 (-14.06%) | 92.21 → 88.15 (-4.41%) | 83.92 → 84.72 (+0.95%) |
| PNG 4 MP RGB | 239.18 → 187.31 (-21.69%) | 190.73 → 186.80 (-2.06%) | 49.51 → 53.75 (+8.57%) | 10.35 → 11.17 (+7.94%) |
| PNG 12 MP RGBA | 246.05 → 193.59 (-21.32%) | 227.44 → 202.06 (-11.16%) | 60.56 → 60.20 (-0.59%) | 68.82 → 56.48 (-17.94%) |
| WebP 4 MP lossless | 217.08 → 177.32 (-18.32%) | 224.39 → 187.36 (-16.50%) | 58.78 → 49.58 (-15.65%) | 7.27 → 7.73 (+6.36%) |
| WebP 12 MP lossy | 228.42 → 196.06 (-14.16%) | 272.71 → 251.73 (-7.69%) | 102.34 → 108.98 (+6.49%) | 93.94 → 95.01 (+1.14%) |
| HEIC 12 MP 8-bit | 219.65 → 193.75 (-11.79%) | 262.07 → 230.21 (-12.16%) | 94.39 → 96.95 (+2.72%) | 84.22 → 92.16 (+9.42%) |
| HEIC 48 MP 10-bit | 451.46 → 435.00 (-3.65%) | 510.64 → 466.86 (-8.57%) | 347.85 → 345.37 (-0.71%) | 330.39 → 312.26 (-5.49%) |
| AVIF 4 MP 8-bit | 224.65 → 189.75 (-15.53%) | 307.37 → 277.65 (-9.67%) | 143.20 → 154.45 (+7.86%) | 137.92 → 131.48 (-4.67%) |
| AVIF 12 MP 10-bit | 360.36 → 328.27 (-8.90%) | 428.26 → 378.65 (-11.58%) | 263.79 → 253.41 (-3.94%) | 319.90 → 310.98 (-2.79%) |
| JPEG XL 12 MP lossy | 215.79 → 197.59 (-8.43%) | 215.60 → 184.54 (-14.41%) | 54.12 → 53.01 (-2.05%) | 59.09 → 48.99 (-17.09%) |
| JPEG XL 24 MP lossless | 234.37 → 204.77 (-12.63%) | 223.64 → 200.78 (-10.22%) | 63.54 → 66.45 (+4.57%) | 84.53 → 100.57 (+18.98%) |
| GIF 800 x 600 | 221.10 → 193.96 (-12.27%) | 209.43 → 181.44 (-13.37%) | 46.66 → 45.08 (-3.39%) | 6.76 → 5.95 (-11.95%) |
| BMP 12 MP | 220.75 → 186.31 (-15.60%) | 223.57 → 184.32 (-17.56%) | 60.20 → 50.58 (-15.99%) | 39.33 → 41.75 (+6.14%) |
| BMP 48 MP | 225.63 → 205.74 (-8.82%) | 236.28 → 200.18 (-15.28%) | 66.55 → 65.29 (-1.89%) | 40.91 → 42.37 (+3.57%) |
| **Geometric mean** | 250.25 → 214.69 (-14.21%) | 268.75 → 237.15 (-11.76%) | 93.66 → 92.66 (-1.06%) | 68.92 → 69.81 (+1.29%) |
| **Pooled p95** | 417.57 → 416.95 (-0.15%) | 504.42 → 441.78 (-12.42%) | 340.38 → 338.41 (-0.58%) | 336.56 → 316.81 (-5.87%) |

The 64 launches with a command-line file generated 64 open requests in 1.4.9 and 64 in 1.5.0. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

### macOS 26 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52299633980)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 337.92 → 287.44 (-14.94%) | 599.62 → 461.98 (-22.95%) | 197.52 → 161.85 (-18.06%) | 174.26 → 283.10 (+62.46%) |
| JPEG 24 MP progressive | 458.85 → 420.27 (-8.41%) | 672.68 → 578.30 (-14.03%) | 313.01 → 292.47 (-6.56%) | 457.49 → 525.16 (+14.79%) |
| JPEG 48 MP baseline | 492.39 → 450.20 (-8.57%) | 1246.93 → 1363.11 (+9.32%) | 294.26 → 360.46 (+22.50%) | 483.64 → 474.45 (-1.90%) |
| PNG 4 MP RGB | 481.47 → 418.88 (-13.00%) | 379.48 → 313.08 (-17.50%) | 104.71 → 72.77 (-30.51%) | 71.39 → 52.18 (-26.90%) |
| PNG 12 MP RGBA | 501.70 → 378.05 (-24.65%) | 467.61 → 394.14 (-15.71%) | 192.76 → 141.05 (-26.83%) | 167.88 → 160.62 (-4.33%) |
| WebP 4 MP lossless | 367.75 → 318.18 (-13.48%) | 296.27 → 284.91 (-3.84%) | 66.15 → 64.22 (-2.93%) | 48.80 → 48.59 (-0.43%) |
| WebP 12 MP lossy | 512.41 → 417.16 (-18.59%) | 441.69 → 375.10 (-15.08%) | 218.50 → 162.65 (-25.56%) | 222.75 → 253.42 (+13.77%) |
| HEIC 12 MP 8-bit | 406.48 → 382.75 (-5.84%) | 363.71 → 346.14 (-4.83%) | 149.85 → 155.98 (+4.09%) | 220.00 → 215.34 (-2.12%) |
| HEIC 48 MP 10-bit | 1475.34 → 1423.16 (-3.54%) | 1555.20 → 1429.64 (-8.07%) | 605.61 → 492.35 (-18.70%) | 887.28 → 779.46 (-12.15%) |
| AVIF 4 MP 8-bit | 351.51 → 319.32 (-9.16%) | 474.83 → 362.10 (-23.74%) | 167.72 → 147.00 (-12.36%) | 191.32 → 209.61 (+9.56%) |
| AVIF 12 MP 10-bit | 563.37 → 455.35 (-19.17%) | 502.52 → 479.98 (-4.49%) | 291.43 → 274.55 (-5.79%) | 427.04 → 451.96 (+5.83%) |
| JPEG XL 12 MP lossy | 388.34 → 354.44 (-8.73%) | 337.70 → 291.09 (-13.80%) | 130.51 → 107.27 (-17.81%) | 136.09 → 142.75 (+4.90%) |
| JPEG XL 24 MP lossless | 444.76 → 394.65 (-11.27%) | 481.16 → 417.15 (-13.30%) | 204.06 → 187.29 (-8.22%) | 290.10 → 247.70 (-14.62%) |
| GIF 800 x 600 | 291.40 → 250.75 (-13.95%) | 287.24 → 247.61 (-13.80%) | 60.51 → 50.14 (-17.13%) | 26.45 → 26.90 (+1.72%) |
| BMP 12 MP | 384.36 → 314.12 (-18.28%) | 391.64 → 292.27 (-25.37%) | 149.47 → 105.53 (-29.39%) | 214.40 → 185.76 (-13.36%) |
| BMP 48 MP | 661.51 → 577.86 (-12.65%) | 783.72 → 1294.44 (+65.17%) | 348.46 → 264.41 (-24.12%) | 536.80 → 606.86 (+13.05%) |
| **Geometric mean** | 482.93 → 420.82 (-12.86%) | 532.56 → 484.41 (-9.04%) | 199.95 → 171.19 (-14.39%) | 234.82 → 238.57 (+1.59%) |
| **Pooled p95** | 1247.89 → 1254.16 (+0.50%) | 1498.68 → 1445.40 (-3.56%) | 577.73 → 467.43 (-19.09%) | 748.35 → 716.38 (-4.27%) |

The 64 launches with a command-line file generated 64 open requests in 1.4.9 and 64 in 1.5.0. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

## macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.4.9 → 1.5.0. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 | 1336.6 → 1405.9 (+5.18%) | 574.0 → 602.9 (+5.04%) | 236.4 → 240.5 (+1.72%) | 1274.8 → 1279.4 (+0.37%) |
| macOS 26 | 1356.7 → 1411.1 (+4.01%) | 434.3 → 449.4 (+3.47%) | 202.8 → 199.8 (-1.48%) | 1107.5 → 1082.8 (-2.23%) |

## Opening files through the Apple viewer

The [file probe](../tools/stage25_mac_io.cpp) opens each input through the viewer’s native Media constructor. Each case ran in both orders, one alternating group per input. This is a different measurement from decoding the entire in-memory CPV-2 suite or starting the viewer and drawing through AppKit. Times are in ms. SD is the population standard deviation across four run medians. The repeated p95 is the mean of the slowest of five opens in each run.

### macOS 15 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 52.17 → 56.60 (+8.5%) | 0.57 → 0.52 (-9.8%) | 0.88 → 0.75 (-13.9%) | 0.14 → 0.05 |
| JPEG 24 MP progressive | 148.17 → 167.41 (+13.0%) | 142.02 → 166.42 (+17.2%) | 150.62 → 203.69 (+35.2%) | 9.09 → 12.25 |
| JPEG 48 MP baseline | 69.53 → 74.56 (+7.2%) | 70.50 → 67.76 (-3.9%) | 83.62 → 73.10 (-12.6%) | 3.36 → 5.19 |
| PNG 4 MP RGB | 18.10 → 12.49 (-31.0%) | 0.09 → 0.11 (+13.7%) | 0.14 → 0.17 (+14.7%) | 0.02 → 0.03 |
| PNG 12 MP RGBA | 35.34 → 41.62 (+17.8%) | 0.71 → 0.75 (+5.4%) | 0.84 → 0.91 (+8.8%) | 0.03 → 0.04 |
| WebP 4 MP lossless | 11.74 → 8.38 (-28.6%) | 0.22 → 0.14 (-36.2%) | 0.33 → 0.27 (-16.9%) | 0.05 → 0.03 |
| WebP 12 MP lossy | 85.59 → 96.79 (+13.1%) | 0.19 → 0.20 (+9.1%) | 0.27 → 0.42 (+57.7%) | 0.02 → 0.02 |
| HEIC 12 MP 8-bit | 85.34 → 83.10 (-2.6%) | 0.09 → 0.07 (-16.5%) | 0.12 → 0.12 (-1.5%) | 0.03 → 0.01 |
| HEIC 48 MP 10-bit | 284.99 → 302.79 (+6.2%) | 294.19 → 302.61 (+2.9%) | 310.39 → 337.81 (+8.8%) | 12.46 → 22.44 |
| AVIF 4 MP 8-bit | 132.63 → 117.75 (-11.2%) | 0.11 → 0.08 (-25.5%) | 0.17 → 0.14 (-20.2%) | 0.01 → 0.03 |
| AVIF 12 MP 10-bit | 277.29 → 273.50 (-1.4%) | 0.18 → 0.20 (+8.0%) | 0.24 → 0.30 (+26.0%) | 0.01 → 0.04 |
| JPEG XL 12 MP lossy | 33.46 → 31.04 (-7.2%) | 0.14 → 0.18 (+22.5%) | 0.21 → 0.28 (+33.9%) | 0.02 → 0.04 |
| JPEG XL 24 MP lossless | 43.21 → 43.55 (+0.8%) | 30.71 → 31.03 (+1.1%) | 34.44 → 35.01 (+1.7%) | 1.71 → 1.25 |
| BMP 12 MP | 13.69 → 17.84 (+30.3%) | 7.38 → 6.76 (-8.4%) | 8.71 → 7.83 (-10.1%) | 0.46 → 0.63 |
| BMP 48 MP | 45.36 → 78.49 (+73.0%) | 26.86 → 26.07 (-2.9%) | 30.75 → 37.29 (+21.2%) | 3.63 → 2.65 |

### macOS 26 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 57.76 → 73.33 (+27.0%) | 0.33 → 0.34 (+1.4%) | 0.66 → 1.29 (+95.1%) | 0.04 → 0.04 |
| JPEG 24 MP progressive | 206.25 → 215.05 (+4.3%) | 135.07 → 127.19 (-5.8%) | 167.00 → 146.59 (-12.2%) | 15.75 → 10.53 |
| JPEG 48 MP baseline | 79.28 → 95.33 (+20.2%) | 60.39 → 59.79 (-1.0%) | 72.60 → 79.42 (+9.4%) | 11.80 → 11.42 |
| PNG 4 MP RGB | 11.66 → 12.23 (+4.8%) | 0.07 → 0.08 (+5.3%) | 0.09 → 0.10 (+14.3%) | 0.01 → 0.01 |
| PNG 12 MP RGBA | 37.55 → 41.10 (+9.4%) | 0.49 → 0.50 (+1.0%) | 0.72 → 1.02 (+42.3%) | 0.05 → 0.04 |
| WebP 4 MP lossless | 9.49 → 7.73 (-18.6%) | 0.13 → 0.14 (+2.1%) | 0.26 → 0.24 (-8.0%) | 0.01 → 0.02 |
| WebP 12 MP lossy | 89.53 → 84.19 (-6.0%) | 0.17 → 0.18 (+0.5%) | 0.20 → 0.22 (+8.9%) | 0.01 → 0.03 |
| HEIC 12 MP 8-bit | 143.29 → 113.57 (-20.7%) | 0.08 → 0.08 (-3.7%) | 0.12 → 0.12 (+4.8%) | 0.03 → 0.02 |
| HEIC 48 MP 10-bit | 243.34 → 287.52 (+18.2%) | 197.25 → 220.66 (+11.9%) | 206.13 → 241.52 (+17.2%) | 2.65 → 40.05 |
| AVIF 4 MP 8-bit | 106.95 → 105.06 (-1.8%) | 0.06 → 0.07 (+21.4%) | 0.09 → 0.13 (+52.4%) | 0.00 → 0.02 |
| AVIF 12 MP 10-bit | 226.58 → 207.01 (-8.6%) | 0.14 → 0.16 (+12.9%) | 0.16 → 0.20 (+25.9%) | 0.01 → 0.02 |
| JPEG XL 12 MP lossy | 29.63 → 26.41 (-10.9%) | 0.14 → 0.13 (-5.9%) | 0.15 → 0.15 (-0.3%) | 0.01 → 0.01 |
| JPEG XL 24 MP lossless | 37.22 → 34.62 (-7.0%) | 20.44 → 21.25 (+4.0%) | 25.64 → 23.10 (-9.9%) | 2.55 → 1.07 |
| BMP 12 MP | 17.51 → 29.46 (+68.2%) | 4.22 → 3.89 (-7.8%) | 4.99 → 4.64 (-7.1%) | 0.54 → 0.29 |
| BMP 48 MP | 60.60 → 78.46 (+29.5%) | 15.29 → 14.91 (-2.5%) | 16.97 → 17.90 (+5.5%) | 1.14 → 1.52 |

## Apple silicon file and thumbnail latency

The interleaved comparison uses the [desktop file interfaces](../tools/stage25_mac_io.cpp) in fresh processes. The four generated CPV-2 files are identical for both versions. No input generation, comparison, process start or drawing time is in these measurements. OS cache stays on. For each file the two builds alternate in a balanced order with six processes per version. The JPEG XL decoding changes in this run are identical to the release. Subsequent scientific container changes are included in full regression.

Each cell shows 1.4.9 → 1.5.0 in milliseconds unless noted. First open includes reading the file. Repeat uses the next five opens in the same process. A 64 MiB decoded-image budget means the large files generally require another decode. The first thumbnail measurement at each size is a cache miss. Repeat times include rereading and comparing the complete compressed file before returning a cached bitmap. A new Quick Look process or another file can prevent reuse.

### macOS 15

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52299633873)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 72.91 → 78.36 (+7.47%) | 75.89 → 83.34 (+9.81%) | 0.0892 → 0.0919 (+3.01%) | 178.02 → 176.86 (-0.65%) |
| HEIC 48 MP, 10-bit | 306.25 → 312.89 (+2.17%) | 354.09 → 364.26 (+2.87%) | 298.1425 → 313.1070 (+5.02%) | 356.48 → 354.39 (-0.59%) |
| JPEG XL 12 MP, VarDCT | 24.14 → 22.65 (-6.18%) | 29.35 → 29.31 (-0.14%) | 0.1599 → 0.1599 (+0.04%) | 125.35 → 125.14 (-0.17%) |
| JPEG XL 24 MP, Modular | 32.69 → 30.33 (-7.23%) | 34.37 → 31.93 (-7.11%) | 29.7097 → 30.3992 (+2.32%) | 108.53 → 108.47 (-0.06%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 81.95 → 78.03 (-4.78%) | 86.62 → 103.25 (+19.20%) | 0.0146 → 0.0146 (+0.14%) | 0.0791 → 0.0712 (-10.06%) |
| HEIC 12 MP, 8-bit | 128 | 81.00 → 80.07 (-1.14%) | 88.74 → 120.64 (+35.95%) | 0.0146 → 0.0159 (+9.14%) | 0.1070 → 0.0868 (-18.88%) |
| HEIC 12 MP, 8-bit | 256 | 79.16 → 76.03 (-3.94%) | 80.67 → 98.43 (+22.02%) | 0.0170 → 0.0177 (+4.30%) | 0.0919 → 0.0917 (-0.11%) |
| HEIC 12 MP, 8-bit | 512 | 79.90 → 76.86 (-3.80%) | 84.51 → 109.27 (+29.30%) | 0.0314 → 0.0311 (-0.86%) | 0.1493 → 0.1453 (-2.71%) |
| HEIC 12 MP, 8-bit | 1024 | 86.85 → 84.49 (-2.71%) | 109.35 → 96.43 (-11.81%) | 0.2991 → 0.2921 (-2.33%) | 0.4452 → 0.4180 (-6.09%) |
| JPEG XL 12 MP, VarDCT | 96 | 25.05 → 24.90 (-0.58%) | 31.95 → 26.65 (-16.60%) | 0.0346 → 0.0344 (-0.42%) | 0.1656 → 0.1328 (-19.77%) |
| JPEG XL 12 MP, VarDCT | 128 | 27.99 → 26.00 (-7.12%) | 31.69 → 28.06 (-11.45%) | 0.0532 → 0.0375 (-29.58%) | 0.1278 → 0.1487 (+16.35%) |
| JPEG XL 12 MP, VarDCT | 256 | 25.74 → 24.78 (-3.74%) | 27.20 → 31.76 (+16.78%) | 0.0375 → 0.0386 (+2.77%) | 0.1518 → 0.1482 (-2.33%) |
| JPEG XL 12 MP, VarDCT | 512 | 25.63 → 25.44 (-0.75%) | 28.01 → 35.20 (+25.66%) | 0.0544 → 0.0539 (-0.77%) | 0.2238 → 0.2295 (+2.55%) |
| JPEG XL 12 MP, VarDCT | 1024 | 32.09 → 33.82 (+5.40%) | 34.65 → 35.46 (+2.35%) | 0.3039 → 0.3617 (+19.01%) | 0.4446 → 0.5170 (+16.27%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### macOS 26

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52299633980)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 62.70 → 59.98 (-4.35%) | 91.99 → 75.43 (-18.00%) | 0.0730 → 0.0763 (+4.57%) | 136.56 → 136.58 (+0.01%) |
| HEIC 48 MP, 10-bit | 225.16 → 226.57 (+0.62%) | 250.60 → 276.04 (+10.15%) | 197.2105 → 192.2485 (-2.52%) | 346.66 → 346.65 (-0.00%) |
| JPEG XL 12 MP, VarDCT | 20.53 → 20.05 (-2.33%) | 25.07 → 26.37 (+5.18%) | 0.1302 → 0.1236 (-5.04%) | 111.23 → 111.25 (+0.01%) |
| JPEG XL 24 MP, Modular | 27.44 → 27.15 (-1.03%) | 35.96 → 35.99 (+0.08%) | 18.1851 → 22.6465 (+24.53%) | 108.41 → 108.35 (-0.06%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 51.40 → 49.49 (-3.71%) | 66.20 → 61.50 (-7.10%) | 0.0143 → 0.0143 (-0.14%) | 0.0889 → 0.0820 (-7.67%) |
| HEIC 12 MP, 8-bit | 128 | 49.58 → 48.64 (-1.90%) | 61.54 → 62.29 (+1.23%) | 0.0146 → 0.0146 (-0.43%) | 0.0773 → 0.0756 (-2.18%) |
| HEIC 12 MP, 8-bit | 256 | 54.71 → 56.97 (+4.12%) | 63.28 → 61.67 (-2.54%) | 0.0175 → 0.0177 (+1.31%) | 0.0892 → 0.0891 (-0.12%) |
| HEIC 12 MP, 8-bit | 512 | 49.17 → 51.15 (+4.02%) | 69.20 → 93.37 (+34.92%) | 0.0293 → 0.0307 (+4.69%) | 0.1554 → 0.1918 (+23.42%) |
| HEIC 12 MP, 8-bit | 1024 | 56.23 → 58.02 (+3.18%) | 65.27 → 67.97 (+4.14%) | 0.0857 → 0.0849 (-0.95%) | 0.1642 → 0.1665 (+1.42%) |
| JPEG XL 12 MP, VarDCT | 96 | 19.28 → 17.45 (-9.50%) | 21.82 → 18.08 (-17.13%) | 0.0423 → 0.0356 (-15.76%) | 0.1332 → 0.1141 (-14.39%) |
| JPEG XL 12 MP, VarDCT | 128 | 17.10 → 17.34 (+1.39%) | 18.59 → 19.23 (+3.43%) | 0.0370 → 0.0447 (+20.75%) | 0.1153 → 0.1234 (+7.10%) |
| JPEG XL 12 MP, VarDCT | 256 | 20.47 → 20.56 (+0.45%) | 23.60 → 23.57 (-0.13%) | 0.0396 → 0.0389 (-1.79%) | 0.1386 → 0.1315 (-5.16%) |
| JPEG XL 12 MP, VarDCT | 512 | 16.91 → 17.05 (+0.82%) | 21.99 → 20.71 (-5.83%) | 0.0583 → 0.0590 (+1.18%) | 0.1822 → 0.1668 (-8.45%) |
| JPEG XL 12 MP, VarDCT | 1024 | 25.44 → 23.65 (-7.00%) | 27.26 → 28.52 (+4.63%) | 0.1190 → 0.1360 (+14.27%) | 0.4795 → 0.4333 (-9.64%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### Public HEIC and JPEG XL files on macOS 15

The [separate run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52304701930) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 202.85 → 182.03 (-10.26%) | 8.95 → 9.99 (+11.61%) | 0.3570 → 0.4727 (+32.41%) |
| HEIC 381c81913d9f | 8000×6000 | 1083.72 → 1044.70 (-3.60%) | 983.90 → 1068.98 (+8.65%) | 1042.0650 → 1005.5530 (-3.50%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 369.81 → 327.49 (-11.45%) | 362.88 → 332.23 (-8.44%) | 0.5771 → 0.3019 (-47.70%) |
| HEIC d4ca85af5574 | 4032×3024 | 709.65 → 685.62 (-3.39%) | 11.10 → 11.54 (+3.90%) | 10.8538 → 10.6996 (-1.42%) |
| HEIC 183072b6bdb7 | 3024×4032 | 1206.33 → 1164.68 (-3.45%) | 1188.23 → 1175.66 (-1.06%) | 1222.3200 → 1259.6950 (+3.06%) |
| HEIC 4a604f5f28de | 3000×4000 | 171.26 → 170.19 (-0.62%) | 5.94 → 5.71 (-3.88%) | 5.4976 → 5.4450 (-0.96%) |
| HEIC 6a185aa94b51 | 7008×4672 | 2546.64 → 2521.73 (-0.98%) | 142.10 → 130.20 (-8.37%) | 143.7330 → 133.5030 (-7.12%) |
| HEIC 7d677d740f93 | 3024×4032 | 551.71 → 686.87 (+24.50%) | 555.24 → 593.87 (+6.96%) | 590.7110 → 593.6580 (+0.50%) |
| JXL 69d2f377330a | 2268×1512 | 488.21 → 479.32 (-1.82%) | 477.73 → 484.59 (+1.44%) | 0.7738 → 0.7630 (-1.40%) |
| JXL e1772c603a30 | 2268×1512 | 504.16 → 538.48 (+6.81%) | 494.44 → 504.23 (+1.98%) | 0.6313 → 0.9766 (+54.70%) |
| JXL a30abf0a98a7 | 2268×1512 | 483.23 → 524.69 (+8.58%) | 521.34 → 505.35 (-3.07%) | 0.8480 → 0.6312 (-25.57%) |
| JXL b86339533a63 | 2268×1512 | 639.07 → 643.04 (+0.62%) | 681.28 → 612.61 (-10.08%) | 0.8837 → 0.7329 (-17.06%) |
| JXL f626d866323d | 2268×1512 | 458.79 → 447.45 (-2.47%) | 449.58 → 434.57 (-3.34%) | 0.8189 → 0.8699 (+6.23%) |
| JXL fc2f06a2c3ef | 2268×1512 | 196.51 → 170.96 (-13.00%) | 19.44 → 20.42 (+5.04%) | 0.1576 → 0.1531 (-2.84%) |
| JXL 9ecb01bed20c | 2268×1512 | 129.15 → 151.67 (+17.43%) | 134.60 → 132.65 (-1.45%) | 0.3081 → 0.1949 (-36.74%) |
| JXL 0ff5da49a712 | 2268×1512 | 84.88 → 87.93 (+3.59%) | 85.19 → 87.45 (+2.66%) | 0.2188 → 0.3239 (+48.02%) |
| **HEIC geometric mean** | 8 inputs | 599.78 → 589.88 (-1.65%) | 108.88 → 109.87 (+0.91%) | 32.7689 → 30.9158 (-5.66%) |
| **JXL geometric mean** | 8 inputs | 305.12 → 311.58 (+2.12%) | 232.06 → 229.85 (-0.95%) | 0.4874 → 0.4817 (-1.17%) |

### Public HEIC and JPEG XL files on macOS 26

The [separate run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52304701930) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 181.26 → 167.92 (-7.36%) | 8.37 → 8.92 (+6.59%) | 0.2101 → 0.1663 (-20.88%) |
| HEIC 381c81913d9f | 8000×6000 | 791.92 → 791.03 (-0.11%) | 852.27 → 859.44 (+0.84%) | 801.5575 → 882.5005 (+10.10%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 197.95 → 196.85 (-0.56%) | 205.76 → 189.40 (-7.95%) | 0.2349 → 0.2054 (-12.55%) |
| HEIC d4ca85af5574 | 4032×3024 | 473.49 → 465.07 (-1.78%) | 8.76 → 8.75 (-0.07%) | 8.5092 → 8.3675 (-1.67%) |
| HEIC 183072b6bdb7 | 3024×4032 | 872.34 → 861.13 (-1.28%) | 859.57 → 922.92 (+7.37%) | 929.8690 → 852.1890 (-8.35%) |
| HEIC 4a604f5f28de | 3000×4000 | 134.34 → 123.70 (-7.92%) | 3.77 → 4.28 (+13.34%) | 3.8944 → 3.9275 (+0.85%) |
| HEIC 6a185aa94b51 | 7008×4672 | 2032.67 → 2009.62 (-1.13%) | 100.64 → 106.34 (+5.66%) | 105.1345 → 103.6855 (-1.38%) |
| HEIC 7d677d740f93 | 3024×4032 | 449.76 → 488.81 (+8.68%) | 445.66 → 451.12 (+1.22%) | 469.3565 → 451.6155 (-3.78%) |
| JXL 69d2f377330a | 2268×1512 | 412.80 → 391.77 (-5.09%) | 389.93 → 381.71 (-2.11%) | 0.7544 → 0.6950 (-7.88%) |
| JXL e1772c603a30 | 2268×1512 | 379.06 → 371.83 (-1.91%) | 368.89 → 369.63 (+0.20%) | 0.6234 → 0.6368 (+2.14%) |
| JXL a30abf0a98a7 | 2268×1512 | 421.25 → 437.78 (+3.92%) | 422.65 → 424.19 (+0.36%) | 0.5396 → 0.7115 (+31.87%) |
| JXL b86339533a63 | 2268×1512 | 484.82 → 470.32 (-2.99%) | 511.06 → 446.90 (-12.55%) | 0.6918 → 0.7956 (+15.02%) |
| JXL f626d866323d | 2268×1512 | 396.30 → 394.74 (-0.39%) | 401.33 → 394.69 (-1.65%) | 0.6319 → 0.6603 (+4.49%) |
| JXL fc2f06a2c3ef | 2268×1512 | 141.25 → 145.04 (+2.68%) | 17.89 → 17.95 (+0.35%) | 0.1796 → 0.2190 (+21.96%) |
| JXL 9ecb01bed20c | 2268×1512 | 120.51 → 133.03 (+10.39%) | 117.49 → 115.07 (-2.06%) | 0.2169 → 0.2085 (-3.89%) |
| JXL 0ff5da49a712 | 2268×1512 | 80.49 → 80.86 (+0.47%) | 78.20 → 78.56 (+0.46%) | 0.2099 → 0.2129 (+1.42%) |
| **HEIC geometric mean** | 8 inputs | 441.42 → 434.59 (-1.55%) | 81.09 → 83.68 (+3.20%) | 22.2539 → 21.1155 (-5.12%) |
| **JXL geometric mean** | 8 inputs | 254.05 → 256.04 (+0.79%) | 194.52 → 190.20 (-2.22%) | 0.4166 → 0.4475 (+7.42%) |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The HEIC and AVIF thumbnail cases are 12 MP and 4 MP respectively, both 8-bit. JPEG XL is 12 MP lossy. The labels correspond to CPV-2 inputs 4, 7, 9 and 11. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | PNG 96 px | 31.06 → 31.24 (+0.6%) | 0.52 → 0.45 (-14.1%) | 0.75 → 0.68 (-10.1%) | 0.05 → 0.06 |
| macOS 15 arm64 | PNG 128 px | 28.88 → 31.34 (+8.5%) | 0.48 → 0.54 (+12.8%) | 0.71 → 0.72 (+0.6%) | 0.08 → 0.11 |
| macOS 15 arm64 | PNG 256 px | 29.92 → 31.48 (+5.2%) | 0.47 → 0.51 (+9.9%) | 0.81 → 0.77 (-4.4%) | 0.05 → 0.07 |
| macOS 15 arm64 | PNG 512 px | 29.60 → 32.45 (+9.6%) | 0.52 → 0.60 (+15.1%) | 0.79 → 0.85 (+7.6%) | 0.09 → 0.18 |
| macOS 15 arm64 | PNG 1024 px | 31.56 → 33.86 (+7.3%) | 0.75 → 0.83 (+11.0%) | 0.98 → 1.05 (+7.0%) | 0.10 → 0.08 |
| macOS 15 arm64 | HEIC 96 px | 77.15 → 79.53 (+3.1%) | 0.0134 → 0.0131 (-2.021%) | 0.1388 → 0.0719 (-48.213%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 128 px | 72.30 → 73.18 (+1.2%) | 0.0145 → 0.0149 (+3.173%) | 0.0722 → 0.0734 (+1.746%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 256 px | 78.72 → 73.63 (-6.5%) | 0.0175 → 0.0170 (-3.268%) | 0.0954 → 0.1174 (+23.022%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 512 px | 73.63 → 81.41 (+10.6%) | 0.0280 → 0.0437 (+55.967%) | 0.13 → 0.24 (+80.0%) | 0.00 → 0.03 |
| macOS 15 arm64 | HEIC 1024 px | 78.55 → 77.20 (-1.7%) | 0.23 → 0.24 (+4.6%) | 0.33 → 0.33 (-1.3%) | 0.01 → 0.02 |
| macOS 15 arm64 | AVIF 96 px | 116.31 → 120.55 (+3.6%) | 114.11 → 119.30 (+4.5%) | 125.31 → 132.15 (+5.5%) | 12.09 → 6.83 |
| macOS 15 arm64 | AVIF 128 px | 132.27 → 123.11 (-6.9%) | 124.84 → 120.78 (-3.3%) | 136.20 → 123.23 (-9.5%) | 18.95 → 18.36 |
| macOS 15 arm64 | AVIF 256 px | 129.80 → 119.57 (-7.9%) | 117.09 → 118.78 (+1.4%) | 125.43 → 129.14 (+3.0%) | 7.22 → 8.36 |
| macOS 15 arm64 | AVIF 512 px | 121.31 → 124.32 (+2.5%) | 120.32 → 118.87 (-1.2%) | 130.54 → 134.85 (+3.3%) | 9.71 → 13.51 |
| macOS 15 arm64 | AVIF 1024 px | 119.13 → 126.01 (+5.8%) | 128.02 → 121.05 (-5.4%) | 135.37 → 128.01 (-5.4%) | 10.43 → 5.32 |
| macOS 15 arm64 | JPEG XL 96 px | 28.31 → 30.34 (+7.2%) | 0.0977 → 0.0591 (-39.467%) | 0.25 → 0.24 (-3.3%) | 0.01 → 0.03 |
| macOS 15 arm64 | JPEG XL 128 px | 31.22 → 28.14 (-9.8%) | 0.0600 → 0.0646 (+7.677%) | 0.18 → 0.14 (-22.3%) | 0.03 → 0.03 |
| macOS 15 arm64 | JPEG XL 256 px | 27.95 → 28.68 (+2.6%) | 0.0602 → 0.0412 (-31.546%) | 0.21 → 0.17 (-17.6%) | 0.03 → 0.00 |
| macOS 15 arm64 | JPEG XL 512 px | 30.62 → 29.81 (-2.7%) | 0.11 → 0.11 (+0.2%) | 0.21 → 0.31 (+44.0%) | 0.06 → 0.06 |
| macOS 15 arm64 | JPEG XL 1024 px | 36.11 → 34.78 (-3.7%) | 0.45 → 0.49 (+9.5%) | 0.68 → 0.60 (-11.0%) | 0.13 → 0.14 |
| macOS 26 arm64 | PNG 96 px | 34.69 → 29.65 (-14.5%) | 0.34 → 0.27 (-20.2%) | 0.64 → 0.52 (-18.4%) | 0.10 → 0.03 |
| macOS 26 arm64 | PNG 128 px | 31.46 → 37.28 (+18.5%) | 0.41 → 0.30 (-26.8%) | 0.58 → 0.54 (-5.9%) | 0.23 → 0.04 |
| macOS 26 arm64 | PNG 256 px | 32.84 → 36.94 (+12.5%) | 0.26 → 0.30 (+15.3%) | 0.71 → 0.92 (+29.2%) | 0.03 → 0.01 |
| macOS 26 arm64 | PNG 512 px | 37.35 → 37.25 (-0.3%) | 0.34 → 0.42 (+23.0%) | 0.53 → 0.63 (+18.5%) | 0.03 → 0.08 |
| macOS 26 arm64 | PNG 1024 px | 39.46 → 37.95 (-3.8%) | 0.52 → 0.48 (-9.3%) | 1.02 → 0.96 (-5.6%) | 0.09 → 0.02 |
| macOS 26 arm64 | HEIC 96 px | 63.93 → 61.05 (-4.5%) | 0.0177 → 0.0151 (-14.739%) | 0.1473 → 0.0837 (-43.203%) | 0.00 → 0.00 |
| macOS 26 arm64 | HEIC 128 px | 65.39 → 62.15 (-4.9%) | 0.0156 → 0.0171 (+9.665%) | 0.0756 → 0.0774 (+2.441%) | 0.00 → 0.00 |
| macOS 26 arm64 | HEIC 256 px | 68.21 → 74.50 (+9.2%) | 0.0204 → 0.0185 (-9.289%) | 0.0952 → 0.0712 (-25.224%) | 0.00 → 0.00 |
| macOS 26 arm64 | HEIC 512 px | 58.40 → 59.77 (+2.3%) | 0.0339 → 0.0320 (-5.385%) | 0.23 → 0.22 (-6.1%) | 0.01 → 0.01 |
| macOS 26 arm64 | HEIC 1024 px | 75.32 → 71.95 (-4.5%) | 0.12 → 0.12 (-0.5%) | 0.24 → 0.22 (-5.2%) | 0.05 → 0.03 |
| macOS 26 arm64 | AVIF 96 px | 98.56 → 95.23 (-3.4%) | 95.66 → 94.19 (-1.5%) | 112.27 → 100.27 (-10.7%) | 2.94 → 3.06 |
| macOS 26 arm64 | AVIF 128 px | 93.36 → 96.47 (+3.3%) | 101.28 → 94.49 (-6.7%) | 111.18 → 103.04 (-7.3%) | 10.71 → 2.70 |
| macOS 26 arm64 | AVIF 256 px | 100.77 → 96.84 (-3.9%) | 98.26 → 95.97 (-2.3%) | 112.56 → 106.44 (-5.4%) | 6.45 → 7.13 |
| macOS 26 arm64 | AVIF 512 px | 100.47 → 105.60 (+5.1%) | 102.69 → 102.80 (+0.1%) | 120.14 → 115.26 (-4.1%) | 4.73 → 9.58 |
| macOS 26 arm64 | AVIF 1024 px | 106.40 → 105.60 (-0.7%) | 107.66 → 106.38 (-1.2%) | 116.95 → 113.72 (-2.8%) | 8.71 → 10.97 |
| macOS 26 arm64 | JPEG XL 96 px | 20.51 → 18.01 (-12.2%) | 0.0662 → 0.0558 (-15.738%) | 0.18 → 0.16 (-10.2%) | 0.04 → 0.04 |
| macOS 26 arm64 | JPEG XL 128 px | 21.03 → 19.85 (-5.6%) | 0.0572 → 0.0356 (-37.878%) | 0.15 → 0.11 (-27.3%) | 0.03 → 0.00 |
| macOS 26 arm64 | JPEG XL 256 px | 21.94 → 20.51 (-6.5%) | 0.0570 → 0.0393 (-30.993%) | 0.19 → 0.13 (-30.2%) | 0.03 → 0.00 |
| macOS 26 arm64 | JPEG XL 512 px | 20.53 → 18.48 (-10.0%) | 0.0914 → 0.0782 (-14.490%) | 0.22 → 0.19 (-14.1%) | 0.07 → 0.05 |
| macOS 26 arm64 | JPEG XL 1024 px | 27.28 → 25.37 (-7.0%) | 0.15 → 0.17 (+7.3%) | 0.51 → 0.47 (-8.2%) | 0.03 → 0.08 |

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. Throughput is in GPix/s. Both versions report the recorded rate directly in this unit. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 49.96 → 50.55 (+1.2%) | 53.85 → 50.89 (-5.5%) | 0.12 → 0.10 | 0.240201 → 0.237412 (-1.2%) |
| JPEG 24 MP progressive | 193.87 → 195.17 (+0.7%) | 202.61 → 198.40 (-2.1%) | 0.38 → 1.22 | 0.123794 → 0.122975 (-0.7%) |
| JPEG 48 MP baseline | 115.58 → 115.45 (-0.1%) | 121.85 → 127.97 (+5.0%) | 0.25 → 0.07 | 0.415283 → 0.415761 (+0.1%) |
| PNG 4 MP RGB | 10.93 → 10.92 (-0.1%) | 11.02 → 10.97 (-0.5%) | 0.06 → 0.03 | 0.366137 → 0.366314 (+0.0%) |
| PNG 12 MP RGBA | 58.99 → 57.96 (-1.8%) | 60.04 → 58.27 (-2.9%) | 0.23 → 0.05 | 0.203414 → 0.207036 (+1.8%) |
| WebP 4 MP lossless | 4.98 → 3.42 (-31.4%) | 5.06 → 3.52 (-30.6%) | 0.04 → 0.01 | 0.803355 → 1.170260 (+45.7%) |
| WebP 12 MP lossy | 112.48 → 112.06 (-0.4%) | 115.30 → 114.72 (-0.5%) | 1.01 → 0.02 | 0.106693 → 0.107090 (+0.4%) |
| HEIC 12 MP 8-bit | 99.01 → 89.46 (-9.6%) | 99.62 → 93.31 (-6.3%) | 9.51 → 0.49 | 0.122333 → 0.134142 (+9.7%) |
| HEIC 48 MP 10-bit | 427.00 → 386.31 (-9.5%) | 430.01 → 390.89 (-9.1%) | 38.37 → 1.32 | 0.113327 → 0.124252 (+9.6%) |
| AVIF 4 MP 8-bit | 166.31 → 170.83 (+2.7%) | 173.35 → 171.90 (-0.8%) | 1.66 → 0.49 | 0.024054 → 0.023416 (-2.7%) |
| AVIF 12 MP 10-bit | 330.53 → 352.39 (+6.6%) | 377.32 → 360.30 (-4.5%) | 2.41 → 1.34 | 0.036307 → 0.034054 (-6.2%) |
| JPEG XL 12 MP lossy | 27.97 → 28.36 (+1.4%) | 28.16 → 30.99 (+10.0%) | 0.13 → 0.10 | 0.429005 → 0.423062 (-1.4%) |
| JPEG XL 24 MP lossless | 67.75 → 68.87 (+1.6%) | 76.90 → 74.15 (-3.6%) | 1.07 → 2.09 | 0.354307 → 0.348811 (-1.6%) |
| BMP 12 MP | 7.84 → 7.85 (+0.1%) | 7.99 → 7.90 (-1.0%) | 0.00 → 0.02 | 1.530222 → 1.528944 (-0.1%) |
| BMP 48 MP | 30.39 → 30.37 (-0.0%) | 31.65 → 31.96 (+1.0%) | 0.14 → 0.16 | 1.579592 → 1.580294 (+0.0%) |
| JPEG 256 px | 17.13 → 17.11 (-0.1%) | 17.30 → 17.39 (+0.5%) | 0.09 → 0.01 | 0.002869 → 0.002872 (+0.1%) |
| PNG 256 px | 46.45 → 46.41 (-0.1%) | 46.57 → 46.47 (-0.2%) | 0.05 → 0.10 | 0.001058 → 0.001059 (+0.1%) |
| WebP 256 px | 116.60 → 116.75 (+0.1%) | 126.81 → 117.23 (-7.6%) | 0.68 → 0.28 | 0.000422 → 0.000421 (-0.1%) |
| HEIC 256 px | 94.37 → 94.49 (+0.1%) | 103.35 → 95.56 (-7.5%) | 0.36 → 0.70 | 0.000521 → 0.000520 (-0.1%) |
| AVIF 256 px | 167.36 → 172.49 (+3.1%) | 172.76 → 179.45 (+3.9%) | 0.31 → 0.91 | 0.000392 → 0.000380 (-3.0%) |
| JPEG XL 256 px | 32.30 → 32.33 (+0.1%) | 32.76 → 34.99 (+6.8%) | 0.14 → 0.03 | 0.001522 → 0.001520 (-0.1%) |
| GIF 256 px | 1.62 → 1.57 (-3.1%) | 1.64 → 1.64 (-0.5%) | 0.00 → 0.05 | 0.030316 → 0.031303 (+3.3%) |
| Animated WebP 256 px | 9.58 → 7.41 (-22.7%) | 9.60 → 7.49 (-22.0%) | 0.01 → 0.02 | 0.003848 → 0.004976 (+29.3%) |
| APNG 256 px | 7.69 → 7.67 (-0.3%) | 7.74 → 7.77 (+0.3%) | 0.01 → 0.01 | 0.004795 → 0.004809 (+0.3%) |
| BMP 256 px | 7.76 → 7.81 (+0.5%) | 7.85 → 7.86 (+0.1%) | 0.07 → 0.02 | 0.006332 → 0.006297 (-0.6%) |
| GIF 800 x 600 | 3.46 → 2.78 (-19.5%) | 3.67 → 2.85 (-22.2%) | 0.02 → 0.02 | 1.666830 → 2.070358 (+24.2%) |
| Animated WebP 1080p | 26.04 → 12.77 (-51.0%) | 27.88 → 13.30 (-52.3%) | 0.05 → 0.04 | 0.955640 → 1.949143 (+104.0%) |
| APNG 1080p | 32.35 → 31.98 (-1.1%) | 32.91 → 33.24 (+1.0%) | 0.13 → 0.04 | 0.769224 → 0.778138 (+1.2%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 52.95 → 52.89 (-0.1%) | 53.37 → 53.08 (-0.5%) | 0.21 → 0.11 | 0.226645 → 0.226877 (+0.1%) |
| JPEG 24 MP progressive | 137.83 → 137.44 (-0.3%) | 139.99 → 137.92 (-1.5%) | 0.48 → 0.20 | 0.174136 → 0.174619 (+0.3%) |
| JPEG 48 MP baseline | 70.58 → 71.10 (+0.7%) | 71.50 → 71.90 (+0.6%) | 0.06 → 0.19 | 0.680048 → 0.675152 (-0.7%) |
| PNG 4 MP RGB | 8.28 → 8.00 (-3.4%) | 8.79 → 8.49 (-3.4%) | 0.16 → 0.06 | 0.483439 → 0.500185 (+3.5%) |
| PNG 12 MP RGBA | 48.41 → 47.66 (-1.6%) | 49.35 → 47.90 (-2.9%) | 0.86 → 0.04 | 0.247946 → 0.251773 (+1.5%) |
| WebP 4 MP lossless | 2.19 → 1.74 (-20.6%) | 2.23 → 1.97 (-11.6%) | 0.03 → 0.01 | 1.830013 → 2.304707 (+25.9%) |
| WebP 12 MP lossy | 74.88 → 74.57 (-0.4%) | 75.33 → 76.92 (+2.1%) | 0.14 → 0.16 | 0.160259 → 0.160921 (+0.4%) |
| HEIC 12 MP 8-bit | 76.74 → 75.74 (-1.3%) | 77.58 → 76.86 (-0.9%) | 0.34 → 0.43 | 0.156377 → 0.158440 (+1.3%) |
| HEIC 48 MP 10-bit | 313.81 → 313.39 (-0.1%) | 315.12 → 314.31 (-0.3%) | 0.65 → 2.06 | 0.152957 → 0.153171 (+0.1%) |
| AVIF 4 MP 8-bit | 128.10 → 131.56 (+2.7%) | 128.46 → 131.89 (+2.7%) | 0.14 → 0.33 | 0.031225 → 0.030404 (-2.6%) |
| AVIF 12 MP 10-bit | 255.63 → 258.60 (+1.2%) | 257.27 → 260.02 (+1.1%) | 1.41 → 0.80 | 0.046943 → 0.046405 (-1.1%) |
| JPEG XL 12 MP lossy | 18.08 → 18.24 (+0.8%) | 18.66 → 18.60 (-0.3%) | 0.02 → 0.08 | 0.663602 → 0.658038 (-0.8%) |
| JPEG XL 24 MP lossless | 27.64 → 27.74 (+0.4%) | 28.32 → 27.91 (-1.5%) | 0.24 → 0.57 | 0.868401 → 0.865401 (-0.3%) |
| BMP 12 MP | 4.76 → 4.79 (+0.6%) | 4.91 → 5.36 (+9.1%) | 0.11 → 0.01 | 2.522691 → 2.506666 (-0.6%) |
| BMP 48 MP | 19.73 → 19.71 (-0.1%) | 20.59 → 20.42 (-0.8%) | 0.02 → 0.10 | 2.432451 → 2.435699 (+0.1%) |
| JPEG 256 px | 16.39 → 16.53 (+0.9%) | 16.80 → 16.64 (-1.0%) | 0.07 → 0.05 | 0.002999 → 0.002973 (-0.9%) |
| PNG 256 px | 46.53 → 46.71 (+0.4%) | 46.97 → 47.12 (+0.3%) | 0.07 → 0.27 | 0.001056 → 0.001052 (-0.4%) |
| WebP 256 px | 78.44 → 78.13 (-0.4%) | 80.07 → 80.77 (+0.9%) | 0.19 → 0.02 | 0.000627 → 0.000629 (+0.4%) |
| HEIC 256 px | 85.29 → 83.50 (-2.1%) | 86.96 → 83.98 (-3.4%) | 0.50 → 0.12 | 0.000576 → 0.000589 (+2.1%) |
| AVIF 256 px | 134.43 → 137.01 (+1.9%) | 134.58 → 137.47 (+2.1%) | 1.01 → 0.53 | 0.000488 → 0.000478 (-1.9%) |
| JPEG XL 256 px | 20.53 → 20.67 (+0.7%) | 21.00 → 21.36 (+1.7%) | 0.12 → 0.25 | 0.002394 → 0.002378 (-0.7%) |
| GIF 256 px | 0.85 → 0.99 (+16.4%) | 0.93 → 1.04 (+10.9%) | 0.18 → 0.05 | 0.060786 → 0.049994 (-17.8%) |
| Animated WebP 256 px | 6.02 → 5.04 (-16.2%) | 6.35 → 5.46 (-14.0%) | 0.09 → 0.30 | 0.006128 → 0.007333 (+19.7%) |
| APNG 256 px | 6.14 → 6.13 (-0.0%) | 6.44 → 6.37 (-1.1%) | 0.01 → 0.01 | 0.006009 → 0.006009 (+0.0%) |
| BMP 256 px | 5.54 → 5.68 (+2.4%) | 5.78 → 5.89 (+2.0%) | 0.12 → 0.06 | 0.008872 → 0.008660 (-2.4%) |
| GIF 800 x 600 | 1.53 → 1.57 (+2.8%) | 1.72 → 1.66 (-3.7%) | 0.02 → 0.02 | 3.765874 → 3.663234 (-2.7%) |
| Animated WebP 1080p | 9.89 → 5.45 (-44.9%) | 10.11 → 5.69 (-43.7%) | 0.03 → 0.02 | 2.515573 → 4.568825 (+81.6%) |
| APNG 1080p | 21.20 → 28.95 (+36.6%) | 21.59 → 29.17 (+35.1%) | 0.01 → 0.02 | 1.173933 → 0.859583 (-26.8%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 43.06 → 44.42 (+3.2%) | 55.00 → 52.94 (-3.7%) | 4.34 → 5.20 | 0.281629 → 0.274115 (-2.7%) |
| JPEG 24 MP progressive | 146.92 → 136.50 (-7.1%) | 155.22 → 151.26 (-2.6%) | 12.68 → 16.47 | 0.164552 → 0.178301 (+8.4%) |
| JPEG 48 MP baseline | 80.30 → 68.00 (-15.3%) | 99.10 → 84.82 (-14.4%) | 12.78 → 7.92 | 0.611974 → 0.714957 (+16.8%) |
| PNG 4 MP RGB | 6.01 → 5.16 (-14.1%) | 6.69 → 5.60 (-16.2%) | 0.47 → 0.86 | 0.669998 → 0.798165 (+19.1%) |
| PNG 12 MP RGBA | 36.51 → 32.90 (-9.9%) | 52.96 → 34.49 (-34.9%) | 4.14 → 2.91 | 0.332467 → 0.367646 (+10.6%) |
| WebP 4 MP lossless | 2.43 → 1.70 (-30.2%) | 2.90 → 1.80 (-38.0%) | 0.22 → 0.23 | 1.657770 → 2.401383 (+44.9%) |
| WebP 12 MP lossy | 84.81 → 79.90 (-5.8%) | 92.45 → 97.20 (+5.1%) | 4.13 → 4.74 | 0.141807 → 0.150734 (+6.3%) |
| HEIC 12 MP 8-bit | 76.63 → 71.87 (-6.2%) | 95.39 → 80.11 (-16.0%) | 4.74 → 2.60 | 0.157201 → 0.167181 (+6.3%) |
| HEIC 48 MP 10-bit | 342.65 → 298.07 (-13.0%) | 365.05 → 330.34 (-9.5%) | 36.91 → 9.78 | 0.141705 → 0.161211 (+13.8%) |
| AVIF 4 MP 8-bit | 121.75 → 109.92 (-9.7%) | 135.18 → 135.81 (+0.5%) | 18.48 → 8.34 | 0.033525 → 0.036599 (+9.2%) |
| AVIF 12 MP 10-bit | 238.51 → 189.04 (-20.7%) | 257.64 → 207.65 (-19.4%) | 36.23 → 8.33 | 0.051511 → 0.063608 (+23.5%) |
| JPEG XL 12 MP lossy | 22.55 → 18.28 (-18.9%) | 24.72 → 21.40 (-13.4%) | 3.67 → 1.98 | 0.546531 → 0.663603 (+21.4%) |
| JPEG XL 24 MP lossless | 30.81 → 24.76 (-19.6%) | 33.94 → 27.29 (-19.6%) | 4.07 → 0.56 | 0.792602 → 0.969711 (+22.3%) |
| BMP 12 MP | 6.77 → 5.57 (-17.8%) | 8.07 → 6.60 (-18.2%) | 0.70 → 0.37 | 1.792378 → 2.164548 (+20.8%) |
| BMP 48 MP | 30.75 → 22.74 (-26.1%) | 56.84 → 27.95 (-50.8%) | 2.19 → 0.32 | 1.569675 → 2.111390 (+34.5%) |
| JPEG 256 px | 18.50 → 18.19 (-1.7%) | 20.36 → 19.14 (-6.0%) | 1.07 → 1.43 | 0.002665 → 0.002718 (+2.0%) |
| PNG 256 px | 32.67 → 29.77 (-8.9%) | 36.28 → 31.27 (-13.8%) | 2.00 → 0.18 | 0.001510 → 0.001651 (+9.3%) |
| WebP 256 px | 91.68 → 83.35 (-9.1%) | 99.96 → 88.72 (-11.2%) | 10.28 → 2.31 | 0.000543 → 0.000590 (+8.8%) |
| HEIC 256 px | 94.31 → 77.72 (-17.6%) | 103.30 → 83.26 (-19.4%) | 19.40 → 3.87 | 0.000541 → 0.000634 (+17.2%) |
| AVIF 256 px | 128.94 → 112.72 (-12.6%) | 146.07 → 123.02 (-15.8%) | 17.25 → 18.27 | 0.000517 → 0.000595 (+15.2%) |
| JPEG XL 256 px | 26.14 → 23.40 (-10.5%) | 29.43 → 27.11 (-7.9%) | 3.19 → 3.44 | 0.001907 → 0.002147 (+12.6%) |
| GIF 256 px | 1.19 → 0.97 (-18.7%) | 1.62 → 1.26 (-21.8%) | 0.24 → 0.28 | 0.042811 → 0.055071 (+28.6%) |
| Animated WebP 256 px | 5.42 → 3.56 (-34.3%) | 6.14 → 4.51 (-26.6%) | 0.25 → 0.58 | 0.006822 → 0.010706 (+56.9%) |
| APNG 256 px | 6.16 → 5.74 (-6.8%) | 7.20 → 6.19 (-14.0%) | 0.51 → 0.75 | 0.006027 → 0.006532 (+8.4%) |
| BMP 256 px | 4.06 → 3.91 (-3.8%) | 4.50 → 4.55 (+1.0%) | 0.68 → 0.35 | 0.012520 → 0.012664 (+1.1%) |
| GIF 800 x 600 | 2.21 → 1.81 (-18.1%) | 2.49 → 2.56 (+2.6%) | 0.27 → 0.19 | 2.642256 → 3.212108 (+21.6%) |
| Animated WebP 1080p | 15.76 → 10.19 (-35.4%) | 19.00 → 12.82 (-32.5%) | 3.70 → 2.03 | 1.650861 → 2.536408 (+53.6%) |
| APNG 1080p | 26.48 → 21.80 (-17.7%) | 29.07 → 25.41 (-12.6%) | 4.10 → 2.97 | 0.960432 → 1.160207 (+20.8%) |

### macOS 26 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 37.34 → 40.16 (+7.5%) | 44.16 → 47.15 (+6.8%) | 3.16 → 8.92 | 0.323755 → 0.311285 (-3.9%) |
| JPEG 24 MP progressive | 117.00 → 128.51 (+9.8%) | 136.62 → 148.33 (+8.6%) | 5.98 → 15.18 | 0.205676 → 0.189122 (-8.0%) |
| JPEG 48 MP baseline | 58.86 → 53.61 (-8.9%) | 64.76 → 63.58 (-1.8%) | 8.45 → 4.66 | 0.830261 → 0.902106 (+8.7%) |
| PNG 4 MP RGB | 4.38 → 3.80 (-13.3%) | 4.60 → 4.04 (-12.3%) | 0.78 → 0.04 | 0.943866 → 1.054148 (+11.7%) |
| PNG 12 MP RGBA | 30.72 → 33.51 (+9.1%) | 43.57 → 38.16 (-12.4%) | 1.40 → 4.61 | 0.391530 → 0.364294 (-7.0%) |
| WebP 4 MP lossless | 1.55 → 0.85 (-45.4%) | 2.44 → 1.10 (-55.0%) | 0.12 → 0.15 | 2.593095 → 4.883900 (+88.3%) |
| WebP 12 MP lossy | 75.58 → 71.23 (-5.8%) | 84.98 → 80.71 (-5.0%) | 5.04 → 3.22 | 0.159492 → 0.168798 (+5.8%) |
| HEIC 12 MP 8-bit | 62.04 → 54.12 (-12.8%) | 68.54 → 70.53 (+2.9%) | 5.97 → 0.15 | 0.195205 → 0.221716 (+13.6%) |
| HEIC 48 MP 10-bit | 268.52 → 242.95 (-9.5%) | 303.69 → 302.94 (-0.2%) | 16.95 → 27.81 | 0.179500 → 0.199891 (+11.4%) |
| AVIF 4 MP 8-bit | 117.53 → 107.88 (-8.2%) | 138.08 → 117.85 (-14.6%) | 20.87 → 8.96 | 0.035117 → 0.037341 (+6.3%) |
| AVIF 12 MP 10-bit | 188.95 → 214.76 (+13.7%) | 217.88 → 234.11 (+7.4%) | 7.12 → 43.41 | 0.063599 → 0.057948 (-8.9%) |
| JPEG XL 12 MP lossy | 14.48 → 16.28 (+12.4%) | 17.19 → 19.76 (+14.9%) | 0.83 → 3.03 | 0.831214 → 0.759266 (-8.7%) |
| JPEG XL 24 MP lossless | 17.73 → 21.39 (+20.7%) | 21.53 → 24.45 (+13.5%) | 1.21 → 4.01 | 1.360164 → 1.159325 (-14.8%) |
| BMP 12 MP | 3.73 → 3.57 (-4.4%) | 4.66 → 4.24 (-8.9%) | 0.75 → 0.64 | 3.351587 → 3.469416 (+3.5%) |
| BMP 48 MP | 11.97 → 14.86 (+24.2%) | 13.05 → 16.89 (+29.3%) | 0.77 → 2.32 | 4.029064 → 3.299557 (-18.1%) |
| JPEG 256 px | 18.31 → 18.70 (+2.1%) | 18.99 → 22.21 (+17.0%) | 1.30 → 1.55 | 0.002699 → 0.002647 (-1.9%) |
| PNG 256 px | 32.05 → 33.10 (+3.3%) | 38.12 → 38.81 (+1.8%) | 3.40 → 2.15 | 0.001551 → 0.001491 (-3.9%) |
| WebP 256 px | 77.02 → 71.42 (-7.3%) | 82.45 → 86.98 (+5.5%) | 9.14 → 4.34 | 0.000647 → 0.000691 (+6.7%) |
| HEIC 256 px | 56.20 → 61.34 (+9.1%) | 70.69 → 90.16 (+27.5%) | 4.18 → 11.84 | 0.000879 → 0.000828 (-5.9%) |
| AVIF 256 px | 106.33 → 116.72 (+9.8%) | 117.55 → 132.38 (+12.6%) | 12.28 → 16.29 | 0.000624 → 0.000572 (-8.3%) |
| JPEG XL 256 px | 18.26 → 19.86 (+8.8%) | 27.19 → 28.31 (+4.1%) | 2.24 → 3.85 | 0.002730 → 0.002569 (-5.9%) |
| GIF 256 px | 0.56 → 0.80 (+41.8%) | 0.75 → 0.96 (+28.7%) | 0.19 → 0.22 | 0.095714 → 0.066532 (-30.5%) |
| Animated WebP 256 px | 2.94 → 1.93 (-34.3%) | 3.11 → 2.18 (-29.9%) | 0.09 → 0.38 | 0.012543 → 0.019772 (+57.6%) |
| APNG 256 px | 3.97 → 5.09 (+28.1%) | 4.41 → 6.22 (+41.1%) | 0.35 → 1.14 | 0.009356 → 0.007647 (-18.3%) |
| BMP 256 px | 3.44 → 4.06 (+18.2%) | 3.99 → 5.20 (+30.5%) | 0.69 → 0.63 | 0.014837 → 0.012373 (-16.6%) |
| GIF 800 x 600 | 1.41 → 1.51 (+6.9%) | 1.73 → 2.05 (+18.5%) | 0.08 → 0.09 | 4.085031 → 3.823644 (-6.4%) |
| Animated WebP 1080p | 10.84 → 6.69 (-38.3%) | 15.16 → 7.39 (-51.3%) | 0.96 → 1.17 | 2.315153 → 3.822898 (+65.1%) |
| APNG 1080p | 18.71 → 19.59 (+4.7%) | 21.61 → 22.97 (+6.3%) | 2.54 → 4.01 | 1.354647 → 1.316969 (-2.8%) |

## Navigation in large folders

The [folder test](../tools/stage53_folder.cpp) populates a separate temporary folder for each run with 10,000 supported file names in eight formats, 1,000 unsupported files and 100 directories named like images. The files are empty. The test measures the native selectors without file decoding. It checks both neighbours, wraparound in both directions and list updates after insertion and rename. Windows may reuse its directory index while the change watch remains valid. The Mac reader scans the folder and keeps the two nearest entries.

The [job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52280959831) runs the two versions twice each in balanced order. In milliseconds, the first column is the mean first lookup, followed by the median and nearest-rank p95 of the 80 following lookups per version. The last column averages the first lookup after each change. Neither selector changed in this release. The two x64 first lookups were 31 and 61 ms in the earlier build and 5 and 388 ms in the new one. The Windows ARM64 results also include a 241 ms outlier in the previous version. These first lookups are too variable to establish a change in performance.

| Host | First | Following | Following p95 | After change |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 48.1415 → 24.1165 | 0.0010 → 0.0009 | 0.0015 → 0.0012 | 5.3160 → 5.3261 |
| Windows ARM64 | 4.7872 → 4.7676 | 0.0010 → 0.0009 | 0.0012 → 0.0012 | 3.9322 → 4.0483 |
| macOS 15 arm64 | 19.5905 → 24.0387 | 20.4849 → 18.6037 | 32.2801 → 27.2107 | 21.6745 → 23.2017 |
| macOS 26 arm64 | 17.4793 → 17.7622 | 15.6585 → 15.7794 | 21.1557 → 18.1374 | 18.2830 → 16.5565 |

## Large raster and animation checks

The [large raster test](../tests/large_raster_tests.cpp) streams generated 24-bit BMP input. The table shows a single 256 px thumbnail request per size and version in ms. Maximum read size did not increase and stayed at or below 510,000 bytes. The same suite verifies full-size crops, an overview and viewport access. These single timings indicate scale and can vary substantially.

| Host | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 51.57 → 52.60 | 65.77 → 66.01 | 101.03 → 101.49 | 201.88 → 202.50 |
| Windows ARM64 | 54.40 → 54.81 | 61.42 → 61.56 | 90.95 → 91.54 | 181.69 → 183.41 |
| macOS 15 arm64 | 43.99 → 33.55 | 51.64 → 42.40 | 92.31 → 83.70 | 161.62 → 147.43 |
| macOS 26 arm64 | 40.15 → 35.04 | 43.70 → 40.93 | 95.36 → 94.69 | 157.72 → 156.71 |

The [frame test](../tests/stage28_render.cpp) times in-memory rendering. Each value in ms is the average of the two per-run medians. Pixel fingerprints matched in every rendering, focus and colour probe. This measures rendering cost separately from playback pacing.

| Host | GIF | APNG | WebP | SVG motion | Lottie motion |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.267 → 0.268 | 0.129 → 0.129 | 0.320 → 0.321 | 0.931 → 0.872 | 0.273 → 0.278 |
| Windows ARM64 | 0.282 → 0.286 | 0.116 → 0.118 | 0.405 → 0.415 | 0.686 → 0.686 | 0.046 → 0.045 |
| macOS 15 arm64 | 0.346 → 0.322 | 0.121 → 0.121 | 0.447 → 0.388 | 0.589 → 0.502 | 0.098 → 0.063 |
| macOS 26 arm64 | 0.345 → 0.832 | 0.153 → 0.143 | 0.358 → 0.417 | 0.818 → 0.736 | 0.175 → 0.090 |

In the [Apple surface test](../tests/stage34_apple.cpp), the animation player advances through 12 GIF frames. The test retains the first 12 surfaces across 16 further loops, releases the player and verifies all retained pixels. Values are the median of four per-run medians and of four per-run maxima, in ms per loop.

| Host | Median | Maximum |
| --- | ---: | ---: |
| macOS 15 arm64 | 0.006 → 0.006 | 6.110 → 3.047 |
| macOS 26 arm64 | 0.007 → 0.005 | 9.748 → 6.665 |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.4.9 → 1.5.0 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 62.10 → 76.54 | 62.14 → 62.36 | 64.80 → 64.81 |
| Windows ARM64 | 49.08 → 41.44 | 39.01 → 40.16 | 41.89 → 245.31 |
| macOS 15 arm64 | 535.28 → 258.68 | 174.22 → 146.19 | 229.86 → 159.18 |
| macOS 26 arm64 | 1024.12 → 389.46 | 660.97 → 601.57 | 816.84 → 745.08 |

The native 1.5.0 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.89 | 7.89 | 932.812 |
| Windows ARM64 | 9.38 | 9.42 | 9.42 | 486.733 |
| macOS 15 arm64 | 8.27 | 10.05 | 10.06 | 341.399 |
| macOS 26 arm64 | 6.30 | 6.30 | 6.30 | 351.297 |

## Binary sizes

KiB, 1.4.9 → 1.5.0. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism. The size comparison uses the 1.4.9 package from macOS 15 and the 1.5.0 package from macOS 15. Each startup comparison uses the same host and toolchain for both versions.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7330.5 → 6892.5 | 5205.5 → 4790.5 | 14014.5 → 13161.5 | 461.5 → 461.5 |
| Windows ARM64 | 6879.0 → 6581.5 | 4735.5 → 4460.5 | 13079.5 → 12507.0 | 461.0 → 461.0 |
| macOS 15 arm64 | 6245.7 → 5898.0 | 5594.7 → 5254.6 | 6158.3 → 5720.4 | — |

## The full cycle from 1.4.0 to 1.5.0

Each host ran both endpoints with its own toolchain. CPV-2 Standard Auto ran twice per build in A B B A order. Columns show means of the per-run sums of input medians (15 photos, ten thumbnails and three animations), mean process high-water mark, unpacked application executable and mean Overall score. Lower times and sizes are better. Compare the versions within each row. The 1.5.0 comparison reader had to load all 28 entries, reproduce all four scores from each report and reject the same report under CPV-3. This test excludes drive latency, startup and drawing.

| Host | Photo ms | Thumbnails ms | Animation ms | Peak MiB | Viewer KiB | Overall |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows AMD64 · AMD EPYC 9V74 80-Core Processor | 2,857.56 → 1,679.84 (-41.2%) | 789.37 → 507.15 (-35.8%) | 78.15 → 48.43 (-38.0%) | 584.11 → 538.36 (-7.8%) | 6,933.00 → 6,892.50 (-0.6%) | 19,609.02 → 27,386.05 (+39.7%) |
| Windows ARM64 · Cobalt 200 | 2,091.95 → 1,239.77 (-40.7%) | 612.94 → 400.64 (-34.6%) | 47.30 → 35.96 (-24.0%) | 594.42 → 546.82 (-8.0%) | 6,513.50 → 6,581.50 (+1.0%) | 26,120.84 → 38,522.11 (+47.5%) |
| macOS 15 arm64 · Apple M1 (Virtual) | 2,151.81 → 1,203.78 (-44.1%) | 563.93 → 371.50 (-34.1%) | 50.50 → 35.68 (-29.4%) | 1,114.88 → 807.79 (-27.5%) | 5,840.22 → 5,897.97 (+1.0%) | 26,421.62 → 39,533.71 (+49.6%) |
| macOS 26 arm64 · Apple M1 (Virtual) | 1,540.72 → 907.93 (-41.1%) | 433.02 → 282.97 (-34.7%) | 42.84 → 30.53 (-28.7%) | 1,097.41 → 908.03 (-17.3%) | 6,216.19 → 6,062.59 (-2.5%) | 35,354.88 → 55,488.18 (+56.9%) |

The [registry](../src/format_registry.hpp) has 248 extensions, up from 240 in 1.4.0. The inventory of top-level JSONL files under tests and docs plus tests/*.csv contains 18,677 distinct SHA-256 values with HTTP(S) URLs and 451 pairs of model or camera and capture mode with both fields populated, ignoring case and surrounding whitespace. This is a manifest inventory. It can include malformed and generated files, aliases and reference datasets. It cannot establish a real-world 99.99% success rate or certify all camera modes. The goals of 260 extensions, 1,000 camera/mode pairs and 100,000 distinct real files remain open.

The cycle goal for photo time was a 15–25% reduction. The sums of medians fell by 40.7–44.1% across these four hosts. Thumbnail times fell 34.1–35.8%, compared with a 20–35% target. The target of a 20–30% peak reduction was reached on macOS 15. The other hosts saved 7.8–17.3%. Windows viewer size relative to 1.4.0 changed by −0.6% on AMD64 and +1.0% on ARM64. Both are short of the cycle target of a 5–10% reduction. The binary table above compares the immediately preceding release.

## Qualification records

The [development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage55-1.5.0) carries the tests and provenance. The tested release sources are [7f98a7190d62](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/7f98a7190d62112668140dc1376f5ae63da7c9ba89cc1a903a6d3f6356756353). The 1.5.0 macOS installer comes from the minimum supported OS, macOS 15. Bundle contents matched the tested app and Quick Look extension. The macOS 15 job ended with a failed supplemental polling test after the installer checks. The replacement test observes all assignments and matched frame indices and CRCs on both macOS versions. The follow-up observer uses [9de3badfe819](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/9de3badfe819d0a207ba6de2bbbd7da5fde782b2fea54354e3826ee31d05dad3) with unchanged production code. Baselines are [7c9c1273128e](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/7c9c1273128ee97c30c2e22ec3053aa62a70c3283eebedc54befe19fde3bfe7f) (1.4.9) and [a5aa953d2602](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/a5aa953d2602a1987be738b35a257be794a1743dcd34f808465f0f60b220432c) (1.4.0). The [shipping tree](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.5.0) is a separate production export. It excludes the corpora, test tools and workflows.

[Windows and portable regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52299633929) · [Standalone Windows kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52299634045) · [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52299633873) · [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52299633980) · [AppKit presentation, public images and folders](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52304701930) · [Windows folder navigation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52299633893)

The first standalone macOS 26 file and folder jobs could not obtain a hosted runner. Both checks subsequently completed on macOS 15.8.3 and 26.7.3 in the [combined AppKit run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52304701930). Use [the presentation workflow](../history/workflows/stage55-presentation.yml) for the direct clock measurements. The archived mac15 and mac26 jobs reference the earlier polling probe at their pinned test revision.

### How to repeat the checks

1. In the development tree use the [build instructions](RELEASE_1.5.0_README.md#build-the-self-contained-source) with testing enabled. The exact toolchain, baseline commits, invocations and alternating orders are preserved in [the Stage 55 jobs](../history/workflows). Run the complete registered suite in a Release build with `ctest --test-dir build -C Release --output-on-failure --no-tests=error`. For single-configuration builds choose Release during configuration.
2. The registered [animation test](../tests/stage55_tests.cpp) checks exact row restoration, palette handling and playback against scalar decoding. For the external motion sets fetch each HTTPS item as bytes, check the declared length and SHA-256 and pipe the bytes separately to [stage48_playback](../tools/stage48_playback.cpp) and [stage42_replay](../tools/stage42_replay.cpp) with `--motion` on the latter. Compare frame count, plays, wrap, sizes and image hashes. Timing fields depend on the host. The test entry points link against the project codec and thumbnail libraries. The release does not download a test corpus.
3. For the Apple timing runs, use the unmodified application builds for package and performance checks first. The clock and paint tests then replace only the entry point in two disposable copies. Never ship the instrumented app. Verify installer payloads, architectures and versions and compare the production export against the tag.

Windows installers are unsigned. The macOS application and Quick Look extension are ad hoc signed. The installer is unsigned and has no Apple notarisation. System policy can restrict installation or extension activation. Hosted checks do not cover physical Snapdragon hardware, panel latency, cold boot, manual Explorer or Finder interaction or an in-place macOS upgrade. Finder routing for specialised formats depends on its content-type classification. Known codec and document limitations are listed in the [product overview](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1.5.0/README.md#supported-files) and [Stage 54 report](STAGE_54.md).

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.5.0) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52311452279)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.4.9 and skipped the update from 1.5.0.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.5.0-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.0/ClassicPhotoViewer-1.5.0-Windows-ARM64-source.zip) | 1808880 | `97616c141204ccc5006a6135f76dde9f79767ab244ac82b7dc68c358250b85a6` |
| [ClassicPhotoViewer-1.5.0-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.0/ClassicPhotoViewer-1.5.0-Windows-x64-AMD64-source.zip) | 1810491 | `0060c933462c4935f167e1b022f30baa85912935b1428dd803ef3152f7e9ba46` |
| [ClassicPhotoViewer-1.5.0-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.0/ClassicPhotoViewer-1.5.0-macOS-Apple-silicon-arm64-source.zip) | 1657632 | `b3b3e39acd1936fae777262539b3f4aa76661a04bb3542a581ae02170f77493a` |
| [ClassicPhotoViewer-1.5.0-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.0/ClassicPhotoViewer-1.5.0-macOS-Apple-silicon-arm64.pkg) | 5857704 | `18d231ac984ad4f0b8dc0cf652bf034453c5ede69706c6557a065091b6c820aa` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.0/ClassicPhotoViewerSetup-arm64.exe) | 12807168 | `413ee508657be93272a8fb44c27c50b62f0ff7d24e49319592c0be948c81f815` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.0/ClassicPhotoViewerSetup.exe) | 13477376 | `888c4b776fc913dc08e979dc3bafe92920a4ec8b3c059183f3ff01d34e73bd96` |
