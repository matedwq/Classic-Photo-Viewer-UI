# Stage 88 · Classic Photo Viewer UI 1.8.3

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.8.3) · [Plan for stages 86–95](ROADMAP_AFTER_1.8.0.md) · [Code under test](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/98aed7268e9522a411bfface85cd1bac3029a5a87797d9ad6f37e875de9190cd) · [1.8.2 baseline](STAGE_87.md)

All comparisons read **1.8.2 → 1.8.3**. Lower time and peak memory are better. Higher benchmark scores and GPix/s are better. All Apple jobs ran on virtual Apple silicon. The measurements describe these runs. File caches, runner load and CPU frequency can vary.

## Professional RAW development

The [public capture replay](stage88-capture-replay.csv) contains 292 distinct public files in 14 formats from Photography Blog and GitHub. The native decoder produced a sensor plane, full view and 256 px thumbnail on every file. On the 248 files with an existing sensor path, unpacked samples and full-view fingerprints matched 1.8.2.

**44 files gained full sensor development.** Version 1.8.2 used a saved preview on 42 and refused the Canon EOS R50 and Hasselblad X1D files. The 44 new unpacked outputs matched independent LibRaw measurements made offline using rawpy. The scalar and dispatched builds also agreed on each new view and thumbnail. Sensor agreement verifies unpacking, without establishing camera-specific colour accuracy. The software ships no reference decoder.

The new stream path requested fewer bytes on 51 files. A Z7 II thumbnail now uses the same small Nikon JPEG as the in-memory path. Its fingerprint differs from the previous stream path. The other 291 thumbnail fingerprints were unchanged. A [second replay](stage88-legacy.csv) compared 846 available inputs from the [older RAW collection](../tests/camera_corpus.jsonl) against its stored sensor hashes, including the declared optical border exclusions. Of its 1,000 inputs, 154 were unavailable for this run. These collections overlap.

* The [camera reader](../src/camera_raw.cpp) develops the Nikon Z7 II square 14-bit NEF, Leica D-Lux 7 RWL and Hasselblad X1D-50c FFF modes in the test set. The Canon EOS R50 CR3 reader accepts a single terminal line feed outside the final data box while retaining the extent bounds.
* The [DNG reader](../src/dng.cpp) accepts sector padding after a complete lossless JPEG in the tested DJI tiles. Every tile must have a valid end marker. [Negative cases](../tests/stage88_tests.cpp) check missing end markers and excessive padding.
* The Nikon HE and HE★ path packs four magnitude lookups. The [lossless JPEG reader](../src/raw_jpeg.cpp) specialises single-component predictors 1 and 6. The Sony ARQ path reads packed planes directly and preserves the green-channel sum. The [Pixel Shift controls](../tests/stage68_tests.cpp) use generated data. A new public source for the original ARQ file was unavailable. Combining a burst of individual exposures is outside this release.
* Nikon thumbnail reads grow past the initial prefix only for a reachable TIFF subdirectory. The Z7 II test required 589,840 requested bytes in place of 43,307,363. The older D2H retains its earlier read cost. Supported DJI DNGs can seek to the embedded optical-area JPEG at smaller sizes without loading the complete sensor payload.

| System | Z7 II 256 px, ms | Mavic 3 Pro 256 px, ms | D-Lux 7 256 px, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 45.807 → 4.875 (-89.36%) | 20.070 → 13.280 (-33.83%) | 14.530 → 14.450 (-0.55%) |
| Windows ARM64 | 46.194 → 4.604 (-90.03%) | 18.544 → 12.931 (-30.27%) | 15.954 → 16.035 (+0.50%) |
| macOS 15 arm64 | 49.503 → 2.795 (-94.35%) | 20.997 → 11.109 (-47.09%) | 9.197 → 11.007 (+19.69%) |
| macOS 26 arm64 | 59.638 → 2.772 (-95.35%) | 17.076 → 10.289 (-39.75%) | 9.544 → 9.307 (-2.48%) |

The [five new camera cases](stage88-new-cameras.csv) use four observations per version in alternating order, with the median reported. The [inputs](../tests/stage88-cameras.jsonl) are pinned by length and SHA-256. The checks cover the unpacked samples, full output against a scalar control and five thumbnail sizes on every system. The timing columns below give full development time for 1.8.3 in milliseconds. A saved JPEG or a refusal in 1.8.2 provides no comparable full-resolution timing.

| System | Leica D-Lux 7 | Nikon Z7 II | DJI Mavic 3 Pro | Canon EOS R50 | Hasselblad X1D-50c |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 93.30 | 418.32 | 1521.45 | 230.10 | 298.19 |
| Windows ARM64 | 71.48 | 336.35 | 1032.84 | 160.56 | 284.75 |
| macOS 15 arm64 | 114.90 | 589.19 | 1263.81 | 254.19 | 351.54 |
| macOS 26 arm64 | 98.52 | 596.21 | 1225.48 | 258.75 | 363.65 |

### Sensor unpacking on AMD64

An additional run on Linux x86-64 (AMD EPYC 9V74) used the [same public inputs](stage80-camera-inputs.jsonl) and a Release build of the [native probe](../tools/stage49_camera.cpp). Each median covers [24 alternating pairs in two sets](stage88-sensor-latency.csv), after one warmup per version in each set. The timer starts with bytes in memory, excludes rendering and stops before writing samples. Each trial matched the stored sensor digest. The Nikon captures contain the JPEG XS marker sequence used by the high-efficiency reader.

| Camera sample | Sensor type | Unpack time, ms |
| --- | --- | ---: |
| retained-7738 | Nikon HE | 224.219 → 215.909 (-3.71%) |
| nikon_zr | Nikon HE | 233.877 → 240.817 (+2.97%) |
| nikon_zr_second | Nikon HE | 226.402 → 211.207 (-6.71%) |
| nikon_z50_ii | Nikon HE | 198.425 → 195.479 (-1.48%) |
| leica_m11 | DNG | 1120.095 → 940.409 (-16.04%) |
| samsung_galaxy_s23_ultra | DNG | 370.118 → 413.783 (+11.80%) |
| apple_iphone_13_pro | DNG | 182.053 → 172.048 (-5.50%) |

The four Nikon HE files above also ran in the [49-camera viewer comparison](stage88-camera-comparison.csv). Geometric mean full-view times fell by 4.77% on Windows AMD64, 1.06% on Windows ARM64, 14.25% on macOS 15 and 7.35% on macOS 26. Performance varied by input. The Galaxy S23 Ultra DNG unpack time increased 11.80% in the Linux test. Full-view times for that file rose by 3.28% and 1.77% on Windows AMD64 and ARM64, and fell by 8.48% and 6.81% on the two Mac systems. The Leica D-Lux 7 thumbnail on macOS 15 also took longer (9.197 → 11.007 ms). The new development paths make more modes available. They do not guarantee a speed gain on every camera.

## VVC still images in HEIF

The [container reader](../src/vvc.cpp) and [new native pixel decoder](../src/vvc_intra.inc) handle a limited set of VVC IDR pictures in a single extent, layer, tile and slice. The supported cases include 8-bit and 10-bit monochrome and 4:2:0, square quadtree blocks, planar and DC intra prediction, arithmetic decoding and DCT-II residuals. The viewer and thumbnails use the same reconstruction.

All 17 [self-authored test streams](../tests/stage88_vvc.inc) matched the independent YUV reference sample by sample across every plane. These are narrow conformance cases. The [public HEIF example](https://raw.githubusercontent.com/strukturag/libheif/12a259a5882dd99d45ec5fc77e296a3b620d1e2e/fuzzing/data/corpus/vvc32.heif) still yields header information only. Separate luma and chroma trees, adaptive filtering, additional prediction and transform modes, inter pictures and general VVC sequences remain unsupported. The reader declines unsupported syntax without claiming that a preview is a complete reconstruction.

## Pixel comparisons

| Kind | Inputs | First image | Five sizes | Cycles | Frames | Matches 1.8.2 | Matches scalar |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| AVIF | 100 | 100 | 100 | 9 | 124 | 100 | 100 |
| HEIC | 187 | 181 | 182 | 21 | 632 | 187 | 187 |
| JXL | 100 | 91 | 91 | 8 | 176 | 100 | 100 |

The [native replay](../tools/stage87_pixels.cpp) reads [public inputs](../tests/compatibility_corpus.jsonl) pinned by SHA-256. Each [output digest](stage88-pixels.csv) covers the first image, five thumbnail sizes from 96 through 1,024 px, and the first cycle with frame durations for recognised sequences. Equal refusals count as matches. A first image can include a partial result or poster. The table separates completed cycles from first images.

The [four comparison jobs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444901) agreed with 1.8.2 and the scalar control for every input. Of the 387 files, 372 yielded a first image, 373 yielded all five thumbnail sizes and 38 yielded a full cycle (932 frames). One HEIC yielded thumbnails only. Five other HEIC/HEIF files and nine JPEG XL files remain unreadable in this set. These are compatibility checks against the existing implementation, including its limitations.

The [AVC plane writer](../tools/stage78_planes.cpp) matched every decoded Y, Cb and Cr byte of [264 synthetic sequences](stage88-avc.csv), 1,328 pictures in total. Independent test tools generated the bitstreams and reference output outside the product. Two entropy modes, two deblocking settings, one and two slices, four sizes, two patterns and four quantisers account for 256 five-picture runs. Eight additional runs covered 720p through 3,840 × 2,160, up to twelve slices and a cropped 1,918 × 1,076 frame. The encoder used one reference, weighted P prediction, no B pictures and 8×8 coding enabled for CAVLC. Native [test vectors](../tests/stage87_avc.inc) retain short cases with explicit weights.

The [JPEG probe](../tools/stage86_jpeg.cpp) compared [200 full images](stage88-full.csv), including one partially recovered image, and [five thumbnail sizes](stage88-jpeg.csv) for each file. Geometry, recovery status and the BGRA output matched 1.8.2 and the scalar control.

## Regression

| System | Passed / registered |
| --- | ---: |
| [Windows x64 (AMD64)](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257445055) | 239 / 239 |
| [Windows ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257445055) | 239 / 239 |
| [macOS 15 arm64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444908) | 235 / 235 |
| [Linux x64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257445055) | 233 / 233 |
| [Linux ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257445055) | 233 / 233 |
| [macOS 26 arm64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444945) | 235 / 235 |

**1,414 test executions**, with zero failures or skips. The count includes platform repeats. The [instrumented runs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444907) passed another 20 cases on each Linux architecture with AddressSanitizer and UndefinedBehaviorSanitizer. The Windows jobs exercise the diagnostic UI, CPV-3, 21 HEIF sequences, AV1 references, alpha and thumbnail sizes.

* [Public compatibility](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444948) matched 2,422 of 2,736 records directly. A [second pass](stage88-public-rechecks.csv) recovered 229 verified originals. The 2,651 matched outcomes include expected refusals and partial images. 85 RAW inputs remained unavailable and are excluded from the pass count.
* [Animation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444987). Each of the four Windows and macOS test systems verified 681 GIF, 651 WebP and 532 APNG files, 112,439 frames per host and five thumbnail sizes. The [Windows verification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444952) and both Apple jobs also cover the focused image and crop cases. [Per-host totals and controls](stage88-systems.json).
* [Vectors and other codecs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444886). All 1,443 indexed cases and 111 SVGA cases matched. The [78 negative controls](stage88-research.csv) for Rive, SAI, VVC, ECW and MrSID remain unsupported. Both versions declined them.
* [Camera comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257445221). The [49 timed originals](stage88-camera-comparison.csv) were verified on all four hosts. The [additional set](stage88-additional.csv) contains 57 other files with matching images and thumbnails in the comparison builds and the scalar control.

The [sensor inventory](stage88-sensors.csv) covers all **530 records** (529 distinct inputs across 13 formats). All full views and 256 px thumbnail fingerprints agreed with 1.8.2. The set includes 110 DNG records. Of the sensor hashes, 522 matched the stored 1.7.5 reference. The remaining eight files (seven DNGs and one PEF) had no prior sensor hash in that inventory. Their unpacked samples matched a freshly built 1.8.2. Rechecking local copies and compressed files made it possible to include these previously unavailable inputs.

The [original inventory](stage80-sensors.csv) identifies each file by length and SHA-256. The comparison combines local runs and a [230-record supplementary replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257445043) using [native sensor and view probes](../tools/stage82_sensors.py). Previously retained shots were used when network access failed. The counts overlap the timed and public sets.

The [technical image replay](stage88-planes.csv) covered 1,444 inputs, including 106 ND2 files. The decoder rendered all indexed planes on 1,226 inputs. Among the others, 26 had no pixel data and 192 did not render. These outcomes are unchanged. The 30,531 rendered planes and their full-size and scaled fingerprints matched the stored [1.8.2 run](stage87-planes.csv). The [separate stream replay](stage88-stream.csv) matched the [prior records](stage87-stream.csv) on 1,443 inputs. This includes 105 GeoTIFFs also compared against a freshly built 1.8.2.

## Photo and thumbnail timings

| Host | Large JPEG decode, ms | Large JPEG 256 px, ms | RAW image, ms | RAW 256 px, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 160.416 → 159.971 (-0.28%) | 32.801 → 32.405 (-1.21%) | 204.224 → 202.785 (-0.70%) | 13.078 → 13.072 (-0.04%) |
| Windows ARM64 | 178.122 → 177.954 (-0.09%) | 30.184 → 30.220 (+0.12%) | 157.852 → 158.029 (+0.11%) | 13.184 → 13.218 (+0.26%) |
| macOS 15 arm64 | 119.340 → 125.372 (+5.05%) | 41.612 → 40.908 (-1.69%) | 224.247 → 211.767 (-5.57%) | 12.269 → 12.024 (-2.00%) |
| macOS 26 arm64 | 84.646 → 84.838 (+0.23%) | 32.136 → 32.022 (-0.35%) | 236.119 → 226.051 (-4.26%) | 11.907 → 11.687 (-1.85%) |

The table uses geometric means of per-file timings. The camera comparison averages two observations per version before aggregation. JPEG decoding here starts with compressed bytes in memory, whereas the first-display test starts with the file. RAW image timing covers 49 full views. The thumbnail column can include the camera's own embedded preview.

### First display with public originals

The [Apple replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257445111) used separate processes for every request. Timing starts inside the [native helper](../tools/stage72_open.cpp) just before the viewer opens the file and ends when it has selected the first image. This includes reads and decoding. Process startup, hashing and display refresh are excluded. The OS file cache was left intact. Dimensions, the preview flag and a digest over all pixel bytes must match in both versions on the same host.

The [selection script](../tools/stage72_original.py) took the ten largest eligible files by byte length for each of six formats from the compatibility list. It timed eight alternating pairs per file. The second panel uses 100 JPEG, 100 PNG and 100 WebP originals from the existing holdout, with four alternating pairs per file. Both panels were fixed before timing. Rows show geometric means of file medians. A preview counts as a first image only. Downloads that failed digest or size verification cannot contribute to timings. [File-level comparisons](stage88-open.csv) identify each input and its outcome.

The two panels contain 360 distinct files. On both systems 358 opened with matching full-frame fingerprints, with no initial previews. The other two have expected partial results in the [compatibility updates](../tests/compatibility_updates.json). Both versions returned a partial image for tiger_3layer_3res_layer1.png and lossless_color_transform.webp, so both files are excluded from the timings. The WebP is three bytes shorter than the length recorded in its RIFF header.

| Apple host | Panel | File type | Timed / selected | Initial previews | First display, ms | Faster |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| 15.8.3 | large | JPG | 10/10 | 0 | 130.755 → 136.895 (+4.70%) | 4 |
| 15.8.3 | large | PNG | 9/10 | 0 | 10.268 → 10.113 (-1.52%) | 4 |
| 15.8.3 | large | WEBP | 9/10 | 0 | 9.451 → 9.428 (-0.25%) | 5 |
| 15.8.3 | large | HEIC | 10/10 | 0 | 696.981 → 699.213 (+0.32%) | 6 |
| 15.8.3 | large | AVIF | 10/10 | 0 | 305.570 → 306.393 (+0.27%) | 4 |
| 15.8.3 | large | JXL | 10/10 | 0 | 178.704 → 180.206 (+0.84%) | 5 |
| 15.8.3 | large | ALL | 58/60 | 0 | 95.546 → 96.276 (+0.76%) | 28 |
| 15.8.3 | original | JPEG | 100/100 | 0 | 4.185 → 4.117 (-1.62%) | 56 |
| 15.8.3 | original | PNG | 100/100 | 0 | 1.847 → 1.853 (+0.37%) | 51 |
| 15.8.3 | original | WEBP | 100/100 | 0 | 4.603 → 4.609 (+0.13%) | 55 |
| 15.8.3 | original | ALL | 300/300 | 0 | 3.289 → 3.276 (-0.38%) | 162 |
| 26.7.3 | large | JPG | 10/10 | 0 | 134.382 → 139.020 (+3.45%) | 4 |
| 26.7.3 | large | PNG | 9/10 | 0 | 11.401 → 11.515 (+1.00%) | 4 |
| 26.7.3 | large | WEBP | 9/10 | 0 | 8.818 → 8.769 (-0.55%) | 5 |
| 26.7.3 | large | HEIC | 10/10 | 0 | 671.873 → 671.243 (-0.09%) | 4 |
| 26.7.3 | large | AVIF | 10/10 | 0 | 292.957 → 292.672 (-0.10%) | 4 |
| 26.7.3 | large | JXL | 10/10 | 0 | 189.726 → 187.820 (-1.00%) | 6 |
| 26.7.3 | large | ALL | 58/60 | 0 | 96.208 → 96.638 (+0.45%) | 27 |
| 26.7.3 | original | JPEG | 100/100 | 0 | 4.101 → 4.139 (+0.92%) | 48 |
| 26.7.3 | original | PNG | 100/100 | 0 | 1.752 → 1.757 (+0.31%) | 51 |
| 26.7.3 | original | WEBP | 100/100 | 0 | 4.300 → 4.275 (-0.58%) | 52 |
| 26.7.3 | original | ALL | 300/300 | 0 | 3.138 → 3.145 (+0.22%) | 151 |

| Apple host | 100 JPEGs, ms | Faster files | 10 large JPEGs, ms | Faster large files |
| --- | ---: | ---: | ---: | ---: |
| macOS 26 | 4.101 → 4.139 (+0.92%) | 48/100 | 134.382 → 139.020 (+3.45%) | 4/10 |
| macOS 15 | 4.185 → 4.117 (-1.62%) | 56/100 | 130.755 → 136.895 (+4.70%) | 4/10 |

### Large JPEG and PNG buffers

The [four-host comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444965) uses the same 20 large JPEG and PNG originals. The [native probe](../tools/stage84_photos.cpp) decodes bytes in memory, checks the full image and separately measures a 256 px thumbnail from the source bytes. The time excludes disk I/O, process startup and fingerprinting. Results are geometric means of per-file medians from eight alternating pairs per input. Complete inputs must agree in both versions and with the scalar control on all four hosts. Cases with no complete result in either build are excluded. See the [measurements and pixel fingerprints](stage88-photo-codecs.csv). These are separate tests from first display.

| Host | Format | Complete | Decode, ms | 256 px thumbnail, ms |
| --- | --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | JPG | 10/10 | 160.416 → 159.971 (-0.28%) | 32.801 → 32.405 (-1.21%) |
| Windows x64 (AMD64) | PNG | 9/10 | 11.078 → 11.051 (-0.24%) | 11.095 → 11.127 (+0.29%) |
| Windows ARM64 | JPG | 10/10 | 178.122 → 177.954 (-0.09%) | 30.184 → 30.220 (+0.12%) |
| Windows ARM64 | PNG | 9/10 | 12.510 → 12.572 (+0.50%) | 11.815 → 11.815 (-0.00%) |
| macOS 15 arm64 | JPG | 10/10 | 119.340 → 125.372 (+5.05%) | 41.612 → 40.908 (-1.69%) |
| macOS 15 arm64 | PNG | 9/10 | 11.185 → 11.300 (+1.03%) | 10.891 → 10.436 (-4.17%) |
| macOS 26 arm64 | JPG | 10/10 | 84.646 → 84.838 (+0.23%) | 32.136 → 32.022 (-0.35%) |
| macOS 26 arm64 | PNG | 9/10 | 9.194 → 9.212 (+0.20%) | 9.020 → 8.974 (-0.50%) |

## Long sessions and folder navigation

The [native session test](../tests/stage85_tests.cpp) alternated 5,000 full opens and 5,000 thumbnails of JPEG, GIF, PNG and BMP images with 100 invalid requests. It compared dimensions and pixels across five thumbnail sizes. The [folder test](../tools/stage85_folder.cpp) created 10,000 supported names, 1,000 unrelated files and 100 directories with image suffixes. It checked both neighbours in both directions, wraparound, insertion and renaming.

The [navigation job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444959) ran 1.8.2, 1.8.3, 1.8.3, 1.8.2 on each runner. The paired columns give the medians of two first selections and 80 subsequent selections per version. The longer 1.8.3 session adds 10,000 selections after the initial 41. Times include selecting the next two paths. They exclude image loading. [Measurements](stage88-folders.json)

| Host | First selection, ms | Subsequent selections, ms | 1.8.3 long session median / p95, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 5.36010 → 5.62900 | 0.00100 → 0.00110 | 0.00090 / 0.00100 |
| Windows ARM64 | 4.91590 → 135.66445 | 0.00100 → 0.00100 | 0.00080 / 0.00090 |
| macOS 15 arm64 | 24.72375 → 18.57105 | 0.02975 → 0.04525 | 0.04742 / 0.06917 |
| macOS 26 arm64 | 26.05360 → 33.35225 | 0.02360 → 0.03608 | 0.03008 / 0.08013 |

On Apple silicon the viewer keeps one directory list for at most five seconds with a limit of 32,768 filenames and 1 MiB of name bytes. The first lookup still enumerates the directory. A file system event, directory identity change or expiry invalidates the list. Oversize or unwatched directories use the original bounded scan. The viewer avoids caching folders containing supported symbolic links.

The two first selections on Windows ARM64 took 5.031 and 266.298 ms on 1.8.3. The [follow-up job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53259636932) repeated the same test on fresh workers, alternating the builds in four ABBA sets. The [eight timings per build](stage88-navigation.csv) gave first-selection medians of 5.127 → 5.141 (+0.28%) ms on Windows ARM64 and 23.902 → 24.179 (+1.16%) ms on macOS 26. The initial observation remains in the table above. The folder probe and navigation code were unchanged.

## JPEG XL, WebP and thumbnail controls

### WebP and JPEG XL

The lossless WebP decoder reuses signed colour coefficients across each block. It can process independent scanlines in parallel. On ARM64 it uses NEON for the green additions and for saturating JPEG XL modular channels to bytes. For compatible integer JPEG XL planes the viewer computes the final transfer value once per possible code. Matrix ICC, HDR and associated-alpha processing still follow their own paths.

The [C++ probe](../tools/stage83_transforms.cpp) uses three deterministic 1,603 × 1,001 inputs. The first two measure decoding a VP8L payload with two colour transforms and a modular JPEG XL codestream. The last one isolates conversion from decoded 12-bit planes. It excludes entropy decoding. Each comparison uses the same input and complete output digest for 32 alternating pairs after two warm-ups. The table gives the median on each system. The [raw measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444954) and [digests](stage88-transforms.csv) are independent of CPV-2.

| Host | VP8L, ms | Modular JPEG XL, ms | 12-bit JPEG XL colour only, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 3.023 → 3.014 (-0.29%) | 3.651 → 3.661 (+0.26%) | 2.574 → 2.583 (+0.36%) |
| Windows ARM64 | 2.191 → 2.181 (-0.46%) | 3.744 → 3.750 (+0.16%) | 2.708 → 2.682 (-0.97%) |
| macOS 15 arm64 | 1.797 → 1.813 (+0.88%) | 2.142 → 2.297 (+7.23%) | 1.903 → 1.972 (+3.59%) |
| macOS 26 arm64 | 2.070 → 2.138 (+3.29%) | 2.980 → 2.903 (-2.58%) | 2.485 → 2.446 (-1.58%) |

### Thumbnail reduction in isolation

The [area probe](../tools/stage87_area.cpp) measures resizing an already decoded BGRA buffer. The first two inputs reduce 1,602 × 1,002 pixels to 801 × 501. The other two start at 1,501 × 999 with a 961 px long edge. Each pair covers opaque and varying alpha. Timing excludes input construction, hashing and file I/O. Each cell shows the two medians in ms over [32 alternating pairs](stage88-area.csv). The workers verify the input and full output digest, dimensions and transparency. These times exclude Quick Look and Explorer overhead.

| Host | Half size, opaque | Half size, alpha | Fractional, opaque | Fractional, alpha |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 1.657 → 1.658 (+0.06%) | 1.600 → 1.599 (-0.07%) | 2.562 → 2.545 (-0.65%) | 6.271 → 6.280 (+0.15%) |
| Windows ARM64 | 0.177 → 0.175 (-1.02%) | 0.267 → 0.266 (-0.39%) | 2.196 → 2.177 (-0.86%) | 2.921 → 2.896 (-0.85%) |
| macOS 15 arm64 | 0.278 → 0.278 (+0.27%) | 0.279 → 0.277 (-0.77%) | 1.122 → 1.122 (+0.03%) | 1.679 → 1.549 (-7.71%) |
| macOS 26 arm64 | 0.383 → 0.382 (-0.30%) | 0.775 → 0.788 (+1.71%) | 2.787 → 3.614 (+29.67%) | 2.626 → 2.796 (+6.48%) |

### JPEG XL on 100 public files

The first-display test below measured a 2.02% increase in time on the ten largest eligible JPEG XL files on macOS 26. A [separate run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444986) on macOS 26.7.3 then used all 100 public JPEG XL inputs. The [native probe](../tools/stage87_jxl.cpp) starts with bytes in memory and measures the first decoded image and a separate 256 px thumbnail in the same process. Animation timing is excluded. Each process checks dimensions and full pixel fingerprints against a scalar decode. This excludes disk access, screen updates and fingerprinting. Each input contributes eight alternating pairs, with a fresh process for each build in each pair. The 9 unchanged refusals are excluded from the timings and retained in the [file-level results](stage88-mac-jxl.csv).

The table uses the geometric mean of per-file medians. A faster count compares medians for the same file. The last two rows partition the first row.

| Selection | Files timed | First image, ms | Faster | 256 px, ms | Faster |
| --- | ---: | ---: | ---: | ---: | ---: |
| All accepted inputs | 91 | 15.073 → 14.775 (-1.98%) | 53 | 11.547 → 11.604 (+0.50%) | 44 |
| Ten largest from the first-display test | 10 | 226.919 → 221.176 (-2.53%) | 6 | 179.394 → 177.297 (-1.17%) | 5 |
| Other accepted inputs | 81 | 10.784 → 10.579 (-1.91%) | 47 | 8.229 → 8.288 (+0.71%) | 39 |

## CPV-2

| Host | CPU reported by worker | Photo score | Thumbnail score | Animation score | Overall score | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | INTEL(R) XEON(R) PLATINUM 8573C | 16126.0 → 16171.7 (+0.28%) | 27822.3 → 27644.5 (-0.64%) | 88095.2 → 89752.0 (+1.88%) | 20180.5 → 20252.0 (+0.35%) | 538.7 → 538.5 (-0.03%) |
| Windows ARM64 | Cobalt 100 | 29423.7 → 29199.7 (-0.76%) | 41129.5 → 40350.4 (-1.89%) | 203113.0 → 205318.3 (+1.09%) | 36910.0 → 36654.8 (-0.69%) | 542.1 → 545.5 (+0.63%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 41346.8 → 37053.7 (-10.38%) | 52547.5 → 51684.6 (-1.64%) | 165772.7 → 186424.6 (+12.46%) | 48649.5 → 45002.2 (-7.50%) | 816.3 → 819.2 (+0.36%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 42599.1 → 44408.0 (+4.25%) | 57977.7 → 53358.6 (-7.97%) | 224340.0 → 260209.8 (+15.99%) | 51870.6 → 53919.2 (+3.95%) | 903.9 → 903.9 (+0.00%) |

The [observed scores](stage88-scores.csv) average two runs per version in ABBA order. The [28 individual workloads](stage88-performance.csv) include GPix/s, mean median and mean p95 times. The scalar run checks dispatch separately. CPV-2 remains the default, with CPV-3 optional. No benchmark definition, scoring rule or instruction label changed.

### Independent Apple silicon measurements

A [second set of workers](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444892) ran unchanged CPV-2 in ABBA then BAAB order. The table averages [four observations of each version](stage88-apple-repeat.csv). Both the release and independent runs are shown to expose host variability.

| System | Photo score | Thumbnail score | Animation score | Overall score |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | 36347 → 37599 (+3.45%) | 54012 → 47538 (-11.99%) | 186668 → 170179 (-8.83%) | 44513 → 44633 (+0.27%) |
| macOS 26 arm64 | 43323 → 48897 (+12.87%) | 48043 → 50787 (+5.71%) | 203956 → 208661 (+2.31%) | 51055 → 56660 (+10.98%) |

The same workers then alternated individual decodes and checked identical output on every run. These are [32 pairs per case](stage88-apple-pairs.csv), in milliseconds. The last column is the geometric mean across ten per-format medians.

| System | JPEG XL 12 MP lossy | JPEG XL 24 MP lossless | JPEG XL thumbnail | Ten thumbnails |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | 21.515 → 23.312 (+8.35%) | 23.118 → 22.981 (-0.59%) | 21.968 → 22.815 (+3.85%) | 11.972 → 12.603 (+5.27%) |
| macOS 26 arm64 | 17.511 → 19.501 (+11.36%) | 19.329 → 18.108 (-6.32%) | 25.470 → 24.757 (-2.80%) | 11.850 → 11.584 (-2.24%) |

## Viewer launch and focused timing

The [launch test](../tools/stage25_startup.py) opens the same generated 1920 × 1080 BMP in a fresh viewer process each time. Each job records the first launch of 1.8.2 and 1.8.3, then alternates them in five blocks of old, new, new, old. Windows measures the time to the window title containing the file name. The macOS measurement includes the full application self-test and exit. These are different operations. Compare versions only within a row. The first invocation can benefit from filesystem caching and is a single observation. [All launches](stage88-startup.json) are in milliseconds.

| Host | First, ms | Subsequent median, ms | Subsequent maximum, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 82.64 → 78.99 (-4.41%) | 78.69 → 79.10 (+0.52%) | 91.76 → 91.10 (-0.72%) |
| Windows ARM64 | 65.90 → 58.02 (-11.96%) | 55.64 → 55.36 (-0.50%) | 57.48 → 73.51 (+27.89%) |
| macOS 15 arm64 | 700.85 → 336.60 (-51.97%) | 175.58 → 149.69 (-14.75%) | 216.46 → 193.97 (-10.39%) |
| macOS 26 arm64 | 1303.12 → 545.78 (-58.12%) | 506.13 → 400.19 (-20.93%) | 698.52 → 750.40 (+7.43%) |

The [focused decoder test](../tests/stage33_focus.cpp) ran twice per build. Each entry is the mean of the two process medians in milliseconds. Each workload produced one fingerprint across versions and architectures. [Inputs and fingerprints](stage88-repeat.json) accompany the table.

| Host | PNG thumbnail | HEIC thumbnail | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 57.011 → 63.553 (+11.48%) | 128.933 → 129.340 (+0.32%) | 3.468 → 3.267 (-5.79%) | 15.465 → 15.368 (-0.63%) | 29.466 → 29.342 (-0.42%) |
| Windows ARM64 | 62.929 → 62.339 (-0.94%) | 99.957 → 99.857 (-0.10%) | 1.498 → 1.500 (+0.08%) | 5.346 → 5.357 (+0.21%) | 22.835 → 22.772 (-0.28%) |
| macOS 15 arm64 | 39.984 → 32.307 (-19.20%) | 71.151 → 68.528 (-3.69%) | 1.167 → 1.023 (-12.27%) | 7.186 → 6.868 (-4.42%) | 17.201 → 20.606 (+19.80%) |
| macOS 26 arm64 | 39.762 → 38.725 (-2.61%) | 67.765 → 71.001 (+4.78%) | 1.042 → 1.149 (+10.28%) | 4.345 → 4.380 (+0.80%) | 19.968 → 22.600 (+13.18%) |

## Animation timing

The [72-file test](stage88-real-motion.json) covers 24 public originals of each type. Each file used eight paired observations. Loop times exclude presentation sleeps. The separate [interleaved measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444891) cover [32 pairs](stage88-interleave.json) per workload on the same host.

| Host and input | Frames | Thumbnail, ms | First frame, ms | Loop, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 GIF | 1233 | 0.318 → 0.307 (-3.28%) | 2.686 → 2.763 (+2.84%) | 6.232 → 6.341 (+1.75%) |
| Windows AMD64 WEBP | 1267 | 4.562 → 4.561 (-0.01%) | 14.067 → 14.122 (+0.39%) | 60.186 → 59.970 (-0.36%) |
| Windows AMD64 APNG | 1692 | 0.545 → 0.549 (+0.72%) | 33.257 → 32.907 (-1.05%) | 33.839 → 33.481 (-1.06%) |
| Windows AMD64 ALL | 4192 | 0.924 → 0.916 (-0.87%) | 10.792 → 10.869 (+0.72%) | 23.326 → 23.351 (+0.10%) |
| Windows ARM64 GIF | 1233 | 0.424 → 0.417 (-1.57%) | 2.468 → 2.491 (+0.93%) | 4.671 → 4.661 (-0.23%) |
| Windows ARM64 WEBP | 1267 | 4.091 → 4.111 (+0.48%) | 10.360 → 10.368 (+0.07%) | 38.084 → 38.193 (+0.29%) |
| Windows ARM64 APNG | 1692 | 0.750 → 0.763 (+1.76%) | 37.607 → 38.202 (+1.58%) | 38.371 → 38.957 (+1.53%) |
| Windows ARM64 ALL | 4192 | 1.091 → 1.094 (+0.21%) | 9.871 → 9.955 (+0.86%) | 18.970 → 19.070 (+0.53%) |
| macOS 15 GIF | 1233 | 0.275 → 0.282 (+2.58%) | 1.825 → 1.809 (-0.90%) | 4.925 → 4.973 (+0.98%) |
| macOS 15 WEBP | 1267 | 3.087 → 3.110 (+0.74%) | 10.928 → 10.740 (-1.72%) | 54.777 → 54.574 (-0.37%) |
| macOS 15 APNG | 1692 | 0.597 → 0.606 (+1.44%) | 35.163 → 35.180 (+0.05%) | 35.663 → 35.684 (+0.06%) |
| macOS 15 ALL | 4192 | 0.797 → 0.810 (+1.58%) | 8.885 → 8.809 (-0.86%) | 21.269 → 21.316 (+0.22%) |
| macOS 26 GIF | 1233 | 0.247 → 0.243 (-1.59%) | 1.536 → 1.503 (-2.15%) | 4.882 → 4.855 (-0.55%) |
| macOS 26 WEBP | 1267 | 2.524 → 2.509 (-0.58%) | 9.363 → 9.468 (+1.11%) | 41.210 → 41.094 (-0.28%) |
| macOS 26 APNG | 1692 | 0.645 → 0.633 (-1.91%) | 44.391 → 44.960 (+1.28%) | 45.249 → 45.678 (+0.95%) |
| macOS 26 ALL | 4192 | 0.738 → 0.728 (-1.36%) | 8.611 → 8.617 (+0.07%) | 20.880 → 20.887 (+0.04%) |

| Host and input | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| Windows AMD64 GIF | 3.306 → 3.332 (+0.78%) | 3.877 → 3.920 (+1.11%) | 14 |
| Windows AMD64 WebP | 19.796 → 18.836 (-4.85%) | 24.519 → 24.399 (-0.49%) | 21 |
| Windows AMD64 APNG | 38.756 → 38.738 (-0.05%) | 43.196 → 49.144 (+13.77%) | 14 |
| Windows ARM64 GIF | 1.550 → 1.559 (+0.60%) | 1.688 → 1.740 (+3.10%) | 11 |
| Windows ARM64 WebP | 5.640 → 5.598 (-0.74%) | 7.121 → 6.680 (-6.19%) | 18 |
| Windows ARM64 APNG | 23.044 → 22.930 (-0.49%) | 39.118 → 32.566 (-16.75%) | 15 |

## Apple file provider and viewer on original files

The [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444908) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444945) jobs launched a fresh native helper for each input, build and trial in balanced order. The [probe](../tools/stage76_mac.cpp) calls the same file provider as the Quick Look extension. It times 256 px, an immediate repeat, then 96, 128, 512 and 1,024 px. File reads are included. The operating system file cache was not flushed. Finder, extension start-up and physical scanout are outside these numbers. Each animation then goes through the viewer with native row packing. Timing includes preparing and advancing one entire loop, excluding scheduled sleeps and verification. All six thumbnails and every displayed frame and delay contribute to the digest.

The [input selector](../tools/stage76_mac.py) checks lengths and SHA-256 on the 40 public inputs. The table uses geometric means of four-trial per-file medians in ms. The p95 column pools all first requests in the row. Peak resident memory in MiB covers the entire process for that file. [Per-file results](stage88-provider.json) include all timed sizes.

| Host | Public files | First 256 px, ms | First p95, ms | Repeat, ms | First frame, ms | Loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 8 HEIC | 56.850 → 57.736 (+1.6%) | 977.641 → 1038.826 (+6.3%) | 24.329 → 23.113 (-5.0%) | — | — | 125.8 → 121.8 (-3.2%) |
| macOS 15 | 8 JPEG XL | 154.876 → 150.006 (-3.1%) | 418.566 → 432.031 (+3.2%) | 0.257 → 0.249 (-3.3%) | — | — | 73.1 → 73.7 (+0.8%) |
| macOS 15 | 12 WebP | 2.461 → 2.413 (-1.9%) | 5.580 → 4.998 (-10.4%) | 0.071 → 0.069 (-2.7%) | 7.387 → 7.453 (+0.9%) | 39.215 → 39.327 (+0.3%) | 25.4 → 25.6 (+0.8%) |
| macOS 15 | 12 APNG | 0.657 → 0.679 (+3.3%) | 1.290 → 0.826 (-36.0%) | 0.026 → 0.027 (+5.0%) | 33.603 → 34.342 (+2.2%) | 34.173 → 34.935 (+2.2%) | 20.5 → 20.5 (-0.1%) |
| macOS 26 | 8 HEIC | 61.255 → 63.851 (+4.2%) | 1112.793 → 1100.397 (-1.1%) | 25.206 → 26.019 (+3.2%) | — | — | 102.7 → 102.6 (-0.1%) |
| macOS 26 | 8 JPEG XL | 174.307 → 189.012 (+8.4%) | 502.250 → 660.232 (+31.5%) | 0.317 → 0.291 (-8.2%) | — | — | 70.7 → 70.5 (-0.3%) |
| macOS 26 | 12 WebP | 2.231 → 2.285 (+2.4%) | 4.236 → 4.633 (+9.4%) | 0.081 → 0.086 (+6.2%) | 7.317 → 7.993 (+9.2%) | 39.252 → 41.297 (+5.2%) | 23.1 → 23.1 (-0.4%) |
| macOS 26 | 12 APNG | 0.741 → 0.738 (-0.5%) | 1.280 → 0.956 (-25.3%) | 0.038 → 0.037 (-2.3%) | 36.327 → 36.413 (+0.2%) | 36.991 → 37.086 (+0.3%) | 21.5 → 21.5 (+0.1%) |

### Fixed inputs in the same file provider

The four CPV-2 inputs were generated in a separate process and used as files in the same test. A new helper was launched for each trial. Values are medians.

| Host | Input | First 256 px, ms | Immediate repeat, ms | Whole loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | HEIC | 77.124 → 75.186 (-2.5%) | 0.092 → 0.097 (+4.8%) | — | 99.9 → 105.4 (+5.5%) |
| macOS 15 | JPEG XL | 19.092 → 19.384 (+1.5%) | 0.145 → 0.128 (-12.1%) | — | 54.6 → 60.1 (+10.2%) |
| macOS 15 | WebP | 4.381 → 4.194 (-4.3%) | 2.859 → 2.358 (-17.5%) | 4.843 → 4.132 (-14.7%) | 57.5 → 57.4 (-0.1%) |
| macOS 15 | APNG | 4.981 → 4.419 (-11.3%) | 0.125 → 0.082 (-34.2%) | 16.351 → 15.597 (-4.6%) | 40.7 → 40.7 (+0.0%) |
| macOS 26 | HEIC | 69.103 → 67.177 (-2.8%) | 0.138 → 0.112 (-18.7%) | — | 57.2 → 57.2 (+0.0%) |
| macOS 26 | JPEG XL | 23.086 → 22.321 (-3.3%) | 0.208 → 0.144 (-30.7%) | — | 29.6 → 29.7 (+0.3%) |
| macOS 26 | WebP | 4.675 → 3.421 (-26.8%) | 2.316 → 1.733 (-25.2%) | 4.189 → 3.918 (-6.5%) | 58.3 → 58.4 (+0.1%) |
| macOS 26 | APNG | 4.315 → 4.257 (-1.3%) | 0.061 → 0.055 (-9.8%) | 14.857 → 14.586 (-1.8%) | 41.0 → 41.0 (+0.2%) |

### Isolated first request

The [fresh-process test](../tools/stage78_first.py) made one 256 px request in each new [native worker](../tools/stage78_first.cpp). Timing begins inside the process before opening the file. It excludes executable launch, Finder scheduling and display. Each version ran eight times per file in balanced order. The result includes file access and decoding, with no previous thumbnails in the process. The operating system may have cached file bytes. The two versions agreed on the dimensions, alpha and pixel digest of every pair. The [same test](../tools/stage78_first.py) compared eight cached sizes with fresh stream decodes byte for byte. See the [per-file measurements](stage88-first.json).

The figures use the geometric mean of per-file medians. The 95th percentile pools all observations in each row. This set contains HEIC, JPEG XL, animated WebP and APNG.

| System and input | Files | First request, ms | p95, ms | Faster file medians |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 HEIC | 8 | 56.277 → 56.493 (+0.38%) | 1013.101 → 1018.653 (+0.55%) | 5 |
| macOS 15 JXL | 8 | 163.512 → 163.085 (-0.26%) | 420.087 → 436.145 (+3.82%) | 6 |
| macOS 15 WEBP | 12 | 2.182 → 2.197 (+0.69%) | 4.564 → 4.554 (-0.21%) | 3 |
| macOS 15 APNG | 12 | 0.694 → 0.692 (-0.23%) | 0.865 → 0.898 (+3.87%) | 7 |
| macOS 15 ALL | 40 | 7.027 → 7.038 (+0.16%) | 454.070 → 520.116 (+14.55%) | 21 |
| macOS 26 HEIC | 8 | 61.973 → 63.296 (+2.13%) | 1063.256 → 1187.752 (+11.71%) | 3 |
| macOS 26 JXL | 8 | 172.748 → 169.245 (-2.03%) | 455.635 → 467.867 (+2.68%) | 5 |
| macOS 26 WEBP | 12 | 2.106 → 2.118 (+0.57%) | 4.239 → 4.324 (+1.99%) | 5 |
| macOS 26 APNG | 12 | 0.748 → 0.740 (-1.10%) | 0.981 → 1.278 (+30.32%) | 6 |
| macOS 26 ALL | 40 | 7.331 → 7.320 (-0.15%) | 475.608 → 527.585 (+10.93%) | 19 |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.8.2 and B is 1.8.3. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage88-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444908)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 12.928 → 13.284 (+2.8%) | 12.954 → 13.363 (+3.2%) | 19.979 → 16.467 (-17.6%) | 4 |
| PNG | 35.201 → 34.357 (-2.4%) | 35.088 → 36.518 (+4.1%) | 48.135 → 44.618 (-7.3%) | 4 |
| WebP | 87.018 → 84.608 (-2.8%) | 84.521 → 82.793 (-2.0%) | 111.825 → 103.247 (-7.7%) | 5 |
| HEIC | 76.817 → 74.027 (-3.6%) | 72.965 → 70.807 (-3.0%) | 111.836 → 92.872 (-17.0%) | 6 |
| AVIF | 88.988 → 90.483 (+1.7%) | 93.731 → 90.617 (-3.3%) | 120.377 → 106.082 (-11.9%) | 7 |
| JPEG XL | 23.043 → 19.244 (-16.5%) | 24.003 → 19.670 (-18.0%) | 33.887 → 29.747 (-12.2%) | 6 |
| GIF | 0.261 → 0.248 (-4.9%) | 0.122 → 0.128 (+5.1%) | 0.514 → 0.276 (-46.3%) | 4 |
| Animated WebP | 2.772 → 2.062 (-25.6%) | 2.541 → 2.180 (-14.2%) | 3.412 → 2.886 (-15.4%) | 7 |
| APNG | 4.662 → 4.779 (+2.5%) | 4.563 → 4.745 (+4.0%) | 7.536 → 8.564 (+13.6%) | 2 |
| BMP | 3.562 → 4.559 (+28.0%) | 3.800 → 4.349 (+14.5%) | 7.024 → 7.052 (+0.4%) | 3 |
| **Geometric mean** | 12.232 → 11.869 (-3.0%) | 11.295 → 11.136 (-1.4%) | 18.445 → 15.957 (-13.5%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444945)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 13.866 → 14.651 (+5.7%) | 13.652 → 13.803 (+1.1%) | 16.186 → 17.347 (+7.2%) | 3 |
| PNG | 33.574 → 32.906 (-2.0%) | 33.713 → 33.515 (-0.6%) | 37.962 → 39.311 (+3.6%) | 5 |
| WebP | 78.767 → 75.962 (-3.6%) | 74.012 → 70.865 (-4.3%) | 81.824 → 87.644 (+7.1%) | 5 |
| HEIC | 62.666 → 63.673 (+1.6%) | 57.098 → 53.827 (-5.7%) | 64.974 → 74.004 (+13.9%) | 5 |
| AVIF | 87.969 → 89.251 (+1.5%) | 84.468 → 86.598 (+2.5%) | 97.810 → 103.701 (+6.0%) | 3 |
| JPEG XL | 21.517 → 19.412 (-9.8%) | 18.856 → 18.136 (-3.8%) | 28.168 → 26.384 (-6.3%) | 3 |
| GIF | 0.165 → 0.165 (-0.1%) | 0.107 → 0.107 (+0.3%) | 0.169 → 0.294 (+73.8%) | 5 |
| Animated WebP | 2.388 → 2.467 (+3.3%) | 1.966 → 2.049 (+4.2%) | 3.881 → 2.911 (-25.0%) | 3 |
| APNG | 5.365 → 4.719 (-12.1%) | 5.141 → 4.822 (-6.2%) | 5.587 → 5.980 (+7.0%) | 6 |
| BMP | 3.955 → 3.824 (-3.3%) | 3.958 → 4.037 (+2.0%) | 5.511 → 5.267 (-4.4%) | 5 |
| **Geometric mean** | 11.378 → 11.148 (-2.0%) | 10.284 → 10.170 (-1.1%) | 13.364 → 14.167 (+6.0%) | |

## Retained images on Apple silicon

The [retention test](stage88-held.json) measures decoder work and frame handoff while retaining published images. It checks the output digest on both Apple systems. Frame preparation excludes waits for playback deadlines. There are 40 timed observations per format and build.

| System | Input | Decode, ms | Advance and publish, ms | Total median, ms | Total p95, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | JPEG | 25.483 → 22.448 (-11.91%) | — | 25.483 → 22.448 (-11.91%) | 46.231 → 27.265 (-41.02%) |
| macOS 15 | PNG | 35.317 → 34.462 (-2.42%) | — | 35.317 → 34.462 (-2.42%) | 51.761 → 48.468 (-6.36%) |
| macOS 15 | WebP | 75.328 → 71.940 (-4.50%) | — | 75.328 → 71.940 (-4.50%) | 133.872 → 102.920 (-23.12%) |
| macOS 15 | GIF | 1.289 → 1.333 (+3.40%) | 0.022 → 0.022 (+1.16%) | 1.309 → 1.353 (+3.37%) | 2.960 → 2.023 (-31.67%) |
| macOS 15 | Animated WebP | 3.212 → 2.941 (-8.45%) | 7.914 → 7.755 (-2.01%) | 10.706 → 11.102 (+3.70%) | 20.234 → 18.561 (-8.27%) |
| macOS 15 | APNG | 15.166 → 14.651 (-3.39%) | 7.002 → 7.402 (+5.70%) | 21.790 → 22.763 (+4.47%) | 34.291 → 30.035 (-12.41%) |
| macOS 26 | JPEG | 34.523 → 33.712 (-2.35%) | — | 34.523 → 33.712 (-2.35%) | 41.783 → 43.067 (+3.07%) |
| macOS 26 | PNG | 40.446 → 42.531 (+5.16%) | — | 40.446 → 42.531 (+5.16%) | 48.761 → 50.777 (+4.14%) |
| macOS 26 | WebP | 81.134 → 82.528 (+1.72%) | — | 81.134 → 82.528 (+1.72%) | 96.426 → 96.552 (+0.13%) |
| macOS 26 | GIF | 1.131 → 1.096 (-3.12%) | 0.043 → 0.028 (-34.84%) | 1.182 → 1.127 (-4.62%) | 1.590 → 1.394 (-12.35%) |
| macOS 26 | Animated WebP | 6.607 → 6.570 (-0.56%) | 5.148 → 4.984 (-3.18%) | 11.821 → 11.538 (-2.39%) | 16.985 → 14.794 (-12.90%) |
| macOS 26 | APNG | 23.418 → 22.679 (-3.16%) | 4.864 → 5.146 (+5.81%) | 28.254 → 28.223 (-0.11%) | 46.032 → 36.310 (-21.12%) |

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage88-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444908) | GIF | 2.098 → 2.116 (+0.9%) | 2.667 → 11.287 (+323.3%) | 0.040 → 0.041 (+1.8%) | 3 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444908) | WebP | 8.784 → 9.353 (+6.5%) | 11.545 → 14.341 (+24.2%) | 4.926 → 5.146 (+4.5%) | 3 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444908) | APNG | 23.641 → 23.314 (-1.4%) | 28.426 → 75.283 (+164.8%) | 5.442 → 4.918 (-9.6%) | 3 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444945) | GIF | 1.006 → 1.060 (+5.4%) | 1.861 → 1.462 (-21.4%) | 0.042 → 0.043 (+2.9%) | 3 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444945) | WebP | 9.903 → 9.405 (-5.0%) | 12.527 → 12.176 (-2.8%) | 3.696 → 3.725 (+0.8%) | 2 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444945) | APNG | 24.888 → 26.318 (+5.7%) | 28.655 → 32.550 (+13.6%) | 3.765 → 3.699 (-1.8%) | 2 |

## Installer verification

Both Windows kits were [built from the standalone source packages](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53257444909). The Apple jobs independently compiled the arm64 export on macOS 15 and 26 and verified the bundle contents. The shipped package comes from the macOS 15 build. Both Windows setups were checked for architecture, version and exact embedded viewer, thumbnail provider and uninstaller bytes.

The [installation tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53262161333) verified the published 1.8.2 installer, upgrade to the exact 1.8.3 candidate and removal on all four hosts. The Windows tests also covered a clean install and removal through setup. [Observed versions, package hashes and cases](stage88-lifecycle.json). Windows setups and the macOS installer are unsigned. The Mac binaries use ad hoc signatures. The package has no Apple notarization. OS security settings may prevent setup or Finder integration.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.8.3) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53262986682)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.8.2 and skipped the update from 1.8.3.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.8.3-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.3/ClassicPhotoViewer-1.8.3-Windows-ARM64-source.zip) | 2011885 | `162177323fdca59442dc7e6ba70720f54104f63c5b9985fd33f616bcb0981754` |
| [ClassicPhotoViewer-1.8.3-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.3/ClassicPhotoViewer-1.8.3-Windows-x64-AMD64-source.zip) | 2011686 | `895dd964e697a5b7bd31e36d04084ba665ae3e568a41ce467a02db139d84d79f` |
| [ClassicPhotoViewer-1.8.3-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.3/ClassicPhotoViewer-1.8.3-macOS-Apple-silicon-arm64-source.zip) | 1868354 | `576f0166d4095998b9084f4ee9b61ac05a73cb3b69e3747b2f6692be7b222899` |
| [ClassicPhotoViewer-1.8.3-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.3/ClassicPhotoViewer-1.8.3-macOS-Apple-silicon-arm64.pkg) | 6416947 | `6e671c8be25fe18e5190de04f5e9db2689b67cafd7715b60f2a6aa20ed54453c` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.3/ClassicPhotoViewerSetup-arm64.exe) | 14018048 | `1007f21c06190e67e29d5a2532a686bd112d684eebf4636630b4e888d86f3928` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.3/ClassicPhotoViewerSetup.exe) | 14752256 | `def641ee1ad8c7285e16308ca1ea63ca9d3d6918d5e75b720bfbc95dfc725073` |
