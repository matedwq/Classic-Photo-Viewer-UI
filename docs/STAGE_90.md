# Stage 90 · Classic Photo Viewer UI 1.8.5

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.8.5) · [Plan for stages 86–95](ROADMAP_AFTER_1.8.0.md) · [Code under test](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/6e6608f56555702afcfebaff20b7811d13ca4593a6304b99a977224b0c32e080) · [1.8.4 baseline](STAGE_89.md)

All comparisons read **1.8.4 → 1.8.5**. Lower time and peak memory are better. Higher benchmark scores and GPix/s are better. All Apple jobs ran on virtual Apple silicon. The measurements describe these runs. File caches, runner load and CPU frequency can vary.

## Animation and Rive

The product uses its own native C++23 decoders. The [Rive reader](../src/rive.inc) recognises the RIVE 7 header and typed properties, bounds object counts and dimensions and renders a subset of the first artboard using the existing SVG rasteriser. Numeric field identifiers follow the [published Rive field declarations](https://github.com/rive-app/rive-runtime/tree/b54941983daf40b74ab4645605c107b55e20054d/include/rive/generated). No Rive runtime is linked. Animated properties support hold, linear and selected cubic curves, work areas, reversal, single play, repeat and ping-pong. The clock uses rounded frame boundaries in nanoseconds. Consecutive identical property sets reuse the last pixels and short loops can use the existing bounded frame cache.

* Of [57 public Rive inputs](stage90-research.csv), **23** produced a preview and five visible thumbnails on each target. Version 1.8.4 could not open these files. Eight had a readable timeline. Three showed pixel changes. The rest used constant samples or features outside this subset. The [native probe](../tools/stage90_rive_replay.cpp) compared **985 frame presentations per host** against direct rendering and replayed repeatable timelines twice. [Four host replays](stage90-artboards.csv) · [Linux control](stage90-rive.csv) · [Workflow](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368800).
* These are previews. Interactive bindings, state machines, nested artboards, text, linked assets and audio are not implemented for Rive. The other 34 files have no independently drawable supported shape on the first artboard. The viewer and thumbnail paths rejected them. Eight SAI 1, six ECW and six MrSID controls also remain unsupported.
* The [paired vector tests](../tools/stage90_motion_controls.cpp) verify a moving masked and filtered SVGZ, a Lottie fill with an alpha matte and changing Lottie text with tracking and stroke. The two versions matched over two cycles, including elapsed time, direct and cached rendering and seven poster sizes. See [per-host fingerprints](stage90-motion-controls.csv). This tests the built-in lettering and supported effects. It does not establish arbitrary font or filter compatibility.
* [112 FLIF animations](stage90-flif.csv) matched all 320 expected frames, their timing and the retained checksums. The [FLIF control](../tools/stage44_flif.cpp) checks the first view and five thumbnail sizes. The remaining raster and vector tests are listed under Regression.

## VVC still images in HEIF

The [native reader](../src/vvc.cpp) now accepts a common bit depth for all channels when it agrees with the bitstream. The [intra decoder](../src/vvc_intra.inc) adds binary and ternary splits, rectangular transforms, matrix prediction, multiple reference lines, selected low-frequency non-separable transforms, implicit DST-VII and [deblocking](../src/vvc_edges.inc) plus [adaptive loop filters](../src/vvc_alf.inc). The reconstruction rules and coefficient tables follow [ITU-T H.266](https://www.itu.int/rec/T-REC-H.266). A constant prediction with no coded residual can fill rows directly. Planar and DC prediction compute the position weights once per block. The inner loops select a fixed predictor and residual path for the entire row without changing the integer rounding rules.

* The [public 32 × 32 HEIF still](https://github.com/strukturag/libheif/blob/12a259a5882dd99d45ec5fc77e296a3b620d1e2e/fuzzing/data/corpus/vvc32.heif) now opens at its coded resolution and produces a thumbnail. All 1,536 individual 8-bit samples matched a separate FFmpeg reference decode. The [regression test](../tests/stage90_tests.cpp) checks the plane fingerprint, the 16 px poster, pixel limits and all 666 shorter prefixes. It also runs [five generated controls](../tests/stage90_vvc.inc) without network access.
* [508 distinct HEIF stills](stage90-vvc-display.csv) passed the [plane, image and thumbnail replay](../tools/stage89_vvc_replay.cpp). The 412 files already supported kept all display and thumbnail fingerprints. The 95 new synthetic files exercise block boundaries, luma and chroma filtering, 16 fixed ALF sets and in-band adaptation parameters at 8 and 10 bits. These and the public image used independently decoded planes. The reference decoder was confined to the test environment. No external codec ships in any binary.
* The [cross-platform replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287804195) used the same [507 generated bitstreams](../tests/stage90-vvc.hex) and the pinned public file on Windows AMD64, Windows ARM64, macOS 15 and macOS 26. The [C++ probe](../tools/stage90_vvc_portability.cpp) checks the input and reconstructed plane digests, full-view fingerprints and five thumbnail outputs against the reference table. All four hosts also compared every BGRA byte in the dispatched and scalar paths.
* The replay checked **46,145,424 plane samples** in total. The [timing comparison](stage90-vvc-timing.csv) covers the four common 1,280 × 768 inputs on Linux AMD64, with 20 paired runs per input, alternating order and matched CPU affinity. Each entry is the geometric mean of four per-file medians. No speedup is assigned to files that the earlier version declined.

| Generated VVC, 1,280 × 768 | Elapsed time in ms |
| --- | ---: |
| Full view | 14.948 → 14.513 (-2.91%) |
| 96 px thumbnail | 13.474 → 12.436 (-7.70%) |
| 128 px thumbnail | 12.948 → 12.122 (-6.38%) |
| 256 px thumbnail | 13.152 → 12.322 (-6.31%) |
| 512 px thumbnail | 16.257 → 14.867 (-8.54%) |
| 1024 px thumbnail | 19.621 → 19.100 (-2.66%) |

The [initial 1.8.5 implementation](stage90-vvc-initial.csv) took 16.58 ms instead of 15.27 ms for the full view on a separate run of the same comparison. After moving weight calculations outside the pixel loop, the final version was faster than 1.8.4 in all six rows in the new run. These generated samples measure a narrow prediction workload.

**Scope.** VVC is still partial. The decoder targets single-layer, single-tile, single-slice intra IDR stills. Inter pictures, general video, tile and slice combinations, explicit multiple transforms, intra sub-partitions, cross-component linear prediction, joint chroma residuals and some QP, filtering and partition configurations remain outside this implementation. The cases above do not imply unrestricted H.266 support.

## ProRAW and Leica M11

[Lossless JPEG reconstruction](../src/raw_jpeg.cpp) uses a 12-bit prefix table and a marker-aware word refill for eligible large two- and three-channel scans. [Profiled DNG rendering](../src/raw.cpp) processes adjacent RGB triplets in groups of 32, using precomputed input channels and retaining the order of gain, matrix and tone-curve interpolation. The scalar and unsupported fast-path cases keep their existing decoding paths.

Full-view time includes sensor decoding and colour rendering. The paired camera test measured two observations per version on the same runner.

| Host | iPhone 12 Pro, ms | iPhone 13 Pro, ms | Leica M11, ms | Galaxy S23 Ultra, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 653.90 → 344.54 (-47.31%) | 560.76 → 286.49 (-48.91%) | 1136.35 → 731.09 (-35.66%) | 559.06 → 494.95 (-11.47%) |
| Windows ARM64 | 325.99 → 193.76 (-40.56%) | 246.21 → 162.94 (-33.82%) | 668.42 → 458.38 (-31.42%) | 219.16 → 201.51 (-8.05%) |
| macOS 15 arm64 | 424.40 → 247.08 (-41.78%) | 355.92 → 224.45 (-36.94%) | 945.56 → 737.19 (-22.04%) | 342.50 → 270.14 (-21.13%) |
| macOS 26 arm64 | 427.63 → 198.73 (-53.53%) | 356.04 → 180.17 (-49.40%) | 1000.38 → 764.60 (-23.57%) | 239.61 → 213.14 (-11.05%) |

A [second run on each macOS version](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368762) used 12 alternating pairs per file. It measured the **median** for each of the four full views, plus the geometric mean of per-file medians for 49 RAW thumbnails at 256 px. Read counts, decoder routes, sizes and output fingerprints agreed across the two versions. [All observations](stage90-mobile.csv).

| Host | iPhone 12 Pro, ms | iPhone 13 Pro, ms | Leica M11, ms | Galaxy S23 Ultra, ms | 49 thumbnails, ms | Faster thumbs |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | 452.26 → 232.77 (-48.53%) | 379.77 → 200.81 (-47.12%) | 1075.77 → 752.62 (-30.04%) | 357.97 → 306.16 (-14.47%) | 11.31 → 11.10 (-1.85%) | 27/49 |
| macOS 26 arm64 | 530.66 → 231.27 (-56.42%) | 357.29 → 165.43 (-53.70%) | 974.45 → 732.05 (-24.88%) | 294.83 → 249.40 (-15.41%) | 10.87 → 10.79 (-0.77%) | 28/49 |

The macOS 26 speedup applies to full views. On the same worker, median 256 px thumbnail times in milliseconds were 27.368 → 25.375 (-7.28%) for the iPhone 12 Pro, 26.582 → 25.479 (-4.15%) for the 13 Pro and 8.530 → 8.379 (-1.78%) for the Leica M11. Individual changes can differ from the aggregate across 49 files.

The [local DNG timings](stage90-dng-pairs.csv) split unpacking and rendering on an AMD EPYC 9V74 running Linux. Twelve alternating pairs per file were measured during development. The final build reproduced the same output hashes. The combined column uses the median sum per observation. These are separate from the release-host measurements.

| Sample | Unpack, ms | Render, ms | Combined, ms |
| --- | ---: | ---: | ---: |
| retained-4264 | 135.44 → 109.43 (-19.21%) | 233.27 → 128.87 (-44.76%) | 369.15 → 260.91 (-29.32%) |
| apple_iphone_13_pro | 131.35 → 110.50 (-15.87%) | 203.08 → 76.72 (-62.22%) | 341.85 → 183.73 (-46.26%) |
| leica_m11 | 819.38 → 600.63 (-26.70%) | 225.34 → 366.13 (+62.48%) | 1047.86 → 914.73 (-12.71%) |
| samsung_galaxy_s23_ultra | 184.66 → 116.98 (-36.65%) | 176.78 → 192.28 (+8.76%) | 385.58 → 320.73 (-16.82%) |

The [capture replay](stage90-capture-replay.csv) covers 292 distinct public files in 14 formats from Photography Blog and GitHub. Both native versions produced full sensor output and a 256 px thumbnail for every file. All unpacked sensor digests and thumbnails matched 1.8.4. Full-view fingerprints also agreed for every file. Sensor agreement alone does not establish the accuracy of a camera colour rendering.

The [older RAW collection](stage90-legacy.csv) supplied 846 available originals. Each decoded sensor plane matched its stored sample reference including the specified optical border exclusions. The other 154 sources were unavailable. These collections overlap.

The [sensor inventory](stage90-sensors.csv) covers all **530 records** (529 distinct inputs across 13 formats). All 256 px thumbnails, image dimensions and full views matched 1.8.4. The [seven mobile DNG references](../tools/stage90_colour.py) retain the reviewed rendering from 1.8.4. For the eight records without a historical sensor digest, unpacked samples were compared to a rebuilt 1.8.4.

The [original inventory](stage80-sensors.csv) identifies each file by length and SHA-256. The comparison combines local runs and a [230-record supplementary replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368810) using [native sensor and view probes](../tools/stage82_sensors.py). Previously retained files were used where available. The counts overlap the timed and public sets.

| System | Z7 II 256 px, ms | Mavic 3 Pro 256 px, ms | D-Lux 7 256 px, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 6.163 → 6.481 (+5.16%) | 15.469 → 15.612 (+0.92%) | 16.338 → 16.234 (-0.64%) |
| Windows ARM64 | 4.521 → 4.572 (+1.14%) | 12.898 → 12.915 (+0.13%) | 16.035 → 16.218 (+1.14%) |
| macOS 15 arm64 | 3.370 → 3.489 (+3.53%) | 13.591 → 15.742 (+15.83%) | 11.350 → 11.361 (+0.10%) |
| macOS 26 arm64 | 3.216 → 2.811 (-12.61%) | 11.071 → 8.989 (-18.81%) | 11.973 → 14.162 (+18.28%) |

The [five camera cases from stage 88](stage90-new-cameras.csv) use four observations per version in alternating order, with the median reported. The [inputs](../tests/stage90-cameras.jsonl) are pinned by length and SHA-256. The checks cover the unpacked samples, full output against a scalar control and five thumbnail sizes on every system. The timing columns below give full development time for the two builds in milliseconds. Both versions use the full sensor here.

| System | Leica D-Lux 7 | Nikon Z7 II | DJI Mavic 3 Pro | Canon EOS R50 | Hasselblad X1D-50c |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 167.01 → 165.62 (-0.83%) | 526.86 → 526.30 (-0.11%) | 2385.89 → 2403.30 (+0.73%) | 340.04 → 342.05 (+0.59%) | 454.72 → 452.57 (-0.47%) |
| Windows ARM64 | 71.57 → 71.58 (+0.01%) | 336.52 → 332.77 (-1.12%) | 1048.33 → 1040.71 (-0.73%) | 161.19 → 162.58 (+0.86%) | 284.51 → 283.84 (-0.24%) |
| macOS 15 arm64 | 113.49 → 116.46 (+2.62%) | 610.83 → 622.09 (+1.84%) | 1623.02 → 1620.48 (-0.16%) | 256.86 → 263.82 (+2.71%) | 341.66 → 340.07 (-0.46%) |
| macOS 26 arm64 | 132.73 → 135.31 (+1.95%) | 621.89 → 623.38 (+0.24%) | 1123.12 → 1084.05 (-3.48%) | 248.06 → 253.30 (+2.11%) | 337.08 → 305.66 (-9.32%) |

## Pixel comparisons

| Kind | Inputs | First image | Five sizes | Cycles | Frames | Matches 1.8.4 | Matches scalar |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| AVIF | 100 | 100 | 100 | 9 | 124 | 100 | 100 |
| HEIC | 187 | 181 | 182 | 21 | 632 | 187 | 187 |
| JXL | 100 | 91 | 91 | 8 | 176 | 100 | 100 |

The [native replay](../tools/stage87_pixels.cpp) reads [public inputs](../tests/compatibility_corpus.jsonl) pinned by SHA-256. Each [output digest](stage90-pixels.csv) covers the first image, five thumbnail sizes from 96 through 1,024 px, and the first cycle with frame durations for recognised sequences. Equal refusals count as matches. A first image can include a partial result or poster. The table separates completed cycles from first images.

[Four comparison jobs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368803) matched 1.8.4 and the scalar path on all 387 cases. A total of 372 produced a first image, 373 supported all five thumbnail sizes and 38 completed a multi-frame cycle. Six HEIC and nine JPEG XL cases did not return a first image. None were newly lost in this release.

The [AVC plane writer](../tools/stage78_planes.cpp) matched every decoded Y, Cb and Cr byte of [264 synthetic sequences](stage90-avc.csv), 1,328 pictures in total. Independent test tools generated the bitstreams and reference output outside the product. Two entropy modes, two deblocking settings, one and two slices, four sizes, two patterns and four quantisers account for 256 five-picture runs. Eight additional runs covered 720p through 3,840 × 2,160, up to twelve slices and a cropped 1,918 × 1,076 frame. The encoder used one reference, weighted P prediction, no B pictures and 8×8 coding enabled for CAVLC. Native [test vectors](../tests/stage87_avc.inc) retain short cases with explicit weights.

The [JPEG probe](../tools/stage86_jpeg.cpp) compared [200 full images](stage90-full.csv), including one partially recovered image, and [five thumbnail sizes](stage90-jpeg.csv) for each file. Geometry, recovery status and the BGRA output matched 1.8.4 and the scalar control.

## Regression

The release binaries, registered tests and hosted comparison jobs were rebuilt after the VVC optimisation. The separate local reference panels for technical images, JPEG, FLIF, AVC and additional RAW files were run on the [first candidate](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/958238279adc5a64d83dbc9322c3d97a21dcd62570b200ba9f8365e38cc96d90). The only product file that changed afterwards was `src/vvc_intra.inc`. The complete VVC replay, public compatibility checks and 530-record camera inventory were repeated with the final code.

| System | Passed / registered |
| --- | ---: |
| [Windows x64 (AMD64)](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368756) | 241 / 241 |
| [Windows ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368756) | 241 / 241 |
| [macOS 15 arm64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368776) | 237 / 237 |
| [Linux x64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368756) | 235 / 235 |
| [Linux ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368756) | 235 / 235 |
| [macOS 26 arm64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368799) | 237 / 237 |

**1,426 test executions**, with zero failures or skips. The count includes platform repeats. The [instrumented runs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368764) passed another 22 cases on each Linux architecture with AddressSanitizer and UndefinedBehaviorSanitizer. The Windows jobs exercise the diagnostic UI, CPV-3, 21 HEIF sequences, AV1 references, alpha and thumbnail sizes.

* [Public compatibility](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368771) matched 2,410 of 2,736 records directly. A [second pass](stage90-public-rechecks.csv) recovered 241 verified originals. The 2,651 matched outcomes include expected refusals and partial images. 85 RAW inputs remained unavailable and are excluded from the pass count.
* [Animation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368801). Each of the four Windows and macOS test systems verified 681 GIF, 651 WebP and 532 APNG files, 112,439 frames per host and five thumbnail sizes. The [Windows verification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368874) and both Apple jobs also cover the focused image and crop cases. [Per-host totals and controls](stage90-systems.json).
* [Vectors and other codecs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368836). All 1,443 indexed cases and 111 SVGA cases matched. The 78 research controls are reported separately above.
* [Camera comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368783). The [49 timed originals](stage90-camera-comparison.csv) were verified on all four hosts. The [additional set](stage90-additional.csv) contains 57 other files with matching images and thumbnails in the comparison builds and the scalar control.

The [technical image replay](stage90-planes.csv) covered 1,444 inputs, including 106 ND2 files. The decoder rendered all indexed planes on 1,226 inputs. Among the others, 26 had no pixel data and 192 did not render. These outcomes are unchanged. The 30,531 rendered planes and their full-size and scaled fingerprints matched the stored [1.8.4 run](stage89-planes.csv). The [separate stream replay](stage90-stream.csv) matched the [prior records](stage89-stream.csv) on 1,443 inputs. This includes 105 GeoTIFFs also compared against a freshly built 1.8.4.

## Photo and thumbnail timings

| Host | Large JPEG decode, ms | Large JPEG 256 px, ms | RAW image, ms | RAW 256 px, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 118.202 → 117.745 (-0.39%) | 25.655 → 25.729 (+0.29%) | 308.560 → 294.335 (-4.61%) | 15.398 → 15.128 (-1.75%) |
| Windows ARM64 | 175.488 → 175.935 (+0.25%) | 28.857 → 28.862 (+0.02%) | 159.614 → 152.542 (-4.43%) | 12.503 → 12.546 (+0.34%) |
| macOS 15 arm64 | 131.128 → 131.169 (+0.03%) | 39.773 → 41.517 (+4.38%) | 217.390 → 207.677 (-4.47%) | 11.569 → 11.127 (-3.82%) |
| macOS 26 arm64 | 89.641 → 90.535 (+1.00%) | 31.193 → 30.802 (-1.25%) | 202.256 → 187.177 (-7.46%) | 10.489 → 9.926 (-5.37%) |

The table uses geometric means of per-file timings. The camera comparison averages two observations per version before aggregation. JPEG decoding here starts with compressed bytes in memory, whereas the first-display test starts with the file. RAW image timing covers 49 full views. The thumbnail column can include the camera's own embedded preview.

### First display with public originals

The [Apple replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368792) used separate processes for every request. Timing starts inside the [native helper](../tools/stage72_open.cpp) just before the viewer opens the file and ends when it has selected the first image. This includes reads and decoding. Process startup, hashing and display refresh are excluded. The OS file cache was left intact. Dimensions, the preview flag and a digest over all pixel bytes must match in both versions on the same host.

The [selection script](../tools/stage72_original.py) took the ten largest eligible files by byte length for each of six formats from the compatibility list. It timed eight alternating pairs per file. The second panel uses 100 JPEG, 100 PNG and 100 WebP originals from the existing holdout, with four alternating pairs per file. Both panels were fixed before timing. Rows show geometric means of file medians. A preview counts as a first image only. Downloads that failed digest or size verification cannot contribute to timings. [File-level comparisons](stage90-open.csv) identify each input and its outcome.

The two panels contain 360 distinct files. On both systems 358 opened with matching full-frame fingerprints, with no initial previews. The other two have expected partial results in the [compatibility updates](../tests/compatibility_updates.json). Both versions returned a partial image for tiger_3layer_3res_layer1.png and lossless_color_transform.webp, so both files are excluded from the timings. The WebP is three bytes shorter than the length recorded in its RIFF header.

| Apple host | Panel | File type | Timed / selected | Initial previews | First display, ms | Faster |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| 15.8.3 | large | JPG | 10/10 | 0 | 121.851 → 123.534 (+1.38%) | 5 |
| 15.8.3 | large | PNG | 9/10 | 0 | 9.672 → 9.540 (-1.37%) | 6 |
| 15.8.3 | large | WEBP | 9/10 | 0 | 9.187 → 9.464 (+3.02%) | 4 |
| 15.8.3 | large | HEIC | 10/10 | 0 | 678.943 → 662.601 (-2.41%) | 7 |
| 15.8.3 | large | AVIF | 10/10 | 0 | 297.244 → 291.399 (-1.97%) | 7 |
| 15.8.3 | large | JXL | 10/10 | 0 | 177.107 → 175.550 (-0.88%) | 4 |
| 15.8.3 | large | ALL | 58/60 | 0 | 92.105 → 91.709 (-0.43%) | 33 |
| 15.8.3 | original | JPEG | 100/100 | 0 | 3.727 → 3.710 (-0.46%) | 50 |
| 15.8.3 | original | PNG | 100/100 | 0 | 1.860 → 1.854 (-0.37%) | 52 |
| 15.8.3 | original | WEBP | 100/100 | 0 | 4.803 → 4.640 (-3.39%) | 63 |
| 15.8.3 | original | ALL | 300/300 | 0 | 3.217 → 3.172 (-1.42%) | 165 |
| 26.7.3 | large | JPG | 10/10 | 0 | 177.461 → 171.926 (-3.12%) | 5 |
| 26.7.3 | large | PNG | 9/10 | 0 | 11.492 → 11.712 (+1.91%) | 5 |
| 26.7.3 | large | WEBP | 9/10 | 0 | 10.009 → 10.380 (+3.70%) | 4 |
| 26.7.3 | large | HEIC | 10/10 | 0 | 763.462 → 745.360 (-2.37%) | 8 |
| 26.7.3 | large | AVIF | 10/10 | 0 | 278.299 → 275.763 (-0.91%) | 5 |
| 26.7.3 | large | JXL | 10/10 | 0 | 175.656 → 174.454 (-0.68%) | 5 |
| 26.7.3 | large | ALL | 58/60 | 0 | 103.055 → 102.665 (-0.38%) | 32 |
| 26.7.3 | original | JPEG | 100/100 | 0 | 3.484 → 3.479 (-0.15%) | 56 |
| 26.7.3 | original | PNG | 100/100 | 0 | 1.772 → 1.742 (-1.72%) | 65 |
| 26.7.3 | original | WEBP | 100/100 | 0 | 4.313 → 4.356 (+0.99%) | 43 |
| 26.7.3 | original | ALL | 300/300 | 0 | 2.986 → 2.977 (-0.30%) | 164 |

| Apple host | 100 JPEGs, ms | Faster files | 10 large JPEGs, ms | Faster large files |
| --- | ---: | ---: | ---: | ---: |
| macOS 26 | 3.484 → 3.479 (-0.15%) | 56/100 | 177.461 → 171.926 (-3.12%) | 5/10 |
| macOS 15 | 3.727 → 3.710 (-0.46%) | 50/100 | 121.851 → 123.534 (+1.38%) | 5/10 |

### Large JPEG and PNG buffers

The [four-host comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368796) uses the same 20 large JPEG and PNG originals. The [native probe](../tools/stage84_photos.cpp) decodes bytes in memory, checks the full image and separately measures a 256 px thumbnail from the source bytes. The time excludes disk I/O, process startup and fingerprinting. Results are geometric means of per-file medians from eight alternating pairs per input. Complete inputs must agree in both versions and with the scalar control on all four hosts. Cases with no complete result in either build are excluded. See the [measurements and pixel fingerprints](stage90-photo-codecs.csv). These are separate tests from first display.

| Host | Format | Complete | Decode, ms | 256 px thumbnail, ms |
| --- | --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | JPG | 10/10 | 118.202 → 117.745 (-0.39%) | 25.655 → 25.729 (+0.29%) |
| Windows x64 (AMD64) | PNG | 9/10 | 9.818 → 10.042 (+2.28%) | 9.802 → 9.858 (+0.57%) |
| Windows ARM64 | JPG | 10/10 | 175.488 → 175.935 (+0.25%) | 28.857 → 28.862 (+0.02%) |
| Windows ARM64 | PNG | 9/10 | 12.364 → 12.372 (+0.06%) | 11.704 → 11.711 (+0.06%) |
| macOS 15 arm64 | JPG | 10/10 | 131.128 → 131.169 (+0.03%) | 39.773 → 41.517 (+4.38%) |
| macOS 15 arm64 | PNG | 9/10 | 10.770 → 11.472 (+6.52%) | 10.713 → 10.813 (+0.93%) |
| macOS 26 arm64 | JPG | 10/10 | 89.641 → 90.535 (+1.00%) | 31.193 → 30.802 (-1.25%) |
| macOS 26 arm64 | PNG | 9/10 | 9.369 → 9.484 (+1.22%) | 8.998 → 9.182 (+2.04%) |

## Long sessions and folder navigation

The [native session test](../tests/stage85_tests.cpp) alternated 5,000 full opens and 5,000 thumbnails of JPEG, GIF, PNG and BMP images with 100 invalid requests. It compared dimensions and pixels across five thumbnail sizes. The [folder test](../tools/stage85_folder.cpp) created 10,000 supported names, 1,000 unrelated files and 100 directories with image suffixes. It checked both neighbours in both directions, wraparound, insertion and renaming.

The [navigation job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368812) ran 1.8.4, 1.8.5, 1.8.5, 1.8.4 on each runner. The paired columns give the medians of two first selections and 80 subsequent selections per version. The longer 1.8.5 session adds 10,000 selections after the initial 41. Times include selecting the next two paths. They exclude image loading. [Measurements](stage90-folders.json)

| Host | First selection, ms | Subsequent selections, ms | 1.8.5 long session median / p95, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 5.62475 → 132.64500 | 0.00100 → 0.00100 | 0.00090 / 0.00100 |
| Windows ARM64 | 5.17455 → 32.71760 | 0.00110 → 0.00105 | 0.00080 / 0.00090 |
| macOS 15 arm64 | 18.16290 → 25.38795 | 0.03388 → 0.03202 | 0.04337 / 0.08167 |
| macOS 26 arm64 | 24.23635 → 18.78170 | 0.04254 → 0.02931 | 0.04258 / 0.06463 |

On Apple silicon the viewer keeps one directory list for at most five seconds with a limit of 32,768 filenames and 1 MiB of name bytes. The first lookup still enumerates the directory. A file system event, directory identity change or expiry invalidates the list. Oversize or unwatched directories use the original bounded scan. The viewer avoids caching folders containing supported symbolic links.

The [follow-up job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368891) repeated the same test on fresh workers, alternating the builds in four ABBA sets. The [eight timings per build](stage90-navigation.csv) gave first-selection medians of 4.982 → 5.072 (+1.81%) ms on Windows ARM64 and 28.156 → 27.174 (-3.49%) ms on macOS 26. The initial observation remains in the table above. The folder probe and navigation code were unchanged.

## JPEG XL, WebP and thumbnail controls

### WebP and JPEG XL

The lossless WebP decoder reuses signed colour coefficients across each block. It can process independent scanlines in parallel. On ARM64 it uses NEON for the green additions and for saturating JPEG XL modular channels to bytes. For compatible integer JPEG XL planes the viewer computes the final transfer value once per possible code. Matrix ICC, HDR and associated-alpha processing still follow their own paths.

The [C++ probe](../tools/stage83_transforms.cpp) uses three deterministic 1,603 × 1,001 inputs. The first two measure decoding a VP8L payload with two colour transforms and a modular JPEG XL codestream. The last one isolates conversion from decoded 12-bit planes. It excludes entropy decoding. Each comparison uses the same input and complete output digest for 32 alternating pairs after two warm-ups. The table gives the median on each system. The [raw measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368759) and [digests](stage90-transforms.csv) are independent of CPV-2.

| Host | VP8L, ms | Modular JPEG XL, ms | 12-bit JPEG XL colour only, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 4.638 → 4.639 (+0.01%) | 5.134 → 5.141 (+0.13%) | 4.331 → 4.292 (-0.91%) |
| Windows ARM64 | 2.295 → 2.302 (+0.30%) | 3.225 → 3.279 (+1.65%) | 2.623 → 2.635 (+0.47%) |
| macOS 15 arm64 | 2.723 → 2.812 (+3.28%) | 3.072 → 3.061 (-0.34%) | 3.569 → 3.245 (-9.09%) |
| macOS 26 arm64 | 2.195 → 2.095 (-4.54%) | 2.616 → 2.592 (-0.95%) | 2.554 → 2.817 (+10.28%) |

### Thumbnail reduction in isolation

The [area probe](../tools/stage87_area.cpp) measures resizing an already decoded BGRA buffer. The first two inputs reduce 1,602 × 1,002 pixels to 801 × 501. The other two start at 1,501 × 999 with a 961 px long edge. Each pair covers opaque and varying alpha. Timing excludes input construction, hashing and file I/O. Each cell shows the two medians in ms over [32 alternating pairs](stage90-area.csv). The workers verify the input and full output digest, dimensions and transparency. These times exclude Quick Look and Explorer overhead.

| Host | Half size, opaque | Half size, alpha | Fractional, opaque | Fractional, alpha |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2.854 → 2.846 (-0.28%) | 2.848 → 2.850 (+0.07%) | 3.988 → 3.977 (-0.26%) | 8.063 → 7.803 (-3.23%) |
| Windows ARM64 | 0.240 → 0.233 (-2.95%) | 0.324 → 0.323 (-0.20%) | 1.518 → 1.516 (-0.12%) | 2.136 → 2.177 (+1.94%) |
| macOS 15 arm64 | 0.305 → 0.319 (+4.53%) | 0.613 → 0.577 (-5.87%) | 3.416 → 3.829 (+12.11%) | 4.469 → 4.311 (-3.54%) |
| macOS 26 arm64 | 0.342 → 0.375 (+9.78%) | 0.755 → 0.766 (+1.34%) | 2.934 → 2.885 (-1.67%) | 3.684 → 3.677 (-0.19%) |

### JPEG XL on 100 public files

A [separate run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368807) on macOS 26.7.3 then used all 100 public JPEG XL inputs. The [native probe](../tools/stage87_jxl.cpp) starts with bytes in memory and measures the first decoded image and a separate 256 px thumbnail in the same process. Animation timing is excluded. Each process checks dimensions and full pixel fingerprints against a scalar decode. This excludes disk access, screen updates and fingerprinting. Each input contributes eight alternating pairs, with a fresh process for each build in each pair. The 9 unchanged refusals are excluded from the timings and retained in the [file-level results](stage90-mac-jxl.csv).

The table uses the geometric mean of per-file medians. A faster count compares medians for the same file. The last two rows partition the first row.

| Selection | Files timed | First image, ms | Faster | 256 px, ms | Faster |
| --- | ---: | ---: | ---: | ---: | ---: |
| All accepted inputs | 91 | 15.914 → 15.834 (-0.51%) | 41 | 12.274 → 12.095 (-1.46%) | 45 |
| Ten largest from the first-display test | 10 | 223.124 → 229.183 (+2.72%) | 2 | 176.195 → 174.749 (-0.82%) | 7 |
| Other accepted inputs | 81 | 11.487 → 11.384 (-0.90%) | 39 | 8.834 → 8.698 (-1.54%) | 38 |

## CPV-2

The [AV1 assembly path](../src/av1_prefilter_frame.cpp) can reuse the allocation of a decoded tile when assembling compatible one- and two-tile frames. [Colour conversion](../src/av1_color.cpp) can copy a completed output row only after checking the full contributing sample range including chroma neighbours. Reuse stays within each worker strip. These changes also apply to ordinary AVIF files.


| Host | CPU reported by worker | Photo score | Thumbnail score | Animation score | Overall score | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V45 96-Core Processor | 29465.0 → 30768.1 (+4.42%) | 50474.0 → 50126.1 (-0.69%) | 198267.8 → 196517.7 (-0.88%) | 37623.9 → 38888.7 (+3.36%) | 538.2 → 538.1 (-0.03%) |
| Windows ARM64 | Cobalt 100 | 28718.0 → 29028.9 (+1.08%) | 40859.9 → 37587.3 (-8.01%) | 204059.4 → 181212.7 (-11.20%) | 36192.6 → 35775.4 (-1.15%) | 542.0 → 545.3 (+0.60%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 29897.2 → 31304.9 (+4.71%) | 48949.6 → 42881.4 (-12.40%) | 132803.9 → 152811.1 (+15.07%) | 36455.2 → 37855.6 (+3.84%) | 806.4 → 800.0 (-0.79%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 44458.4 → 43876.7 (-1.31%) | 48108.6 → 51659.1 (+7.38%) | 188096.4 → 264171.8 (+40.44%) | 51600.2 → 53273.6 (+3.24%) | 903.7 → 909.6 (+0.66%) |

The [observed scores](stage90-scores.csv) average two runs per version in ABBA order. The [28 individual workloads](stage90-performance.csv) include GPix/s, mean median and mean p95 times. The scalar run checks dispatch separately. CPV-2 remains the default, with CPV-3 optional. No benchmark definition, scoring rule or instruction label changed.

### Independent Apple silicon measurements

A [second set of workers](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368772) ran unchanged CPV-2 in ABBA then BAAB order. The table averages [four observations of each version](stage90-apple-repeat.csv). Both the release and independent runs are shown to expose host variability.

| System | Photo score | Thumbnail score | Animation score | Overall score |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | 38065 → 32160 (-15.51%) | 48492 → 49205 (+1.47%) | 164520 → 175105 (+6.43%) | 45113 → 39658 (-12.09%) |
| macOS 26 arm64 | 49166 → 47103 (-4.20%) | 60932 → 63147 (+3.63%) | 232655 → 249696 (+7.32%) | 58598 → 57289 (-2.23%) |

The same workers then alternated individual decodes and checked identical output on every run. These are [32 pairs per case](stage90-apple-pairs.csv), in milliseconds. The last column is the geometric mean across ten per-format medians.

| System | JPEG XL 12 MP lossy | JPEG XL 24 MP lossless | JPEG XL thumbnail | Ten thumbnails |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | 21.557 → 21.339 (-1.01%) | 22.617 → 22.478 (-0.61%) | 22.516 → 21.881 (-2.82%) | 11.988 → 12.117 (+1.07%) |
| macOS 26 arm64 | 19.179 → 18.153 (-5.35%) | 17.910 → 17.460 (-2.51%) | 20.772 → 21.612 (+4.05%) | 11.245 → 11.493 (+2.20%) |

### Paired Apple measurements

To separate timing variation from the effect of changed code, [two further workers](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368770) alternated versions for each of the [28 workloads](stage90-apple-workloads.csv). Each input was generated before timing. The two persistent processes executed one at a time. Two warmups were followed by eight blocks in AB, BA, BA, AB order. All 1,792 measured pairs agreed on output digests. Overlapping cases also matched the earlier probes. The following numbers give the geometric mean of per-input median times in milliseconds. They describe individual operations. CPV-2 overall uses the original suite scoring and run order.

| Host | 15 photos | 10 thumbnails | 3 animations |
| --- | ---: | ---: | ---: |
| macOS 15 arm64 | 38.232 → 37.723 (-1.33%) | 11.471 → 11.775 (+2.65%) | 5.877 → 6.079 (+3.44%) |
| macOS 26 arm64 | 30.867 → 30.419 (-1.45%) | 11.237 → 11.117 (-1.08%) | 4.795 → 5.177 (+7.96%) |

The following paired medians in milliseconds show the AVIF cases that exercise the AV1 path alongside individual animations. These operations do not have the same weight in the overall score.

| Case | macOS 15 | macOS 26 |
| --- | ---: | ---: |
| AVIF 4 MP 8-bit | 117.859 → 113.946 (-3.32%) | 96.673 → 94.384 (-2.37%) |
| AVIF 12 MP 10-bit | 259.397 → 258.752 (-0.25%) | 160.793 → 160.251 (-0.34%) |
| AVIF 256 px | 102.223 → 100.078 (-2.10%) | 112.364 → 110.238 (-1.89%) |
| GIF 800 x 600 | 1.263 → 1.258 (-0.44%) | 1.061 → 1.076 (+1.37%) |
| Animated WebP 1080p | 7.785 → 8.381 (+7.66%) | 4.209 → 4.776 (+13.46%) |
| APNG 1080p | 20.632 → 21.303 (+3.25%) | 24.690 → 27.011 (+9.40%) |

The two macOS 26 series moved in opposite directions for Overall. A [third worker](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53292310095) ran [eight pairs of the complete suite](stage90-apple-suite.csv) in balanced order, with each version going first four times. The last column gives the geometric mean of the three ratios of host means. Each machine gets equal weight. It is a summary of these virtual machines. The CPV-2 scoring formula remains unchanged.

| Score | Release run | Independent run | Third run | Wins out of 8 on third host | Mean change across hosts |
| --- | ---: | ---: | ---: | ---: | ---: |
| Photo | 44458 → 43877 (-1.31%) | 49166 → 47103 (-4.20%) | 41320 → 39568 (-4.24%) | 2 | -3.26% |
| Thumbnail | 48109 → 51659 (+7.38%) | 60932 → 63147 (+3.63%) | 49440 → 50296 (+1.73%) | 4 | +4.22% |
| Animation | 188096 → 264172 (+40.44%) | 232655 → 249696 (+7.32%) | 198796 → 206427 (+3.84%) | 7 | +16.11% |
| Overall | 51600 → 53274 (+3.24%) | 58598 → 57289 (-2.23%) | 49083 → 47754 (-2.71%) | 2 | -0.60% |

In the [28-case breakdown](stage90-apple-suites-by-case.csv), the complete macOS 26 suites measured higher throughput for AVIF 12 MP 10-bit on each host (+7.17% across hosts). JPEG 48 MP baseline (−10.93%), HEIC 12 MP 8-bit (−11.60%) and WebP 4 MP lossless (−8.37%) had lower throughput on all three. In the separate 32-pair comparison, median times for these three cases decreased by 5.83%, 2.59% and 14.06%, respectively. This points to a difference between the full suite and isolated decodes. Its cause remains open. The earlier CPV-2 slowdown on macOS 26 is not conclusively resolved.

On macOS 15 the two overall results were +3.84% and -12.09%. The macOS 26 paired workload test measured shorter photo and thumbnail times and higher elapsed time for animation. Across the full runs, the scores cover a wide range. These results do not establish a uniform speedup. The full suite measures throughput under a changing workload. The paired tests isolate individual functions and check their output. The ProRAW and M11 cases are timed separately from CPV-2.

## Viewer launch and focused timing

The [launch test](../tools/stage25_startup.py) opens the same generated 1920 × 1080 BMP in a fresh viewer process each time. Each job records the first launch of 1.8.4 and 1.8.5, then alternates them in five blocks of old, new, new, old. Windows measures the time to the window title containing the file name. The macOS measurement includes the full application self-test and exit. These are different operations. Compare versions only within a row. The first invocation can benefit from filesystem caching and is a single observation. [All launches](stage90-startup.json) are in milliseconds.

| Host | First, ms | Subsequent median, ms | Subsequent maximum, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 54.50 → 52.37 (-3.91%) | 53.93 → 55.18 (+2.32%) | 58.60 → 76.55 (+30.63%) |
| Windows ARM64 | 62.40 → 53.34 (-14.53%) | 49.94 → 52.08 (+4.28%) | 53.30 → 54.92 (+3.04%) |
| macOS 15 arm64 | 645.46 → 449.51 (-30.36%) | 209.71 → 186.25 (-11.18%) | 249.76 → 207.22 (-17.03%) |
| macOS 26 arm64 | 806.41 → 522.52 (-35.20%) | 711.05 → 404.43 (-43.12%) | 777.30 → 696.59 (-10.38%) |

The [focused decoder test](../tests/stage33_focus.cpp) ran twice per build. Each entry is the mean of the two process medians in milliseconds. Each workload produced one fingerprint across versions and architectures. [Inputs and fingerprints](stage90-repeat.json) accompany the table.

| Host | PNG thumbnail | HEIC thumbnail | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 34.362 → 34.373 (+0.03%) | 70.759 → 73.630 (+4.06%) | 1.422 → 1.367 (-3.85%) | 6.399 → 6.331 (-1.07%) | 17.082 → 16.645 (-2.56%) |
| Windows ARM64 | 61.671 → 62.842 (+1.90%) | 100.085 → 99.763 (-0.32%) | 1.546 → 1.588 (+2.72%) | 5.638 → 5.588 (-0.88%) | 23.004 → 23.242 (+1.04%) |
| macOS 15 arm64 | 45.693 → 53.085 (+16.18%) | 112.710 → 130.194 (+15.51%) | 1.319 → 2.509 (+90.28%) | 9.183 → 12.058 (+31.31%) | 32.166 → 29.211 (-9.19%) |
| macOS 26 arm64 | 42.780 → 40.350 (-5.68%) | 77.482 → 82.901 (+6.99%) | 1.233 → 1.371 (+11.18%) | 4.850 → 4.690 (-3.30%) | 20.076 → 25.517 (+27.11%) |

## Animation timing

The [72-file test](stage90-real-motion.json) covers 24 public originals of each type. Each file used eight paired observations. Loop times exclude presentation sleeps. The separate [interleaved measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368786) cover [32 pairs](stage90-interleave.json) per workload on the same host.

| Host and input | Frames | Thumbnail, ms | First frame, ms | Loop, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 GIF | 1233 | 0.481 → 0.484 (+0.77%) | 4.077 → 4.060 (-0.42%) | 10.038 → 10.024 (-0.15%) |
| Windows AMD64 WEBP | 1267 | 7.273 → 7.229 (-0.61%) | 22.651 → 22.558 (-0.41%) | 96.407 → 96.415 (+0.01%) |
| Windows AMD64 APNG | 1692 | 0.839 → 0.833 (-0.80%) | 49.194 → 49.075 (-0.24%) | 49.877 → 49.755 (-0.25%) |
| Windows AMD64 ALL | 4192 | 1.432 → 1.429 (-0.22%) | 16.562 → 16.503 (-0.36%) | 36.410 → 36.364 (-0.13%) |
| Windows ARM64 GIF | 1233 | 0.392 → 0.409 (+4.11%) | 2.437 → 2.430 (-0.29%) | 4.643 → 4.653 (+0.20%) |
| Windows ARM64 WEBP | 1267 | 4.090 → 4.109 (+0.46%) | 10.253 → 10.415 (+1.58%) | 37.758 → 38.073 (+0.83%) |
| Windows ARM64 APNG | 1692 | 0.760 → 0.749 (-1.46%) | 37.783 → 37.584 (-0.52%) | 38.518 → 38.321 (-0.51%) |
| Windows ARM64 ALL | 4192 | 1.068 → 1.079 (+1.01%) | 9.810 → 9.835 (+0.25%) | 18.902 → 18.934 (+0.17%) |
| macOS 15 GIF | 1233 | 0.255 → 0.262 (+2.67%) | 1.498 → 1.452 (-3.06%) | 4.443 → 4.452 (+0.20%) |
| macOS 15 WEBP | 1267 | 3.284 → 3.272 (-0.37%) | 11.278 → 11.169 (-0.97%) | 51.299 → 51.241 (-0.11%) |
| macOS 15 APNG | 1692 | 0.608 → 0.591 (-2.86%) | 36.398 → 36.427 (+0.08%) | 36.935 → 36.951 (+0.04%) |
| macOS 15 ALL | 4192 | 0.799 → 0.797 (-0.21%) | 8.504 → 8.391 (-1.33%) | 20.343 → 20.351 (+0.04%) |
| macOS 26 GIF | 1233 | 0.289 → 0.303 (+5.05%) | 1.609 → 1.619 (+0.58%) | 6.008 → 5.883 (-2.08%) |
| macOS 26 WEBP | 1267 | 3.022 → 3.031 (+0.31%) | 11.824 → 11.593 (-1.96%) | 51.937 → 51.585 (-0.68%) |
| macOS 26 APNG | 1692 | 0.560 → 0.567 (+1.15%) | 36.994 → 37.099 (+0.28%) | 37.529 → 37.645 (+0.31%) |
| macOS 26 ALL | 4192 | 0.788 → 0.804 (+2.15%) | 8.895 → 8.863 (-0.37%) | 22.708 → 22.522 (-0.82%) |

| Host and input | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| Windows AMD64 GIF | 3.194 → 3.223 (+0.89%) | 3.334 → 3.375 (+1.21%) | 16 |
| Windows AMD64 WebP | 14.821 → 14.950 (+0.87%) | 18.749 → 18.981 (+1.24%) | 12 |
| Windows AMD64 APNG | 26.977 → 27.373 (+1.47%) | 35.873 → 36.869 (+2.78%) | 11 |
| Windows ARM64 GIF | 1.533 → 1.525 (-0.53%) | 1.570 → 1.556 (-0.89%) | 18 |
| Windows ARM64 WebP | 5.592 → 5.559 (-0.58%) | 6.426 → 5.663 (-11.88%) | 19 |
| Windows ARM64 APNG | 22.803 → 22.797 (-0.03%) | 25.719 → 28.944 (+12.54%) | 18 |

## Apple file provider and viewer on original files

The [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368776) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368799) jobs launched a fresh native helper for each input, build and trial in balanced order. The [probe](../tools/stage76_mac.cpp) calls the same file provider as the Quick Look extension. It times 256 px, an immediate repeat, then 96, 128, 512 and 1,024 px. File reads are included. The operating system file cache was not flushed. Finder, extension start-up and physical scanout are outside these numbers. Each animation then goes through the viewer with native row packing. Timing includes preparing and advancing one entire loop, excluding scheduled sleeps and verification. All six thumbnails and every displayed frame and delay contribute to the digest.

The [input selector](../tools/stage76_mac.py) checks lengths and SHA-256 on the 40 public inputs. The table uses geometric means of four-trial per-file medians in ms. The p95 column pools all first requests in the row. Peak resident memory in MiB covers the entire process for that file. [Per-file results](stage90-provider.json) include all timed sizes.

| Host | Public files | First 256 px, ms | First p95, ms | Repeat, ms | First frame, ms | Loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 8 HEIC | 64.220 → 64.049 (-0.3%) | 1080.964 → 1103.080 (+2.0%) | 28.406 → 26.421 (-7.0%) | — | — | 123.6 → 124.7 (+0.9%) |
| macOS 15 | 8 JPEG XL | 171.143 → 175.500 (+2.5%) | 554.305 → 605.283 (+9.2%) | 0.269 → 0.272 (+1.4%) | — | — | 73.7 → 73.9 (+0.3%) |
| macOS 15 | 12 WebP | 2.266 → 2.237 (-1.3%) | 4.695 → 4.494 (-4.3%) | 0.065 → 0.067 (+4.4%) | 7.050 → 7.062 (+0.2%) | 37.193 → 38.439 (+3.3%) | 25.4 → 25.5 (+0.2%) |
| macOS 15 | 12 APNG | 0.702 → 0.693 (-1.2%) | 1.207 → 0.892 (-26.1%) | 0.028 → 0.028 (-2.0%) | 35.454 → 35.308 (-0.4%) | 36.061 → 35.964 (-0.3%) | 20.4 → 20.5 (+0.1%) |
| macOS 26 | 8 HEIC | 70.323 → 70.019 (-0.4%) | 1126.252 → 1144.393 (+1.6%) | 28.539 → 27.783 (-2.6%) | — | — | 102.7 → 102.6 (-0.1%) |
| macOS 26 | 8 JPEG XL | 178.270 → 184.981 (+3.8%) | 434.099 → 485.166 (+11.8%) | 0.284 → 0.310 (+9.2%) | — | — | 70.6 → 70.7 (+0.1%) |
| macOS 26 | 12 WebP | 2.191 → 2.138 (-2.4%) | 4.472 → 4.495 (+0.5%) | 0.077 → 0.090 (+16.8%) | 6.243 → 6.582 (+5.4%) | 33.259 → 34.773 (+4.6%) | 23.1 → 23.1 (-0.1%) |
| macOS 26 | 12 APNG | 0.867 → 0.822 (-5.2%) | 2.022 → 1.117 (-44.8%) | 0.045 → 0.043 (-2.6%) | 41.293 → 40.080 (-2.9%) | 41.867 → 40.650 (-2.9%) | 21.5 → 21.6 (+0.1%) |

### Fixed inputs in the same file provider

The four CPV-2 inputs were generated in a separate process and used as files in the same test. A new helper was launched for each trial. Values are medians.

| Host | Input | First 256 px, ms | Immediate repeat, ms | Whole loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | HEIC | 71.454 → 82.457 (+15.4%) | 0.086 → 0.097 (+12.6%) | — | 107.0 → 106.0 (-0.9%) |
| macOS 15 | JPEG XL | 31.486 → 30.277 (-3.8%) | 0.136 → 0.126 (-7.4%) | — | 59.4 → 65.1 (+9.4%) |
| macOS 15 | WebP | 3.185 → 3.077 (-3.4%) | 1.576 → 1.490 (-5.4%) | 4.113 → 3.869 (-5.9%) | 57.5 → 57.4 (-0.1%) |
| macOS 15 | APNG | 4.790 → 4.824 (+0.7%) | 0.100 → 0.096 (-4.1%) | 18.716 → 18.917 (+1.1%) | 40.7 → 40.7 (+0.0%) |
| macOS 26 | HEIC | 57.321 → 59.492 (+3.8%) | 0.106 → 0.098 (-8.1%) | — | 57.1 → 57.2 (+0.1%) |
| macOS 26 | JPEG XL | 16.616 → 15.945 (-4.0%) | 0.151 → 0.153 (+1.4%) | — | 29.6 → 29.6 (+0.2%) |
| macOS 26 | WebP | 2.681 → 2.617 (-2.4%) | 1.505 → 1.526 (+1.4%) | 2.856 → 2.965 (+3.8%) | 58.5 → 58.4 (-0.1%) |
| macOS 26 | APNG | 4.360 → 4.363 (+0.1%) | 0.095 → 0.079 (-17.3%) | 15.213 → 15.006 (-1.4%) | 41.0 → 41.1 (+0.1%) |

### Isolated first request

The [fresh-process test](../tools/stage78_first.py) made one 256 px request in each new [native worker](../tools/stage78_first.cpp). Timing begins inside the process before opening the file. It excludes executable launch, Finder scheduling and display. Each version ran eight times per file in balanced order. The result includes file access and decoding, with no previous thumbnails in the process. The operating system may have cached file bytes. The two versions agreed on the dimensions, alpha and pixel digest of every pair. The [same test](../tools/stage78_first.py) compared eight cached sizes with fresh stream decodes byte for byte. See the [per-file measurements](stage90-first.json).

The figures use the geometric mean of per-file medians. The 95th percentile pools all observations in each row. This set contains HEIC, JPEG XL, animated WebP and APNG.

| System and input | Files | First request, ms | p95, ms | Faster file medians |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 HEIC | 8 | 57.234 → 57.360 (+0.22%) | 1163.542 → 1254.409 (+7.81%) | 6 |
| macOS 15 JXL | 8 | 165.640 → 168.756 (+1.88%) | 503.759 → 553.464 (+9.87%) | 4 |
| macOS 15 WEBP | 12 | 2.281 → 2.257 (-1.02%) | 4.543 → 4.638 (+2.08%) | 9 |
| macOS 15 APNG | 12 | 0.678 → 0.677 (-0.26%) | 0.837 → 0.893 (+6.60%) | 7 |
| macOS 15 ALL | 40 | 7.116 → 7.118 (+0.03%) | 514.855 → 518.247 (+0.66%) | 26 |
| macOS 26 HEIC | 8 | 77.002 → 76.228 (-1.01%) | 1211.672 → 1074.834 (-11.29%) | 4 |
| macOS 26 JXL | 8 | 217.792 → 219.377 (+0.73%) | 607.011 → 604.517 (-0.41%) | 3 |
| macOS 26 WEBP | 12 | 3.343 → 3.040 (-9.05%) | 8.176 → 7.379 (-9.75%) | 8 |
| macOS 26 APNG | 12 | 0.989 → 0.950 (-3.93%) | 1.861 → 1.909 (+2.61%) | 5 |
| macOS 26 ALL | 40 | 10.015 → 9.612 (-4.02%) | 715.551 → 612.208 (-14.44%) | 20 |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.8.4 and B is 1.8.5. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage90-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368776)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 13.072 → 13.517 (+3.4%) | 12.965 → 12.608 (-2.8%) | 17.515 → 14.228 (-18.8%) | 4 |
| PNG | 34.501 → 34.014 (-1.4%) | 35.819 → 34.345 (-4.1%) | 51.526 → 39.032 (-24.2%) | 6 |
| WebP | 86.995 → 86.688 (-0.4%) | 84.294 → 85.906 (+1.9%) | 100.504 → 99.189 (-1.3%) | 5 |
| HEIC | 71.165 → 74.041 (+4.0%) | 71.286 → 76.068 (+6.7%) | 83.347 → 93.571 (+12.3%) | 1 |
| AVIF | 96.232 → 96.996 (+0.8%) | 93.968 → 95.973 (+2.1%) | 119.707 → 108.588 (-9.3%) | 3 |
| JPEG XL | 22.521 → 24.153 (+7.2%) | 22.333 → 22.030 (-1.4%) | 34.017 → 28.062 (-17.5%) | 5 |
| GIF | 0.305 → 0.501 (+64.0%) | 0.122 → 0.133 (+8.5%) | 0.481 → 0.258 (-46.3%) | 4 |
| Animated WebP | 2.374 → 2.621 (+10.4%) | 2.182 → 2.393 (+9.6%) | 2.929 → 3.630 (+23.9%) | 4 |
| APNG | 5.145 → 5.223 (+1.5%) | 5.005 → 5.148 (+2.9%) | 6.923 → 9.216 (+33.1%) | 3 |
| BMP | 5.460 → 5.089 (-6.8%) | 4.752 → 4.597 (-3.3%) | 6.594 → 5.909 (-10.4%) | 4 |
| **Geometric mean** | 12.855 → 13.748 (+6.9%) | 11.403 → 11.622 (+1.9%) | 16.969 → 15.501 (-8.6%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368799)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 12.938 → 13.081 (+1.1%) | 13.055 → 12.944 (-0.8%) | 21.853 → 14.956 (-31.6%) | 5 |
| PNG | 36.870 → 35.054 (-4.9%) | 36.225 → 34.944 (-3.5%) | 41.940 → 40.025 (-4.6%) | 6 |
| WebP | 78.889 → 79.808 (+1.2%) | 76.683 → 75.925 (-1.0%) | 91.037 → 86.571 (-4.9%) | 4 |
| HEIC | 69.125 → 67.935 (-1.7%) | 60.298 → 58.324 (-3.3%) | 79.568 → 65.319 (-17.9%) | 4 |
| AVIF | 91.396 → 90.895 (-0.5%) | 91.320 → 89.466 (-2.0%) | 106.710 → 100.435 (-5.9%) | 4 |
| JPEG XL | 23.756 → 20.757 (-12.6%) | 23.383 → 20.685 (-11.5%) | 29.779 → 26.694 (-10.4%) | 5 |
| GIF | 0.166 → 0.170 (+2.6%) | 0.111 → 0.109 (-1.5%) | 0.296 → 0.174 (-41.3%) | 3 |
| Animated WebP | 2.174 → 2.317 (+6.6%) | 1.995 → 2.086 (+4.5%) | 2.301 → 2.481 (+7.8%) | 3 |
| APNG | 5.044 → 5.587 (+10.8%) | 5.159 → 5.384 (+4.3%) | 6.028 → 5.809 (-3.6%) | 6 |
| BMP | 5.110 → 4.841 (-5.3%) | 4.723 → 4.733 (+0.2%) | 5.496 → 16.326 (+197.1%) | 4 |
| **Geometric mean** | 11.803 → 11.746 (-0.5%) | 10.964 → 10.793 (-1.6%) | 14.717 → 14.354 (-2.5%) | |

## Retained images on Apple silicon

The [retention test](stage90-held.json) measures decoder work and frame handoff while retaining published images. It checks the output digest on both Apple systems. Frame preparation excludes waits for playback deadlines. There are 40 timed observations per format and build.

| System | Input | Decode, ms | Advance and publish, ms | Total median, ms | Total p95, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | JPEG | 34.725 → 38.197 (+10.00%) | — | 34.725 → 38.197 (+10.00%) | 42.733 → 56.537 (+32.30%) |
| macOS 15 | PNG | 38.977 → 43.397 (+11.34%) | — | 38.977 → 43.397 (+11.34%) | 49.292 → 68.555 (+39.08%) |
| macOS 15 | WebP | 80.927 → 84.783 (+4.77%) | — | 80.927 → 84.783 (+4.77%) | 99.510 → 102.656 (+3.16%) |
| macOS 15 | GIF | 1.841 → 1.843 (+0.09%) | 0.025 → 0.023 (-10.94%) | 1.867 → 1.869 (+0.09%) | 2.386 → 9.948 (+316.89%) |
| macOS 15 | Animated WebP | 3.756 → 3.941 (+4.94%) | 9.336 → 9.791 (+4.88%) | 13.283 → 13.569 (+2.15%) | 18.386 → 29.037 (+57.93%) |
| macOS 15 | APNG | 20.370 → 20.378 (+0.04%) | 9.296 → 8.960 (-3.62%) | 30.279 → 29.059 (-4.03%) | 41.268 → 51.263 (+24.22%) |
| macOS 26 | JPEG | 38.074 → 38.347 (+0.72%) | — | 38.074 → 38.347 (+0.72%) | 52.274 → 47.629 (-8.89%) |
| macOS 26 | PNG | 47.932 → 46.280 (-3.44%) | — | 47.932 → 46.280 (-3.44%) | 57.025 → 56.594 (-0.75%) |
| macOS 26 | WebP | 95.111 → 89.017 (-6.41%) | — | 95.111 → 89.017 (-6.41%) | 138.307 → 136.602 (-1.23%) |
| macOS 26 | GIF | 1.274 → 1.262 (-1.02%) | 0.043 → 0.048 (+12.72%) | 1.319 → 1.318 (-0.09%) | 2.409 → 2.055 (-14.68%) |
| macOS 26 | Animated WebP | 6.211 → 6.435 (+3.60%) | 5.406 → 5.785 (+7.00%) | 11.474 → 12.583 (+9.67%) | 16.547 → 15.982 (-3.42%) |
| macOS 26 | APNG | 26.239 → 24.885 (-5.16%) | 5.891 → 5.952 (+1.04%) | 31.391 → 31.154 (-0.75%) | 41.205 → 41.734 (+1.28%) |

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage90-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368776) | GIF | 1.878 → 1.990 (+6.0%) | 2.542 → 2.909 (+14.5%) | 0.033 → 0.038 (+14.0%) | 1 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368776) | WebP | 8.972 → 9.231 (+2.9%) | 11.278 → 15.433 (+36.8%) | 5.228 → 5.441 (+4.1%) | 4 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368776) | APNG | 23.978 → 24.121 (+0.6%) | 26.625 → 29.978 (+12.6%) | 4.703 → 4.768 (+1.4%) | 3 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368799) | GIF | 1.270 → 1.160 (-8.6%) | 2.545 → 1.845 (-27.5%) | 0.076 → 0.063 (-16.9%) | 6 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368799) | WebP | 11.134 → 10.262 (-7.8%) | 17.663 → 12.601 (-28.7%) | 4.269 → 4.077 (-4.5%) | 7 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368799) | APNG | 26.264 → 28.619 (+9.0%) | 30.708 → 35.903 (+16.9%) | 4.107 → 4.170 (+1.5%) | 4 |

## Installer verification

Both Windows kits were [built from the standalone source packages](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53287368910). The Apple jobs independently compiled the arm64 export on macOS 15 and 26 and verified the bundle contents. The shipped package comes from the macOS 15 build. Both Windows setups were checked for architecture, version and exact embedded viewer, thumbnail provider and uninstaller bytes.

The [Windows and macOS 26 installation tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53292682385) and the [macOS 15 retry](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53296558603) verified the published 1.8.4 installer, upgrade to the exact 1.8.5 candidate and removal on all four hosts. The first two requests for a macOS 15 machine expired in the queue before any installation step ran. The separate job used the same package hash and test script. The Windows tests also covered a clean install and removal through setup. [Observed versions, package hashes and cases](stage90-lifecycle.json). Windows setups and the macOS installer are unsigned. The Mac binaries use ad hoc signatures. The package has no Apple notarization. OS security settings may prevent setup or Finder integration.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.8.5) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53297279728)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.8.4 and skipped the update from 1.8.5.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.8.5-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.5/ClassicPhotoViewer-1.8.5-Windows-ARM64-source.zip) | 2054686 | `0b54ce0013b35a6a0e4b9bd994ed419746364bb617f12a53f0212a7f8a7ff90c` |
| [ClassicPhotoViewer-1.8.5-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.5/ClassicPhotoViewer-1.8.5-Windows-x64-AMD64-source.zip) | 2054536 | `e2c60df12598cf055ca90092b916c08efd3dcfe53f54259d7708ff7e4dfd9ddd` |
| [ClassicPhotoViewer-1.8.5-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.5/ClassicPhotoViewer-1.8.5-macOS-Apple-silicon-arm64-source.zip) | 1911296 | `1bfe7efaf395782e1091702e2e9e5925fb4356d1c07eca58211761081b394c4d` |
| [ClassicPhotoViewer-1.8.5-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.5/ClassicPhotoViewer-1.8.5-macOS-Apple-silicon-arm64.pkg) | 6567739 | `db8dc27050c5ee4b00afcc823a1047339a52f2e9cad939211314d54d87cf97b5` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.5/ClassicPhotoViewerSetup-arm64.exe) | 14262272 | `10b4840ecf051b63e382bddfe82d09c08fe1178b9388549bd931f3773ac581b0` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.5/ClassicPhotoViewerSetup.exe) | 15022080 | `1391f62b110a23a05fb54c12f7641a8b139dcb225583f95d2e6332b235a333f5` |
