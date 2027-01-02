# Stage 92 · Classic Photo Viewer UI 1.8.7

[Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.8.7) · [Roadmap](ROADMAP_AFTER_1.8.0.md) · [Candidate](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/057f322e7c33a2b1e422bc07e7afba17a7df60863d780f158b0a97a9110939ac) · [Previous release](STAGE_91.md)

Windows x64 (AMD64), Windows ARM64 and Apple silicon share the same original C++23 decoding code. The builds use no third-party or system image decoders. The standalone source kits carry the corrected stage links in their README. Their other files match the tested exports byte for byte. Reference encoders, decoders and scripts mentioned below are external test tools only.


## Summary

* The viewer retains all 523 working original artwork cases. Removing saved representations now leaves 309 usable images, up from 291. Some reconstructed layouts are incomplete.
* The VVC check improved from 578 to 846 returned images with five thumbnails. Most checks use controlled bitstreams. On real Rive files, 424 of 751 show both a detailed first frame and a detailed thumbnail, up from 325.
* On macOS 26, 72 real animated files took 1.74% less time for a thumbnail, 4.44% less for the first frame and 1.49% less for a complete cycle. In the large still-image test, 256 px thumbnail time fell 7.79% for ten JPEGs and 4.84% for nine complete PNGs. Other paths were slower. The first file-backed thumbnail request across 40 images took 1.03% longer and the aggregate animation score in CPV-2 declined. These results apply to hosted Apple silicon machines.

## Layered artwork

The [paired comparison](stage92-layered.csv) used 525 original projects and a modified copy of each. The original viewer image and all five thumbnail fingerprints matched 1.8.6 in every working case. Both versions opened **523 originals**. Of those, 247 used a saved composite and 244 used a saved preview. The others rendered directly. The same two [incomplete Photoshop files](STAGE_82.md) lack both a usable composite and a visible layer stack.

Copies omitted Photoshop composite data and JPEG resources, Affinity thumbnails, or the relevant package previews and merged surfaces. The [CLIP and SAI 2 checks](stage92-stack.csv) disabled the root mipmap and the integrated canvas as well. This is a stronger test than removing embedded PNG and thumbnail records alone. Success requires an image and thumbnails at 96, 128, 256, 512 and 1,024 pixels.

| Format | Projects | Originals in both versions | Copy in 1.8.6 | Copy in 1.8.7 |
| --- | ---: | ---: | ---: | ---: |
| AFDESIGN | 100 | 100 | 25 | 35 |
| AFPHOTO | 2 | 2 | 2 | 2 |
| CDR | 7 | 7 | 0 | 1 |
| CLIP | 12 | 12 | 7 | 7 |
| CPT | 11 | 11 | 9 | 9 |
| KRA | 59 | 59 | 57 | 58 |
| ORA | 29 | 29 | 28 | 28 |
| PROCREATE | 15 | 15 | 15 | 15 |
| PSB | 55 | 55 | 43 | 43 |
| PSD | 100 | 98 | 62 | 62 |
| PXD | 3 | 3 | 0 | 1 |
| PXM | 15 | 15 | 2 | 2 |
| SAI2 | 2 | 2 | 1 | 2 |
| SKETCH | 115 | 115 | 40 | 44 |
| **Total** | 525 | 523 | 291 | 309 |

Of the 309 copies that now display, 203 use the layer renderer and 105 use the Photoshop image path. One CorelDRAW file gives a partial vector preview. The same 291 copies as in 1.8.6 retained their image and thumbnail hashes. Remaining gaps include unsupported effects, linked resources, masks, text and alternate layouts. Eight separate [SAI 1 files](stage92-research.csv) still have no verified decoder.

* **Photoshop** supports the master hue, saturation and lightness adjustment in selected version 2 records. The [generated tests](../tests/stage92_tests.cpp) cover both PSD and PSB.
* **Affinity** handles an additional file table layout and selected stroked curves with clipped children. **Sketch** resolves selected local symbol instances and renders more compound and cubic paths.
* **CorelDRAW** handles selected transformed curves and strokes. **Pixelmator Pro** can draw supported vector shapes from its package database. The 400 × 300 example matched the saved rendering.
* **Krita** handles additional SVG gradient and clipping data. **SAI 2** skips empty placeholder layers after checking the records for content.

For 277 copies with a saved reference, the [colour comparison](../tools/stage62_colours.cpp) averaged the RGB values of a 32 × 32 grid over white. Median absolute error was 0.056 on a 0–255 scale. The 18 new displays had median error 9.88, ranging from 0 to 120.59. Only four new displays had the same canvas size as the reference. In Sketch case 1166, a 1,000 × 800 artboard differs from the saved 2,048 × 780 overview. The test measures broad colour and layout differences. It cannot certify typography or full visual fidelity. Saved representations keep their existing priority on the originals.

## VVC in HEIF

[Intra decoding](../src/vvc_intra.inc) now handles explicit multiple transform selection with DST-VII and DCT-VIII in either direction for supported 4 to 32 sample sizes. The decoder tracks quantization groups, signed QP deltas, wraparound and the corresponding chroma and deblocking parameters. The new tests include 148 transform and 128 delta-QP vectors. Their planes matched an independent FFmpeg decode sample for sample.

The [portable replay](../tools/stage92_vvc_portability.cpp) covers [845 generated inputs](../tests/stage92-vvc.hex) and one publicly available still. The four release systems reproduced all [846 reference records](stage92-vvc-display.csv) including 46,874,512 plane samples, display fingerprints and five thumbnails. All 570 earlier records remained unchanged. Real-world VVC coverage remains small. This supports selected single-layer, single-tile, single-slice IDR stills. Inter prediction, multiple tiles or slices, scaling lists and transform skip remain outside the supported set.

The [stream and memory test](stage92-shell-streams.csv) used the two versions of the [production replay](../tools/stage42_replay.cpp) with `--compare-memory`. Version 1.8.6 already decoded eight of the new test cases. Its total of 578 displays and complete thumbnail sets rose to 846, with identical pixels for all previously supported cases. On all 1,597 VVC and Rive inputs, each thumbnail request gave the same pixels or the same refusal with a stream as with the complete buffer.

The [timing check](stage92-vvc-timing.csv) covers four previously supported generated pictures. A local Linux x64 machine ran 20 pairs per picture, alternating version order. The figures give geometric means of the median elapsed times in milliseconds for each picture. Other tests shared the host during the first series. A [second series](stage92-vvc-repeat.csv) ran after the local replays finished. It used 48 pairs per input and balanced both version orders on each logical CPU. Both series checked identical decoded samples and thumbnail pixels.

| Generated VVC, 1,280 × 768 | Shared host, 20 pairs (ms) | Repeat, 48 pairs (ms) |
| --- | ---: | ---: |
| Full view | 20.936 → 22.396 (+6.98%) | 16.398 → 15.204 (-7.28%) |
| 96 px thumbnail | 21.780 → 20.674 (-5.08%) | 14.348 → 13.597 (-5.23%) |
| 128 px thumbnail | 20.461 → 20.215 (-1.20%) | 13.741 → 13.500 (-1.75%) |
| 256 px thumbnail | 21.796 → 19.030 (-12.69%) | 14.334 → 13.762 (-3.99%) |
| 512 px thumbnail | 26.465 → 28.446 (+7.49%) | 17.271 → 16.961 (-1.80%) |
| 1024 px thumbnail | 30.928 → 31.337 (+1.32%) | 21.238 → 21.225 (-0.06%) |

## Rive

The [reader](../src/rive.inc) handles additional bind parameters without losing the next record. It can display selected text runs with substitute glyphs and decode embedded JPEG, PNG and still WebP assets. Image data stays local to the scene. The renderer reuses immutable resources across frames. The supported subset draws the first artboard and selected linear animations. State machines, external dependencies, precise font metrics, advanced skinning and complex layouts can still be missing.

The [751-file sample](stage92-rive-samples.csv) covers 57 previous cases and 694 additional distinct files. The [probe](../tools/stage92_rive_probe.cpp) checks for visible variation in the first frame and an independently decoded 256 px thumbnail. A constant background alone does not pass.

| Measurement | 1.8.6 | 1.8.7 |
| --- | ---: | ---: |
| First frame returned | 384 | 474 |
| First frame with some opacity | 380 | 468 |
| Detail in both first frame and thumbnail | 325 | 424 |
| Middle or last frame differs from the first | 82 | 99 |

The number returning all five thumbnail sizes increased from 384 to 476, including uniform surfaces. Two more inputs rendered thumbnails than a full image. All 325 earlier detailed cases still show detail. Of these, 92 first-frame fingerprints changed as the reader drew additional content. Motion sampling misses changes that occur only between sample times. An image with visible detail can still be incomplete.

On Linux x64, the [additional replay](stage92-extra-artboards.csv) exercised all 99 newly detailed cases, including 42 with more than one frame. The [playback probe](../tools/stage90_rive_replay.cpp) used a test limit of 2,500 frames to accommodate a 2,444-frame sample. It compared against direct scalar rendering and checked presentation times and all five thumbnail sizes. Of 14,130 frame presentations, 814 were flagged as unchanged. Only 16 of these 99 cases showed motion on the decoded timeline.

The [original replay](stage92-artboards.csv) ran 39 artboards on Windows AMD64 and ARM64 and both Apple systems. It checked 1,961 frame presentations per host including loop boundaries, scalar comparisons and five thumbnails against the [replay manifest](stage92-rive.csv). The other 18 original Rive cases produced no supported display.

## Performance against 1.8.6

On Apple silicon, PNG and APNG checksums can use four independent hardware streams. The GIF decoder handles additional pairs of dictionary phrases up to 64 bytes on the vector path. The VP8 colour conversion takes the high half of the scaled NEON product with an exact integer correction. CPV-2 is still the default. The benchmark inputs, scoring and CPV-3 have not changed.

Higher throughput and scores are better. Lower times and memory are better. Compare versions within one host. Measurements on hosted virtual machines vary and include both speedups and slowdowns.

| Host | CPU reported by worker | Photo score | Thumbnail score | Animation score | Overall score | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V45 96-Core Processor | 31708.6 → 32947.9 (+3.91%) | 53293.1 → 55118.4 (+3.43%) | 201906.5 → 202211.4 (+0.15%) | 40186.0 → 41588.3 (+3.49%) | 538.1 → 538.5 (+0.08%) |
| Windows ARM64 | Cobalt 100 | 28403.2 → 28192.5 (-0.74%) | 36864.4 → 36880.0 (+0.04%) | 190504.0 → 190085.3 (-0.22%) | 35260.3 → 35046.9 (-0.61%) | 541.8 → 542.8 (+0.20%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 37953.5 → 36363.3 (-4.19%) | 53908.7 → 50973.6 (-5.44%) | 168239.0 → 195322.8 (+16.10%) | 45586.8 → 44469.2 (-2.45%) | 801.7 → 798.4 (-0.41%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 46725.1 → 49106.6 (+5.10%) | 50242.3 → 57626.7 (+14.70%) | 227974.1 → 219914.4 (-3.54%) | 55114.6 → 57893.4 (+5.04%) | 909.6 → 909.7 (+0.01%) |

The release workers ran the same [CPV-2 profile](stage92-scores.csv) twice per build in ABBA order. The [28 workloads](stage92-performance.csv) report GPix/s, medians and tail latency. The macOS 26 photo score changed by **-2.72%** across three independent series.

A separate [four-pair series](stage92-apple-repeat.csv) ran on both Apple systems.

| System | Photo score | Thumbnail score | Animation score | Overall score |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | 41651 → 40093 (-3.74%) | 59231 → 56849 (-4.02%) | 180710 → 171275 (-5.22%) | 49933 → 47941 (-3.99%) |
| macOS 26 arm64 | 49838 → 47542 (-4.61%) | 61188 → 55760 (-8.87%) | 254996 → 257587 (+1.02%) | 59783 → 57160 (-4.39%) |

A [third worker](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53327902935) ran [eight pairs of the complete suite](stage92-apple-suite.csv) in balanced order, with each version going first four times. The last column gives the geometric mean of the three ratios of host means. Each machine gets equal weight. It is a summary of these virtual machines. The CPV-2 scoring formula remains unchanged.

| Score | Release run | Independent run | Third run | Wins out of 8 on third host | Mean change across hosts |
| --- | ---: | ---: | ---: | ---: | ---: |
| Photo | 46725 → 49107 (+5.10%) | 49838 → 47542 (-4.61%) | 48581 → 44609 (-8.18%) | 4 | -2.72% |
| Thumbnail | 50242 → 57627 (+14.70%) | 61188 → 55760 (-8.87%) | 58401 → 54333 (-6.97%) | 1 | -0.93% |
| Animation | 227974 → 219914 (-3.54%) | 254996 → 257587 (+1.02%) | 252600 → 220959 (-12.53%) | 3 | -5.18% |
| Overall | 55115 → 57893 (+5.04%) | 59783 → 57160 (-4.39%) | 58283 → 53297 (-8.55%) | 3 | -2.80% |


The macOS 26 thumbnail and animation scores changed by **-0.93%** and **-5.18%**. The [per-workload measurements](stage92-apple-suites-by-case.csv) separate the full suite from the isolated pairs. A throughput score is distinct from elapsed time on individual files.

### Paired Apple measurements

To separate timing variation from the effect of changed code, [two further workers](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174527) alternated versions for each of the [28 workloads](stage92-apple-workloads.csv). Each input was generated before timing. The two persistent processes executed one at a time. Two warmups were followed by eight blocks in AB, BA, BA, AB order. All 1,792 measured pairs agreed on output digests. Overlapping cases also matched the earlier probes. The following numbers give the geometric mean of per-input median times in milliseconds. They describe individual operations. CPV-2 overall uses the original suite scoring and run order.

| Host | 15 photos | 10 thumbnails | 3 animations |
| --- | ---: | ---: | ---: |
| macOS 15 arm64 | 36.236 → 36.213 (-0.06%) | 12.596 → 12.884 (+2.29%) | 5.980 → 5.795 (-3.09%) |
| macOS 26 arm64 | 26.878 → 26.681 (-0.73%) | 11.378 → 11.260 (-1.03%) | 4.701 → 4.587 (-2.43%) |

The following paired medians in milliseconds show the AVIF cases that exercise the AV1 path alongside individual animations. These operations do not have the same weight in the overall score.

| Case | macOS 15 | macOS 26 |
| --- | ---: | ---: |
| AVIF 4 MP 8-bit | 101.915 → 106.544 (+4.54%) | 95.523 → 96.998 (+1.54%) |
| AVIF 12 MP 10-bit | 212.040 → 226.210 (+6.68%) | 192.774 → 190.723 (-1.06%) |
| AVIF 256 px | 103.924 → 103.612 (-0.30%) | 97.475 → 99.183 (+1.75%) |
| GIF 800 x 600 | 1.237 → 1.167 (-5.72%) | 1.257 → 1.125 (-10.45%) |
| Animated WebP 1080p | 9.516 → 9.280 (-2.48%) | 4.442 → 4.606 (+3.71%) |
| APNG 1080p | 18.157 → 17.976 (-1.00%) | 18.620 → 18.623 (+0.02%) |

### Thumbnail and animation order check

The three CPV-2 series varied across hosts. A [separate run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53329197945) on macOS 26.7.3 repeated all ten thumbnails and three animations with four fresh process pairs. The input order ran forward, backward, backward and forward. The build started first also alternated. Each session had two warmups followed by 32 measured pairs per case, with both builds running sequentially. Every input and output fingerprint matched the earlier 28-case comparison. The [1,664 recorded pairs](stage92-balanced.csv) are a separate latency test. They do not alter the full-suite scores.

| Case | Median, ms | p95, ms | Faster pairs out of 128 |
| --- | ---: | ---: | ---: |
| JPEG 256 px | 10.167 → 10.197 (+0.29%) | 11.729 → 11.610 (-1.02%) | 67 |
| PNG 256 px | 30.109 → 29.878 (-0.77%) | 32.271 → 31.746 (-1.63%) | 78 |
| WebP 256 px | 57.648 → 57.535 (-0.20%) | 63.973 → 63.372 (-0.94%) | 63 |
| HEIC 256 px | 42.887 → 42.590 (-0.69%) | 47.201 → 48.047 (+1.79%) | 68 |
| AVIF 256 px | 70.620 → 70.586 (-0.05%) | 80.594 → 81.441 (+1.05%) | 72 |
| JPEG XL 256 px | 11.305 → 11.235 (-0.62%) | 14.243 → 15.381 (+7.99%) | 79 |
| GIF 256 px | 0.093 → 0.093 (-0.16%) | 0.137 → 0.128 (-6.21%) | 89 |
| Animated WebP 256 px | 0.935 → 0.939 (+0.43%) | 1.216 → 1.340 (+10.15%) | 53 |
| APNG 256 px | 3.440 → 3.428 (-0.35%) | 5.830 → 6.866 (+17.77%) | 77 |
| BMP 256 px | 3.177 → 3.142 (-1.10%) | 3.924 → 3.896 (-0.71%) | 63 |
| GIF 800 x 600 | 0.632 → 0.628 (-0.64%) | 1.117 → 0.910 (-18.51%) | 65 |
| Animated WebP 1080p | 2.254 → 2.234 (-0.86%) | 3.325 → 3.499 (+5.22%) | 68 |
| APNG 1080p | 10.070 → 9.701 (-3.66%) | 13.291 → 14.534 (+9.35%) | 89 |
| Geometric mean of 10 thumbnail cases | 7.518 → 7.493 (-0.32%) | — | — |
| Geometric mean of 3 animation cases | 2.430 → 2.388 (-1.73%) | — | — |

## Regression

| System | Passed / registered |
| --- | ---: |
| [Windows x64 (AMD64)](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174466) | 243 / 243 |
| [Windows ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174466) | 243 / 243 |
| [macOS 15 arm64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174438) | 239 / 239 |
| [Linux x64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174466) | 237 / 237 |
| [Linux ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174466) | 237 / 237 |
| [macOS 26 arm64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174672) | 239 / 239 |


The six systems ran 1,438 registered tests. Each Linux architecture ran 24 further cases under AddressSanitizer and UndefinedBehaviorSanitizer. A local Linux x64 Release build passed all 237 tests registered with the locally available tools.

* The [200 JPEGs](stage92-full.csv) matched reference output at full scale, including one previously partial case. All [five thumbnail sizes](stage92-jpeg.csv) matched the previous fingerprints. The 100 intact photo cases and the ten largest examples are timed separately below.
* The four animation shards checked 1,864 GIF, WebP and APNG files over 112,439 frames. The [112 animated FLIF fixtures](stage92-flif.csv) reproduced 320 expected frames. [Motion controls](stage92-motion-controls.csv) compare SVGZ and Lottie rendering across releases.
* All 1,443 vector cases and 111 SVGA cases passed. The [264 AVC sequences](stage92-avc.csv) reproduced 1,328 frames of reference Y, Cb and Cr data.
* The public compatibility test verified 2,651 of 2,736 expected outcomes, including expected refusals and partial displays. The first run verified 2,410. [Local rechecks](stage92-public-rechecks.csv) include alternate sources. The other 85 inputs were unavailable. They are excluded from passes.

The [four comparison jobs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174979) reproduced the same output or refusal on every one of the [387 AVIF, HEIC and JPEG XL inputs](stage92-pixels.csv) against 1.8.6 and the scalar path. Of these, 372 opened, 373 returned all five sizes and 38 completed a multi-frame cycle. Six HEIC and nine JPEG XL files returned no first image in both versions.

| Kind | Inputs | First image | Five sizes | Cycles | Frames | Matches 1.8.6 | Matches scalar |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| AVIF | 100 | 100 | 100 | 9 | 124 | 100 | 100 |
| HEIC | 187 | 181 | 182 | 21 | 632 | 187 | 187 |
| JXL | 100 | 91 | 91 | 8 | 176 | 100 | 100 |

The [technical replay](stage92-planes.csv) covered 1,444 inputs including 106 ND2 files. Of these, 1,226 rendered all indexed planes, 26 had no pixel data and 192 could not be rendered. The 30,531 decoded planes retained their previous image and thumbnail fingerprints. All 1,443 [stream outcomes](stage92-stream.csv) matched the previous release.

The [sensor inventory](stage92-sensors.csv) covers all **530 records** (529 distinct inputs across 13 formats). All 256 px thumbnails, image dimensions and full views matched 1.8.6. The [seven mobile DNG references](../tools/stage90_colour.py) retain the reviewed rendering from 1.8.6. For the eight records without a historical sensor digest, unpacked samples were compared to a rebuilt 1.8.6.

The [original inventory](stage80-sensors.csv) identifies each file by length and SHA-256. The comparison combines local runs and a [230-record supplementary replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174562) using [native sensor and view probes](../tools/stage82_sensors.py). Previously retained files were used where available. The counts overlap the timed and public sets.

The [capture replay](stage92-capture-replay.csv) covers 292 distinct public files in 14 formats from Photography Blog and GitHub. Both native versions produced full sensor output and a 256 px thumbnail for every file. All unpacked sensor digests and thumbnails matched 1.8.6. Full-view fingerprints also agreed for every file. Sensor agreement alone does not establish the accuracy of a camera colour rendering.

The [older RAW collection](stage92-legacy.csv) supplied 846 available originals. Each decoded sensor plane matched its stored sample reference including the specified optical border exclusions. The other 154 sources were unavailable. These collections overlap.

The [57 additional camera files](stage92-additional.csv) were compared with the scalar reader and prior release. The [49 timed originals](stage92-camera-comparison.csv) were measured on each release system. Image timings and thumbnail timings use different operations.

| Host | Large JPEG decode, ms | Large JPEG 256 px, ms | RAW image, ms | RAW 256 px, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 152.156 → 152.345 (+0.12%) | 31.092 → 31.111 (+0.06%) | 254.564 → 256.031 (+0.58%) | 13.611 → 13.619 (+0.05%) |
| Windows ARM64 | 176.035 → 176.042 (+0.00%) | 28.943 → 28.952 (+0.03%) | 154.212 → 152.879 (-0.86%) | 12.492 → 12.515 (+0.18%) |
| macOS 15 arm64 | 124.938 → 124.192 (-0.60%) | 39.885 → 38.278 (-4.03%) | 237.561 → 229.432 (-3.42%) | 11.988 → 12.624 (+5.31%) |
| macOS 26 arm64 | 142.992 → 139.803 (-2.23%) | 44.274 → 40.825 (-7.79%) | 218.590 → 217.667 (-0.42%) | 12.038 → 11.339 (-5.81%) |

| Host | iPhone 12 Pro, ms | iPhone 13 Pro, ms | Leica M11, ms | Galaxy S23 Ultra, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 278.08 → 288.63 (+3.79%) | 238.89 → 254.02 (+6.33%) | 697.25 → 698.32 (+0.15%) | 376.05 → 392.78 (+4.45%) |
| Windows ARM64 | 188.37 → 193.02 (+2.47%) | 163.19 → 164.00 (+0.49%) | 464.53 → 468.00 (+0.75%) | 201.68 → 204.79 (+1.54%) |
| macOS 15 arm64 | 252.66 → 260.90 (+3.26%) | 204.60 → 189.95 (-7.16%) | 852.06 → 870.41 (+2.15%) | 299.53 → 273.16 (-8.80%) |
| macOS 26 arm64 | 170.47 → 227.50 (+33.46%) | 179.63 → 176.55 (-1.72%) | 800.24 → 804.79 (+0.57%) | 430.62 → 315.67 (-26.69%) |

The [Apple repeat](stage92-mobile.csv) used 12 paired observations per file.

| Host | iPhone 12 Pro, ms | iPhone 13 Pro, ms | Leica M11, ms | Galaxy S23 Ultra, ms | 49 thumbnails, ms | Faster thumbs |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | 161.35 → 165.19 (+2.39%) | 147.07 → 148.12 (+0.71%) | 677.16 → 702.63 (+3.76%) | 259.70 → 278.18 (+7.11%) | 10.81 → 10.89 (+0.80%) | 22/49 |
| macOS 26 arm64 | 199.95 → 210.59 (+5.32%) | 177.71 → 171.44 (-3.53%) | 730.55 → 735.47 (+0.67%) | 252.45 → 254.11 (+0.66%) | 9.89 → 9.81 (-0.72%) | 32/49 |

| System | Z7 II 256 px, ms | Mavic 3 Pro 256 px, ms | D-Lux 7 256 px, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 5.154 → 5.152 (-0.03%) | 13.775 → 13.769 (-0.05%) | 14.243 → 14.271 (+0.19%) |
| Windows ARM64 | 4.553 → 4.541 (-0.27%) | 12.880 → 12.929 (+0.38%) | 16.137 → 16.172 (+0.21%) |
| macOS 15 arm64 | 3.267 → 3.189 (-2.39%) | 9.472 → 9.550 (+0.83%) | 10.745 → 12.753 (+18.68%) |
| macOS 26 arm64 | 2.955 → 3.642 (+23.21%) | 12.188 → 10.518 (-13.70%) | 10.534 → 10.634 (+0.95%) |

The [five additional camera cases](stage92-new-cameras.csv) use four observations per version in alternating order, with the median reported. The [inputs](../tests/stage90-cameras.jsonl) are pinned by length and SHA-256. The checks cover the unpacked samples, full output against a scalar control and five thumbnail sizes on every system. The timing columns below give full development time for the two builds in milliseconds. Both versions use the full sensor here.

| System | Leica D-Lux 7 | Nikon Z7 II | DJI Mavic 3 Pro | Canon EOS R50 | Hasselblad X1D-50c |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 136.54 → 136.31 (-0.17%) | 489.76 → 486.75 (-0.62%) | 1745.29 → 1751.08 (+0.33%) | 270.63 → 269.98 (-0.24%) | 424.04 → 422.62 (-0.33%) |
| Windows ARM64 | 71.45 → 72.90 (+2.02%) | 335.15 → 333.48 (-0.50%) | 1070.90 → 1044.17 (-2.50%) | 161.54 → 162.01 (+0.29%) | 284.34 → 284.87 (+0.19%) |
| macOS 15 arm64 | 128.30 → 120.97 (-5.71%) | 585.54 → 581.00 (-0.77%) | 1251.24 → 1273.51 (+1.78%) | 254.79 → 292.91 (+14.96%) | 382.41 → 354.30 (-7.35%) |
| macOS 26 arm64 | 131.29 → 122.62 (-6.60%) | 695.60 → 700.74 (+0.74%) | 1529.46 → 1369.59 (-10.45%) | 285.45 → 284.55 (-0.32%) | 373.64 → 346.88 (-7.16%) |

### First display with public originals

The [Apple replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174256) used separate processes for every request. Timing starts inside the [native helper](../tools/stage72_open.cpp) just before the viewer opens the file and ends when it has selected the first image. This includes reads and decoding. Process startup, hashing and display refresh are excluded. The OS file cache was left intact. Dimensions, the preview flag and a digest over all pixel bytes must match in both versions on the same host.

The [selection script](../tools/stage72_original.py) took the ten largest eligible files by byte length for each of six formats from the compatibility list. It timed eight alternating pairs per file. The second panel uses 100 JPEG, 100 PNG and 100 WebP originals from the existing holdout, with four alternating pairs per file. Both panels were fixed before timing. Rows show geometric means of file medians. A preview counts as a first image only. Downloads that failed digest or size verification cannot contribute to timings. [File-level comparisons](stage92-open.csv) identify each input and its outcome.

The two panels contain 360 distinct files. On both systems 358 opened with matching full-frame fingerprints, with no initial previews. The other two have expected partial results in the [compatibility updates](../tests/compatibility_updates.json). Both versions returned a partial image for tiger_3layer_3res_layer1.png and lossless_color_transform.webp, so both files are excluded from the timings. The WebP is three bytes shorter than the length recorded in its RIFF header.

| Apple host | Panel | File type | Timed / selected | Initial previews | First display, ms | Faster |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| 15.8.3 | large | JPG | 10/10 | 0 | 108.131 → 110.782 (+2.45%) | 4 |
| 15.8.3 | large | PNG | 9/10 | 0 | 9.674 → 9.580 (-0.97%) | 5 |
| 15.8.3 | large | WEBP | 9/10 | 0 | 8.973 → 8.780 (-2.16%) | 5 |
| 15.8.3 | large | HEIC | 10/10 | 0 | 728.556 → 734.544 (+0.82%) | 3 |
| 15.8.3 | large | AVIF | 10/10 | 0 | 308.469 → 308.193 (-0.09%) | 5 |
| 15.8.3 | large | JXL | 10/10 | 0 | 214.842 → 210.997 (-1.79%) | 5 |
| 15.8.3 | large | ALL | 58/60 | 0 | 94.686 → 94.442 (-0.26%) | 27 |
| 15.8.3 | original | JPEG | 100/100 | 0 | 4.429 → 4.414 (-0.33%) | 53 |
| 15.8.3 | original | PNG | 100/100 | 0 | 2.029 → 2.025 (-0.21%) | 51 |
| 15.8.3 | original | WEBP | 100/100 | 0 | 5.399 → 5.310 (-1.64%) | 55 |
| 15.8.3 | original | ALL | 300/300 | 0 | 3.647 → 3.620 (-0.73%) | 159 |
| 26.7.3 | large | JPG | 10/10 | 0 | 98.580 → 98.172 (-0.41%) | 6 |
| 26.7.3 | large | PNG | 9/10 | 0 | 10.487 → 10.301 (-1.78%) | 8 |
| 26.7.3 | large | WEBP | 9/10 | 0 | 10.009 → 10.230 (+2.20%) | 6 |
| 26.7.3 | large | HEIC | 10/10 | 0 | 802.734 → 819.990 (+2.15%) | 4 |
| 26.7.3 | large | AVIF | 10/10 | 0 | 290.942 → 284.124 (-2.34%) | 5 |
| 26.7.3 | large | JXL | 10/10 | 0 | 178.148 → 177.088 (-0.59%) | 7 |
| 26.7.3 | large | ALL | 58/60 | 0 | 93.544 → 93.398 (-0.16%) | 36 |
| 26.7.3 | original | JPEG | 100/100 | 0 | 4.224 → 4.219 (-0.11%) | 50 |
| 26.7.3 | original | PNG | 100/100 | 0 | 1.964 → 1.921 (-2.17%) | 53 |
| 26.7.3 | original | WEBP | 100/100 | 0 | 4.781 → 4.751 (-0.63%) | 48 |
| 26.7.3 | original | ALL | 300/300 | 0 | 3.410 → 3.377 (-0.97%) | 151 |

| Apple host | 100 JPEGs, ms | Faster files | 10 large JPEGs, ms | Faster large files |
| --- | ---: | ---: | ---: | ---: |
| macOS 26 | 4.224 → 4.219 (-0.11%) | 50/100 | 98.580 → 98.172 (-0.41%) | 6/10 |
| macOS 15 | 4.429 → 4.414 (-0.33%) | 53/100 | 108.131 → 110.782 (+2.45%) | 4/10 |

### Large JPEG and PNG buffers

The [four release systems](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174280) use the same 20 large JPEG and PNG originals. The [native probe](../tools/stage84_photos.cpp) decodes bytes in memory, checks the full image and separately measures a 256 px thumbnail from the source bytes. The time excludes disk I/O, process startup and fingerprinting. Results are geometric means of per-file medians from eight alternating pairs per input. Complete inputs must agree in both versions and with the scalar control on all four hosts. Cases with no complete result in either build are excluded. See the [measurements and pixel fingerprints](stage92-photo-codecs.csv). These are separate tests from first display.

| Host | Format | Complete | Decode, ms | 256 px thumbnail, ms |
| --- | --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | JPG | 10/10 | 152.156 → 152.345 (+0.12%) | 31.092 → 31.111 (+0.06%) |
| Windows x64 (AMD64) | PNG | 9/10 | 11.209 → 11.012 (-1.76%) | 11.137 → 11.058 (-0.71%) |
| Windows ARM64 | JPG | 10/10 | 176.035 → 176.042 (+0.00%) | 28.943 → 28.952 (+0.03%) |
| Windows ARM64 | PNG | 9/10 | 12.343 → 12.334 (-0.07%) | 11.700 → 11.699 (-0.01%) |
| macOS 15 arm64 | JPG | 10/10 | 124.938 → 124.192 (-0.60%) | 39.885 → 38.278 (-4.03%) |
| macOS 15 arm64 | PNG | 9/10 | 12.039 → 11.409 (-5.23%) | 12.143 → 12.105 (-0.31%) |
| macOS 26 arm64 | JPG | 10/10 | 142.992 → 139.803 (-2.23%) | 44.274 → 40.825 (-7.79%) |
| macOS 26 arm64 | PNG | 9/10 | 11.219 → 11.078 (-1.25%) | 11.866 → 11.291 (-4.84%) |

## Long sessions and folder navigation

The [native session test](../tests/stage85_tests.cpp) alternated 5,000 full opens and 5,000 thumbnails of JPEG, GIF, PNG and BMP images with 100 invalid requests. It compared dimensions and pixels across five thumbnail sizes. The [folder test](../tools/stage85_folder.cpp) created 10,000 supported names, 1,000 unrelated files and 100 directories with image suffixes. It checked both neighbours in both directions, wraparound, insertion and renaming.

The [navigation job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174406) ran 1.8.6, 1.8.7, 1.8.7, 1.8.6 on each runner. The paired columns give the medians of two first selections and 80 subsequent selections per version. The longer 1.8.7 session adds 10,000 selections after the initial 41. Times include selecting the next two paths. They exclude image loading. [Measurements](stage92-folders.json)

| Host | First selection, ms | Subsequent selections, ms | 1.8.7 long session median / p95, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 4.60285 → 4.85135 | 0.00080 → 0.00080 | 0.00070 / 0.00090 |
| Windows ARM64 | 18.80990 → 5.08595 | 0.00110 → 0.00100 | 0.00070 / 0.00080 |
| macOS 15 arm64 | 16.74700 → 17.27115 | 0.02856 → 0.02775 | 0.02542 / 0.06583 |
| macOS 26 arm64 | 23.75180 → 25.33405 | 0.03025 → 0.02358 | 0.02958 / 0.06375 |

On Apple silicon the viewer keeps one directory list for at most five seconds with a limit of 32,768 filenames and 1 MiB of name bytes. The first lookup still enumerates the directory. A file system event, directory identity change or expiry invalidates the list. Oversize or unwatched directories use the original bounded scan. The viewer avoids caching folders containing supported symbolic links.

The [follow-up job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174299) repeated the same test on fresh workers, alternating the builds in four ABBA sets. The [eight timings per build](stage92-navigation.csv) gave first-selection medians of 5.077 → 5.082 (+0.09%) ms on Windows ARM64 and 25.807 → 21.770 (-15.64%) ms on macOS 26. The initial observation remains in the table above. The folder probe and navigation code were unchanged.

### WebP and JPEG XL

The lossless WebP decoder reuses signed colour coefficients across each block. It can process independent scanlines in parallel. On ARM64 it uses NEON for the green additions and for saturating JPEG XL modular channels to bytes. For compatible integer JPEG XL planes the viewer computes the final transfer value once per possible code. Matrix ICC, HDR and associated-alpha processing still follow their own paths.

The [C++ probe](../tools/stage83_transforms.cpp) uses three deterministic 1,603 × 1,001 inputs. The first two measure decoding a VP8L payload with two colour transforms and a modular JPEG XL codestream. The last one isolates conversion from decoded 12-bit planes. It excludes entropy decoding. Each comparison uses the same input and complete output digest for 32 alternating pairs after two warm-ups. The table gives the median on each system. The [raw measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174445) and [digests](stage92-transforms.csv) are independent of CPV-2.

| Host | VP8L, ms | Modular JPEG XL, ms | 12-bit JPEG XL colour only, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 3.038 → 3.048 (+0.33%) | 3.821 → 3.801 (-0.53%) | 2.642 → 2.664 (+0.83%) |
| Windows ARM64 | 2.485 → 2.473 (-0.51%) | 4.094 → 3.931 (-3.97%) | 3.255 → 3.276 (+0.65%) |
| macOS 15 arm64 | 2.484 → 2.549 (+2.61%) | 2.664 → 2.655 (-0.36%) | 2.678 → 2.548 (-4.86%) |
| macOS 26 arm64 | 2.656 → 2.516 (-5.28%) | 3.636 → 3.620 (-0.45%) | 3.900 → 3.346 (-14.21%) |

### Thumbnail reduction in isolation

The [area probe](../tools/stage87_area.cpp) measures resizing an already decoded BGRA buffer. The first two inputs reduce 1,602 × 1,002 pixels to 801 × 501. The other two start at 1,501 × 999 with a 961 px long edge. Each pair covers opaque and varying alpha. Timing excludes input construction, hashing and file I/O. Each cell shows the two medians in ms over [32 alternating pairs](stage92-area.csv). The workers verify the input and full output digest, dimensions and transparency. These times exclude Quick Look and Explorer overhead.

| Host | Half size, opaque | Half size, alpha | Fractional, opaque | Fractional, alpha |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 1.607 → 1.605 (-0.15%) | 1.659 → 1.665 (+0.31%) | 2.711 → 2.749 (+1.42%) | 6.010 → 6.012 (+0.05%) |
| Windows ARM64 | 0.263 → 0.259 (-1.54%) | 0.404 → 0.407 (+0.63%) | 2.521 → 2.532 (+0.42%) | 3.564 → 3.568 (+0.10%) |
| macOS 15 arm64 | 0.480 → 0.474 (-1.27%) | 0.760 → 0.835 (+9.85%) | 3.778 → 3.771 (-0.18%) | 3.271 → 3.621 (+10.71%) |
| macOS 26 arm64 | 0.354 → 0.371 (+4.68%) | 0.453 → 0.633 (+39.59%) | 3.115 → 3.515 (+12.84%) | 5.358 → 4.924 (-8.10%) |

### JPEG XL on 100 public files

A [separate run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174206) on macOS 26.7.3 then used all 100 public JPEG XL inputs. The [native probe](../tools/stage87_jxl.cpp) starts with bytes in memory and measures the first decoded image and a separate 256 px thumbnail in the same process. Animation timing is excluded. Each process checks dimensions and full pixel fingerprints against a scalar decode. This excludes disk access, screen updates and fingerprinting. Each input contributes eight alternating pairs, with a fresh process for each build in each pair. The 9 unchanged refusals are excluded from the timings and retained in the [file-level results](stage92-mac-jxl.csv).

The table uses the geometric mean of per-file medians. A faster count compares medians for the same file. The last two rows partition the first row.

| Selection | Files timed | First image, ms | Faster | 256 px, ms | Faster |
| --- | ---: | ---: | ---: | ---: | ---: |
| All accepted inputs | 91 | 15.674 → 15.090 (-3.73%) | 58 | 12.069 → 11.594 (-3.94%) | 53 |
| Ten largest from the first-display test | 10 | 218.608 → 211.552 (-3.23%) | 6 | 172.277 → 163.837 (-4.90%) | 8 |
| Other accepted inputs | 81 | 11.321 → 10.892 (-3.79%) | 52 | 8.692 → 8.361 (-3.82%) | 45 |

## Viewer launch and focused timing

The [launch test](../tools/stage25_startup.py) opens the same generated 1920 × 1080 BMP in a fresh viewer process each time. Each job records the first launch of 1.8.6 and 1.8.7, then alternates them in five blocks of old, new, new, old. Windows measures the time to the window title containing the file name. The macOS measurement includes the full application self-test and exit. These are different operations. Compare versions only within a row. The first invocation can benefit from filesystem caching and is a single observation. [All launches](stage92-startup.json) are in milliseconds.

| Host | First, ms | Subsequent median, ms | Subsequent maximum, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 54.34 → 54.86 (+0.95%) | 53.02 → 51.83 (-2.23%) | 63.79 → 58.32 (-8.57%) |
| Windows ARM64 | 69.03 → 61.47 (-10.95%) | 57.84 → 58.64 (+1.39%) | 61.73 → 84.08 (+36.20%) |
| macOS 15 arm64 | 671.75 → 395.05 (-41.19%) | 215.95 → 178.75 (-17.23%) | 249.49 → 248.40 (-0.44%) |
| macOS 26 arm64 | 930.72 → 368.75 (-60.38%) | 655.01 → 418.53 (-36.10%) | 766.50 → 685.18 (-10.61%) |

The [focused decoder test](../tests/stage33_focus.cpp) ran twice per build. Each entry is the mean of the two process medians in milliseconds. Each workload produced one fingerprint across versions and architectures. [Inputs and fingerprints](stage92-repeat.json) accompany the table.

| Host | PNG thumbnail | HEIC thumbnail | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 32.954 → 33.765 (+2.46%) | 64.937 → 65.450 (+0.79%) | 1.416 → 1.467 (+3.60%) | 6.380 → 6.915 (+8.38%) | 16.581 → 16.896 (+1.90%) |
| Windows ARM64 | 62.492 → 62.637 (+0.23%) | 103.623 → 103.499 (-0.12%) | 1.662 → 1.624 (-2.30%) | 5.898 → 5.747 (-2.57%) | 23.342 → 23.240 (-0.44%) |
| macOS 15 arm64 | 35.256 → 36.321 (+3.02%) | 60.789 → 60.237 (-0.91%) | 1.442 → 1.221 (-15.36%) | 9.176 → 10.001 (+8.99%) | 23.846 → 23.133 (-2.99%) |
| macOS 26 arm64 | 40.043 → 47.742 (+19.23%) | 68.302 → 65.449 (-4.18%) | 1.122 → 1.112 (-0.88%) | 5.410 → 5.436 (+0.49%) | 27.483 → 26.245 (-4.50%) |

## Animation and thumbnail timing

[Real animations](stage92-real-motion.json) include 24 originals each for GIF, WebP and APNG. Measured loops exclude presentation sleeps.

| Host and input | Frames | Thumbnail, ms | First frame, ms | Loop, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 GIF | 1233 | 0.542 → 0.550 (+1.41%) | 5.327 → 5.266 (-1.14%) | 10.977 → 11.692 (+6.51%) |
| Windows AMD64 WEBP | 1267 | 7.203 → 7.325 (+1.70%) | 23.322 → 23.344 (+0.09%) | 107.033 → 107.247 (+0.20%) |
| Windows AMD64 APNG | 1692 | 0.860 → 0.871 (+1.38%) | 49.994 → 50.621 (+1.25%) | 51.051 → 51.686 (+1.24%) |
| Windows AMD64 ALL | 4192 | 1.497 → 1.520 (+1.50%) | 18.382 → 18.394 (+0.06%) | 39.145 → 40.168 (+2.61%) |
| Windows ARM64 GIF | 1233 | 0.423 → 0.408 (-3.42%) | 2.537 → 2.513 (-0.96%) | 4.707 → 4.720 (+0.26%) |
| Windows ARM64 WEBP | 1267 | 4.198 → 4.011 (-4.46%) | 10.428 → 9.999 (-4.12%) | 38.478 → 36.976 (-3.90%) |
| Windows ARM64 APNG | 1692 | 0.758 → 0.753 (-0.60%) | 38.571 → 38.029 (-1.41%) | 39.382 → 38.840 (-1.38%) |
| Windows ARM64 ALL | 4192 | 1.104 → 1.072 (-2.84%) | 10.068 → 9.850 (-2.17%) | 19.250 → 18.925 (-1.69%) |
| macOS 15 GIF | 1233 | 0.260 → 0.256 (-1.38%) | 1.551 → 1.442 (-7.05%) | 4.582 → 4.489 (-2.03%) |
| macOS 15 WEBP | 1267 | 3.479 → 3.460 (-0.54%) | 12.111 → 11.952 (-1.31%) | 56.904 → 55.701 (-2.11%) |
| macOS 15 APNG | 1692 | 0.611 → 0.597 (-2.33%) | 36.952 → 36.500 (-1.22%) | 37.493 → 37.039 (-1.21%) |
| macOS 15 ALL | 4192 | 0.820 → 0.809 (-1.42%) | 8.854 → 8.568 (-3.23%) | 21.382 → 21.000 (-1.79%) |
| macOS 26 GIF | 1233 | 0.227 → 0.224 (-1.01%) | 1.221 → 1.141 (-6.58%) | 4.187 → 4.109 (-1.86%) |
| macOS 26 WEBP | 1267 | 2.760 → 2.736 (-0.88%) | 11.617 → 10.886 (-6.30%) | 50.723 → 49.561 (-2.29%) |
| macOS 26 APNG | 1692 | 0.639 → 0.618 (-3.31%) | 42.614 → 42.480 (-0.31%) | 43.294 → 43.155 (-0.32%) |
| macOS 26 ALL | 4192 | 0.737 → 0.724 (-1.74%) | 8.456 → 8.080 (-4.44%) | 20.949 → 20.636 (-1.49%) |

| Host and input | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| Windows AMD64 GIF | 2.206 → 2.160 (-2.06%) | 2.394 → 2.349 (-1.88%) | 17 |
| Windows AMD64 WebP | 9.878 → 9.929 (+0.51%) | 12.301 → 12.602 (+2.45%) | 12 |
| Windows AMD64 APNG | 26.608 → 25.720 (-3.34%) | 34.237 → 32.968 (-3.71%) | 27 |
| Windows ARM64 GIF | 1.661 → 1.637 (-1.47%) | 2.033 → 1.857 (-8.63%) | 20 |
| Windows ARM64 WebP | 6.029 → 5.981 (-0.80%) | 8.394 → 10.365 (+23.48%) | 16 |
| Windows ARM64 APNG | 31.712 → 31.700 (-0.04%) | 42.711 → 47.361 (+10.89%) | 17 |

## Apple file provider and viewer on original files

The [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174438) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174672) jobs launched a fresh native helper for each input, build and trial in balanced order. The [probe](../tools/stage76_mac.cpp) calls the same file provider as the Quick Look extension. It times 256 px, an immediate repeat, then 96, 128, 512 and 1,024 px. File reads are included. The operating system file cache was not flushed. Finder, extension start-up and physical scanout are outside these numbers. Each animation then goes through the viewer with native row packing. Timing includes preparing and advancing one entire loop, excluding scheduled sleeps and verification. All six thumbnails and every displayed frame and delay contribute to the digest.

The [input selector](../tools/stage76_mac.py) checks lengths and SHA-256 on the 40 public inputs. The table uses geometric means of four-trial per-file medians in ms. The p95 column pools all first requests in the row. Peak resident memory in MiB covers the entire process for that file. [Per-file results](stage92-provider.json) include all timed sizes.

| Host | Public files | First 256 px, ms | First p95, ms | Repeat, ms | First frame, ms | Loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 8 HEIC | 56.090 → 54.803 (-2.3%) | 1203.441 → 1060.493 (-11.9%) | 23.512 → 23.288 (-1.0%) | — | — | 122.5 → 123.8 (+1.1%) |
| macOS 15 | 8 JPEG XL | 168.276 → 167.065 (-0.7%) | 458.930 → 527.895 (+15.0%) | 0.233 → 0.248 (+6.5%) | — | — | 73.9 → 73.7 (-0.3%) |
| macOS 15 | 12 WebP | 2.291 → 2.243 (-2.1%) | 8.810 → 6.108 (-30.7%) | 0.074 → 0.078 (+5.2%) | 7.902 → 8.132 (+2.9%) | 48.150 → 47.087 (-2.2%) | 25.7 → 25.9 (+0.9%) |
| macOS 15 | 12 APNG | 0.699 → 0.702 (+0.5%) | 1.477 → 0.832 (-43.7%) | 0.031 → 0.031 (-0.1%) | 34.368 → 34.123 (-0.7%) | 34.937 → 34.660 (-0.8%) | 20.5 → 20.4 (-0.3%) |
| macOS 26 | 8 HEIC | 68.115 → 74.852 (+9.9%) | 1190.711 → 1469.800 (+23.4%) | 27.535 → 26.886 (-2.4%) | — | — | 102.7 → 102.8 (+0.0%) |
| macOS 26 | 8 JPEG XL | 176.545 → 185.033 (+4.8%) | 632.996 → 611.322 (-3.4%) | 0.338 → 0.310 (-8.2%) | — | — | 70.6 → 70.4 (-0.3%) |
| macOS 26 | 12 WebP | 2.289 → 2.234 (-2.4%) | 4.911 → 5.146 (+4.8%) | 0.085 → 0.081 (-5.3%) | 6.761 → 6.617 (-2.1%) | 35.329 → 35.061 (-0.8%) | 23.4 → 23.1 (-1.3%) |
| macOS 26 | 12 APNG | 0.791 → 0.829 (+4.8%) | 1.411 → 1.201 (-14.9%) | 0.040 → 0.042 (+6.0%) | 39.074 → 39.374 (+0.8%) | 39.766 → 40.139 (+0.9%) | 21.5 → 21.5 (+0.0%) |

### Fixed inputs in the same file provider

The four CPV-2 inputs were generated in a separate process and used as files in the same test. A new helper was launched for each trial. Values are medians.

| Host | Input | First 256 px, ms | Immediate repeat, ms | Whole loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | HEIC | 70.607 → 66.706 (-5.5%) | 0.151 → 0.192 (+27.3%) | — | 109.3 → 108.9 (-0.4%) |
| macOS 15 | JPEG XL | 26.508 → 25.500 (-3.8%) | 0.248 → 0.117 (-52.9%) | — | 56.0 → 52.0 (-7.2%) |
| macOS 15 | WebP | 3.021 → 3.202 (+6.0%) | 1.476 → 1.703 (+15.4%) | 4.096 → 3.963 (-3.2%) | 57.5 → 57.5 (+0.1%) |
| macOS 15 | APNG | 4.781 → 5.579 (+16.7%) | 0.104 → 0.120 (+15.5%) | 19.397 → 19.992 (+3.1%) | 40.7 → 40.7 (+0.1%) |
| macOS 26 | HEIC | 102.956 → 99.544 (-3.3%) | 0.181 → 0.124 (-31.7%) | — | 57.3 → 57.3 (-0.0%) |
| macOS 26 | JPEG XL | 29.500 → 32.321 (+9.6%) | 0.311 → 0.229 (-26.5%) | — | 29.6 → 29.6 (+0.1%) |
| macOS 26 | WebP | 5.269 → 3.816 (-27.6%) | 2.298 → 2.218 (-3.5%) | 4.543 → 4.577 (+0.7%) | 58.3 → 58.4 (+0.2%) |
| macOS 26 | APNG | 7.155 → 7.764 (+8.5%) | 0.234 → 0.202 (-13.4%) | 22.506 → 24.486 (+8.8%) | 40.9 → 41.0 (+0.2%) |

### Isolated first request

The [fresh-process test](../tools/stage78_first.py) made one 256 px request in each new [native worker](../tools/stage78_first.cpp). Timing begins inside the process before opening the file. It excludes executable launch, Finder scheduling and display. Each version ran eight times per file in balanced order. The result includes file access and decoding, with no previous thumbnails in the process. The operating system may have cached file bytes. The two versions agreed on the dimensions, alpha and pixel digest of every pair. The [same test](../tools/stage78_first.py) compared eight cached sizes with fresh stream decodes byte for byte. See the [per-file measurements](stage92-first.json).

The figures use the geometric mean of per-file medians. The 95th percentile pools all observations in each row. This set contains HEIC, JPEG XL, animated WebP and APNG.

| System and input | Files | First request, ms | p95, ms | Faster file medians |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 HEIC | 8 | 61.744 → 62.844 (+1.78%) | 1104.804 → 1087.512 (-1.57%) | 5 |
| macOS 15 JXL | 8 | 165.925 → 160.573 (-3.23%) | 445.420 → 449.160 (+0.84%) | 4 |
| macOS 15 WEBP | 12 | 2.359 → 2.348 (-0.49%) | 4.758 → 6.769 (+42.27%) | 7 |
| macOS 15 APNG | 12 | 0.718 → 0.714 (-0.64%) | 0.898 → 1.066 (+18.72%) | 7 |
| macOS 15 ALL | 40 | 7.427 → 7.380 (-0.64%) | 512.743 → 567.694 (+10.72%) | 23 |
| macOS 26 HEIC | 8 | 68.586 → 69.544 (+1.40%) | 971.320 → 1016.193 (+4.62%) | 3 |
| macOS 26 JXL | 8 | 162.850 → 166.729 (+2.38%) | 513.044 → 495.806 (-3.36%) | 2 |
| macOS 26 WEBP | 12 | 2.105 → 2.058 (-2.22%) | 4.349 → 4.252 (-2.22%) | 9 |
| macOS 26 APNG | 12 | 0.730 → 0.753 (+3.23%) | 1.064 → 1.316 (+23.73%) | 4 |
| macOS 26 ALL | 40 | 7.337 → 7.413 (+1.03%) | 515.505 → 527.266 (+2.28%) | 18 |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.8.6 and B is 1.8.7. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage92-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174438)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 11.600 → 12.001 (+3.5%) | 11.397 → 12.592 (+10.5%) | 13.224 → 16.126 (+21.9%) | 2 |
| PNG | 34.693 → 38.865 (+12.0%) | 31.270 → 32.826 (+5.0%) | 47.167 → 46.734 (-0.9%) | 3 |
| WebP | 86.712 → 80.919 (-6.7%) | 81.778 → 82.122 (+0.4%) | 98.208 → 92.667 (-5.6%) | 5 |
| HEIC | 62.850 → 54.614 (-13.1%) | 54.447 → 58.679 (+7.8%) | 71.603 → 70.394 (-1.7%) | 2 |
| AVIF | 86.800 → 84.286 (-2.9%) | 85.951 → 90.890 (+5.7%) | 114.279 → 116.178 (+1.7%) | 1 |
| JPEG XL | 24.633 → 25.714 (+4.4%) | 23.381 → 23.793 (+1.8%) | 31.326 → 29.471 (-5.9%) | 2 |
| GIF | 0.206 → 0.182 (-11.9%) | 0.102 → 0.131 (+28.4%) | 0.185 → 0.307 (+66.2%) | 2 |
| Animated WebP | 2.356 → 2.320 (-1.5%) | 2.167 → 2.334 (+7.7%) | 3.664 → 3.981 (+8.6%) | 3 |
| APNG | 4.725 → 4.569 (-3.3%) | 4.658 → 4.512 (-3.1%) | 9.140 → 7.282 (-20.3%) | 6 |
| BMP | 4.853 → 5.025 (+3.5%) | 4.380 → 4.516 (+3.1%) | 8.220 → 8.597 (+4.6%) | 5 |
| **Geometric mean** | 11.798 → 11.577 (-1.9%) | 10.370 → 11.037 (+6.4%) | 15.497 → 16.255 (+4.9%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174672)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 12.386 → 12.302 (-0.7%) | 12.221 → 12.355 (+1.1%) | 17.265 → 13.672 (-20.8%) | 3 |
| PNG | 35.254 → 35.774 (+1.5%) | 36.457 → 34.574 (-5.2%) | 45.556 → 41.711 (-8.4%) | 5 |
| WebP | 80.271 → 74.782 (-6.8%) | 72.249 → 73.512 (+1.7%) | 84.826 → 78.803 (-7.1%) | 5 |
| HEIC | 63.487 → 60.529 (-4.7%) | 50.275 → 51.087 (+1.6%) | 68.738 → 64.678 (-5.9%) | 4 |
| AVIF | 92.156 → 84.173 (-8.7%) | 86.710 → 82.642 (-4.7%) | 116.942 → 93.292 (-20.2%) | 4 |
| JPEG XL | 19.675 → 21.486 (+9.2%) | 19.728 → 17.735 (-10.1%) | 23.642 → 24.371 (+3.1%) | 4 |
| GIF | 0.170 → 0.160 (-6.1%) | 0.104 → 0.108 (+3.8%) | 0.128 → 0.142 (+11.1%) | 3 |
| Animated WebP | 2.202 → 2.141 (-2.8%) | 1.963 → 1.911 (-2.7%) | 2.313 → 2.471 (+6.8%) | 3 |
| APNG | 4.782 → 4.604 (-3.7%) | 4.698 → 4.668 (-0.6%) | 5.923 → 5.544 (-6.4%) | 3 |
| BMP | 4.848 → 3.911 (-19.3%) | 4.712 → 4.066 (-13.7%) | 5.439 → 6.028 (+10.8%) | 4 |
| **Geometric mean** | 11.337 → 10.831 (-4.5%) | 10.224 → 9.914 (-3.0%) | 12.828 → 12.271 (-4.3%) | |

## Frame retention on Apple silicon

The [retention test](stage92-held.json) includes decoder work and frame handoff while retaining published images.

| System | Input | Decode, ms | Advance and publish, ms | Total median, ms | Total p95, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | JPEG | 33.613 → 33.489 (-0.37%) | — | 33.613 → 33.489 (-0.37%) | 44.073 → 38.103 (-13.55%) |
| macOS 15 | PNG | 38.317 → 34.385 (-10.26%) | — | 38.317 → 34.385 (-10.26%) | 59.272 → 58.380 (-1.51%) |
| macOS 15 | WebP | 78.892 → 76.559 (-2.96%) | — | 78.892 → 76.559 (-2.96%) | 132.785 → 108.504 (-18.29%) |
| macOS 15 | GIF | 1.825 → 1.744 (-4.39%) | 0.023 → 0.023 (+0.46%) | 1.848 → 1.781 (-3.67%) | 2.373 → 2.914 (+22.83%) |
| macOS 15 | Animated WebP | 3.768 → 3.846 (+2.06%) | 9.739 → 9.904 (+1.70%) | 13.137 → 13.645 (+3.87%) | 21.779 → 20.796 (-4.51%) |
| macOS 15 | APNG | 19.333 → 19.159 (-0.90%) | 8.771 → 8.632 (-1.59%) | 28.506 → 28.308 (-0.69%) | 36.568 → 35.420 (-3.14%) |
| macOS 26 | JPEG | 32.196 → 33.622 (+4.43%) | — | 32.196 → 33.622 (+4.43%) | 46.929 → 42.560 (-9.31%) |
| macOS 26 | PNG | 44.091 → 43.467 (-1.42%) | — | 44.091 → 43.467 (-1.42%) | 56.387 → 53.083 (-5.86%) |
| macOS 26 | WebP | 83.755 → 87.100 (+3.99%) | — | 83.755 → 87.100 (+3.99%) | 111.190 → 104.484 (-6.03%) |
| macOS 26 | GIF | 1.060 → 0.855 (-19.36%) | 0.030 → 0.028 (-5.21%) | 1.102 → 0.882 (-19.94%) | 1.475 → 1.532 (+3.91%) |
| macOS 26 | Animated WebP | 7.285 → 6.691 (-8.15%) | 5.245 → 5.382 (+2.62%) | 12.585 → 11.788 (-6.34%) | 19.519 → 15.098 (-22.65%) |
| macOS 26 | APNG | 24.484 → 24.293 (-0.78%) | 5.269 → 5.314 (+0.85%) | 29.528 → 30.708 (+4.00%) | 52.956 → 39.610 (-25.20%) |

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage92-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174438) | GIF | 2.186 → 2.004 (-8.3%) | 3.169 → 4.143 (+30.7%) | 0.035 → 0.030 (-12.1%) | 4 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174438) | WebP | 10.052 → 10.160 (+1.1%) | 14.210 → 12.195 (-14.2%) | 5.929 → 5.798 (-2.2%) | 4 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174438) | APNG | 24.461 → 26.148 (+6.9%) | 57.340 → 40.019 (-30.2%) | 5.766 → 5.700 (-1.1%) | 3 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174672) | GIF | 1.060 → 1.141 (+7.7%) | 2.030 → 1.865 (-8.1%) | 0.053 → 0.044 (-17.6%) | 4 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174672) | WebP | 10.562 → 10.527 (-0.3%) | 14.303 → 14.316 (+0.1%) | 4.024 → 4.040 (+0.4%) | 4 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174672) | APNG | 29.651 → 24.879 (-16.1%) | 41.808 → 37.917 (-9.3%) | 4.071 → 3.610 (-11.3%) | 5 |

## Installers and verification

The standalone packages were compiled for Windows x64 (AMD64), Windows ARM64 and Apple silicon. The release uses the package built on macOS 26 with a macOS 15.0 minimum. Both Mac versions tested the same installer. The [installation tests](stage92-lifecycle.json) covered installing 1.8.6, upgrading to the candidate, running the viewer and removing it on all four release systems. Windows installers and the macOS package are unsigned. The macOS application uses an ad hoc signature and has no Apple notarization.

The [original eight-pair job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174641) could not acquire a runner. A separate [run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53327902935) required macOS 26 and arm64 on the default Apple image. Its revision differed from the candidate only in workflow definitions and the source README. The original release and regression builds used the dedicated OS labels. Several capacity cancellations were retried before all required measurements and installer checks finished.

| Workflow | GitHub Actions run |
| --- | ---: |
| balanced | [53329197945](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53329197945) |
| cameras | [53317174278](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174278) |
| corpus | [53317174240](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174240) |
| folders | [53317174406](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174406) |
| independent | [53317174446](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174446) |
| install | [53325839564](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53325839564) |
| interleave | [53317174470](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174470) |
| jxl | [53317174206](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174206) |
| loops | [53317174561](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174561) |
| mac15 | [53317174438](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174438) |
| mac26 | [53317174672](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174672) |
| main | [53317174466](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174466) |
| mobile | [53317174231](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174231) |
| motionwin | [53317174249](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174249) |
| navigation | [53317174299](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174299) |
| opening | [53317174256](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174256) |
| paired | [53317174527](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174527) |
| photos | [53317174280](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174280) |
| pixels | [53317174979](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174979) |
| rive | [53317174339](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174339) |
| sanitized | [53317174229](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174229) |
| sensors | [53317174562](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174562) |
| source | [53317174674](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174674) |
| suite | [53327902935](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53327902935) |
| transforms | [53317174445](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174445) |
| vectors | [53317174677](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174677) |
| vvc | [53317174324](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53317174324) |

## Additional measurement files

* [stage92-apple-pairs.csv](stage92-apple-pairs.csv)
* [stage92-systems.json](stage92-systems.json)
* [stage92-interleave.json](stage92-interleave.json)
