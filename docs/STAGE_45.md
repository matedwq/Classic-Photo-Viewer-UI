# Stage 45 · Classic Photo Viewer UI 1.4.0

Windows x64 (AMD64), Windows ARM64 and macOS on Apple silicon (arm64). [Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.4.0) · [Plan](ROADMAP_AFTER_1.3.0.md#45--performance-and-benchmarking) · [Source builds](RELEASE_1.4.0_README.md)

CPV-3 adds ten opt-in workloads and preserves CPV-2 as the default. The first-open test across 15 photos took 3.99% less time on macOS 26 and 4.61% less on macOS 15. The 12-frame GIF took 30.5% and 28.5% less time to decode, respectively. These figures exclude drawing. In a separate macOS 26 test preparing all twelve frames for display took 49.6% less time. Playback delays are unchanged.

In a fresh-process AppKit test the sum of 15 median times from an open request to first display fell by 5.33% on macOS 26 and 4.19% on macOS 15. This includes a large improvement for the 24 MP lossless JPEG XL case. Individual results vary. For example, a baseline 12 MP JPEG on macOS 15 took 125.06 → 150.85 ms, and a separate short run with six photos on macOS 26 took 4.89% longer overall. Repeated 256 px PNG thumbnail times also increased on both Mac hosts.

* [Benchmark controls and scoring](#benchmark) · [CPV-3 scores](#first-cpv-3-reference-runs) · [Implementation](#implementation-and-limits)
* [Compared with 1.3.9](#performance-summary) · [Compared with 1.3.0](#progress-against-the-130-roadmap) · [Windows and Mac binary sizes](#binary-sizes)
* [First display](#time-to-first-display-across-all-15-still-images) · [File reads and decoding](#opening-files-on-apple-silicon) · [GIF display preparation](#apple-silicon-gif-display-preparation)
* [Regression and packaging](#release-qualification) · [Unchanged failures](#unchanged-rejections-by-manifest-line) · [Per-case measurements](#per-case-results)

## Benchmark

Open Benchmark with F9 or ⌘B. Each new window starts on **CPV-2**. The suite selector, mode, thread policy and SIMD policy are independent. Changing suites clears results, comparison state and workload selection. A running job locks the suite. Close cancels the job. An older callback cannot publish into a reopened window on Mac.

* CPV-2 keeps the original 18 generated streams, 28 timed results, input and pixel fingerprints, reference data, scheduling, weights, units and schema 2. It is the common basis for comparisons with 1.3.9.
* **CPV-3** uses the [CPV-3.0-10 profile](../src/benchmark_v3.hpp), schema 3 and a separate set of ten measurements. Run creates the selected inputs in RAM using the project’s [C++ generators](../src/benchmark_v3.cpp). No photo pack, network service, temporary image files or system codecs are involved. Opening a file or the benchmark window, choosing another suite and generating shell thumbnails never start the generators.
* Compressed length and stream fingerprints must match before measurement. A warm-up and each timed decode must match the frozen pixel fingerprints. Preparation and validation are outside the timed operation. Standard uses five samples per worker. Extended uses 21. Custom allows a subset. Stress repeats until the selected duration and has no Overall. Multi processes independent images with bounded concurrency and serial inner decoding. Auto uses the viewer’s decode policy.
* Throughput counts output pixels. For thumbnails this means the resized image. Animation counts all displayed pixels across the sequence. First image measures dispatch and display decoding of an in-memory JPEG. Navigation decodes three compressed images in order 0, 1, 2, 1, 0, 2 while retaining the previous surface until replacement. The navigation unit is milliseconds per transition. A lower latency is better. Process launch, directory selection, file-backed opening and presentation are measured separately below.
* Peak memory is a high-water measurement of the process in MiB, including preparation. It has no score weight. Encoded inputs belong to one invocation and are released on completion, cancellation or failure. The viewer retains the report, including machine and timing data.
* Overall is 10,000 times the weighted geometric mean of throughput divided by reference throughput, or reference time divided by observed time for latency. An Overall requires the complete set. The [reference tool](../tools/stage45_reference.cpp) used the median of seven warm measurements with the 1.3.9 native libraries on Linux AMD64. These reference numbers set a scale. They are independent from CPV-2 and never recalibrated at startup.

| CPV-3 workload | Unit | Weight | Reference ms |
| --- | --- | ---: | ---: |
| JPEG progressive, 4000 × 3000 | Gpix/s | 10% | 189.902 |
| WebP lossless, 2000 × 2000 | Gpix/s | 10% | 17.024 |
| PNG RGBA, 256 px | Mpix/s | 8% | 66.1435 |
| HEIC, 256 px | Mpix/s | 7% | 142.475 |
| GIF, twelve 800 × 600 frames | Gpix/s | 15% | 3.6024 |
| RLE Radiance HDR, 2048 × 1024 | Gpix/s | 10% | 6.37481 |
| Deflate DNG, 16-bit RGGB, 2048 × 1536 | Mpix/s | 10% | 99.0299 |
| SVGZ, 1200 rectangles, 1920 × 1080 | Mpix/s | 10% | 6.33903 |
| First JPEG, 2560 × 1440 | ms | 10% | 27.4019 |
| Folder step, 1600 × 1200 | ms | 10% | 12.6023 |

[Native tests](../tests/stage45_tests.cpp) exercise Auto and Scalar, the fixed 10,000-point reference, reversed latency scoring, missing and duplicate rows, cancellation, a custom batch, incompatible reports and text, CSV and JSON export. Windows controls are driven by a [separate test](../tests/p532_window.cpp). AppKit checks the selector, lock and reopening in the [bundle self-test](../ports/macos-arm64/main.cpp).

## First CPV-3 reference runs

Each row is the first Standard Auto run of the native regression test, with other tests and host services potentially competing for resources. Use this to check that the new suite works on each architecture. It is a separate scale from CPV-2. Peak memory is the process high-water reading in MiB. Feature strings reflect what the runner exposed to the viewer.

| Host | CPU | Features | Overall | Peak MiB |
| --- | --- | --- | ---: | ---: |
| Windows AMD64 | Intel(R) Xeon(R) Platinum 8370C CPU @ 2.80GHz | SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512 | 9,242 | 287.0 |
| Windows ARM64 | Cobalt 100 | NEON | 13,890 | 288.8 |
| macOS 26 arm64 | Apple M1 (Virtual) | NEON | 14,359 | 463.1 |
| macOS 15 arm64 | Apple M1 (Virtual) | NEON | 15,401 | 379.8 |
| Linux AMD64 | AMD EPYC 7763 64-Core Processor | SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 | 11,240 | 275.8 |
| Linux ARM64 | ARM64 | NEON | 18,250 | 274.5 |

## Implementation and limits

* During HEVC reconstruction a worker may copy a finished display line within its own strip only when the input luma line is equal and every contributing chroma row is identical. The test covers a change of interpolation phase. The scalar policy bypasses reuse. An in-place row move compacts conformance crops after checking the complete source. Pixel precision, colour mapping, geometry and thumbnail filters stay unchanged.
* For modular JPEG XL with a single zero or west predictor, the decoder skips neighbour construction and property evaluation. The implementation keeps entropy parsing, 64-bit arithmetic, 32-bit wrapping and the previous row’s first value for the west predictor. The scalar implementation remains available for byte-level comparison. The regression suite crosses 256-pixel group boundaries with a 513 × 259 image.
* GIF LZW copies phrases up to 32 bytes through bounded temporaries. ARM64 can broadcast repeated indices to eight BGRA pixels and validate alpha 64 bytes at a time with NEON. The original scalar paths remain available. Playback keeps the same frame durations, disposal semantics, loop counts and retained-frame policy.
* On Mac the viewer polls cancellation between large reads and checks request identity before and after surface preparation. A transparent cached image is premultiplied directly into its presentation buffer, avoiding a full straight-alpha copy and a second scan. The two-entry 64 MiB photo cache still checks the input bytes. This change does not accelerate every codec or bypass reading the file.
* Windows Release uses size-oriented compilation for the viewer UI, reporting, properties and update code and additional identical-code folding passes. The codec and timed benchmark translation units keep their speed settings. There is no executable packer, external codec, image quantisation or change of default resolution.
* The existing runtime ISA selection is retained. This stage uses ARM64 NEON for the new vector paths and the platform’s memory primitives for the cross-platform moves. It adds no mandatory x86 instruction extension. A separate AMD EPYC 9V74 run on Linux AMD64 exercised both suites in AVX2 and AVX-512 modes. All input and output checks passed in each mode. The runner feature strings and scalar comparisons below document the coverage actually achieved. A hosted ARM64 CPU does not validate every Snapdragon model. The virtual Apple M1 results do not predict every M-series machine.

## Performance summary

CPV-2 Standard with automatic scheduling and SIMD, in points. Higher is better. Each pair compares 1.3.9 with 1.4.0 on the same host. The table uses the arithmetic mean of every completed automatic run per version in this qualification. The Apple silicon row uses both orders on macOS 26. A second host running macOS 15 is reported separately. The tables below show the two orders separately. Hosted CPUs are shared. Treat small changes and differences between test orders with caution.

| Platform | Runs per version | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2 | 11,297.6 → 11,893.5 (+5.27%) | 14,450.9 → 14,418.3 (-0.23%) | 42,336.3 → 42,342.8 (+0.02%) | 13,214.4 → 13,766.3 (+4.18%) |
| Windows ARM64 | 2 | 18,412.7 → 19,216.6 (+4.37%) | 21,127.3 → 21,968.9 (+3.98%) | 85,923.5 → 97,171.9 (+13.09%) | 21,776.5 → 22,902.1 (+5.17%) |
| macOS Apple silicon (arm64) | 4 | 24,253.8 → 26,841.2 (+10.67%) | 32,224.8 → 33,356.2 (+3.51%) | 109,979.8 → 126,050.8 (+14.61%) | 29,003.0 → 31,977.0 (+10.25%) |

## Progress against the 1.3.0 roadmap

The [cycle comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52078272301) built the [original 1.3.0 test tree](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/11240dac7de50966b72931690c349ae4055dbf3b255443b48b7c9958a2eed068) and the qualified 1.4.0 revision on each host. Each build ran CPV-2 Standard Auto twice in old, new, new, old order. The table shows mean elapsed time across the per-run sums of the 15 photo and ten thumbnail medians, mean process peak and mean Overall. Lower time and memory are better. These in-memory tests provide a consistent comparison of decode workloads. They exclude filesystem, process startup and display. Runners differ from the 1.3.9 comparison, so compare within each row.

| Host | Photo ms | Thumbnails ms | Peak MiB | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 · AMD EPYC 7763 64-Core Processor | 5,487.8 → 3,829.0 (-30.23%) | 1,455.1 → 1,005.5 (-30.90%) | 584.2 → 584.2 (+0.00%) | 12,491.2 → 14,904.9 (+19.32%) |
| Windows ARM64 · Cobalt 100 | 3,699.7 → 2,583.3 (-30.17%) | 1,059.1 → 743.9 (-29.76%) | 576.6 → 576.8 (+0.05%) | 17,445.2 → 22,202.2 (+27.27%) |
| macOS 15 arm64 · Apple M1 (Virtual) | 3,453.5 → 2,394.9 (-30.65%) | 864.3 → 669.1 (-22.58%) | 1,129.0 → 1,136.4 (+0.66%) | 18,983.7 → 24,896.2 (+31.15%) |

The current [registry](../src/format_registry.hpp) has 240 extensions, up from 229, leaving ten to reach 250. An inventory of the [test manifests](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage45-1.4.0/tests) counts 12,875 distinct SHA-256 values with an HTTP or HTTPS source URL in the top-level JSONL files, and 451 distinct pairs of camera model and capture mode with both fields populated, ignoring case and surrounding spaces. This counts documented entries, including overlapping cohorts, unusual files and negative cases, once per digest or label pair. The inventory does not establish full sensor decoding on 1,000 combinations or coverage of 100,000 real files. The 2,736-file replay below is a separate regression set. It cannot establish 99.99% full decoding on an independent mainstream sample.

The photo decode totals fell by about 30% on all three hosts. Thumbnail totals fell by 22.58–30.90%, with only AMD64 reaching a 30% reduction. Process peaks were flat or slightly higher. The roadmap target of 20–30% lower peak memory remains open. The 1.4.0 C++ report reader reproduced all four scores for each of these twelve reports. CPV-3 rejected each one as incompatible.

## Selecting a neighbour in a large directory

The [selection probe](../tools/stage45_folder.cpp) walked a local directory containing 10,000 image names plus two deliberately ineligible entries. It checked both directions, wrap and the next prefetch candidate in 77 selections per process. File contents were not decoded. Each [runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52073217064) used the 1.3.9 and 1.4.0 headers in old, new, new, old order. Times below average the two process medians in milliseconds. Each process used seven new index instances and 70 subsequent steps. Windows caches a watched index. macOS enumerates again for each step. Neither selection algorithm changed, so these differences indicate measurement variability.

| Host | Initial selection, 1.3.9 → 1.4.0 | Subsequent, 1.3.9 → 1.4.0 |
| --- | ---: | ---: |
| Windows AMD64 | 2.34455 → 2.32850 | 0.00055 → 0.00060 |
| Windows ARM64 | 2.79720 → 2.86150 | 0.00095 → 0.00110 |
| macOS 26 arm64 | 17.83065 → 17.62970 | 18.58265 → 16.38315 |

## Time to first display across all 15 still images

The [test entry point](../tools/stage45_paint.cpp) invokes the original viewer’s AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The [test builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52076601404) use a disposable checkout. The release app contains no timing entry point. Each file runs in eight fresh processes, alternating old, new, new, old and the reverse. Each cell is the median of four timings in ms per build. Tests use the CPV-2 files on disk with filesystem caching. The first column starts at the C++ entry point, excluding earlier loader work. The second starts at the open request. Both stop when AppKit’s display call returns. Compositor and monitor latency are outside the measurement.

### Full set on macOS 26 arm64

| Input | Entry to display | Open request to display |
| --- | ---: | ---: |
| JPEG 12 MP baseline | 793.44 → 783.95 (-1.20%) | 312.06 → 278.19 (-10.85%) |
| JPEG 24 MP progressive | 967.54 → 973.66 (+0.63%) | 558.10 → 415.76 (-25.50%) |
| JPEG 48 MP baseline | 2113.29 → 1971.82 (-6.69%) | 638.92 → 697.14 (+9.11%) |
| PNG 4 MP RGB | 558.79 → 488.54 (-12.57%) | 109.66 → 103.06 (-6.03%) |
| PNG 12 MP RGBA | 773.44 → 669.40 (-13.45%) | 370.16 → 280.34 (-24.27%) |
| WebP 4 MP lossless | 635.32 → 589.51 (-7.21%) | 134.67 → 115.30 (-14.38%) |
| WebP 12 MP lossy | 884.35 → 820.78 (-7.19%) | 381.78 → 394.20 (+3.25%) |
| HEIC 12 MP 8-bit | 754.17 → 721.14 (-4.38%) | 409.22 → 359.56 (-12.14%) |
| HEIC 48 MP 10-bit | 3026.23 → 2978.62 (-1.57%) | 1489.35 → 1313.86 (-11.78%) |
| AVIF 4 MP 8-bit | 833.34 → 818.42 (-1.79%) | 443.43 → 442.86 (-0.13%) |
| AVIF 12 MP 10-bit | 1596.13 → 1771.08 (+10.96%) | 1216.74 → 1327.98 (+9.14%) |
| JPEG XL 12 MP lossy | 819.25 → 881.08 (+7.55%) | 439.96 → 490.46 (+11.48%) |
| JPEG XL 24 MP lossless | 1641.86 → 1238.24 (-24.58%) | 1076.15 → 783.95 (-27.15%) |
| GIF 800 x 600 | 569.93 → 625.13 (+9.68%) | 103.86 → 99.68 (-4.02%) |
| BMP 12 MP | 661.54 → 741.94 (+12.15%) | 197.78 → 194.97 (-1.42%) |
| BMP 48 MP | 1806.32 → 1744.72 (-3.41%) | 426.94 → 569.85 (+33.47%) |
| **Sum of 15 still-image medians** | 17865.03 → 17192.90 (-3.76%) | 8204.91 → 7767.46 (-5.33%) |

### Full set on macOS 15 arm64

| Input | Entry to display | Open request to display |
| --- | ---: | ---: |
| JPEG 12 MP baseline | 294.61 → 313.73 (+6.49%) | 125.06 → 150.85 (+20.63%) |
| JPEG 24 MP progressive | 360.72 → 405.03 (+12.28%) | 198.20 → 219.88 (+10.94%) |
| JPEG 48 MP baseline | 430.64 → 434.33 (+0.86%) | 278.38 → 291.89 (+4.85%) |
| PNG 4 MP RGB | 208.07 → 182.16 (-12.45%) | 44.81 → 43.49 (-2.96%) |
| PNG 12 MP RGBA | 305.35 → 256.17 (-16.11%) | 148.36 → 123.71 (-16.61%) |
| WebP 4 MP lossless | 228.20 → 190.71 (-16.43%) | 64.54 → 48.72 (-24.51%) |
| WebP 12 MP lossy | 388.84 → 383.05 (-1.49%) | 229.18 → 233.04 (+1.68%) |
| HEIC 12 MP 8-bit | 448.13 → 378.81 (-15.47%) | 256.52 → 235.33 (-8.26%) |
| HEIC 48 MP 10-bit | 959.48 → 938.20 (-2.22%) | 858.77 → 831.50 (-3.17%) |
| AVIF 4 MP 8-bit | 469.70 → 492.31 (+4.81%) | 320.53 → 348.09 (+8.60%) |
| AVIF 12 MP 10-bit | 1265.52 → 1240.76 (-1.96%) | 1089.75 → 1102.03 (+1.13%) |
| JPEG XL 12 MP lossy | 645.19 → 662.74 (+2.72%) | 437.79 → 434.69 (-0.71%) |
| JPEG XL 24 MP lossless | 897.22 → 674.80 (-24.79%) | 700.74 → 478.58 (-31.70%) |
| GIF 800 x 600 | 278.62 → 253.62 (-8.97%) | 65.84 → 57.38 (-12.85%) |
| BMP 12 MP | 294.08 → 283.20 (-3.70%) | 68.90 → 69.31 (+0.60%) |
| BMP 48 MP | 374.00 → 360.95 (-3.49%) | 160.63 → 162.04 (+0.88%) |
| **Sum of 15 still-image medians** | 7569.76 → 7196.94 (-4.93%) | 4982.16 → 4773.17 (-4.19%) |

## Initial AppKit display check on six still images

The [test entry point](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/35ce1006b85cd2b095b6e60c840b102bee645012994b4f9968bd36422ae64ee9/tools/stage45_paint.cpp) invokes the original viewer’s AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The [test builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52074875275) use a disposable checkout. The release app contains no timing entry point. Each file runs in eight fresh processes, alternating old, new, new, old and the reverse. Each cell is the median of four timings in ms per build. Tests use the CPV-2 files on disk with filesystem caching. The first column starts at the C++ entry point, excluding earlier loader work. The second starts at the open request. Both stop when AppKit’s display call returns. Compositor and monitor latency are outside the measurement.

### macOS 26 arm64

| Input | Entry to display | Open request to display |
| --- | ---: | ---: |
| JPEG 12 MP | 635.47 → 775.40 (+22.02%) | 266.46 → 247.58 (-7.09%) |
| PNG 12 MP RGBA | 697.42 → 699.10 (+0.24%) | 275.25 → 264.85 (-3.78%) |
| WebP 12 MP | 767.83 → 729.45 (-5.00%) | 363.33 → 403.41 (+11.03%) |
| HEIC 12 MP | 800.79 → 791.00 (-1.22%) | 376.74 → 369.02 (-2.05%) |
| AVIF 4 MP | 762.35 → 790.06 (+3.64%) | 402.68 → 408.84 (+1.53%) |
| JPEG XL 12 MP | 773.55 → 950.27 (+22.85%) | 418.95 → 512.66 (+22.37%) |
| GIF 800 × 600 | 379.09 → 448.55 (+18.32%) | 83.00 → 80.16 (-3.42%) |
| **Sum of six still-image medians** | 4437.40 → 4735.28 (+6.71%) | 2103.41 → 2206.34 (+4.89%) |

### macOS 15 arm64

| Input | Entry to display | Open request to display |
| --- | ---: | ---: |
| JPEG 12 MP | 285.88 → 293.15 (+2.54%) | 133.12 → 129.60 (-2.65%) |
| PNG 12 MP RGBA | 307.37 → 312.64 (+1.71%) | 148.40 → 145.04 (-2.27%) |
| WebP 12 MP | 382.79 → 378.21 (-1.20%) | 232.57 → 236.86 (+1.84%) |
| HEIC 12 MP | 379.43 → 348.42 (-8.17%) | 249.70 → 222.59 (-10.86%) |
| AVIF 4 MP | 400.93 → 431.90 (+7.73%) | 266.21 → 310.26 (+16.55%) |
| JPEG XL 12 MP | 455.03 → 433.27 (-4.78%) | 294.91 → 280.59 (-4.85%) |
| GIF 800 × 600 | 166.90 → 184.77 (+10.71%) | 39.12 → 46.67 (+19.28%) |
| **Sum of six still-image medians** | 2211.43 → 2197.59 (-0.63%) | 1324.90 → 1324.93 (+0.00%) |

### macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.3.9 → 1.4.0. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 26 | 2491.0 → 2391.5 (-3.99%) | 1191.2 → 893.8 (-24.97%) | 520.3 → 514.5 (-1.11%) | 2731.4 → 2665.4 (-2.41%) |
| macOS 15 | 2486.8 → 2372.3 (-4.61%) | 1321.1 → 1131.5 (-14.35%) | 601.7 → 553.8 (-7.95%) | 3077.3 → 2928.7 (-4.83%) |

### Files on Apple silicon

This table measures the file-backed thumbnail function used by Quick Look. The operating system file cache is warm and no Finder cache result is used. The 256 px columns average four per-run medians per version, split equally between forward and reverse order. The last column adds the five means at 96, 128, 256, 512 and 1,024 px. Times are milliseconds. A decrease means faster processing.

| Host | Source | 256 px, 1.3.9 | 256 px, 1.4.0 | Time change | Five sizes, 1.3.9 → 1.4.0 |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 26 | HEIC 12 MP | 96.97 | 90.44 | -6.7% | 531.30 → 447.43 (-15.8%) |
| macOS 26 | AVIF 4 MP | 121.07 | 118.72 | -1.9% | 586.27 → 595.22 (+1.5%) |
| macOS 26 | PNG 12 MP | 55.73 | 61.73 | +10.8% | 295.22 → 307.59 (+4.2%) |
| macOS 15 | HEIC 12 MP | 132.11 | 101.24 | -23.4% | 641.94 → 532.05 (-17.1%) |
| macOS 15 | AVIF 4 MP | 139.14 | 133.90 | -3.8% | 691.47 → 698.63 (+1.0%) |
| macOS 15 | PNG 12 MP | 58.24 | 60.99 | +4.7% | 291.60 → 298.14 (+2.2%) |

Sizes with higher mean latency in this run, including small differences within normal timing variation

* macOS 26 AVIF 4 MP — 128 px (+0.1%), 512 px (+8.3%), 1024 px (+2.0%).
* macOS 26 PNG 12 MP — 96 px (+12.8%), 128 px (+6.5%), 256 px (+10.8%).
* macOS 15 AVIF 4 MP — 96 px (+3.2%), 128 px (+8.3%).
* macOS 15 PNG 12 MP — 96 px (+4.6%), 128 px (+0.1%), 256 px (+4.7%), 1024 px (+1.9%).

These cases use generated images with fixed checksums. Results depend on image entropy, colour, scale and machine load. A warm request excludes launching Finder, loading the extension and fetching an image from cloud storage. CPV-2 exercises encoded data in memory. Both measurements are reported separately.

### Selected CPV-2 timings on Apple silicon

The table uses the mean of the reported per-run medians and p95 values for each CPV-2 case on Apple M1 (Virtual). Each version has 4 runs. A negative time change means less time. The two run orders and all other cases appear below.

| Input | 1.3.9 ms | 1.4.0 ms | Time change | p95 ms, 1.3.9 → 1.4.0 |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 56.51 | 48.25 | -14.6% | 69.77 → 52.63 |
| JPEG 24 MP progressive | 131.43 | 131.96 | +0.4% | 148.79 → 158.52 |
| JPEG 48 MP baseline | 117.96 | 101.81 | -13.7% | 141.19 → 114.22 |
| PNG 4 MP RGB | 6.24 | 6.40 | +2.7% | 8.71 → 7.06 |
| PNG 12 MP RGBA | 75.74 | 61.13 | -19.3% | 88.78 → 67.22 |
| WebP 4 MP lossless | 2.51 | 1.63 | -34.8% | 3.37 → 1.73 |
| WebP 12 MP lossy | 102.85 | 88.57 | -13.9% | 140.78 → 109.60 |
| JPEG 256 px | 18.12 | 17.51 | -3.4% | 20.71 → 22.92 |
| PNG 256 px | 56.18 | 56.99 | +1.5% | 61.75 → 59.90 |
| WebP 256 px | 97.80 | 92.10 | -5.8% | 115.02 → 102.26 |
| HEIC 256 px | 98.56 | 90.67 | -8.0% | 109.89 → 98.76 |
| AVIF 256 px | 125.54 | 136.28 | +8.6% | 144.97 → 145.64 |
| JPEG XL 256 px | 117.62 | 108.59 | -7.7% | 126.99 → 130.64 |
| GIF 256 px | 0.81 | 0.68 | -16.1% | 1.04 → 0.89 |
| Animated WebP 256 px | 3.78 | 3.62 | -4.3% | 5.02 → 4.23 |
| APNG 256 px | 5.58 | 5.77 | +3.4% | 6.26 → 7.52 |
| BMP 256 px | 4.19 | 3.82 | -8.9% | 4.42 → 4.05 |
| GIF 800 x 600 | 2.50 | 1.74 | -30.5% | 3.04 → 2.14 |
| Animated WebP 1080p | 14.63 | 13.89 | -5.0% | 18.21 → 16.09 |
| APNG 1080p | 27.50 | 27.90 | +1.4% | 34.80 → 30.67 |

### HEIC, AVIF and PNG thumbnails from files on Apple silicon

The 12 MP HEIC (8-bit), 4 MP AVIF (8-bit) and 12 MP PNG (RGBA) files went through the thumbnail function used by Quick Look. The table combines both run orders. Each cell shows milliseconds for 1.3.9 → 1.4.0 and the relative time change. The first request at each size runs in a process that has already opened the photo. The two right columns average the per-run medians and p95 values from nine additional requests at 256 px and five at each other size. All fifty thumbnail outputs from the ten-file test set matched byte for byte across versions in both orders.

| Format and edge | First request | Repeat median | Repeat p95 |
| --- | ---: | ---: | ---: |
| HEIC 96 px | 102.38 → 89.20 (-12.9%) | 103.97 → 83.98 (-19.2%) | 121.12 → 99.83 (-17.6%) |
| HEIC 128 px | 101.53 → 79.53 (-21.7%) | 115.79 → 85.14 (-26.5%) | 135.41 → 90.68 (-33.0%) |
| HEIC 256 px | 131.08 → 85.20 (-35.0%) | 96.97 → 90.44 (-6.7%) | 122.89 → 108.26 (-11.9%) |
| HEIC 512 px | 110.39 → 85.98 (-22.1%) | 110.37 → 92.27 (-16.4%) | 126.99 → 119.30 (-6.1%) |
| HEIC 1024 px | 109.31 → 85.20 (-22.1%) | 104.19 → 95.60 (-8.2%) | 118.73 → 109.76 (-7.6%) |
| AVIF 96 px | 115.35 → 125.54 (+8.8%) | 118.32 → 117.61 (-0.6%) | 121.59 → 130.40 (+7.2%) |
| AVIF 128 px | 118.35 → 118.92 (+0.5%) | 114.81 → 114.97 (+0.1%) | 135.63 → 123.86 (-8.7%) |
| AVIF 256 px | 128.78 → 121.55 (-5.6%) | 121.07 → 118.72 (-1.9%) | 149.70 → 140.17 (-6.4%) |
| AVIF 512 px | 114.22 → 124.36 (+8.9%) | 113.89 → 123.33 (+8.3%) | 119.80 → 130.89 (+9.3%) |
| AVIF 1024 px | 115.65 → 126.42 (+9.3%) | 118.18 → 120.59 (+2.0%) | 126.44 → 133.52 (+5.6%) |
| PNG 96 px | 55.21 → 62.90 (+13.9%) | 54.93 → 61.97 (+12.8%) | 58.21 → 68.94 (+18.4%) |
| PNG 128 px | 56.76 → 58.66 (+3.3%) | 56.53 → 60.21 (+6.5%) | 59.43 → 66.49 (+11.9%) |
| PNG 256 px | 55.34 → 68.44 (+23.7%) | 55.73 → 61.73 (+10.8%) | 63.49 → 73.58 (+15.9%) |
| PNG 512 px | 56.83 → 57.05 (+0.4%) | 61.89 → 61.80 (-0.1%) | 68.62 → 74.86 (+9.1%) |
| PNG 1024 px | 63.59 → 65.53 (+3.0%) | 66.14 → 61.88 (-6.4%) | 70.83 → 69.64 (-1.7%) |

## Opening files on Apple silicon

The 15 files contain the generated CPV-2 photo streams written to disk under extensionless names. The two orders each contribute two runs per version. Each run starts a separate process per input. The first open includes the file read and production Media constructor with an empty viewer cache. The filesystem cache stays enabled. Repeated opens can use the viewer cache. A repeat is the median of the next five opens. The test excludes executable launch, display conversion to Core Graphics and drawing. Full image dimensions and CRC32 agree on every open. Quick Look checks all output bytes independently.

Each input below shows the mean of four first opens and the mean of four repeat medians in milliseconds. The total is a sum across the 15 inputs. The total percentage compares the sums. Negative percentages mean less time.

| Input | First 1.3.9 | First 1.4.0 | Change | Repeat 1.3.9 | Repeat 1.4.0 | Change |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 60.367 | 86.082 | +42.597% | 0.347 | 0.357 | +2.997% |
| JPEG 24 MP progressive | 154.036 | 196.806 | +27.766% | 129.987 | 129.173 | -0.626% |
| JPEG 48 MP baseline | 111.743 | 113.817 | +1.855% | 84.098 | 91.717 | +9.059% |
| PNG 4 MP RGB | 19.642 | 13.668 | -30.417% | 0.105 | 0.080 | -23.827% |
| PNG 12 MP RGBA | 63.450 | 82.106 | +29.403% | 0.515 | 0.670 | +30.106% |
| WebP 4 MP lossless | 26.668 | 15.178 | -43.085% | 0.238 | 0.191 | -19.844% |
| WebP 12 MP lossy | 136.562 | 133.385 | -2.326% | 0.202 | 0.201 | -0.460% |
| HEIC 12 MP 8-bit | 158.179 | 111.746 | -29.355% | 0.108 | 0.118 | +8.519% |
| HEIC 48 MP 10-bit | 392.988 | 463.631 | +17.976% | 365.203 | 319.128 | -12.616% |
| AVIF 4 MP 8-bit | 140.304 | 131.569 | -6.226% | 0.069 | 0.097 | +40.765% |
| AVIF 12 MP 10-bit | 416.287 | 402.935 | -3.208% | 0.188 | 0.168 | -10.825% |
| JPEG XL 12 MP lossy | 130.051 | 136.974 | +5.323% | 0.140 | 0.144 | +2.925% |
| JPEG XL 24 MP lossless | 563.500 | 373.029 | -33.801% | 544.821 | 279.874 | -48.630% |
| BMP 12 MP | 24.969 | 30.864 | +23.606% | 14.048 | 14.245 | +1.401% |
| BMP 48 MP | 92.204 | 99.677 | +8.105% | 51.162 | 57.645 | +12.671% |
| **Total** | 2490.950 | 2391.464 | -3.994% | 1191.231 | 893.806 | -24.968% |

The following table keeps the four runs separate. Runs 1 and 2 put the new version first in the four-process comparison for each file. Runs 3 and 4 put the old version first. Each cell is a sum over the 15 inputs in milliseconds. The median gives the middle of the four run totals. Relative variation is the population standard deviation divided by the mean.

| Operation | Version | Run 1 | Run 2 | Run 3 | Run 4 | Median | Relative variation |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| First | 1.3.9 | 2348.85 | 2303.26 | 2855.20 | 2456.49 | 2402.67 | 8.73% |
| First | 1.4.0 | 2601.82 | 2174.49 | 2616.41 | 2173.13 | 2388.16 | 9.10% |
| Repeat | 1.3.9 | 1098.70 | 1298.29 | 1235.15 | 1132.78 | 1183.97 | 6.69% |
| Repeat | 1.4.0 | 932.03 | 914.97 | 888.63 | 839.59 | 901.80 | 3.91% |

## Release qualification

[Qualified revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/35ce1006b85cd2b095b6e60c840b102bee645012994b4f9968bd36422ae64ee9) · [Windows and portable regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52074875291) · [Apple silicon tests and package](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52074875297) · [Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52074875273)

The installer targets are Windows x64, Windows ARM64 and Apple silicon. The macOS 26 run uses the macOS 15 deployment target. All jobs built the same revision. Linux runs the portable regression suite on both CPU architectures. The last two columns show one synthetic 16,000 × 12,500 grayscale JPEG and a 1,027 × 513 corner region, timed separately in milliseconds. They measure a generated fixture in a test process, without disk I/O or window presentation.

| Platform | CTest passed | Failed | Skipped | Overview ms | Region ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 196 | 0 | 0 | 1104.17 | 2.84 |
| Windows ARM64 | 196 | 0 | 0 | 1286.32 | 1.98 |
| macOS Apple silicon (arm64) | 192 | 0 | 0 | 725.86 | 1.71 |
| Linux AMD64 | 190 | 0 | 0 | 1014.59 | 3.00 |
| Linux ARM64 | 190 | 0 | 0 | 855.93 | 1.77 |

The Windows checks exercise install and cleanup, update selection, viewer and diagnostic windows, report export, Explorer components and the benchmark UI. The Apple run checks the AppKit bundle, Quick Look extension, native architecture and package contents. A separate check matched all seven installed files against the qualified bundle by SHA-256. The viewer and Quick Look extension both report 1.4.0 and a minimum macOS version of 15.0. The three platform source builds exclude development fixtures. The release gate checks the tag's production files, the architecture and embedded Windows payloads, and the six uploaded digests. The macOS app carries an ad hoc signature. The package is unsigned and has no Apple notarisation. The Windows installers are unsigned. Hosted checks cannot cover every physical monitor, local policy or shell cache.

### Compatibility replay

The [compatibility corpus](../tests/compatibility_corpus.jsonl) covered 2,736 entries (2,736 distinct SHA-256 digests, 35.71 GB). All expected classifications matched. Both display and thumbnail succeeded for 2,718 entries. These include 25 partial images, 5 base results and 2 posters. The animation pass checked 12,123 frame records. These are compatibility outcomes. Pixel equivalence was tested separately.

The 18 remaining rejections are unchanged from 1.3.9. Five HEICs hit a container range, box size, item information, location or HEVC coefficient check. Nine JPEG XL files hit directory, prefix, split, brand, reference or size limits. Three GIFs and one APNG were rejected by their stream parsers. Some are negative fixtures. This is not an estimate of the share of valid photos that fail in everyday use.

| Group | Files | Image | Thumbnail | Partial | Base | Poster | Frames |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| animated-gif | 135 | 135 | 135 | 0 | 0 | 0 | 6125 |
| animated-webp | 108 | 108 | 108 | 0 | 0 | 0 | 5998 |
| apng | 100 | 99 | 99 | 18 | 0 | 2 | 0 |
| arw | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| avif | 100 | 100 | 100 | 0 | 1 | 0 | 0 |
| bigtiff | 120 | 120 | 120 | 0 | 0 | 0 | 0 |
| bmp | 100 | 100 | 100 | 5 | 0 | 0 | 0 |
| cr2 | 104 | 104 | 104 | 0 | 0 | 0 | 0 |
| cr3 | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| dng | 104 | 104 | 104 | 0 | 0 | 0 | 0 |
| gif | 100 | 97 | 97 | 0 | 0 | 0 | 0 |
| heic | 187 | 182 | 182 | 0 | 4 | 0 | 0 |
| jpg | 200 | 200 | 200 | 1 | 0 | 0 | 0 |
| jxl | 100 | 91 | 91 | 0 | 0 | 0 | 0 |
| nef | 104 | 104 | 104 | 0 | 0 | 0 | 0 |
| nrw | 174 | 174 | 174 | 0 | 0 | 0 | 0 |
| orf | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| pef | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| png | 100 | 100 | 100 | 1 | 0 | 0 | 0 |
| raf | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| rw2 | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| srw | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| tiff | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| webp | 100 | 100 | 100 | 0 | 0 | 0 | 0 |

Supplementary replays overlap with the main corpus. Counts are kept separate. The full corpus ran before and after the final JPEG XL optimisation. Both runs agreed for all entries. The GIF, WebP, JPEG, PNG and HEIF comparisons also used this stage’s new code before the last JPEG XL change. The final build repeated the JPEG XL comparisons and the 36-file mixed-format check.

* The Linux AMD64 comparison used both native builds on the same 200 JPEG, 100 PNG and 100 WebP files from the compatibility corpus. The output dimensions and 64-bit pixel fingerprints matched on all 400 full images and their 256-pixel thumbnails. Two damaged files (lines 1223 and 1480) used the production partial-image path in both versions. The same checks also matched for all 36 public HEIC, AVIF and JPEG XL inputs listed in the [stage 26 comparison](STAGE_26.md). The inputs were verified against their SHA-256 digests.
* A [dedicated run](../tools/stage42_replay.cpp) of the stage 45 HEIC, AVIF and PNG code used the same 187 HEIC, 100 AVIF and 100 PNG inputs as stage 44. Against saved 1.3.9 measurements, geometry and BGRA fingerprints matched for 1,910 stream thumbnails (382 inputs at five sizes) and all 379 successful direct decodes on Linux AMD64. The direct path excludes two HEIC base images and one partial PNG. The broader viewer replay above covers these fallback paths. Five HEIC cases remained unreadable.
* The dedicated comparison for all 100 JPEG XL files matched image and thumbnail fingerprints for 91 files and both error results for the remaining nine. The 1.3.9 decoder and the final 1.4.0 decoder consumed the same SHA-256-checked files.
* The 1,002-file Internet set matched the expected first-image and thumbnail results at all five sizes. There were 979 readable files, including partial and poster results, and 23 expected rejections.
* The 273-file set matched 257 readable cases and 16 known rejections.
* WebP animation set — 300 successful cases with 17,403 frames.
* YouTube certification WebP set — 13 successful cases with 337 frames.

A separate 1.3.9 versus 1.4.0 playback comparison matched all 300 animated WebP streams. SHA-256 covered image data, dimensions, frame timing and playback state, including three passes for a total of 52,209 displayed frames.

The native media checks verified the 28 pinned CPV-2 results. The Linux AMD64 report reader also imported 48 archived and current Standard Auto JSON reports, recalculated all four scores to relative tolerance 10⁻¹⁰ and rejected each report under CPV-3. This covered previous comparisons from the 1.3.9 release and the final 1.4.0 comparison runs.

The strict GIF comparison used all 235 GIF entries on Linux AMD64. Both versions agreed for all inputs. The 228 decodable streams contained 7,924 frames. Up to three cycles produced 23,456 frame presentations. The comparison included 64-bit fingerprints of every BGRA byte, dimensions, index, delay and loop state. Seven strict animation decodes failed in both versions. Some are still partly viewable through the normal first-image path. This explains the difference from the three GIF rejections in the broad replay.

### Unchanged rejections by manifest line

The table identifies the exact inputs for which both display and thumbnail generation failed. The reason is the first-image decoder's diagnostic after applying the [expected outcome updates](../tests/compatibility_updates.json). The input set includes intentionally malformed streams such as the HEIC bit-flip case and six JPEG XL files labelled partial. A rejection alone does not establish whether the file is invalid.

| Line | Group | Input | Bytes | Decoder result |
| ---: | --- | --- | ---: | --- |
| [L1576](../tests/compatibility_corpus.jsonl#L1576) | APNG | syntax_num_frames_zero.png | 65 | invalid or unsupported PNG |
| [L1636](../tests/compatibility_corpus.jsonl#L1636) | GIF | bug00005_0.gif | 7,332 | invalid or unsupported GIF |
| [L1659](../tests/compatibility_corpus.jsonl#L1659) | GIF | php_bug_75571.gif | 1,731 | invalid or unsupported GIF |
| [L1683](../tests/compatibility_corpus.jsonl#L1683) | GIF | issue2012_drona1.gif | 10,508 | invalid or unsupported GIF |
| [L1876](../tests/compatibility_corpus.jsonl#L1876) | HEIC | pclr_zero_columns.heic | 3,173 | HEIF extent range/budget |
| [L1921](../tests/compatibility_corpus.jsonl#L1921) | HEIC | NegativeArraySizeException.HeifReader.processBoxes.heif | 41,389 | BMFF box size |
| [L1922](../tests/compatibility_corpus.jsonl#L1922) | HEIC | NegativeArraySizeException.ItemInfoBox.init.heif | 41,389 | HEIF infe size |
| [L1923](../tests/compatibility_corpus.jsonl#L1923) | HEIC | NullPointerException.HeifPictureHandler.processBox.heif | 41,389 | HEIF unknown/duplicate location |
| [L1973](../tests/compatibility_corpus.jsonl#L1973) | HEIC | bitflip_c002.heic | 111,897 | CTU 13,9: HEVC coefficient remainder range |
| [L2074](../tests/compatibility_corpus.jsonl#L2074) | JXL | smoothing-444-owner-partial.jxl | 112 | Invalid JPEG XL directory index |
| [L2078](../tests/compatibility_corpus.jsonl#L2078) | JXL | ac-matrices-custom-partial.jxl | 270 | JPEG XL image size limit |
| [L2089](../tests/compatibility_corpus.jsonl#L2089) | JXL | progressive-lz-owner-partial.jxl | 94 | Incomplete JPEG XL prefix tree |
| [L2098](../tests/compatibility_corpus.jsonl#L2098) | JXL | patches_ec_upsampling_dim_shift.jxl | 49 | JPEG XL converted reference |
| [L2099](../tests/compatibility_corpus.jsonl#L2099) | JXL | modular_xyb_8_owner.jxl | 176 | Invalid JPEG XL split |
| [L2115](../tests/compatibility_corpus.jsonl#L2115) | JXL | upsample4-custom-33x5-owner-partial.jxl | 141 | JPEG XL oversubscribed lengths |
| [L2131](../tests/compatibility_corpus.jsonl#L2131) | JXL | upsample8-custom-33x5-owner-partial.jxl | 451 | JPEG XL oversubscribed lengths |
| [L2147](../tests/compatibility_corpus.jsonl#L2147) | JXL | splines-duplicate-fragment.jxl | 162 | Invalid JPEG XL brand |
| [L2163](../tests/compatibility_corpus.jsonl#L2163) | JXL | subsampled-qf-owner-partial.jxl | 74 | Invalid JPEG XL directory index |

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.3.9 ports tree at [af58933](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/af5893376fbf108724bbdb9898d23f55b84bb9cefe53505fdfd69f974a467940). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.3.9, 1.4.0, 1.4.0, 1.3.9. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.4.0 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 11297.63 → 11893.50 (+5.3%) | 14450.90 → 14418.33 (-0.2%) | 42336.35 → 42342.84 (+0.0%) | 13214.44 → 13766.26 (+4.2%) |
| Windows ARM64 | 18412.69 → 19216.63 (+4.4%) | 21127.29 → 21968.95 (+4.0%) | 85923.52 → 97171.86 (+13.1%) | 21776.53 → 22902.14 (+5.2%) |
| macOS Apple silicon (arm64) | 26838.64 → 29295.00 (+9.2%) | 36191.22 → 35113.44 (-3.0%) | 124160.94 → 140256.76 (+13.0%) | 32189.58 → 34810.76 (+8.1%) |

## Variation between runs

CPV-2 scores are points. Each cell below is the population standard deviation divided by the mean of the two runs for that version. Two runs provide a check on variability, without establishing statistical significance. Signed changes in the throughput table include slower cases.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 1.45% → 0.27% | 0.61% → 0.20% | 0.78% → 0.80% | 1.30% → 0.27% |
| Windows ARM64 | 0.32% → 0.22% | 0.67% → 0.69% | 0.08% → 0.05% | 0.32% → 0.24% |
| macOS Apple silicon (arm64) | 0.04% → 1.09% | 2.74% → 10.87% | 16.81% → 18.79% | 2.00% → 2.12% |

## Targeted decoder timings

Times in milliseconds, 1.3.9 → 1.4.0. Lower times are better. The [targeted run](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/af5893376fbf108724bbdb9898d23f55b84bb9cefe53505fdfd69f974a467940/tests/stage33_focus.cpp) used unchanged CPV-2 inputs in memory. PNG and 8-bit HEIC use 12 MP sources. Each animation has 12 frames at 800 × 600 for GIF and 1,920 × 1,080 for WebP and APNG. Each entry is the average of two nine-sample medians in baseline, candidate, candidate, baseline order. Each process warmed the decoder first and compared the pixel fingerprint of every measured result with its warm-up. The four fingerprints also had to match between processes for each case on each platform. Image generation, verification and display are outside the timed intervals. The animation tests time decoding and compositing. They exclude playback delays.

| Platform | PNG 256 px | HEIC 256 px | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 65.92 → 64.63 (-2.0%) | 195.46 → 183.54 (-6.1%) | 5.58 → 5.56 (-0.3%) | 56.30 → 56.22 (-0.1%) | 55.78 → 55.13 (-1.2%) |
| Windows ARM64 | 56.84 → 56.75 (-0.2%) | 176.08 → 132.77 (-24.6%) | 3.20 → 2.34 (-26.8%) | 27.41 → 27.46 (+0.2%) | 24.95 → 24.89 (-0.2%) |
| macOS arm64 | 57.60 → 55.19 (-4.2%) | 94.70 → 76.35 (-19.4%) | 2.57 → 1.65 (-35.8%) | 15.14 → 14.15 (-6.6%) | 27.98 → 28.87 (+3.2%) |

## Large streaming thumbnails

Elapsed time in milliseconds for a single native 256-pixel thumbnail of generated 24-bit BMP data, 1.3.9 → 1.4.0. The reader generated constant scanlines in memory. These tests exercise the complete reduction, check every output byte and enforce a 512 KiB limit per read. They exclude physical disk latency. The single timing pair is indicative only.

| Platform | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 78.99 → 73.19 (-7.3%) | 94.86 → 95.46 (+0.6%) | 159.63 → 156.36 (-2.0%) | 310.71 → 310.66 (-0.0%) |
| Windows ARM64 | 63.12 → 65.60 (+3.9%) | 77.75 → 78.51 (+1.0%) | 112.90 → 112.27 (-0.6%) | 225.37 → 225.34 (-0.0%) |
| macOS arm64 | 43.91 → 47.68 (+8.6%) | 62.39 → 80.91 (+29.7%) | 100.92 → 91.53 (-9.3%) | 250.85 → 199.58 (-20.4%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.3.9 → 1.4.0 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 80.93 → 75.32 | 81.42 → 75.09 | 87.26 → 85.27 |
| Windows ARM64 | 68.66 → 58.96 | 56.85 → 57.98 | 58.36 → 61.70 |
| macOS arm64 | 661.82 → 366.75 | 386.44 → 337.32 | 682.11 → 425.95 |

The native 1.4.0 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.85 | 7.90 | 7.90 | 1211.67 |
| Windows ARM64 | 9.39 | 9.43 | 9.43 | 619.981 |
| macOS arm64 | 6.27 | 6.27 | 6.27 | 334.245 |

## Binary sizes

KiB, 1.3.9 → 1.4.0. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6981.5 → 6933.0 | 4820.5 → 4821.5 | 13277.0 → 13229.5 | 459.5 → 459.5 |
| Windows ARM64 | 6522.5 → 6513.5 | 4377.5 → 4379.0 | 12361.5 → 12354.0 | 459.5 → 459.5 |
| macOS arm64 | 6178.4 → 6197.8 | 5547.8 → 5547.8 | 5885.9 → 5904.5 | — |

## Animation and thumbnail rendering

Times in microseconds, 1.3.9 → 1.4.0. Lower is better. Both versions ran the same [timing code](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/af5893376fbf108724bbdb9898d23f55b84bb9cefe53505fdfd69f974a467940/tests/stage28_render.cpp) on the same host in old, new, new, old order. Each entry averages two process medians after a warm-up. Every displayed pixel contributed to the verification hash outside the timed intervals. Sequence fingerprints agreed across the four runs on each system. These tests exclude file I/O, entropy decoding, display uploads, scheduling and monitor refresh.

### Changing frames

Each process advanced 32 frames and recorded the last 31 execution times. APNG used three different 1280 × 720 full-size SOURCE frames with PREVIOUS disposal and loop resets. The Lottie solid layer changed position on a 512 × 512 canvas. SVG translated 16 quadratic paths on the same canvas size. Direct APNG presentation reuses the existing pixel buffers. Sub-microsecond results primarily reflect control flow and timer resolution. Where the measured time rounded to zero the percentage is omitted.

| Platform | APNG playback | Lottie motion | SVG motion |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.100 → 0.100 (+0.00%) | 412.900 → 402.450 (-2.53%) | 1255.550 → 1226.550 (-2.31%) |
| Windows ARM64 | 0.100 → 0.100 (+0.00%) | 59.300 → 59.000 (-0.51%) | 768.200 → 763.500 (-0.61%) |
| macOS Apple silicon (arm64) | 0.396 → 0.396 (-0.13%) | 86.521 → 79.062 (-8.62%) | 618.187 → 610.104 (-1.31%) |

### Canvas, holds and thumbnails

The six historical cases use nine measured samples per process. The APNG canvas test copies into an independent canvas, even when the source is full-size. GIF uses an opaque palette frame. WebP overlays a mixed-alpha patch on a base frame. Lottie and SVG advance the clock through fixed positions. These hold times illustrate avoided work and do not predict continuous motion. The SVG thumbnail case parses and renders a fresh 128-pixel image.

| Platform | GIF | APNG canvas | WebP | Lottie hold | SVG hold | SVG thumbnail |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 302.200 → 300.450 (-0.58%) | 223.500 → 218.550 (-2.21%) | 668.000 → 705.900 (+5.67%) | 0.100 → 0.100 (+0.00%) | 0.100 → 0.100 (+0.00%) | 242.650 → 242.400 (-0.10%) |
| Windows ARM64 | 332.400 → 368.450 (+10.85%) | 117.350 → 118.850 (+1.28%) | 439.300 → 434.750 (-1.04%) | 0.150 → 0.100 (-33.33%) | 0.050 → 0.050 (+0.00%) | 222.500 → 220.700 (-0.81%) |
| macOS Apple silicon (arm64) | 324.666 → 323.875 (-0.24%) | 108.062 → 134.542 (+24.50%) | 310.709 → 344.834 (+10.98%) | 0.063 → 0.145 (+130.952%) | 0.062 → 0.063 (+0.80%) | 102.688 → 115.916 (+12.88%) |

### Opaque thumbnail reduction

The 12 MP cases reduce 4,000 × 3,000 rows to 256 × 192 using the shell area filter. The timing includes accumulator setup and filtering of padded BGR and BGRX rows. It excludes decoding and IO. Lower times in microseconds are better.

| Platform | BGR | BGRX |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 6543.850 → 6695.700 (+2.32%) | 6696.000 → 7009.500 (+4.68%) |
| Windows ARM64 | 4167.300 → 4016.750 (-3.61%) | 4274.350 → 4052.700 (-5.19%) |
| macOS Apple silicon (arm64) | 2967.583 → 3567.854 (+20.23%) | 4476.958 → 3729.771 (-16.69%) |

## Apple silicon GIF display preparation

The native 12-frame, 800 × 600 GIF in CPV-2 was decoded before timing. Each process measured sixteen loops after a warm-up and retained all twelve original images for the lifetime check. The timer includes advancement and creation of the Core Graphics image for each frame. It excludes entropy decoding, drawing to a window, delays and the pixel check. The final column gives the ratio of mean loop medians. All times are milliseconds for a complete loop.

| Order | 1.3.9 | 1.4.0 | Time change |
| --- | ---: | ---: | ---: |
| 1.3.9 first | 1.5716 | 0.9229 | -41.3% |
| 1.4.0 first | 1.7393 | 0.7443 | -57.2% |
| Both orders | 1.6555 | 0.8336 | -49.6% |

## Per-case results


### Windows x64 (AMD64)

[Actions run 52074875291](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52074875291) · Intel(R) Xeon(R) Platinum 8370C CPU @ 2.80GHz · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 13042.5, 13804.1, 13728.4, 13386.4.
Peak working set in MiB for the entire benchmark in that order was 584.3, 583.9, 583.9, 584.0. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.9 | Median 1.4.0 | Time change | p95 1.3.9 | p95 1.4.0 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 79.19 | 78.72 | -0.6% | 81.58 | 88.09 |
| JPEG 24 MP progressive | 255.68 | 255.75 | +0.0% | 261.06 | 280.77 |
| JPEG 48 MP baseline | 222.14 | 225.48 | +1.5% | 230.89 | 233.65 |
| PNG 4 MP RGB | 14.31 | 14.23 | -0.5% | 14.52 | 15.34 |
| PNG 12 MP RGBA | 82.70 | 85.13 | +2.9% | 84.58 | 88.77 |
| WebP 4 MP lossless | 8.71 | 8.69 | -0.2% | 8.80 | 8.84 |
| WebP 12 MP lossy | 209.17 | 212.16 | +1.4% | 223.89 | 218.44 |
| HEIC 12 MP 8-bit | 186.41 | 169.28 | -9.2% | 189.45 | 171.44 |
| HEIC 48 MP 10-bit | 872.34 | 721.48 | -17.3% | 881.84 | 724.04 |
| AVIF 4 MP 8-bit | 320.87 | 282.35 | -12.0% | 326.43 | 286.73 |
| AVIF 12 MP 10-bit | 1078.76 | 947.36 | -12.2% | 1084.76 | 952.11 |
| JPEG XL 12 MP lossy | 281.88 | 267.89 | -5.0% | 288.23 | 276.84 |
| JPEG XL 24 MP lossless | 1123.36 | 772.61 | -31.2% | 1134.35 | 782.99 |
| BMP 12 MP | 15.14 | 15.16 | +0.2% | 15.78 | 15.36 |
| BMP 48 MP | 59.93 | 59.99 | +0.1% | 60.32 | 62.70 |
| JPEG 256 px | 23.10 | 23.32 | +1.0% | 24.05 | 24.17 |
| PNG 256 px | 65.32 | 69.57 | +6.5% | 65.95 | 73.41 |
| WebP 256 px | 217.23 | 218.17 | +0.4% | 223.26 | 226.91 |
| HEIC 256 px | 197.82 | 180.27 | -8.9% | 202.61 | 185.18 |
| AVIF 256 px | 285.16 | 283.86 | -0.5% | 288.81 | 289.22 |
| JPEG XL 256 px | 283.33 | 273.45 | -3.5% | 291.27 | 283.36 |
| GIF 256 px | 2.09 | 2.17 | +3.7% | 2.25 | 2.27 |
| Animated WebP 256 px | 17.46 | 17.81 | +2.0% | 17.78 | 18.24 |
| APNG 256 px | 11.61 | 11.83 | +1.9% | 11.75 | 11.99 |
| BMP 256 px | 11.36 | 11.44 | +0.7% | 11.52 | 11.51 |
| GIF 800 x 600 | 4.89 | 5.00 | +2.2% | 5.25 | 5.12 |
| Animated WebP 1080p | 56.43 | 56.05 | -0.7% | 61.31 | 68.15 |
| APNG 1080p | 58.20 | 57.38 | -1.4% | 58.83 | 58.76 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 73.1855 ms
200 MP, 600004112 bytes, peak read 480000, 256px 95.4581 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 310.663 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 156.356 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 52074875291](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52074875291) · Cobalt 100 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 21707.8, 22846.8, 22957.4, 21845.3.
Peak working set in MiB for the entire benchmark in that order was 589.9, 593.5, 591.3, 587.0. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.9 | Median 1.4.0 | Time change | p95 1.3.9 | p95 1.4.0 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 62.41 | 62.57 | +0.2% | 64.58 | 63.49 |
| JPEG 24 MP progressive | 150.70 | 150.45 | -0.2% | 151.79 | 152.63 |
| JPEG 48 MP baseline | 117.14 | 116.15 | -0.8% | 119.93 | 117.27 |
| PNG 4 MP RGB | 8.85 | 8.74 | -1.2% | 9.19 | 8.97 |
| PNG 12 MP RGBA | 56.95 | 56.73 | -0.4% | 57.58 | 57.63 |
| WebP 4 MP lossless | 5.40 | 5.39 | -0.2% | 5.43 | 5.41 |
| WebP 12 MP lossy | 121.34 | 121.45 | +0.1% | 121.87 | 122.28 |
| HEIC 12 MP 8-bit | 152.07 | 123.79 | -18.6% | 154.19 | 124.06 |
| HEIC 48 MP 10-bit | 550.01 | 502.96 | -8.6% | 552.50 | 504.52 |
| AVIF 4 MP 8-bit | 202.70 | 202.02 | -0.3% | 203.16 | 202.80 |
| AVIF 12 MP 10-bit | 656.72 | 652.20 | -0.7% | 658.87 | 655.46 |
| JPEG XL 12 MP lossy | 172.46 | 163.31 | -5.3% | 176.42 | 163.96 |
| JPEG XL 24 MP lossless | 442.73 | 303.35 | -31.5% | 443.61 | 309.43 |
| BMP 12 MP | 5.59 | 5.70 | +1.9% | 6.16 | 5.89 |
| BMP 48 MP | 22.39 | 22.95 | +2.5% | 24.41 | 24.74 |
| JPEG 256 px | 20.83 | 21.05 | +1.0% | 20.88 | 21.19 |
| PNG 256 px | 56.46 | 56.46 | +0.0% | 56.55 | 56.55 |
| WebP 256 px | 124.96 | 124.81 | -0.1% | 126.45 | 125.97 |
| HEIC 256 px | 175.25 | 131.24 | -25.1% | 175.88 | 132.37 |
| AVIF 256 px | 206.43 | 206.07 | -0.2% | 206.87 | 206.36 |
| JPEG XL 256 px | 175.61 | 167.61 | -4.6% | 176.28 | 180.20 |
| GIF 256 px | 0.97 | 0.91 | -5.9% | 1.01 | 0.93 |
| Animated WebP 256 px | 10.87 | 10.86 | -0.1% | 10.98 | 11.28 |
| APNG 256 px | 7.13 | 7.12 | -0.1% | 7.25 | 7.28 |
| BMP 256 px | 8.08 | 8.09 | +0.2% | 8.25 | 8.28 |
| GIF 800 x 600 | 2.88 | 2.00 | -30.8% | 3.27 | 2.20 |
| Animated WebP 1080p | 26.67 | 26.73 | +0.2% | 26.90 | 26.97 |
| APNG 1080p | 24.97 | 24.90 | -0.3% | 25.52 | 25.05 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 65.6033 ms
200 MP, 600004112 bytes, peak read 480000, 256px 78.5081 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 225.336 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 112.273 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 52074875297](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52074875297) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 32834.2, 34071.2, 35550.3, 31544.9.
Peak working set in MiB for the entire benchmark in that order was 1088.0, 1098.9, 1099.0, 1097.2. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.9 | Median 1.4.0 | Time change | p95 1.3.9 | p95 1.4.0 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 43.61 | 42.13 | -3.4% | 64.09 | 42.66 |
| JPEG 24 MP progressive | 110.32 | 109.12 | -1.1% | 122.15 | 136.15 |
| JPEG 48 MP baseline | 99.77 | 79.35 | -20.5% | 114.92 | 84.49 |
| PNG 4 MP RGB | 6.06 | 6.00 | -0.9% | 8.56 | 6.18 |
| PNG 12 MP RGBA | 70.56 | 60.41 | -14.4% | 81.78 | 63.90 |
| WebP 4 MP lossless | 2.32 | 1.66 | -28.6% | 2.98 | 1.82 |
| WebP 12 MP lossy | 101.32 | 85.44 | -15.7% | 158.05 | 94.26 |
| HEIC 12 MP 8-bit | 101.53 | 78.86 | -22.3% | 113.04 | 94.67 |
| HEIC 48 MP 10-bit | 339.01 | 352.95 | +4.1% | 389.25 | 395.41 |
| AVIF 4 MP 8-bit | 112.42 | 118.99 | +5.8% | 148.56 | 172.09 |
| AVIF 12 MP 10-bit | 364.66 | 373.51 | +2.4% | 391.96 | 498.01 |
| JPEG XL 12 MP lossy | 97.71 | 90.51 | -7.4% | 99.01 | 93.97 |
| JPEG XL 24 MP lossless | 378.97 | 263.67 | -30.4% | 435.70 | 295.50 |
| BMP 12 MP | 2.72 | 3.24 | +19.1% | 3.11 | 3.88 |
| BMP 48 MP | 10.42 | 11.86 | +13.7% | 11.87 | 13.89 |
| JPEG 256 px | 17.02 | 17.33 | +1.8% | 17.87 | 17.60 |
| PNG 256 px | 48.01 | 51.31 | +6.9% | 50.93 | 54.07 |
| WebP 256 px | 90.46 | 86.47 | -4.4% | 104.52 | 101.36 |
| HEIC 256 px | 85.89 | 95.42 | +11.1% | 91.32 | 108.15 |
| AVIF 256 px | 118.76 | 137.30 | +15.6% | 128.04 | 147.93 |
| JPEG XL 256 px | 105.38 | 101.56 | -3.6% | 114.52 | 117.53 |
| GIF 256 px | 0.64 | 0.67 | +4.7% | 0.72 | 0.88 |
| Animated WebP 256 px | 3.29 | 3.38 | +2.9% | 3.64 | 3.50 |
| APNG 256 px | 5.12 | 5.60 | +9.5% | 5.54 | 6.47 |
| BMP 256 px | 3.12 | 3.13 | +0.2% | 3.22 | 3.18 |
| GIF 800 x 600 | 2.15 | 1.53 | -29.1% | 2.39 | 1.89 |
| Animated WebP 1080p | 13.12 | 12.59 | -4.0% | 17.86 | 13.69 |
| APNG 1080p | 24.69 | 25.82 | +4.6% | 35.09 | 28.41 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 47.6753 ms
200 MP, 600004112 bytes, peak read 480000, 256px 80.9093 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 199.581 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 91.5281 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The [same Apple silicon runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52074875297) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.4.0, 1.3.9, 1.3.9, 1.4.0 order were 27454.6, 24608.8, 27024.0, 30832.0. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 21668.94 → 24387.32 (+12.5%) | 28258.42 → 31599.03 (+11.8%) | 95798.60 → 111844.77 (+16.7%) | 25816.39 → 29143.32 (+12.9%) |

| Case | Median 1.3.9 | Median 1.4.0 | Time change | p95 1.3.9 | p95 1.4.0 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 69.40 | 54.36 | -21.7% | 75.45 | 62.59 |
| JPEG 24 MP progressive | 152.55 | 154.80 | +1.5% | 175.43 | 180.89 |
| JPEG 48 MP baseline | 136.14 | 124.26 | -8.7% | 167.46 | 143.95 |
| PNG 4 MP RGB | 6.42 | 6.80 | +6.1% | 8.87 | 7.95 |
| PNG 12 MP RGBA | 80.92 | 61.85 | -23.6% | 95.77 | 70.54 |
| WebP 4 MP lossless | 2.69 | 1.61 | -40.2% | 3.75 | 1.63 |
| WebP 12 MP lossy | 104.38 | 91.70 | -12.2% | 123.52 | 124.94 |
| HEIC 12 MP 8-bit | 110.43 | 101.21 | -8.4% | 133.36 | 127.29 |
| HEIC 48 MP 10-bit | 405.95 | 385.87 | -4.9% | 445.41 | 446.30 |
| AVIF 4 MP 8-bit | 130.61 | 138.48 | +6.0% | 141.55 | 156.19 |
| AVIF 12 MP 10-bit | 457.64 | 473.95 | +3.6% | 512.55 | 517.55 |
| JPEG XL 12 MP lossy | 130.46 | 114.17 | -12.5% | 145.86 | 132.62 |
| JPEG XL 24 MP lossless | 601.39 | 328.47 | -45.4% | 645.65 | 355.66 |
| BMP 12 MP | 4.48 | 4.38 | -2.3% | 5.16 | 4.59 |
| BMP 48 MP | 14.57 | 13.53 | -7.1% | 18.40 | 18.27 |
| JPEG 256 px | 19.23 | 17.69 | -8.0% | 23.54 | 28.24 |
| PNG 256 px | 64.34 | 62.68 | -2.6% | 72.58 | 65.72 |
| WebP 256 px | 105.14 | 97.72 | -7.1% | 125.53 | 103.17 |
| HEIC 256 px | 111.24 | 85.93 | -22.8% | 128.46 | 89.37 |
| AVIF 256 px | 132.32 | 135.25 | +2.2% | 161.90 | 143.36 |
| JPEG XL 256 px | 129.85 | 115.62 | -11.0% | 139.46 | 143.75 |
| GIF 256 px | 0.98 | 0.69 | -29.6% | 1.37 | 0.90 |
| Animated WebP 256 px | 4.27 | 3.85 | -9.8% | 6.40 | 4.96 |
| APNG 256 px | 6.05 | 5.94 | -1.8% | 6.97 | 8.57 |
| BMP 256 px | 5.26 | 4.50 | -14.4% | 5.62 | 4.92 |
| GIF 800 x 600 | 2.85 | 1.95 | -31.5% | 3.68 | 2.39 |
| Animated WebP 1080p | 16.13 | 15.20 | -5.8% | 18.56 | 18.49 |
| APNG 1080p | 30.31 | 29.98 | -1.1% | 34.50 | 32.93 |

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52074875297) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.9, 1.4.0, 1.4.0, 1.3.9 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.9 sum (ms) | 1.4.0 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1183.97 | 864.11 | -27.0% | -5.6% |
| 96 px | 10 | 563.81 | 517.42 | -8.2% | -4.8% |
| 128 px | 10 | 561.63 | 533.68 | -5.0% | -5.8% |
| 256 px | 10 | 539.53 | 551.94 | +2.3% | -1.2% |
| 512 px | 10 | 563.69 | 552.38 | -2.0% | -4.6% |
| 1024 px | 10 | 642.29 | 601.63 | -6.3% | -7.6% |
| All thumbnails | 50 | 2870.95 | 2757.04 | -4.0% | -4.8% |

Maximum individual process peak RSS in execution order (MiB) was 381.8, 381.6, 383.0, 383.0. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.9 → 1.4.0 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.35 → 0.32 | 19.29 → 24.11 | 22.74 → 22.25 | 18.61 → 19.25 | 30.78 → 41.53 | 56.14 → 56.39 |
| JPEG 24 MP progressive | 143.43 → 141.28 | — | — | — | — | — |
| JPEG 48 MP baseline | 94.85 → 98.67 | — | — | — | — | — |
| PNG 4 MP RGB | 0.15 → 0.10 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.57 → 0.78 | 55.18 → 70.45 | 59.15 → 65.79 | 55.66 → 69.04 | 64.66 → 64.48 | 71.68 → 65.67 |
| WebP 4 MP lossless | 0.27 → 0.25 | — | — | — | — | — |
| WebP 12 MP lossy | 0.24 → 0.24 | 96.26 → 94.83 | 93.23 → 110.51 | 95.12 → 107.14 | 91.85 → 94.17 | 118.79 → 105.19 |
| HEIC 12 MP 8-bit | 0.13 → 0.15 | 108.75 → 84.06 | 132.31 → 90.99 | 98.77 → 98.12 | 117.54 → 94.96 | 112.00 → 91.19 |
| HEIC 48 MP 10-bit | 415.84 → 337.73 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.08 → 0.10 | 129.17 → 120.53 | 122.14 → 119.36 | 129.05 → 127.76 | 117.73 → 135.05 | 124.25 → 128.07 |
| AVIF 12 MP 10-bit | 0.20 → 0.18 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.15 → 0.16 | 139.22 → 107.47 | 115.80 → 108.76 | 125.32 → 113.82 | 120.89 → 102.20 | 127.86 → 122.54 |
| JPEG XL 24 MP lossless | 469.92 → 223.10 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.46 → 0.31 | 0.47 → 0.32 | 0.71 → 0.48 | 1.18 → 0.65 | 0.34 → 0.21 |
| Animated WebP 1080p | — | 4.28 → 4.23 | 4.18 → 4.33 | 4.41 → 4.39 | 5.64 → 5.55 | 6.92 → 6.92 |
| APNG 1080p | — | 5.23 → 5.59 | 5.23 → 5.44 | 5.45 → 5.50 | 6.39 → 6.89 | 8.45 → 9.34 |
| BMP 12 MP | 12.36 → 12.78 | 5.95 → 5.85 | 6.39 → 5.93 | 6.44 → 6.43 | 7.02 → 6.91 | 15.85 → 16.11 |
| BMP 48 MP | 45.42 → 48.29 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52074875297) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.4.0, 1.3.9, 1.3.9, 1.4.0 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.9 sum (ms) | 1.4.0 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1198.50 | 923.50 | -22.9% | +0.2% |
| 96 px | 10 | 502.62 | 528.30 | +5.1% | -2.6% |
| 128 px | 10 | 499.97 | 480.56 | -3.9% | -9.9% |
| 256 px | 10 | 501.12 | 477.12 | -4.8% | -2.9% |
| 512 px | 10 | 524.45 | 510.25 | -2.7% | +0.2% |
| 1024 px | 10 | 563.63 | 577.57 | +2.5% | -9.7% |
| All thumbnails | 50 | 2591.80 | 2573.81 | -0.7% | -5.1% |

Maximum individual process peak RSS in execution order (MiB) was 382.9, 383.0, 381.7, 383.1. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.9 → 1.4.0 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.34 → 0.40 | 19.69 → 17.09 | 17.47 → 17.60 | 16.85 → 18.34 | 25.22 → 27.05 | 45.08 → 56.49 |
| JPEG 24 MP progressive | 116.54 → 117.07 | — | — | — | — | — |
| JPEG 48 MP baseline | 73.35 → 84.76 | — | — | — | — | — |
| PNG 4 MP RGB | 0.06 → 0.07 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.46 → 0.56 | 54.69 → 53.49 | 53.91 → 54.63 | 55.81 → 54.42 | 59.12 → 59.12 | 60.60 → 58.10 |
| WebP 4 MP lossless | 0.21 → 0.13 | — | — | — | — | — |
| WebP 12 MP lossy | 0.16 → 0.16 | 103.74 → 135.82 | 101.82 → 101.68 | 95.85 → 100.69 | 102.38 → 94.51 | 102.34 → 97.77 |
| HEIC 12 MP 8-bit | 0.08 → 0.09 | 99.19 → 83.90 | 99.28 → 79.28 | 95.18 → 82.75 | 103.20 → 89.59 | 96.38 → 100.02 |
| HEIC 48 MP 10-bit | 314.57 → 300.52 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.06 → 0.09 | 107.46 → 114.69 | 107.47 → 110.59 | 113.09 → 109.69 | 110.05 → 111.61 | 112.12 → 113.10 |
| AVIF 12 MP 10-bit | 0.18 → 0.16 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.13 → 0.13 | 99.16 → 104.19 | 98.50 → 97.65 | 102.62 → 90.01 | 98.67 → 103.34 | 100.43 → 109.69 |
| JPEG XL 24 MP lossless | 619.72 → 336.65 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.97 → 0.61 | 1.05 → 0.63 | 1.34 → 1.33 | 1.31 → 1.69 | 0.62 → 0.23 |
| Animated WebP 1080p | — | 4.66 → 6.19 | 5.16 → 4.49 | 6.03 → 5.29 | 8.46 → 7.21 | 9.78 → 9.76 |
| APNG 1080p | — | 6.42 → 5.37 | 8.13 → 5.76 | 6.04 → 6.29 | 7.35 → 7.45 | 11.98 → 9.76 |
| BMP 12 MP | 15.73 → 15.71 | 6.64 → 6.94 | 7.18 → 8.24 | 8.32 → 8.31 | 8.69 → 8.68 | 24.30 → 22.67 |
| BMP 48 MP | 56.90 → 67.00 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.

## Second Apple silicon host • macOS 15

The [macOS 15 build](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52074875291) passed 192 tests in addition to the main matrix. The shipping package uses the macOS 26 build targeting macOS 15. These runs on a separate VM are kept separate from that build’s results. The same CPU name can describe hosts with different system load, memory pressure and compiler versions.

| Platform | Runs per version | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS Apple silicon (arm64) | 4 | 21,163.4 → 21,061.5 (-0.48%) | 25,852.7 → 25,775.5 (-0.30%) | 92,882.7 → 99,239.0 (+6.84%) | 25,019.6 → 25,085.4 (+0.26%) |

### Selected CPV-2 timings on Apple silicon

The table uses the mean of the reported per-run medians and p95 values for each CPV-2 case on Apple M1 (Virtual). Each version has 4 runs. A negative time change means less time. The two run orders and all other cases appear below.

| Input | 1.3.9 ms | 1.4.0 ms | Time change | p95 ms, 1.3.9 → 1.4.0 |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 53.84 | 55.35 | +2.8% | 58.56 → 64.79 |
| JPEG 24 MP progressive | 157.98 | 150.04 | -5.0% | 166.96 → 171.16 |
| JPEG 48 MP baseline | 111.71 | 112.72 | +0.9% | 131.30 → 139.23 |
| PNG 4 MP RGB | 7.94 | 8.38 | +5.5% | 10.36 → 9.78 |
| PNG 12 MP RGBA | 71.69 | 71.22 | -0.7% | 76.32 → 77.73 |
| WebP 4 MP lossless | 2.57 | 3.00 | +16.6% | 3.13 → 4.08 |
| WebP 12 MP lossy | 100.85 | 103.69 | +2.8% | 107.18 → 115.27 |
| JPEG 256 px | 18.55 | 21.47 | +15.7% | 24.42 → 24.19 |
| PNG 256 px | 57.85 | 61.57 | +6.4% | 66.25 → 68.14 |
| WebP 256 px | 101.53 | 102.25 | +0.7% | 117.31 → 110.83 |
| HEIC 256 px | 119.84 | 114.41 | -4.5% | 130.58 → 118.46 |
| AVIF 256 px | 151.45 | 144.99 | -4.3% | 173.37 → 157.56 |
| JPEG XL 256 px | 142.92 | 134.34 | -6.0% | 148.41 → 157.94 |
| GIF 256 px | 1.48 | 1.41 | -4.8% | 1.66 → 1.70 |
| Animated WebP 256 px | 5.65 | 5.66 | +0.3% | 16.13 → 7.31 |
| APNG 256 px | 7.97 | 6.89 | -13.6% | 8.86 → 9.17 |
| BMP 256 px | 4.92 | 5.10 | +3.8% | 5.63 → 5.88 |
| GIF 800 x 600 | 3.29 | 2.35 | -28.5% | 4.22 → 2.98 |
| Animated WebP 1080p | 16.41 | 17.28 | +5.3% | 18.68 → 21.61 |
| APNG 1080p | 29.65 | 32.08 | +8.2% | 31.86 → 36.12 |

### HEIC, AVIF and PNG thumbnails from files on Apple silicon

The 12 MP HEIC (8-bit), 4 MP AVIF (8-bit) and 12 MP PNG (RGBA) files went through the thumbnail function used by Quick Look. The table combines both run orders. Each cell shows milliseconds for 1.3.9 → 1.4.0 and the relative time change. The first request at each size runs in a process that has already opened the photo. The two right columns average the per-run medians and p95 values from nine additional requests at 256 px and five at each other size. All fifty thumbnail outputs from the ten-file test set matched byte for byte across versions in both orders.

| Format and edge | First request | Repeat median | Repeat p95 |
| --- | ---: | ---: | ---: |
| HEIC 96 px | 120.07 → 94.80 (-21.1%) | 124.34 → 105.00 (-15.6%) | 134.73 → 118.45 (-12.1%) |
| HEIC 128 px | 114.75 → 103.72 (-9.6%) | 121.53 → 107.10 (-11.9%) | 134.94 → 129.44 (-4.1%) |
| HEIC 256 px | 129.37 → 111.17 (-14.1%) | 132.11 → 101.24 (-23.4%) | 191.06 → 123.07 (-35.6%) |
| HEIC 512 px | 114.65 → 105.08 (-8.3%) | 127.50 → 105.90 (-16.9%) | 132.86 → 114.09 (-14.1%) |
| HEIC 1024 px | 125.87 → 103.75 (-17.6%) | 136.45 → 112.81 (-17.3%) | 151.91 → 126.48 (-16.7%) |
| AVIF 96 px | 135.39 → 133.35 (-1.5%) | 137.23 → 141.56 (+3.2%) | 140.02 → 166.16 (+18.7%) |
| AVIF 128 px | 128.02 → 154.15 (+20.4%) | 132.58 → 143.60 (+8.3%) | 148.54 → 154.89 (+4.3%) |
| AVIF 256 px | 137.26 → 131.80 (-4.0%) | 139.14 → 133.90 (-3.8%) | 160.45 → 145.93 (-9.0%) |
| AVIF 512 px | 142.70 → 141.88 (-0.6%) | 140.43 → 138.84 (-1.1%) | 150.16 → 149.01 (-0.8%) |
| AVIF 1024 px | 141.04 → 136.23 (-3.4%) | 142.09 → 140.74 (-1.0%) | 147.71 → 151.81 (+2.8%) |
| PNG 96 px | 56.76 → 60.60 (+6.8%) | 58.09 → 60.79 (+4.6%) | 63.16 → 66.24 (+4.9%) |
| PNG 128 px | 58.73 → 58.79 (+0.1%) | 58.41 → 58.44 (+0.1%) | 67.39 → 61.63 (-8.5%) |
| PNG 256 px | 57.58 → 61.16 (+6.2%) | 58.24 → 60.99 (+4.7%) | 64.76 → 68.29 (+5.5%) |
| PNG 512 px | 58.15 → 56.59 (-2.7%) | 57.63 → 57.57 (-0.1%) | 65.20 → 63.26 (-3.0%) |
| PNG 1024 px | 56.36 → 57.30 (+1.7%) | 59.22 → 60.35 (+1.9%) | 64.75 → 64.58 (-0.3%) |

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52074875291) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.9, 1.4.0, 1.4.0, 1.3.9 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.9 sum (ms) | 1.4.0 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1279.17 | 1024.44 | -19.9% | -6.7% |
| 96 px | 10 | 577.29 | 539.22 | -6.6% | -9.4% |
| 128 px | 10 | 543.09 | 523.61 | -3.6% | -6.4% |
| 256 px | 10 | 549.03 | 515.09 | -6.2% | -2.6% |
| 512 px | 10 | 555.80 | 544.41 | -2.0% | -3.0% |
| 1024 px | 10 | 615.79 | 588.79 | -4.4% | -4.0% |
| All thumbnails | 50 | 2840.99 | 2711.13 | -4.6% | -5.1% |

Maximum individual process peak RSS in execution order (MiB) was 384.7, 384.2, 384.8, 383.6. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.9 → 1.4.0 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.58 → 0.47 | 23.75 → 18.10 | 18.16 → 18.15 | 18.69 → 17.90 | 29.61 → 32.23 | 57.63 → 58.76 |
| JPEG 24 MP progressive | 159.25 → 137.35 | — | — | — | — | — |
| JPEG 48 MP baseline | 106.70 → 101.37 | — | — | — | — | — |
| PNG 4 MP RGB | 0.07 → 0.08 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.69 → 0.71 | 52.81 → 58.44 | 51.34 → 54.48 | 50.99 → 56.17 | 51.86 → 53.80 | 53.56 → 52.88 |
| WebP 4 MP lossless | 0.11 → 0.15 | — | — | — | — | — |
| WebP 12 MP lossy | 0.18 → 0.19 | 91.83 → 86.29 | 86.81 → 85.71 | 89.27 → 86.73 | 87.01 → 92.99 | 92.10 → 93.63 |
| HEIC 12 MP 8-bit | 0.10 → 0.06 | 109.39 → 89.15 | 110.33 → 88.39 | 99.28 → 90.41 | 108.42 → 87.35 | 112.28 → 95.37 |
| HEIC 48 MP 10-bit | 449.71 → 381.56 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.09 → 0.11 | 136.18 → 139.94 | 134.02 → 133.56 | 137.86 → 132.57 | 134.85 → 130.74 | 140.13 → 127.92 |
| AVIF 12 MP 10-bit | 0.25 → 0.20 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.14 → 0.12 | 144.96 → 129.71 | 123.01 → 122.28 | 132.96 → 112.42 | 122.81 → 124.59 | 126.66 → 123.55 |
| JPEG XL 24 MP lossless | 486.50 → 326.75 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.78 → 0.54 | 1.11 → 0.51 | 0.78 → 0.98 | 1.85 → 1.03 | 0.42 → 0.29 |
| Animated WebP 1080p | — | 5.77 → 5.64 | 5.55 → 8.48 | 6.40 → 6.71 | 6.46 → 8.30 | 9.00 → 8.30 |
| APNG 1080p | — | 5.87 → 6.01 | 5.89 → 5.63 | 5.88 → 6.22 | 6.91 → 6.53 | 10.24 → 10.92 |
| BMP 12 MP | 14.73 → 16.49 | 5.94 → 5.40 | 6.87 → 6.43 | 6.92 → 4.98 | 6.02 → 6.86 | 13.77 → 17.16 |
| BMP 48 MP | 60.07 → 58.83 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52074875291) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.4.0, 1.3.9, 1.3.9, 1.4.0 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.9 sum (ms) | 1.4.0 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1363.10 | 1238.62 | -9.1% | -10.6% |
| 96 px | 10 | 646.87 | 601.66 | -7.0% | -5.3% |
| 128 px | 10 | 612.97 | 621.19 | +1.3% | +0.0% |
| 256 px | 10 | 654.32 | 592.58 | -9.4% | -5.3% |
| 512 px | 10 | 665.66 | 629.22 | -5.5% | -6.4% |
| 1024 px | 10 | 733.84 | 701.64 | -4.4% | -7.9% |
| All thumbnails | 50 | 3313.66 | 3146.29 | -5.1% | -5.0% |

Maximum individual process peak RSS in execution order (MiB) was 384.7, 384.2, 383.9, 383.4. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.9 → 1.4.0 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.52 → 0.62 | 25.23 → 20.49 | 23.57 → 20.98 | 19.81 → 21.95 | 45.10 → 32.14 | 67.46 → 62.77 |
| JPEG 24 MP progressive | 172.06 → 192.11 | — | — | — | — | — |
| JPEG 48 MP baseline | 127.55 → 129.61 | — | — | — | — | — |
| PNG 4 MP RGB | 0.09 → 0.09 | — | — | — | — | — |
| PNG 12 MP RGBA | 1.03 → 0.79 | 63.38 → 63.15 | 65.48 → 62.41 | 65.50 → 65.80 | 63.39 → 61.34 | 64.89 → 67.82 |
| WebP 4 MP lossless | 0.23 → 0.14 | — | — | — | — | — |
| WebP 12 MP lossy | 0.23 → 0.28 | 124.95 → 112.29 | 110.57 → 114.47 | 110.51 → 108.73 | 108.16 → 109.88 | 108.91 → 112.88 |
| HEIC 12 MP 8-bit | 0.15 → 0.11 | 139.29 → 120.85 | 132.74 → 125.80 | 164.94 → 112.07 | 146.58 → 124.46 | 160.61 → 130.25 |
| HEIC 48 MP 10-bit | 463.49 → 428.56 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.16 → 0.07 | 138.28 → 143.18 | 131.15 → 153.64 | 140.43 → 135.24 | 146.01 → 146.94 | 144.04 → 153.55 |
| AVIF 12 MP 10-bit | 0.17 → 0.16 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.14 → 0.14 | 134.37 → 121.53 | 128.98 → 122.09 | 130.56 → 127.42 | 129.17 → 127.34 | 145.63 → 133.33 |
| JPEG XL 24 MP lossless | 514.01 → 402.17 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.70 → 0.83 | 0.99 → 0.90 | 1.41 → 1.41 | 2.01 → 1.80 | 0.48 → 0.29 |
| Animated WebP 1080p | — | 6.90 → 6.29 | 6.71 → 6.28 | 6.56 → 5.83 | 7.98 → 9.04 | 10.67 → 10.48 |
| APNG 1080p | — | 7.10 → 6.60 | 6.25 → 8.47 | 7.12 → 6.64 | 9.24 → 9.75 | 12.31 → 11.31 |
| BMP 12 MP | 15.54 → 16.53 | 6.68 → 6.44 | 6.52 → 6.14 | 7.47 → 7.50 | 8.02 → 6.54 | 18.84 → 18.96 |
| BMP 48 MP | 67.73 → 67.23 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.

### Opening files on macOS 15

The 15 files contain the generated CPV-2 photo streams written to disk under extensionless names. The two orders each contribute two runs per version. Each run starts a separate process per input. The first open includes the file read and production Media constructor with an empty viewer cache. The filesystem cache stays enabled. Repeated opens can use the viewer cache. A repeat is the median of the next five opens. The test excludes executable launch, display conversion to Core Graphics and drawing. Full image dimensions and CRC32 agree on every open. Quick Look checks all output bytes independently.

Each input below shows the mean of four first opens and the mean of four repeat medians in milliseconds. The total is a sum across the 15 inputs. The total percentage compares the sums. Negative percentages mean less time.

| Input | First 1.3.9 | First 1.4.0 | Change | Repeat 1.3.9 | Repeat 1.4.0 | Change |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 72.736 | 81.748 | +12.390% | 0.552 | 0.542 | -1.905% |
| JPEG 24 MP progressive | 185.045 | 179.355 | -3.075% | 165.655 | 164.730 | -0.558% |
| JPEG 48 MP baseline | 117.767 | 126.348 | +7.287% | 117.123 | 115.491 | -1.393% |
| PNG 4 MP RGB | 18.386 | 20.401 | +10.962% | 0.082 | 0.085 | +4.028% |
| PNG 12 MP RGBA | 54.310 | 63.179 | +16.330% | 0.860 | 0.748 | -13.038% |
| WebP 4 MP lossless | 13.857 | 14.279 | +3.044% | 0.172 | 0.143 | -17.084% |
| WebP 12 MP lossy | 103.777 | 109.618 | +5.628% | 0.204 | 0.237 | +15.800% |
| HEIC 12 MP 8-bit | 144.954 | 127.049 | -12.352% | 0.121 | 0.085 | -29.882% |
| HEIC 48 MP 10-bit | 433.734 | 471.307 | +8.663% | 456.601 | 405.062 | -11.287% |
| AVIF 4 MP 8-bit | 139.583 | 134.081 | -3.942% | 0.127 | 0.091 | -27.902% |
| AVIF 12 MP 10-bit | 413.131 | 435.710 | +5.465% | 0.207 | 0.179 | -13.816% |
| JPEG XL 12 MP lossy | 140.253 | 115.971 | -17.313% | 0.138 | 0.132 | -4.792% |
| JPEG XL 24 MP lossless | 544.854 | 390.156 | -28.393% | 500.255 | 364.461 | -27.145% |
| BMP 12 MP | 24.760 | 26.036 | +5.152% | 15.133 | 16.514 | +9.121% |
| BMP 48 MP | 79.651 | 77.029 | -3.292% | 63.902 | 63.032 | -1.362% |
| **Total** | 2486.799 | 2372.267 | -4.606% | 1321.134 | 1131.531 | -14.352% |

The following table keeps the four runs separate. Runs 1 and 2 put the new version first in the four-process comparison for each file. Runs 3 and 4 put the old version first. Each cell is a sum over the 15 inputs in milliseconds. The median gives the middle of the four run totals. Relative variation is the population standard deviation divided by the mean.

| Operation | Version | Run 1 | Run 2 | Run 3 | Run 4 | Median | Relative variation |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| First | 1.3.9 | 2557.23 | 2443.31 | 2629.90 | 2316.75 | 2500.27 | 4.77% |
| First | 1.4.0 | 2813.94 | 2373.37 | 2214.97 | 2086.80 | 2294.17 | 11.57% |
| Repeat | 1.3.9 | 1384.56 | 1341.64 | 1286.21 | 1272.12 | 1313.93 | 3.40% |
| Repeat | 1.4.0 | 1359.68 | 1117.56 | 1055.82 | 993.07 | 1086.69 | 12.27% |

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.4.0) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52079739900)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files matched. The Windows updater selected the corresponding setup file for each architecture from 1.3.9 and skipped the update from 1.4.0.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.4.0-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.0/ClassicPhotoViewer-1.4.0-Windows-ARM64-source.zip) | 1718642 | `acb5a0a4ef300a28982ea219a9f3b4e43469d72b272ca3fbc6af617c072d5c78` |
| [ClassicPhotoViewer-1.4.0-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.0/ClassicPhotoViewer-1.4.0-Windows-x64-AMD64-source.zip) | 1720825 | `6a38d4ed14eb9145657f279d10c57b522c9f1a84a2f759a3a08f7db66c9a8772` |
| [ClassicPhotoViewer-1.4.0-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.0/ClassicPhotoViewer-1.4.0-macOS-Apple-silicon-arm64-source.zip) | 1563912 | `45da07529774e81ece15a8c340d37302ae8222210ec2182c1171f77e477afbf5` |
| [ClassicPhotoViewer-1.4.0-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.0/ClassicPhotoViewer-1.4.0-macOS-Apple-silicon-arm64.pkg) | 6046252 | `689caa682ca0180361ee4f2ed11b2767b15b8a78b7338013c024ec3211619255` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.0/ClassicPhotoViewerSetup-arm64.exe) | 12650496 | `1e23f0e3479c1a373f3a650b4082848e4989b3a637f6a75ed64378fac89ff3b6` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.0/ClassicPhotoViewerSetup.exe) | 13547008 | `97134b548099915ad6c0c7730eb6ff07f7d35325b81b98ca59eb8e0ed049910e` |
