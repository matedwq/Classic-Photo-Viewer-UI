# Stage 89 · Classic Photo Viewer UI 1.8.4

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.8.4) · [Plan for stages 86–95](ROADMAP_AFTER_1.8.0.md) · [Code under test](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/186a9137d82d878b571fe18d2362fbe5703f8e8ebc84ce50743da9e3b38b8545) · [1.8.3 baseline](STAGE_88.md)

All comparisons read **1.8.3 → 1.8.4**. Lower time and peak memory are better. Higher benchmark scores and GPix/s are better. All Apple jobs ran on virtual Apple silicon. The measurements describe these runs. File caches, runner load and CPU frequency can vary.

## VVC still images in HEIF

The [reader](../src/vvc.cpp) and [intra decoder](../src/vvc_intra.inc) now support all 67 luma prediction modes on the supported square blocks, 4 × 4 blocks, 4:4:4 colour, separate luma and chroma quadtrees, 32 and 64 sample coding tree units, separate picture headers, conformance cropping, band and edge sample adaptive offsets (SAO), and tagged PQ and HLG colour. This extends the previous planar and DC path. The decoder reconstructs the primary image for both full display and thumbnails.

* The [16 new bitstreams](../tests/stage89_vvc.inc) and [17 earlier cases](../tests/stage88_vvc.inc) exercise the native reader in the registered tests. The [new checks](../tests/stage89_tests.cpp) verify sample fingerprints, tagged colour, the viewer and the thumbnail path.
* An additional [matrix of 384 distinct generated files](stage89-vvc-matrix.csv) used 64 × 64 coded images, 8 or 10 bits, monochrome, 4:2:0 or 4:4:4, 4 to 32 sample square blocks, and six SAO settings including off. All 384 displayed and produced a primary image thumbnail. Every one of 2,967,360 plane samples agreed with an offline FFmpeg 7.1.5 decode of the corresponding elementary stream. The table records hashes of the HEIF inputs and the ordered visible samples in 16-bit little-endian form. The reference tool is only used to check outputs. No decoder from it ships with the viewer.
* A second [native replay](../tools/stage89_vvc_replay.cpp) verified the preceding matrix, 24 further rectangular cases up to 1,920 × 1,088, and four rectangular planar predictors also readable in 1.8.3. All [412 generated stills](stage89-vvc-display.csv) agreed on all 45,672,336 visible plane samples with the offline reference. The full BGRA images and 2,060 thumbnails at 96, 128, 256, 512 and 1,024 px matched the scalar path. Each output hash starts at zero and folds bytes in order using multiplication by 131 and unsigned 64-bit addition.
* **Limits.** This is a subset of intra IDR still pictures with a single layer, extent, tile and slice, square quadtree splits and DCT-II. The [public 666-byte example](https://raw.githubusercontent.com/strukturag/libheif/12a259a5882dd99d45ec5fc77e296a3b620d1e2e/fuzzing/data/corpus/vvc32.heif) still yields header information only. Extracting the elementary stream and decoding it independently gives a complete 32 × 32 8-bit 4:2:0 frame (1,536 bytes, SHA-256 `6a2b4853f177633de18e96c8121c469afd41378dfeac7b1a16874e98f59d4633`). Its slice uses adaptive loop filtering and dependent quantisation. Both are missing from the viewer. Multi-type partitioning, matrix-based prediction, adaptive loop filtering, enabled deblocking, inter pictures and general VVC sequences remain unsupported. The generated matrix cannot establish broad camera or encoder coverage.

The [20 alternating pairs per file](stage89-vvc-timing.csv) compare four inputs shared by both readers (8 or 10 bits, monochrome or 4:2:0). The Linux AMD64 replay used a single logical CPU per pair and rotated the assignments. Each row gives the geometric mean of the four per-file medians. Input loading, reference comparisons and hashing were outside the timers. The thumbnail path still reconstructs the primary picture. The expanded decoder took more time on these four simple pictures.

| Generated VVC, 1,280 × 768 | Elapsed time in ms |
| --- | ---: |
| Full view | 14.139 → 14.333 (+1.38%) |
| 96 px thumbnail | 12.534 → 13.209 (+5.38%) |
| 128 px thumbnail | 12.386 → 12.856 (+3.79%) |
| 256 px thumbnail | 12.684 → 13.480 (+6.28%) |
| 512 px thumbnail | 15.416 → 16.271 (+5.55%) |
| 1024 px thumbnail | 18.706 → 19.320 (+3.28%) |

## Camera colour and HDR

The [DNG reader](../src/dng.cpp) recognises ProfileGainTableMap and ProfileGainTableMap2 in compatible linear RGB images, including unsigned 8-bit and 16-bit tables and floating-point data. The [renderer](../src/raw.cpp) evaluates the weights in linear RIMM colour space with spatial and level interpolation. It applies the associated SDR tone curve where supported. Quick indexing skips the large optional tables. Malformed optional profiles can fall back to the calibrated rendering.

* **Profile validation.** The numerical tests use explicit double-precision sums over the eight corners of each gain cell, five table encodings in both byte orders and bad profiles. If a calibrated linear image has a positive exposure offset and a spatial gain table but no SDR tone curve, the renderer can estimate diffuse white from a sparse sensor grid. It preserves flat fields and black and white endpoints. An explicit curve has priority. The full image is developed from sensor samples.
* **Apple ProRAW and Samsung DNG.** Seven changed renderings come from the [camera inventory](stage89-sensors.csv) and one more iPhone 13 Pro image comes from the [capture replay](stage89-capture-replay.csv), identified by its hash prefix. The table reports mean absolute channel error on an 8-bit scale against each phone's own preview. The comparison averages non-overlapping full-resolution pixel regions to the thumbnail dimensions. A saved preview is a guide to the intended appearance. It cannot certify absolute colour accuracy.

| Profiled DNG | Inventory ID | Mean absolute error, 1.8.3 | Mean absolute error, 1.8.4 |
| --- | ---: | ---: | ---: |
| iPhone 12 Pro | 4264 | 32.24 | 5.91 |
| Galaxy S23 | 6697 | 23.22 | 21.46 |
| Galaxy S23 Ultra | 7104 | 69.32 | 17.18 |
| Galaxy S23+ | 7150 | 16.79 | 9.95 |
| iPhone 13 Pro | apple_iphone_13_pro | 24.49 | 21.94 |
| Apple ProRAW | 100039 | 23.59 | 2.16 |
| Apple ProRAW | 100040 | 38.28 | 2.09 |
| iPhone 13 Pro | capture-93890b589ac9 | 35.05 | 22.90 |

* The [33 additional comparisons](stage89-appearance.csv) include the eight pictures above, another S23 Ultra file with a native reduced thumbnail, and 24 Sigma X3F files. The CSV omits preview errors for different aspect ratios (difference over 0.05) and for the thumbnail made directly from the sensor. Both versions agree on the Sigma files and on the additional S23 Ultra DNG. The [K25 probe](../tools/stage60_kodak.py) rechecked all six [Kodak reference files](stage60-colour.json). These checks preserve the existing colour results on the tested inputs. Other camera modes, manufacturer-specific processing and absolute colour under different lighting still need independent reference captures.
* **HDR to SDR.** A [standalone C++ check](../tools/stage89_hdr.cpp) used a 33 × 33 × 33 RGB grid at each combination of 10 or 12 bits, BT.2020 or Display P3 primaries and PQ or HLG transfer. Of 862,488 channel values, 33 differed by one code from a direct high-precision calculation, with identical [error counts](stage89-hdr.csv) on both builds. The reference computes transfer, gamut conversion and the viewer's SDR roll-off without the decoder's interpolation tables. This is a numerical test, independent of monitor calibration.
* **Gain maps.** A [separate C++ test](../tools/stage89_gain.cpp) constructs all 256 gain values as known constant JPEG blocks, using XMP and ISO 21496-1 metadata. It checks full-sized and half-sized maps at six display headroom settings including SDR, verifies the unmodified SDR base and compares accelerated and scalar results. Across [983,040 pixel evaluations](stage89-gain.csv) the largest difference from a direct double-precision calculation was below 0.000000463 in linear RGB. Both versions had identical per-case errors.
* **ICC and JPEG XT.** A [native numerical comparison](../tools/stage89_profile.cpp) solved for linear sRGB using a forward D50 matrix and converted four 33³ input grids. The [largest channel error](stage89-profile.csv) was one 8-bit step across 143,748 pixels. Alpha was unchanged. For JPEG XT, 512 single-block images covered all 256 base levels with an additive residual and both straight and associated opacity at 128/255. Maximum linear error was below 0.00000015. The old and new readers produced the same error totals.
* The registered suites include [neutral HDR ramps](../tests/stage50_tests.cpp), [gain maps and alternate ICC primaries](../tests/stage60_tests.cpp), [gain-map rendering and fallback](../tests/stage61_tests.cpp) and [ICC intent and JPEG XT opacity](../tests/stage69_tests.cpp). These checks cover selected ISO gain maps, Ultra HDR, JPEG XT and SDR fallback cases. They do not establish support for every profile.

The [capture replay](stage89-capture-replay.csv) covers 292 distinct public files in 14 formats from Photography Blog and GitHub. Both native versions produced full sensor output and a 256 px thumbnail for every file. All unpacked sensor digests and thumbnails matched 1.8.3. The changed DNG full view matched the 1.8.4 scalar renderer. Sensor agreement alone does not establish the accuracy of a camera colour rendering.

The [older RAW collection](stage89-legacy.csv) supplied 846 available originals. Each decoded sensor plane matched its stored sample reference including the specified optical border exclusions. The other 154 sources were unavailable. These collections overlap.

The [sensor inventory](stage89-sensors.csv) covers all **530 records** (529 distinct inputs across 13 formats). All 256 px thumbnails and 523 full views agreed with 1.8.3. The seven changed mobile DNG renderings matched their [version-specific reference pairs](../tools/stage89_colour.py). The set includes 110 DNG records. Of the sensor hashes, 522 matched the stored 1.7.5 reference. The remaining eight files (seven DNGs and one PEF) had no prior sensor hash in that inventory. Their unpacked samples matched a freshly built 1.8.3. Rechecking local copies and compressed files made it possible to include these previously unavailable inputs.

The [original inventory](stage80-sensors.csv) identifies each file by length and SHA-256. The comparison combines local runs and a [230-record supplementary replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423774) using [native sensor and view probes](../tools/stage82_sensors.py). Previously retained shots were used when network access failed. The counts overlap the timed and public sets.

## Sensor and full-view timings

The [lossless JPEG reader](../src/raw_jpeg.cpp) can decode independent restart intervals concurrently for eligible predictor 1 and 7 data. A three-component loop handles interleaved samples. The tests include a short final interval and damaged restarts. The [JPEG thumbnail reader](../src/jpeg.cpp) combines sequential DC and AC prefix handling for eligible one-eighth decodes. Pixel equality is required for the speed changes.

### Sensor unpacking on AMD64

An additional run on Linux x86-64 (AMD EPYC 9V74) used the [same public inputs](stage80-camera-inputs.jsonl) and a Release build of the [native probe](../tools/stage49_camera.cpp). Each median covers [24 alternating pairs in two sets](stage89-sensor-latency.csv), after one warmup per version in each set. The timer starts with bytes in memory, excludes rendering and stops before writing samples. Each trial matched the stored sensor digest. The Nikon captures contain the JPEG XS marker sequence used by the high-efficiency reader.

| Camera sample | Sensor type | Unpack time, ms |
| --- | --- | ---: |
| retained-7738 | Nikon HE | 183.256 → 185.769 (+1.37%) |
| nikon_zr | Nikon HE | 193.183 → 192.010 (-0.61%) |
| nikon_zr_second | Nikon HE | 183.632 → 186.024 (+1.30%) |
| nikon_z50_ii | Nikon HE | 161.995 → 163.364 (+0.85%) |
| leica_m11 | DNG | 871.158 → 944.191 (+8.38%) |
| samsung_galaxy_s23_ultra | DNG | 369.052 → 150.268 (-59.28%) |
| apple_iphone_13_pro | DNG | 153.047 → 139.055 (-9.14%) |

These [full-view measurements](stage89-camera-comparison.csv) include colour rendering. For Apple ProRAW, 1.8.4 performs the additional spatial and tone processing described above. The isolated unpacking times and complete image times measure different workloads.

| Host | Galaxy S23 Ultra, ms | iPhone 12 Pro, ms | iPhone 13 Pro, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 414.55 → 271.06 (-34.61%) | 176.29 → 354.74 (+101.23%) | 177.24 → 315.87 (+78.21%) |
| Windows ARM64 | 424.84 → 217.75 (-48.74%) | 198.59 → 325.71 (+64.01%) | 157.16 → 246.43 (+56.80%) |
| macOS 15 arm64 | 647.27 → 344.15 (-46.83%) | 310.84 → 450.58 (+44.96%) | 268.76 → 387.45 (+44.16%) |
| macOS 26 arm64 | 998.99 → 306.24 (-69.35%) | 312.38 → 471.47 (+50.93%) | 268.68 → 331.16 (+23.25%) |

The Galaxy file is faster on all four systems. This addresses one of the two slowdowns called out in the [1.8.3 release notes](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.8.3). The D-Lux 7 thumbnail on macOS 15, the other cited case, improved by 5.47% in the paired run below. Absolute times from different virtual machines cannot be compared directly. The two ProRAW files take more time to render on all four systems, even though the iPhone 13 Pro sample unpacks faster in the isolated Linux test. Across the [49 RAW samples](stage89-camera-comparison.csv), the thumbnail time fell on every host. The full-view geometric mean rose 1.39% on Windows AMD64 and fell on the other three systems.

The Linux Leica M11 unpacking result varied between the two series. A [40-pair follow-up](stage89-leica-repeat.csv) alternated build order and pinned both trials of each pair to the same logical CPU, rotating through all five available CPUs. Its medians were 825.678 → 878.754 (+6.43%) ms. The regression persisted. All 80 sensor outputs had the same digest. The full viewer measurements for the same Leica file changed by −1.33% on Windows AMD64, +1.07% on Windows ARM64, +1.78% on macOS 15 and +7.12% on macOS 26.

### Five additional camera modes

| System | Z7 II 256 px, ms | Mavic 3 Pro 256 px, ms | D-Lux 7 256 px, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 3.695 → 3.732 (+1.02%) | 10.822 → 10.959 (+1.27%) | 11.373 → 11.341 (-0.27%) |
| Windows ARM64 | 4.687 → 4.598 (-1.90%) | 12.964 → 12.907 (-0.44%) | 16.025 → 16.105 (+0.50%) |
| macOS 15 arm64 | 3.418 → 3.473 (+1.59%) | 11.066 → 11.819 (+6.81%) | 15.242 → 14.408 (-5.47%) |
| macOS 26 arm64 | 2.888 → 2.669 (-7.57%) | 10.116 → 9.877 (-2.36%) | 9.653 → 9.351 (-3.14%) |

The [five camera cases from stage 88](stage89-new-cameras.csv) use four observations per version in alternating order, with the median reported. The [inputs](../tests/stage89-cameras.jsonl) are pinned by length and SHA-256. The checks cover the unpacked samples, full output against a scalar control and five thumbnail sizes on every system. The timing columns below give full development time for the two builds in milliseconds. Both versions use the full sensor here.

| System | Leica D-Lux 7 | Nikon Z7 II | DJI Mavic 3 Pro | Canon EOS R50 | Hasselblad X1D-50c |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 68.30 → 69.48 (+1.72%) | 343.84 → 339.00 (-1.41%) | 1196.43 → 1215.21 (+1.57%) | 176.66 → 169.05 (-4.31%) | 247.00 → 247.08 (+0.03%) |
| Windows ARM64 | 73.50 → 71.56 (-2.64%) | 336.42 → 336.70 (+0.09%) | 1024.99 → 1048.64 (+2.31%) | 162.11 → 161.54 (-0.35%) | 283.29 → 281.18 (-0.75%) |
| macOS 15 arm64 | 122.49 → 129.81 (+5.98%) | 655.86 → 680.19 (+3.71%) | 1293.20 → 1369.90 (+5.93%) | 286.21 → 263.24 (-8.03%) | 354.76 → 333.91 (-5.88%) |
| macOS 26 arm64 | 92.46 → 110.51 (+19.53%) | 585.17 → 600.78 (+2.67%) | 1147.48 → 1241.79 (+8.22%) | 226.54 → 226.39 (-0.07%) | 319.46 → 346.54 (+8.47%) |

## Pixel comparisons

| Kind | Inputs | First image | Five sizes | Cycles | Frames | Matches 1.8.3 | Matches scalar |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| AVIF | 100 | 100 | 100 | 9 | 124 | 100 | 100 |
| HEIC | 187 | 181 | 182 | 21 | 632 | 187 | 187 |
| JXL | 100 | 91 | 91 | 8 | 176 | 100 | 100 |

The [native replay](../tools/stage87_pixels.cpp) reads [public inputs](../tests/compatibility_corpus.jsonl) pinned by SHA-256. Each [output digest](stage89-pixels.csv) covers the first image, five thumbnail sizes from 96 through 1,024 px, and the first cycle with frame durations for recognised sequences. Equal refusals count as matches. A first image can include a partial result or poster. The table separates completed cycles from first images.

The [four comparison jobs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423469) matched 1.8.3 and the scalar control for all 387 files, including unchanged refusals. Of these files, 372 yielded a first image, 373 produced all five thumbnail sizes and 38 completed a full cycle (932 frames). One HEIC produced thumbnails only. Five other HEIC/HEIF files and nine JPEG XL files remain unreadable in this set.

The [AVC plane writer](../tools/stage78_planes.cpp) matched every decoded Y, Cb and Cr byte of [264 synthetic sequences](stage89-avc.csv), 1,328 pictures in total. Independent test tools generated the bitstreams and reference output outside the product. Two entropy modes, two deblocking settings, one and two slices, four sizes, two patterns and four quantisers account for 256 five-picture runs. Eight additional runs covered 720p through 3,840 × 2,160, up to twelve slices and a cropped 1,918 × 1,076 frame. The encoder used one reference, weighted P prediction, no B pictures and 8×8 coding enabled for CAVLC. Native [test vectors](../tests/stage87_avc.inc) retain short cases with explicit weights.

The [JPEG probe](../tools/stage86_jpeg.cpp) compared [200 full images](stage89-full.csv), including one partially recovered image, and [five thumbnail sizes](stage89-jpeg.csv) for each file. Geometry, recovery status and the BGRA output matched 1.8.3 and the scalar control.

## Regression

| System | Passed / registered |
| --- | ---: |
| [Windows x64 (AMD64)](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423496) | 240 / 240 |
| [Windows ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423496) | 240 / 240 |
| [macOS 15 arm64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423502) | 236 / 236 |
| [Linux x64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423496) | 234 / 234 |
| [Linux ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423496) | 234 / 234 |
| [macOS 26 arm64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423905) | 236 / 236 |

**1,420 test executions**, with zero failures or skips. The count includes platform repeats. The [instrumented runs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423485) passed another 21 cases on each Linux architecture with AddressSanitizer and UndefinedBehaviorSanitizer. The Windows jobs exercise the diagnostic UI, CPV-3, 21 HEIF sequences, AV1 references, alpha and thumbnail sizes.

* [Public compatibility](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423547) matched 2,410 of 2,736 records directly. A [second pass](stage89-public-rechecks.csv) recovered 241 verified originals. The 2,651 matched outcomes include expected refusals and partial images. 85 RAW inputs remained unavailable and are excluded from the pass count.
* [Animation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423756). Each of the four Windows and macOS test systems verified 681 GIF, 651 WebP and 532 APNG files, 112,439 frames per host and five thumbnail sizes. The [Windows verification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423842) and both Apple jobs also cover the focused image and crop cases. [Per-host totals and controls](stage89-systems.json).
* [Vectors and other codecs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423687). All 1,443 indexed cases and 111 SVGA cases matched. The [78 negative controls](stage89-research.csv) for Rive, SAI, VVC, ECW and MrSID remain unsupported. Both versions declined them.
* [Camera comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423538). The [49 timed originals](stage89-camera-comparison.csv) were verified on all four hosts. The [additional set](stage89-additional.csv) contains 57 other files with matching images and thumbnails in the comparison builds and the scalar control.

The [technical image replay](stage89-planes.csv) covered 1,444 inputs, including 106 ND2 files. The decoder rendered all indexed planes on 1,226 inputs. Among the others, 26 had no pixel data and 192 did not render. These outcomes are unchanged. The 30,531 rendered planes and their full-size and scaled fingerprints matched the stored [1.8.3 run](stage88-planes.csv). The [separate stream replay](stage89-stream.csv) matched the [prior records](stage88-stream.csv) on 1,443 inputs. This includes 105 GeoTIFFs also compared against a freshly built 1.8.3.

## Photo and thumbnail timings

| Host | Large JPEG decode, ms | Large JPEG 256 px, ms | RAW image, ms | RAW 256 px, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 202.128 → 202.651 (+0.26%) | 39.470 → 37.045 (-6.14%) | 157.666 → 159.859 (+1.39%) | 10.422 → 9.898 (-5.03%) |
| Windows ARM64 | 175.096 → 174.548 (-0.31%) | 30.073 → 28.959 (-3.70%) | 159.074 → 157.174 (-1.19%) | 13.257 → 12.585 (-5.07%) |
| macOS 15 arm64 | 130.129 → 133.487 (+2.58%) | 43.467 → 39.780 (-8.48%) | 229.676 → 221.625 (-3.51%) | 13.349 → 11.713 (-12.26%) |
| macOS 26 arm64 | 146.714 → 149.684 (+2.02%) | 46.083 → 41.620 (-9.68%) | 242.400 → 213.930 (-11.75%) | 11.979 → 10.726 (-10.46%) |

The table uses geometric means of per-file timings. The camera comparison averages two observations per version before aggregation. JPEG decoding here starts with compressed bytes in memory, whereas the first-display test starts with the file. RAW image timing covers 49 full views. The thumbnail column can include the camera's own embedded preview.

### First display with public originals

The [Apple replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423771) used separate processes for every request. Timing starts inside the [native helper](../tools/stage72_open.cpp) just before the viewer opens the file and ends when it has selected the first image. This includes reads and decoding. Process startup, hashing and display refresh are excluded. The OS file cache was left intact. Dimensions, the preview flag and a digest over all pixel bytes must match in both versions on the same host.

The [selection script](../tools/stage72_original.py) took the ten largest eligible files by byte length for each of six formats from the compatibility list. It timed eight alternating pairs per file. The second panel uses 100 JPEG, 100 PNG and 100 WebP originals from the existing holdout, with four alternating pairs per file. Both panels were fixed before timing. Rows show geometric means of file medians. A preview counts as a first image only. Downloads that failed digest or size verification cannot contribute to timings. [File-level comparisons](stage89-open.csv) identify each input and its outcome.

The two panels contain 360 distinct files. On both systems 358 opened with matching full-frame fingerprints, with no initial previews. The other two have expected partial results in the [compatibility updates](../tests/compatibility_updates.json). Both versions returned a partial image for tiger_3layer_3res_layer1.png and lossless_color_transform.webp, so both files are excluded from the timings. The WebP is three bytes shorter than the length recorded in its RIFF header.

| Apple host | Panel | File type | Timed / selected | Initial previews | First display, ms | Faster |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| 15.8.3 | large | JPG | 10/10 | 0 | 124.427 → 121.773 (-2.13%) | 5 |
| 15.8.3 | large | PNG | 9/10 | 0 | 10.936 → 11.047 (+1.02%) | 5 |
| 15.8.3 | large | WEBP | 9/10 | 0 | 8.837 → 8.639 (-2.24%) | 6 |
| 15.8.3 | large | HEIC | 10/10 | 0 | 711.822 → 723.407 (+1.63%) | 4 |
| 15.8.3 | large | AVIF | 10/10 | 0 | 292.945 → 288.539 (-1.50%) | 6 |
| 15.8.3 | large | JXL | 10/10 | 0 | 177.848 → 180.706 (+1.61%) | 3 |
| 15.8.3 | large | ALL | 58/60 | 0 | 94.248 → 93.990 (-0.27%) | 29 |
| 15.8.3 | original | JPEG | 100/100 | 0 | 3.899 → 3.913 (+0.37%) | 47 |
| 15.8.3 | original | PNG | 100/100 | 0 | 1.916 → 1.892 (-1.27%) | 50 |
| 15.8.3 | original | WEBP | 100/100 | 0 | 4.871 → 4.894 (+0.47%) | 45 |
| 15.8.3 | original | ALL | 300/300 | 0 | 3.314 → 3.309 (-0.15%) | 142 |
| 26.7.3 | large | JPG | 10/10 | 0 | 154.361 → 153.729 (-0.41%) | 6 |
| 26.7.3 | large | PNG | 9/10 | 0 | 12.721 → 12.615 (-0.83%) | 4 |
| 26.7.3 | large | WEBP | 9/10 | 0 | 10.832 → 11.322 (+4.53%) | 3 |
| 26.7.3 | large | HEIC | 10/10 | 0 | 779.228 → 774.667 (-0.59%) | 5 |
| 26.7.3 | large | AVIF | 10/10 | 0 | 319.518 → 323.197 (+1.15%) | 4 |
| 26.7.3 | large | JXL | 10/10 | 0 | 224.533 → 224.078 (-0.20%) | 3 |
| 26.7.3 | large | ALL | 58/60 | 0 | 110.930 → 111.539 (+0.55%) | 25 |
| 26.7.3 | original | JPEG | 100/100 | 0 | 5.344 → 5.373 (+0.54%) | 49 |
| 26.7.3 | original | PNG | 100/100 | 0 | 2.226 → 2.132 (-4.21%) | 65 |
| 26.7.3 | original | WEBP | 100/100 | 0 | 6.100 → 5.930 (-2.78%) | 52 |
| 26.7.3 | original | ALL | 300/300 | 0 | 4.171 → 4.080 (-2.17%) | 166 |

| Apple host | 100 JPEGs, ms | Faster files | 10 large JPEGs, ms | Faster large files |
| --- | ---: | ---: | ---: | ---: |
| macOS 26 | 5.344 → 5.373 (+0.54%) | 49/100 | 154.361 → 153.729 (-0.41%) | 6/10 |
| macOS 15 | 3.899 → 3.913 (+0.37%) | 47/100 | 124.427 → 121.773 (-2.13%) | 5/10 |

### Large JPEG and PNG buffers

The [four-host comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423759) uses the same 20 large JPEG and PNG originals. The [native probe](../tools/stage84_photos.cpp) decodes bytes in memory, checks the full image and separately measures a 256 px thumbnail from the source bytes. The time excludes disk I/O, process startup and fingerprinting. Results are geometric means of per-file medians from eight alternating pairs per input. Complete inputs must agree in both versions and with the scalar control on all four hosts. Cases with no complete result in either build are excluded. See the [measurements and pixel fingerprints](stage89-photo-codecs.csv). These are separate tests from first display.

| Host | Format | Complete | Decode, ms | 256 px thumbnail, ms |
| --- | --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | JPG | 10/10 | 202.128 → 202.651 (+0.26%) | 39.470 → 37.045 (-6.14%) |
| Windows x64 (AMD64) | PNG | 9/10 | 13.288 → 13.181 (-0.80%) | 13.439 → 13.464 (+0.18%) |
| Windows ARM64 | JPG | 10/10 | 175.096 → 174.548 (-0.31%) | 30.073 → 28.959 (-3.70%) |
| Windows ARM64 | PNG | 9/10 | 12.401 → 12.345 (-0.45%) | 11.710 → 11.728 (+0.15%) |
| macOS 15 arm64 | JPG | 10/10 | 130.129 → 133.487 (+2.58%) | 43.467 → 39.780 (-8.48%) |
| macOS 15 arm64 | PNG | 9/10 | 11.449 → 11.818 (+3.22%) | 11.788 → 11.430 (-3.04%) |
| macOS 26 arm64 | JPG | 10/10 | 146.714 → 149.684 (+2.02%) | 46.083 → 41.620 (-9.68%) |
| macOS 26 arm64 | PNG | 9/10 | 13.222 → 12.730 (-3.72%) | 12.749 → 12.859 (+0.86%) |

## Long sessions and folder navigation

The [native session test](../tests/stage85_tests.cpp) alternated 5,000 full opens and 5,000 thumbnails of JPEG, GIF, PNG and BMP images with 100 invalid requests. It compared dimensions and pixels across five thumbnail sizes. The [folder test](../tools/stage85_folder.cpp) created 10,000 supported names, 1,000 unrelated files and 100 directories with image suffixes. It checked both neighbours in both directions, wraparound, insertion and renaming.

The [navigation job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423797) ran 1.8.3, 1.8.4, 1.8.4, 1.8.3 on each runner. The paired columns give the medians of two first selections and 80 subsequent selections per version. The longer 1.8.4 session adds 10,000 selections after the initial 41. Times include selecting the next two paths. They exclude image loading. [Measurements](stage89-folders.json)

| Host | First selection, ms | Subsequent selections, ms | 1.8.4 long session median / p95, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 6.05475 → 3.70050 | 0.00060 → 0.00060 | 0.00050 / 0.00060 |
| Windows ARM64 | 5.17160 → 5.12570 | 0.00110 → 0.00100 | 0.00080 / 0.00090 |
| macOS 15 arm64 | 20.15540 → 21.16555 | 0.04767 → 0.02900 | 0.04221 / 0.05513 |
| macOS 26 arm64 | 28.35380 → 22.44470 | 0.04010 → 0.02371 | 0.02483 / 0.05204 |

On Apple silicon the viewer keeps one directory list for at most five seconds with a limit of 32,768 filenames and 1 MiB of name bytes. The first lookup still enumerates the directory. A file system event, directory identity change or expiry invalidates the list. Oversize or unwatched directories use the original bounded scan. The viewer avoids caching folders containing supported symbolic links.

The [follow-up job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423455) repeated the same test on fresh workers, alternating the builds in four ABBA sets. The [eight timings per build](stage89-navigation.csv) gave first-selection medians of 4.852 → 4.841 (-0.22%) ms on Windows ARM64 and 18.055 → 17.751 (-1.68%) ms on macOS 26. The initial observation remains in the table above. The folder probe and navigation code were unchanged.

## JPEG XL, WebP and thumbnail controls

### WebP and JPEG XL

The lossless WebP decoder reuses signed colour coefficients across each block. It can process independent scanlines in parallel. On ARM64 it uses NEON for the green additions and for saturating JPEG XL modular channels to bytes. For compatible integer JPEG XL planes the viewer computes the final transfer value once per possible code. Matrix ICC, HDR and associated-alpha processing still follow their own paths.

The [C++ probe](../tools/stage83_transforms.cpp) uses three deterministic 1,603 × 1,001 inputs. The first two measure decoding a VP8L payload with two colour transforms and a modular JPEG XL codestream. The last one isolates conversion from decoded 12-bit planes. It excludes entropy decoding. Each comparison uses the same input and complete output digest for 32 alternating pairs after two warm-ups. The table gives the median on each system. The [raw measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423770) and [digests](stage89-transforms.csv) are independent of CPV-2.

| Host | VP8L, ms | Modular JPEG XL, ms | 12-bit JPEG XL colour only, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 5.986 → 6.005 (+0.31%) | 6.331 → 6.338 (+0.12%) | 4.775 → 4.714 (-1.28%) |
| Windows ARM64 | 2.481 → 2.470 (-0.44%) | 3.967 → 3.776 (-4.81%) | 3.220 → 3.224 (+0.12%) |
| macOS 15 arm64 | 2.108 → 2.128 (+0.96%) | 2.497 → 2.311 (-7.47%) | 2.435 → 2.579 (+5.92%) |
| macOS 26 arm64 | 2.207 → 2.130 (-3.49%) | 2.957 → 2.911 (-1.56%) | 3.278 → 3.514 (+7.20%) |

### Thumbnail reduction in isolation

The [area probe](../tools/stage87_area.cpp) measures resizing an already decoded BGRA buffer. The first two inputs reduce 1,602 × 1,002 pixels to 801 × 501. The other two start at 1,501 × 999 with a 961 px long edge. Each pair covers opaque and varying alpha. Timing excludes input construction, hashing and file I/O. Each cell shows the two medians in ms over [32 alternating pairs](stage89-area.csv). The workers verify the input and full output digest, dimensions and transparency. These times exclude Quick Look and Explorer overhead.

| Host | Half size, opaque | Half size, alpha | Fractional, opaque | Fractional, alpha |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 3.777 → 3.789 (+0.32%) | 3.820 → 3.803 (-0.45%) | 4.694 → 4.694 (-0.01%) | 12.421 → 11.796 (-5.03%) |
| Windows ARM64 | 0.611 → 0.591 (-3.15%) | 0.718 → 0.679 (-5.38%) | 2.663 → 2.648 (-0.58%) | 3.630 → 3.671 (+1.14%) |
| macOS 15 arm64 | 0.307 → 0.299 (-2.54%) | 0.297 → 0.292 (-1.73%) | 1.357 → 1.162 (-14.37%) | 1.466 → 1.463 (-0.22%) |
| macOS 26 arm64 | 0.227 → 0.223 (-1.86%) | 0.572 → 0.621 (+8.49%) | 3.135 → 2.723 (-13.15%) | 2.087 → 2.754 (+31.97%) |

### JPEG XL on 100 public files

A [separate run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423753) on macOS 26.7.3 then used all 100 public JPEG XL inputs. The [native probe](../tools/stage87_jxl.cpp) starts with bytes in memory and measures the first decoded image and a separate 256 px thumbnail in the same process. Animation timing is excluded. Each process checks dimensions and full pixel fingerprints against a scalar decode. This excludes disk access, screen updates and fingerprinting. Each input contributes eight alternating pairs, with a fresh process for each build in each pair. The 9 unchanged refusals are excluded from the timings and retained in the [file-level results](stage89-mac-jxl.csv).

The table uses the geometric mean of per-file medians. A faster count compares medians for the same file. The last two rows partition the first row.

| Selection | Files timed | First image, ms | Faster | 256 px, ms | Faster |
| --- | ---: | ---: | ---: | ---: | ---: |
| All accepted inputs | 91 | 14.591 → 15.033 (+3.03%) | 35 | 11.228 → 11.483 (+2.27%) | 44 |
| Ten largest from the first-display test | 10 | 210.833 → 208.167 (-1.26%) | 6 | 164.020 → 164.426 (+0.25%) | 6 |
| Other accepted inputs | 81 | 10.493 → 10.868 (+3.57%) | 29 | 8.063 → 8.267 (+2.53%) | 38 |

## CPV-2

| Host | CPU reported by worker | Photo score | Thumbnail score | Animation score | Overall score | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V45 96-Core Processor | 31274.3 → 32040.7 (+2.45%) | 52651.0 → 50259.3 (-4.54%) | 209303.2 → 213072.3 (+1.80%) | 39842.2 → 40491.9 (+1.63%) | 538.1 → 538.1 (-0.00%) |
| Windows ARM64 | Cobalt 100 | 28673.5 → 29155.8 (+1.68%) | 41098.2 → 41278.3 (+0.44%) | 197599.2 → 201433.4 (+1.94%) | 36051.1 → 36622.8 (+1.59%) | 545.1 → 543.4 (-0.33%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 36249.3 → 36389.4 (+0.39%) | 52037.4 → 46315.9 (-11.00%) | 158126.5 → 161062.8 (+1.86%) | 43530.4 → 43141.9 (-0.89%) | 811.1 → 811.1 (-0.01%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 43107.1 → 36466.1 (-15.41%) | 44804.7 → 44760.6 (-0.10%) | 206797.8 → 208485.1 (+0.82%) | 50514.4 → 44309.3 (-12.28%) | 902.5 → 904.0 (+0.16%) |

The [observed scores](stage89-scores.csv) average two runs per version in ABBA order. The [28 individual workloads](stage89-performance.csv) include GPix/s, mean median and mean p95 times. The scalar run checks dispatch separately. CPV-2 remains the default, with CPV-3 optional. No benchmark definition, scoring rule or instruction label changed.

### Independent Apple silicon measurements

A [second set of workers](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423798) ran unchanged CPV-2 in ABBA then BAAB order. The table averages [four observations of each version](stage89-apple-repeat.csv). Both the release and independent runs are shown to expose host variability.

| System | Photo score | Thumbnail score | Animation score | Overall score |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | 36042 → 39473 (+9.52%) | 54141 → 56630 (+4.60%) | 185782 → 198567 (+6.88%) | 44219 → 48060 (+8.69%) |
| macOS 26 arm64 | 47499 → 40549 (-14.63%) | 50890 → 53986 (+6.08%) | 204251 → 211054 (+3.33%) | 55264 → 49174 (-11.02%) |

The same workers then alternated individual decodes and checked identical output on every run. These are [32 pairs per case](stage89-apple-pairs.csv), in milliseconds. The last column is the geometric mean across ten per-format medians.

| System | JPEG XL 12 MP lossy | JPEG XL 24 MP lossless | JPEG XL thumbnail | Ten thumbnails |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | 18.231 → 18.536 (+1.67%) | 23.266 → 22.939 (-1.40%) | 18.464 → 18.170 (-1.59%) | 10.827 → 10.187 (-5.91%) |
| macOS 26 arm64 | 19.005 → 18.859 (-0.77%) | 18.050 → 18.059 (+0.05%) | 23.026 → 22.013 (-4.40%) | 11.914 → 11.898 (-0.13%) |

### Paired Apple measurements

The full CPV-2 photo scores fell on two different macOS 26 workers. To investigate, [two further workers](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53274756855) alternated versions for each of the [28 workloads](stage89-apple-workloads.csv). Each input was generated before timing. The two persistent processes executed one at a time. Two warmups were followed by eight blocks in AB, BA, BA, AB order. All 1,792 measured pairs agreed on output digests. Overlapping cases also matched the earlier probes. The following numbers give the geometric mean of per-input median times in milliseconds. They describe individual operations. CPV-2 overall uses the original suite scoring and run order.

| Host | 15 photos | 10 thumbnails | 3 animations |
| --- | ---: | ---: | ---: |
| macOS 15 arm64 | 43.193 → 42.889 (-0.71%) | 12.522 → 12.334 (-1.51%) | 5.583 → 5.810 (+4.07%) |
| macOS 26 arm64 | 24.520 → 24.726 (+0.84%) | 9.418 → 9.297 (-1.28%) | 3.957 → 3.875 (-2.06%) |

Both full benchmark series on macOS 26 show a lower overall score, driven by the photo section. The public file replay on that OS measured 2.17% less time to open the 300-file panel and 0.55% more for the 58 complete large images. The two full series on macOS 15 moved in opposite directions. These results do not establish a uniform speedup. The complete benchmark, individual decode timings and application results measure different workloads.

## Viewer launch and focused timing

The [launch test](../tools/stage25_startup.py) opens the same generated 1920 × 1080 BMP in a fresh viewer process each time. Each job records the first launch of 1.8.3 and 1.8.4, then alternates them in five blocks of old, new, new, old. Windows measures the time to the window title containing the file name. The macOS measurement includes the full application self-test and exit. These are different operations. Compare versions only within a row. The first invocation can benefit from filesystem caching and is a single observation. [All launches](stage89-startup.json) are in milliseconds.

| Host | First, ms | Subsequent median, ms | Subsequent maximum, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 56.09 → 52.79 (-5.88%) | 52.03 → 48.17 (-7.42%) | 57.21 → 57.48 (+0.48%) |
| Windows ARM64 | 65.42 → 58.58 (-10.45%) | 55.52 → 54.88 (-1.15%) | 58.13 → 57.59 (-0.92%) |
| macOS 15 arm64 | 682.42 → 442.87 (-35.10%) | 214.69 → 186.95 (-12.92%) | 259.98 → 240.72 (-7.41%) |
| macOS 26 arm64 | 690.17 → 445.67 (-35.43%) | 551.08 → 370.55 (-32.76%) | 836.91 → 860.29 (+2.79%) |

The [focused decoder test](../tests/stage33_focus.cpp) ran twice per build. Each entry is the mean of the two process medians in milliseconds. Each workload produced one fingerprint across versions and architectures. [Inputs and fingerprints](stage89-repeat.json) accompany the table.

| Host | PNG thumbnail | HEIC thumbnail | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 33.544 → 33.627 (+0.25%) | 67.580 → 66.562 (-1.51%) | 1.331 → 1.364 (+2.47%) | 6.150 → 6.133 (-0.27%) | 16.262 → 16.129 (-0.81%) |
| Windows ARM64 | 61.693 → 62.555 (+1.40%) | 102.105 → 102.672 (+0.56%) | 1.566 → 1.553 (-0.83%) | 5.530 → 5.502 (-0.50%) | 22.893 → 22.879 (-0.06%) |
| macOS 15 arm64 | 36.252 → 40.081 (+10.56%) | 66.851 → 84.469 (+26.35%) | 1.171 → 1.637 (+39.74%) | 9.097 → 11.358 (+24.85%) | 23.404 → 22.583 (-3.51%) |
| macOS 26 arm64 | 36.688 → 33.738 (-8.04%) | 56.526 → 61.735 (+9.22%) | 1.022 → 1.008 (-1.39%) | 4.520 → 4.233 (-6.35%) | 22.562 → 21.512 (-4.65%) |

## Animation timing

The [72-file test](stage89-real-motion.json) covers 24 public originals of each type. Each file used eight paired observations. Loop times exclude presentation sleeps. The separate [interleaved measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423715) cover [32 pairs](stage89-interleave.json) per workload on the same host.

| Host and input | Frames | Thumbnail, ms | First frame, ms | Loop, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 GIF | 1233 | 0.425 → 0.411 (-3.25%) | 3.466 → 3.455 (-0.33%) | 8.403 → 8.768 (+4.34%) |
| Windows AMD64 WEBP | 1267 | 6.553 → 6.631 (+1.19%) | 21.150 → 21.043 (-0.50%) | 90.121 → 90.512 (+0.43%) |
| Windows AMD64 APNG | 1692 | 0.641 → 0.645 (+0.68%) | 39.114 → 39.298 (+0.47%) | 39.767 → 39.950 (+0.46%) |
| Windows AMD64 ALL | 4192 | 1.213 → 1.207 (-0.48%) | 14.207 → 14.189 (-0.12%) | 31.112 → 31.650 (+1.73%) |
| Windows ARM64 GIF | 1233 | 0.492 → 0.488 (-1.01%) | 2.984 → 2.994 (+0.35%) | 5.460 → 5.504 (+0.80%) |
| Windows ARM64 WEBP | 1267 | 5.165 → 5.107 (-1.13%) | 13.731 → 13.633 (-0.71%) | 50.808 → 50.494 (-0.62%) |
| Windows ARM64 APNG | 1692 | 0.885 → 0.861 (-2.75%) | 43.260 → 43.102 (-0.36%) | 44.083 → 43.931 (-0.35%) |
| Windows ARM64 ALL | 4192 | 1.311 → 1.289 (-1.63%) | 12.102 → 12.073 (-0.24%) | 23.040 → 23.027 (-0.06%) |
| macOS 15 GIF | 1233 | 0.251 → 0.257 (+2.26%) | 1.677 → 1.664 (-0.78%) | 4.627 → 4.597 (-0.63%) |
| macOS 15 WEBP | 1267 | 3.146 → 3.205 (+1.89%) | 10.873 → 10.944 (+0.65%) | 50.101 → 50.426 (+0.65%) |
| macOS 15 APNG | 1692 | 0.628 → 0.593 (-5.47%) | 36.058 → 36.163 (+0.29%) | 36.572 → 36.684 (+0.31%) |
| macOS 15 ALL | 4192 | 0.792 → 0.788 (-0.51%) | 8.696 → 8.700 (+0.05%) | 20.390 → 20.412 (+0.11%) |
| macOS 26 GIF | 1233 | 0.230 → 0.234 (+1.42%) | 1.180 → 1.204 (+2.03%) | 4.307 → 4.335 (+0.65%) |
| macOS 26 WEBP | 1267 | 2.655 → 2.658 (+0.10%) | 10.734 → 10.399 (-3.12%) | 47.419 → 47.575 (+0.33%) |
| macOS 26 APNG | 1692 | 0.647 → 0.628 (-2.89%) | 42.483 → 42.089 (-0.93%) | 43.172 → 42.734 (-1.01%) |
| macOS 26 ALL | 4192 | 0.734 → 0.731 (-0.47%) | 8.133 → 8.076 (-0.70%) | 20.660 → 20.656 (-0.02%) |

| Host and input | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| Windows AMD64 GIF | 1.492 → 1.340 (-10.16%) | 1.580 → 1.406 (-10.97%) | 32 |
| Windows AMD64 WebP | 7.474 → 7.128 (-4.63%) | 9.215 → 12.032 (+30.57%) | 18 |
| Windows AMD64 APNG | 16.736 → 16.595 (-0.85%) | 20.713 → 18.872 (-8.89%) | 22 |
| Windows ARM64 GIF | 1.501 → 1.491 (-0.67%) | 1.598 → 1.559 (-2.48%) | 12 |
| Windows ARM64 WebP | 5.569 → 5.556 (-0.24%) | 6.425 → 6.367 (-0.91%) | 21 |
| Windows ARM64 APNG | 22.823 → 22.822 (-0.01%) | 28.945 → 25.397 (-12.26%) | 18 |

## Apple file provider and viewer on original files

The [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423502) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423905) jobs launched a fresh native helper for each input, build and trial in balanced order. The [probe](../tools/stage76_mac.cpp) calls the same file provider as the Quick Look extension. It times 256 px, an immediate repeat, then 96, 128, 512 and 1,024 px. File reads are included. The operating system file cache was not flushed. Finder, extension start-up and physical scanout are outside these numbers. Each animation then goes through the viewer with native row packing. Timing includes preparing and advancing one entire loop, excluding scheduled sleeps and verification. All six thumbnails and every displayed frame and delay contribute to the digest.

The [input selector](../tools/stage76_mac.py) checks lengths and SHA-256 on the 40 public inputs. The table uses geometric means of four-trial per-file medians in ms. The p95 column pools all first requests in the row. Peak resident memory in MiB covers the entire process for that file. [Per-file results](stage89-provider.json) include all timed sizes.

| Host | Public files | First 256 px, ms | First p95, ms | Repeat, ms | First frame, ms | Loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 8 HEIC | 60.085 → 59.237 (-1.4%) | 1431.942 → 1199.901 (-16.2%) | 23.854 → 23.367 (-2.0%) | — | — | 122.2 → 125.2 (+2.5%) |
| macOS 15 | 8 JPEG XL | 169.662 → 171.293 (+1.0%) | 446.897 → 580.295 (+29.8%) | 0.256 → 0.278 (+8.5%) | — | — | 73.8 → 73.6 (-0.2%) |
| macOS 15 | 12 WebP | 2.429 → 2.422 (-0.3%) | 7.963 → 4.847 (-39.1%) | 0.088 → 0.087 (-0.9%) | 8.255 → 8.093 (-2.0%) | 48.547 → 47.445 (-2.3%) | 25.9 → 25.5 (-1.3%) |
| macOS 15 | 12 APNG | 0.692 → 0.695 (+0.4%) | 1.099 → 0.872 (-20.7%) | 0.031 → 0.031 (+1.0%) | 33.727 → 33.691 (-0.1%) | 34.185 → 34.147 (-0.1%) | 20.5 → 20.4 (-0.2%) |
| macOS 26 | 8 HEIC | 61.448 → 63.074 (+2.6%) | 1093.279 → 1045.734 (-4.3%) | 24.775 → 24.535 (-1.0%) | — | — | 102.5 → 102.8 (+0.3%) |
| macOS 26 | 8 JPEG XL | 190.492 → 193.393 (+1.5%) | 603.421 → 564.949 (-6.4%) | 0.303 → 0.296 (-2.4%) | — | — | 70.3 → 70.1 (-0.3%) |
| macOS 26 | 12 WebP | 2.545 → 2.443 (-4.0%) | 5.437 → 5.077 (-6.6%) | 0.098 → 0.094 (-4.2%) | 7.573 → 7.244 (-4.4%) | 38.719 → 39.789 (+2.8%) | 23.0 → 23.1 (+0.6%) |
| macOS 26 | 12 APNG | 0.855 → 0.876 (+2.4%) | 2.028 → 1.343 (-33.8%) | 0.044 → 0.049 (+9.4%) | 39.745 → 41.242 (+3.8%) | 40.464 → 41.963 (+3.7%) | 21.5 → 21.5 (-0.1%) |

### Fixed inputs in the same file provider

The four CPV-2 inputs were generated in a separate process and used as files in the same test. A new helper was launched for each trial. Values are medians.

| Host | Input | First 256 px, ms | Immediate repeat, ms | Whole loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | HEIC | 98.638 → 100.427 (+1.8%) | 0.184 → 0.135 (-26.3%) | — | 113.1 → 112.8 (-0.3%) |
| macOS 15 | JPEG XL | 22.482 → 23.670 (+5.3%) | 0.144 → 0.130 (-9.9%) | — | 60.4 → 59.0 (-2.2%) |
| macOS 15 | WebP | 3.780 → 3.749 (-0.8%) | 2.152 → 1.497 (-30.5%) | 4.050 → 4.032 (-0.5%) | 57.4 → 57.5 (+0.1%) |
| macOS 15 | APNG | 4.486 → 5.688 (+26.8%) | 0.118 → 0.169 (+42.6%) | 18.576 → 20.406 (+9.9%) | 40.7 → 40.7 (+0.0%) |
| macOS 26 | HEIC | 74.370 → 75.087 (+1.0%) | 0.114 → 0.165 (+45.4%) | — | 57.1 → 57.2 (+0.2%) |
| macOS 26 | JPEG XL | 18.629 → 22.911 (+23.0%) | 0.147 → 0.166 (+12.8%) | — | 29.6 → 29.6 (+0.2%) |
| macOS 26 | WebP | 4.037 → 3.528 (-12.6%) | 2.413 → 1.938 (-19.7%) | 3.627 → 4.081 (+12.5%) | 58.4 → 58.3 (-0.1%) |
| macOS 26 | APNG | 4.697 → 4.815 (+2.5%) | 0.085 → 0.094 (+10.0%) | 19.560 → 18.334 (-6.3%) | 41.0 → 40.9 (-0.2%) |

### Isolated first request

The [fresh-process test](../tools/stage78_first.py) made one 256 px request in each new [native worker](../tools/stage78_first.cpp). Timing begins inside the process before opening the file. It excludes executable launch, Finder scheduling and display. Each version ran eight times per file in balanced order. The result includes file access and decoding, with no previous thumbnails in the process. The operating system may have cached file bytes. The two versions agreed on the dimensions, alpha and pixel digest of every pair. The [same test](../tools/stage78_first.py) compared eight cached sizes with fresh stream decodes byte for byte. See the [per-file measurements](stage89-first.json).

The figures use the geometric mean of per-file medians. The 95th percentile pools all observations in each row. This set contains HEIC, JPEG XL, animated WebP and APNG.

| System and input | Files | First request, ms | p95, ms | Faster file medians |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 HEIC | 8 | 61.266 → 59.115 (-3.51%) | 1124.991 → 929.141 (-17.41%) | 4 |
| macOS 15 JXL | 8 | 159.534 → 162.206 (+1.67%) | 521.815 → 479.719 (-8.07%) | 2 |
| macOS 15 WEBP | 12 | 2.242 → 2.298 (+2.50%) | 4.995 → 6.360 (+27.32%) | 5 |
| macOS 15 APNG | 12 | 0.685 → 0.680 (-0.86%) | 0.979 → 1.004 (+2.59%) | 7 |
| macOS 15 ALL | 40 | 7.145 → 7.152 (+0.10%) | 521.815 → 478.252 (-8.35%) | 18 |
| macOS 26 HEIC | 8 | 63.412 → 66.946 (+5.57%) | 1021.604 → 1123.258 (+9.95%) | 1 |
| macOS 26 JXL | 8 | 171.964 → 170.486 (-0.86%) | 542.211 → 470.870 (-13.16%) | 3 |
| macOS 26 WEBP | 12 | 2.228 → 2.187 (-1.86%) | 4.555 → 4.553 (-0.03%) | 11 |
| macOS 26 APNG | 12 | 0.756 → 0.758 (+0.30%) | 0.953 → 0.956 (+0.32%) | 7 |
| macOS 26 ALL | 40 | 7.506 → 7.539 (+0.44%) | 553.318 → 562.711 (+1.70%) | 22 |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.8.3 and B is 1.8.4. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage89-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423502)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 14.035 → 14.099 (+0.5%) | 13.412 → 12.185 (-9.1%) | 17.361 → 17.182 (-1.0%) | 6 |
| PNG | 34.295 → 40.441 (+17.9%) | 34.251 → 36.935 (+7.8%) | 47.102 → 54.104 (+14.9%) | 2 |
| WebP | 87.678 → 100.441 (+14.6%) | 84.515 → 90.492 (+7.1%) | 97.600 → 118.796 (+21.7%) | 2 |
| HEIC | 78.270 → 76.956 (-1.7%) | 76.533 → 74.551 (-2.6%) | 99.624 → 103.605 (+4.0%) | 3 |
| AVIF | 91.787 → 89.415 (-2.6%) | 96.818 → 95.417 (-1.4%) | 110.924 → 120.676 (+8.8%) | 5 |
| JPEG XL | 27.235 → 28.159 (+3.4%) | 23.053 → 25.099 (+8.9%) | 32.572 → 35.612 (+9.3%) | 3 |
| GIF | 0.430 → 0.223 (-48.1%) | 0.112 → 0.132 (+18.1%) | 0.170 → 0.235 (+38.3%) | 2 |
| Animated WebP | 3.533 → 2.890 (-18.2%) | 3.287 → 2.745 (-16.5%) | 4.514 → 4.896 (+8.5%) | 5 |
| APNG | 4.794 → 5.094 (+6.3%) | 4.645 → 4.817 (+3.7%) | 8.963 → 9.514 (+6.1%) | 2 |
| BMP | 4.995 → 5.982 (+19.8%) | 4.400 → 5.298 (+20.4%) | 7.157 → 8.001 (+11.8%) | 3 |
| **Geometric mean** | 14.052 → 13.610 (-3.1%) | 11.740 → 12.098 (+3.0%) | 16.406 → 18.340 (+11.8%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423905)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 15.036 → 14.263 (-5.1%) | 15.967 → 13.793 (-13.6%) | 18.823 → 17.423 (-7.4%) | 8 |
| PNG | 40.643 → 41.122 (+1.2%) | 38.258 → 37.280 (-2.6%) | 46.951 → 60.230 (+28.3%) | 4 |
| WebP | 87.393 → 95.168 (+8.9%) | 78.947 → 82.872 (+5.0%) | 95.945 → 97.601 (+1.7%) | 5 |
| HEIC | 85.652 → 73.695 (-14.0%) | 70.719 → 64.939 (-8.2%) | 93.882 → 83.704 (-10.8%) | 7 |
| AVIF | 103.420 → 97.202 (-6.0%) | 99.637 → 94.230 (-5.4%) | 139.707 → 132.823 (-4.9%) | 3 |
| JPEG XL | 24.484 → 22.059 (-9.9%) | 22.407 → 19.127 (-14.6%) | 31.327 → 30.136 (-3.8%) | 8 |
| GIF | 0.162 → 0.184 (+13.6%) | 0.113 → 0.110 (-2.3%) | 0.197 → 0.295 (+49.4%) | 4 |
| Animated WebP | 2.434 → 2.784 (+14.4%) | 2.238 → 2.100 (-6.2%) | 4.963 → 3.923 (-21.0%) | 5 |
| APNG | 6.253 → 6.039 (-3.4%) | 6.148 → 5.890 (-4.2%) | 8.263 → 9.409 (+13.9%) | 5 |
| BMP | 5.769 → 5.069 (-12.1%) | 5.245 → 4.914 (-6.3%) | 7.605 → 6.596 (-13.3%) | 6 |
| **Geometric mean** | 13.235 → 13.005 (-1.7%) | 12.001 → 11.282 (-6.0%) | 17.104 → 17.343 (+1.4%) | |

## Retained images on Apple silicon

The [retention test](stage89-held.json) measures decoder work and frame handoff while retaining published images. It checks the output digest on both Apple systems. Frame preparation excludes waits for playback deadlines. There are 40 timed observations per format and build.

| System | Input | Decode, ms | Advance and publish, ms | Total median, ms | Total p95, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | JPEG | 33.884 → 34.472 (+1.73%) | — | 33.884 → 34.472 (+1.73%) | 48.542 → 54.540 (+12.36%) |
| macOS 15 | PNG | 36.742 → 38.381 (+4.46%) | — | 36.742 → 38.381 (+4.46%) | 56.503 → 69.250 (+22.56%) |
| macOS 15 | WebP | 78.711 → 78.662 (-0.06%) | — | 78.711 → 78.662 (-0.06%) | 116.944 → 117.155 (+0.18%) |
| macOS 15 | GIF | 1.665 → 1.895 (+13.81%) | 0.026 → 0.025 (-3.58%) | 1.694 → 1.918 (+13.20%) | 3.307 → 5.824 (+76.11%) |
| macOS 15 | Animated WebP | 3.876 → 3.957 (+2.09%) | 9.541 → 11.014 (+15.44%) | 13.264 → 15.153 (+14.24%) | 27.892 → 27.406 (-1.74%) |
| macOS 15 | APNG | 19.275 → 20.287 (+5.25%) | 9.489 → 9.777 (+3.03%) | 29.416 → 30.334 (+3.12%) | 53.878 → 41.813 (-22.39%) |
| macOS 26 | JPEG | 26.833 → 32.330 (+20.49%) | — | 26.833 → 32.330 (+20.49%) | 38.153 → 38.605 (+1.19%) |
| macOS 26 | PNG | 36.856 → 40.327 (+9.42%) | — | 36.856 → 40.327 (+9.42%) | 44.733 → 53.079 (+18.66%) |
| macOS 26 | WebP | 79.581 → 77.272 (-2.90%) | — | 79.581 → 77.272 (-2.90%) | 92.842 → 90.690 (-2.32%) |
| macOS 26 | GIF | 0.847 → 0.801 (-5.44%) | 0.027 → 0.027 (+1.31%) | 0.903 → 0.826 (-8.53%) | 1.575 → 1.462 (-7.15%) |
| macOS 26 | Animated WebP | 5.527 → 5.210 (-5.73%) | 4.373 → 4.162 (-4.82%) | 10.268 → 9.451 (-7.95%) | 15.622 → 14.404 (-7.80%) |
| macOS 26 | APNG | 21.605 → 21.109 (-2.30%) | 4.699 → 4.314 (-8.19%) | 26.331 → 25.821 (-1.94%) | 31.006 → 36.510 (+17.75%) |

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage89-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423502) | GIF | 3.025 → 2.366 (-21.8%) | 4.336 → 3.929 (-9.4%) | 0.054 → 0.039 (-26.4%) | 7 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423502) | WebP | 12.218 → 11.908 (-2.5%) | 21.552 → 17.533 (-18.6%) | 7.451 → 7.200 (-3.4%) | 6 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423502) | APNG | 26.879 → 30.644 (+14.0%) | 34.043 → 39.063 (+14.7%) | 6.290 → 7.179 (+14.1%) | 1 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423905) | GIF | 1.011 → 0.989 (-2.2%) | 1.284 → 1.577 (+22.9%) | 0.041 → 0.038 (-7.4%) | 4 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423905) | WebP | 8.792 → 7.678 (-12.7%) | 10.956 → 15.155 (+38.3%) | 3.416 → 2.845 (-16.7%) | 5 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423905) | APNG | 20.530 → 24.549 (+19.6%) | 34.330 → 29.542 (-13.9%) | 3.077 → 3.391 (+10.2%) | 3 |

## Installer verification

Both Windows kits were [built from the standalone source packages](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53269423476). The Apple jobs independently compiled the arm64 export on macOS 15 and 26 and verified the bundle contents. The shipped package comes from the macOS 15 build. Both Windows setups were checked for architecture, version and exact embedded viewer, thumbnail provider and uninstaller bytes.

The [installation tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53273772398) verified the published 1.8.3 installer, upgrade to the exact 1.8.4 candidate and removal on all four hosts. The Windows tests also covered a clean install and removal through setup. [Observed versions, package hashes and cases](stage89-lifecycle.json). Windows setups and the macOS installer are unsigned. The Mac binaries use ad hoc signatures. The package has no Apple notarization. OS security settings may prevent setup or Finder integration.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.8.4) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53275524468)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.8.3 and skipped the update from 1.8.4.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.8.4-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.4/ClassicPhotoViewer-1.8.4-Windows-ARM64-source.zip) | 2019583 | `0ff6262ccae37b3f903f3c0a3c5d625d5d829d819d4964153c8fe9b3c01ae82e` |
| [ClassicPhotoViewer-1.8.4-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.4/ClassicPhotoViewer-1.8.4-Windows-x64-AMD64-source.zip) | 2019384 | `25ea1fdc67fa14af455ab6e32d20ab12463cab9f34a826ab55d32c27e0796a75` |
| [ClassicPhotoViewer-1.8.4-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.4/ClassicPhotoViewer-1.8.4-macOS-Apple-silicon-arm64-source.zip) | 1876052 | `857a1249fec665b329794ae047b23eb2df6444a71b30805c928449f422ce2dfc` |
| [ClassicPhotoViewer-1.8.4-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.4/ClassicPhotoViewer-1.8.4-macOS-Apple-silicon-arm64.pkg) | 6446933 | `962f3033e3d762bc0e0db6595592dabe1cb006286d632c5f4be64a5004ce854c` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.4/ClassicPhotoViewerSetup-arm64.exe) | 14070272 | `9f69b74abccdc13142d0a32392c92fd3352adde9fa0d999b6f1e5718d2f63698` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.4/ClassicPhotoViewerSetup.exe) | 14815744 | `47d66dd64e430aa23cad9123b08647f54564183d416411e9b000693991c843dc` |
