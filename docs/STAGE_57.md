# Classic Photo Viewer UI 1.5.2 · Stage 57

[Roadmap](ROADMAP_AFTER_1.5.0.md) · [Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.5.2) · [Build instructions](RELEASE_1.5.2_README.md#build-the-self-contained-source)

## What changed

* All nine reference AVIF sequences now play to the end of their first loop. This includes all 95 frames of Chimera, a separate alpha track with hidden frames, and a split frame whose poster and two presentations are now readable.
* The viewer can recover complete image rows or a reduced view from more damaged JPEG, JPEG 2000 and WebP inputs. It respects explicit JBIG2 masks in scanned PDF files. The page and thumbnail now show the text over the original background.
* All 1,234 registered checks passed across six builds. Automatic playback matched the scalar reference on 112,439 GIF, WebP and APNG frames. Additional public and private input checks, including the 73 local follow-ups to the online run, are described below.

## Mac performance summary

All comparisons are 1.5.1 → 1.5.2. The hosted Macs reported Apple M1 (Virtual), macOS 15.8.3 and 26.7.3. Lower times are better. First display is the geometric mean of medians across 15 inputs. Frame lateness covers 144 transitions per system and version. It ends when the app publishes the new image. The screen's refresh time is outside that interval.

| Host | First photo at launch | Photo in ready window | First GIF at launch | Median frame lateness | p95 lateness |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 153.87 → 133.70 ms | 62.28 → 65.36 ms | 153.35 → 127.27 ms | 0.538 → 0.474 ms | 1.897 → 1.978 ms |
| macOS 26 | 391.12 → 342.41 ms | 152.25 → 152.01 ms | 379.52 → 290.06 ms | 0.281 → 0.331 ms | 1.287 → 1.558 ms |

On macOS 26 the first photo appeared 12.45% sooner at launch. Throughput scores rose 3.4% for photos and 1.7% for thumbnails. Workloads varied. Opening 15 generated files through the media constructor alone took 9.0% longer in aggregate on first access. The first opens of eight public HEIC files and eight JPEG XL files were within 1% of the previous release.

In a [second paired run](#paired-frame-handoff-on-macos-26) on macOS 26, the median time to prepare and hand twelve frames to Core Graphics fell by 13.0% for GIF, 23.1% for animated WebP and 16.3% for APNG. The WebP and APNG gains came mainly from creating display surfaces. This measures active work, excluding playback delays and physical display.

The **animation slowdown is not fully resolved**. On macOS 26 the four-run CPV-2 animation score fell 10.6%. The separate viewer timing for a 12-frame sequence improved 11.3% for APNG and 1.8% for WebP. GIF took 1.8% longer. Two frames arrived more than 5 ms late compared with one in 1.5.1. No frames were dropped in the timing check. On macOS 15 the overall score fell 4.4%, while first display at launch improved 13.1%. Individual measurements and the two run orders are recorded below.

## AVIF, HEIC and JPEG XL

### AV1 references, sample boundaries and alpha

The [AV1 decoder](../src/av1_inter.cpp) now stores the selected compound motion vector before testing its temporal distance for projection. Rejecting the second vector during storage could leave an older vector in the field and change entropy decoding in a later frame. The distance limit still applies when projecting the field. The eligibility test for above-neighbour chroma blending uses the block area, including 4×16 and 16×4 blocks.

The [AVIF player](../src/avif_playback.cpp) keeps the last presented alpha picture when a valid alpha sample updates only hidden references. A hidden picture never becomes the visible mask. A missing initial mask or an invalid sample still fails. A rewind resets prediction and mask state. For the split samples in `poc_b_506387278`, the parser can move a frame header and its first tile group to the adjoining packet only when the parsed OBU structure and storage boundaries allow it. It also isolates the primary poster.

The [nine sequences](../tests/stage57_sequences.py) produced **172 presentations and 45 thumbnails**. The [player probe](../tools/stage47_playback.cpp) compares the normal path to serial scalar decoding, including every frame's pixels, order and timing. Colour frames with no newly presented alpha retain the correct opacity.

| Sequence | Presented frames |
| --- | ---: |
| Chimera, 10-bit | 95 |
| alpha_video | 48 |
| animated_alpha_sample_without_shown_frame | 2 |
| poc_b_506387278 | 2 |
| Five colours sequences, including 12-bit, alpha and depth | 25 |

For Chimera a separate reference check compared the native YUV 4:2:0 planes to the output of an independent AV1 decoder through FFmpeg on Linux. All 18,468,000 ten-bit samples matched across 95 frames with film grain disabled. A second comparison with film grain enabled also matched. This is an external test only. The viewer, thumbnail handlers and benchmark use the project's own C++23 implementations.

The [AVIF subset](stage47-public.jsonl) produced an image and all five sizes on 77 of 79 inputs, up from 76. Only `poc_b_506387278` changed, gaining a 128×64 image. Two grids still fail validation. One shares a colour tile with a monochrome alpha grid, the other also refers to an auxiliary as a colour input. This run does not certify arbitrary layered AV1 streams.

### Other image sequences and zoom

* The [HEVC player](../src/heif_playback.cpp) reuses decoded planes only for the exact referenced picture. It keeps the key picture immutable and bounds the additional cached intermediate to 4,194,304 pixels and 24 MiB. The [HEIF replay](../tests/stage46_tracks.py) checks 632 presentations from 21 sequences, 105 pairs of seekable and memory thumbnails, and a predicted still against recorded pixels, dimensions and timing. Alpha, depth, gain-map, clean aperture, tile and layer validation also run in the native suite. Arbitrary enhancement layers are outside this evidence.
* JPEG XL playback can own the supplied byte buffer for progressive refinement and animation. It avoids an extra compressed copy while retaining input for later frames. All 27 additional [JPEG XL cases](stage47-public.jsonl) matched their expected playback, including the three animations of 48, 36 and 60 frames and a final progressive refinement. The 27 records and the 100-file corpus below share 19 digests. All 108 distinct files preserved their first-view and five thumbnail results from 1.5.1.
* The [magnification probe](../tools/stage57_zoom.cpp) checks full-resolution bytes against the serial reference and compares four adjacent tiles with a single request. It samples the top left, centre and bottom right at 4×, 8× and 16×. All 131 decoded inputs passed 1,179 viewport checks, covering 77 AVIF, 21 HEIC, 27 JPEG XL and six still WebP files. The two invalid grids above failed before rendering. This measures the C++ viewport and excludes operating-system scaling and physical screen output.

## Native performance changes

Apple silicon can overlap the entropy scan and inverse DCT for eligible full-resolution baseline JPEGs from 2,097,152 through 16,777,216 pixels. The other scan modes and scalar path retain the original execution policy. NEON paths use exact integer rounding for premultiplication, skip redundant writes to opaque pixels and accelerate three-channel PNG rows. The [Mac display path](../ports/macos-arm64/animation_surface.hpp) divides large frame conversions into bands of 262,144 pixels with up to three workers. The alpha checks can finish earlier on nonopaque data. The GIF and lossless WebP paths reduce palette and bit-reader work. Display deadlines, frame durations, disposal, output dimensions and the CPV-2 and CPV-3 workloads remain unchanged.

## Damaged files and PDF scans

A separate private collection had 65 entries. Archive checksums matched. That verifies the archived bytes, including damage already present when the archive was made. Version 1.5.1 displayed two partial JPEGs and produced no thumbnails. The new display path produced 36 images and 36 thumbnails. Seven image payloads decoded fully and 29 yielded a partial result. Counts refer to files and include pairs of boxed and unboxed codestreams. No private files, paths or access details are distributed.

| Family | Complete pixel data | Partial | Rejected |
| --- | ---: | ---: | ---: |
| JPEG | 0 | 8 | 4 |
| JPEG 2000 | 4 | 15 | 0 |
| WebP | 3 | 6 | 6 |
| PNG and BMP labels with invalid file contents | 0 | 0 | 19 |

* JPEG 2000 now reads component-specific quantisation tables. Large images use bounded parallel wavelet reconstruction. The dimension and aggregate storage checks stay active. With a shortened single-layer, single-tile stream, recovery stops at a resolution with packets for every component. Eleven palette images have inferred mapping and uncertain colours. Four truncated streams expose a smaller image.
* JPEG recovery can stop at a complete scan or complete MCU rows. Still VP8 recovery requires a valid control partition and complete rows of coefficients. Missing coefficient rows are never invented. The decoder also accepts some complete images with damaged trailing metadata. Invalid headers and unusable prefixes still fail. Embedded icons inside unrelated data are excluded. The original bytes are never rewritten.
* In a separate single-page PDF, an explicit JBIG2 mask selected text and graphics from a foreground JPEG. Loading the foreground without that mask obscured the page. The [PDF interpreter](../src/document_print.inc) now composites the stencil with its decode polarity and supports filters in an array. The [bilevel decoder](../src/jbig2.inc) supplies one byte per pixel directly. JPEG reductions average coverage across each matching block, including partial edge blocks. The resulting page and thumbnail were visually compared with Poppler. On an eight-bit scale, the mean absolute channel error fell from 164.70 to 9.13 for the full view and from 164.38 to 8.01 for the thumbnail. The comparison uses the common area of the two renderings. Rounding, interpolation and antialiasing still differ.

## File-level regression

The tests in this section use the portable C++ core on Linux AMD64. They overlap, so adding the totals would count some files more than once. Size checks use 96, 128, 256, 512 and 1,024 pixel bounding boxes unless specified. Matching a recorded rejection means the input stayed unsupported or invalid.

| Motion family | Unique files | Frames per complete pass |
| --- | ---: | ---: |
| GIF | 681 | 39,771 |
| Animated WebP | 651 | 37,036 |
| APNG | 532 | 35,632 |
| **Total** | **1,864** | **112,439** |

[Playback verification](../tools/stage48_playback.cpp) compares the viewer path with the same project's serial scalar path at every frame and the first loop boundary. It checks dimensions, every BGRA byte, frame index, delay, presentation time, completed plays and finished state. The [image probe](../tools/stage42_replay.cpp) checks first display and thumbnail fingerprints, with the APNG player selected for animated PNGs. The [original set](stage48-motion.jsonl) and [prior additions](stage48-additional.jsonl) account for 1,485 files. The [Stage 55 manifest](stage55-motion.jsonl) adds 379, including 72 APNGs and 307 animated WebPs. Each file has a source URL, length and SHA-256. The six still images from the [WebP comparison page](../tests/p52_ytlr.csv) were decoded with thumbnails separately.

The scalar comparison checks agreement between the optimised viewer and the serial reference path. It does not establish conformance to an independent decoder for every possible animation.

* The [general corpus](../tests/compatibility_corpus.jsonl) matched all 2,736 expected outcomes for display or playback and a 256 px thumbnail. It covers 35,712,662,275 input bytes. Both paths returned images for 2,718 files. This includes 27 partial images, four base layers and two posters. The remaining 18 were expected rejections.

  The [four hosted jobs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52334726318) flagged 73 cases. Each shard deliberately reports failure if any file needs a second check. The hosted downloads had 57 transport failures on NRW and 14 RAW length mismatches. Local replay verified the original length and SHA-256 for all 71 and matched every expected result. Two lossless WebP inputs now report partial display consistently with their existing partial thumbnails. The images are 512×95 and 1×1. Both retained identical pixel fingerprints from 1.5.1 at display size and all five thumbnail sizes. The [expectations](../tests/compatibility_updates.json) and a second replay confirm the new status. This general photo run used the [pre-PDF revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/ce97614f49618412ed4ba87ea311c03f984946aec841faf00452596efb2f8470). The only subsequent product change concerns PDF masks and the shared JBIG2 renderer. All document and standalone JBIG2 records were repeated with the new renderer. The totals above include each item only once.
* For 100 JPEG XL inputs, the scalar and automatic paths matched at full size and the five thumbnail sizes, including 91 images and nine expected rejections. Playback checks on those 91 covered eight animations and two stills with progressive refinement. The scalar comparison allows up to 1,200 seconds for each file.
* [Nikon ND2](stage54-nd2.jsonl) matched the previous results across 106 distinct files totalling 12,561,171,475 bytes, including selected pages and five thumbnail sizes. The scientific, medical and texture replay matched all 1,193 sets of dimensions and fingerprints. Its main pass displayed 1,013 and produced 1,012 first-size thumbnails. The largest [XISF](stage43-xisf.jsonl) also passed the large-file thumbnail path.
* The [document comparison](stage53-documents.jsonl) preserved the expected output for 3,155 files, including 2,047 PDFs. It reproduced 2,599 displayed results and 556 rejections. This checks the recorded views of the files. It does not certify all pages or the fidelity of every font.
* The [vector and additional animation replay](stage51-vectors.jsonl) covered 1,443 records. The [artwork replay](stage52-artwork.jsonl) covered 256 inputs. The [layer set](stage52-layers.jsonl) covered 558 records and 773 original and derived cases, including recompressed and preview-stripped variants. There were 496 layered renders, 247 merged images, 21 previews, six regular images and three rejections.

## Native regression

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 209 | 0 |
| Windows ARM64 | 209 | 0 |
| macOS 15 arm64 | 205 | 0 |
| Linux x64 | 203 | 0 |
| Linux ARM64 | 203 | 0 |
| macOS 26 arm64 | 205 | 0 |
| **Total** | **1234** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

## Performance

The reference is 1.5.1. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.5.2. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 7763 64-Core Processor | 19004.14 → 19557.44 (+2.9%) | 23114.48 → 22884.74 (-1.0%) | 94829.13 → 92626.35 (-2.3%) | 22757.45 → 23210.09 (+2.0%) | 538.24 → 538.23 (-0.0%) |
| Windows ARM64 | Cobalt 100 | 26750.49 → 26735.21 (-0.1%) | 30568.55 → 30533.33 (-0.1%) | 136542.18 → 136019.88 (-0.4%) | 31909.45 → 31878.90 (-0.1%) | 543.60 → 544.83 (+0.2%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 37082.50 → 34920.92 (-5.8%) | 43876.61 → 44957.59 (+2.5%) | 164339.08 → 165186.26 (+0.5%) | 43742.40 → 41829.00 (-4.4%) | 784.82 → 790.62 (+0.7%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 40221.51 → 41577.67 (+3.4%) | 44937.87 → 45713.49 (+1.7%) | 178571.07 → 159569.17 (-10.6%) | 47195.33 → 47899.94 (+1.5%) | 907.93 → 908.25 (+0.0%) |

## Animation presentation on Apple silicon

The [AppKit check](../tools/stage55_clock.cpp) records each assignment of the front image in an instrumented build. The probe reads the index carried by the published surface since the worker can already be ahead of it. Pixel readback and checksums run after timing. It holds playback paused, then records when the front image changes relative to its scheduled deadline over two full loops. Both versions run twice each in A B B A order on each OS. Each row covers 48 transitions per version. The checks reject early transitions, missing frames, a changed frame while paused or mismatched frame CRCs across builds or loops. These are application publication times on hosted Macs. Physical panel scanout, refresh cadence and power use are outside this measurement. Lower is better.

| Host | Animation | Median lateness ms | p95 ms | Over 5 ms |
| --- | --- | ---: | ---: | ---: |
| macOS 15 | GIF | 0.774 → 0.483 (-37.6%) | 2.132 → 1.927 (-9.6%) | 0 → 0 |
| macOS 15 | WebP | 0.653 → 0.439 (-32.9%) | 1.905 → 0.847 (-55.5%) | 0 → 0 |
| macOS 15 | APNG | 0.284 → 0.512 (+80.2%) | 1.152 → 2.239 (+94.3%) | 0 → 0 |
| macOS 15 | **Combined** | 0.538 → 0.474 (-11.8%) | 1.897 → 1.978 (+4.3%) | 0 → 0 |
| macOS 26 | GIF | 0.265 → 0.349 (+31.7%) | 1.362 → 2.132 (+56.5%) | 1 → 2 |
| macOS 26 | WebP | 0.392 → 0.539 (+37.7%) | 1.237 → 1.558 (+26.0%) | 0 → 0 |
| macOS 26 | APNG | 0.172 → 0.272 (+57.7%) | 1.227 → 0.777 (-36.7%) | 0 → 0 |
| macOS 26 | **Combined** | 0.281 → 0.331 (+17.7%) | 1.287 → 1.558 (+21.0%) | 1 → 2 |

### Preparation and memory

The [split measurement](../tools/stage55_motion.cpp) uses the same three 12-frame CPV-2 sequences in native C++. Each version runs in four processes with nine measurements per sequence per process. The table compares the 1.5.1 and 1.5.2 viewer paths, including compact-frame expansion. Prepare includes the player and the first image. Active time sums preparation and the next eleven advances inside each run, with no waiting, drawing or hashing on the clock. RSS is the median resident size sampled with the player alive after the last frame. It includes allocator state from earlier sequences. CPV-2 timing in the separate table uses the public decoders and the unchanged benchmark rules. Both paths must match every recorded image digest. Expanding compact rows shifts some work to later frames on the worker queue. Percentage changes are omitted for baselines below 0.01 ms.

| Host | Sequence | Prepare ms | Eleven advances ms | Active median ms | Active p95 ms | RSS MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | GIF | 1.759 → 1.536 (-12.7%) | 0.707 → 0.611 (-13.5%) | 2.501 → 2.175 (-13.0%) | 12.458 → 4.360 (-65.0%) | 21.812 → 23.234 (+6.5%) |
| macOS 15 | WebP | 12.758 → 13.299 (+4.2%) | 2.115 → 2.261 (+6.9%) | 15.005 → 16.427 (+9.5%) | 21.233 → 21.351 (+0.6%) | 93.773 → 101.789 (+8.5%) |
| macOS 15 | APNG | 21.305 → 22.578 (+6.0%) | 2.325 → 2.640 (+13.6%) | 23.784 → 25.490 (+7.2%) | 30.180 → 68.500 (+127.0%) | 140.070 → 147.086 (+5.0%) |
| macOS 26 | GIF | 1.389 → 1.503 (+8.2%) | 0.775 → 0.817 (+5.5%) | 2.289 → 2.331 (+1.8%) | 9.602 → 4.682 (-51.2%) | 18.453 → 18.484 (+0.2%) |
| macOS 26 | WebP | 10.324 → 9.427 (-8.7%) | 3.084 → 3.259 (+5.7%) | 13.689 → 13.447 (-1.8%) | 22.851 → 19.479 (-14.8%) | 86.383 → 86.430 (+0.1%) |
| macOS 26 | APNG | 26.704 → 23.623 (-11.5%) | 3.323 → 3.485 (+4.9%) | 30.411 → 26.967 (-11.3%) | 69.533 → 34.684 (-50.1%) | 123.344 → 123.312 (-0.0%) |

## Paired frame handoff on macOS 26

An additional [macOS 26.7.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52341865183) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage57_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 33.948 → 27.450 (-19.1%) | 37.609 → 41.896 (+11.4%) | 7 |
| PNG 12 MP | 28.618 → 29.194 (+2.0%) | 31.161 → 31.566 (+1.3%) | 2 |
| WebP 12 MP | 63.892 → 63.362 (-0.8%) | 73.742 → 71.159 (-3.5%) | 3 |
| GIF | 1.671 → 1.453 (-13.0%) | 2.021 → 1.681 (-16.8%) | 7 |
| Animated WebP | 14.840 → 11.406 (-23.1%) | 17.576 → 13.827 (-21.3%) | 8 |
| APNG | 23.960 → 20.060 (-16.3%) | 27.997 → 25.487 (-9.0%) | 7 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 0.964 → 0.795 (-17.5%) | 0.678 → 0.616 (-9.2%) | 0.019 → 0.021 (+8.7%) |
| Animated WebP | 6.412 → 6.453 (+0.6%) | 1.675 → 1.597 (-4.7%) | 6.543 → 3.311 (-49.4%) |
| APNG | 15.275 → 14.850 (-2.8%) | 1.703 → 1.720 (+1.0%) | 6.729 → 3.456 (-48.6%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Time to first display

The [test entry point](../tools/stage52_paint.cpp) calls the original AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The test uses a disposable checkout. The release contains no timing entry point. The command-line test supplies a file at process entry. The deferred test supplies the name through a test environment variable and requests the file immediately after AppKit finishes launching. Earlier tests which passed the file on the command line could let AppKit request it ahead of the test callback. This version checks that there has been no earlier request. Compare versions within this run. It reports both the total time and the portion after the request. The ready-window test pumps the event loop for 350 ms before requesting the first file. For each scenario and input, eight fresh processes run in a balanced order. Each cell gives the median of four times in ms per version. Timing starts inside the C++ entry point and ends when the AppKit display call returns. The filesystem cache stays enabled. This excludes earlier loader work and physical monitor latency.

The summary is the geometric mean of 15 per-file medians. A separate pooled p95 uses the nearest rank across the 60 individual times per build and scenario. The additional GIF row covers its first frame and stays outside both aggregates. Lower times are better.

### macOS 15 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52338708494)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 129.13 → 115.19 (-10.79%) | 140.43 → 127.81 (-8.98%) | 37.37 → 38.48 (+2.95%) | 68.32 → 57.64 (-15.63%) |
| JPEG 24 MP progressive | 179.79 → 155.52 (-13.49%) | 265.65 → 234.69 (-11.65%) | 149.28 → 135.47 (-9.25%) | 135.67 → 150.88 (+11.21%) |
| JPEG 48 MP baseline | 138.53 → 122.82 (-11.34%) | 151.24 → 136.03 (-10.06%) | 64.45 → 63.36 (-1.68%) | 84.78 → 85.24 (+0.54%) |
| PNG 4 MP RGB | 120.63 → 105.03 (-12.94%) | 126.29 → 109.16 (-13.56%) | 32.38 → 31.81 (-1.75%) | 12.04 → 19.05 (+58.16%) |
| PNG 12 MP RGBA | 125.46 → 106.12 (-15.41%) | 134.55 → 118.70 (-11.78%) | 40.65 → 42.64 (+4.88%) | 72.52 → 56.76 (-21.73%) |
| WebP 4 MP lossless | 125.56 → 102.72 (-18.19%) | 139.46 → 107.89 (-22.63%) | 33.67 → 31.13 (-7.54%) | 7.33 → 8.84 (+20.63%) |
| WebP 12 MP lossy | 143.28 → 113.58 (-20.72%) | 170.90 → 162.19 (-5.10%) | 80.13 → 79.84 (-0.35%) | 96.57 → 113.82 (+17.86%) |
| HEIC 12 MP 8-bit | 125.89 → 130.80 (+3.89%) | 172.54 → 144.39 (-16.31%) | 74.55 → 71.72 (-3.80%) | 95.71 → 105.44 (+10.16%) |
| HEIC 48 MP 10-bit | 353.42 → 303.95 (-14.00%) | 433.55 → 360.38 (-16.88%) | 323.12 → 277.80 (-14.03%) | 291.90 → 277.41 (-4.96%) |
| AVIF 4 MP 8-bit | 164.05 → 134.61 (-17.94%) | 204.64 → 172.96 (-15.48%) | 100.99 → 99.32 (-1.66%) | 132.61 → 137.91 (+3.99%) |
| AVIF 12 MP 10-bit | 244.17 → 222.92 (-8.70%) | 272.76 → 260.91 (-4.35%) | 178.56 → 183.58 (+2.81%) | 204.82 → 207.35 (+1.23%) |
| JPEG XL 12 MP lossy | 131.68 → 123.39 (-6.30%) | 131.79 → 119.97 (-8.97%) | 36.40 → 43.28 (+18.88%) | 42.50 → 49.37 (+16.17%) |
| JPEG XL 24 MP lossless | 162.15 → 137.25 (-15.36%) | 149.05 → 125.07 (-16.09%) | 49.70 → 50.78 (+2.18%) | 50.59 → 44.78 (-11.48%) |
| GIF 800 x 600 | 153.35 → 127.27 (-17.01%) | 134.35 → 121.75 (-9.38%) | 31.75 → 35.70 (+12.46%) | 10.53 → 9.30 (-11.67%) |
| BMP 12 MP | 138.57 → 118.47 (-14.50%) | 127.35 → 113.63 (-10.78%) | 34.31 → 37.40 (+9.01%) | 23.16 → 23.56 (+1.71%) |
| BMP 48 MP | 138.97 → 113.82 (-18.10%) | 143.64 → 123.18 (-14.24%) | 45.62 → 44.42 (-2.63%) | 44.82 → 48.34 (+7.83%) |
| **Geometric mean** | 153.87 → 133.70 (-13.11%) | 172.06 → 150.41 (-12.58%) | 65.02 → 64.76 (-0.41%) | 62.28 → 65.36 (+4.95%) |
| **Pooled p95** | 322.75 → 290.13 (-10.11%) | 363.41 → 340.97 (-6.18%) | 263.81 → 260.24 (-1.35%) | 286.26 → 275.10 (-3.90%) |

The 64 launches with a command-line file generated 64 open requests in 1.5.1 and 64 in 1.5.2. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

### macOS 26 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52338708835)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 377.49 → 301.26 (-20.19%) | 638.32 → 545.66 (-14.52%) | 179.79 → 175.77 (-2.24%) | 93.64 → 96.84 (+3.42%) |
| JPEG 24 MP progressive | 462.02 → 397.94 (-13.87%) | 974.82 → 764.32 (-21.59%) | 428.25 → 406.16 (-5.16%) | 282.61 → 276.63 (-2.12%) |
| JPEG 48 MP baseline | 543.55 → 435.49 (-19.88%) | 1430.09 → 1391.48 (-2.70%) | 340.04 → 309.03 (-9.12%) | 471.79 → 452.23 (-4.15%) |
| PNG 4 MP RGB | 266.12 → 251.13 (-5.63%) | 257.90 → 293.79 (+13.92%) | 57.85 → 77.52 (+34.02%) | 62.44 → 53.19 (-14.82%) |
| PNG 12 MP RGBA | 303.64 → 280.65 (-7.57%) | 369.45 → 288.16 (-22.00%) | 146.64 → 113.19 (-22.82%) | 145.12 → 146.46 (+0.92%) |
| WebP 4 MP lossless | 274.34 → 246.52 (-10.14%) | 379.26 → 301.95 (-20.38%) | 94.17 → 61.38 (-34.82%) | 40.66 → 45.42 (+11.71%) |
| WebP 12 MP lossy | 292.87 → 275.87 (-5.80%) | 390.36 → 343.28 (-12.06%) | 175.50 → 140.11 (-20.17%) | 144.96 → 155.75 (+7.44%) |
| HEIC 12 MP 8-bit | 374.78 → 291.80 (-22.14%) | 433.80 → 427.85 (-1.37%) | 195.08 → 195.87 (+0.41%) | 121.07 → 141.07 (+16.52%) |
| HEIC 48 MP 10-bit | 1285.11 → 1062.64 (-17.31%) | 1426.03 → 1441.66 (+1.10%) | 492.60 → 498.61 (+1.22%) | 755.51 → 559.18 (-25.99%) |
| AVIF 4 MP 8-bit | 259.17 → 256.67 (-0.97%) | 516.00 → 371.71 (-27.96%) | 186.97 → 158.11 (-15.44%) | 140.52 → 138.93 (-1.13%) |
| AVIF 12 MP 10-bit | 394.40 → 364.01 (-7.71%) | 674.10 → 660.48 (-2.02%) | 365.30 → 387.51 (+6.08%) | 274.98 → 306.95 (+11.63%) |
| JPEG XL 12 MP lossy | 342.66 → 287.31 (-16.15%) | 398.61 → 398.25 (-0.09%) | 152.16 → 139.87 (-8.08%) | 78.26 → 85.10 (+8.73%) |
| JPEG XL 24 MP lossless | 392.63 → 354.76 (-9.64%) | 389.23 → 299.09 (-23.16%) | 182.44 → 145.12 (-20.45%) | 160.19 → 148.52 (-7.29%) |
| GIF 800 x 600 | 379.52 → 290.06 (-23.57%) | 229.86 → 229.49 (-0.16%) | 43.50 → 42.17 (-3.05%) | 20.38 → 18.02 (-11.55%) |
| BMP 12 MP | 446.16 → 368.73 (-17.35%) | 254.63 → 239.56 (-5.92%) | 89.04 → 84.20 (-5.43%) | 69.38 → 70.01 (+0.90%) |
| BMP 48 MP | 421.54 → 382.71 (-9.21%) | 529.50 → 522.40 (-1.34%) | 273.92 → 263.89 (-3.66%) | 267.13 → 269.17 (+0.76%) |
| **Geometric mean** | 391.12 → 342.41 (-12.45%) | 520.96 → 468.49 (-10.07%) | 190.91 → 175.19 (-8.24%) | 152.25 → 152.01 (-0.16%) |
| **Pooled p95** | 1193.11 → 915.25 (-23.29%) | 1462.64 → 1449.98 (-0.87%) | 489.87 → 491.84 (+0.40%) | 692.64 → 546.64 (-21.08%) |

The 64 launches with a command-line file generated 64 open requests in 1.5.1 and 64 in 1.5.2. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

## macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.5.1 → 1.5.2. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 | 1119.7 → 1223.0 (+9.22%) | 525.7 → 524.4 (-0.24%) | 213.1 → 222.9 (+4.59%) | 1154.4 → 1130.8 (-2.04%) |
| macOS 26 | 1324.3 → 1443.8 (+9.02%) | 503.2 → 545.3 (+8.36%) | 227.0 → 221.6 (-2.39%) | 1207.8 → 1177.3 (-2.52%) |

## Opening files through the Apple viewer

The [file probe](../tools/stage25_mac_io.cpp) opens each input through the viewer’s native Media constructor. Each case ran in both orders, one alternating group per input. This is a different measurement from decoding the entire in-memory CPV-2 suite or starting the viewer and drawing through AppKit. Times are in ms. SD is the population standard deviation across four run medians. The repeated p95 is the mean of the slowest of five opens in each run.

### macOS 15 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 47.20 → 57.23 (+21.3%) | 0.45 → 0.56 (+22.2%) | 0.50 → 0.70 (+41.3%) | 0.02 → 0.08 |
| JPEG 24 MP progressive | 152.77 → 155.47 (+1.8%) | 146.48 → 132.89 (-9.3%) | 156.64 → 148.27 (-5.3%) | 8.69 → 9.91 |
| JPEG 48 MP baseline | 62.86 → 62.58 (-0.4%) | 57.41 → 58.05 (+1.1%) | 61.14 → 65.66 (+7.4%) | 3.55 → 5.14 |
| PNG 4 MP RGB | 17.14 → 11.76 (-31.4%) | 0.07 → 0.07 (-4.3%) | 0.10 → 0.12 (+20.4%) | 0.02 → 0.02 |
| PNG 12 MP RGBA | 31.59 → 35.33 (+11.8%) | 0.61 → 0.64 (+5.8%) | 0.67 → 0.73 (+8.5%) | 0.03 → 0.06 |
| WebP 4 MP lossless | 11.65 → 8.98 (-22.9%) | 0.14 → 0.15 (+12.0%) | 0.50 → 0.23 (-53.0%) | 0.03 → 0.04 |
| WebP 12 MP lossy | 86.19 → 101.01 (+17.2%) | 0.21 → 0.20 (-4.6%) | 0.31 → 0.28 (-9.3%) | 0.08 → 0.08 |
| HEIC 12 MP 8-bit | 87.44 → 94.66 (+8.3%) | 0.06 → 0.08 (+19.9%) | 0.10 → 0.12 (+13.0%) | 0.01 → 0.03 |
| HEIC 48 MP 10-bit | 266.16 → 290.04 (+9.0%) | 269.93 → 281.56 (+4.3%) | 304.53 → 294.94 (-3.2%) | 22.03 → 31.70 |
| AVIF 4 MP 8-bit | 92.33 → 101.73 (+10.2%) | 0.04 → 0.06 (+57.1%) | 0.15 → 0.14 (-12.6%) | 0.01 → 0.02 |
| AVIF 12 MP 10-bit | 175.13 → 178.63 (+2.0%) | 0.13 → 0.13 (+1.0%) | 0.17 → 0.20 (+18.4%) | 0.01 → 0.00 |
| JPEG XL 12 MP lossy | 20.85 → 20.44 (-2.0%) | 0.10 → 0.12 (+16.4%) | 0.16 → 0.16 (-1.9%) | 0.00 → 0.02 |
| JPEG XL 24 MP lossless | 24.74 → 30.77 (+24.4%) | 22.87 → 23.54 (+2.9%) | 29.57 → 26.82 (-9.3%) | 1.74 → 0.39 |
| BMP 12 MP | 10.42 → 19.67 (+88.8%) | 6.54 → 6.00 (-8.3%) | 6.76 → 6.67 (-1.2%) | 1.57 → 0.60 |
| BMP 48 MP | 33.24 → 54.69 (+64.5%) | 20.67 → 20.41 (-1.3%) | 22.04 → 30.95 (+40.4%) | 0.78 → 1.33 |

### macOS 26 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 54.73 → 56.54 (+3.3%) | 0.39 → 0.33 (-14.8%) | 0.76 → 0.52 (-30.5%) | 0.06 → 0.02 |
| JPEG 24 MP progressive | 153.90 → 157.53 (+2.4%) | 124.28 → 134.88 (+8.5%) | 142.22 → 147.03 (+3.4%) | 9.36 → 17.00 |
| JPEG 48 MP baseline | 87.10 → 79.73 (-8.5%) | 75.86 → 65.95 (-13.1%) | 91.41 → 79.58 (-12.9%) | 24.63 → 13.85 |
| PNG 4 MP RGB | 17.93 → 15.17 (-15.4%) | 0.09 → 0.08 (-4.6%) | 0.18 → 0.64 (+258.3%) | 0.01 → 0.01 |
| PNG 12 MP RGBA | 37.02 → 48.75 (+31.7%) | 0.52 → 0.59 (+13.8%) | 1.70 → 0.94 (-44.4%) | 0.03 → 0.09 |
| WebP 4 MP lossless | 10.19 → 4.87 (-52.2%) | 0.17 → 0.16 (-5.4%) | 0.28 → 0.25 (-11.8%) | 0.06 → 0.04 |
| WebP 12 MP lossy | 87.45 → 85.79 (-1.9%) | 0.19 → 0.18 (-5.4%) | 0.25 → 0.32 (+28.4%) | 0.01 → 0.02 |
| HEIC 12 MP 8-bit | 91.91 → 81.53 (-11.3%) | 0.09 → 0.11 (+14.0%) | 0.13 → 0.14 (+4.1%) | 0.00 → 0.02 |
| HEIC 48 MP 10-bit | 294.49 → 392.83 (+33.4%) | 255.47 → 295.12 (+15.5%) | 308.97 → 424.03 (+37.2%) | 27.03 → 29.99 |
| AVIF 4 MP 8-bit | 120.86 → 122.60 (+1.4%) | 0.08 → 0.15 (+88.4%) | 0.13 → 0.25 (+95.1%) | 0.01 → 0.07 |
| AVIF 12 MP 10-bit | 226.14 → 235.23 (+4.0%) | 0.17 → 0.17 (-1.4%) | 0.23 → 0.25 (+8.5%) | 0.01 → 0.02 |
| JPEG XL 12 MP lossy | 29.22 → 28.82 (-1.4%) | 0.13 → 0.13 (+2.2%) | 0.15 → 0.21 (+37.4%) | 0.02 → 0.01 |
| JPEG XL 24 MP lossless | 39.83 → 40.28 (+1.1%) | 23.55 → 24.45 (+3.8%) | 25.39 → 28.71 (+13.1%) | 2.36 → 1.47 |
| BMP 12 MP | 12.82 → 23.63 (+84.3%) | 5.12 → 5.25 (+2.6%) | 5.94 → 6.13 (+3.1%) | 0.09 → 0.49 |
| BMP 48 MP | 60.66 → 70.46 (+16.1%) | 17.11 → 17.72 (+3.5%) | 19.72 → 20.85 (+5.7%) | 0.13 → 0.63 |

## Apple silicon file and thumbnail latency

The interleaved comparison uses the [desktop file interfaces](../tools/stage25_mac_io.cpp) in fresh processes. The four generated CPV-2 files are identical for both versions. No input generation, comparison, process start or drawing time is in these measurements. OS cache stays on. For each file the two builds alternate in a balanced order with six processes per version. The JPEG XL decoding changes in this run are identical to the release. Subsequent scientific container changes are included in full regression.

Each cell shows 1.5.1 → 1.5.2 in milliseconds unless noted. First open includes reading the file. Repeat uses the next five opens in the same process. A 64 MiB decoded-image budget means the large files generally require another decode. The first thumbnail measurement at each size is a cache miss. Repeat times include rereading and comparing the complete compressed file before returning a cached bitmap. A new Quick Look process or another file can prevent reuse.

### macOS 15

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52338708494)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 63.51 → 61.70 (-2.86%) | 65.47 → 68.24 (+4.24%) | 0.0646 → 0.0606 (-6.19%) | 176.59 → 170.22 (-3.61%) |
| HEIC 48 MP, 10-bit | 246.78 → 244.55 (-0.90%) | 252.43 → 258.52 (+2.41%) | 249.1380 → 246.1990 (-1.18%) | 356.03 → 356.06 (+0.01%) |
| JPEG XL 12 MP, VarDCT | 18.51 → 18.22 (-1.54%) | 20.58 → 19.23 (-6.52%) | 0.1198 → 0.1033 (-13.79%) | 126.59 → 125.95 (-0.51%) |
| JPEG XL 24 MP, Modular | 23.47 → 23.52 (+0.21%) | 25.01 → 25.44 (+1.73%) | 21.6092 → 22.2518 (+2.97%) | 108.69 → 108.65 (-0.04%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 61.74 → 64.63 (+4.68%) | 65.44 → 70.17 (+7.22%) | 0.0120 → 0.0140 (+16.26%) | 0.0658 → 0.0774 (+17.66%) |
| HEIC 12 MP, 8-bit | 128 | 63.88 → 67.74 (+6.04%) | 64.49 → 70.65 (+9.56%) | 0.0129 → 0.0159 (+22.90%) | 0.0680 → 0.0751 (+10.38%) |
| HEIC 12 MP, 8-bit | 256 | 62.10 → 65.22 (+5.01%) | 65.86 → 74.21 (+12.68%) | 0.0149 → 0.0172 (+15.66%) | 0.0773 → 0.0870 (+12.55%) |
| HEIC 12 MP, 8-bit | 512 | 67.24 → 66.76 (-0.71%) | 77.36 → 80.17 (+3.63%) | 0.0265 → 0.0260 (-1.96%) | 0.1332 → 0.1252 (-6.04%) |
| HEIC 12 MP, 8-bit | 1024 | 71.83 → 69.96 (-2.61%) | 74.94 → 91.73 (+22.41%) | 0.1843 → 0.2060 (+11.77%) | 0.2605 → 0.2989 (+14.76%) |
| JPEG XL 12 MP, VarDCT | 96 | 19.16 → 19.48 (+1.68%) | 19.84 → 20.84 (+5.02%) | 0.0339 → 0.0367 (+8.36%) | 0.1012 → 0.0976 (-3.64%) |
| JPEG XL 12 MP, VarDCT | 128 | 19.58 → 19.45 (-0.66%) | 20.03 → 21.41 (+6.88%) | 0.0353 → 0.0435 (+23.45%) | 0.1160 → 0.1161 (+0.11%) |
| JPEG XL 12 MP, VarDCT | 256 | 19.91 → 20.42 (+2.55%) | 24.59 → 22.88 (-6.92%) | 0.0359 → 0.0361 (+0.46%) | 0.1214 → 0.1311 (+8.02%) |
| JPEG XL 12 MP, VarDCT | 512 | 19.49 → 19.71 (+1.14%) | 35.63 → 21.18 (-40.55%) | 0.0499 → 0.0473 (-5.14%) | 0.1815 → 0.1848 (+1.78%) |
| JPEG XL 12 MP, VarDCT | 1024 | 25.36 → 25.66 (+1.15%) | 32.59 → 26.60 (-18.39%) | 0.3147 → 0.2516 (-20.04%) | 0.4420 → 0.4376 (-0.99%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### macOS 26

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52338708835)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 62.82 → 72.67 (+15.69%) | 88.97 → 86.24 (-3.06%) | 0.0839 → 0.0881 (+5.09%) | 136.57 → 136.59 (+0.02%) |
| HEIC 48 MP, 10-bit | 255.68 → 272.43 (+6.55%) | 295.91 → 299.66 (+1.27%) | 210.5635 → 210.6930 (+0.06%) | 346.64 → 346.66 (+0.00%) |
| JPEG XL 12 MP, VarDCT | 17.83 → 18.09 (+1.44%) | 20.05 → 19.23 (-4.12%) | 0.1268 → 0.1213 (-4.35%) | 111.23 → 111.27 (+0.03%) |
| JPEG XL 24 MP, Modular | 26.12 → 27.60 (+5.68%) | 28.65 → 35.63 (+24.37%) | 19.1829 → 19.8763 (+3.61%) | 108.39 → 108.43 (+0.04%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 56.07 → 56.76 (+1.23%) | 72.80 → 73.21 (+0.57%) | 0.0159 → 0.0146 (-8.25%) | 0.0944 → 0.0896 (-5.12%) |
| HEIC 12 MP, 8-bit | 128 | 54.98 → 55.03 (+0.09%) | 61.30 → 67.23 (+9.68%) | 0.0171 → 0.0153 (-10.60%) | 0.0925 → 0.0958 (+3.54%) |
| HEIC 12 MP, 8-bit | 256 | 56.79 → 58.18 (+2.44%) | 65.29 → 65.54 (+0.38%) | 0.0187 → 0.0184 (-1.56%) | 0.0937 → 0.0920 (-1.78%) |
| HEIC 12 MP, 8-bit | 512 | 54.17 → 59.04 (+8.98%) | 66.05 → 65.73 (-0.47%) | 0.0321 → 0.0566 (+76.31%) | 0.1720 → 0.2526 (+46.80%) |
| HEIC 12 MP, 8-bit | 1024 | 62.49 → 67.38 (+7.83%) | 79.08 → 74.80 (-5.41%) | 0.0908 → 0.1081 (+19.05%) | 0.1778 → 0.1797 (+1.05%) |
| JPEG XL 12 MP, VarDCT | 96 | 15.54 → 15.79 (+1.61%) | 16.36 → 16.91 (+3.36%) | 0.0369 → 0.0414 (+12.19%) | 0.1319 → 0.1027 (-22.11%) |
| JPEG XL 12 MP, VarDCT | 128 | 15.97 → 16.34 (+2.34%) | 17.04 → 17.80 (+4.43%) | 0.0361 → 0.0434 (+20.00%) | 0.1107 → 0.1299 (+17.33%) |
| JPEG XL 12 MP, VarDCT | 256 | 18.15 → 18.51 (+1.95%) | 20.41 → 19.86 (-2.71%) | 0.0373 → 0.0366 (-1.79%) | 0.1442 → 0.1512 (+4.88%) |
| JPEG XL 12 MP, VarDCT | 512 | 15.49 → 16.82 (+8.55%) | 16.86 → 18.15 (+7.60%) | 0.0520 → 0.0579 (+11.42%) | 0.1585 → 0.1768 (+11.54%) |
| JPEG XL 12 MP, VarDCT | 1024 | 20.81 → 22.43 (+7.76%) | 24.93 → 23.80 (-4.54%) | 0.1114 → 0.1052 (-5.54%) | 0.3938 → 0.4425 (+12.35%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### Public HEIC and JPEG XL files on macOS 15

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52338708494) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 135.73 → 129.32 (-4.73%) | 8.27 → 7.40 (-10.46%) | 0.2947 → 0.2271 (-22.93%) |
| HEIC 381c81913d9f | 8000×6000 | 785.40 → 759.66 (-3.28%) | 839.80 → 809.59 (-3.60%) | 821.3990 → 805.4420 (-1.94%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 197.63 → 206.65 (+4.56%) | 199.98 → 201.61 (+0.81%) | 0.2160 → 0.2544 (+17.78%) |
| HEIC d4ca85af5574 | 4032×3024 | 446.29 → 456.20 (+2.22%) | 7.73 → 7.96 (+3.10%) | 7.5025 → 7.8230 (+4.27%) |
| HEIC 183072b6bdb7 | 3024×4032 | 775.55 → 787.54 (+1.55%) | 773.60 → 787.48 (+1.80%) | 765.4335 → 774.7200 (+1.21%) |
| HEIC 4a604f5f28de | 3000×4000 | 115.89 → 119.67 (+3.26%) | 4.48 → 4.17 (-7.12%) | 3.8218 → 3.4234 (-10.42%) |
| HEIC 6a185aa94b51 | 7008×4672 | 1760.89 → 1746.28 (-0.83%) | 93.50 → 98.88 (+5.75%) | 91.4185 → 99.7181 (+9.08%) |
| HEIC 7d677d740f93 | 3024×4032 | 468.52 → 462.17 (-1.36%) | 471.54 → 457.00 (-3.08%) | 451.2985 → 460.8685 (+2.12%) |
| JXL 69d2f377330a | 2268×1512 | 351.79 → 351.07 (-0.21%) | 352.57 → 358.38 (+1.65%) | 0.6048 → 0.4885 (-19.23%) |
| JXL e1772c603a30 | 2268×1512 | 360.42 → 353.88 (-1.82%) | 371.08 → 352.40 (-5.03%) | 0.4987 → 0.4679 (-6.18%) |
| JXL a30abf0a98a7 | 2268×1512 | 369.95 → 366.57 (-0.91%) | 363.90 → 370.30 (+1.76%) | 0.5328 → 0.5943 (+11.53%) |
| JXL b86339533a63 | 2268×1512 | 423.71 → 424.09 (+0.09%) | 423.33 → 426.55 (+0.76%) | 0.4833 → 0.4898 (+1.35%) |
| JXL f626d866323d | 2268×1512 | 406.89 → 359.71 (-11.60%) | 392.21 → 361.13 (-7.92%) | 0.5083 → 0.5246 (+3.21%) |
| JXL fc2f06a2c3ef | 2268×1512 | 125.38 → 124.06 (-1.05%) | 16.24 → 15.88 (-2.21%) | 0.1164 → 0.1100 (-5.44%) |
| JXL 9ecb01bed20c | 2268×1512 | 113.78 → 111.11 (-2.35%) | 112.68 → 111.90 (-0.70%) | 0.2165 → 0.2157 (-0.39%) |
| JXL 0ff5da49a712 | 2268×1512 | 76.47 → 74.54 (-2.53%) | 76.57 → 75.06 (-1.97%) | 0.2332 → 0.1814 (-22.22%) |
| **HEIC geometric mean** | 8 inputs | 403.11 → 403.63 (+0.13%) | 79.77 → 78.39 (-1.73%) | 21.5980 → 21.4238 (-0.81%) |
| **JXL geometric mean** | 8 inputs | 233.45 → 227.35 (-2.61%) | 180.11 → 176.94 (-1.76%) | 0.3513 → 0.3327 (-5.29%) |

### Public HEIC and JPEG XL files on macOS 26

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52338708835) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 287.25 → 259.06 (-9.81%) | 13.63 → 12.14 (-10.97%) | 0.4082 → 0.2357 (-42.27%) |
| HEIC 381c81913d9f | 8000×6000 | 954.28 → 1338.39 (+40.25%) | 1023.90 → 1127.37 (+10.10%) | 937.5330 → 989.1110 (+5.50%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 255.35 → 238.81 (-6.48%) | 216.15 → 240.17 (+11.11%) | 0.2794 → 0.2644 (-5.36%) |
| HEIC d4ca85af5574 | 4032×3024 | 599.66 → 533.30 (-11.07%) | 9.28 → 9.10 (-1.95%) | 8.7921 → 8.6665 (-1.43%) |
| HEIC 183072b6bdb7 | 3024×4032 | 876.80 → 841.28 (-4.05%) | 878.87 → 851.46 (-3.12%) | 839.5350 → 874.0690 (+4.11%) |
| HEIC 4a604f5f28de | 3000×4000 | 136.04 → 136.53 (+0.36%) | 3.90 → 3.86 (-1.19%) | 3.6211 → 3.6116 (-0.26%) |
| HEIC 6a185aa94b51 | 7008×4672 | 1939.07 → 1941.02 (+0.10%) | 102.79 → 103.38 (+0.57%) | 104.7220 → 105.3030 (+0.55%) |
| HEIC 7d677d740f93 | 3024×4032 | 624.24 → 598.43 (-4.13%) | 598.10 → 538.86 (-9.91%) | 602.1825 → 541.2250 (-10.12%) |
| JXL 69d2f377330a | 2268×1512 | 497.91 → 474.52 (-4.70%) | 535.33 → 506.71 (-5.35%) | 0.8191 → 1.0405 (+27.03%) |
| JXL e1772c603a30 | 2268×1512 | 515.97 → 497.31 (-3.62%) | 465.31 → 536.73 (+15.35%) | 0.9559 → 1.0625 (+11.15%) |
| JXL a30abf0a98a7 | 2268×1512 | 611.78 → 610.84 (-0.15%) | 500.61 → 645.99 (+29.04%) | 0.5684 → 0.6206 (+9.19%) |
| JXL b86339533a63 | 2268×1512 | 642.61 → 608.98 (-5.23%) | 606.80 → 567.47 (-6.48%) | 1.3958 → 1.2980 (-7.01%) |
| JXL f626d866323d | 2268×1512 | 513.07 → 544.81 (+6.19%) | 494.46 → 520.04 (+5.18%) | 1.6788 → 1.5976 (-4.84%) |
| JXL fc2f06a2c3ef | 2268×1512 | 178.72 → 189.22 (+5.88%) | 19.61 → 19.96 (+1.82%) | 0.1429 → 0.1305 (-8.72%) |
| JXL 9ecb01bed20c | 2268×1512 | 133.47 → 133.84 (+0.27%) | 126.17 → 122.34 (-3.04%) | 0.2216 → 0.2141 (-3.38%) |
| JXL 0ff5da49a712 | 2268×1512 | 88.19 → 83.42 (-5.41%) | 84.96 → 80.71 (-5.01%) | 0.2431 → 0.2283 (-6.10%) |
| **HEIC geometric mean** | 8 inputs | 528.22 → 526.36 (-0.35%) | 93.63 → 92.74 (-0.95%) | 25.5256 → 23.5962 (-7.56%) |
| **JXL geometric mean** | 8 inputs | 319.66 → 316.64 (-0.95%) | 230.12 → 237.78 (+3.33%) | 0.5471 → 0.5556 (+1.54%) |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The HEIC and AVIF thumbnail cases are 12 MP and 4 MP respectively, both 8-bit. JPEG XL is 12 MP lossy. The labels correspond to CPV-2 inputs 4, 7, 9 and 11. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | PNG 96 px | 27.28 → 29.32 (+7.5%) | 0.36 → 0.39 (+7.2%) | 0.59 → 0.63 (+5.8%) | 0.01 → 0.02 |
| macOS 15 arm64 | PNG 128 px | 27.62 → 29.14 (+5.5%) | 0.37 → 0.35 (-4.7%) | 0.57 → 0.60 (+5.8%) | 0.02 → 0.03 |
| macOS 15 arm64 | PNG 256 px | 27.49 → 29.80 (+8.4%) | 0.34 → 0.41 (+19.6%) | 0.63 → 0.67 (+7.1%) | 0.04 → 0.03 |
| macOS 15 arm64 | PNG 512 px | 29.03 → 29.73 (+2.4%) | 0.45 → 0.46 (+2.1%) | 0.69 → 0.72 (+4.2%) | 0.02 → 0.02 |
| macOS 15 arm64 | PNG 1024 px | 30.12 → 30.98 (+2.9%) | 0.71 → 0.72 (+0.7%) | 0.90 → 0.94 (+4.9%) | 0.04 → 0.06 |
| macOS 15 arm64 | HEIC 96 px | 72.91 → 75.50 (+3.6%) | 0.0152 → 0.0132 (-13.161%) | 0.0755 → 0.0723 (-4.221%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 128 px | 73.74 → 75.08 (+1.8%) | 0.0159 → 0.0136 (-14.301%) | 0.0679 → 0.0723 (+6.443%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 256 px | 69.93 → 85.71 (+22.6%) | 0.0179 → 0.0274 (+52.930%) | 0.12 → 0.22 (+88.3%) | 0.00 → 0.02 |
| macOS 15 arm64 | HEIC 512 px | 75.61 → 76.90 (+1.7%) | 0.0275 → 0.0288 (+4.613%) | 0.13 → 0.14 (+4.7%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 1024 px | 85.71 → 83.42 (-2.7%) | 0.39 → 0.32 (-19.3%) | 0.72 → 0.57 (-20.9%) | 0.19 → 0.20 |
| macOS 15 arm64 | AVIF 96 px | 92.85 → 96.48 (+3.9%) | 92.93 → 98.03 (+5.5%) | 95.91 → 100.59 (+4.9%) | 1.54 → 7.56 |
| macOS 15 arm64 | AVIF 128 px | 96.11 → 95.05 (-1.1%) | 93.19 → 94.26 (+1.1%) | 96.00 → 96.98 (+1.0%) | 1.77 → 4.95 |
| macOS 15 arm64 | AVIF 256 px | 95.29 → 98.53 (+3.4%) | 96.08 → 97.38 (+1.4%) | 101.71 → 107.36 (+5.6%) | 4.68 → 3.43 |
| macOS 15 arm64 | AVIF 512 px | 95.64 → 98.31 (+2.8%) | 93.94 → 99.67 (+6.1%) | 96.47 → 117.21 (+21.5%) | 1.68 → 3.08 |
| macOS 15 arm64 | AVIF 1024 px | 98.30 → 96.87 (-1.5%) | 99.04 → 96.92 (-2.1%) | 100.56 → 98.72 (-1.8%) | 2.09 → 1.09 |
| macOS 15 arm64 | JPEG XL 96 px | 18.78 → 20.74 (+10.4%) | 0.0348 → 0.0349 (+0.421%) | 0.1374 → 0.0953 (-30.616%) | 0.00 → 0.00 |
| macOS 15 arm64 | JPEG XL 128 px | 19.31 → 20.33 (+5.3%) | 0.0344 → 0.0415 (+20.799%) | 0.12 → 0.12 (+1.5%) | 0.00 → 0.01 |
| macOS 15 arm64 | JPEG XL 256 px | 18.73 → 19.91 (+6.3%) | 0.0352 → 0.0354 (+0.533%) | 0.14 → 0.12 (-10.5%) | 0.00 → 0.00 |
| macOS 15 arm64 | JPEG XL 512 px | 18.75 → 19.58 (+4.4%) | 0.0486 → 0.0456 (-6.158%) | 0.17 → 0.17 (+0.3%) | 0.00 → 0.00 |
| macOS 15 arm64 | JPEG XL 1024 px | 24.13 → 24.84 (+2.9%) | 0.25 → 0.25 (-0.5%) | 0.40 → 0.38 (-4.0%) | 0.02 → 0.03 |
| macOS 26 arm64 | PNG 96 px | 33.70 → 37.29 (+10.7%) | 0.32 → 0.29 (-9.8%) | 0.62 → 0.56 (-10.4%) | 0.07 → 0.05 |
| macOS 26 arm64 | PNG 128 px | 39.01 → 37.25 (-4.5%) | 0.30 → 0.30 (-2.3%) | 0.53 → 0.66 (+23.7%) | 0.04 → 0.05 |
| macOS 26 arm64 | PNG 256 px | 39.71 → 41.50 (+4.5%) | 0.33 → 0.59 (+81.6%) | 0.76 → 1.10 (+45.4%) | 0.06 → 0.32 |
| macOS 26 arm64 | PNG 512 px | 36.43 → 36.52 (+0.3%) | 0.39 → 0.40 (+3.4%) | 0.73 → 0.72 (-0.5%) | 0.07 → 0.14 |
| macOS 26 arm64 | PNG 1024 px | 38.37 → 39.21 (+2.2%) | 0.69 → 0.75 (+9.7%) | 1.48 → 1.12 (-24.5%) | 0.23 → 0.28 |
| macOS 26 arm64 | HEIC 96 px | 60.00 → 54.82 (-8.6%) | 0.0173 → 0.0159 (-8.070%) | 0.1017 → 0.0939 (-7.652%) | 0.00 → 0.00 |
| macOS 26 arm64 | HEIC 128 px | 60.73 → 58.61 (-3.5%) | 0.0235 → 0.0166 (-29.662%) | 0.1125 → 0.0927 (-17.535%) | 0.01 → 0.00 |
| macOS 26 arm64 | HEIC 256 px | 63.18 → 65.06 (+3.0%) | 0.0330 → 0.0205 (-37.874%) | 0.12 → 0.10 (-17.0%) | 0.02 → 0.00 |
| macOS 26 arm64 | HEIC 512 px | 54.91 → 59.72 (+8.8%) | 0.0329 → 0.0445 (+35.275%) | 0.21 → 0.25 (+16.0%) | 0.00 → 0.02 |
| macOS 26 arm64 | HEIC 1024 px | 59.97 → 62.77 (+4.7%) | 0.0927 → 0.0965 (+4.158%) | 0.18 → 0.19 (+9.4%) | 0.01 → 0.01 |
| macOS 26 arm64 | AVIF 96 px | 110.94 → 106.73 (-3.8%) | 113.64 → 108.66 (-4.4%) | 120.17 → 122.89 (+2.3%) | 16.13 → 9.48 |
| macOS 26 arm64 | AVIF 128 px | 106.81 → 121.90 (+14.1%) | 113.96 → 108.13 (-5.1%) | 137.81 → 118.23 (-14.2%) | 15.58 → 12.19 |
| macOS 26 arm64 | AVIF 256 px | 109.47 → 104.44 (-4.6%) | 108.64 → 106.87 (-1.6%) | 129.73 → 119.25 (-8.1%) | 7.38 → 4.66 |
| macOS 26 arm64 | AVIF 512 px | 109.20 → 106.11 (-2.8%) | 108.76 → 104.52 (-3.9%) | 124.78 → 111.54 (-10.6%) | 6.36 → 6.89 |
| macOS 26 arm64 | AVIF 1024 px | 110.89 → 104.40 (-5.9%) | 118.11 → 111.49 (-5.6%) | 126.60 → 122.25 (-3.4%) | 8.55 → 12.53 |
| macOS 26 arm64 | JPEG XL 96 px | 21.59 → 24.94 (+15.6%) | 0.0593 → 0.0481 (-18.958%) | 0.15 → 0.12 (-22.0%) | 0.03 → 0.01 |
| macOS 26 arm64 | JPEG XL 128 px | 20.45 → 23.55 (+15.1%) | 0.0408 → 0.0583 (+42.945%) | 0.11 → 0.15 (+36.7%) | 0.00 → 0.03 |
| macOS 26 arm64 | JPEG XL 256 px | 25.21 → 27.37 (+8.6%) | 0.0584 → 0.0611 (+4.674%) | 0.15 → 0.14 (-0.9%) | 0.03 → 0.03 |
| macOS 26 arm64 | JPEG XL 512 px | 22.80 → 22.99 (+0.8%) | 0.0619 → 0.1302 (+110.241%) | 0.19 → 0.24 (+24.1%) | 0.00 → 0.05 |
| macOS 26 arm64 | JPEG XL 1024 px | 27.91 → 28.88 (+3.5%) | 0.14 → 0.17 (+15.3%) | 0.48 → 0.51 (+5.4%) | 0.01 → 0.05 |

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. Throughput is in GPix/s. Both versions report the recorded rate directly in this unit. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 66.52 → 65.65 (-1.3%) | 74.92 → 70.02 (-6.5%) | 0.82 → 0.16 | 0.180419 → 0.182783 (+1.3%) |
| JPEG 24 MP progressive | 226.31 → 225.79 (-0.2%) | 239.85 → 233.07 (-2.8%) | 1.17 → 0.14 | 0.106050 → 0.106296 (+0.2%) |
| JPEG 48 MP baseline | 135.57 → 133.83 (-1.3%) | 152.29 → 149.49 (-1.8%) | 3.70 → 0.75 | 0.354314 → 0.358667 (+1.2%) |
| PNG 4 MP RGB | 12.02 → 11.74 (-2.3%) | 12.34 → 11.98 (-2.9%) | 0.06 → 0.07 | 0.332861 → 0.340670 (+2.3%) |
| PNG 12 MP RGBA | 67.67 → 66.48 (-1.7%) | 74.32 → 68.35 (-8.0%) | 0.23 → 0.18 | 0.177340 → 0.180497 (+1.8%) |
| WebP 4 MP lossless | 3.40 → 3.29 (-3.3%) | 3.57 → 3.35 (-6.2%) | 0.07 → 0.02 | 1.175646 → 1.215575 (+3.4%) |
| WebP 12 MP lossy | 136.57 → 137.52 (+0.7%) | 144.24 → 145.33 (+0.8%) | 0.47 → 1.03 | 0.087871 → 0.087264 (-0.7%) |
| HEIC 12 MP 8-bit | 129.15 → 117.66 (-8.9%) | 138.90 → 126.54 (-8.9%) | 10.43 → 0.73 | 0.093523 → 0.101992 (+9.1%) |
| HEIC 48 MP 10-bit | 558.42 → 510.40 (-8.6%) | 561.47 → 521.85 (-7.1%) | 47.39 → 1.97 | 0.086580 → 0.094045 (+8.6%) |
| AVIF 4 MP 8-bit | 221.10 → 224.94 (+1.7%) | 232.82 → 229.98 (-1.2%) | 0.78 → 0.62 | 0.018091 → 0.017782 (-1.7%) |
| AVIF 12 MP 10-bit | 479.41 → 448.93 (-6.4%) | 493.90 → 464.07 (-6.0%) | 41.34 → 3.52 | 0.025218 → 0.026732 (+6.0%) |
| JPEG XL 12 MP lossy | 34.31 → 34.18 (-0.4%) | 40.38 → 38.39 (-4.9%) | 0.15 → 0.11 | 0.349784 → 0.351049 (+0.4%) |
| JPEG XL 24 MP lossless | 88.35 → 85.42 (-3.3%) | 92.47 → 91.22 (-1.4%) | 0.02 → 2.72 | 0.271654 → 0.281255 (+3.5%) |
| BMP 12 MP | 8.31 → 8.18 (-1.6%) | 8.72 → 8.40 (-3.7%) | 0.01 → 0.07 | 1.443359 → 1.466279 (+1.6%) |
| BMP 48 MP | 32.30 → 32.14 (-0.5%) | 36.34 → 32.72 (-10.0%) | 0.63 → 0.03 | 1.486563 → 1.493695 (+0.5%) |
| JPEG 256 px | 21.52 → 22.65 (+5.2%) | 21.70 → 26.27 (+21.1%) | 0.12 → 1.85 | 0.002284 → 0.002185 (-4.3%) |
| PNG 256 px | 56.87 → 56.53 (-0.6%) | 66.18 → 57.94 (-12.4%) | 0.18 → 0.06 | 0.000864 → 0.000870 (+0.6%) |
| WebP 256 px | 142.16 → 144.98 (+2.0%) | 144.90 → 150.25 (+3.7%) | 0.02 → 1.51 | 0.000346 → 0.000339 (-1.9%) |
| HEIC 256 px | 125.29 → 125.59 (+0.2%) | 135.52 → 133.15 (-1.7%) | 0.77 → 0.03 | 0.000392 → 0.000391 (-0.2%) |
| AVIF 256 px | 223.91 → 228.38 (+2.0%) | 227.89 → 234.41 (+2.9%) | 1.20 → 0.28 | 0.000293 → 0.000287 (-2.0%) |
| JPEG XL 256 px | 40.39 → 40.05 (-0.8%) | 46.04 → 41.03 (-10.9%) | 0.14 → 0.13 | 0.001217 → 0.001227 (+0.9%) |
| GIF 256 px | 1.71 → 1.71 (+0.2%) | 1.81 → 1.75 (-2.9%) | 0.01 → 0.00 | 0.028725 → 0.028681 (-0.2%) |
| Animated WebP 256 px | 7.98 → 8.03 (+0.7%) | 8.16 → 8.65 (+6.1%) | 0.01 → 0.02 | 0.004621 → 0.004591 (-0.6%) |
| APNG 256 px | 8.51 → 8.66 (+1.7%) | 8.72 → 9.24 (+6.0%) | 0.02 → 0.08 | 0.004332 → 0.004259 (-1.7%) |
| BMP 256 px | 10.05 → 10.06 (+0.0%) | 10.40 → 10.41 (+0.1%) | 0.02 → 0.07 | 0.004889 → 0.004887 (-0.0%) |
| GIF 800 x 600 | 2.94 → 3.02 (+2.6%) | 3.14 → 3.17 (+0.9%) | 0.08 → 0.09 | 1.959369 → 1.910154 (-2.5%) |
| Animated WebP 1080p | 14.06 → 14.08 (+0.2%) | 14.66 → 15.00 (+2.4%) | 0.04 → 0.05 | 1.770069 → 1.767318 (-0.2%) |
| APNG 1080p | 34.58 → 36.11 (+4.4%) | 36.22 → 37.67 (+4.0%) | 0.51 → 0.82 | 0.719715 → 0.689446 (-4.2%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 58.28 → 57.88 (-0.7%) | 59.11 → 58.76 (-0.6%) | 0.21 → 0.10 | 0.205890 → 0.207342 (+0.7%) |
| JPEG 24 MP progressive | 157.62 → 157.77 (+0.1%) | 162.87 → 158.12 (-2.9%) | 0.10 → 0.27 | 0.152263 → 0.152125 (-0.1%) |
| JPEG 48 MP baseline | 86.01 → 85.27 (-0.9%) | 86.61 → 85.40 (-1.4%) | 0.25 → 0.39 | 0.558068 → 0.562960 (+0.9%) |
| PNG 4 MP RGB | 8.44 → 8.41 (-0.4%) | 8.50 → 8.47 (-0.4%) | 0.03 → 0.01 | 0.473792 → 0.475681 (+0.4%) |
| PNG 12 MP RGBA | 56.11 → 56.59 (+0.9%) | 56.27 → 56.90 (+1.1%) | 0.03 → 0.27 | 0.213880 → 0.212062 (-0.8%) |
| WebP 4 MP lossless | 2.19 → 2.19 (+0.0%) | 2.21 → 2.23 (+0.9%) | 0.01 → 0.02 | 1.829248 → 1.829225 (-0.0%) |
| WebP 12 MP lossy | 81.99 → 83.66 (+2.0%) | 82.32 → 85.05 (+3.3%) | 0.12 → 0.31 | 0.146352 → 0.143439 (-2.0%) |
| HEIC 12 MP 8-bit | 96.06 → 96.30 (+0.2%) | 96.53 → 96.70 (+0.2%) | 0.34 → 0.35 | 0.124917 → 0.124609 (-0.2%) |
| HEIC 48 MP 10-bit | 400.15 → 401.63 (+0.4%) | 402.06 → 402.34 (+0.1%) | 0.46 → 0.85 | 0.119956 → 0.119513 (-0.4%) |
| AVIF 4 MP 8-bit | 173.89 → 173.48 (-0.2%) | 174.45 → 174.04 (-0.2%) | 0.03 → 0.04 | 0.023004 → 0.023058 (+0.2%) |
| AVIF 12 MP 10-bit | 327.34 → 327.52 (+0.1%) | 328.51 → 332.84 (+1.3%) | 0.40 → 0.43 | 0.036659 → 0.036640 (-0.1%) |
| JPEG XL 12 MP lossy | 23.51 → 23.46 (-0.2%) | 23.62 → 23.66 (+0.2%) | 0.03 → 0.05 | 0.510483 → 0.511592 (+0.2%) |
| JPEG XL 24 MP lossless | 35.35 → 34.58 (-2.2%) | 36.58 → 36.49 (-0.2%) | 0.17 → 0.20 | 0.678917 → 0.694158 (+2.2%) |
| BMP 12 MP | 6.30 → 6.30 (+0.0%) | 6.35 → 6.50 (+2.4%) | 0.06 → 0.07 | 1.905767 → 1.904880 (-0.0%) |
| BMP 48 MP | 25.95 → 26.28 (+1.3%) | 26.46 → 26.43 (-0.1%) | 0.33 → 0.06 | 1.850312 → 1.826296 (-1.3%) |
| JPEG 256 px | 18.55 → 18.66 (+0.6%) | 18.58 → 18.71 (+0.7%) | 0.02 → 0.11 | 0.002650 → 0.002634 (-0.6%) |
| PNG 256 px | 53.41 → 53.64 (+0.4%) | 53.64 → 53.77 (+0.2%) | 0.04 → 0.10 | 0.000920 → 0.000916 (-0.4%) |
| WebP 256 px | 86.58 → 86.51 (-0.1%) | 87.21 → 87.22 (+0.0%) | 0.01 → 0.09 | 0.000568 → 0.000568 (+0.1%) |
| HEIC 256 px | 103.28 → 103.68 (+0.4%) | 103.87 → 104.00 (+0.1%) | 0.02 → 0.38 | 0.000476 → 0.000474 (-0.4%) |
| AVIF 256 px | 180.14 → 179.46 (-0.4%) | 180.64 → 179.67 (-0.5%) | 0.67 → 0.38 | 0.000364 → 0.000365 (+0.4%) |
| JPEG XL 256 px | 26.02 → 25.95 (-0.3%) | 26.35 → 26.25 (-0.4%) | 0.08 → 0.05 | 0.001889 → 0.001894 (+0.3%) |
| GIF 256 px | 0.93 → 0.92 (-0.2%) | 0.97 → 0.95 (-1.2%) | 0.00 → 0.01 | 0.053109 → 0.053250 (+0.3%) |
| Animated WebP 256 px | 6.43 → 6.36 (-1.1%) | 6.83 → 6.44 (-5.7%) | 0.04 → 0.04 | 0.005734 → 0.005795 (+1.1%) |
| APNG 256 px | 7.23 → 7.35 (+1.6%) | 7.39 → 7.45 (+0.8%) | 0.02 → 0.01 | 0.005099 → 0.005016 (-1.6%) |
| BMP 256 px | 7.88 → 7.89 (+0.2%) | 8.24 → 8.19 (-0.6%) | 0.07 → 0.22 | 0.006240 → 0.006232 (-0.1%) |
| GIF 800 x 600 | 2.02 → 2.03 (+0.2%) | 2.04 → 2.13 (+4.6%) | 0.02 → 0.02 | 2.848363 → 2.841786 (-0.2%) |
| Animated WebP 1080p | 6.93 → 6.98 (+0.7%) | 7.06 → 7.11 (+0.6%) | 0.01 → 0.06 | 3.589616 → 3.566224 (-0.7%) |
| APNG 1080p | 34.15 → 34.24 (+0.3%) | 34.87 → 34.90 (+0.1%) | 0.07 → 0.09 | 0.728691 → 0.726798 (-0.3%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 43.66 → 39.82 (-8.8%) | 53.61 → 50.10 (-6.6%) | 4.16 → 2.00 | 0.277553 → 0.302094 (+8.8%) |
| JPEG 24 MP progressive | 144.95 → 148.88 (+2.7%) | 162.52 → 177.08 (+9.0%) | 31.14 → 18.96 | 0.173274 → 0.163884 (-5.4%) |
| JPEG 48 MP baseline | 75.84 → 72.88 (-3.9%) | 103.37 → 98.63 (-4.6%) | 7.95 → 9.54 | 0.640016 → 0.671372 (+4.9%) |
| PNG 4 MP RGB | 5.00 → 5.35 (+7.0%) | 5.30 → 5.97 (+12.8%) | 0.46 → 0.45 | 0.807007 → 0.753166 (-6.7%) |
| PNG 12 MP RGBA | 32.23 → 36.40 (+12.9%) | 37.29 → 44.64 (+19.7%) | 2.39 → 3.64 | 0.374291 → 0.333423 (-10.9%) |
| WebP 4 MP lossless | 1.54 → 2.03 (+31.5%) | 2.05 → 2.14 (+4.5%) | 0.03 → 0.62 | 2.597391 → 2.241381 (-13.7%) |
| WebP 12 MP lossy | 75.08 → 82.33 (+9.7%) | 82.87 → 92.94 (+12.1%) | 5.78 → 5.64 | 0.160787 → 0.146454 (-8.9%) |
| HEIC 12 MP 8-bit | 67.95 → 76.09 (+12.0%) | 76.19 → 86.93 (+14.1%) | 6.42 → 9.86 | 0.178164 → 0.160122 (-10.1%) |
| HEIC 48 MP 10-bit | 300.23 → 311.95 (+3.9%) | 337.25 → 333.19 (-1.2%) | 38.15 → 51.57 | 0.162535 → 0.157890 (-2.9%) |
| AVIF 4 MP 8-bit | 105.31 → 106.68 (+1.3%) | 111.16 → 115.32 (+3.7%) | 14.89 → 9.41 | 0.038757 → 0.037784 (-2.5%) |
| AVIF 12 MP 10-bit | 198.26 → 219.15 (+10.5%) | 215.62 → 233.00 (+8.1%) | 23.06 → 44.90 | 0.061291 → 0.057161 (-6.7%) |
| JPEG XL 12 MP lossy | 18.00 → 22.51 (+25.1%) | 19.57 → 27.86 (+42.4%) | 2.20 → 4.55 | 0.675783 → 0.556740 (-17.6%) |
| JPEG XL 24 MP lossless | 25.30 → 27.44 (+8.5%) | 27.27 → 32.66 (+19.8%) | 4.93 → 3.45 | 0.985074 → 0.887192 (-9.9%) |
| BMP 12 MP | 5.94 → 5.98 (+0.7%) | 6.69 → 7.40 (+10.5%) | 0.98 → 0.88 | 2.077957 → 2.050245 (-1.3%) |
| BMP 48 MP | 24.00 → 27.55 (+14.8%) | 30.43 → 34.92 (+14.7%) | 5.26 → 5.20 | 2.094442 → 1.808167 (-13.7%) |
| JPEG 256 px | 16.20 → 17.28 (+6.7%) | 19.02 → 18.58 (-2.3%) | 1.56 → 1.17 | 0.003061 → 0.002857 (-6.7%) |
| PNG 256 px | 29.25 → 31.33 (+7.1%) | 32.15 → 35.44 (+10.2%) | 3.42 → 3.74 | 0.001703 → 0.001592 (-6.6%) |
| WebP 256 px | 76.65 → 83.87 (+9.4%) | 87.88 → 89.97 (+2.4%) | 8.98 → 9.88 | 0.000650 → 0.000595 (-8.5%) |
| HEIC 256 px | 74.39 → 78.82 (+5.9%) | 78.55 → 97.36 (+23.9%) | 12.08 → 9.96 | 0.000679 → 0.000634 (-6.6%) |
| AVIF 256 px | 100.66 → 109.01 (+8.3%) | 113.37 → 128.22 (+13.1%) | 10.54 → 10.54 | 0.000658 → 0.000607 (-7.7%) |
| JPEG XL 256 px | 23.73 → 23.26 (-2.0%) | 30.37 → 28.97 (-4.6%) | 3.18 → 1.16 | 0.002115 → 0.002118 (+0.2%) |
| GIF 256 px | 1.08 → 0.67 (-37.8%) | 1.29 → 0.97 (-25.1%) | 0.29 → 0.09 | 0.049827 → 0.074823 (+50.2%) |
| Animated WebP 256 px | 3.34 → 3.13 (-6.3%) | 4.41 → 3.61 (-18.1%) | 0.71 → 0.84 | 0.011499 → 0.012838 (+11.6%) |
| APNG 256 px | 6.02 → 5.13 (-14.9%) | 6.71 → 7.22 (+7.5%) | 2.14 → 0.82 | 0.007000 → 0.007395 (+5.6%) |
| BMP 256 px | 3.79 → 3.67 (-3.1%) | 4.74 → 4.57 (-3.6%) | 0.78 → 0.84 | 0.013526 → 0.014049 (+3.9%) |
| GIF 800 x 600 | 1.62 → 1.65 (+1.7%) | 1.97 → 1.88 (-4.4%) | 0.22 → 0.30 | 3.628119 → 3.629877 (+0.0%) |
| Animated WebP 1080p | 8.14 → 8.41 (+3.2%) | 10.15 → 9.30 (-8.4%) | 0.88 → 0.92 | 3.090758 → 2.994996 (-3.1%) |
| APNG 1080p | 21.71 → 21.20 (-2.4%) | 24.66 → 24.40 (-1.1%) | 3.29 → 4.28 | 1.175668 → 1.219933 (+3.8%) |

### macOS 26 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 48.74 → 44.60 (-8.5%) | 67.76 → 55.54 (-18.0%) | 7.44 → 8.56 | 0.252942 → 0.281468 (+11.3%) |
| JPEG 24 MP progressive | 135.24 → 135.67 (+0.3%) | 156.07 → 150.84 (-3.4%) | 21.37 → 12.84 | 0.181980 → 0.178573 (-1.9%) |
| JPEG 48 MP baseline | 59.80 → 62.04 (+3.8%) | 76.62 → 80.66 (+5.3%) | 6.50 → 6.66 | 0.813455 → 0.782529 (-3.8%) |
| PNG 4 MP RGB | 4.85 → 5.01 (+3.3%) | 5.42 → 5.52 (+1.7%) | 0.61 → 0.38 | 0.838359 → 0.802734 (-4.2%) |
| PNG 12 MP RGBA | 36.89 → 34.30 (-7.0%) | 43.24 → 41.28 (-4.5%) | 2.52 → 3.34 | 0.326844 → 0.353243 (+8.1%) |
| WebP 4 MP lossless | 0.96 → 1.07 (+11.2%) | 1.20 → 1.56 (+30.1%) | 0.22 → 0.02 | 4.320881 → 3.731048 (-13.7%) |
| WebP 12 MP lossy | 78.99 → 73.01 (-7.6%) | 98.01 → 80.49 (-17.9%) | 8.07 → 3.15 | 0.153665 → 0.164662 (+7.2%) |
| HEIC 12 MP 8-bit | 58.60 → 57.50 (-1.9%) | 73.48 → 67.39 (-8.3%) | 3.47 → 3.14 | 0.205443 → 0.209301 (+1.9%) |
| HEIC 48 MP 10-bit | 266.68 → 244.78 (-8.2%) | 304.32 → 269.51 (-11.4%) | 32.44 → 24.73 | 0.182573 → 0.198001 (+8.5%) |
| AVIF 4 MP 8-bit | 109.63 → 110.56 (+0.8%) | 122.36 → 123.65 (+1.1%) | 9.19 → 16.22 | 0.036724 → 0.036880 (+0.4%) |
| AVIF 12 MP 10-bit | 211.73 → 190.10 (-10.2%) | 257.25 → 238.45 (-7.3%) | 7.13 → 16.82 | 0.056738 → 0.063578 (+12.1%) |
| JPEG XL 12 MP lossy | 18.17 → 17.29 (-4.8%) | 23.26 → 19.09 (-17.9%) | 2.82 → 2.00 | 0.677443 → 0.704304 (+4.0%) |
| JPEG XL 24 MP lossless | 21.98 → 20.71 (-5.8%) | 27.51 → 23.32 (-15.2%) | 2.55 → 2.77 | 1.105274 → 1.178025 (+6.6%) |
| BMP 12 MP | 4.11 → 3.42 (-17.0%) | 6.13 → 4.17 (-32.0%) | 0.20 → 0.67 | 2.923815 → 3.639782 (+24.5%) |
| BMP 48 MP | 14.12 → 12.69 (-10.1%) | 15.77 → 13.33 (-15.4%) | 0.79 → 1.57 | 3.410639 → 3.850938 (+12.9%) |
| JPEG 256 px | 21.66 → 16.87 (-22.1%) | 25.16 → 20.96 (-16.7%) | 0.61 → 0.42 | 0.002271 → 0.002916 (+28.4%) |
| PNG 256 px | 40.22 → 30.73 (-23.6%) | 47.90 → 35.90 (-25.0%) | 4.45 → 1.88 | 0.001238 → 0.001606 (+29.7%) |
| WebP 256 px | 79.78 → 72.80 (-8.8%) | 84.37 → 81.69 (-3.2%) | 2.14 → 2.85 | 0.000616 → 0.000676 (+9.7%) |
| HEIC 256 px | 64.82 → 57.76 (-10.9%) | 75.97 → 63.46 (-16.5%) | 4.14 → 3.85 | 0.000761 → 0.000855 (+12.3%) |
| AVIF 256 px | 111.73 → 120.31 (+7.7%) | 123.46 → 169.11 (+37.0%) | 6.76 → 18.54 | 0.000589 → 0.000557 (-5.4%) |
| JPEG XL 256 px | 19.33 → 20.80 (+7.6%) | 24.81 → 34.78 (+40.2%) | 1.22 → 1.71 | 0.002552 → 0.002379 (-6.8%) |
| GIF 256 px | 0.80 → 0.96 (+19.9%) | 0.86 → 1.41 (+63.0%) | 0.32 → 0.39 | 0.074618 → 0.057933 (-22.4%) |
| Animated WebP 256 px | 2.07 → 2.14 (+3.5%) | 2.89 → 3.05 (+5.5%) | 0.30 → 0.22 | 0.018261 → 0.017398 (-4.7%) |
| APNG 256 px | 5.07 → 5.76 (+13.5%) | 6.92 → 7.16 (+3.5%) | 0.68 → 1.20 | 0.007381 → 0.006691 (-9.3%) |
| BMP 256 px | 4.33 → 4.54 (+4.8%) | 5.55 → 6.84 (+23.2%) | 0.79 → 0.68 | 0.011844 → 0.011040 (-6.8%) |
| GIF 800 x 600 | 1.56 → 1.76 (+13.0%) | 1.93 → 2.08 (+7.8%) | 0.20 → 0.16 | 3.749798 → 3.290641 (-12.2%) |
| Animated WebP 1080p | 6.35 → 7.33 (+15.4%) | 7.30 → 8.92 (+22.2%) | 0.21 → 1.21 | 3.921220 → 3.474477 (-11.4%) |
| APNG 1080p | 21.82 → 25.12 (+15.1%) | 24.96 → 29.67 (+18.9%) | 0.61 → 6.07 | 1.141015 → 1.048046 (-8.1%) |

## Navigation in large folders

The [folder test](../tools/stage53_folder.cpp) populates a separate temporary folder for each run with 10,000 supported file names in eight formats, 1,000 unsupported files and 100 directories named like images. The files are empty. The test measures the native selectors without file decoding. It checks both neighbours, wraparound in both directions and list updates after insertion and rename. Windows may reuse its directory index while the change watch remains valid. The Mac reader scans the folder and keeps the two nearest entries.

The [Windows job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52338708638) and both Apple jobs run the two versions twice each in balanced order. In milliseconds, the first column is the mean first lookup, followed by the median and nearest-rank p95 of the 80 following lookups per version. The last column averages the first lookup after each change. Neither selector changed in this release. These first lookups are too variable to establish a change in performance.

| Host | First | Following | Following p95 | After change |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 45.4530 → 4.9793 | 0.0010 → 0.0009 | 0.0015 → 0.0011 | 4.8148 → 4.6466 |
| Windows ARM64 | 204.8012 → 5.0025 | 0.0010 → 0.0010 | 0.0015 → 0.0012 | 4.3590 → 4.2363 |
| macOS 15 arm64 | 15.9984 → 15.7220 | 14.0652 → 13.4828 | 15.7568 → 15.3712 | 15.1708 → 14.1809 |
| macOS 26 arm64 | 21.8862 → 20.3504 | 18.4732 → 17.0589 | 29.3969 → 21.9598 | 18.8926 → 17.7414 |

## Large raster and animation checks

The [large raster test](../tests/large_raster_tests.cpp) streams generated 24-bit BMP input. The table shows a single 256 px thumbnail request per size and version in ms. Maximum read size did not increase and stayed at or below 510,000 bytes. The same suite verifies full-size crops, an overview and viewport access. These single timings indicate scale and can vary substantially.

| Host | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 63.93 → 65.78 | 81.61 → 81.94 | 128.85 → 129.25 | 259.81 → 253.12 |
| Windows ARM64 | 62.57 → 68.00 | 79.20 → 79.18 | 114.44 → 114.18 | 227.54 → 228.54 |
| macOS 15 arm64 | 55.52 → 41.70 | 65.05 → 54.99 | 102.09 → 91.13 | 173.89 → 159.31 |
| macOS 26 arm64 | 44.59 → 42.76 | 47.94 → 44.07 | 105.02 → 114.71 | 209.12 → 177.57 |

The [frame test](../tests/stage28_render.cpp) times in-memory rendering. Each value in ms is the average of the two per-run medians. Pixel fingerprints matched in every rendering, focus and colour probe. This measures rendering cost separately from playback pacing.

| Host | GIF | APNG | WebP | SVG motion | Lottie motion |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.442 → 0.403 | 0.163 → 0.161 | 0.484 → 0.469 | 1.126 → 1.122 | 0.287 → 0.297 |
| Windows ARM64 | 0.360 → 0.361 | 0.114 → 0.115 | 0.427 → 0.418 | 0.773 → 0.776 | 0.058 → 0.061 |
| macOS 15 arm64 | 0.570 → 0.332 | 0.129 → 0.131 | 0.610 → 0.319 | 0.686 → 1.004 | 0.146 → 0.145 |
| macOS 26 arm64 | 0.316 → 0.331 | 0.097 → 0.093 | 0.256 → 0.289 | 0.534 → 0.526 | 0.077 → 0.070 |

In the [Apple surface test](../tests/stage34_apple.cpp), the animation player advances through 12 GIF frames. The test retains the first 12 surfaces across 16 further loops, releases the player and verifies all retained pixels. Values are the median of four per-run medians and of four per-run maxima, in ms per loop.

| Host | Median | Maximum |
| --- | ---: | ---: |
| macOS 15 arm64 | 0.005 → 0.011 | 7.681 → 7.670 |
| macOS 26 arm64 | 0.007 → 0.009 | 6.828 → 4.833 |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.5.1 → 1.5.2 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 83.57 → 79.50 | 79.54 → 77.96 | 85.96 → 84.69 |
| Windows ARM64 | 65.19 → 56.20 | 53.29 → 53.65 | 60.15 → 55.06 |
| macOS 15 arm64 | 657.32 → 351.55 | 195.75 → 165.30 | 221.23 → 180.55 |
| macOS 26 arm64 | 764.50 → 433.65 | 454.40 → 369.55 | 536.08 → 717.46 |

The native 1.5.2 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.84 | 7.89 | 7.89 | 1030.12 |
| Windows ARM64 | 9.38 | 9.42 | 9.42 | 615.61 |
| macOS 15 arm64 | 10.06 | 10.12 | 10.14 | 363.755 |
| macOS 26 arm64 | 6.33 | 6.33 | 6.33 | 348.21 |

## Binary sizes

KiB, 1.5.1 → 1.5.2. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism. The size comparison uses the 1.5.1 package from macOS 15 and the 1.5.2 package from macOS 15. Each startup comparison uses the same host and toolchain for both versions.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6903.5 → 6932.0 | 4794.0 → 4819.0 | 13176.0 → 13229.5 | 461.5 → 461.5 |
| Windows ARM64 | 6592.0 → 6616.5 | 4465.5 → 4488.5 | 12522.5 → 12570.0 | 461.0 → 461.0 |
| macOS 15 arm64 | 5927.2 → 5948.3 | 5258.9 → 5278.7 | 5734.1 → 5752.0 | — |

## Qualification records

The [development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage57-1.5.2) carries the tests and provenance. The tested release sources are [e8ac2b41f8d4](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/e8ac2b41f8d4cc020b788884d7db5edf6d39b08d7c431f3827fdc964d9e463c2). The 1.5.2 macOS installer comes from the minimum supported OS, macOS 15. Bundle contents matched the tested app and Quick Look extension. Both Apple jobs record frame indices and timestamps directly after the front image assignment and compute CRCs after playback. The paired baseline uses [d4eac86ed829](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/d4eac86ed829a012b5424dddd081cc237724b7df638f0db42a52949274323a5c) (1.5.1). The [shipping tree](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.5.2) is a separate production export. It excludes the corpora, test tools and workflows.

[Windows and portable regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52338708570) · [Standalone Windows kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52338708693) · [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52338708494) · [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52338708835) · [Windows folder navigation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52338708638) · [Public corpus replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52334726318)

### How to repeat the checks

1. In the development tree use the [build instructions](RELEASE_1.5.2_README.md#build-the-self-contained-source) with testing enabled. See [the qualification jobs](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/e8ac2b41f8d4cc020b788884d7db5edf6d39b08d7c431f3827fdc964d9e463c2/.github/workflows) for the exact toolchain, baseline commits, commands and run order. Run the complete registered suite in a Release build with `ctest --test-dir build -C Release --output-on-failure --no-tests=error`. For single-configuration builds choose Release during configuration.
2. For [viewport checks](../tools/stage57_zoom.cpp), link the probe against the same native libraries as stage57_pixels and send one file at a time to standard input. The [reference test](../tests/stage57_tests.cpp) checks reference projection, block dimensions, sample boundaries, incomplete streams and concurrent rows. The registered [long timeline test](../tests/stage56_tests.cpp) covers streamed tails, late failure, vector holds and looping. The [row test](../tests/stage55_tests.cpp) checks exact row restoration, palette handling and playback against scalar decoding. For the external motion sets fetch each HTTPS item as bytes, check the declared length and SHA-256 and pipe the bytes separately to [stage48_playback](../tools/stage48_playback.cpp) and [stage42_replay](../tools/stage42_replay.cpp) with `--motion` on the latter. Compare frame count, plays, wrap, sizes and image hashes. Timing fields depend on the host. The test entry points link against the project codec and thumbnail libraries. The release does not download a test corpus.
3. For the Apple timing runs, use the unmodified application builds for package and performance checks first. The clock and paint tests then replace only the entry point in two disposable copies. Never ship the instrumented app. Verify installer payloads, architectures and versions and compare the production export against the tag.

Windows installers are unsigned. The macOS application and Quick Look extension are ad hoc signed. The installer is unsigned and has no Apple notarisation. System policy can restrict installation or extension activation. Hosted checks do not cover physical Snapdragon hardware, panel latency, cold boot, manual Explorer or Finder interaction or an in-place macOS upgrade. Finder routing for specialised formats depends on its content-type classification. Known codec and document limitations are listed in the [product overview](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1.5.2/README.md#supported-files) and [Stage 54 report](STAGE_54.md).

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.5.2) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52346309068)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.5.1 and skipped the update from 1.5.2.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.5.2-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.2/ClassicPhotoViewer-1.5.2-Windows-ARM64-source.zip) | 1817710 | `be85295a42f0b2ee48ec638cb3af5b8123b81ab5e1280ed58104a8d6372db7f6` |
| [ClassicPhotoViewer-1.5.2-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.2/ClassicPhotoViewer-1.5.2-Windows-x64-AMD64-source.zip) | 1818671 | `c1cbb5dca95c58252c465564719668cd5709deb58d6b39f5f8b04ec5cefaa4a5` |
| [ClassicPhotoViewer-1.5.2-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.2/ClassicPhotoViewer-1.5.2-macOS-Apple-silicon-arm64-source.zip) | 1667101 | `7cd7a1fcd6f7233525015c353a18109576f0f4e319d44fbff019624b73fe380f` |
| [ClassicPhotoViewer-1.5.2-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.2/ClassicPhotoViewer-1.5.2-macOS-Apple-silicon-arm64.pkg) | 5890097 | `19b5b0d848aeefa7339cb50d90eca9196a2505a9472aeb72a0c77f491b8cea30` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.2/ClassicPhotoViewerSetup-arm64.exe) | 12871680 | `ed4f06fd658465cfa4374e68daabb33fbea3c71b17ffa24b8862e361e6311a21` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.2/ClassicPhotoViewerSetup.exe) | 13547008 | `4a4b6c67a1fb37d8efd1e21b0bb720f58464d8a26850df31fd5d6e8febf63192` |
