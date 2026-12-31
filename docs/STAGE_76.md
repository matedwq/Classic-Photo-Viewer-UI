# Classic Photo Viewer UI 1.7.1 · Stage 76

[Roadmap](ROADMAP_AFTER_1.7.0.md) · [Previous release](STAGE_75.md) · [Previous sources](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/0e99371571962ad0ac5f5e07948f248f7519ac7d7e4eab162a76b2fb8a47a49f) · [Tested sources](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1f3e96c3331c3a6e7ad4fb485afb5aa2b725aad2ca4ff462fa7ca9dc90035b3b) · [Stable 1.7.1](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.7.1)

Windows x64 (AMD64), Windows ARM64 and Apple silicon (arm64). macOS 15 and 26 share one installer. Each comparison below goes from 1.7.0 to 1.7.1 unless a third version is labelled. Lower times and lower memory are better. Higher CPV scores and GPix/s are better.

## Principal measurements on Apple silicon

The first column measures a 256 px request in a new native process for each of 40 original files. The loop columns use the real viewer path and 12 original files per animation format. They are geometric means of per-file medians. The two memory columns use fixed 12 MP images and report the median peak during six file-provider requests across five sizes. They include the decoder, scratch space and file cache in the process.

| Host | First 256 px on 40 files, ms | HEIC peak, MiB | JPEG XL peak, MiB | 12 WebP loops, ms | 12 APNG loops, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 7.349 → 6.681 (-9.10%) | 127.6 → 115.8 (-9.30%) | 72.2 → 49.5 (-31.42%) | 42.702 → 42.989 (+0.67%) | 35.939 → 35.769 (-0.47%) |
| macOS 26 | 8.768 → 7.540 (-14.01%) | 94.8 → 57.1 (-39.73%) | 67.5 → 25.9 (-61.69%) | 40.305 → 40.179 (-0.32%) | 40.635 → 40.612 (-0.06%) |

The rolling presentation probe keeps the current frame and three more in memory. These are median times to prepare and hand off one generated loop, including the first image and excluding display sleeps.

| Host | GIF, ms | WebP, ms | APNG, ms |
| --- | ---: | ---: | ---: |
| macOS 15 | 1.3475 → 1.4153 (+5.03%) | 6.5140 → 7.0386 (+8.05%) | 18.4856 → 17.9040 (-3.15%) |
| macOS 26 | 1.1237 → 1.0876 (-3.21%) | 6.5144 → 6.8605 (+5.31%) | 22.6330 → 22.4653 (-0.74%) |

### Reading the comparisons

Relative change in elapsed time. The first three columns use original files, including the local file interface. The remaining columns use the shared native engine on generated CPV-2 inputs with 32 alternating pairs per case. Each entry is the change in the geometric mean of per-input medians. A negative percentage means less time.

| Host | 40 files, first thumbnail | 12 APNG thumbnails | 24 animation loops | 10 decoder thumbnails | 3 playback cases | 3 photo decodes |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | -9.10% | -29.78% | +0.10% | -4.19% | -5.94% | +8.78% |
| macOS 26 | -14.01% | -37.02% | -0.19% | -1.74% | -0.93% | -0.39% |

Quick Look improved most on APNG. The first request on the twelve original APNGs took 29.8% less time on macOS 15 and 37.0% less on macOS 26. Immediate repeats took 87.6% and 85.5% less time. HEIC, JPEG XL and WebP group medians were within 2% of the baseline on macOS 15. Some slow requests got slower, including the p95 of the eight original JPEG XL files on macOS 26. On the fixed 12 MP JPEG XL file, the macOS 26 peak fell from 67.5 to 25.9 MiB, while the first request took 10.3% longer.

Animation scores improved on both Mac systems in the main and six-launch CPV-2 comparisons. The geometric mean of the 24 real WebP and APNG loops moved by less than 0.2% on each system. These files show no consistent change in total playback time. In the separate rolling queue test, APNG median time rose 8.6% on macOS 26 and WebP fell 4.4%. Frame preparation without surfaces slowed on macOS 15 and improved on macOS 26. CPU load, the time to create a display surface and the choice of input all affect the result.

Two areas deserve follow-up. Windows ARM64 lost 5.83% in the main animation score and 5.66% in the six-launch comparison. On macOS 15, the short alternating photo test took 8.78% longer, while the main photo score rose 4.46%. The short test covers only three 12 MP inputs. Both comparisons are retained below.

## Implementation and quality checks

* [HEIC](../src/heif_direct.cpp) sends eligible opaque, untransformed direct images through the existing colour pipeline in strips of at most 512 rows. [JPEG XL](../src/jxl_vardct.cpp) converts independent full-chroma YCbCr VarDCT groups in rows of up to 256 lines. The staging raster is limited to 8 MiB. The full 4000 × 3000 BGRA intermediate alone was 45.8 MiB. The decoder still needs compressed data and working planes. This limit applies to the staging raster only.
* [Thumbnail reduction](../src/thumbnail_decode.cpp) carries integral area weights over strip boundaries. The decoder checks cancellation between deliveries and publishes the result after the final successful strip. There is no new downsampling approximation or intermediate JPEG. Rotations, alpha, compositing, incompatible layouts and scalar references retain their established paths.
* [APNG](../src/apng.cpp) reuses DEFLATE storage within a single animation, with one private workspace per active worker and up to six slots. Checksums and dictionary validity restart for each member. The larger independent jobs start first within a batch. Presentation order, the memory budget, disposal and recovery rules stay in force.
* [PNG](../src/png.cpp) reuses the last scanline for a verified zero Up delta, including predictor history when filters change. Apple silicon can send unfiltered RGBA rows straight to the BGRA sink. [Lossless WebP](../src/webp_lossless.cpp) compares repeated independent rows in verified groups using the actual bit phase. A difference falls back to smaller comparisons. Dependent rows keep their stream decoder.
* [Native regression](../tests/stage76_tests.cpp) compares every byte of 6 HEIC and 12 JPEG XL strips to complete 4000 × 3000 decodes, interrupts the second strip, and compares 96, 191, 256, 513 and 1,024 px outputs to full-image reduction. It also checks two PNG streams across filter changes and a bad checksum with reused storage and compares all 12 frames of both APNG and WebP to scalar output. The Apple provider probe exercises 96, 128, 256, 512 and 1,024 px.
* [Quick Look](../ports/macos-arm64/media.hpp) can read the complete default APNG image without copying the later animation. A bounded directory check only enables this path when the frame control follows consecutive IDAT chunks and the required prefix fits within half the file. A cache hit requires matching file length, requested size and all bytes used by the decoder. Default image validation and invalidation after IDAT checksum changes are covered by the [media tests](../tests/port_media_tests.cpp). On the generated 3,300,032-byte APNG the retained input is 274,925 bytes. The full animation decoder still processes the complete file.
* A supplementary Linux x64 build instrumented the changed codec translation units and both targeted test drivers with AddressSanitizer and trapping undefined-behaviour checks. The strip and animation suite and all 28 pinned file, thumbnail and playback outputs passed. The latter includes replacing a previously cached APNG with a corrupt IDAT checksum at the same file length.
* The Quick Look file reader retains its existing isolation and limits. No additional cross-file cache or background decoder is installed. The viewer's foreground admission, visible-region rendering and neighbour policies stay unchanged. The two existing CPV workloads, dispatch choices, instructions reporting, units and scoring are unchanged. CPV-2 remains the default. The shipping implementation is the project's native C++23. Python coordinates CI and report generation.

## Iterations

The [first implementation](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/4c1041120132f806ba9b0bdf5132823a4ac434ae67a7ae99dd1dce1f1ae15ab7) contained the shared engine changes. On the macOS 15 runner the first 256 px request across the 40 public files took 10.443 → 11.026 ms. The [original measurements](stage76-initial-provider.json) from the [first file probe](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52977256033) led to the additional APNG read change. The final revision repeated all six native test suites and both Apple file-provider jobs. Only the Apple file reader and the corresponding regression changed in the production and test trees. The Windows source kit contents are byte-identical across these two iterations.

The [initial Windows and Linux run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52976724374), [initial macOS 15 run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52976724279) and [initial macOS 26 run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52976724229) remain available. The [initial scores](stage76-initial-summary.json) are separate from the final scores. The independent decoder comparisons, playback timing, public compatibility corpus and vector checks use the unchanged shared code. The tables that measure the file provider use the final Apple reader except where labelled initial.

## Standard CPV-2

The main build on each host used two processes per version in old, new, new, old order. These are changes in the arithmetic mean score. [Per-input latency and GPix/s](stage76-performance.csv) and [per-process scores and instructions](stage76-scores.csv) keep the individual results. The three-version measurement later in this report uses another runner and six processes per version.

| Host | Photos | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | +1.63% | +5.50% | -0.06% | +1.84% |
| Windows ARM64 | -0.76% | +0.56% | -5.83% | -1.15% |
| macOS 15 arm64 | +4.46% | +7.49% | +1.75% | +4.47% |
| macOS 26 arm64 | +2.19% | +12.51% | +5.48% | +3.57% |

| Host | Reported CPU | Peak process memory, MiB |
| --- | ---: | ---: |
| Windows x64 (AMD64) | Intel(R) Xeon(R) 6973P-C | 538.8 → 538.3 (-0.10%) |
| Windows ARM64 | Cobalt 100 | 545.0 → 543.4 (-0.29%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 817.9 → 812.1 (-0.71%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 901.4 → 904.1 (+0.31%) |

Hosted machines can change clock speed or be rescheduled. Small changes and isolated tails should be read with the repeated tests and the public files. Measurements on hosted Apple silicon cover the native code and application window. They do not establish energy use on battery, Finder end-to-end latency or a physical display deadline.

## Regression and distribution

[Windows and Linux](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52982396515) · [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52982396570) · [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52982396496) · [Standalone Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52976724226)

| Host | Native tests passed |
| --- | ---: |
| Windows x64 (AMD64) | 228 |
| Windows ARM64 | 228 |
| macOS 15 arm64 | 224 |
| Linux x64 | 222 |
| Linux ARM64 | 222 |
| macOS 26 arm64 | 224 |

The full native test runs total **1,348** successful executions across six environments. The additional Linux builds are test hosts. The independent package checks build both Windows source kits and the Mac source kit on both macOS versions. The measured binaries and corresponding source kits share the same production sources. The test harness for the extended Apple file probe was added separately. All three kits include the new strip interface.

* [Four Linux jobs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52976724259) and the [Apple replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52976724193) check 1,864 unique animations with 112,439 frames. There are 681 GIFs with 39,771 frames, 651 WebPs with 37,036 frames and 532 APNGs with 35,632 frames. Identical inputs on two systems count once.
* The [vector run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52976724250) checks 1,443 cases and 111 additional SVGA records. The platform jobs exercise HEIF sequences, AV1, alpha, comparisons with scalar output, the benchmark, navigation, visible regions and playback.
* The [public corpus](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52976724318) matched 2,422 reference outcomes directly. The local native replay verified original sizes and SHA-256 values and matched 228 more. The result is **2,650 of 2,736** expected outcomes, including known partial or unsupported cases. The same 86 RAW originals were unavailable as in 1.7.0. The source at raw.pixls.us returned HTTP 503. These 55 DNGs, 15 CR3s, 4 NEFs, 3 ORFs, 3 RW2s, 2 ARWs, 2 RAFs, 1 CR2 and 1 PEF are excluded from passes. [Recheck ledger](stage76-public-rechecks.csv). Every item replayed successfully for 1.7.0 was available for comparison.
* The [inventory](stage76-inventory.json) is unchanged at 259 registered extensions. The inventory includes historical records and is separate from the current regression. Existing [format limitations](STAGE_75.md) remain. This stage adds no format registrations.
* [Installer checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52988240129) use 1.7.0 and the candidate packages, verified by SHA-256, on Windows AMD64, Windows ARM64, macOS 15 and macOS 26. Windows checks installation with thumbnails, in-place upgrade and removal, then installation without thumbnails and removal. macOS checks installation, upgrade and removal. [Results](stage76-lifecycle.json).

The macOS 15 package is used on both macOS versions. Checks compare packaged executables to the tested applications. The Windows installers do not have an Authenticode signature. The Mac app has a local ad hoc signature. It has no Developer ID signature or Apple notarization.

## Apple file provider and viewer on original files

The [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52982396570) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52982396496) jobs launched a fresh native helper for each input, build and trial in balanced order. The [probe](../tools/stage76_mac.cpp) calls the same file provider as the Quick Look extension. It times 256 px, an immediate repeat, then 96, 128, 512 and 1,024 px. File reads are included. The operating system file cache was not flushed. Finder, extension start-up and physical scanout are outside these numbers. Each animation then goes through the viewer with native row packing. Timing includes preparing and advancing one entire loop, excluding scheduled sleeps and verification. All six thumbnails and every displayed frame and delay contribute to the digest.

The [input selector](../tools/stage76_mac.py) checks lengths and SHA-256 on the 40 public inputs. The table uses geometric means of four-trial per-file medians in ms. The p95 column pools all first requests in the row. Peak resident memory in MiB covers the entire process for that file. [Per-file results](stage76-provider.json) include all timed sizes.

| Host | Public files | First 256 px, ms | First p95, ms | Repeat, ms | First frame, ms | Loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 8 HEIC | 50.391 → 50.655 (+0.5%) | 815.613 → 884.442 (+8.4%) | 20.759 → 21.025 (+1.3%) | — | — | 120.0 → 118.5 (-1.3%) |
| macOS 15 | 8 JPEG XL | 147.941 → 150.878 (+2.0%) | 421.481 → 459.296 (+9.0%) | 0.209 → 0.201 (-3.8%) | — | — | 80.4 → 81.1 (+0.8%) |
| macOS 15 | 12 WebP | 2.206 → 2.248 (+1.9%) | 7.519 → 4.490 (-40.3%) | 0.061 → 0.060 (-1.5%) | 5.902 → 5.889 (-0.2%) | 42.702 → 42.989 (+0.7%) | 28.4 → 28.3 (-0.3%) |
| macOS 15 | 12 APNG | 0.917 → 0.644 (-29.8%) | 2.669 → 0.743 (-72.2%) | 0.178 → 0.022 (-87.6%) | 35.437 → 35.272 (-0.5%) | 35.939 → 35.769 (-0.5%) | 29.1 → 20.6 (-29.3%) |
| macOS 26 | 8 HEIC | 62.375 → 61.194 (-1.9%) | 1018.383 → 1082.119 (+6.3%) | 25.420 → 24.768 (-2.6%) | — | — | 102.5 → 102.6 (+0.0%) |
| macOS 26 | 8 JPEG XL | 169.845 → 164.282 (-3.3%) | 500.793 → 637.824 (+27.4%) | 0.276 → 0.270 (-2.1%) | — | — | 73.7 → 73.6 (-0.1%) |
| macOS 26 | 12 WebP | 2.365 → 2.351 (-0.6%) | 6.303 → 4.516 (-28.4%) | 0.082 → 0.081 (-1.2%) | 5.750 → 5.758 (+0.1%) | 40.305 → 40.179 (-0.3%) | 23.9 → 23.8 (-0.5%) |
| macOS 26 | 12 APNG | 1.219 → 0.767 (-37.0%) | 2.159 → 1.059 (-51.0%) | 0.239 → 0.035 (-85.5%) | 39.954 → 39.952 (-0.0%) | 40.635 → 40.612 (-0.1%) | 30.3 → 21.8 (-28.2%) |

### Fixed inputs in the same file provider

The four CPV-2 inputs were generated in a separate process and used as files in the same test. A new helper was launched for each trial. Values are medians.

| Host | Input | First 256 px, ms | Immediate repeat, ms | Whole loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | HEIC | 66.365 → 63.219 (-4.7%) | 0.083 → 0.100 (+19.6%) | — | 127.6 → 115.8 (-9.3%) |
| macOS 15 | JPEG XL | 24.176 → 19.803 (-18.1%) | 0.137 → 0.135 (-1.5%) | — | 72.2 → 49.5 (-31.4%) |
| macOS 15 | WebP | 2.495 → 2.423 (-2.9%) | 1.442 → 1.309 (-9.2%) | 2.453 → 2.507 (+2.2%) | 58.7 → 58.7 (+0.0%) |
| macOS 15 | APNG | 4.649 → 4.145 (-10.8%) | 0.349 → 0.063 (-82.0%) | 13.108 → 13.183 (+0.6%) | 56.1 → 45.0 (-19.8%) |
| macOS 26 | HEIC | 75.399 → 63.022 (-16.4%) | 0.122 → 0.121 (-0.9%) | — | 94.8 → 57.1 (-39.7%) |
| macOS 26 | JPEG XL | 30.274 → 33.400 (+10.3%) | 0.149 → 0.222 (+48.9%) | — | 67.5 → 25.9 (-61.7%) |
| macOS 26 | WebP | 3.101 → 3.138 (+1.2%) | 1.742 → 1.663 (-4.5%) | 3.443 → 3.806 (+10.5%) | 59.6 → 59.5 (-0.1%) |
| macOS 26 | APNG | 5.158 → 4.288 (-16.9%) | 0.520 → 0.103 (-80.2%) | 14.540 → 16.631 (+14.4%) | 54.9 → 43.6 (-20.5%) |

## Repeated playback and thumbnail measurements

The [paired run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52976724194) starts 12 fresh pairs of native processes on each Mac host. Half start 1.7.1 first. Every pair checks the encoded inputs and output fingerprints, warms up twice and alternates the two builds 32 times. Each row pools 384 observations per build. A win means that 1.7.1 had a lower process median. [Complete observations](stage76-repeats.json) are ordered by version.

| Host | Task | 1.7.0 median, ms | 1.7.1 median, ms | Change | p95, ms | Faster processes |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15.8.3 | GIF playback | 1.2654 | 1.2488 | -1.31% | 2.4126 → 2.6937 | 6/12 |
| macOS 15.8.3 | GIF thumbnail | 0.1115 | 0.1097 | -1.66% | 0.2566 → 0.2461 | 8/12 |
| macOS 15.8.3 | WebP playback | 8.0103 | 8.0353 | +0.31% | 12.0532 → 12.6432 | 7/12 |
| macOS 15.8.3 | APNG playback | 22.1249 | 22.2004 | +0.34% | 31.1983 → 31.6207 | 4/12 |
| macOS 15.8.3 | HEIC thumbnail | 94.1558 | 85.4357 | -9.26% | 121.9011 → 122.0441 | 11/12 |
| macOS 15.8.3 | JPEG XL thumbnail | 29.8849 | 26.3599 | -11.80% | 43.6430 → 42.2385 | 11/12 |
| macOS 26.7.3 | GIF playback | 1.0317 | 1.0275 | -0.41% | 1.6447 → 1.7206 | 6/12 |
| macOS 26.7.3 | GIF thumbnail | 0.1132 | 0.1141 | +0.87% | 0.3044 → 0.2922 | 3/12 |
| macOS 26.7.3 | WebP playback | 4.4662 | 4.4831 | +0.38% | 7.5898 → 7.8966 | 4/12 |
| macOS 26.7.3 | APNG playback | 20.3727 | 20.6132 | +1.18% | 33.4219 → 31.0593 | 7/12 |
| macOS 26.7.3 | HEIC thumbnail | 76.8568 | 74.6114 | -2.92% | 108.6473 → 102.0356 | 11/12 |
| macOS 26.7.3 | JPEG XL thumbnail | 21.3330 | 22.1728 | +3.94% | 29.8745 → 30.5951 | 2/12 |

## AppKit frame publication

The [timing probe](../tools/stage55_clock.cpp) records the instant the native viewer installs the new front image. Four launches per version used the same pause and resume test followed by two loops per input. The trace has 96 transitions per build, system and format. The probe checks frame order and all CRCs after playback. [Publication lateness](stage76-clock.json) is the interval from the scheduled deadline to the handoff in the application. Physical monitor scanout and input-to-display latency are outside this measurement.

| Host | Input | Median, ms | p95, ms | Maximum, ms | Over 16.67 ms |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | GIF | 0.1475 → 0.1232 | 1.2870 → 1.6907 | 6.284 → 2.394 | 0 → 0 |
| macOS 15 | WebP | 0.1238 → 0.1748 | 0.8782 → 1.5842 | 1.561 → 14.185 | 0 → 0 |
| macOS 15 | APNG | 0.1512 → 0.1365 | 1.0084 → 0.9079 | 15.099 → 2.731 | 0 → 0 |
| macOS 26 | GIF | 0.1936 → 0.2328 | 1.4773 → 1.7848 | 21.444 → 2.082 | 1 → 0 |
| macOS 26 | WebP | 0.1715 → 0.1847 | 1.6627 → 1.3867 | 2.901 → 2.165 | 0 → 0 |
| macOS 26 | APNG | 0.2604 → 0.1791 | 1.5790 → 1.9628 | 6.817 → 3.479 | 0 → 0 |

## Public GIF timing sample

The [paired run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52976724199) used 24 distinct public animations selected at equal intervals from the 681 GIFs in the replay corpus. The [driver](../tools/stage74_gif.py) checks each original against its archived byte length and SHA-256. The [C++ worker](../tools/stage74_gif.cpp) reads and verifies every decoded frame and the native 256 px thumbnail. The timer excludes I/O and fingerprinting. Each build warms up once and then takes eight measurements in counterbalanced order. The table reports geometric means of file medians in milliseconds. Cycle time includes preparation and all advances, with no scheduled delays or display time. The [individual samples](stage76-original-timing.json) contain no images.

| Host | Workload | 1.7.0 ms | 1.7.1 ms | Time change | Files faster |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | Thumbnail | 0.2635 | 0.2527 | -4.11% | 14/24 |
| macOS 15 | Preparation | 2.2695 | 2.2925 | +1.01% | 11/24 |
| macOS 15 | Full cycle | 5.0728 | 5.0669 | -0.12% | 9/24 |
| macOS 26 | Thumbnail | 0.2142 | 0.2143 | +0.05% | 13/24 |
| macOS 26 | Preparation | 1.8523 | 1.8731 | +1.12% | 10/24 |
| macOS 26 | Full cycle | 4.3427 | 4.3588 | +0.37% | 11/24 |

## [Three-version animation queue test](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52976724266)

The [same presentation test](../tools/stage68_window.cpp) compiled against all three native macOS builds. It holds four frames, checks the outgoing frame before eviction, then verifies the last four after destroying the player. The 1.6.9 target predates the buffer recycler. The newer builds use it. Each version ran in twelve processes per host, alternating all six permutations twice. Each process warms up once and measures five complete 12-frame sequences. The median and nearest-rank p95 below use 60 measurements per version. Verification excludes no frames. Elapsed time includes player creation, advances, display surface creation and queue eviction, excluding fingerprint readback, scheduled delays and display refresh. Lower times are better. [Raw timings](stage76-window.json) include separate handoff costs.

| System | Workload | 1.6.9 ms | 1.7.0 ms | 1.7.1 ms | vs 1.6.9 | vs 1.7.0 |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15.8.3 | GIF median | 1.9445 | 1.3475 | 1.4153 | -27.22% | +5.03% |
| macOS 15.8.3 | GIF p95 | 3.3032 | 1.9209 | 1.9533 | -40.86% | +1.69% |
| macOS 15.8.3 | WebP median | 10.6941 | 6.5140 | 7.0386 | -34.18% | +8.05% |
| macOS 15.8.3 | WebP p95 | 14.8152 | 7.5358 | 9.4440 | -36.25% | +25.32% |
| macOS 15.8.3 | APNG median | 21.8964 | 18.4856 | 17.9040 | -18.23% | -3.15% |
| macOS 15.8.3 | APNG p95 | 26.0402 | 26.5953 | 23.9686 | -7.96% | -9.88% |
| macOS 26.7.3 | GIF median | 1.7196 | 1.1237 | 1.0876 | -36.75% | -3.21% |
| macOS 26.7.3 | GIF p95 | 2.6626 | 1.8701 | 2.3206 | -12.84% | +24.09% |
| macOS 26.7.3 | WebP median | 6.9607 | 6.5144 | 6.8605 | -1.44% | +5.31% |
| macOS 26.7.3 | WebP p95 | 9.4269 | 8.7239 | 11.1348 | +18.12% | +27.64% |
| macOS 26.7.3 | APNG median | 22.7603 | 22.6330 | 22.4653 | -1.30% | -0.74% |
| macOS 26.7.3 | APNG p95 | 34.3709 | 28.6481 | 27.9372 | -18.72% | -2.48% |

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage76-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52982396570) | GIF | 1.772 → 1.772 (-0.0%) | 2.090 → 2.210 (+5.7%) | 0.030 → 0.029 (-1.5%) | 3 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52982396570) | WebP | 9.405 → 8.772 (-6.7%) | 14.871 → 10.961 (-26.3%) | 5.806 → 5.032 (-13.3%) | 3 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52982396570) | APNG | 22.265 → 22.095 (-0.8%) | 26.789 → 26.168 (-2.3%) | 4.859 → 4.719 (-2.9%) | 4 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52982396496) | GIF | 1.029 → 1.021 (-0.8%) | 2.039 → 1.893 (-7.2%) | 0.044 → 0.044 (-1.1%) | 5 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52982396496) | WebP | 7.015 → 6.709 (-4.4%) | 9.113 → 8.048 (-11.7%) | 3.838 → 3.553 (-7.4%) | 6 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52982396496) | APNG | 20.926 → 22.722 (+8.6%) | 32.614 → 30.589 (-6.2%) | 3.425 → 3.626 (+5.9%) | 4 |

## Paired frame handoff on macOS 15

The [macOS 15.8.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52982396570) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 34.347 → 32.243 (-6.1%) | 40.060 → 43.970 (+9.8%) | 4 |
| PNG 12 MP | 36.887 → 37.388 (+1.4%) | 44.652 → 50.043 (+12.1%) | 4 |
| WebP 12 MP | 74.502 → 77.939 (+4.6%) | 95.901 → 94.177 (-1.8%) | 3 |
| GIF | 1.719 → 1.762 (+2.5%) | 2.474 → 2.519 (+1.8%) | 2 |
| Animated WebP | 12.688 → 12.889 (+1.6%) | 16.622 → 15.299 (-8.0%) | 4 |
| APNG | 26.665 → 26.610 (-0.2%) | 32.621 → 35.284 (+8.2%) | 7 |
| GIF decoder | 1.215 → 1.241 (+2.2%) | 1.729 → 1.540 (-10.9%) | 3 |
| WebP animation decoder | 7.897 → 7.722 (-2.2%) | 9.436 → 10.148 (+7.5%) | 6 |
| APNG decoder | 22.630 → 21.502 (-5.0%) | 30.645 → 25.313 (-17.4%) | 7 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 1.696 → 1.741 (+2.6%) | 0.000 → 0.000 (+15.3%) | 0.022 → 0.022 (-0.2%) |
| Animated WebP | 3.581 → 3.359 (-6.2%) | 0.004 → 0.004 (+6.7%) | 8.804 → 9.369 (+6.4%) |
| APNG | 18.181 → 18.002 (-1.0%) | 0.003 → 0.003 (-25.3%) | 8.271 → 7.880 (-4.7%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Paired frame handoff on macOS 26

The [macOS 26.7.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52982396496) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 34.183 → 37.345 (+9.3%) | 62.914 → 51.517 (-18.1%) | 4 |
| PNG 12 MP | 38.139 → 41.807 (+9.6%) | 44.746 → 49.230 (+10.0%) | 2 |
| WebP 12 MP | 83.297 → 78.709 (-5.5%) | 108.459 → 109.947 (+1.4%) | 5 |
| GIF | 1.090 → 1.085 (-0.5%) | 1.998 → 2.108 (+5.5%) | 4 |
| Animated WebP | 8.216 → 9.356 (+13.9%) | 11.268 → 15.370 (+36.4%) | 4 |
| APNG | 24.384 → 23.955 (-1.8%) | 29.776 → 36.684 (+23.2%) | 4 |
| GIF decoder | 1.175 → 1.135 (-3.4%) | 2.670 → 1.909 (-28.5%) | 5 |
| WebP animation decoder | 4.894 → 5.241 (+7.1%) | 6.889 → 9.459 (+37.3%) | 4 |
| APNG decoder | 21.673 → 20.650 (-4.7%) | 29.233 → 39.960 (+36.7%) | 4 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 1.065 → 1.061 (-0.4%) | 0.001 → 0.000 (-8.3%) | 0.035 → 0.029 (-18.1%) |
| Animated WebP | 3.224 → 3.529 (+9.5%) | 0.004 → 0.005 (+6.3%) | 4.846 → 5.689 (+17.4%) |
| APNG | 18.806 → 18.679 (-0.7%) | 0.003 → 0.003 (+8.4%) | 4.921 → 4.767 (-3.1%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Frame preparation without display surfaces

Median time for preparation and advancement in ms over 36 sequences per version. Fingerprints agree across the two builds.

| System | GIF | WebP | APNG |
| --- | ---: | ---: | ---: |
| macos-15 | 1.2168 → 1.3972 (+14.83%) | 3.1728 → 3.3994 (+7.14%) | 13.5593 → 13.9876 (+3.16%) |
| macos-26 | 1.1665 → 1.0077 (-13.62%) | 4.5371 → 4.0654 (-10.40%) | 22.1610 → 21.1310 (-4.65%) |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.7.0 and B is 1.7.1. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage76-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52982396570)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 15.473 → 14.613 (-5.6%) | 14.292 → 14.584 (+2.0%) | 16.197 → 17.301 (+6.8%) | 2 |
| PNG | 32.688 → 30.037 (-8.1%) | 32.443 → 30.103 (-7.2%) | 34.996 → 33.656 (-3.8%) | 7 |
| WebP | 76.687 → 73.638 (-4.0%) | 70.976 → 70.346 (-0.9%) | 80.458 → 78.368 (-2.6%) | 5 |
| HEIC | 63.137 → 61.841 (-2.1%) | 64.154 → 63.670 (-0.8%) | 71.421 → 69.202 (-3.1%) | 5 |
| AVIF | 84.741 → 81.194 (-4.2%) | 82.959 → 80.038 (-3.5%) | 91.510 → 85.731 (-6.3%) | 6 |
| JPEG XL | 20.098 → 16.322 (-18.8%) | 19.458 → 15.951 (-18.0%) | 26.605 → 23.856 (-10.3%) | 7 |
| GIF | 0.216 → 0.214 (-0.7%) | 0.087 → 0.085 (-3.1%) | 0.117 → 0.124 (+5.5%) | 5 |
| Animated WebP | 1.976 → 1.875 (-5.1%) | 1.753 → 1.748 (-0.3%) | 2.326 → 2.529 (+8.7%) | 5 |
| APNG | 4.148 → 4.401 (+6.1%) | 4.092 → 4.414 (+7.9%) | 4.394 → 4.937 (+12.3%) | 1 |
| BMP | 3.184 → 3.384 (+6.3%) | 2.874 → 3.012 (+4.8%) | 3.315 → 4.157 (+25.4%) | 3 |
| **Geometric mean** | 10.891 → 10.471 (-3.9%) | 9.523 → 9.318 (-2.2%) | 11.216 → 11.528 (+2.8%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52982396496)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 15.565 → 15.515 (-0.3%) | 15.794 → 15.603 (-1.2%) | 20.345 → 22.987 (+13.0%) | 5 |
| PNG | 37.442 → 34.445 (-8.0%) | 36.229 → 33.803 (-6.7%) | 54.583 → 58.879 (+7.9%) | 6 |
| WebP | 86.833 → 89.070 (+2.6%) | 77.047 → 79.038 (+2.6%) | 99.256 → 105.600 (+6.4%) | 3 |
| HEIC | 70.224 → 74.143 (+5.6%) | 60.209 → 55.213 (-8.3%) | 91.933 → 83.091 (-9.6%) | 6 |
| AVIF | 96.239 → 88.074 (-8.5%) | 85.333 → 83.517 (-2.1%) | 118.076 → 97.456 (-17.5%) | 4 |
| JPEG XL | 22.139 → 23.341 (+5.4%) | 20.364 → 23.322 (+14.5%) | 27.937 → 28.153 (+0.8%) | 0 |
| GIF | 0.189 → 0.214 (+12.8%) | 0.103 → 0.097 (-5.4%) | 0.274 → 0.257 (-6.1%) | 5 |
| Animated WebP | 1.839 → 2.021 (+9.9%) | 1.685 → 1.537 (-8.8%) | 2.161 → 3.511 (+62.4%) | 5 |
| APNG | 4.493 → 4.724 (+5.2%) | 4.402 → 4.294 (-2.4%) | 7.090 → 9.397 (+32.5%) | 3 |
| BMP | 4.240 → 4.757 (+12.2%) | 4.100 → 4.713 (+14.9%) | 7.117 → 8.473 (+19.1%) | 2 |
| **Geometric mean** | 11.752 → 12.155 (+3.4%) | 10.375 → 10.311 (-0.6%) | 15.846 → 17.255 (+8.9%) | |

## Viewer launch and focused timing

The [launch test](../tools/stage25_startup.py) opens the same generated 1920 × 1080 BMP in a fresh viewer process each time. Each job records the first launch of 1.7.0 and 1.7.1, then alternates them in five blocks of old, new, new, old. Windows measures the time to the window title containing the file name. The macOS measurement includes the full application self-test and exit. These are different operations. Compare versions only within a row. The first invocation can benefit from filesystem caching and is a single observation. [All launches](stage76-startup.json) are in milliseconds.

| Host | First, ms | Subsequent median, ms | Subsequent maximum, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 63.59 → 56.33 (-11.41%) | 61.44 → 59.92 (-2.47%) | 65.52 → 77.97 (+18.99%) |
| Windows ARM64 | 68.85 → 62.59 (-9.09%) | 54.02 → 55.29 (+2.35%) | 58.07 → 57.28 (-1.35%) |
| macOS 15 arm64 | 569.02 → 271.52 (-52.28%) | 150.33 → 125.30 (-16.65%) | 189.98 → 178.29 (-6.15%) |
| macOS 26 arm64 | 1527.42 → 682.93 (-55.29%) | 812.07 → 636.15 (-21.66%) | 952.56 → 924.97 (-2.90%) |

The [focused decoder test](../tests/stage33_focus.cpp) ran twice per build. Each entry is the mean of the two process medians in milliseconds. Each workload produced one fingerprint across versions and architectures. [Inputs and fingerprints](stage76-repeat.json) accompany the table.

| Host | PNG thumbnail | HEIC thumbnail | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 47.127 → 47.673 (+1.16%) | 114.644 → 100.120 (-12.67%) | 3.102 → 2.938 (-5.27%) | 14.961 → 13.779 (-7.90%) | 25.053 → 24.847 (-0.82%) |
| Windows ARM64 | 63.608 → 63.668 (+0.10%) | 103.120 → 99.817 (-3.20%) | 1.621 → 1.663 (+2.60%) | 5.187 → 5.627 (+8.50%) | 24.571 → 25.051 (+1.95%) |
| macOS 15 arm64 | 30.202 → 30.408 (+0.68%) | 63.881 → 60.940 (-4.60%) | 0.884 → 0.832 (-5.86%) | 6.112 → 6.668 (+9.09%) | 22.876 → 16.887 (-26.18%) |
| macOS 26 arm64 | 40.758 → 33.786 (-17.11%) | 68.448 → 54.974 (-19.68%) | 0.919 → 0.974 (+6.01%) | 5.246 → 5.028 (-4.16%) | 21.341 → 21.480 (+0.66%) |

## Additional paired measurements

The [repeat experiment](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52976724185) used separate macOS 15, macOS 26 and Windows x64 hosts. It ran the new version first, then the previous version twice and the new version again. The next four processes reversed this order. The original qualification results above remain in the report.

### CPV-2 Standard on macOS 15.8.3 · Apple M1 (Virtual)

Mean group scores over four processes per version. Higher is better.

| Group | 1.7.0 | 1.7.1 | Change |
| --- | ---: | ---: | ---: |
| Photo | 31919.8 | 29577.7 | -7.34% |
| Thumbnail | 44895.1 | 45987.5 | +2.43% |
| Animation | 145217.5 | 153913.3 | +5.99% |
| Overall | 38398.3 | 36435.2 | -5.11% |

The ten-format thumbnail test on this host used the original ABBA BAAB order twice with matching pixel checks. The geometric means were 14.250 → 14.565 ms (+2.21%) on first decode, 12.794 → 13.045 ms (+1.96%) on warm decodes and 20.184 → 21.200 ms (+5.04%) for warm p95.
### CPV-2 Standard on macOS 26.7.3 · Apple M1 (Virtual)

Mean group scores over four processes per version. Higher is better.

| Group | 1.7.0 | 1.7.1 | Change |
| --- | ---: | ---: | ---: |
| Photo | 45917.3 | 40864.3 | -11.00% |
| Thumbnail | 50102.4 | 51688.1 | +3.17% |
| Animation | 208850.0 | 230723.1 | +10.47% |
| Overall | 53626.8 | 49531.7 | -7.64% |

The ten-format thumbnail test on this host used the original ABBA BAAB order twice with matching pixel checks. The geometric means were 13.234 → 12.389 ms (-6.39%) on first decode, 11.944 → 11.633 ms (-2.61%) on warm decodes and 17.585 → 18.871 ms (+7.32%) for warm p95.

### Focused Windows x64 (AMD64) measurements

The [native probe](../tests/stage33_focus.cpp) uses the same generated inputs and decoder as CPV-2. Two blocks of eight processes give eight process medians per version. Each process checks the warm-up fingerprint and nine timed decodes per case. The table shows the median of those process medians in milliseconds. Lower is better.

| Case | 1.7.0 | 1.7.1 | Time change | Faster pairs out of 8 |
| --- | ---: | ---: | ---: | ---: |
| PNG thumbnail | 33.3023 | 33.7371 | +1.31% | 0 |
| HEIC thumbnail | 77.2852 | 69.8998 | -9.56% | 8 |
| GIF | 1.3977 | 1.4540 | +4.03% | 6 |
| Animated WebP | 6.7967 | 7.1090 | +4.60% | 1 |
| APNG | 16.7851 | 16.8917 | +0.64% | 3 |

[Individual timings, scores and fingerprints](stage76-repeat.json) are available for these additional comparisons. Host scheduling and changing CPU load can still affect short measurements.

## Alternating versions per input

The [short-interval comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52976724271) reduces the influence of host load on the comparison. The [native worker](../tools/stage70_interleave.cpp) links separately to each version. The [driver](../tools/stage70_interleave.py) verifies the generated input length and fingerprint before timing. Each process stays alive and decodes twice for warm-up. The driver then collects eight blocks of AB BA BA AB, with A for 1.7.0 and B for 1.7.1. Only one decode runs at a time. It checks every output fingerprint, including warm-up and the complete 12-frame sequence for animations. This experiment measures warmed decoder latency, excluding process launch, generation, interprocess communication, fingerprinting, screen refresh and file I/O.

The first two columns of timings show the median of 32 observations per version. The next column shows the median of the 32 individual relative changes in time. These statistics need not give the same percentage. Lower is better. The final column counts pairs where 1.7.1 finished sooner. [Individual pairs](stage76-alternating.json) are in milliseconds, always ordered by version.

### Windows x64 (AMD64)

| Decoder | 1.7.0 median, ms | 1.7.1 median, ms | Paired change | p95, ms | Faster pairs out of 32 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF animation | 1.3541 | 1.3647 | -0.52% | 1.479 → 1.454 | 17 |
| Animated WebP animation | 6.8834 | 7.0666 | +2.50% | 7.959 → 8.993 | 5 |
| APNG animation | 17.2626 | 17.0863 | -1.03% | 21.475 → 19.321 | 25 |

The geometric mean of the per-format median times changed as follows for animations 5.439 → 5.482 ms (+0.80%).

### macOS 15 arm64

| Decoder | 1.7.0 median, ms | 1.7.1 median, ms | Paired change | p95, ms | Faster pairs out of 32 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF animation | 1.6374 | 1.4568 | +1.08% | 2.508 → 2.904 | 15 |
| Animated WebP animation | 8.1615 | 7.8536 | -0.40% | 15.209 → 16.062 | 18 |
| APNG animation | 23.5930 | 22.9283 | -0.88% | 31.108 → 28.997 | 17 |
| JPEG 12 MP | 37.2839 | 42.8222 | +4.75% | 88.722 → 67.943 | 12 |
| PNG 12 MP | 39.9333 | 41.2533 | +3.86% | 53.111 → 50.820 | 14 |
| WebP 12 MP | 91.2188 | 98.9515 | +3.88% | 114.224 → 122.774 | 12 |
| JPEG 256 px | 20.1227 | 19.4671 | -2.39% | 30.781 → 31.622 | 19 |
| PNG 256 px | 38.5536 | 41.1928 | +14.22% | 56.588 → 65.053 | 13 |
| WebP 256 px | 103.2132 | 98.5097 | -2.85% | 121.937 → 118.576 | 19 |
| HEIC 256 px | 106.4470 | 102.1606 | -2.79% | 135.637 → 139.747 | 21 |
| AVIF 256 px | 118.2283 | 113.9188 | -5.79% | 157.886 → 145.735 | 21 |
| JPEG XL 256 px | 32.9213 | 27.1364 | -17.88% | 41.085 → 54.624 | 22 |
| GIF 256 px | 0.0894 | 0.0912 | +2.28% | 0.388 → 0.413 | 11 |
| Animated WebP 256 px | 3.2339 | 2.6699 | -10.01% | 4.699 → 4.702 | 24 |
| APNG 256 px | 6.4813 | 6.5265 | -3.84% | 11.700 → 10.518 | 18 |
| BMP 256 px | 5.9943 | 6.1307 | +1.49% | 11.369 → 12.145 | 16 |

The geometric mean of the per-format median times changed as follows for animations 6.806 → 6.402 ms (-5.94%), photos 51.402 → 55.913 ms (+8.78%) and thumbnails 14.359 → 13.758 ms (-4.19%).

### macOS 26 arm64

| Decoder | 1.7.0 median, ms | 1.7.1 median, ms | Paired change | p95, ms | Faster pairs out of 32 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF animation | 0.9319 | 0.8929 | -2.01% | 1.516 → 1.926 | 20 |
| Animated WebP animation | 4.3501 | 4.3996 | -3.85% | 8.616 → 7.226 | 17 |
| APNG animation | 19.0856 | 19.1515 | -1.36% | 24.161 → 23.092 | 18 |
| JPEG 12 MP | 37.6385 | 37.3867 | +4.63% | 48.935 → 51.602 | 11 |
| PNG 12 MP | 46.1983 | 44.8334 | -3.55% | 62.205 → 58.589 | 19 |
| WebP 12 MP | 106.6898 | 109.4033 | +0.32% | 168.002 → 162.066 | 16 |
| JPEG 256 px | 24.6336 | 25.4042 | +0.48% | 39.682 → 38.862 | 15 |
| PNG 256 px | 49.6785 | 46.7003 | -1.20% | 78.798 → 61.726 | 17 |
| WebP 256 px | 88.7778 | 91.0118 | +2.56% | 113.524 → 130.626 | 13 |
| HEIC 256 px | 76.9906 | 76.6577 | +1.97% | 97.116 → 162.071 | 15 |
| AVIF 256 px | 100.6332 | 103.7485 | +3.34% | 133.271 → 144.443 | 13 |
| JPEG XL 256 px | 25.6047 | 24.1660 | -3.00% | 33.979 → 32.956 | 18 |
| GIF 256 px | 0.1032 | 0.1051 | -0.49% | 0.130 → 0.147 | 18 |
| Animated WebP 256 px | 1.7888 | 1.7114 | -1.79% | 5.844 → 2.918 | 17 |
| APNG 256 px | 5.2696 | 4.8422 | -11.10% | 8.316 → 7.848 | 23 |
| BMP 256 px | 5.2785 | 5.1398 | -4.59% | 9.654 → 8.405 | 18 |

The geometric mean of the per-format median times changed as follows for animations 4.261 → 4.222 ms (-0.93%), photos 57.033 → 56.813 ms (-0.39%) and thumbnails 12.717 → 12.496 ms (-1.74%).

## [Full cycle on four systems](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52976724255)

The [test driver](../tools/stage76_cycle.py) rebuilds the three archived versions on each runner using one toolchain. It runs all six permutations of the three releases, with a separate process per invocation. Each version appears six times and twice in each position. The tables compare arithmetic means. The CPV-2 Standard scores measure throughput, where higher is better. Peak memory is the per-process high-water mark during this test. It includes benchmark generation. File sizes cover the viewer executable and the bundled thumbnail binary separately. They exclude the installer and debug symbols. Lower memory use and smaller files are better.

The [per-process data](stage76-cycle.csv) and [per-input medians and tails](stage76-cycle-cases.csv) cover every measured input. The separate two-version experiment uses different machines and a different order. Its percentages need not agree with these.

| Host | Metric | 1.6.9 | 1.7.0 | 1.7.1 | vs 1.6.9 | vs 1.7.0 |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | Photo | 15495.7 | 15530.0 | 15448.5 | -0.30% | -0.52% |
| Windows x64 (AMD64) | Thumbnail | 27523.0 | 27903.6 | 29601.3 | +7.55% | +6.08% |
| Windows x64 (AMD64) | Animation | 94869.8 | 91760.2 | 95169.4 | +0.32% | +3.72% |
| Windows x64 (AMD64) | Overall | 19667.2 | 19665.2 | 19772.6 | +0.54% | +0.55% |
| Windows x64 (AMD64) | Peak memory, MiB | 538.4 | 538.3 | 538.2 | -0.03% | -0.01% |
| Windows x64 (AMD64) | Viewer, MiB | 7.160 | 7.090 | 7.137 | -0.33% | +0.65% |
| Windows x64 (AMD64) | Thumbnail binary, MiB | 5.086 | 5.046 | 5.092 | +0.12% | +0.92% |
| Windows ARM64 | Photo | 28503.0 | 28562.6 | 28398.3 | -0.37% | -0.58% |
| Windows ARM64 | Thumbnail | 38530.7 | 38213.5 | 38976.6 | +1.16% | +2.00% |
| Windows ARM64 | Animation | 201865.9 | 197061.6 | 185912.4 | -7.90% | -5.66% |
| Windows ARM64 | Overall | 35726.2 | 35670.9 | 35370.7 | -1.00% | -0.84% |
| Windows ARM64 | Peak memory, MiB | 544.5 | 545.3 | 544.0 | -0.09% | -0.25% |
| Windows ARM64 | Viewer, MiB | 6.830 | 6.780 | 6.825 | -0.07% | +0.66% |
| Windows ARM64 | Thumbnail binary, MiB | 4.735 | 4.709 | 4.755 | +0.42% | +0.97% |
| macOS 15 arm64 | Photo | 36402.9 | 35291.4 | 35161.4 | -3.41% | -0.37% |
| macOS 15 arm64 | Thumbnail | 49748.1 | 51339.8 | 54067.1 | +8.68% | +5.31% |
| macOS 15 arm64 | Animation | 180590.1 | 170164.6 | 188151.5 | +4.19% | +10.57% |
| macOS 15 arm64 | Overall | 44007.4 | 42863.2 | 43368.8 | -1.45% | +1.18% |
| macOS 15 arm64 | Peak memory, MiB | 815.6 | 806.5 | 797.8 | -2.18% | -1.08% |
| macOS 15 arm64 | Viewer, MiB | 6.347 | 6.122 | 6.165 | -2.86% | +0.71% |
| macOS 15 arm64 | Thumbnail binary, MiB | 5.657 | 5.354 | 5.414 | -4.30% | +1.11% |
| macOS 26 arm64 | Photo | 52240.5 | 42014.9 | 46611.7 | -10.77% | +10.94% |
| macOS 26 arm64 | Thumbnail | 60865.1 | 51106.9 | 56576.8 | -7.05% | +10.70% |
| macOS 26 arm64 | Animation | 256058.3 | 204311.9 | 231264.7 | -9.68% | +13.19% |
| macOS 26 arm64 | Overall | 62113.5 | 50052.4 | 55576.0 | -10.53% | +11.04% |
| macOS 26 arm64 | Peak memory, MiB | 902.4 | 902.6 | 904.0 | +0.18% | +0.16% |
| macOS 26 arm64 | Viewer, MiB | 6.546 | 6.299 | 6.343 | -3.10% | +0.69% |
| macOS 26 arm64 | Thumbnail binary, MiB | 5.833 | 5.528 | 5.572 | -4.48% | +0.79% |

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.7.1) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52993768936)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.7.0 and skipped the update from 1.7.1.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.7.1-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.1/ClassicPhotoViewer-1.7.1-Windows-ARM64-source.zip) | 1938271 | `d09f90f545bb9a6d92567e999da0ca20ecc322cbfd32a47b5ebb0ddcd0d858e0` |
| [ClassicPhotoViewer-1.7.1-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.1/ClassicPhotoViewer-1.7.1-Windows-x64-AMD64-source.zip) | 1939917 | `06c70374883415a3191c8b4a3d483e7fc8cb7970e3dc2bae2108d48cc9273712` |
| [ClassicPhotoViewer-1.7.1-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.1/ClassicPhotoViewer-1.7.1-macOS-Apple-silicon-arm64-source.zip) | 1793437 | `2cba732d9f403409dd02548288d49d7fa81d77e05abb8ab872807edd5be79a0e` |
| [ClassicPhotoViewer-1.7.1-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.1/ClassicPhotoViewer-1.7.1-macOS-Apple-silicon-arm64.pkg) | 6192545 | `dd68f85eda6d412068f50456834e13ba915a66fe55c6ee715f919a65e9aa64d0` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.1/ClassicPhotoViewerSetup-arm64.exe) | 13646848 | `45241027095a826a3fff686cc7ddbe26afb2347929a65bbcd987dcf92c437eab` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.1/ClassicPhotoViewerSetup.exe) | 14341120 | `a981a2d63bf4fc626a3bbe31126fe27af944540066e9e838c447ea21384878b4` |
