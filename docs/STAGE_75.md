# Classic Photo Viewer UI 1.7.0 · Stage 75

[Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.7.0) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage75-1.7.0) · [Roadmap](ROADMAP_AFTER_1.6.0.md) · [Tested sources](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/ea40f36a857643dcb221abf3e0311601ef8286a9b497d467a829852940d1ba2c)

The 1.7.0 release focuses on GIF playback, memory traffic, processor dispatch and program size. The three native targets are Windows x64 (AMD64), Windows ARM64 and macOS on Apple silicon (arm64). CPV-2 remains the default benchmark and CPV-3 remains optional. The decoder, player and benchmark workloads use the project's own C++ code.

## GIF results in brief

Times below run from 1.6.9 to 1.7.0. Lower is better. The first column measures full cycles without a display on 24 original files. The queue test uses a 12-frame synthetic animation with four images in flight. The AppKit test records how late the viewer publishes the front image after its scheduled deadline.

| Host | 24 original GIFs, ms | Queue median, ms | Queue p95, ms | AppKit lateness p95, ms | Over 16.67 ms out of 96 |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 5.8050 → 5.4112 (-6.78%) | 2.2253 → 1.6429 (-26.17%) | 3.4121 → 5.2285 (+53.23%) | 1.1022 → 1.2059 (+9.41%) | 0 → 0 |
| macOS 26 | 7.8771 → 7.3724 (-6.41%) | 1.6779 → 0.9796 (-41.62%) | 2.5464 → 1.6233 (-36.25%) | 1.3432 → 0.9573 (-28.73%) | 0 → 0 |

Across the 24 public GIFs, the geometric mean of full-cycle times fell by 6.78% on macOS 15 and 6.41% on macOS 26. Individual files varied. The new player was faster on 19 of 24 files on macOS 15 and 13 of 24 on macOS 26. All 1,233 frames and the 24 thumbnails matched on both systems.

In the three-version queue test, median time fell by 26.17% and 41.62% respectively. On macOS 15 the queue p95 rose from 3.41 to 5.23 ms in this run, while a separate two-version run recorded a drop from 6.04 to 3.13 ms. AppKit publication p95 rose by 0.10 ms on macOS 15 and fell by 0.39 ms on macOS 26. Neither GIF test in AppKit recorded a transition more than 16.67 ms late. These results show faster typical playback preparation with some remaining variability.

The short synthetic GIF decode shows a smaller effect than preparing the display queue. Over 12 independently launched worker pairs the median changed by +1.54% on macOS 15 and −2.01% on macOS 26. In the six-order CPV-2 test the mean of the process medians for GIF changed by +2.55% on AMD64, +3.23% on Windows ARM64, +1.80% on macOS 15 and −11.53% on macOS 26. The two-run comparison below recorded a 21.33% drop in GIF throughput on macOS 15. The magnitude did not repeat across runs.

The first 32-pair macOS 15 thumbnail run showed an unusually large increase in the median for the synthetic GIF, from 0.0886 to 0.2105 ms. The 384-observation repeat gave 0.1043 to 0.1084 ms. The public files showed a 3.44% decrease in thumbnail time on the same OS version. The measurements do not establish a consistent thumbnail improvement for every input.

The two macOS versions ran on hosted virtual Apple silicon. These measurements do not cover physical scanout, battery use or all M-series processors. Different jobs ran on different hosts. Each before-and-after pair used the same host and the same inputs.

## Implementation

* Only the native GIF decoder can construct the move-only playback input. It passes along the facts it established for complete frames. A full-size opaque frame can bypass a second alpha scan. For twelve 800 × 600 BGRA frames that avoids reading 21.97 MiB of pixel data again. This is a reduction in memory traffic. Live frames retain their original resolution and lifetime.
* Rectangle and disposal checks stay in place. The canvas still handles transparent pixels, partial updates, background clearing and restore-to-previous. Caller-provided frames, recovered images and scalar checks retain the validation path.
* Each active decoder worker can reuse its own temporary index raster for successive expanded rectangles of at most 1,048,576 pixels. At most six workers share a batch. They release their buffers at the end of the batch. Indexed frames retain their own storage.
* The AMD64 opacity check uses SSE2 with a bounded scalar tail. ARM64 retains NEON. Build flags favour compact code for selected metadata and parser files. The Apple linker removes unreachable code from the viewer and Quick Look extension.
* The [native tests](../tests/stage75_tests.cpp) exercise alpha checks at alignment boundaries, worker storage, frame comparisons, timing metadata and truncated input. The same checks passed under AddressSanitizer and UndefinedBehaviorSanitizer on Linux x64.

## Changes since 1.6.0

Across the four hosts, changes in the six-run means ranged from +0.11% to +11.47% for photo throughput, +6.66% to +33.38% for thumbnails and -8.77% to +3.00% for animation. Peak memory changed by -0.36% to +0.54% and viewer size by -0.39% to +1.65%. Compared with 1.6.9, viewer size fell by 0.98% on AMD64, 0.73% on Windows ARM64, 3.55% on macOS 15 and 3.77% on macOS 26. Compared with 1.6.0, both Windows binaries still grew. The cycle did not reach all targets in the roadmap. The measurements include both increases and decreases.

The registry grew from 257 to 259 extensions during the cycle. AVCI and AVCS cover selected streams. Stage 75 adds no new file associations. The [inventory](stage75-inventory.json) counts distinct SHA-256 values with public source URLs in top-level test CSV and JSONL files and documentation JSONL files. That count grew from 21,586 to 21,599. Including sensor records from [Stage 59](stage59-cameras.csv) brings the totals to 22,346 and 22,359. There are 1,814 distinct camera and mode pairs after case and whitespace normalisation. These figures describe retained references. They do not count the in-memory benchmark corpus or imply a successful decode of every source in this release.

The roadmap goals of 265–275 verified extensions, 2,500 camera and mode pairs and 100,000 different real files remain open. The current sample cannot establish a 99.99% full-display rate. That claim would require a new independently checked blind set. JPEG AI, ECW, MrSID, SAI 1, Casio BAY, Phase One CAP, OBM, Pentax PTX, PXN and Rawzor RWZ still lack full native support. See [Stage 74](STAGE_74.md) for the distinction between format recognition and image decoding.

## [Full cycle on four systems](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603652)

The [test driver](../tools/stage75_cycle.py) rebuilds the three archived versions on each runner using one toolchain. It runs all six permutations of the three releases, with a separate process per invocation. Each version appears six times and twice in each position. The tables compare arithmetic means. The CPV-2 Standard scores measure throughput, where higher is better. Peak memory is the per-process high-water mark during this test. It includes benchmark generation. File sizes cover the viewer executable and the bundled thumbnail binary separately. They exclude the installer and debug symbols. Lower memory use and smaller files are better.

The [per-process data](stage75-cycle.csv) and [per-input medians and tails](stage75-cycle-cases.csv) cover every measured input. The subsequent two-version experiment uses different machines and a different order. Its percentages need not agree with these.

| Host | Metric | 1.6.0 | 1.6.9 | 1.7.0 | vs 1.6.0 | vs 1.6.9 |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | Photo | 19371.6 | 19417.3 | 19393.2 | +0.11% | -0.12% |
| Windows x64 (AMD64) | Thumbnail | 24961.5 | 32646.3 | 32427.7 | +29.91% | -0.67% |
| Windows x64 (AMD64) | Animation | 128498.1 | 130927.6 | 129987.0 | +1.16% | -0.72% |
| Windows x64 (AMD64) | Overall | 24006.9 | 24751.6 | 24692.6 | +2.86% | -0.24% |
| Windows x64 (AMD64) | Peak memory, MiB | 538.2 | 538.5 | 538.4 | +0.04% | -0.01% |
| Windows x64 (AMD64) | Viewer, MiB | 6.990 | 7.160 | 7.090 | +1.44% | -0.98% |
| Windows x64 (AMD64) | Thumbnail binary, MiB | 4.915 | 5.086 | 5.046 | +2.67% | -0.79% |
| Windows ARM64 | Photo | 27624.5 | 28151.4 | 28294.7 | +2.43% | +0.51% |
| Windows ARM64 | Thumbnail | 31980.2 | 38282.7 | 38422.0 | +20.14% | +0.36% |
| Windows ARM64 | Animation | 192838.3 | 200805.9 | 198622.4 | +3.00% | -1.09% |
| Windows ARM64 | Overall | 34042.9 | 35332.3 | 35449.7 | +4.13% | +0.33% |
| Windows ARM64 | Peak memory, MiB | 544.7 | 545.1 | 544.3 | -0.07% | -0.15% |
| Windows ARM64 | Viewer, MiB | 6.670 | 6.830 | 6.780 | +1.65% | -0.73% |
| Windows ARM64 | Thumbnail binary, MiB | 4.578 | 4.735 | 4.709 | +2.86% | -0.55% |
| macOS 15 arm64 | Photo | 29529.5 | 31210.9 | 32917.7 | +11.47% | +5.47% |
| macOS 15 arm64 | Thumbnail | 34416.1 | 45046.8 | 45903.0 | +33.38% | +1.90% |
| macOS 15 arm64 | Animation | 158683.0 | 142390.0 | 153425.0 | -3.31% | +7.75% |
| macOS 15 arm64 | Overall | 35469.2 | 37652.4 | 39654.5 | +11.80% | +5.32% |
| macOS 15 arm64 | Peak memory, MiB | 812.9 | 790.1 | 810.0 | -0.36% | +2.52% |
| macOS 15 arm64 | Viewer, MiB | 6.125 | 6.347 | 6.122 | -0.05% | -3.55% |
| macOS 15 arm64 | Thumbnail binary, MiB | 5.453 | 5.657 | 5.354 | -1.81% | -5.34% |
| macOS 26 arm64 | Photo | 41011.0 | 44386.0 | 42514.9 | +3.67% | -4.22% |
| macOS 26 arm64 | Thumbnail | 47688.0 | 52620.5 | 50862.0 | +6.66% | -3.34% |
| macOS 26 arm64 | Animation | 243385.8 | 207833.4 | 222032.2 | -8.77% | +6.83% |
| macOS 26 arm64 | Overall | 49688.9 | 52504.2 | 50996.3 | +2.63% | -2.87% |
| macOS 26 arm64 | Peak memory, MiB | 899.2 | 897.2 | 904.0 | +0.54% | +0.76% |
| macOS 26 arm64 | Viewer, MiB | 6.324 | 6.546 | 6.299 | -0.39% | -3.77% |
| macOS 26 arm64 | Thumbnail binary, MiB | 5.630 | 5.833 | 5.528 | -1.81% | -5.23% |

## Direct comparison with 1.6.9

Each release qualification job ran CPV-2 Standard four times in the order 1.6.9, 1.7.0, 1.7.0, 1.6.9. The table compares the means of two scores per build. Higher throughput is better. The [individual scores](stage75-scores.csv) include the selected instructions. The [28 inputs per host](stage75-performance.csv) give separate rates in GPix/s and timings in milliseconds.

| Host | Photos | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | +0.68% | -1.66% | +6.37% | +1.00% |
| Windows ARM64 | -1.99% | +2.21% | -0.76% | -1.45% |
| macOS 15 arm64 | -2.52% | +8.33% | -10.46% | -2.31% |
| macOS 26 arm64 | -3.61% | +5.64% | +3.71% | -2.01% |

| Host | Reported processor | Mean peak memory, MiB |
| --- | ---: | ---: |
| Windows x64 (AMD64) | Intel(R) Xeon(R) 6973P-C | 538.72 → 538.53 (-0.04%) |
| Windows ARM64 | Cobalt 200 | 545.27 → 545.30 (+0.01%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 737.17 → 818.29 (+11.00%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 900.77 → 903.90 (+0.35%) |

On macOS 15, the animation score changed by −10.46% in this job, +0.15% in the four-run repeat and +7.75% in the six-order study. On macOS 26 the corresponding changes were +3.71%, +4.52% and +6.83%. The two Windows results in the six-order study were −0.72% on AMD64 and −1.09% on ARM64. Short runs are sensitive to the host scheduler and warm-up. The tables below keep the two-version qualification, six-order study, alternating pairs and repeated launches separate. An improvement in the time to prepare a cycle does not guarantee a shorter delay on every frame.

## Regression and packaging

The [Windows and Linux jobs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603880), [macOS 15 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603623) and [macOS 26 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603688) ran every registered native test. The six JUnit reports contain 1,342 passes, zero failures, zero errors and zero skips.

| Target | Passed |
| --- | ---: |
| Windows x64 (AMD64) | 227 |
| Windows ARM64 | 227 |
| macOS 15 arm64 | 223 |
| Linux x64 | 221 |
| Linux ARM64 | 221 |
| macOS 26 arm64 | 223 |

Additional jobs checked HEIF and AV1 sequences, alpha, tile boundaries and thumbnails at 96, 128, 256, 512 and 1,024 pixels. The platform jobs also ran the benchmark with scalar dispatch. The source kits compiled outside the development tree on [both Windows targets](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603679) and both macOS versions.

* The [Linux replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603692) covered 1,864 distinct animations and 112,439 frames. The breakdown was 681 GIFs with 39,771 frames, 651 WebPs with 37,036 frames and 532 APNGs with 35,632 frames. A [second full replay on macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603862) exercised the Apple silicon viewer paths. All 1,864 verified files passed the same comparisons, including every frame and the retained thumbnail fingerprints.
* The [first vector run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603651) and [repeat run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964786601) both passed the same 1,443 vector and animation cases and 111 SVGA inputs. Repeats count once.
* The [compatibility run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603650) matched 2,410 of 2,736 reference records directly. A local replay with the same native sources and verified original bytes recovered 240 more. All 2,650 available results matched. They include documented previews, partial images and expected rejections. The [recheck list](stage75-public-rechecks.csv) covers all 326 initial exceptions. The same 86 RAW files as in 1.6.9 remained unavailable and are excluded from the pass count. They comprise 55 DNG, 15 CR3, four NEF, three ORF, three RW2, two ARW, two RAF, one CR2 and one PEF.
* The [installation tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52969703435) ran on clean hosted machines. The previous installers came from the public 1.6.9 release. Both versions were checked against their SHA-256 values. The [four lifecycle records](stage75-lifecycle.json) identify the exact binaries used.

Windows tests installed 1.6.9 with thumbnails, upgraded in place, checked the installed files and ran the standalone uninstaller. They then installed 1.7.0 with thumbnails disabled and removed it through Setup. The runs left default file associations alone. Both macOS hosts installed and upgraded using the same distribution package, checked the receipt, application, Quick Look versions and code signatures, then moved the test application out of Applications and removed its receipt.

The macOS 15 build supplies the release package for both macOS versions. Both package payloads were checked against their corresponding application builds. The Windows installers are unsigned. The macOS application and Quick Look extension have ad hoc signatures. No distribution identity or notarisation credentials were available. The package is not notarised.

## Public GIF timing sample

The [paired run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603771) used 24 distinct public animations selected at equal intervals from the 681 GIFs in the replay corpus. The [driver](../tools/stage74_gif.py) checks each original against its archived byte length and SHA-256. The [C++ worker](../tools/stage74_gif.cpp) reads and verifies every decoded frame and the native 256 px thumbnail. The timer excludes I/O and fingerprinting. Each build warms up once and then takes eight measurements in counterbalanced order. The table reports geometric means of file medians in milliseconds. Cycle time includes preparation and all advances, with no scheduled delays or display time. The [individual samples](stage75-original-timing.json) contain no images.

| Host | Workload | 1.6.9 ms | 1.7.0 ms | Time change | Files faster |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | Thumbnail | 0.2800 | 0.2704 | -3.44% | 15/24 |
| macOS 15 | Preparation | 2.4337 | 2.3984 | -1.45% | 13/24 |
| macOS 15 | Full cycle | 5.8050 | 5.4112 | -6.78% | 19/24 |
| macOS 26 | Thumbnail | 0.3026 | 0.2954 | -2.38% | 13/24 |
| macOS 26 | Preparation | 3.2190 | 3.1552 | -1.98% | 13/24 |
| macOS 26 | Full cycle | 7.8771 | 7.3724 | -6.41% | 13/24 |

## [Three-version GIF queue test](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964786788)

The [same presentation test](../tools/stage68_window.cpp) compiled against all three native macOS builds. It holds four frames, checks the outgoing frame before eviction, then verifies the last four after destroying the player. The 1.6.0 target predates the buffer recycler. The newer builds use it. Each version ran in twelve processes per host, alternating all six permutations twice. Each process warms up once and measures five complete 12-frame sequences. The median and nearest-rank p95 below use 60 measurements per version. Verification excludes no frames. Elapsed time includes player creation, advances, display surface creation and queue eviction, excluding fingerprint readback, scheduled delays and display refresh. Lower times are better. [Raw timings](stage75-window.json) include separate handoff costs.

| System | Workload | 1.6.0 ms | 1.6.9 ms | 1.7.0 ms | vs 1.6.0 | vs 1.6.9 |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15.8.3 | GIF median | 3.3554 | 2.2253 | 1.6429 | -51.04% | -26.17% |
| macOS 15.8.3 | GIF p95 | 6.0477 | 3.4121 | 5.2285 | -13.55% | +53.23% |
| macOS 15.8.3 | WebP median | 13.2428 | 8.4155 | 8.7131 | -34.20% | +3.54% |
| macOS 15.8.3 | WebP p95 | 23.4534 | 14.5317 | 21.4255 | -8.65% | +47.44% |
| macOS 15.8.3 | APNG median | 28.3192 | 23.2985 | 21.9801 | -22.38% | -5.66% |
| macOS 15.8.3 | APNG p95 | 39.9460 | 36.4432 | 33.0973 | -17.14% | -9.18% |
| macOS 26.7.3 | GIF median | 2.0789 | 1.6779 | 0.9796 | -52.88% | -41.62% |
| macOS 26.7.3 | GIF p95 | 3.3181 | 2.5464 | 1.6233 | -51.08% | -36.25% |
| macOS 26.7.3 | WebP median | 8.4394 | 7.1870 | 7.2846 | -13.68% | +1.36% |
| macOS 26.7.3 | WebP p95 | 11.9138 | 14.3922 | 9.0650 | -23.91% | -37.01% |
| macOS 26.7.3 | APNG median | 24.6298 | 24.1534 | 24.1165 | -2.08% | -0.15% |
| macOS 26.7.3 | APNG p95 | 34.7947 | 35.4509 | 28.8924 | -16.96% | -18.50% |

## Repeated GIF measurements

The short-interval macOS 15 run had large changes in GIF thumbnail latency within a single process. The [repeat experiment](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52965935694) checks both workloads on 12 fresh pairs of native workers. Half the pairs launch 1.7.0 first. Every pair checks matching encoded bytes, frame digests and thumbnail pixels, warms up twice, then alternates the two builds 32 times. The tables pool all 384 timed observations per build and report how often the new process had a smaller median. [All samples](stage75-gif-repeats.json) include both workers and do not overwrite the first run.

| Host | Task | 1.6.9 median, ms | 1.7.0 median, ms | Change | p95, ms | Faster processes |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15.8.3 | Cycle | 0.9894 | 1.0046 | +1.54% | 1.4873 → 1.4999 | 4/12 |
| macOS 15.8.3 | Thumbnail | 0.1043 | 0.1084 | +3.98% | 0.1448 → 0.1505 | 5/12 |
| macOS 26.7.3 | Cycle | 1.2128 | 1.1884 | -2.01% | 2.5121 → 2.2960 | 6/12 |
| macOS 26.7.3 | Thumbnail | 0.1054 | 0.1051 | -0.28% | 0.3033 → 0.3071 | 6/12 |

## AppKit frame publication

The [timing probe](../tools/stage55_clock.cpp) records the instant the native viewer installs the new front image. Four launches per version used the same pause and resume test followed by two loops per input. The trace has 96 transitions per build, system and format. The probe checks frame order and all CRCs after playback. [Publication lateness](stage75-clock.json) is the interval from the scheduled deadline to the handoff in the application. Physical monitor scanout and input-to-display latency are outside this measurement.

| Host | Input | Median, ms | p95, ms | Maximum, ms | Over 16.67 ms |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | GIF | 0.0733 → 0.0796 | 1.1022 → 1.2059 | 2.997 → 7.132 | 0 → 0 |
| macOS 15 | WebP | 0.0674 → 0.0785 | 0.7891 → 1.1029 | 6.375 → 10.680 | 0 → 0 |
| macOS 15 | APNG | 0.0696 → 0.0762 | 1.4369 → 1.1213 | 12.834 → 3.743 | 0 → 0 |
| macOS 26 | GIF | 0.1431 → 0.1158 | 1.3432 → 0.9573 | 14.592 → 5.409 | 0 → 0 |
| macOS 26 | WebP | 0.1299 → 0.1201 | 0.8670 → 1.4965 | 20.017 → 81.632 | 1 → 1 |
| macOS 26 | APNG | 0.1158 → 0.1369 | 1.8284 → 5.3688 | 20.551 → 16.347 | 1 → 0 |

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment below. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage75-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603623) | GIF | 2.909 → 2.331 (-19.9%) | 6.040 → 3.129 (-48.2%) | 0.070 → 0.060 (-14.1%) | 7 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603623) | WebP | 10.241 → 9.797 (-4.3%) | 17.058 → 13.023 (-23.7%) | 6.489 → 5.632 (-13.2%) | 6 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603623) | APNG | 30.624 → 28.140 (-8.1%) | 46.589 → 37.634 (-19.2%) | 6.576 → 5.636 (-14.3%) | 5 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603688) | GIF | 1.187 → 0.764 (-35.6%) | 1.408 → 1.057 (-24.9%) | 0.034 → 0.036 (+7.2%) | 8 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603688) | WebP | 6.639 → 5.025 (-24.3%) | 8.882 → 7.150 (-19.5%) | 3.569 → 2.860 (-19.9%) | 7 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603688) | APNG | 19.562 → 16.717 (-14.5%) | 28.628 → 21.688 (-24.2%) | 3.411 → 2.849 (-16.5%) | 6 |

## Paired frame handoff on macOS 15

The [macOS 15.8.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603623) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 37.691 → 39.384 (+4.5%) | 43.484 → 45.198 (+3.9%) | 2 |
| PNG 12 MP | 41.075 → 38.975 (-5.1%) | 51.573 → 48.884 (-5.2%) | 6 |
| WebP 12 MP | 83.005 → 87.633 (+5.6%) | 110.024 → 106.403 (-3.3%) | 2 |
| GIF | 2.687 → 1.912 (-28.9%) | 5.404 → 2.875 (-46.8%) | 7 |
| Animated WebP | 14.547 → 13.798 (-5.1%) | 27.599 → 21.180 (-23.3%) | 5 |
| APNG | 31.737 → 30.201 (-4.8%) | 46.570 → 36.033 (-22.6%) | 4 |
| GIF decoder | 1.287 → 1.405 (+9.2%) | 2.524 → 1.990 (-21.2%) | 2 |
| WebP animation decoder | 9.106 → 8.830 (-3.0%) | 11.359 → 11.898 (+4.7%) | 5 |
| APNG decoder | 25.188 → 25.269 (+0.3%) | 33.992 → 31.026 (-8.7%) | 3 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 2.652 → 1.875 (-29.3%) | 0.001 → 0.001 (-13.7%) | 0.032 → 0.027 (-13.5%) |
| Animated WebP | 3.740 → 3.698 (-1.1%) | 0.006 → 0.005 (-17.6%) | 10.436 → 9.944 (-4.7%) |
| APNG | 21.490 → 20.405 (-5.0%) | 0.006 → 0.005 (-16.0%) | 9.908 → 9.318 (-6.0%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Paired frame handoff on macOS 26

The [macOS 26.7.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603688) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 24.685 → 21.967 (-11.0%) | 40.055 → 35.869 (-10.5%) | 5 |
| PNG 12 MP | 36.387 → 38.485 (+5.8%) | 40.800 → 48.181 (+18.1%) | 2 |
| WebP 12 MP | 73.716 → 77.453 (+5.1%) | 104.162 → 90.502 (-13.1%) | 4 |
| GIF | 1.464 → 0.810 (-44.7%) | 2.538 → 1.270 (-50.0%) | 8 |
| Animated WebP | 6.695 → 7.079 (+5.7%) | 8.905 → 10.742 (+20.6%) | 3 |
| APNG | 21.989 → 20.506 (-6.7%) | 29.154 → 27.444 (-5.9%) | 6 |
| GIF decoder | 0.876 → 0.865 (-1.2%) | 1.766 → 1.678 (-5.0%) | 4 |
| WebP animation decoder | 4.238 → 4.418 (+4.2%) | 5.559 → 5.627 (+1.2%) | 4 |
| APNG decoder | 19.026 → 19.894 (+4.6%) | 22.390 → 26.571 (+18.7%) | 4 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 1.421 → 0.779 (-45.2%) | 0.001 → 0.000 (-28.8%) | 0.033 → 0.032 (-1.4%) |
| Animated WebP | 2.815 → 2.794 (-0.7%) | 0.002 → 0.002 (-10.0%) | 4.000 → 4.191 (+4.8%) |
| APNG | 18.049 → 16.463 (-8.8%) | 0.002 → 0.002 (-25.7%) | 3.898 → 3.828 (-1.8%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Frame preparation without display surfaces

Median time for preparation and advancement in milliseconds over 36 sequences per version. Lower is better. Fingerprints agree across the two builds.

| System | GIF | WebP | APNG |
| --- | ---: | ---: | ---: |
| macos-15 | 2.7746 → 1.7848 (-35.68%) | 4.6611 → 4.3816 (-6.00%) | 19.6093 → 18.5299 (-5.50%) |
| macos-26 | 1.2885 → 0.7828 (-39.25%) | 3.5690 → 3.3497 (-6.14%) | 15.2979 → 16.5483 (+8.17%) |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.6.9 and B is 1.7.0. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage75-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603623)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 17.667 → 17.036 (-3.6%) | 16.888 → 16.759 (-0.8%) | 18.445 → 20.276 (+9.9%) | 4 |
| PNG | 35.207 → 37.176 (+5.6%) | 35.955 → 37.375 (+3.9%) | 66.801 → 44.593 (-33.2%) | 1 |
| WebP | 84.162 → 89.190 (+6.0%) | 86.952 → 89.159 (+2.5%) | 103.808 → 114.789 (+10.6%) | 3 |
| HEIC | 81.598 → 86.807 (+6.4%) | 78.189 → 83.093 (+6.3%) | 95.294 → 104.551 (+9.7%) | 3 |
| AVIF | 99.883 → 106.139 (+6.3%) | 100.011 → 102.284 (+2.3%) | 116.121 → 147.299 (+26.8%) | 4 |
| JPEG XL | 27.908 → 27.455 (-1.6%) | 26.650 → 27.747 (+4.1%) | 33.385 → 40.912 (+22.5%) | 4 |
| GIF | 0.386 → 0.210 (-45.6%) | 0.121 → 0.095 (-21.9%) | 0.361 → 0.330 (-8.6%) | 5 |
| Animated WebP | 2.638 → 2.382 (-9.7%) | 2.637 → 2.320 (-12.0%) | 3.198 → 4.036 (+26.2%) | 4 |
| APNG | 4.831 → 4.653 (-3.7%) | 5.044 → 4.595 (-8.9%) | 5.851 → 5.947 (+1.6%) | 6 |
| BMP | 4.357 → 4.758 (+9.2%) | 4.324 → 4.110 (-5.0%) | 7.260 → 6.339 (-12.7%) | 6 |
| **Geometric mean** | 13.827 → 13.182 (-4.7%) | 12.258 → 11.849 (-3.3%) | 17.238 → 17.850 (+3.5%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603688)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 15.029 → 14.812 (-1.4%) | 14.155 → 15.032 (+6.2%) | 16.463 → 18.197 (+10.5%) | 3 |
| PNG | 30.622 → 32.066 (+4.7%) | 32.643 → 32.982 (+1.0%) | 43.777 → 37.437 (-14.5%) | 5 |
| WebP | 75.816 → 69.295 (-8.6%) | 67.439 → 65.756 (-2.5%) | 80.954 → 77.931 (-3.7%) | 5 |
| HEIC | 60.223 → 56.971 (-5.4%) | 52.398 → 51.952 (-0.9%) | 62.228 → 64.372 (+3.4%) | 4 |
| AVIF | 83.217 → 83.355 (+0.2%) | 76.995 → 80.001 (+3.9%) | 84.517 → 88.335 (+4.5%) | 3 |
| JPEG XL | 16.314 → 18.708 (+14.7%) | 15.817 → 17.345 (+9.7%) | 21.872 → 21.906 (+0.2%) | 2 |
| GIF | 0.184 → 0.161 (-12.3%) | 0.092 → 0.092 (+0.2%) | 0.111 → 0.119 (+7.2%) | 3 |
| Animated WebP | 1.382 → 1.393 (+0.7%) | 1.196 → 1.274 (+6.5%) | 1.679 → 1.758 (+4.7%) | 3 |
| APNG | 3.814 → 3.815 (+0.0%) | 3.767 → 3.775 (+0.2%) | 4.291 → 5.089 (+18.6%) | 2 |
| BMP | 3.683 → 3.316 (-10.0%) | 3.070 → 3.275 (+6.7%) | 4.586 → 4.362 (-4.9%) | 4 |
| **Geometric mean** | 10.016 → 9.814 (-2.0%) | 8.714 → 8.978 (+3.0%) | 10.938 → 11.183 (+2.2%) | |

## Viewer launch and focused timing

The [launch test](../tools/stage25_startup.py) opens the same generated 1920 × 1080 BMP in a fresh viewer process each time. Each job records the first launch of 1.6.9 and 1.7.0, then alternates them in five blocks of old, new, new, old. Windows measures the time to the window title containing the file name. The macOS measurement includes the full application self-test and exit. These are different operations. Compare versions only within a row. The first invocation can benefit from filesystem caching and is a single observation. [All launches](stage75-startup.json) are in milliseconds.

| Host | First, ms | Subsequent median, ms | Subsequent maximum, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 64.64 → 60.61 (-6.23%) | 62.40 → 61.75 (-1.04%) | 77.26 → 73.36 (-5.04%) |
| Windows ARM64 | 49.52 → 41.37 (-16.46%) | 40.11 → 38.97 (-2.83%) | 43.06 → 41.86 (-2.79%) |
| macOS 15 arm64 | 685.24 → 458.53 (-33.09%) | 227.10 → 202.29 (-10.92%) | 243.30 → 238.76 (-1.87%) |
| macOS 26 arm64 | 684.30 → 365.53 (-46.58%) | 605.07 → 328.91 (-45.64%) | 680.46 → 583.42 (-14.26%) |

The [focused decoder test](../tests/stage33_focus.cpp) ran twice per build. Each entry is the mean of the two process medians in milliseconds. Each workload produced one fingerprint across versions and architectures. [Inputs and fingerprints](stage75-repeat.json) accompany the table.

| Host | PNG thumbnail | HEIC thumbnail | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 45.433 → 46.106 (+1.48%) | 113.286 → 114.029 (+0.66%) | 3.048 → 3.010 (-1.22%) | 13.596 → 13.507 (-0.65%) | 25.180 → 24.910 (-1.07%) |
| Windows ARM64 | 53.848 → 53.745 (-0.19%) | 83.999 → 85.123 (+1.34%) | 1.234 → 1.263 (+2.40%) | 4.338 → 4.381 (+0.99%) | 20.224 → 20.348 (+0.61%) |
| macOS 15 arm64 | 40.040 → 37.411 (-6.57%) | 98.702 → 94.292 (-4.47%) | 1.945 → 1.518 (-21.96%) | 12.445 → 8.485 (-31.82%) | 23.785 → 24.884 (+4.62%) |
| macOS 26 arm64 | 37.500 → 31.246 (-16.68%) | 58.527 → 48.988 (-16.30%) | 0.701 → 0.845 (+20.54%) | 3.859 → 5.335 (+38.23%) | 20.566 → 15.400 (-25.12%) |

## Additional paired measurements

The [repeat experiment](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603641) used separate macOS 15, macOS 26 and Windows x64 hosts. It ran the new version first, then the previous version twice and the new version again. The next four processes reversed this order. The original qualification results above remain in the report.

### CPV-2 Standard on macOS 15.8.3 · Apple M1 (Virtual)

Mean group scores over four processes per version. Higher is better.

| Group | 1.6.9 | 1.7.0 | Change |
| --- | ---: | ---: | ---: |
| Photo | 31550.5 | 32188.9 | +2.02% |
| Thumbnail | 42587.7 | 44108.6 | +3.57% |
| Animation | 147371.8 | 147591.5 | +0.15% |
| Overall | 37855.3 | 38650.5 | +2.10% |

The ten-format thumbnail test on this host used the original ABBA BAAB order twice with matching pixel checks. The geometric means were 14.718 → 15.910 ms (+8.10%) on first decode, 13.354 → 13.978 ms (+4.67%) on warm decodes and 20.422 → 19.850 ms (-2.80%) for warm p95.
### CPV-2 Standard on macOS 26.7.3 · Apple M1 (Virtual)

Mean group scores over four processes per version. Higher is better.

| Group | 1.6.9 | 1.7.0 | Change |
| --- | ---: | ---: | ---: |
| Photo | 40772.5 | 40565.0 | -0.51% |
| Thumbnail | 47723.2 | 48798.2 | +2.25% |
| Animation | 206346.8 | 215675.9 | +4.52% |
| Overall | 48622.7 | 48782.5 | +0.33% |

The ten-format thumbnail test on this host used the original ABBA BAAB order twice with matching pixel checks. The geometric means were 13.389 → 14.085 ms (+5.20%) on first decode, 12.364 → 12.180 ms (-1.49%) on warm decodes and 16.448 → 16.626 ms (+1.08%) for warm p95.

### Focused Windows x64 (AMD64) measurements

The [native probe](../tests/stage33_focus.cpp) uses the same generated inputs and decoder as CPV-2. Two blocks of eight processes give eight process medians per version. Each process checks the warm-up fingerprint and nine timed decodes per case. The table shows the median of those process medians in milliseconds. Lower is better.

| Case | 1.6.9 | 1.7.0 | Time change | Faster pairs out of 8 |
| --- | ---: | ---: | ---: | ---: |
| PNG thumbnail | 41.1370 | 41.2364 | +0.24% | 4 |
| HEIC thumbnail | 92.8851 | 92.6189 | -0.29% | 4 |
| GIF | 1.8237 | 1.8775 | +2.95% | 0 |
| Animated WebP | 7.8459 | 7.8454 | -0.01% | 4 |
| APNG | 21.4078 | 21.3500 | -0.27% | 5 |

[Individual timings, scores and fingerprints](stage75-repeat.json) are available for these additional comparisons. Host scheduling and changing CPU load can still affect short measurements.

## Alternating versions per input

The [short-interval comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52964603605) reduces the influence of host load on the comparison. The [native worker](../tools/stage70_interleave.cpp) links separately to each version. The [driver](../tools/stage70_interleave.py) verifies the generated input length and fingerprint before timing. Each process stays alive and decodes twice for warm-up. The driver then collects eight blocks of AB BA BA AB, with A for 1.6.9 and B for 1.7.0. Only one decode runs at a time. It checks every output fingerprint, including warm-up and the complete 12-frame sequence for animations. This experiment measures warmed decoder latency, excluding process launch, generation, interprocess communication, fingerprinting, screen refresh and file I/O.

The first two columns of timings show the median of 32 observations per version. The next column shows the median of the 32 individual relative changes in time. These statistics need not give the same percentage. Lower is better. The final column counts pairs where 1.7.0 finished sooner. [Individual pairs](stage75-alternating.json) are in milliseconds, always ordered by version.

### Windows x64 (AMD64)

| Decoder | 1.6.9 median, ms | 1.7.0 median, ms | Paired change | p95, ms | Faster pairs out of 32 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF animation | 2.5076 | 2.6358 | +5.24% | 3.569 → 5.133 | 10 |
| Animated WebP animation | 12.8983 | 12.7533 | -2.29% | 18.463 → 16.170 | 24 |
| APNG animation | 33.4432 | 33.8608 | +1.41% | 42.354 → 48.218 | 8 |

The geometric mean of the per-format median times changed as follows for animations 10.265 → 10.441 ms (+1.71%).

### macOS 15 arm64

| Decoder | 1.6.9 median, ms | 1.7.0 median, ms | Paired change | p95, ms | Faster pairs out of 32 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF animation | 0.9257 | 0.9084 | -0.07% | 1.187 → 1.117 | 16 |
| Animated WebP animation | 5.8522 | 5.8067 | -0.29% | 6.851 → 6.903 | 18 |
| APNG animation | 16.9518 | 16.9374 | +0.13% | 20.579 → 20.597 | 15 |
| JPEG 12 MP | 21.4069 | 21.1153 | -0.42% | 23.145 → 25.297 | 18 |
| PNG 12 MP | 32.6032 | 32.3166 | -1.05% | 36.625 → 38.042 | 20 |
| WebP 12 MP | 72.0337 | 71.8284 | +0.57% | 73.539 → 75.410 | 12 |
| JPEG 256 px | 13.6213 | 13.6095 | +0.10% | 15.280 → 16.066 | 15 |
| PNG 256 px | 28.8940 | 28.7789 | -0.69% | 32.579 → 33.337 | 21 |
| WebP 256 px | 72.7599 | 72.4774 | -0.14% | 75.275 → 75.591 | 18 |
| HEIC 256 px | 70.5139 | 70.5781 | +0.96% | 104.700 → 110.774 | 12 |
| AVIF 256 px | 83.9299 | 84.4943 | +0.64% | 94.124 → 104.417 | 12 |
| JPEG XL 256 px | 19.5919 | 19.8083 | +0.62% | 23.986 → 39.662 | 14 |
| GIF 256 px | 0.0886 | 0.2105 | +136.82% | 0.099 → 0.241 | 2 |
| Animated WebP 256 px | 1.7384 | 1.8494 | -0.02% | 2.343 → 2.163 | 16 |
| APNG 256 px | 4.2503 | 4.2534 | +0.89% | 4.566 → 4.682 | 14 |
| BMP 256 px | 2.8950 | 2.8399 | -1.23% | 3.202 → 3.165 | 21 |

The geometric mean of the per-format median times changed as follows for animations 4.512 → 4.471 ms (-0.91%), photos 36.908 → 36.597 ms (-0.84%) and thumbnails 9.547 → 10.466 ms (+9.62%).

### macOS 26 arm64

| Decoder | 1.6.9 median, ms | 1.7.0 median, ms | Paired change | p95, ms | Faster pairs out of 32 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF animation | 1.2610 | 1.1974 | +3.54% | 1.707 → 1.799 | 15 |
| Animated WebP animation | 5.6503 | 5.3616 | -4.31% | 7.922 → 10.725 | 17 |
| APNG animation | 25.9427 | 25.9874 | -5.02% | 80.377 → 96.946 | 18 |
| JPEG 12 MP | 42.8520 | 41.9302 | -1.18% | 64.940 → 83.540 | 17 |
| PNG 12 MP | 43.8714 | 46.4294 | +4.62% | 61.282 → 64.448 | 13 |
| WebP 12 MP | 90.6128 | 92.1369 | -1.20% | 118.477 → 126.891 | 17 |
| JPEG 256 px | 16.9544 | 17.1238 | +2.13% | 18.864 → 19.395 | 12 |
| PNG 256 px | 38.7965 | 39.4420 | +2.62% | 56.030 → 60.744 | 12 |
| WebP 256 px | 88.1178 | 89.4778 | +1.39% | 105.929 → 100.202 | 16 |
| HEIC 256 px | 78.6840 | 79.2977 | +0.59% | 90.908 → 96.693 | 14 |
| AVIF 256 px | 89.9547 | 91.6687 | +1.07% | 103.321 → 128.702 | 10 |
| JPEG XL 256 px | 17.7985 | 17.9346 | +1.44% | 22.951 → 27.046 | 15 |
| GIF 256 px | 0.1086 | 0.1106 | +2.22% | 0.294 → 0.294 | 15 |
| Animated WebP 256 px | 1.9529 | 1.6658 | -1.03% | 2.491 → 2.604 | 17 |
| APNG 256 px | 5.5792 | 5.2539 | -7.83% | 8.722 → 7.598 | 20 |
| BMP 256 px | 5.6000 | 5.1610 | -4.69% | 6.956 → 6.066 | 20 |

The geometric mean of the per-format median times changed as follows for animations 5.696 → 5.505 ms (-3.36%), photos 55.435 → 56.396 ms (+1.73%) and thumbnails 11.707 → 11.468 ms (-2.04%).

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.7.0) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52972234228)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.6.9 and skipped the update from 1.7.0.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.7.0-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.0/ClassicPhotoViewer-1.7.0-Windows-ARM64-source.zip) | 1936311 | `b417e42a55a75582fd552b05e49d49dfc8d17cd0d91d827477a270b885aa608f` |
| [ClassicPhotoViewer-1.7.0-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.0/ClassicPhotoViewer-1.7.0-Windows-x64-AMD64-source.zip) | 1937949 | `8951058ed26c68747b9b48c49331d7b30e84e8b46a089ba4abc4131a33d103fb` |
| [ClassicPhotoViewer-1.7.0-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.0/ClassicPhotoViewer-1.7.0-macOS-Apple-silicon-arm64-source.zip) | 1790899 | `8ecca68de3a2c4f91319aee7ebc34701ffdab9fec66c74ed655271ef19b6edba` |
| [ClassicPhotoViewer-1.7.0-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.0/ClassicPhotoViewer-1.7.0-macOS-Apple-silicon-arm64.pkg) | 6176710 | `963c0aebb4ddbf3d4783000a145d0fa77bfdf32d884f6d11cf8daa28622706bc` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.0/ClassicPhotoViewerSetup-arm64.exe) | 13551616 | `c3c9175a80445a42cb62af8010e09d38b3394c0a72a313c9a64d5837beb80049` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.0/ClassicPhotoViewerSetup.exe) | 14243840 | `c22ddf96306e1de71cc534189d9a4bddcdd880e253ec6fc56475ec3d95ad1273` |
