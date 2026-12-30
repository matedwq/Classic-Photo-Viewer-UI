# Stage 68 · Classic Photo Viewer UI 1.6.3

[Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.6.3) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage68-1.6.3) · [Roadmap](ROADMAP_AFTER_1.6.0.md)

Windows x64 (AMD64), Windows ARM64 and macOS 15 or later on Apple silicon (arm64) share the project's native C++23 decoders. CPV-2 remains the default benchmark. CPV-3 stays selectable. The [shared decoder and Windows build](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/934ef9561870b0d3ffe9bba2974af125278200327cac42c125d44444359aeb3f) and [final Mac build](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/e35b6c9654a06b6634b3ddd5bc7d5884984cbc7570642f222d04421d9ce9f4de) use the same decoder sources. The final Mac product change was confined to presentation storage on Apple silicon. The Windows source packages retained the exact compiled sources.

## Performance against 1.6.2

Each row compares two CPV-2 Standard runs per version, in the order 1.6.2, 1.6.3, 1.6.3, 1.6.2 on the same hosted machine. Each percentage compares arithmetic means of scores. Higher is better. The [112 per-format comparisons](stage68-performance.csv) include throughput in GPix/s and times in milliseconds. Runs on separate machines are independent. These measurements do not establish the same speed changes on a physical Mac or Snapdragon PC.

| Host | Photos | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | +2.88% | +0.16% | -5.08% | +1.78% |
| Windows ARM64 | +1.53% | +2.64% | +2.65% | +1.75% |
| macOS 15 arm64 | +1.43% | -27.61% | -37.81% | -6.60% |
| macOS 26 arm64 | +24.89% | +2.77% | -4.24% | +19.24% |

On the macOS 15 Apple silicon runner, preparing and handing off all 12 frames of an animation with three frames of lookahead took 12.7% less time for GIF, 28.7% less for animated WebP and 17.4% less for APNG. For all three formats the 95th percentile also improved. The corresponding macOS 26 medians rose by 13.8%, 13.4% and 14.6%. These are measurements of work per cycle. The viewer preserves the original playback delays.

On macOS 26 the median for a 12 MP baseline JPEG fell from 35.68 to 27.56 ms in the 40-sample comparison, a 22.8% reduction. The 95th percentile fell from 50.92 to 41.68 ms. Seven of eight process pairs were faster. Larger JPEG results varied. In CPV-2 the 24 MP progressive case fell from 195.58 to 135.48 ms, while the 48 MP baseline case rose from 75.53 to 86.44 ms.

CPV-2 measures decoders separately from the Mac display queue. The final macOS 15 job recorded lower thumbnail and animation scores. The same animation workload ranged from −37.81% to +3.05% across three jobs. The Windows AMD64 animation score fell 5.08% on the first host and rose 0.77% in a separate eight-run comparison. For the 26-file RAW set, median-based opening times increased by 9.6% on macOS 15 and 2.8% on macOS 26. They changed by less than 1% on either Windows host. These hosted tests do not show a consistent decoder speedup across machines.

The CPV-2 memory figures are the mean of the two process peaks for each build. They include benchmark data and buffers across cases.

| Job | Reported processor | 1.6.2 mean peak, MiB | 1.6.3 mean peak, MiB |
| --- | --- | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V45 96-Core Processor | 538.2 | 538.0 |
| Windows ARM64 | Cobalt 100 | 544.7 | 545.0 |
| macOS 15 arm64 | Apple M1 (Virtual) | 805.5 | 759.2 |
| macOS 26 arm64 | Apple M1 (Virtual) | 902.2 | 902.0 |

Each animation comparison uses the same generated input for the two versions. In the surface test, the timings include all 12 frames and all 11 advances, with no frame dropping. The following [preparation and advance probe](../tools/stage55_motion.cpp) times 36 cycles per build. It excludes surface creation and the cost of reading back a frame. In particular, preparing a GIF up front counts towards this measurement while later expansion on demand may fall outside the timer. The surface tests below include the creation of display images and better represent total viewer work. All values are medians. Lower times are faster.

| System | GIF, ms | Animated WebP, ms | APNG, ms |
| --- | ---: | ---: | ---: |
| macOS 15 | 1.652 → 3.193 (+93.3%) | 10.021 → 11.364 (+13.4%) | 24.734 → 22.090 (-10.7%) |
| macOS 26 | 1.113 → 2.419 (+117.4%) | 6.444 → 7.172 (+11.3%) | 23.494 → 19.689 (-16.2%) |

## Paired frame handoff on macOS 15

The [macOS 15.8.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52791984440) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 41.747 → 34.920 (-16.4%) | 68.156 → 50.942 (-25.3%) | 6 |
| PNG 12 MP | 38.314 → 40.749 (+6.4%) | 57.029 → 56.629 (-0.7%) | 6 |
| WebP 12 MP | 79.915 → 84.108 (+5.2%) | 102.492 → 99.591 (-2.8%) | 3 |
| GIF | 3.849 → 2.782 (-27.7%) | 6.125 → 3.808 (-37.8%) | 8 |
| Animated WebP | 14.582 → 17.970 (+23.2%) | 33.753 → 44.984 (+33.3%) | 3 |
| APNG | 28.211 → 29.066 (+3.0%) | 45.571 → 44.320 (-2.7%) | 3 |
| GIF decoder | 1.298 → 1.352 (+4.2%) | 2.082 → 2.004 (-3.7%) | 3 |
| WebP animation decoder | 7.928 → 9.418 (+18.8%) | 13.442 → 14.181 (+5.5%) | 2 |
| APNG decoder | 24.058 → 23.511 (-2.3%) | 40.839 → 32.652 (-20.0%) | 3 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 0.730 → 2.756 (+277.4%) | 2.946 → 0.001 (-100.0%) | 0.040 → 0.025 (-36.3%) |
| Animated WebP | 5.124 → 5.752 (+12.2%) | 0.004 → 0.006 (+54.0%) | 9.203 → 12.394 (+34.7%) |
| APNG | 19.282 → 19.142 (-0.7%) | 0.006 → 0.004 (-33.4%) | 9.006 → 10.015 (+11.2%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Paired frame handoff on macOS 26

The [macOS 26.7.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52791984471) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 35.680 → 27.557 (-22.8%) | 50.919 → 41.681 (-18.1%) | 7 |
| PNG 12 MP | 35.297 → 36.926 (+4.6%) | 40.234 → 47.068 (+17.0%) | 2 |
| WebP 12 MP | 68.528 → 72.348 (+5.6%) | 84.598 → 90.661 (+7.2%) | 3 |
| GIF | 1.934 → 1.522 (-21.3%) | 2.582 → 2.359 (-8.6%) | 6 |
| Animated WebP | 6.842 → 7.706 (+12.6%) | 10.701 → 11.712 (+9.4%) | 5 |
| APNG | 25.576 → 21.380 (-16.4%) | 31.285 → 25.718 (-17.8%) | 7 |
| GIF decoder | 1.057 → 0.936 (-11.4%) | 1.671 → 1.484 (-11.2%) | 6 |
| WebP animation decoder | 3.721 → 3.983 (+7.1%) | 5.934 → 6.316 (+6.4%) | 4 |
| APNG decoder | 19.382 → 17.202 (-11.3%) | 23.079 → 22.511 (-2.5%) | 7 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 0.552 → 1.494 (+170.8%) | 1.299 → 0.001 (-99.9%) | 0.047 → 0.030 (-36.0%) |
| Animated WebP | 3.102 → 3.163 (+2.0%) | 0.003 → 0.004 (+18.1%) | 3.734 → 4.720 (+26.4%) |
| APNG | 20.160 → 16.985 (-15.7%) | 0.005 → 0.003 (-46.9%) | 5.226 → 3.981 (-23.8%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage68-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52791984440) | GIF | 2.880 → 2.514 (-12.7%) | 4.954 → 4.161 (-16.0%) | 2.275 → 0.032 (-98.6%) | 6 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52791984440) | WebP | 14.078 → 10.043 (-28.7%) | 21.715 → 16.499 (-24.0%) | 9.348 → 5.242 (-43.9%) | 8 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52791984440) | APNG | 26.476 → 21.878 (-17.4%) | 38.096 → 32.381 (-15.0%) | 8.970 → 5.595 (-37.6%) | 8 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52791984471) | GIF | 1.307 → 1.488 (+13.8%) | 3.566 → 2.808 (-21.2%) | 0.860 → 0.043 (-95.0%) | 3 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52791984471) | WebP | 6.132 → 6.954 (+13.4%) | 9.397 → 12.257 (+30.4%) | 3.032 → 3.520 (+16.1%) | 3 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52791984471) | APNG | 18.658 → 21.375 (+14.6%) | 30.978 → 41.859 (+35.1%) | 2.887 → 3.170 (+9.8%) | 3 |

## Earlier Apple qualification

The first [macOS 15 run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52775986994) and [macOS 26 run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52775986990) used the final shared decoders before the Apple presentation queue could recycle a retired buffer. This extra set is kept separate. The two qualifications used different runners. The CPV-2 benchmark does not use the presentation queue and its input data, timing and scoring were unchanged.

| Host | CPV-2 animation score change | 12 MP JPEG median, ms | GIF median, ms | Animated WebP median, ms | APNG median, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | −5.99% | 30.312 → 26.324 | 3.068 → 2.173 | 12.124 → 13.376 | 24.767 → 23.396 |
| macOS 26 | +18.18% | 47.664 → 39.489 | 2.150 → 1.936 | 10.456 → 11.151 | 29.295 → 27.088 |

The four time columns use the retained-frame probe. Holding all 12 pictures prevents reuse, so this test isolates the cost of preparing the first batch and producing all display surfaces. The rolling queue test allows an allocation to become available after a picture is released. GIFs made of opaque replacement frames can take longer to prepare and need less work at each advance. Both effects are included in the viewer totals.

### Variation across macOS 15 jobs

Three machines ran the same decoder benchmark with identical CPV-2 workloads. The [intermediate job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52787551404) completed the tests and timed comparison, then failed to compile a new standalone lifetime check because its compiler configuration did not expose std::jthread. The test now joins its worker threads explicitly. The final job reran the complete suite with the same application sources as the intermediate job. Only the final job supplied the Mac installer.

| macOS 15 run | Photos | Thumbnails | Animation | Overall | Animation scores A1, B1, B2, A2 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Initial | +3.03% | -3.26% | -5.99% | +1.44% | 233166, 222196, 221328, 238620 |
| Intermediate | +1.55% | +8.10% | +3.05% | +2.42% | 186925, 175525, 185135, 163056 |
| Final | +1.43% | -27.61% | -37.81% | -6.60% | 143082, 82034, 126466, 192176 |

The [individual timings and scores](stage68-mac15-comparisons.csv) show substantial variation within the final job. The two 1.6.2 animation scores differed by 34%. The two 1.6.3 animated WebP medians were 29.32 ms and 11.61 ms. The measurements do not identify the cause of this variation. They do not demonstrate a consistent speedup of the CPV-2 decoder workload on macOS 15. The rolling queue measures the separate presentation work that benefits from buffer reuse.

## Windows AMD64 repeat

The first Windows x64 test on AMD EPYC 9V45 96-Core Processor showed lower GIF and lossless JPEG XL throughput. An [independent repeat](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52781716711) on AMD EPYC 7763 64-Core Processor rebuilt both pinned versions and ran CPV-2 in the order A B B A B A A B. The table keeps the two comparisons separate. The score rows use average throughput scores. Positive percentages mean higher throughput. Lower decoder times are better.

| Test | Original job | Repeat |
| --- | ---: | ---: |
| Photo score | 29,229 → 30,070 (+2.88%) | 19,604 → 19,643 (+0.20%) |
| Thumbnail score | 39,749 → 39,811 (+0.16%) | 25,416 → 25,663 (+0.97%) |
| Animation score | 204,366 → 193,987 (-5.08%) | 132,986 → 134,013 (+0.77%) |
| Overall score | 36,610 → 37,263 (+1.78%) | 24,364 → 24,445 (+0.33%) |
| GIF 800 x 600, mean of medians in ms | 1.236 → 1.471 (+19.05%) | 2.090 → 2.043 (-2.25%) |
| Animated WebP 1080p, mean of medians in ms | 6.879 → 6.794 (-1.24%) | 9.978 → 9.962 (-0.17%) |
| APNG 1080p, mean of medians in ms | 16.798 → 16.717 (-0.48%) | 24.970 → 25.089 (+0.48%) |
| JPEG XL 24 MP lossless, mean of medians in ms | 51.706 → 59.280 (+14.65%) | 87.683 → 88.769 (+1.24%) |

## Camera files

* Canon CR3 and C-RAW can locate a single sample through either stco or co64. Each track must fit entirely inside its own media box. The seek reader and the full decoder share the offset checks.
* Nikon High Efficiency and High Efficiency Star accept the recorded slice height for the supported 14-bit profile. The reader follows one to 64 precincts per slice, bounded comments and up to 15 zero alignment bytes outside the codestream. It rejects nonzero padding.
* A lossless Sony ARW can use tile offsets and lengths without a redundant strip. The Pixel Shift reader accepts already assembled 14-bit RGGB ARQ rasters with matching profiles for ILCE-7RM3, 7RM3A, 7RM4, 7RM4A and 7RM5. It checks the crop, levels, directory and all non-overlapping strips before reading 32 rows at a time. The two green readings stay separate until their sum is available. This does not merge a group of exposures or implement the 16-exposure super-resolution workflow.
* Fujifilm RAF can use its own sensor directory if the optional JPEG or its EXIF cannot be read. The thumbnail fallback covers supported Bayer and X-Trans mosaics. The retained set includes GFX 50R and 50S captures. It does not establish coverage of every GFX mode.
* Panasonic RW2 and Leica RWL can address compatible packed sensor data through a single TIFF strip. Version 8 retains its stripe offsets. On supported Hasselblad 3FR and FFF files the reader recognises a compressed strip ending at EOI even when TIFF data follows it. The directory can also store the uncompressed byte count.
* A missing size in a Sigma X3F preview can be recovered from a valid JPEG header. A damaged optional contact sheet no longer invalidates the sensor section. The colour guide still depends on the available preview.
* Linear RGB DNG accepts supported separate component strips and tiles. The decoder checks each plane and handles a short last strip. It can read selected 12- and 14-bit lossless JPEG streams in 16-bit storage. The high-resolution RGB allowance applies to bounded layouts. Results on Apple and Samsung files apply to the tested linear images. Vendor-specific multi-shot reconstruction, local tone mapping and camera processing are outside this test.
* The shell tries the available, suitable previews first. When the JPEG is unavailable, supported mosaics above 16 and up to 48 Mi pixels can be reduced directly from calibrated samples without creating a full BGRA image. This path covers NEF, RAF, ARW, RW2, RWL and CR3 without a separate reduced CRX track. Input and work budgets still apply. This fallback needs more I/O and CPU time than a usable embedded preview.

## JPEG and animation

The sequential JPEG decoder can combine DC Huffman lookup, amplitude and a following short end-of-block code. It keeps the checked reader for markers, stuffing and the end of the input. On Apple silicon the entropy reader can use two spare workers for large images within the existing process-wide limit. The reader writes into bounded batches and joins them on truncated scans as well as complete scans. The ARM64 IDCT uses ordered double-precision products for blocks with variation along a single axis.

On Apple silicon the GIF decoder can expand a small complete batch of opaque replacement frames alongside LZW decoding. This trades preparation time and up to 24 MiB of retained BGRA pixels for less work at frame changes. Direct row reuse compares every index in the row. Animated WebP can compare repeated bit rows at different bit offsets on ARM64. APNG can reuse the inflater's proof of a repeated filtered row for the None and Sub filters. No frames, delays, disposal steps or colour channels are discarded by these shortcuts.

## Camera timings

The [paired camera job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52775986964) tests the six [Kodak K25 captures](stage60-colour.json) and [26 additional RAW files](stage60-camera-inputs.jsonl). The latter cover nine formats using copies verified by size and SHA-256 against the [1.5.4 ledger](stage59-cameras.csv). This is the same 26-file set as in the 1.6.0 timing report. The measurements compare the two versions running on the same machine with the same samples. Comparing these absolute numbers with an earlier report would mix different files and hosts.

The camera probe runs A B B A B A A B on each file. Each value is the geometric mean of per-file medians, in ms. Lower values are faster. File transfer, loading the file into memory and output hashing are excluded. The thumbnail request uses a 256 px bound and precedes full display.

| System | K25 open | K25 thumbnail | Other RAW open | Other RAW thumbnail |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2.228 → 2.226 (-0.1%) | 3.238 → 3.220 (-0.6%) | 238.605 → 238.269 (-0.1%) | 16.228 → 16.078 (-0.9%) |
| Windows ARM64 | 2.454 → 2.452 (-0.1%) | 3.277 → 3.291 (+0.4%) | 165.833 → 166.065 (+0.1%) | 19.455 → 19.474 (+0.1%) |
| macOS 15 arm64 | 1.208 → 1.207 (<0.1% faster) | 1.668 → 1.634 (-2.0%) | 184.440 → 202.068 (+9.6%) | 14.340 → 14.594 (+1.8%) |
| macOS 26 arm64 | 1.399 → 1.330 (-4.9%) | 1.824 → 1.792 (-1.7%) | 203.478 → 209.157 (+2.8%) | 15.505 → 15.792 (+1.8%) |

All 26 sensor hashes agreed with the saved sensor buffers on all hosts. Within each comparison both versions produced the same display and thumbnail fingerprints. The six K25 captures matched the calibrated 1.6.0 reference for both versions. The [time and digest records](stage68-camera-timings.json) include the individual measurements.

## Sensor integrity and camera layouts

The [sensor ledger](stage68-sensors.csv) records 399 distinct files by SHA-256. On Linux x64, 390 original inputs and controls were available for direct sensor comparison, display and a 256 px thumbnail. All matched their saved sensor, display and thumbnail fingerprints. The 390 files contain 363 distinct sensor buffers by SHA-256. A subset of 67 also passed the five requests at 96, 128, 256, 512 and 1,024 px. The ledger gives separate fingerprints for each of these requests.

* The starting set consists of 358 [retained sensor records](stage60-camera-replay.csv). IDs from 100000 onward are 41 additional public inputs. They include 20 DNG colour targets, some with identical sensor content in different files. The controls are not counted as distinct camera captures. Before-and-after comparisons for these 41 used a 1.6.2 executable. Historical reference rows use the recorded display, thumbnail and unpacked samples.
* 9 originals could not be downloaded from raw.pixls.us in this run. The [public corpus retries](stage68-public-rechecks.csv) overlap with the sensor set. Counts in this report must not be added to infer a number of unique photos. Collection targets of 100 originals per format have not been met for all rare cameras.
* 56 inputs also matched a direct comparison with LibRaw 0.22.2 through rawpy 0.28.0. The independent reader was only used in the test environment. RGB checks compare the three image channels and ignore an unused fourth storage slot. The program, installers and benchmark do not use this reader.
* A [separate C++23 check](../tools/stage68_sof3_reference.cpp) read the actual lossless RGB JPEG strips for Galaxy S22 Ultra and S23+ and the tiles for iPhone 12 Pro and 12 Pro Max. It reads one bit at a time with its own prefix trees and row predictors. The tile checks reassembled rows in display order and applied the recorded linearisation table when present. The SHA-256 of all four RGB buffers matched the native sensor output. Samsung S23+ and iPhone 12 Pro Max have modular predictor wraps in their respective code ranges. The external reader reported errors on those two files.
* A [separate C++23 reader for the Sigma controls](../tools/stage68_x3f_reference.cpp) reconstructed all three encoded layers in four Quattro captures. It first decodes the residuals bit by bit, then computes separate sums for each parity. All four RGB16 buffers matched by SHA-256, including the uncorrected sites in sd Quattro 6756. The check takes a complete sensor SECi section on standard input. The byte offset and length pairs are 14,410,396 and 42,772,032 for ID 1111, 4,815,040 and 45,986,080 for 2494, 17,766,760 and 36,768,928 for 5540, and 4,634,400 and 41,506,336 for 6756.
* The external reader also populates unsampled red and green sites on 6756. At stored sites it differed on 30,547 red, 30,532 green and 61,168 blue values. Every difference falls on the regular grid of attenuated sites handled in the viewer's development step. All other sampled positions agree. This verifies the encoded samples separately from the correction of these sites. It does not establish a colour match to the manufacturer's rendering. External references are also incomplete for some Nikon HE and Sony modes.
* All [21 in-memory layout controls](stage68-layouts.csv) opened and produced a thumbnail. The tests changed metadata or storage layout on copies of verified inputs and left the sensor payload unchanged. 19 of these layouts did not yield a sensor buffer in 1.6.2. All 21 now unpack exactly the original sensor words. Full display matched the unmodified source on 20. On Sigma SD14 sample 4462, disabling the optional RGB contact sheet changes the colour guide. The mean absolute channel difference was 3.42 out of 255, with a 95th percentile of 6. The original SD14 file retains its previous pixels.
* For Sony ARQ, a local generated data source supplied known RGGB samples for five camera profiles. Every red and blue code and the sum of both green codes matched at every site. The ILCE-7RM3 control used the retained real header for file 3255. The other four used derived headers and two strips in reverse file order. Maximum individual reads were 2,048,000 bytes at 8,000 × 5,320 and 2,457,600 bytes at 9,600 × 6,376. These tests do not replace full real captures for the new ARQ bodies.
* [Native generated cases](../tests/stage68_tests.cpp) cover 8-, 12- and 16-bit separate RGB strips, raw and deflate, the last short strip, overlap and truncation, ARQ bounds, Nikon slice lengths and malformed padding, JPEG header dimensions, both sparse IDCT axes and odd-height JPEG scans against serial decoding.

## Public file regression

The [general replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52775986965) covered a manifest of 2,736 distinct files. With local and alternative copies verified by length and SHA-256, 2,647 matched their recorded outcomes. 89 sources remained unavailable. Outcome matching includes known partial images, previews and rejections.

The [animation replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52775986970) verified all 1,864 distinct inputs, consisting of 681 GIF, 651 animated WebP and 532 APNG files. The native and serial paths agreed over 112,439 frames. The checks cover frame order, timing, compositing, loop behaviour and five thumbnail sizes. This real-file replay ran on Linux x64. Both Apple hosts ran the portable suite and the Mac-specific application and frame presentation tests.

A [second full replay on macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52780165423) exercised the Apple silicon viewer paths. All 1,864 verified files passed the same comparisons, including every frame and the retained thumbnail fingerprints.

## Native regression and package checks

| Job | Hosted targets | CTest executions | Failures | Skips |
| --- | --- | ---: | ---: | ---: |
| [Windows](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52775987028) | x64 and ARM64 | 220 + 220 | 0 | 0 |
| [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52791984440) | Apple silicon | 216 | 0 | 0 |
| [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52791984471) | Apple silicon | 216 | 0 | 0 |
| [Linux](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52775987028) | x64 and ARM64 | 214 + 214 | 0 | 0 |
| **All six jobs** | | **1,300** | **0** | **0** |

The [Windows shipping kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52775986987) and Mac kits compiled outside the development tree. Only the English README changed in the Windows kits after compilation. Both Mac systems tested the final revision independently. Each export was checked file by file. The Windows checks cover installation tests, architecture, version resources, diagnostic privacy and byte equality of the embedded viewer, thumbnail DLL and uninstaller. The macOS package was built on macOS 15 with a 15.0 minimum target. Its payload matches the tested application, including the arm64 Quick Look extension. No interactive installation on a physical device was performed.

The Windows installers are unsigned. The macOS app and extension have ad hoc signatures. The installer is not notarised.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.6.3) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52800606629)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.6.2 and skipped the update from 1.6.3.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.6.3-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.3/ClassicPhotoViewer-1.6.3-Windows-ARM64-source.zip) | 1901033 | `521674802f36689148fa79be73cc15aba437e35e0025f42fcd70f3d8d4ce4f29` |
| [ClassicPhotoViewer-1.6.3-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.3/ClassicPhotoViewer-1.6.3-Windows-x64-AMD64-source.zip) | 1903654 | `393a738ed1422853e8410c3b135553d531f122525d9798e279c53ca24f80c383` |
| [ClassicPhotoViewer-1.6.3-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.3/ClassicPhotoViewer-1.6.3-macOS-Apple-silicon-arm64-source.zip) | 1755081 | `3d15fc1951aab92e90dbd5efc7c86d120839463fffc0ae6a8e9ea6f5307e9af8` |
| [ClassicPhotoViewer-1.6.3-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.3/ClassicPhotoViewer-1.6.3-macOS-Apple-silicon-arm64.pkg) | 6248433 | `d00a1961426aa3322c39961bc739f7682614036ef30c63353bb4c68d63873033` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.3/ClassicPhotoViewerSetup-arm64.exe) | 13427200 | `017ddd8c7e8b1a0f0ab0580af93e60051e6bc88ee6a2335aa79212975606d4ef` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.3/ClassicPhotoViewerSetup.exe) | 14138368 | `18dc26afe97accfb47c53889526b2a393372e120e16a1da45d5f5606e7d97fbb` |
