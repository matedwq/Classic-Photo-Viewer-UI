# Stage 78 · Classic Photo Viewer UI 1.7.3

[Roadmap](ROADMAP_AFTER_1.7.0.md) · [Stage 77](STAGE_77.md) · [Development reference](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/650cc425d490f6ddacf571b39c4edf09fe8c734e062354a0a6a15e8f0aaecf2d) · [Qualified candidate](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/d27aada322e788ea74198a1170face19502aa543fdf04f9f1b565a7b9b42de9e)

Windows x64 (AMD64), Windows ARM64 and macOS Apple silicon (arm64). Comparisons run from 1.7.2 to 1.7.3. Lower timings and memory are better. Higher CPV-2 scores and throughput are better. Each pair comes from the same host.

## User-facing measurements

| Host | GIF first frame, ms | GIF loop, ms | GIF rolling median, ms | First 256 px, ms | Four more sizes, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 2.153 → 1.611 (-25.18%) | 4.713 → 4.751 (+0.82%) | 1.667 → 1.584 (-4.98%) | 7.214 → 7.125 (-1.23%) | 26.462 → 6.006 (-77.30%) |
| macOS 26 | 2.273 → 1.733 (-23.74%) | 4.887 → 4.866 (-0.42%) | 0.967 → 0.981 (+1.51%) | 7.808 → 7.872 (+0.82%) | 27.838 → 6.730 (-75.82%) |

The first two columns cover 24 public GIFs. Loop time includes the first frame and each subsequent presentation without display sleeps. The rolling median uses a generated animation and includes the display handoff. The file-provider columns cover 40 originals. The last column adds the 96, 128, 512 and 1,024 px requests per trial before taking medians. The file-provider test includes byte validation, decoding, cache lookup and resampling. Absolute times in these columns are geometric means of per-file medians except for the rolling queue. Finder scheduling and service startup are outside this measurement.

### What changed in practice

* On macOS 26 preparing the first frame across 24 public GIFs took **23.74% less time**. Preparing the entire loop took 0.42% less. A second virtual Mac using the same revisions measured 28.86% and 2.86% less time respectively. The largest improvement is in preparing that first frame. On macOS 15 the first frame took 25.18% less time and the loop took 0.82% longer. On the second macOS 15 host the two times fell by 25.51% and 3.02%. Holding 12 published frames until the end reduced median GIF preparation by 11.24% on the first host. With three frames of lookahead, the median increased 1.5% and p95 fell 17.4%.
* The 40-file provider test alternates between versions. A sequence of six requests per file (256 px twice, then 96, 128, 512 and 1,024 px) went from 39.744 to 19.606 ms on macOS 15 and from 42.777 to 21.971 ms on macOS 26. These geometric means of per-file medians fell by **50.67%** and **48.64%**. Most of this saving is from reuse on APNG and WebP. The first request in each sequence changed by −1.23% and +0.82%. In a separate test with a fresh process per request, the first 256 px result took 8.574 → 8.802 ms on macOS 15 (+2.66%) and 7.854 → 7.803 ms on macOS 26 (−0.65%). Four more sizes of JPEG XL took 4.28% longer on macOS 26. Reuse requires an eligible original in the same process.
* The ten-format stream test bypasses the file cache. Warm median times were 0.1% higher on macOS 15 and 0.7% higher on macOS 26. The corresponding p95 aggregates increased 14.7% and 14.3%. Changes to first-request latency and repeat performance are reported separately below.
* In an [earlier build](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53014564132), splitting medium opaque GIF replacements across workers increased the 32-pair macOS 26 median from 0.941 to 1.342 ms (+42.59%, slower in all 32 comparisons). The [revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/348dea175d1309a4fc501dc81d754fb5fcde9a61b6ea7b2d8a95aab6ea3231ed) restored the one-megapixel threshold and simplified dirty region detection. The final interleaved GIF control on macOS 26 still took 8.14% longer on the first host and 1.63% less time on the second. The single-host CPV-2 GIF case rose 13.22%. The real-file speedup does not extend to every synthetic workload.
* Both Macs showed lower photo scores and lower overall scores in the first CPV-2 comparison. In the repeat with four measurements per version, photo and overall scores recovered on macOS 15 (+7.68% and +6.22%). They remained lower on macOS 26 (−4.85% and −4.87%). The Windows 72-file loop time changed by +2.05% on AMD64 and −0.42% on ARM64. No score, workload or quality setting was changed.

### File-by-file changes in elapsed time

Each file has equal weight. For every file, compute the median time of each version, then divide the new median by the old one and subtract one. For the six-request sequence each trial contributes the sum of all six times. Percentiles use linear interpolation between sorted observations at fractional positions from zero to the file count minus one. Negative values indicate less time. The GIFs on both hosts are the same 24 files.

| System | Workload | Faster files | 25th percentile | Median | 75th percentile |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 host 1 | GIF first frame | 24 / 24 | -32.67% | -24.08% | -14.84% |
| macOS 15 host 1 | GIF full loop | 10 / 24 | -2.41% | +1.70% | +5.20% |
| macOS 15 host 2 | GIF first frame | 24 / 24 | -33.72% | -23.63% | -16.96% |
| macOS 15 host 2 | GIF full loop | 14 / 24 | -10.40% | -5.45% | +8.59% |
| macOS 15 host 1 | Six thumbnail requests | 33 / 40 | -71.08% | -67.49% | -2.26% |
| macOS 15 host 1 | Isolated first thumbnail | 13 / 40 | -1.71% | +2.80% | +5.88% |
| macOS 26 host 1 | GIF first frame | 24 / 24 | -27.71% | -23.05% | -19.56% |
| macOS 26 host 1 | GIF full loop | 11 / 24 | -1.27% | +0.20% | +2.00% |
| macOS 26 host 2 | GIF first frame | 24 / 24 | -35.44% | -29.30% | -21.60% |
| macOS 26 host 2 | GIF full loop | 13 / 24 | -9.67% | -0.74% | +3.75% |
| macOS 26 host 1 | Six thumbnail requests | 31 / 40 | -70.11% | -64.55% | -1.06% |
| macOS 26 host 1 | Isolated first thumbnail | 17 / 40 | -3.00% | +1.76% | +3.76% |

The improvement in GIF first-frame latency applies more broadly than the change in full-loop time. The multi-size results depend on requesting more sizes of an image in the same process. The isolated first-request test shows why these savings should not be projected onto an entire folder of unrelated new files.

## Native image decoding

The [AVC picture decoder](../src/avc_picture.inc) reads ordered slices into one coded picture. Prediction neighbours and entropy models reset at slice boundaries. Deblocking honours the filter setting for each slice. Conformance cropping applies after reconstruction. The coded margins remain available to motion compensation. A failed slice cannot install an incomplete reference frame.

The [arithmetic decoder](../src/avc_cabac.inc) implements the frame contexts from ITU-T H.264, sections 9.3 and 9.3.4, using the [normative numeric tables](../src/avc_contexts.hpp). [Inter prediction](../src/avc_prediction.inc) supports P skip and partitions down to 4 × 4. It keeps six-tap intermediates through the quarter-sample luma calculation and uses eighth-sample chroma interpolation. Integer-pel regions within bounds can copy rows directly. No general video player or system codec is involved.

The supported set is progressive 8-bit 4:2:0 AVCI and AVCS with square pixels, default scaling, CAVLC or CABAC, up to 256 NAL units per sample and up to 32 Mi coded pixels within the caller's budget. Forward prediction uses the preceding short-term picture in storage order. B pictures, multiple active references, reordered edits, interlacing, custom prediction weights and 8 × 8 transforms are still outside the implemented subset. These tests use controlled AVC bitstreams in image containers. Camera-origin AVCI and AVCS coverage is unconfirmed.

[Native integration checks](../tests/stage78_avc.inc) exercise real residual syntax, two slices, two forward references, reset, poster selection, display timing and six thumbnail requests. The checks also require rejection of a missing reference, a discontinuous frame number, missing or repeated slices, truncation and an exceeded pixel budget. A local build of the AVC and HEIF playback paths passed these tests under AddressSanitizer and UndefinedBehaviorSanitizer.

The independent verification uses synthetic test patterns. The development host used FFmpeg to produce reference inputs and raw output, outside the application, benchmark and installers. For each sample the project decoder returned cropped Y, Cb and Cr. All sample bytes were compared before computing the [recorded hashes](stage78-avc.csv). All 280 sequence configurations (1,760 frames, 248 distinct encoded samples across configurations) matched byte for byte. Some encoder settings produce identical packets. The 96 earlier single-IDR controls also passed. Camera-origin samples still need separate verification.

For reproduction, the [plane writer](../tools/stage78_planes.cpp) takes display dimensions, an avcC record and a list of length-prefixed access units. The first 256 cases cross two lavfi patterns at 25 Hz (testsrc2 and smptebars), four sizes, one or two slices, four quantizers, deblocking on or off and CAVLC or CABAC. Each has five pictures. The remaining 24 use testsrc2, 98 × 76 or 224 × 128 pixels, 3 or 4 slices, 20 pictures, QP 14 or 39 and all three CABAC initialization choices. Reference generation used 8-bit yuv420p, one thread, an IDR interval of 30, one reference, no B pictures, no scene cuts, no weighted prediction and no 8 × 8 transform. Encoded hashes identify the ordered concatenation of length-prefixed VCL packets. The decoded digest covers every displayed plane in sequence.

The [large-picture controls](stage78-large-avc.csv) add 48 pictures across eight sequences, with the same single-reference prediction, filtering enabled and 1, 4, 8 or 12 slices. They cover 1,280 × 720, 1,918 × 1,076 with cropping on both axes, 1,920 × 1,080 and 3,840 × 2,160. Both entropy decoders matched every reference byte through 4K.

[AVIF alpha](../src/avif_raster.cpp) validates the complete plane before any write. It uses constant divisors for the three supported depths and combines alpha packing with unassociation. Only exact full-scale alpha can skip colour division. The [test](../tests/avif_raster_tests.cpp) checks all 5,376 source alpha values across 8, 10 and 12 bits, including values that round to an opaque or fully transparent display value.

### VVC in HEIF

The [registration authority](https://github.com/mp4ra/mp4ra.github.io/blob/d35e02ae5d2fabb93ac87de4e999b9dd3424bfa4/data/brands.csv) assigns `vvic` to still images and `vvis` to image sequences. The [32 × 32 VVC sample](https://github.com/strukturag/libheif/blob/12a259a5882dd99d45ec5fc77e296a3b620d1e2e/fuzzing/data/corpus/vvc32.heif) is 666 bytes with SHA-256 `4eacc2bb40fc837834dedd923c1fd45cdc98ea4e3ba91ea2edb0c310063a0349`. It carries `vvic`, `mif1`, `vvc1` and `vvcC`. The native viewer and the five thumbnail probes returned no bitmap. This is an unsupported codec. A generic HEIF brand alone cannot establish HEVC support. VVC requires a separate H.266 implementation and verified output. No VVC associations were added.

## Apple silicon

* [GIF decoding](../src/gif.cpp) can retain transparent delta frames as indices. [Presentation](../src/gif_playback.cpp) checks 64 palette indices per reduction when patching an opaque, independently owned image with the same palette. It coalesces adjacent changes and keeps medium replacements on one thread. Replacements of at least 1,048,576 pixels can use independent workers. The [NEON compositor](../src/arch/arm64/gif_blend.hpp) skips complete spans of transparent indices only after checking each lane. Disposal, timing and the previous canvas are preserved.
* The [thumbnail reducer](../src/arch/arm64/thumbnail_sums.hpp) combines byte-identical vertical rows using the sum of their original integer filter weights. Fractional edges, hidden colour, alpha and final rounding are preserved.
* [Quick Look](../ports/macos-arm64/media.hpp) can keep a complete straight-colour poster or lossless repeated rows for eligible PNG, APNG, GIF and WebP requests as well as the existing JPEG XL stills. It compares all bytes used by the decoder before reusing data. Different sizes are filtered from the source. The four-entry cache retains at most 16 MiB. Reduced and partial rasters cannot serve as original pixels.
* The [file-provider test](../tools/stage78_posters.cpp) compared eight successive edge requests with independent stream reads on the [96 original animations](stage78-poster-checks.csv). All 768 results matched in dimensions, alpha flags and every BGRA byte. This portable check ran on Linux. The Apple jobs also compared both releases using fresh native file-provider processes.

## PDF compatibility

Three privately supplied documents were tested locally. The repository contains no copies, extracted text or identifying hashes from those documents. The [native regression cases](../tests/stage78_pdf.inc) construct their own test pages.

* One document failed on its first page and thumbnail. A PDF writer had padded the last ASCII85 tuple after the zlib checksum. The [decoder](../src/deflate.cpp) now accepts up to three zero bytes only at an aligned boundary immediately after ASCII85 decoding. It still validates the actual Adler-32, distances and output limit. Nonzero excess data, extra groups, a bad checksum and padding without ASCII85 are rejected. The second page had a zero-byte, zero-by-zero image in a signature appearance. Ignoring the empty object preserved the rest of the appearance and 115 distinct outlines. An explicit glyph zero in a mapped Identity-H subset can also be drawn.
* The next file referred to unembedded Helvetica and Helvetica Bold. The [original vector substitute](../src/document_sans.inc) uses separate uppercase and lowercase letters, proportional advances, explicit document widths, spacing and weight. Embedded outlines still take precedence. The substitute is an approximation, with limited character coverage. Mean absolute luminance error against the independent rendering dropped from 6.32 to 1.91 on page one and 6.25 to 2.19 on page two on a scale of 0 to 255.
* All 16 image-only presentation pages already opened. They use consecutive Flate and JPEG filters. Their full-page fingerprints and the poster were unchanged. No difference of 160 or more luminance levels was observed at native page size against the independent reference.

All 20 pages were rendered at normal resolution. All 15 requests through the viewer and stream thumbnail entry points succeeded at 96, 128, 256, 512 and 1,024 px. The comparison covers rendering only. Document authenticity and signatures were outside the test.

The [120 public PDF controls](../tests/p524_pdf_corpus.jsonl) gave the same opening outcomes for first pages and 256 px posters before and after the PDF changes. 114 produced each output and six did not. Of the 13 changed pages and 13 changed posters, [12 of each](stage78-pdf.csv) were also checked against a separate MuPDF rasterization. All 24 comparisons reduced mean absolute error over the pixels that changed. Input 113 completed in the viewer but the external comparison failed. Its visual change is unverified. The ledger gives zero-based input indexes, flags for raster availability and pixel changes, then changed-pixel counts, old and new mean errors on those pixels and whole-image counts above an absolute error of 159. Blank columns denote no external comparison. The independent readers ran outside the application and packages.

A separate, previously reported 545-page manual also rendered completely. Every page retained its original comparison statistics from Stage 69, including the number of outlines, dark-pixel counts, rounded mean error and high-error pixel count. The check did not record full raster hashes.

## Image and sequence regression

The [comparison ledger](stage78-comparison.csv) uses the [same 449 SHA-256 identifiers](stage67-comparison.csv) for both versions. The [probe](../tools/stage42_replay.cpp) compares seekable-stream and memory decodes byte for byte. It records the dimensions and pixel fingerprint of the full raster and thumbnails at 96, 128, 256, 512 and 1,024 px. A dash means there is no bitmap. Only the candidate column and reference column are compared. Timings under concurrent load are excluded.

| Format | Files | Full raster | Five thumbnail sizes | Unchanged outcomes |
| --- | ---: | ---: | ---: | ---: |
| HEIC / HEIF | 187 | 181 | 182 | 187 |
| AVIF | 162 | 160 | 160 | 162 |
| JPEG XL | 100 | 91 | 91 | 100 |
| Total | 449 | 432 | 433 | 449 |

One 12,240 × 16,320 HEIC opens through a 6,120 × 8,160 overview. Four 61 × 49 source-resolution reads at the top left, tile boundary, centre and bottom right matched independent, adjoining serial tiles. A request beyond the canvas failed as intended. This gives 433 displayable inputs including the overview. Five HEIC, two conflicting colour and alpha AVIF graphs and nine JPEG XL test inputs returned no image. The negative cases include malformed or incomplete streams. No new format registration is claimed.

* [Zoom](../tools/stage57_zoom.cpp) covered eight AVIF and eight JPEG XL inputs at three positions each at 4×, 8× and 16×. All 144 regions agreed with four individually drawn tiles. Full-size output matched scalar decoding.
* [Playback](../tools/stage47_playback.cpp) agreed on frames, timing and order for 172 presentations across nine AVIF inputs and 178 presentations across ten JPEG XL inputs. Two JPEG XL stills also refined successfully. The 27 JPEG XL conformance samples retained full and thumbnail fingerprints with the codestream split into up to 257 ordered jxlp boxes.
* [HEIF tracks](../tests/stage46_tracks.py) and [AV1 references, crop, alpha and tile checks](../tests/stage57_sequences.py) ran on Windows and both macOS hosts. Each target also ran the native tests and the unchanged CPV-2 and CPV-3 checks.

## Performance

The [scores](stage78-scores.csv) average the two ABBA runs of each version. The [28 individual cases](stage78-performance.csv) include GPix/s, the mean of process medians and the mean of p95 timings. The scalar control checks dispatch separately. Benchmarks generate their inputs in memory before timing. Hosted runners have variable load. Small changes in either direction can reflect scheduling. The data describe these machines and do not guarantee equal changes on other CPUs.

| Host and CPU | Photo score | Thumbnail score | Animation score | Overall score | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) · AMD EPYC 7763 64-Core Processor | 20800.5 → 20443.7 (-1.72%) | 35076.5 → 34915.0 (-0.46%) | 146649.0 → 144276.8 (-1.62%) | 26643.3 → 26222.1 (-1.58%) | 538.2 → 538.5 (+0.05%) |
| Windows ARM64 · Cobalt 100 | 28274.5 → 28206.1 (-0.24%) | 38793.4 → 39311.1 (+1.33%) | 201397.3 → 200988.4 (-0.20%) | 35513.1 → 35484.8 (-0.08%) | 542.5 → 542.1 (-0.08%) |
| macOS 15 arm64 · Apple M1 (Virtual) | 38766.7 → 35883.5 (-7.44%) | 43995.0 → 51414.9 (+16.87%) | 164584.8 → 153828.5 (-6.54%) | 45282.8 → 42982.7 (-5.08%) | 806.6 → 814.2 (+0.94%) |
| macOS 26 arm64 · Apple M1 (Virtual) | 50200.4 → 44769.3 (-10.82%) | 58210.6 → 56580.5 (-2.80%) | 251213.8 → 264687.1 (+5.36%) | 59815.2 → 54719.1 (-8.52%) | 901.9 → 904.1 (+0.24%) |

### CPV-2 timing controls

| Host | GIF 800 × 600, ms | GIF 256 px, ms | PNG 256 px, ms | HEIC 256 px, ms | AVIF 256 px, ms | JPEG XL 256 px, ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 1.784 → 1.857 (+4.10%) | 0.204 → 0.189 (-7.27%) | 51.073 → 52.823 (+3.43%) | 113.877 → 114.355 (+0.42%) | 194.231 → 201.497 (+3.74%) | 30.413 → 30.276 (-0.45%) |
| Windows ARM64 | 1.124 → 1.134 (+0.95%) | 0.228 → 0.215 (-5.50%) | 62.913 → 61.702 (-1.93%) | 101.866 → 101.769 (-0.10%) | 157.102 → 157.696 (+0.38%) | 20.040 → 20.097 (+0.28%) |
| macOS 15 arm64 | 1.232 → 1.213 (-1.58%) | 0.402 → 0.107 (-73.47%) | 43.124 → 37.383 (-13.31%) | 86.804 → 82.535 (-4.92%) | 116.696 → 121.644 (+4.24%) | 24.708 → 24.861 (+0.62%) |
| macOS 26 arm64 | 0.849 → 0.961 (+13.22%) | 0.113 → 0.095 (-15.29%) | 37.212 → 38.300 (+2.92%) | 69.798 → 75.804 (+8.61%) | 100.022 → 109.026 (+9.00%) | 21.104 → 21.406 (+1.43%) |

### Real animations

The [selector](../tools/stage77_motion.py) samples 24 GIF, 24 animated WebP and 24 APNG files across the retained test sets. The [native probe](../tools/stage77_motion.cpp) alternated reference and candidate, using eight pairs per input. It checked the decoded outputs and frame counts. Entries below are geometric means of per-file medians. The [individual results](stage78-real-motion.json) include all 72 file hashes and timings per host.

| Host and input | Frames | Thumbnail, ms | First frame, ms | Loop, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 GIF | 1233 | 0.433 → 0.443 (+2.39%) | 3.526 → 3.582 (+1.58%) | 8.311 → 8.787 (+5.72%) |
| Windows AMD64 WEBP | 1267 | 5.975 → 6.017 (+0.70%) | 18.642 → 18.549 (-0.50%) | 105.458 → 105.005 (-0.43%) |
| Windows AMD64 APNG | 1692 | 0.643 → 0.645 (+0.30%) | 39.059 → 39.434 (+0.96%) | 39.816 → 40.196 (+0.95%) |
| Windows AMD64 ALL | 4192 | 1.184 → 1.198 (+1.13%) | 13.693 → 13.786 (+0.68%) | 32.679 → 33.348 (+2.05%) |
| Windows ARM64 GIF | 1233 | 0.530 → 0.525 (-0.89%) | 3.007 → 2.946 (-2.04%) | 5.596 → 5.523 (-1.29%) |
| Windows ARM64 WEBP | 1267 | 5.483 → 5.457 (-0.47%) | 13.185 → 13.167 (-0.14%) | 76.450 → 76.525 (+0.10%) |
| Windows ARM64 APNG | 1692 | 0.884 → 0.898 (+1.66%) | 43.750 → 43.711 (-0.09%) | 44.662 → 44.639 (-0.05%) |
| Windows ARM64 ALL | 4192 | 1.369 → 1.370 (+0.10%) | 12.015 → 11.924 (-0.76%) | 26.733 → 26.622 (-0.42%) |
| macOS 15 GIF | 1233 | 0.262 → 0.261 (-0.27%) | 2.153 → 1.611 (-25.18%) | 4.713 → 4.751 (+0.82%) |
| macOS 15 WEBP | 1267 | 3.160 → 3.233 (+2.31%) | 9.415 → 9.573 (+1.68%) | 54.763 → 55.339 (+1.05%) |
| macOS 15 APNG | 1692 | 0.617 → 0.629 (+1.87%) | 38.352 → 38.335 (-0.04%) | 38.860 → 38.852 (-0.02%) |
| macOS 15 ALL | 4192 | 0.799 → 0.809 (+1.30%) | 9.196 → 8.393 (-8.73%) | 21.565 → 21.698 (+0.62%) |
| macOS 26 GIF | 1233 | 0.233 → 0.213 (-8.88%) | 2.273 → 1.733 (-23.74%) | 4.887 → 4.866 (-0.42%) |
| macOS 26 WEBP | 1267 | 2.767 → 2.749 (-0.66%) | 9.415 → 9.636 (+2.34%) | 54.140 → 54.552 (+0.76%) |
| macOS 26 APNG | 1692 | 0.574 → 0.597 (+4.11%) | 38.205 → 38.382 (+0.46%) | 38.691 → 38.887 (+0.51%) |
| macOS 26 ALL | 4192 | 0.718 → 0.704 (-1.96%) | 9.351 → 8.623 (-7.79%) | 21.712 → 21.773 (+0.28%) |

### Alternating in-memory controls

The [timing worker](../tools/stage70_interleave.cpp) ran 32 pairs per case. It checks the input and output outside the timer. Windows used three animated formats. Apple silicon also repeated ten thumbnail and three photo inputs. See [Windows pairs](stage78-interleave.json) and [Apple pairs](stage78-applepairs.json).

| Host and input | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| Windows AMD64 GIF | 3.409 → 3.424 (+0.45%) | 3.946 → 4.094 (+3.76%) | 16 |
| Windows AMD64 WebP | 15.554 → 15.595 (+0.26%) | 18.963 → 17.881 (-5.70%) | 16 |
| Windows AMD64 APNG | 30.039 → 29.657 (-1.27%) | 33.373 → 39.000 (+16.86%) | 16 |
| Windows ARM64 GIF | 1.622 → 1.585 (-2.29%) | 1.740 → 1.858 (+6.78%) | 19 |
| Windows ARM64 WebP | 5.574 → 5.600 (+0.47%) | 6.356 → 6.040 (-4.98%) | 9 |
| Windows ARM64 APNG | 22.705 → 22.850 (+0.64%) | 24.178 → 29.063 (+20.20%) | 10 |

| Host and task | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| macOS 15 GIF animation | 1.113 → 1.123 (+0.86%) | 2.350 → 2.205 (-6.19%) | 16 |
| macOS 15 Animated WebP animation | 6.607 → 6.623 (+0.25%) | 8.951 → 7.800 (-12.86%) | 17 |
| macOS 15 APNG animation | 21.008 → 20.073 (-4.45%) | 32.444 → 26.500 (-18.32%) | 17 |
| macOS 15 JPEG XL thumbnail | 16.804 → 16.959 (+0.92%) | 18.064 → 18.712 (+3.58%) | 15 |
| macOS 15 all animation cases | 5.365 → 5.304 (-1.14%) | — | — |
| macOS 15 all photo cases | 40.404 → 40.114 (-0.72%) | — | — |
| macOS 15 all thumbnail cases | 10.646 → 10.541 (-0.99%) | — | — |
| macOS 26 GIF animation | 1.146 → 1.239 (+8.14%) | 1.951 → 1.946 (-0.29%) | 17 |
| macOS 26 Animated WebP animation | 4.720 → 4.663 (-1.21%) | 6.023 → 5.605 (-6.94%) | 18 |
| macOS 26 APNG animation | 19.264 → 19.224 (-0.21%) | 20.735 → 23.681 (+14.20%) | 16 |
| macOS 26 JPEG XL thumbnail | 22.289 → 21.766 (-2.35%) | 23.640 → 23.701 (+0.26%) | 22 |
| macOS 26 all animation cases | 4.706 → 4.807 (+2.16%) | — | — |
| macOS 26 all photo cases | 43.661 → 43.456 (-0.47%) | — | — |
| macOS 26 all thumbnail cases | 9.810 → 9.818 (+0.08%) | — | — |

### Repeated comparisons on different hosts

In the first macOS 26 comparison, the 1.7.2 photo score alone varied from 47,193 to 53,208. A [second pair of virtual Mac jobs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53023380307) therefore checked out the exact same two source revisions. They rebuilt both programs and repeated CPV-2 in BAAB ABBA order, where A is 1.7.2 and B is 1.7.3. The table reports mean scores from four runs per version. It is separate from the original release measurements above.

| Host | Photo score | Thumbnail score | Animation score | Overall score |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 Apple M1 (Virtual) | 30702.433 → 33061.446 (+7.68%) | 48306.664 → 50153.277 (+3.82%) | 160136.517 → 158511.933 (-1.01%) | 37857.578 → 40210.617 (+6.22%) |
| macOS 26 Apple M1 (Virtual) | 47908.259 → 45586.115 (-4.85%) | 58658.507 → 57727.362 (-1.59%) | 274068.395 → 254745.150 (-7.05%) | 58158.618 → 55327.140 (-4.87%) |

The separate worker also repeated the 32 interleaved pairs, with matching input and output fingerprints. Format groups use the geometric mean of the per-case median times.

| Host and case | First host, ms | Second host, ms |
| --- | ---: | ---: |
| macOS 15 GIF | 1.113 → 1.123 (+0.86%) | 1.239 → 1.221 (-1.42%) |
| macOS 15 All animations | 5.365 → 5.304 (-1.14%) | 6.910 → 7.050 (+2.04%) |
| macOS 15 All thumbnails | 10.646 → 10.541 (-0.99%) | 14.677 → 14.028 (-4.42%) |
| macOS 15 All stills | 40.404 → 40.114 (-0.72%) | 49.166 → 50.525 (+2.76%) |
| macOS 26 GIF | 1.146 → 1.239 (+8.14%) | 0.874 → 0.860 (-1.63%) |
| macOS 26 All animations | 4.706 → 4.807 (+2.16%) | 4.186 → 3.975 (-5.04%) |
| macOS 26 All thumbnails | 9.810 → 9.818 (+0.08%) | 9.707 → 9.647 (-0.62%) |
| macOS 26 All stills | 43.661 → 43.456 (-0.47%) | 37.932 → 38.112 (+0.47%) |

The same 72 public animations ran on the second host for each OS. The file SHA-256 identifiers, decoded fingerprints and frame counts matched the first comparison. See the [raw rerun measurements](stage78-recheck.json).

| Host and format | Thumbnail, ms | First frame, ms | Full loop, ms |
| --- | ---: | ---: | ---: |
| macOS 15 GIF | 0.340 → 0.310 (-8.68%) | 2.936 → 2.187 (-25.51%) | 6.792 → 6.587 (-3.02%) |
| macOS 15 WEBP | 4.510 → 4.547 (+0.82%) | 13.689 → 14.153 (+3.39%) | 82.837 → 82.255 (-0.70%) |
| macOS 15 APNG | 0.761 → 0.766 (+0.72%) | 46.077 → 45.537 (-1.17%) | 46.798 → 46.173 (-1.34%) |
| macOS 26 GIF | 0.228 → 0.236 (+3.58%) | 1.977 → 1.407 (-28.86%) | 5.087 → 4.941 (-2.86%) |
| macOS 26 WEBP | 2.908 → 2.866 (-1.44%) | 9.690 → 9.567 (-1.27%) | 57.841 → 56.963 (-1.52%) |
| macOS 26 APNG | 0.656 → 0.676 (+3.04%) | 46.017 → 46.001 (-0.04%) | 46.637 → 46.686 (+0.11%) |

### Isolated first request

The [fresh-process test](../tools/stage78_first.py) made one 256 px request in each new [native worker](../tools/stage78_first.cpp). Timing begins inside the process before opening the file. It excludes executable launch, Finder scheduling and display. Each version ran eight times per file in balanced order. The result includes file access and decoding, with no previous thumbnails in the process. The operating system may have cached file bytes. The two versions agreed on the dimensions, alpha and pixel digest of every pair. The [same test](../tools/stage78_first.py) compared eight cached sizes with fresh stream decodes byte for byte. See the [per-file measurements](stage78-first.json).

The figures use the geometric mean of per-file medians. The 95th percentile pools all observations in each row. This set contains HEIC, JPEG XL, animated WebP and APNG.

| System and input | Files | First request, ms | p95, ms | Faster file medians |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 HEIC | 8 | 61.410 → 62.193 (+1.27%) | 982.098 → 955.241 (-2.73%) | 3 |
| macOS 15 JXL | 8 | 176.239 → 175.146 (-0.62%) | 526.944 → 509.190 (-3.37%) | 3 |
| macOS 15 WEBP | 12 | 2.853 → 2.969 (+4.05%) | 6.703 → 9.412 (+40.41%) | 4 |
| macOS 15 APNG | 12 | 0.924 → 0.965 (+4.45%) | 1.864 → 1.905 (+2.24%) | 3 |
| macOS 15 ALL | 40 | 8.574 → 8.802 (+2.66%) | 608.949 → 672.333 (+10.41%) | 13 |
| macOS 26 HEIC | 8 | 64.518 → 63.297 (-1.89%) | 1183.356 → 1321.910 (+11.71%) | 4 |
| macOS 26 JXL | 8 | 178.895 → 172.861 (-3.37%) | 582.110 → 505.067 (-13.24%) | 6 |
| macOS 26 WEBP | 12 | 2.472 → 2.400 (-2.92%) | 6.695 → 7.992 (+19.37%) | 7 |
| macOS 26 APNG | 12 | 0.763 → 0.797 (+4.44%) | 1.037 → 1.215 (+17.12%) | 0 |
| macOS 26 ALL | 40 | 7.854 → 7.803 (-0.65%) | 561.559 → 569.411 (+1.40%) | 17 |

## Apple file provider and viewer on original files

The [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53021323295) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53021323208) jobs launched a fresh native helper for each input, build and trial in balanced order. The [probe](../tools/stage76_mac.cpp) calls the same file provider as the Quick Look extension. It times 256 px, an immediate repeat, then 96, 128, 512 and 1,024 px. File reads are included. The operating system file cache was not flushed. Finder, extension start-up and physical scanout are outside these numbers. Each animation then goes through the viewer with native row packing. Timing includes preparing and advancing one entire loop, excluding scheduled sleeps and verification. All six thumbnails and every displayed frame and delay contribute to the digest.

The [input selector](../tools/stage76_mac.py) checks lengths and SHA-256 on the 40 public inputs. The table uses geometric means of four-trial per-file medians in ms. The p95 column pools all first requests in the row. Peak resident memory in MiB covers the entire process for that file. [Per-file results](stage78-provider.json) include all timed sizes.

| Host | Public files | First 256 px, ms | First p95, ms | Repeat, ms | First frame, ms | Loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 8 HEIC | 53.010 → 52.120 (-1.7%) | 959.369 → 865.442 (-9.8%) | 22.184 → 21.792 (-1.8%) | — | — | 119.6 → 122.0 (+2.0%) |
| macOS 15 | 8 JPEG XL | 151.852 → 149.472 (-1.6%) | 410.448 → 413.080 (+0.6%) | 0.229 → 0.237 (+3.5%) | — | — | 73.1 → 73.2 (+0.0%) |
| macOS 15 | 12 WebP | 2.610 → 2.482 (-4.9%) | 8.288 → 5.300 (-36.1%) | 0.094 → 0.083 (-11.7%) | 6.251 → 6.323 (+1.2%) | 44.644 → 45.043 (+0.9%) | 28.3 → 25.9 (-8.6%) |
| macOS 15 | 12 APNG | 0.692 → 0.714 (+3.1%) | 0.845 → 0.853 (+0.9%) | 0.027 → 0.027 (-0.3%) | 36.194 → 36.395 (+0.6%) | 36.650 → 36.836 (+0.5%) | 20.6 → 20.4 (-1.3%) |
| macOS 26 | 8 HEIC | 59.806 → 60.719 (+1.5%) | 1021.729 → 1034.304 (+1.2%) | 24.486 → 24.761 (+1.1%) | — | — | 102.6 → 102.5 (-0.1%) |
| macOS 26 | 8 JPEG XL | 187.897 → 187.447 (-0.2%) | 507.393 → 574.941 (+13.3%) | 0.259 → 0.255 (-1.4%) | — | — | 70.3 → 70.5 (+0.2%) |
| macOS 26 | 12 WebP | 2.446 → 2.378 (-2.8%) | 7.701 → 4.680 (-39.2%) | 0.100 → 0.090 (-10.1%) | 6.707 → 6.693 (-0.2%) | 48.089 → 48.071 (-0.0%) | 23.9 → 21.8 (-8.5%) |
| macOS 26 | 12 APNG | 0.769 → 0.806 (+4.8%) | 1.704 → 1.224 (-28.2%) | 0.040 → 0.040 (+0.6%) | 38.916 → 38.970 (+0.1%) | 39.561 → 39.637 (+0.2%) | 21.8 → 21.5 (-1.4%) |

### Fixed inputs in the same file provider

The four CPV-2 inputs were generated in a separate process and used as files in the same test. A new helper was launched for each trial. Values are medians.

| Host | Input | First 256 px, ms | Immediate repeat, ms | Whole loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | HEIC | 66.134 → 74.318 (+12.4%) | 0.101 → 0.086 (-14.4%) | — | 104.0 → 106.1 (+1.9%) |
| macOS 15 | JPEG XL | 18.343 → 18.520 (+1.0%) | 0.126 → 0.137 (+8.3%) | — | 55.9 → 63.2 (+13.0%) |
| macOS 15 | WebP | 3.491 → 3.255 (-6.8%) | 1.561 → 1.556 (-0.3%) | 3.476 → 4.420 (+27.2%) | 59.0 → 57.5 (-2.7%) |
| macOS 15 | APNG | 4.603 → 4.591 (-0.2%) | 0.114 → 0.113 (-0.3%) | 17.051 → 15.065 (-11.7%) | 44.9 → 40.6 (-9.6%) |
| macOS 26 | HEIC | 69.978 → 84.111 (+20.2%) | 0.119 → 0.160 (+35.1%) | — | 57.2 → 57.2 (+0.0%) |
| macOS 26 | JPEG XL | 24.038 → 27.174 (+13.0%) | 0.215 → 0.266 (+24.0%) | — | 29.6 → 29.6 (+0.1%) |
| macOS 26 | WebP | 3.255 → 3.162 (-2.9%) | 1.839 → 2.722 (+48.0%) | 3.434 → 3.660 (+6.6%) | 59.6 → 58.4 (-2.0%) |
| macOS 26 | APNG | 4.837 → 5.892 (+21.8%) | 0.106 → 0.174 (+64.1%) | 21.967 → 22.147 (+0.8%) | 43.6 → 40.8 (-6.3%) |

### Multiple sizes from one original

| Host and format | Files | First 256 px, ms | First p95, ms | Repeat, ms | Four other sizes, ms | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 JXL | 8 | 151.852 → 149.472 (-1.57%) | 410.448 → 413.080 (+0.64%) | 0.229 → 0.237 (+3.50%) | 189.246 → 187.371 (-0.99%) | 73.147 → 73.167 (+0.03%) |
| macOS 15 HEIC | 8 | 53.010 → 52.120 (-1.68%) | 959.369 → 865.442 (-9.79%) | 22.184 → 21.792 (-1.77%) | 826.740 → 807.972 (-2.27%) | 119.597 → 121.992 (+2.00%) |
| macOS 15 APNG | 12 | 0.692 → 0.714 (+3.12%) | 0.845 → 0.853 (+0.86%) | 0.027 → 0.027 (-0.27%) | 2.413 → 0.234 (-90.32%) | 20.641 → 20.370 (-1.31%) |
| macOS 15 WEBP | 12 | 2.610 → 2.482 (-4.88%) | 8.288 → 5.300 (-36.05%) | 0.094 → 0.083 (-11.68%) | 7.881 → 0.593 (-92.47%) | 28.322 → 25.899 (-8.55%) |
| macOS 26 JXL | 8 | 187.897 → 187.447 (-0.24%) | 507.393 → 574.941 (+13.31%) | 0.259 → 0.255 (-1.35%) | 220.035 → 229.456 (+4.28%) | 70.331 → 70.456 (+0.18%) |
| macOS 26 HEIC | 8 | 59.806 → 60.719 (+1.53%) | 1021.729 → 1034.304 (+1.23%) | 24.486 → 24.761 (+1.12%) | 977.600 → 972.178 (-0.55%) | 102.636 → 102.542 (-0.09%) |
| macOS 26 APNG | 12 | 0.769 → 0.806 (+4.79%) | 1.704 → 1.224 (-28.18%) | 0.040 → 0.040 (+0.55%) | 2.656 → 0.246 (-90.73%) | 21.794 → 21.486 (-1.41%) |
| macOS 26 WEBP | 12 | 2.446 → 2.378 (-2.78%) | 7.701 → 4.680 (-39.24%) | 0.100 → 0.090 (-10.10%) | 6.857 → 0.636 (-90.73%) | 23.860 → 21.825 (-8.53%) |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.7.2 and B is 1.7.3. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage78-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53021323295)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 15.456 → 15.502 (+0.3%) | 14.943 → 15.075 (+0.9%) | 18.318 → 21.451 (+17.1%) | 4 |
| PNG | 32.153 → 36.284 (+12.8%) | 31.444 → 35.576 (+13.1%) | 35.287 → 46.659 (+32.2%) | 0 |
| WebP | 80.234 → 82.585 (+2.9%) | 80.642 → 80.626 (-0.0%) | 91.306 → 96.951 (+6.2%) | 5 |
| HEIC | 69.336 → 69.579 (+0.4%) | 68.819 → 68.377 (-0.6%) | 86.310 → 85.345 (-1.1%) | 5 |
| AVIF | 86.065 → 89.745 (+4.3%) | 87.375 → 87.116 (-0.3%) | 102.555 → 109.823 (+7.1%) | 5 |
| JPEG XL | 24.838 → 24.619 (-0.9%) | 23.677 → 23.694 (+0.1%) | 26.003 → 32.077 (+23.4%) | 5 |
| GIF | 0.221 → 0.208 (-5.9%) | 0.110 → 0.095 (-12.9%) | 0.142 → 0.176 (+24.3%) | 5 |
| Animated WebP | 2.349 → 2.265 (-3.6%) | 2.317 → 2.372 (+2.4%) | 2.628 → 2.944 (+12.1%) | 2 |
| APNG | 4.868 → 4.599 (-5.5%) | 4.732 → 4.708 (-0.5%) | 5.777 → 8.170 (+41.4%) | 2 |
| BMP | 4.874 → 5.218 (+7.1%) | 4.391 → 4.401 (+0.2%) | 7.597 → 7.057 (-7.1%) | 4 |
| **Geometric mean** | 12.194 → 12.321 (+1.0%) | 11.103 → 11.109 (+0.1%) | 13.636 → 15.635 (+14.7%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53021323208)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 15.318 → 14.567 (-4.9%) | 14.633 → 14.432 (-1.4%) | 17.599 → 16.678 (-5.2%) | 5 |
| PNG | 33.179 → 32.368 (-2.4%) | 32.472 → 32.520 (+0.1%) | 36.680 → 49.029 (+33.7%) | 3 |
| WebP | 76.751 → 76.325 (-0.6%) | 68.404 → 68.355 (-0.1%) | 76.099 → 86.238 (+13.3%) | 3 |
| HEIC | 58.784 → 64.739 (+10.1%) | 50.602 → 57.228 (+13.1%) | 54.023 → 94.647 (+75.2%) | 0 |
| AVIF | 84.020 → 88.566 (+5.4%) | 79.759 → 80.824 (+1.3%) | 90.071 → 111.009 (+23.2%) | 3 |
| JPEG XL | 16.882 → 18.266 (+8.2%) | 17.163 → 16.574 (-3.4%) | 23.423 → 25.822 (+10.2%) | 4 |
| GIF | 0.170 → 0.157 (-7.4%) | 0.095 → 0.092 (-3.0%) | 0.116 → 0.113 (-2.7%) | 3 |
| Animated WebP | 1.547 → 1.394 (-9.9%) | 1.329 → 1.212 (-8.8%) | 1.597 → 1.396 (-12.6%) | 5 |
| APNG | 3.956 → 4.126 (+4.3%) | 4.034 → 4.061 (+0.7%) | 4.843 → 4.780 (-1.3%) | 3 |
| BMP | 3.501 → 3.880 (+10.8%) | 3.311 → 3.649 (+10.2%) | 4.364 → 5.770 (+32.2%) | 4 |
| **Geometric mean** | 10.169 → 10.283 (+1.1%) | 9.076 → 9.140 (+0.7%) | 10.821 → 12.364 (+14.3%) | |

## Retained images on Apple silicon

The [surface probe](../tools/stage58_surface.cpp) opens three stills and three generated animations. For animations it keeps all 12 published pictures alive until the player has been released, then checks them. Each version ran in eight processes, alternating ABBA BAAB twice. Every process ran one warm-up and five timed iterations per input. The [individual results](stage78-held.json) separate decoding, advancing and creating Core Graphics images. Totals exclude verification and display delays. Component medians need not add up to the median total.

| System | Input | Decode, ms | Advance and publish, ms | Total median, ms | Total p95, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | JPEG | 23.605 → 24.428 (+3.49%) | — | 23.605 → 24.428 (+3.49%) | 37.797 → 39.854 (+5.44%) |
| macOS 15 | PNG | 34.353 → 33.819 (-1.56%) | — | 34.353 → 33.819 (-1.56%) | 47.352 → 42.686 (-9.85%) |
| macOS 15 | WebP | 74.021 → 71.404 (-3.54%) | — | 74.021 → 71.404 (-3.54%) | 82.415 → 79.915 (-3.03%) |
| macOS 15 | GIF | 1.658 → 1.386 (-16.43%) | 0.026 → 0.023 (-8.55%) | 1.682 → 1.409 (-16.21%) | 3.756 → 2.083 (-44.55%) |
| macOS 15 | Animated WebP | 3.278 → 3.023 (-7.78%) | 8.457 → 7.839 (-7.30%) | 11.934 → 10.867 (-8.94%) | 15.511 → 14.414 (-7.07%) |
| macOS 15 | APNG | 16.012 → 15.946 (-0.41%) | 7.884 → 7.133 (-9.52%) | 22.941 → 24.627 (+7.35%) | 33.019 → 31.246 (-5.37%) |
| macOS 26 | JPEG | 35.084 → 35.433 (+0.99%) | — | 35.084 → 35.433 (+0.99%) | 41.925 → 41.218 (-1.69%) |
| macOS 26 | PNG | 38.570 → 39.084 (+1.33%) | — | 38.570 → 39.084 (+1.33%) | 59.149 → 44.984 (-23.95%) |
| macOS 26 | WebP | 74.085 → 74.263 (+0.24%) | — | 74.085 → 74.263 (+0.24%) | 85.928 → 88.259 (+2.71%) |
| macOS 26 | GIF | 1.007 → 0.898 (-10.83%) | 0.031 → 0.028 (-11.03%) | 1.041 → 0.924 (-11.24%) | 1.664 → 1.604 (-3.63%) |
| macOS 26 | Animated WebP | 3.095 → 3.529 (+14.02%) | 4.524 → 4.747 (+4.92%) | 7.685 → 8.232 (+7.12%) | 10.103 → 15.236 (+50.82%) |
| macOS 26 | APNG | 18.733 → 20.153 (+7.58%) | 4.610 → 4.588 (-0.49%) | 23.464 → 24.491 (+4.38%) | 27.459 → 36.207 (+31.86%) |

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage78-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53021323295) | GIF | 1.667 → 1.584 (-5.0%) | 2.039 → 1.965 (-3.6%) | 0.028 → 0.027 (-2.9%) | 3 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53021323295) | WebP | 8.174 → 6.659 (-18.5%) | 11.935 → 9.331 (-21.8%) | 4.588 → 3.744 (-18.4%) | 5 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53021323295) | APNG | 21.867 → 20.505 (-6.2%) | 26.794 → 26.944 (+0.6%) | 4.582 → 4.468 (-2.5%) | 5 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53021323208) | GIF | 0.967 → 0.981 (+1.5%) | 1.367 → 1.129 (-17.4%) | 0.034 → 0.036 (+4.9%) | 3 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53021323208) | WebP | 6.529 → 6.663 (+2.1%) | 7.798 → 8.040 (+3.1%) | 3.465 → 3.518 (+1.5%) | 4 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53021323208) | APNG | 22.688 → 21.936 (-3.3%) | 28.005 → 23.871 (-14.8%) | 3.616 → 3.448 (-4.6%) | 6 |

## Viewer launch and focused timing

The [launch test](../tools/stage25_startup.py) opens the same generated 1920 × 1080 BMP in a fresh viewer process each time. Each job records the first launch of 1.7.2 and 1.7.3, then alternates them in five blocks of old, new, new, old. Windows measures the time to the window title containing the file name. The macOS measurement includes the full application self-test and exit. These are different operations. Compare versions only within a row. The first invocation can benefit from filesystem caching and is a single observation. [All launches](stage78-startup.json) are in milliseconds.

| Host | First, ms | Subsequent median, ms | Subsequent maximum, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 75.74 → 80.01 (+5.63%) | 81.51 → 80.58 (-1.14%) | 91.45 → 84.80 (-7.26%) |
| Windows ARM64 | 64.47 → 55.16 (-14.44%) | 52.93 → 52.23 (-1.32%) | 54.89 → 55.41 (+0.95%) |
| macOS 15 arm64 | 635.15 → 335.88 (-47.12%) | 171.85 → 167.86 (-2.32%) | 190.27 → 272.09 (+43.00%) |
| macOS 26 arm64 | 1231.47 → 824.15 (-33.08%) | 678.01 → 370.95 (-45.29%) | 791.66 → 783.00 (-1.09%) |

The [focused decoder test](../tests/stage33_focus.cpp) ran twice per build. Each entry is the mean of the two process medians in milliseconds. Each workload produced one fingerprint across versions and architectures. [Inputs and fingerprints](stage78-repeat.json) accompany the table.

| Host | PNG thumbnail | HEIC thumbnail | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 50.835 → 53.220 (+4.69%) | 116.642 → 114.979 (-1.43%) | 2.028 → 2.011 (-0.87%) | 8.728 → 8.764 (+0.42%) | 24.506 → 25.065 (+2.28%) |
| Windows ARM64 | 62.448 → 62.038 (-0.66%) | 103.143 → 103.133 (-0.01%) | 1.573 → 1.592 (+1.24%) | 5.687 → 5.743 (+0.99%) | 25.592 → 23.069 (-9.86%) |
| macOS 15 arm64 | 31.563 → 31.310 (-0.80%) | 67.124 → 71.397 (+6.37%) | 1.171 → 1.167 (-0.36%) | 8.033 → 8.224 (+2.37%) | 22.090 → 21.986 (-0.47%) |
| macOS 26 arm64 | 44.564 → 48.155 (+8.06%) | 77.195 → 75.198 (-2.59%) | 1.280 → 0.865 (-32.47%) | 5.583 → 4.932 (-11.67%) | 25.427 → 20.548 (-19.19%) |

## Release checks

The final builds and regression jobs below all used the [same revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/d27aada322e788ea74198a1170face19502aa543fdf04f9f1b565a7b9b42de9e) including the PDF fixes. An earlier Windows AMD64 run encountered a transfer failure for an animated WebP. The full recheck includes transport retries with identical length and digest checks.

* [Windows AMD64 and ARM64, Linux x64 and ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53021323200), [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53021323295) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53021323208) ran 1,354 CTest invocations without failures or skips. Counts by host are Windows x64 (AMD64) 229, Windows ARM64 229, macOS 15 arm64 225, Linux x64 223, Linux ARM64 223, macOS 26 arm64 225. Linux validates the shared code. It has no release package.
* [The four animation shards](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53021323349), [the two full Windows checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53021323219) and the two Apple jobs each covered 681 GIF, 651 animated WebP and 532 APNG files. Each system checked 1,864 loops with 112,439 frames plus five thumbnail sizes, as well as the previous raster and regional checks. These sets overlap. Counts refer to separate tests.
* [Vector and animation checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53021323248) matched 1,443 recorded results and 111 SVGA controls.
* [The 2,736-file public regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53021323341) reproduced 2,396 recorded outcomes in the first pass. [The replay ledger](stage78-public-rechecks.csv) records the 340 remaining inputs, lengths, SHA-256 identifiers and mirror results. Rechecks brought the total to 2,650. The 86 missing originals were unavailable from the source and verified mirrors. They remain untested in this run. Reproduced outcomes include expected refusals.
* [Windows source kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53021323211) and the Apple jobs also compiled independently exported sources. [Installer lifecycle tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53025289092) covered installation of 1.7.2, upgrade to 1.7.3 and removal on four hosts. The Windows checks include Explorer registration. The Apple package includes the viewer and Quick Look extension. The public release contains three installers and three architecture-specific source kits only.

Windows packages are unsigned. The macOS application and Quick Look extension are ad hoc signed. The installer has no Developer ID signature or Apple notarization. The Windows ARM64 host does not measure a physical Snapdragon laptop. Apple measurements use virtual Apple silicon hosts. Manual interaction on individual devices remains outside these automated checks.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.7.3) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53028814295)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.7.2 and skipped the update from 1.7.3.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.7.3-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.3/ClassicPhotoViewer-1.7.3-Windows-ARM64-source.zip) | 1960684 | `57a710ea6e22cff5c5dc26431f8da66c154acb3ac694eff330ab7281cbd8b7aa` |
| [ClassicPhotoViewer-1.7.3-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.3/ClassicPhotoViewer-1.7.3-Windows-x64-AMD64-source.zip) | 1961920 | `754f1f3f2bd781e943a5250cab8ff9f3ebeebaeb7f845c6f71b0278ea04a208e` |
| [ClassicPhotoViewer-1.7.3-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.3/ClassicPhotoViewer-1.7.3-macOS-Apple-silicon-arm64-source.zip) | 1816181 | `b97620d4f7f4469be02bf3e46a18244a1db65aaa52eac0fe7eb553567e0e7728` |
| [ClassicPhotoViewer-1.7.3-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.3/ClassicPhotoViewer-1.7.3-macOS-Apple-silicon-arm64.pkg) | 6261774 | `33e18e5373f50b7e91acc70be43a2c1d84c11d558128cc8742d76524a2efb792` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.3/ClassicPhotoViewerSetup-arm64.exe) | 13764608 | `e5cfb6b09d6df5dd17417a7f1f315238ec3b69e8b5668174fb578acff2cb18c3` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.3/ClassicPhotoViewerSetup.exe) | 14467072 | `810d14e02b5f62feb345462283309887d4e1577f10cb6325d90c989df0194d0f` |
