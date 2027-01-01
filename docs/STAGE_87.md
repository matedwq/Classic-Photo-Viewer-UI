# Stage 87 · Classic Photo Viewer UI 1.8.2

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.8.2) · [Plan for stages 86–95](ROADMAP_AFTER_1.8.0.md) · [Code under test](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/ced5c160ac0a55091347d8379027d1df370c6844ab6872c24ca5f4f61e84dfd3) · [1.8.1 baseline](STAGE_86.md)

All comparisons read **1.8.1 → 1.8.2**. Lower time and peak memory are better. Higher benchmark scores and GPix/s are better. All Apple jobs ran on virtual Apple silicon. The measurements describe these runs. File caches, runner load and CPU frequency can vary.

## JPEG XL and macOS thumbnails

The 100-file JPEG XL comparison on macOS 26 found identical results for 91 accepted and nine rejected inputs. Among the 91, first-image decoding took 1.77% less time and 256 px thumbnails took 1.22% less time. The ten largest eligible files still took 0.98% longer to decode and 1.64% longer to thumbnail. First display from disk on that subset also took 2.02% longer.

On macOS 26, modular JPEG XL took **3.859 ms instead of 4.810 ms** (19.77% less time). The largest change in the isolated macOS 26 tests was conversion of 12-bit JPEG XL samples, down from 5.487 to 3.128 ms. This step accounts for only part of a decode. On a second host, 24 MP lossless JPEG XL took 16.86% less time while 12 MP lossy JPEG XL took 0.60% more time.

In the 256 px stream test on macOS 26, a first JPEG XL thumbnail took 24.042 → 22.213 ms and a repeated request took 24.563 → 22.259 ms. Across ten formats, first requests took 0.4% longer, repeated requests took 1.2% less time and the geometric mean of the per-format p95 times fell by 4.2%. Starting a fresh process for each of 40 real files gave a 0.26% increase in the mean of the medians and a 4.69% increase in pooled p95. The eight JPEG XL files in that set took 1.91% less time, with p95 down 6.10%.

The second macOS 26 worker measured a 0.12% increase for the JPEG XL thumbnail and a 0.05% increase across ten thumbnail medians. The CPV-2 thumbnail score fell in both sessions. The measurements support a gain in lossless JPEG XL and some resizing operations. They do not establish a general speedup for all thumbnails or for Finder. Both sessions and the slower results appear below.

### WebP and JPEG XL

The lossless WebP decoder reuses signed colour coefficients across each block. It can process independent scanlines in parallel. On ARM64 it uses NEON for the green additions and for saturating JPEG XL modular channels to bytes. For compatible integer JPEG XL planes the viewer computes the final transfer value once per possible code. Matrix ICC, HDR and associated-alpha processing still follow their own paths.

The [C++ probe](../tools/stage83_transforms.cpp) uses three deterministic 1,603 × 1,001 inputs. The first two measure decoding a VP8L payload with two colour transforms and a modular JPEG XL codestream. The last one isolates conversion from decoded 12-bit planes. It excludes entropy decoding. Each comparison uses the same input and complete output digest for 32 alternating pairs after two warm-ups. The table gives the median on each system. The [raw measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221893) and [digests](stage87-transforms.csv) are independent of CPV-2.

| Host | VP8L, ms | Modular JPEG XL, ms | 12-bit JPEG XL colour only, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 5.925 → 6.049 (+2.10%) | 8.441 → 6.430 (-23.82%) | 7.281 → 4.804 (-34.02%) |
| Windows ARM64 | 2.311 → 2.228 (-3.58%) | 4.507 → 4.370 (-3.04%) | 3.519 → 2.516 (-28.50%) |
| macOS 15 arm64 | 2.095 → 2.136 (+1.92%) | 3.494 → 2.782 (-20.37%) | 3.536 → 2.381 (-32.67%) |
| macOS 26 arm64 | 2.250 → 2.327 (+3.40%) | 4.810 → 3.859 (-19.77%) | 5.487 → 3.128 (-42.99%) |

### Thumbnail reduction in isolation

The [area probe](../tools/stage87_area.cpp) measures resizing an already decoded BGRA buffer. The first two inputs reduce 1,602 × 1,002 pixels to 801 × 501. The other two start at 1,501 × 999 with a 961 px long edge. Each pair covers opaque and varying alpha. Timing excludes input construction, hashing and file I/O. Each cell shows the two medians in ms over [32 alternating pairs](stage87-area.csv). The workers verify the input and full output digest, dimensions and transparency. These times exclude Quick Look and Explorer overhead.

| Host | Half size, opaque | Half size, alpha | Fractional, opaque | Fractional, alpha |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 3.802 → 3.750 (-1.37%) | 3.879 → 3.869 (-0.25%) | 4.683 → 4.708 (+0.54%) | 10.198 → 11.247 (+10.28%) |
| Windows ARM64 | 0.467 → 0.176 (-62.34%) | 0.780 → 0.251 (-67.90%) | 2.689 → 1.746 (-35.07%) | 3.530 → 2.442 (-30.83%) |
| macOS 15 arm64 | 0.359 → 0.372 (+3.60%) | 0.669 → 0.626 (-6.49%) | 2.748 → 1.826 (-33.56%) | 3.209 → 2.248 (-29.96%) |
| macOS 26 arm64 | 0.226 → 0.237 (+4.56%) | 0.481 → 0.373 (-22.51%) | 2.580 → 2.166 (-16.06%) | 3.792 → 2.896 (-23.61%) |

### JPEG XL on 100 public files

The first-display test below measured a 2.02% increase in time on the ten largest eligible JPEG XL files on macOS 26. A [separate run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53191814355) on macOS 26.7.3 then used all 100 public JPEG XL inputs. The [native probe](../tools/stage87_jxl.cpp) starts with bytes in memory and measures the first decoded image and a separate 256 px thumbnail in the same process. Animation timing is excluded. Each process checks dimensions and full pixel fingerprints against a scalar decode. This excludes disk access, screen updates and fingerprinting. Each input contributes eight alternating pairs, with a fresh process for each build in each pair. The 9 unchanged refusals are excluded from the timings and retained in the [file-level results](stage87-mac-jxl.csv).

The table uses the geometric mean of per-file medians. A faster count compares medians for the same file. The last two rows partition the first row.

| Selection | Files timed | First image, ms | Faster | 256 px, ms | Faster |
| --- | ---: | ---: | ---: | ---: | ---: |
| All accepted inputs | 91 | 13.353 → 13.117 (-1.77%) | 51 | 10.278 → 10.152 (-1.22%) | 46 |
| Ten largest from the first-display test | 10 | 185.292 → 187.110 (+0.98%) | 5 | 143.589 → 145.938 (+1.64%) | 4 |
| Other accepted inputs | 81 | 9.651 → 9.448 (-2.11%) | 46 | 7.422 → 7.305 (-1.57%) | 42 |

## Changes in the native C++23 code

* JPEG XL modular groups reuse channel storage within a worker. The prefix decoder reads runs of zero residuals from the same bit window, stopping at each row boundary. Eligible direct RGB and straight RGBA groups can finish in the destination surface. ARM64 uses saturating NEON packing. The integer transfer path resolves channel layout before converting a row. Matrix profiles, HDR, associated opacity and floating point samples retain separate handling.
* ARM64 thumbnail reduction splits exact half-size output into independent bands and integrates fractional reductions down to just above one source pixel per destination pixel. Opaque shortcuts still verify alpha. Transparent pixels use the original integer area weights and a single final rounding step.
* Eligible multi-pass VarDCT JPEG XL stills can present an early pass for non-XYB data as well. The complete pass replaces it. The viewer does not request that preview when the opacity data is incomplete. A timed AVIF can retain the last displayed colour and mask while consuming reference-only AV1 samples. An initial hidden frame must become visible before presentation. A decode-only composition timestamp consumes no display interval.
* HEIF can follow up to 32 compatible HEVC items, including the independent anchor. The reader checks mandatory references, dimensions, colour declarations, picture order, work and thumbnail budgets. It rejects cycles and ambiguous dependencies. A fallback anchor remains a poster.
* AVCI and AVCS support 8×8 intra prediction, the inverse 8×8 transform for flat High Profile CAVLC pictures, and explicit luma and chroma weights on a single reference. Edits may require preroll or replay from a sync point. The decoder validates a fresh reference there. Interlacing, CABAC with 8×8 transforms, B pictures, custom scaling lists and multiple active references remain outside this subset.
* The [VVC reader](../src/vvc.cpp) inspects a single-extent VVC still in HEIF. It checks configuration fields, NAL lengths, parameter references, dimensions and the IDR header prefix. Diagnostics report VVC and sample precision for this subset. It does not reconstruct VVC pixels. The [public 32 × 32 file](https://raw.githubusercontent.com/strukturag/libheif/12a259a5882dd99d45ec5fc77e296a3b620d1e2e/fuzzing/data/corpus/vvc32.heif) yielded 8-bit 4:2:0, profile 1, level IDC 16 and one slice. [Tests](../tests/stage87_tests.cpp) also exercised all 666 shorter prefixes and six invalid header changes.

## Pixel comparisons

| Kind | Inputs | First image | Five sizes | Cycles | Frames | Matches 1.8.1 | Matches scalar |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| AVIF | 100 | 100 | 100 | 9 | 124 | 100 | 100 |
| HEIC | 187 | 181 | 182 | 21 | 632 | 187 | 187 |
| JXL | 100 | 91 | 91 | 8 | 176 | 100 | 100 |

The [native replay](../tools/stage87_pixels.cpp) reads [public inputs](../tests/compatibility_corpus.jsonl) pinned by SHA-256. Each [output digest](stage87-pixels.csv) covers the first image, five thumbnail sizes from 96 through 1,024 px, and the first cycle with frame durations for recognised sequences. Equal refusals count as matches. A first image can include a partial result or poster. The table separates completed cycles from first images.

[All four replay jobs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53189426405) agreed with 1.8.1 and the scalar control on all 387 outcomes. Of these, 372 produced a first image and 373 produced all five thumbnail sizes. The 38 completed cycles contain 932 frames. The 200 MP HEIC produced thumbnails only. Five other HEIC/HEIF inputs and nine JPEG XL inputs produced neither an image nor a thumbnail in any build. They include malformed containers, partial JPEG XL streams and unsupported cases. A failed attempt to read a cycle on ten of these inputs contributes no frames. The baseline comparison alone cannot establish independent conformance on every file.

The [AVC plane writer](../tools/stage78_planes.cpp) matched every decoded Y, Cb and Cr byte of [264 synthetic sequences](stage87-avc.csv), 1,328 pictures in total. Independent test tools generated the bitstreams and reference output outside the product. Two entropy modes, two deblocking settings, one and two slices, four sizes, two patterns and four quantisers account for 256 five-picture runs. Eight additional runs covered 720p through 3,840 × 2,160, up to twelve slices and a cropped 1,918 × 1,076 frame. The encoder used one reference, weighted P prediction, no B pictures and 8×8 coding enabled for CAVLC. Native [test vectors](../tests/stage87_avc.inc) retain short cases with explicit weights.

The [JPEG probe](../tools/stage86_jpeg.cpp) compared [200 full images](stage87-full.csv), including one partially recovered image, and [five thumbnail sizes](stage87-jpeg.csv) for each file. Geometry, recovery status and the BGRA output matched 1.8.1 and the scalar control.

## Regression

| System | Passed / registered |
| --- | ---: |
| [Windows x64 (AMD64)](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221900) | 238 / 238 |
| [Windows ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221900) | 238 / 238 |
| [macOS 15 arm64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185222001) | 234 / 234 |
| [Linux x64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221900) | 232 / 232 |
| [Linux ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221900) | 232 / 232 |
| [macOS 26 arm64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221869) | 234 / 234 |

**1,408 test executions**, with zero failures or skips. The count includes platform repeats. The [instrumented runs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221954) passed another 19 cases on each Linux architecture with AddressSanitizer and UndefinedBehaviorSanitizer. The Windows jobs exercise the diagnostic UI, CPV-3, 21 HEIF sequences, AV1 references, alpha and thumbnail sizes.

* [Public compatibility](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221980) matched 2,422 of 2,736 records directly. A [second pass](stage87-public-rechecks.csv) recovered 229 verified originals. The 2,651 matched outcomes include expected refusals and partial images. 85 RAW inputs remained unavailable and are excluded from the pass count.
* [Animation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185222005). Each of the four Windows and macOS test systems verified 681 GIF, 651 WebP and 532 APNG files, 112,439 frames per host and five thumbnail sizes. The [Windows verification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185222120) and both Apple jobs also cover the focused image and crop cases. [Per-host totals and controls](stage87-systems.json).
* [Vectors and other codecs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221892). All 1,443 indexed cases and 111 SVGA cases matched. The [78 negative controls](stage87-research.csv) for Rive, SAI, VVC, ECW and MrSID remain unsupported. Both versions declined them.
* [Camera comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185222006). The [49 timed originals](stage87-camera-comparison.csv) were verified on all four hosts. The [additional set](stage87-additional.csv) contains 57 other files with matching images and thumbnails in the comparison builds and the scalar control.

The [sensor inventory](stage87-sensors.csv) covers 530 camera records. **522 records** (521 distinct inputs in 13 formats) matched the sensor reference and produced identical full-image and 256 px thumbnail fingerprints in 1.8.1 and 1.8.2. These include 103 DNGs. The 8 unavailable sources remain unverified. The original host returned HTTP 503 for seven DNG files and one PEF. This inventory overlaps the timed and public sets.

Files were checked by length and SHA-256 against the [original inventory](stage80-sensors.csv). The native probe recorded SHA-256 of unpacked samples against the stored sensor reference. Separate display checks compared dimensions, thumbnail source and rolling pixel digests. These checks used offline captures and a 230-record [supplementary replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221903) with the [same two camera probes](../tools/stage82_sensors.py). They test consistency on available inputs.

The [technical image replay](stage87-planes.csv) covered 1,444 inputs, including 106 ND2 files. The decoder rendered all indexed planes on 1,226 inputs. Among the others, 26 had no pixel data and 192 did not render. These outcomes are unchanged. The 30,531 rendered planes and their full-size and scaled fingerprints matched the stored [1.8.1 run](stage86-planes.csv). The [separate stream replay](stage87-stream.csv) matched the [prior records](stage86-stream.csv) on 1,443 inputs. This includes 105 GeoTIFFs also compared against a freshly built 1.8.1.

## Photo and thumbnail timings

| Host | Large JPEG decode, ms | Large JPEG 256 px, ms | RAW image, ms | RAW 256 px, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 152.512 → 151.839 (-0.44%) | 32.337 → 32.220 (-0.36%) | 156.275 → 158.263 (+1.27%) | 10.254 → 10.193 (-0.60%) |
| Windows ARM64 | 175.942 → 175.913 (-0.02%) | 29.931 → 29.902 (-0.10%) | 137.131 → 137.770 (+0.47%) | 11.432 → 11.356 (-0.67%) |
| macOS 15 arm64 | 88.090 → 91.379 (+3.73%) | 34.025 → 33.630 (-1.16%) | 208.665 → 214.191 (+2.65%) | 11.866 → 11.772 (-0.79%) |
| macOS 26 arm64 | 91.240 → 91.177 (-0.07%) | 33.550 → 33.497 (-0.16%) | 197.289 → 213.822 (+8.38%) | 11.139 → 11.043 (-0.87%) |

The table uses geometric means of per-file medians. JPEG decoding here starts with compressed bytes in memory, whereas the first-display test starts with the file. RAW image timing covers 49 full views. The thumbnail column can include the camera's own embedded preview.

### First display with public originals

The [Apple replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221840) used separate processes for every request. Timing starts inside the [native helper](../tools/stage72_open.cpp) just before the viewer opens the file and ends when it has selected the first image. This includes reads and decoding. Process startup, hashing and display refresh are excluded. The OS file cache was left intact. Dimensions, the preview flag and a digest over all pixel bytes must match in both versions on the same host.

The [selection script](../tools/stage72_original.py) took the ten largest eligible files by byte length for each of six formats from the compatibility list. It timed eight alternating pairs per file. The second panel uses 100 JPEG, 100 PNG and 100 WebP originals from the existing holdout, with four alternating pairs per file. Both panels were fixed before timing. Rows show geometric means of file medians. A preview counts as a first image only. Downloads that failed digest or size verification cannot contribute to timings. [File-level comparisons](stage87-open.csv) identify each input and its outcome.

The two panels contain 360 distinct files. On both systems 358 opened with matching full-frame fingerprints, with no initial previews. The other two have expected partial results in the [compatibility updates](../tests/compatibility_updates.json). Both versions returned a partial image for tiger_3layer_3res_layer1.png and lossless_color_transform.webp, so both files are excluded from the timings. The WebP is three bytes shorter than the length recorded in its RIFF header.

| Apple host | Panel | File type | Timed / selected | Initial previews | First display, ms | Faster |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| 15.8.3 | large | JPG | 10/10 | 0 | 137.417 → 135.921 (-1.09%) | 5 |
| 15.8.3 | large | PNG | 9/10 | 0 | 11.649 → 11.393 (-2.19%) | 5 |
| 15.8.3 | large | WEBP | 9/10 | 0 | 10.065 → 9.775 (-2.88%) | 5 |
| 15.8.3 | large | HEIC | 10/10 | 0 | 755.857 → 759.698 (+0.51%) | 5 |
| 15.8.3 | large | AVIF | 10/10 | 0 | 289.089 → 293.866 (+1.65%) | 5 |
| 15.8.3 | large | JXL | 10/10 | 0 | 210.291 → 209.961 (-0.16%) | 4 |
| 15.8.3 | large | ALL | 58/60 | 0 | 102.514 → 101.856 (-0.64%) | 29 |
| 15.8.3 | original | JPEG | 100/100 | 0 | 4.404 → 4.454 (+1.14%) | 42 |
| 15.8.3 | original | PNG | 100/100 | 0 | 1.967 → 1.936 (-1.60%) | 59 |
| 15.8.3 | original | WEBP | 100/100 | 0 | 5.224 → 5.145 (-1.51%) | 61 |
| 15.8.3 | original | ALL | 300/300 | 0 | 3.564 → 3.540 (-0.66%) | 162 |
| 26.7.3 | large | JPG | 10/10 | 0 | 127.785 → 127.911 (+0.10%) | 6 |
| 26.7.3 | large | PNG | 9/10 | 0 | 11.497 → 11.519 (+0.19%) | 5 |
| 26.7.3 | large | WEBP | 9/10 | 0 | 9.833 → 9.994 (+1.64%) | 2 |
| 26.7.3 | large | HEIC | 10/10 | 0 | 722.137 → 728.899 (+0.94%) | 4 |
| 26.7.3 | large | AVIF | 10/10 | 0 | 289.321 → 291.532 (+0.76%) | 5 |
| 26.7.3 | large | JXL | 10/10 | 0 | 189.031 → 192.846 (+2.02%) | 2 |
| 26.7.3 | large | ALL | 58/60 | 0 | 98.072 → 98.993 (+0.94%) | 24 |
| 26.7.3 | original | JPEG | 100/100 | 0 | 4.048 → 4.047 (-0.03%) | 55 |
| 26.7.3 | original | PNG | 100/100 | 0 | 1.966 → 2.010 (+2.25%) | 41 |
| 26.7.3 | original | WEBP | 100/100 | 0 | 5.137 → 5.133 (-0.09%) | 50 |
| 26.7.3 | original | ALL | 300/300 | 0 | 3.445 → 3.469 (+0.70%) | 146 |

| Apple host | 100 JPEGs, ms | Faster files | 10 large JPEGs, ms | Faster large files |
| --- | ---: | ---: | ---: | ---: |
| macOS 26 | 4.048 → 4.047 (-0.03%) | 55/100 | 127.785 → 127.911 (+0.10%) | 6/10 |
| macOS 15 | 4.404 → 4.454 (+1.14%) | 42/100 | 137.417 → 135.921 (-1.09%) | 5/10 |

### Large JPEG and PNG buffers

The [four-host comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221896) uses the same 20 large JPEG and PNG originals. The [native probe](../tools/stage84_photos.cpp) decodes bytes in memory, checks the full image and separately measures a 256 px thumbnail from the source bytes. The time excludes disk I/O, process startup and fingerprinting. Results are geometric means of per-file medians from eight alternating pairs per input. Complete inputs must agree in both versions and with the scalar control on all four hosts. Cases with no complete result in either build are excluded. See the [measurements and pixel fingerprints](stage87-photo-codecs.csv). These are separate tests from first display.

| Host | Format | Complete | Decode, ms | 256 px thumbnail, ms |
| --- | --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | JPG | 10/10 | 152.512 → 151.839 (-0.44%) | 32.337 → 32.220 (-0.36%) |
| Windows x64 (AMD64) | PNG | 9/10 | 11.019 → 11.004 (-0.14%) | 11.044 → 11.030 (-0.13%) |
| Windows ARM64 | JPG | 10/10 | 175.942 → 175.913 (-0.02%) | 29.931 → 29.902 (-0.10%) |
| Windows ARM64 | PNG | 9/10 | 12.315 → 12.290 (-0.20%) | 11.661 → 11.651 (-0.09%) |
| macOS 15 arm64 | JPG | 10/10 | 88.090 → 91.379 (+3.73%) | 34.025 → 33.630 (-1.16%) |
| macOS 15 arm64 | PNG | 9/10 | 11.330 → 11.355 (+0.22%) | 10.884 → 10.683 (-1.85%) |
| macOS 26 arm64 | JPG | 10/10 | 91.240 → 91.177 (-0.07%) | 33.550 → 33.497 (-0.16%) |
| macOS 26 arm64 | PNG | 9/10 | 9.736 → 9.457 (-2.86%) | 9.312 → 9.361 (+0.52%) |

## Long sessions and folder navigation

The [native session test](../tests/stage85_tests.cpp) alternated 5,000 full opens and 5,000 thumbnails of JPEG, GIF, PNG and BMP images with 100 invalid requests. It compared dimensions and pixels across five thumbnail sizes. The [folder test](../tools/stage85_folder.cpp) created 10,000 supported names, 1,000 unrelated files and 100 directories with image suffixes. It checked both neighbours in both directions, wraparound, insertion and renaming.

The [navigation job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221949) ran 1.8.1, 1.8.2, 1.8.2, 1.8.1 on each runner. The paired columns give the medians of two first selections and 80 subsequent selections per version. The longer 1.8.2 session adds 10,000 selections after the initial 41. Times include selecting the next two paths. They exclude image loading. [Measurements](stage87-folders.json)

| Host | First selection, ms | Subsequent selections, ms | 1.8.2 long session median / p95, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 5.47115 → 5.52515 | 0.00110 → 0.00100 | 0.00090 / 0.00090 |
| Windows ARM64 | 3.89805 → 3.82495 | 0.00070 → 0.00060 | 0.00060 / 0.00060 |
| macOS 15 arm64 | 20.72235 → 21.05305 | 0.02929 → 0.05029 | 0.04437 / 0.07767 |
| macOS 26 arm64 | 17.35460 → 17.45095 | 0.02735 → 0.03021 | 0.02775 / 0.03883 |

On Apple silicon the viewer keeps one directory list for at most five seconds with a limit of 32,768 filenames and 1 MiB of name bytes. The first lookup still enumerates the directory. A file system event, directory identity change or expiry invalidates the list. Oversize or unwatched directories use the original bounded scan. The viewer avoids caching folders containing supported symbolic links.

## CPV-2

| Host | CPU reported by worker | Photo score | Thumbnail score | Animation score | Overall score | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V74 80-Core Processor | 23786.0 → 24228.5 (+1.86%) | 43111.1 → 40694.1 (-5.61%) | 161927.3 → 148549.9 (-8.26%) | 30580.6 → 30590.3 (+0.03%) | 538.2 → 538.5 (+0.05%) |
| Windows ARM64 | Cobalt 100 | 29531.2 → 29987.2 (+1.54%) | 41682.1 → 40879.4 (-1.93%) | 207549.0 → 207368.9 (-0.09%) | 37146.8 → 37529.5 (+1.03%) | 544.4 → 545.7 (+0.23%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 30844.8 → 29273.4 (-5.09%) | 51919.3 → 41657.2 (-19.77%) | 160100.6 → 134474.4 (-16.01%) | 38303.3 → 35298.3 (-7.85%) | 799.7 → 767.8 (-3.99%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 41742.3 → 43287.2 (+3.70%) | 49633.0 → 48385.7 (-2.51%) | 201957.1 → 196651.4 (-2.63%) | 49697.4 → 50882.0 (+2.38%) | 886.8 → 904.0 (+1.94%) |

The [observed scores](stage87-scores.csv) average two runs per version in ABBA order. The [28 individual workloads](stage87-performance.csv) include GPix/s, mean median and mean p95 times. The scalar run checks dispatch separately. CPV-2 remains the default, with CPV-3 optional. No benchmark definition, scoring rule or instruction label changed.

### Independent Apple silicon measurements

A [second set of workers](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53188293865) ran unchanged CPV-2 in ABBA then BAAB order. The table averages [four observations of each version](stage87-apple-repeat.csv). Both the release and independent runs are shown to expose host variability.

| System | Photo score | Thumbnail score | Animation score | Overall score |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | 36023 → 35863 (-0.44%) | 55717 → 54619 (-1.97%) | 179573 → 155053 (-13.65%) | 44119 → 43270 (-1.93%) |
| macOS 26 arm64 | 48779 → 46953 (-3.74%) | 60366 → 57237 (-5.18%) | 275980 → 208310 (-24.52%) | 59121 → 55507 (-6.11%) |

The same workers then alternated individual decodes and checked identical output on every run. These are [32 pairs per case](stage87-apple-pairs.csv), in milliseconds. The last column is the geometric mean across ten per-format medians.

| System | JPEG XL 12 MP lossy | JPEG XL 24 MP lossless | JPEG XL thumbnail | Ten thumbnails |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | 21.304 → 19.865 (-6.76%) | 35.943 → 23.818 (-33.74%) | 23.931 → 23.894 (-0.15%) | 12.852 → 12.632 (-1.71%) |
| macOS 26 arm64 | 17.258 → 17.361 (+0.60%) | 17.707 → 14.722 (-16.86%) | 19.602 → 19.626 (+0.12%) | 9.429 → 9.434 (+0.05%) |

## Viewer launch and focused timing

The [launch test](../tools/stage25_startup.py) opens the same generated 1920 × 1080 BMP in a fresh viewer process each time. Each job records the first launch of 1.8.1 and 1.8.2, then alternates them in five blocks of old, new, new, old. Windows measures the time to the window title containing the file name. The macOS measurement includes the full application self-test and exit. These are different operations. Compare versions only within a row. The first invocation can benefit from filesystem caching and is a single observation. [All launches](stage87-startup.json) are in milliseconds.

| Host | First, ms | Subsequent median, ms | Subsequent maximum, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 66.63 → 65.53 (-1.65%) | 62.16 → 60.43 (-2.80%) | 66.87 → 63.96 (-4.35%) |
| Windows ARM64 | 65.81 → 54.74 (-16.82%) | 55.17 → 53.86 (-2.37%) | 58.30 → 59.78 (+2.54%) |
| macOS 15 arm64 | 682.40 → 394.34 (-42.21%) | 221.15 → 212.07 (-4.11%) | 300.53 → 260.93 (-13.18%) |
| macOS 26 arm64 | 890.15 → 488.45 (-45.13%) | 651.51 → 388.79 (-40.33%) | 863.61 → 713.39 (-17.39%) |

The [focused decoder test](../tests/stage33_focus.cpp) ran twice per build. Each entry is the mean of the two process medians in milliseconds. Each workload produced one fingerprint across versions and architectures. [Inputs and fingerprints](stage87-repeat.json) accompany the table.

| Host | PNG thumbnail | HEIC thumbnail | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 41.552 → 41.627 (+0.18%) | 87.993 → 88.461 (+0.53%) | 1.947 → 1.844 (-5.25%) | 8.269 → 8.188 (-0.99%) | 24.231 → 21.300 (-12.10%) |
| Windows ARM64 | 62.008 → 62.508 (+0.81%) | 98.730 → 98.117 (-0.62%) | 1.482 → 1.496 (+0.93%) | 5.253 → 5.335 (+1.56%) | 22.657 → 22.792 (+0.60%) |
| macOS 15 arm64 | 45.390 → 41.410 (-8.77%) | 90.291 → 91.413 (+1.24%) | 1.586 → 1.607 (+1.33%) | 7.677 → 11.767 (+53.27%) | 20.654 → 23.827 (+15.36%) |
| macOS 26 arm64 | 35.251 → 38.950 (+10.49%) | 60.334 → 67.324 (+11.59%) | 1.074 → 1.163 (+8.24%) | 5.017 → 5.018 (+0.02%) | 20.351 → 20.043 (-1.52%) |

## Animation timing

The [72-file test](stage87-real-motion.json) covers 24 public originals of each type. Each file used eight paired observations. Loop times exclude presentation sleeps. The separate [interleaved measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221886) cover [32 pairs](stage87-interleave.json) per workload on the same host.

| Host and input | Frames | Thumbnail, ms | First frame, ms | Loop, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 GIF | 1233 | 0.504 → 0.502 (-0.53%) | 4.227 → 4.253 (+0.60%) | 9.833 → 10.184 (+3.57%) |
| Windows AMD64 WEBP | 1267 | 7.568 → 7.379 (-2.50%) | 22.592 → 22.678 (+0.38%) | 97.392 → 97.363 (-0.03%) |
| Windows AMD64 APNG | 1692 | 0.838 → 0.830 (-1.02%) | 49.027 → 49.174 (+0.30%) | 49.716 → 49.845 (+0.26%) |
| Windows AMD64 ALL | 4192 | 1.474 → 1.454 (-1.36%) | 16.730 → 16.801 (+0.43%) | 36.244 → 36.699 (+1.25%) |
| Windows ARM64 GIF | 1233 | 0.505 → 0.491 (-2.87%) | 2.950 → 2.957 (+0.22%) | 5.392 → 5.394 (+0.04%) |
| Windows ARM64 WEBP | 1267 | 5.044 → 5.037 (-0.13%) | 12.887 → 12.945 (+0.44%) | 46.717 → 46.956 (+0.51%) |
| Windows ARM64 APNG | 1692 | 0.859 → 0.860 (+0.13%) | 42.378 → 42.623 (+0.58%) | 43.113 → 43.355 (+0.56%) |
| Windows ARM64 ALL | 4192 | 1.299 → 1.286 (-0.97%) | 11.723 → 11.772 (+0.41%) | 22.144 → 22.227 (+0.37%) |
| macOS 15 GIF | 1233 | 0.261 → 0.259 (-0.72%) | 1.472 → 1.455 (-1.17%) | 4.514 → 4.447 (-1.47%) |
| macOS 15 WEBP | 1267 | 3.306 → 3.227 (-2.40%) | 10.980 → 10.942 (-0.34%) | 52.585 → 52.021 (-1.07%) |
| macOS 15 APNG | 1692 | 0.688 → 0.666 (-3.21%) | 41.534 → 41.233 (-0.72%) | 42.189 → 41.861 (-0.78%) |
| macOS 15 ALL | 4192 | 0.841 → 0.823 (-2.12%) | 8.756 → 8.691 (-0.75%) | 21.554 → 21.315 (-1.11%) |
| macOS 26 GIF | 1233 | 0.243 → 0.228 (-6.11%) | 1.447 → 1.412 (-2.37%) | 4.932 → 4.888 (-0.90%) |
| macOS 26 WEBP | 1267 | 2.652 → 2.652 (-0.01%) | 10.352 → 10.128 (-2.16%) | 46.034 → 46.216 (+0.40%) |
| macOS 26 APNG | 1692 | 0.597 → 0.586 (-1.71%) | 39.813 → 40.227 (+1.04%) | 40.399 → 40.821 (+1.05%) |
| macOS 26 ALL | 4192 | 0.727 → 0.708 (-2.64%) | 8.416 → 8.317 (-1.18%) | 20.933 → 20.970 (+0.18%) |

| Host and input | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| Windows AMD64 GIF | 1.788 → 1.765 (-1.29%) | 2.008 → 1.939 (-3.41%) | 24 |
| Windows AMD64 WebP | 7.911 → 7.867 (-0.56%) | 10.178 → 10.220 (+0.40%) | 25 |
| Windows AMD64 APNG | 21.189 → 21.198 (+0.04%) | 27.576 → 27.938 (+1.31%) | 16 |
| Windows ARM64 GIF | 1.574 → 1.591 (+1.05%) | 1.823 → 1.698 (-6.90%) | 14 |
| Windows ARM64 WebP | 5.787 → 5.767 (-0.36%) | 6.825 → 6.664 (-2.36%) | 20 |
| Windows ARM64 APNG | 23.838 → 23.692 (-0.61%) | 28.167 → 28.625 (+1.62%) | 20 |

## Apple file provider and viewer on original files

The [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185222001) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221869) jobs launched a fresh native helper for each input, build and trial in balanced order. The [probe](../tools/stage76_mac.cpp) calls the same file provider as the Quick Look extension. It times 256 px, an immediate repeat, then 96, 128, 512 and 1,024 px. File reads are included. The operating system file cache was not flushed. Finder, extension start-up and physical scanout are outside these numbers. Each animation then goes through the viewer with native row packing. Timing includes preparing and advancing one entire loop, excluding scheduled sleeps and verification. All six thumbnails and every displayed frame and delay contribute to the digest.

The [input selector](../tools/stage76_mac.py) checks lengths and SHA-256 on the 40 public inputs. The table uses geometric means of four-trial per-file medians in ms. The p95 column pools all first requests in the row. Peak resident memory in MiB covers the entire process for that file. [Per-file results](stage87-provider.json) include all timed sizes.

| Host | Public files | First 256 px, ms | First p95, ms | Repeat, ms | First frame, ms | Loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 8 HEIC | 59.505 → 59.410 (-0.2%) | 1022.525 → 1175.718 (+15.0%) | 24.899 → 24.264 (-2.5%) | — | — | 123.3 → 122.5 (-0.7%) |
| macOS 15 | 8 JPEG XL | 167.987 → 180.421 (+7.4%) | 513.562 → 538.704 (+4.9%) | 0.257 → 0.275 (+7.2%) | — | — | 73.1 → 74.0 (+1.2%) |
| macOS 15 | 12 WebP | 2.297 → 2.368 (+3.1%) | 4.778 → 4.789 (+0.2%) | 0.063 → 0.067 (+6.6%) | 7.159 → 7.317 (+2.2%) | 37.870 → 38.980 (+2.9%) | 25.5 → 25.5 (+0.3%) |
| macOS 15 | 12 APNG | 0.805 → 0.794 (-1.3%) | 1.373 → 1.011 (-26.4%) | 0.035 → 0.034 (-1.4%) | 36.904 → 37.018 (+0.3%) | 37.589 → 37.757 (+0.4%) | 20.5 → 20.4 (-0.1%) |
| macOS 26 | 8 HEIC | 71.758 → 72.763 (+1.4%) | 1179.343 → 1210.109 (+2.6%) | 29.030 → 28.144 (-3.1%) | — | — | 102.7 → 102.7 (+0.0%) |
| macOS 26 | 8 JPEG XL | 186.602 → 181.352 (-2.8%) | 484.898 → 489.837 (+1.0%) | 0.397 → 0.315 (-20.6%) | — | — | 70.4 → 70.4 (+0.1%) |
| macOS 26 | 12 WebP | 2.409 → 2.246 (-6.8%) | 5.367 → 5.235 (-2.4%) | 0.104 → 0.093 (-10.2%) | 7.077 → 7.165 (+1.2%) | 39.360 → 39.606 (+0.6%) | 23.0 → 23.0 (+0.1%) |
| macOS 26 | 12 APNG | 0.821 → 0.878 (+6.8%) | 1.431 → 1.599 (+11.8%) | 0.048 → 0.058 (+22.6%) | 43.386 → 44.054 (+1.5%) | 44.336 → 44.904 (+1.3%) | 21.5 → 21.5 (-0.2%) |

### Fixed inputs in the same file provider

The four CPV-2 inputs were generated in a separate process and used as files in the same test. A new helper was launched for each trial. Values are medians.

| Host | Input | First 256 px, ms | Immediate repeat, ms | Whole loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | HEIC | 79.783 → 90.643 (+13.6%) | 0.099 → 0.132 (+32.7%) | — | 108.8 → 111.2 (+2.2%) |
| macOS 15 | JPEG XL | 18.897 → 20.227 (+7.0%) | 0.143 → 0.143 (+0.3%) | — | 63.1 → 55.4 (-12.3%) |
| macOS 15 | WebP | 3.364 → 3.566 (+6.0%) | 1.640 → 1.584 (-3.4%) | 3.503 → 3.738 (+6.7%) | 57.5 → 57.4 (-0.1%) |
| macOS 15 | APNG | 4.581 → 4.531 (-1.1%) | 0.116 → 0.111 (-4.3%) | 14.503 → 16.014 (+10.4%) | 40.7 → 40.7 (-0.0%) |
| macOS 26 | HEIC | 78.003 → 79.450 (+1.9%) | 0.192 → 0.206 (+7.6%) | — | 57.2 → 57.2 (+0.1%) |
| macOS 26 | JPEG XL | 25.104 → 24.474 (-2.5%) | 0.161 → 0.208 (+29.5%) | — | 29.5 → 29.6 (+0.3%) |
| macOS 26 | WebP | 3.361 → 3.372 (+0.3%) | 1.573 → 1.603 (+1.9%) | 4.086 → 3.897 (-4.6%) | 58.4 → 58.3 (-0.0%) |
| macOS 26 | APNG | 5.197 → 4.952 (-4.7%) | 0.154 → 0.135 (-12.4%) | 19.904 → 20.306 (+2.0%) | 41.0 → 40.9 (-0.2%) |

### Isolated first request

The [fresh-process test](../tools/stage78_first.py) made one 256 px request in each new [native worker](../tools/stage78_first.cpp). Timing begins inside the process before opening the file. It excludes executable launch, Finder scheduling and display. Each version ran eight times per file in balanced order. The result includes file access and decoding, with no previous thumbnails in the process. The operating system may have cached file bytes. The two versions agreed on the dimensions, alpha and pixel digest of every pair. The [same test](../tools/stage78_first.py) compared eight cached sizes with fresh stream decodes byte for byte. See the [per-file measurements](stage87-first.json).

The figures use the geometric mean of per-file medians. The 95th percentile pools all observations in each row. This set contains HEIC, JPEG XL, animated WebP and APNG.

| System and input | Files | First request, ms | p95, ms | Faster file medians |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 HEIC | 8 | 58.334 → 59.457 (+1.93%) | 937.863 → 938.897 (+0.11%) | 1 |
| macOS 15 JXL | 8 | 166.318 → 169.594 (+1.97%) | 436.592 → 465.628 (+6.65%) | 2 |
| macOS 15 WEBP | 12 | 2.343 → 2.349 (+0.26%) | 5.014 → 5.045 (+0.61%) | 6 |
| macOS 15 APNG | 12 | 0.748 → 0.752 (+0.51%) | 1.066 → 0.996 (-6.57%) | 6 |
| macOS 15 ALL | 40 | 7.422 → 7.497 (+1.01%) | 537.378 → 560.932 (+4.38%) | 15 |
| macOS 26 HEIC | 8 | 67.218 → 67.579 (+0.54%) | 1142.805 → 1277.612 (+11.80%) | 6 |
| macOS 26 JXL | 8 | 187.309 → 183.728 (-1.91%) | 520.502 → 488.738 (-6.10%) | 3 |
| macOS 26 WEBP | 12 | 2.375 → 2.348 (-1.15%) | 5.138 → 5.360 (+4.33%) | 8 |
| macOS 26 APNG | 12 | 0.802 → 0.826 (+2.99%) | 1.306 → 1.408 (+7.83%) | 4 |
| macOS 26 ALL | 40 | 8.015 → 8.036 (+0.26%) | 575.897 → 602.883 (+4.69%) | 21 |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.8.1 and B is 1.8.2. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage87-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185222001)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 13.836 → 14.695 (+6.2%) | 14.074 → 14.583 (+3.6%) | 16.718 → 18.523 (+10.8%) | 3 |
| PNG | 38.316 → 36.156 (-5.6%) | 37.430 → 37.308 (-0.3%) | 41.336 → 46.714 (+13.0%) | 4 |
| WebP | 86.593 → 86.126 (-0.5%) | 86.492 → 85.317 (-1.4%) | 94.896 → 95.475 (+0.6%) | 4 |
| HEIC | 79.054 → 71.856 (-9.1%) | 79.799 → 73.059 (-8.4%) | 96.368 → 83.038 (-13.8%) | 8 |
| AVIF | 102.468 → 91.495 (-10.7%) | 102.081 → 96.390 (-5.6%) | 127.771 → 112.137 (-12.2%) | 5 |
| JPEG XL | 27.083 → 22.223 (-17.9%) | 25.536 → 21.482 (-15.9%) | 31.839 → 30.509 (-4.2%) | 6 |
| GIF | 0.242 → 0.264 (+8.9%) | 0.131 → 0.129 (-1.6%) | 0.603 → 0.317 (-47.5%) | 4 |
| Animated WebP | 2.859 → 2.553 (-10.7%) | 2.889 → 2.373 (-17.8%) | 4.376 → 3.723 (-14.9%) | 6 |
| APNG | 4.955 → 4.875 (-1.6%) | 4.977 → 4.745 (-4.7%) | 8.397 → 6.023 (-28.3%) | 3 |
| BMP | 5.075 → 4.715 (-7.1%) | 4.727 → 4.566 (-3.4%) | 6.586 → 5.513 (-16.3%) | 4 |
| **Geometric mean** | 13.316 → 12.632 (-5.1%) | 12.378 → 11.663 (-5.8%) | 18.089 → 15.715 (-13.1%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221869)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 13.988 → 14.102 (+0.8%) | 14.028 → 14.068 (+0.3%) | 15.741 → 15.333 (-2.6%) | 5 |
| PNG | 34.815 → 34.297 (-1.5%) | 34.595 → 34.330 (-0.8%) | 38.381 → 35.993 (-6.2%) | 6 |
| WebP | 80.845 → 80.213 (-0.8%) | 75.472 → 75.210 (-0.3%) | 80.999 → 88.746 (+9.6%) | 4 |
| HEIC | 67.350 → 67.999 (+1.0%) | 59.984 → 59.491 (-0.8%) | 68.647 → 72.500 (+5.6%) | 5 |
| AVIF | 94.548 → 91.876 (-2.8%) | 88.657 → 88.298 (-0.4%) | 109.017 → 102.283 (-6.2%) | 5 |
| JPEG XL | 24.042 → 22.213 (-7.6%) | 24.563 → 22.259 (-9.4%) | 30.150 → 27.228 (-9.7%) | 6 |
| GIF | 0.165 → 0.186 (+12.8%) | 0.105 → 0.104 (-0.3%) | 0.161 → 0.142 (-12.2%) | 6 |
| Animated WebP | 2.326 → 2.504 (+7.6%) | 2.099 → 2.198 (+4.7%) | 3.291 → 2.728 (-17.1%) | 4 |
| APNG | 5.246 → 5.241 (-0.1%) | 5.303 → 5.215 (-1.7%) | 6.766 → 7.058 (+4.3%) | 6 |
| BMP | 5.303 → 5.082 (-4.2%) | 5.161 → 5.011 (-2.9%) | 6.175 → 5.904 (-4.4%) | 6 |
| **Geometric mean** | 12.043 → 12.089 (+0.4%) | 11.115 → 10.980 (-1.2%) | 13.770 → 13.190 (-4.2%) | |

## Retained images on Apple silicon

The [retention test](stage87-held.json) measures decoder work and frame handoff while retaining published images. It checks the output digest on both Apple systems. Frame preparation excludes waits for playback deadlines. There are 40 timed observations per format and build.

| System | Input | Decode, ms | Advance and publish, ms | Total median, ms | Total p95, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | JPEG | 32.410 → 31.920 (-1.51%) | — | 32.410 → 31.920 (-1.51%) | 45.159 → 44.742 (-0.92%) |
| macOS 15 | PNG | 40.005 → 42.518 (+6.28%) | — | 40.005 → 42.518 (+6.28%) | 49.663 → 54.557 (+9.85%) |
| macOS 15 | WebP | 86.208 → 80.464 (-6.66%) | — | 86.208 → 80.464 (-6.66%) | 98.977 → 103.711 (+4.78%) |
| macOS 15 | GIF | 1.951 → 1.747 (-10.46%) | 0.026 → 0.026 (-0.46%) | 1.988 → 1.789 (-10.00%) | 2.818 → 2.841 (+0.80%) |
| macOS 15 | Animated WebP | 3.980 → 3.828 (-3.82%) | 9.743 → 9.871 (+1.31%) | 13.935 → 13.993 (+0.42%) | 18.662 → 23.377 (+25.27%) |
| macOS 15 | APNG | 19.444 → 19.186 (-1.33%) | 9.509 → 9.766 (+2.71%) | 29.308 → 28.785 (-1.78%) | 41.444 → 48.368 (+16.71%) |
| macOS 26 | JPEG | 33.520 → 35.772 (+6.72%) | — | 33.520 → 35.772 (+6.72%) | 38.515 → 46.770 (+21.43%) |
| macOS 26 | PNG | 39.157 → 41.663 (+6.40%) | — | 39.157 → 41.663 (+6.40%) | 50.700 → 47.171 (-6.96%) |
| macOS 26 | WebP | 78.464 → 85.781 (+9.33%) | — | 78.464 → 85.781 (+9.33%) | 94.667 → 108.622 (+14.74%) |
| macOS 26 | GIF | 1.093 → 1.286 (+17.74%) | 0.032 → 0.032 (-2.20%) | 1.120 → 1.331 (+18.83%) | 1.766 → 3.012 (+70.56%) |
| macOS 26 | Animated WebP | 6.040 → 6.522 (+7.98%) | 5.425 → 5.706 (+5.18%) | 11.255 → 11.976 (+6.40%) | 18.098 → 15.570 (-13.97%) |
| macOS 26 | APNG | 21.929 → 21.813 (-0.52%) | 5.317 → 5.296 (-0.41%) | 27.220 → 27.340 (+0.44%) | 36.250 → 32.510 (-10.32%) |

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage87-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185222001) | GIF | 2.056 → 1.992 (-3.1%) | 2.751 → 2.554 (-7.1%) | 0.058 → 0.046 (-19.9%) | 5 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185222001) | WebP | 8.658 → 9.168 (+5.9%) | 11.053 → 11.277 (+2.0%) | 4.920 → 5.211 (+5.9%) | 3 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185222001) | APNG | 25.993 → 25.030 (-3.7%) | 31.246 → 29.382 (-6.0%) | 5.099 → 5.033 (-1.3%) | 6 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221869) | GIF | 1.079 → 1.033 (-4.3%) | 1.551 → 1.879 (+21.2%) | 0.052 → 0.052 (+0.2%) | 4 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221869) | WebP | 10.360 → 10.351 (-0.1%) | 14.349 → 13.592 (-5.3%) | 4.237 → 4.070 (-3.9%) | 6 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221869) | APNG | 25.957 → 26.658 (+2.7%) | 33.217 → 31.348 (-5.6%) | 4.056 → 4.115 (+1.5%) | 5 |

## Installer verification

Both Windows kits were [built from the standalone source packages](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53185221951). The Apple jobs independently compiled the arm64 export on macOS 15 and 26 and verified the bundle contents. The shipped package comes from the macOS 15 build. Both Windows setups were checked for architecture, version and exact embedded viewer, thumbnail provider and uninstaller bytes.

The [installation tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53189253748) verified the published 1.8.1 installer, upgrade to the exact 1.8.2 candidate and removal on all four hosts. The Windows tests also covered a clean install and removal through setup. [Observed versions, package hashes and cases](stage87-lifecycle.json). Windows setups and the macOS installer are unsigned. The Mac binaries use ad hoc signatures. The package has no Apple notarization. OS security settings may prevent setup or Finder integration.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.8.2) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53193929653)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.8.1 and skipped the update from 1.8.2.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.8.2-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.2/ClassicPhotoViewer-1.8.2-Windows-ARM64-source.zip) | 2002816 | `ddebc97b4fb8b45952d617ebfc7473552b74e58839aa9720cdaca5f8dca00d21` |
| [ClassicPhotoViewer-1.8.2-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.2/ClassicPhotoViewer-1.8.2-Windows-x64-AMD64-source.zip) | 2002610 | `0e97dd00bb908e056dcfd136a225cfe1df8b22ab3e8da99c7d046db98df80fe9` |
| [ClassicPhotoViewer-1.8.2-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.2/ClassicPhotoViewer-1.8.2-macOS-Apple-silicon-arm64-source.zip) | 1859261 | `0cd18221cc6de44b910082ef6d88a14bb257c44f337dee7b4ee464e2fc06452c` |
| [ClassicPhotoViewer-1.8.2-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.2/ClassicPhotoViewer-1.8.2-macOS-Apple-silicon-arm64.pkg) | 6386039 | `286d9e444b86a857af0d7d18d748404024c6d6dcf3b6c3d5c3d98d882c7f41ed` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.2/ClassicPhotoViewerSetup-arm64.exe) | 13956096 | `41af395533391969ec8f5b7685e19e46a4135e718173ce2c26b67c2cd58c75e4` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.2/ClassicPhotoViewerSetup.exe) | 14685696 | `b1b32c018b1314e7fe7be32f7c92c9e5a08a836512d6fc51954f519be10fdb9f` |
