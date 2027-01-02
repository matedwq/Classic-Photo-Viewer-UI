# Stage 91 · Classic Photo Viewer UI 1.8.6

[Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.8.6) · [Roadmap](ROADMAP_AFTER_1.8.0.md) · [Candidate](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/60185b0b5dc43718699db1a0f4367f7a8aa2e56826cbe5439f45717d28b692dd) · [Previous release](STAGE_90.md)

Windows x64 (AMD64), Windows ARM64 and Apple silicon share the same original C++23 decoding code. The builds use no third-party or system image decoders. Reference encoders, decoders and scripts mentioned below are external test tools only.

## Reading incomplete images

Display recovery is opt-in. A partial image or a reduced wavelet resolution is distinct from a complete decode. The source is never written. Missing data cannot be reconstructed. [Stage tests](../tests/stage91_tests.cpp) cover both the viewer and the thumbnail path.

* **JPEG.** At a complete restart interval with valid alignment the display reader can resume at a present but misnumbered restart marker. It marks the output partial and resets predictors. A missing marker cannot use this exception. Strict decoding still rejects the wrong sequence. [Restart tests](../tests/jpeg_tests.cpp)
* **PNG.** The Apple CgBI reader can recover full associated-colour rows from a raw Deflate prefix. It discards the incomplete scanline.
* **TIFF and BigTIFF.** Support now includes NeXT two-bit grayscale runs, spans and literal rows, plus separate YCbCr planes in selected strip and tile layouts. File-backed narrow regions in wide uncompressed strips read only the necessary byte span. The region test covers both classic and 64-bit offsets. Recovery requires readable metadata, validated lengths and contiguous strips in file order. For separate planes only rows common to every required channel can appear.
* **JPEG 2000.** The JP2 reader accepts supported non-default channel associations including alpha first. All [120 reordered lossless files](stage91-channels.csv) had exact BGRA output against the original samples. Another 100 JP2 and 100 raw codestreams passed the [independent oracle](../tests/j2k_oracle.py). A short final codestream may supply an intact lower resolution or complete tile rows. In the [truncated ramp test](../tests/thumbnail_decode_tests.cpp) the strict reader rejected all 230 prefixes. The thumbnail reader recovered eleven, each equal to the corresponding wavelet level of the intact image.
* **JPEG XR.** An indexed single-tile frequency stream cut after complete low-frequency data can yield a reduced preview. The new path requires explicit bounds and excludes alpha and margins. The separate raster checks covered 700 stage 51, 200 stage 52, 234 stage 53, 66 stage 54 and 100 stage 57 cases. The [stage 69 checks](../tests/stage69_jxr.py) also passed. Other packet orders and incomplete headers can still fail.

### Reading small areas in wide images

The [local comparison](stage91-regions.csv) used a generated 50,000 × 1,280 8-bit grayscale image with one uncompressed strip. A file-backed reader sought to a square at (48,234, 192). Both versions returned the expected value (73x + 53y) modulo 256 at every pixel, with full opacity. Each measurement uses 32 alternating pairs after four warmups on Linux x64. Byte counts are requests to the reader, including header data. They exclude physical device read-ahead. The new path issues more, smaller requests. Performance depends on the backing device.

| Format | Square side, px | Requested bytes 1.8.5 | Requested bytes 1.8.6 | Median, ms |
| --- | ---: | ---: | ---: | ---: |
| TIFF | 256 | 12,808,192 | 73,728 | 4.097 → 0.844 (-79.41%) |
| TIFF | 1024 | 51,208,192 | 1,056,768 | 49.475 → 5.616 (-88.65%) |
| BigTIFF | 256 | 12,808,192 | 73,728 | 4.480 → 0.939 (-79.04%) |
| BigTIFF | 1024 | 51,208,192 | 1,056,768 | 43.347 → 7.191 (-83.41%) |

### TIFF checks

The [29 historical groups](stage91-tiff-historical.csv) produced 3,412 reference images. The direct reader and production dispatcher agreed on all of them. The original offline generators flag two outdated negative expectations. Of [237 historical negative tests](stage91-tiff-checks.csv), 229 were rejected by both releases. Five packed RGB and three missing-alpha-tag examples already decoded in 1.8.5. In a separate replay their output bytes matched across both versions and both paths. The original generators are unchanged.

The [cut-point comparison](stage91-tiff-cuts.csv) placed the strips of 1,462 fixtures, including 196 BigTIFF files, in increasing order after the metadata. Each intact repack first had to match the original pixels. Each file was cut at up to 512 evenly spaced lengths. All returned rectangles had the original width and matched the same leading rows of the intact image byte for byte. These counts measure individual truncations, not unique photos.

| Compression | Files | Truncations | Accepted 1.8.5 | Accepted 1.8.6 | Intact rows 1.8.5 | Intact rows 1.8.6 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Uncompressed | 256 | 111,672 | 17,900 | 23,550 | 65,518 | 86,268 |
| PackBits | 184 | 81,238 | 0 | 18,369 | 0 | 68,076 |
| LZW | 426 | 208,336 | 0 | 46,740 | 0 | 171,758 |
| Deflate 8 | 298 | 141,298 | 0 | 31,011 | 0 | 120,709 |
| Deflate 32946 | 298 | 141,298 | 0 | 31,011 | 0 | 120,709 |
| Total | 1462 | 683,842 | 17,900 | 150,681 | 65,518 | 567,520 |

The other panel retained the original physical layouts. Neither release recovered rows from those 762,844 prefixes across 1,778 fixtures. They include missing directories, reverse-order strips and tiles. These are limits of this particular recovery path.

## VVC in HEIF

[Chroma reconstruction](../src/vvc_intra.inc) covers joint CbCr residuals, sign and QP handling, cross-component linear prediction from reconstructed luma, and the top and left variants. [Boundary filtering](../src/vvc_edges.inc) accounts for joint residuals.

The 62 new 8-bit and 10-bit 4:2:0 cases matched an independent decoder on every planar sample. The [portable replay](../tools/stage91_vvc_portability.cpp) checks the [generated vectors](../tests/stage91-vvc.hex) and one public still. All four systems reproduced the [570 reference records](stage91-vvc-display.csv), including 46,526,352 plane samples, the displayed images and thumbnails at 96, 128, 256, 512 and 1,024 pixels.

The [timed synthetic subset](stage91-vvc-timing.csv) used four 1,280 × 768 pictures previously supported by both versions. Each has 20 paired observations in alternating order on local Linux x64. Other checks shared the machine. These are geometric means of per-picture medians, separate from the platform comparisons.

| Generated VVC, 1,280 × 768 | Elapsed time in ms |
| --- | ---: |
| Full view | 72.919 → 66.132 (-9.31%) |
| 96 px thumbnail | 68.308 → 75.095 (+9.94%) |
| 128 px thumbnail | 68.751 → 65.064 (-5.36%) |
| 256 px thumbnail | 65.541 → 68.457 (+4.45%) |
| 512 px thumbnail | 79.194 → 74.755 (-5.61%) |
| 1024 px thumbnail | 97.989 → 106.461 (+8.65%) |

Support remains limited to selected single-layer IDR stills with one tile and one slice. Inter pictures, arbitrary streams and further coding tools remain outside the verified subset.

## Rive

The [Rive reader](../src/rive.inc) can render the first linear animation of selected nested artboards. It handles per-instance clocks, supported time remapping, solo layers, selected fixed layout and paint information and stroke caps and joins. Depth and work limits bound recursion.

The [public replay](stage91-research.csv) retained all 23 previously displayed files and added 16. Of 57 Rive files, 39 returned visible previews at all five thumbnail sizes. In the [local motion check](stage91-rive.csv), 21 had multiple sampled frames and 9 showed pixel changes. The [four-host results](stage91-artboards.csv) record 1,961 frame positions per host including repeats. This is a preview capability. A non-empty image does not establish visual completeness. State machines, general data binding and layout, fonts, external resources and audio remain limitations. Eighteen Rive files still failed. Eight SAI, six ECW and six MrSID probes also remain unsupported.

## Performance against 1.8.5

The JPEG decoder writes eligible constant blocks directly, reuses an expanded row only if the contributing luma and chroma samples agree, and can overlap work on large eligible Apple silicon inputs. The HEVC reconstruction path uses fixed-size checks and fills for suitable DC blocks. No benchmark inputs, weights, scoring, default profile or image-quality settings changed.

Higher throughput and scores are better. Lower times and memory are better. Compare versions within one host. Measurements on hosted virtual machines vary and include both speedups and slowdowns.

| Host | CPU reported by worker | Photo score | Thumbnail score | Animation score | Overall score | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | Intel(R) Xeon(R) Platinum 8370C CPU @ 2.80GHz | 17017.6 → 17647.8 (+3.70%) | 28233.2 → 29235.8 (+3.55%) | 94286.8 → 93413.8 (-0.93%) | 21243.8 → 21927.1 (+3.22%) | 538.2 → 538.4 (+0.04%) |
| Windows ARM64 | Cobalt 100 | 29258.6 → 29831.6 (+1.96%) | 37878.6 → 37844.9 (-0.09%) | 183328.9 → 188778.5 (+2.97%) | 36071.5 → 36739.1 (+1.85%) | 544.0 → 544.1 (+0.03%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 41053.4 → 42520.2 (+3.57%) | 58147.2 → 61460.9 (+5.70%) | 206593.8 → 200018.3 (-3.18%) | 49955.8 → 51504.0 (+3.10%) | 796.0 → 799.2 (+0.40%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 54352.5 → 62322.9 (+14.66%) | 71233.6 → 60498.5 (-15.07%) | 307393.8 → 263586.2 (-14.25%) | 66389.0 → 71731.8 (+8.05%) | 893.7 → 909.7 (+1.79%) |

The release workers ran the same [CPV-2 profile](stage91-scores.csv) twice per build in ABBA order. The [28 workloads](stage91-performance.csv) report GPix/s, medians and tail latency. The macOS 26 photo score changed by **+8.10%** across three independent series.

| Photo test on macOS 26 | Average throughput change across three hosts | Separate paired time change |
| --- | ---: | ---: |
| JPEG 12 MP baseline | 9.337% | -9.445% |
| JPEG 24 MP progressive | 3.690% | 0.978% |
| JPEG 48 MP baseline | 32.313% | -14.735% |
| HEIC 12 MP 8-bit | 9.350% | -7.747% |
| HEIC 48 MP 10-bit | 9.363% | -7.921% |

A separate [four-pair series](stage91-apple-repeat.csv) ran on both Apple systems.

| System | Photo score | Thumbnail score | Animation score | Overall score |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | 32421 → 33458 (+3.20%) | 45045 → 48958 (+8.69%) | 149960 → 160535 (+7.05%) | 38997 → 40639 (+4.21%) |
| macOS 26 arm64 | 57885 → 63790 (+10.20%) | 69704 → 74837 (+7.36%) | 312342 → 331895 (+6.26%) | 69692 → 76423 (+9.66%) |

A [third worker](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040383) ran [eight pairs of the complete suite](stage91-apple-suite.csv) in balanced order, with each version going first four times. The last column gives the geometric mean of the three ratios of host means. Each machine gets equal weight. It is a summary of these virtual machines. The CPV-2 scoring formula remains unchanged.

| Score | Release run | Independent run | Third run | Wins out of 8 on third host | Mean change across hosts |
| --- | ---: | ---: | ---: | ---: | ---: |
| Photo | 54352 → 62323 (+14.66%) | 57885 → 63790 (+10.20%) | 44869 → 44854 (-0.03%) | 4 | +8.10% |
| Thumbnail | 71234 → 60498 (-15.07%) | 69704 → 74837 (+7.36%) | 57368 → 50111 (-12.65%) | 2 | -7.30% |
| Animation | 307394 → 263586 (-14.25%) | 312342 → 331895 (+6.26%) | 257809 → 201045 (-22.02%) | 2 | -10.77% |
| Overall | 66389 → 71732 (+8.05%) | 69692 → 76423 (+9.66%) | 54678 → 52533 (-3.92%) | 4 | +4.41% |

Across the three macOS 26 series, thumbnail and animation scores changed by -7.30% and -10.77%. Both regressed in the full-suite aggregate. The independent paired measurements below showed shorter median times for both categories. These tests use different scheduling and aggregation. They do not establish a single cause for the discrepancy. The [per-case results](stage91-apple-suites-by-case.csv) include slower cases. The following tests alternate individual operations to compare identical input and output digests outside the full suite.

### Paired Apple measurements

To separate timing variation from the effect of changed code, [two further workers](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040668) alternated versions for each of the [28 workloads](stage91-apple-workloads.csv). Each input was generated before timing. The two persistent processes executed one at a time. Two warmups were followed by eight blocks in AB, BA, BA, AB order. All 1,792 measured pairs agreed on output digests. Overlapping cases also matched the earlier probes. The following numbers give the geometric mean of per-input median times in milliseconds. They describe individual operations. CPV-2 overall uses the original suite scoring and run order.

| Host | 15 photos | 10 thumbnails | 3 animations |
| --- | ---: | ---: | ---: |
| macOS 15 arm64 | 37.308 → 35.318 (-5.33%) | 12.555 → 12.407 (-1.18%) | 5.964 → 5.810 (-2.60%) |
| macOS 26 arm64 | 24.591 → 23.906 (-2.79%) | 12.245 → 11.664 (-4.75%) | 4.478 → 4.436 (-0.93%) |

The following paired medians in milliseconds show the AVIF cases that exercise the AV1 path alongside individual animations. These operations do not have the same weight in the overall score.

| Case | macOS 15 | macOS 26 |
| --- | ---: | ---: |
| AVIF 4 MP 8-bit | 104.809 → 104.181 (-0.60%) | 79.731 → 80.297 (+0.71%) |
| AVIF 12 MP 10-bit | 198.055 → 185.249 (-6.47%) | 156.946 → 161.698 (+3.03%) |
| AVIF 256 px | 106.040 → 106.295 (+0.24%) | 121.174 → 113.575 (-6.27%) |
| GIF 800 x 600 | 1.172 → 1.113 (-5.05%) | 0.909 → 0.905 (-0.47%) |
| Animated WebP 1080p | 8.083 → 8.121 (+0.46%) | 5.115 → 4.875 (-4.70%) |
| APNG 1080p | 22.391 → 21.693 (-3.11%) | 19.307 → 19.794 (+2.52%) |

## Regression

| System | Passed / registered |
| --- | ---: |
| [Windows x64 (AMD64)](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53301176112) | 242 / 242 |
| [Windows ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53301176112) | 242 / 242 |
| [macOS 15 arm64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53301176089) | 238 / 238 |
| [Linux x64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53301176112) | 236 / 236 |
| [Linux ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53301176112) | 236 / 236 |
| [macOS 26 arm64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53301176165) | 238 / 238 |

The full matrix contains 1,432 passing registered tests, plus 23 ASan and UBSan cases on each Linux architecture. An initial qualification flagged a previous requirement that every short JP2 thumbnail fail. The updated test verifies strict refusal and exact recovery separately. The [original qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/df01c6983a6e3328cd7865c0ca3904162b0a60e7571c285337ff89b4f8006a20) and [retested revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/60185b0b5dc43718699db1a0f4367f7a8aa2e56826cbe5439f45717d28b692dd) have byte-identical product sources, export tooling and build configuration. The only differences are the thumbnail test and three workflow titles.

* The [200 JPEGs](stage91-full.csv) matched reference output at full scale, including one previously partial case. All [five thumbnail sizes](stage91-jpeg.csv) matched the previous fingerprints. The 100 intact photo cases and the ten largest examples are timed separately below.
* The four animation shards checked 1,864 GIF, WebP and APNG files over 112,439 frames. The [112 animated FLIF fixtures](stage91-flif.csv) reproduced 320 expected frames. [Motion controls](stage91-motion-controls.csv) compare SVGZ and Lottie rendering across releases.
* All 1,443 vector cases and 111 SVGA cases passed. The [264 AVC sequences](stage91-avc.csv) reproduced 1,328 frames of reference Y, Cb and Cr data.
* The public compatibility test verified 2,651 of 2,736 expected outcomes, including expected refusals and partial displays. The first run verified 2,410. [Local rechecks](stage91-public-rechecks.csv) include alternate sources. The other 85 inputs were unavailable. They are excluded from passes.

The [four comparison jobs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040456) reproduced the same output or refusal on every one of the [387 AVIF, HEIC and JPEG XL inputs](stage91-pixels.csv) against 1.8.5 and the scalar path. Of these, 372 opened, 373 returned all five sizes and 38 completed a multi-frame cycle. Six HEIC and nine JPEG XL files returned no first image in both versions.

| Kind | Inputs | First image | Five sizes | Cycles | Frames | Matches 1.8.5 | Matches scalar |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| AVIF | 100 | 100 | 100 | 9 | 124 | 100 | 100 |
| HEIC | 187 | 181 | 182 | 21 | 632 | 187 | 187 |
| JXL | 100 | 91 | 91 | 8 | 176 | 100 | 100 |

The [technical image replay](stage91-planes.csv) covered 1,444 inputs, including 106 ND2 files. The decoder rendered all indexed planes on 1,226 inputs. Among the others, 26 had no pixel data and 192 did not render. These outcomes are unchanged. Of 30,531 rendered planes, all but one matched the [1.8.5 run](stage90-planes.csv). The [separate stream replay](stage91-stream.csv) matched 1,442 of 1,443 [prior records](stage90-stream.csv). This includes 105 GeoTIFFs also compared against a freshly built 1.8.5.

The single change in both panels is the [public NITF input](https://raw.githubusercontent.com/codice/imaging-nitf/85323297b38973d4ef0682aef096691bc55a1341/shared-test-resources/src/main/resources/JitcJpeg2000/file2_jp2_2places.ntf) with SHA-256 starting 3621ff44. Its NITF band descriptors and JP2 CDEF both specify Cr, Cb, Y. The previous build used the physical component order as Y, Cb, Cr. A separate decode of the raw codestream at byte 990 followed by channel assignment and full-range YCbCr conversion reproduced every RGB value of the new 480 × 640 output, with zero differing samples. The five thumbnail hashes also changed.

The [sensor inventory](stage91-sensors.csv) covers all **530 records** (529 distinct inputs across 13 formats). All 256 px thumbnails, image dimensions and full views matched 1.8.5. The [seven mobile DNG references](../tools/stage90_colour.py) retain the reviewed rendering from 1.8.5. For the eight records without a historical sensor digest, unpacked samples were compared to a rebuilt 1.8.5.

The [original inventory](stage80-sensors.csv) identifies each file by length and SHA-256. The comparison combines local runs and a [230-record supplementary replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040387) using [native sensor and view probes](../tools/stage82_sensors.py). Previously retained files were used where available. The counts overlap the timed and public sets.

The [capture replay](stage91-capture-replay.csv) covers 292 distinct public files in 14 formats from Photography Blog and GitHub. Both native versions produced full sensor output and a 256 px thumbnail for every file. All unpacked sensor digests and thumbnails matched 1.8.5. Full-view fingerprints also agreed for every file. Sensor agreement alone does not establish the accuracy of a camera colour rendering.

The [older RAW collection](stage91-legacy.csv) supplied 846 available originals. Each decoded sensor plane matched its stored sample reference including the specified optical border exclusions. The other 154 sources were unavailable. These collections overlap.

The [57 additional camera files](stage91-additional.csv) were compared with the scalar reader and prior release. The [49 timed originals](stage91-camera-comparison.csv) were measured on each release system. Image timings and thumbnail timings use different operations.

| Host | Large JPEG decode, ms | Large JPEG 256 px, ms | RAW image, ms | RAW 256 px, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 171.594 → 169.946 (-0.96%) | 34.436 → 34.289 (-0.43%) | 295.499 → 294.320 (-0.40%) | 15.416 → 15.468 (+0.34%) |
| Windows ARM64 | 165.175 → 165.015 (-0.10%) | 27.584 → 27.670 (+0.31%) | 151.653 → 151.231 (-0.28%) | 12.422 → 12.366 (-0.45%) |
| macOS 15 arm64 | 130.005 → 127.149 (-2.20%) | 40.539 → 40.545 (+0.02%) | 199.820 → 198.289 (-0.77%) | 11.368 → 10.706 (-5.82%) |
| macOS 26 arm64 | 160.713 → 157.063 (-2.27%) | 46.230 → 46.488 (+0.56%) | 182.227 → 180.993 (-0.68%) | 10.047 → 9.724 (-3.22%) |

| Host | iPhone 12 Pro, ms | iPhone 13 Pro, ms | Leica M11, ms | Galaxy S23 Ultra, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 357.13 → 349.26 (-2.20%) | 283.97 → 295.25 (+3.97%) | 742.25 → 734.75 (-1.01%) | 494.33 → 502.62 (+1.68%) |
| Windows ARM64 | 188.88 → 189.53 (+0.34%) | 162.21 → 162.19 (-0.01%) | 457.49 → 458.15 (+0.14%) | 200.79 → 200.58 (-0.10%) |
| macOS 15 arm64 | 226.91 → 222.59 (-1.90%) | 226.05 → 183.43 (-18.85%) | 759.18 → 808.44 (+6.49%) | 248.08 → 283.17 (+14.14%) |
| macOS 26 arm64 | 152.66 → 177.86 (+16.51%) | 188.40 → 181.60 (-3.61%) | 614.50 → 666.95 (+8.54%) | 291.06 → 262.24 (-9.90%) |

The [Apple repeat](stage91-mobile.csv) used 12 paired observations per file.

| Host | iPhone 12 Pro, ms | iPhone 13 Pro, ms | Leica M11, ms | Galaxy S23 Ultra, ms | 49 thumbnails, ms | Faster thumbs |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | 248.68 → 213.17 (-14.28%) | 201.65 → 199.66 (-0.99%) | 740.63 → 720.00 (-2.78%) | 295.09 → 295.24 (+0.05%) | 10.92 → 10.99 (+0.70%) | 20/49 |
| macOS 26 arm64 | 155.90 → 159.74 (+2.46%) | 156.87 → 167.75 (+6.93%) | 643.20 → 640.43 (-0.43%) | 203.91 → 201.40 (-1.23%) | 9.03 → 9.10 (+0.69%) | 25/49 |

| System | Z7 II 256 px, ms | Mavic 3 Pro 256 px, ms | D-Lux 7 256 px, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 6.434 → 6.306 (-2.00%) | 15.727 → 15.530 (-1.26%) | 16.398 → 16.662 (+1.61%) |
| Windows ARM64 | 4.539 → 4.542 (+0.06%) | 12.826 → 12.909 (+0.65%) | 16.253 → 15.957 (-1.82%) |
| macOS 15 arm64 | 2.867 → 4.362 (+52.16%) | 9.979 → 9.402 (-5.79%) | 10.316 → 10.440 (+1.19%) |
| macOS 26 arm64 | 2.582 → 2.705 (+4.80%) | 10.188 → 9.674 (-5.04%) | 10.757 → 12.668 (+17.77%) |

The [five additional camera cases](stage91-new-cameras.csv) use four observations per version in alternating order, with the median reported. The [inputs](../tests/stage90-cameras.jsonl) are pinned by length and SHA-256. The checks cover the unpacked samples, full output against a scalar control and five thumbnail sizes on every system. The timing columns below give full development time for the two builds in milliseconds. Both versions use the full sensor here.

| System | Leica D-Lux 7 | Nikon Z7 II | DJI Mavic 3 Pro | Canon EOS R50 | Hasselblad X1D-50c |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 170.11 → 164.59 (-3.25%) | 528.49 → 523.03 (-1.03%) | 2407.21 → 2392.94 (-0.59%) | 341.97 → 339.41 (-0.75%) | 458.30 → 456.12 (-0.48%) |
| Windows ARM64 | 70.74 → 70.80 (+0.09%) | 333.79 → 334.46 (+0.20%) | 1040.67 → 1070.37 (+2.85%) | 161.74 → 160.22 (-0.94%) | 283.40 → 282.96 (-0.16%) |
| macOS 15 arm64 | 97.03 → 101.91 (+5.03%) | 588.19 → 586.11 (-0.35%) | 1301.37 → 1253.13 (-3.71%) | 251.92 → 255.48 (+1.42%) | 356.55 → 344.66 (-3.33%) |
| macOS 26 arm64 | 139.10 → 161.19 (+15.88%) | 549.92 → 528.61 (-3.88%) | 1354.56 → 1481.37 (+9.36%) | 273.64 → 278.28 (+1.69%) | 342.76 → 340.33 (-0.71%) |

### First display with public originals

The [Apple replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040611) used separate processes for every request. Timing starts inside the [native helper](../tools/stage72_open.cpp) just before the viewer opens the file and ends when it has selected the first image. This includes reads and decoding. Process startup, hashing and display refresh are excluded. The OS file cache was left intact. Dimensions, the preview flag and a digest over all pixel bytes must match in both versions on the same host.

The [selection script](../tools/stage72_original.py) took the ten largest eligible files by byte length for each of six formats from the compatibility list. It timed eight alternating pairs per file. The second panel uses 100 JPEG, 100 PNG and 100 WebP originals from the existing holdout, with four alternating pairs per file. Both panels were fixed before timing. Rows show geometric means of file medians. A preview counts as a first image only. Downloads that failed digest or size verification cannot contribute to timings. [File-level comparisons](stage91-open.csv) identify each input and its outcome.

The two panels contain 360 distinct files. On both systems 358 opened with matching full-frame fingerprints, with no initial previews. The other two have expected partial results in the [compatibility updates](../tests/compatibility_updates.json). Both versions returned a partial image for tiger_3layer_3res_layer1.png and lossless_color_transform.webp, so both files are excluded from the timings. The WebP is three bytes shorter than the length recorded in its RIFF header.

| Apple host | Panel | File type | Timed / selected | Initial previews | First display, ms | Faster |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| 15.8.3 | large | JPG | 10/10 | 0 | 127.264 → 128.554 (+1.01%) | 3 |
| 15.8.3 | large | PNG | 9/10 | 0 | 10.636 → 10.282 (-3.32%) | 5 |
| 15.8.3 | large | WEBP | 9/10 | 0 | 8.480 → 8.808 (+3.87%) | 2 |
| 15.8.3 | large | HEIC | 10/10 | 0 | 710.855 → 722.051 (+1.57%) | 4 |
| 15.8.3 | large | AVIF | 10/10 | 0 | 298.725 → 292.015 (-2.25%) | 7 |
| 15.8.3 | large | JXL | 10/10 | 0 | 211.938 → 209.682 (-1.06%) | 6 |
| 15.8.3 | large | ALL | 58/60 | 0 | 96.782 → 96.716 (-0.07%) | 27 |
| 15.8.3 | original | JPEG | 100/100 | 0 | 4.331 → 4.418 (+2.03%) | 48 |
| 15.8.3 | original | PNG | 100/100 | 0 | 1.824 → 1.833 (+0.51%) | 51 |
| 15.8.3 | original | WEBP | 100/100 | 0 | 4.878 → 4.823 (-1.13%) | 51 |
| 15.8.3 | original | ALL | 300/300 | 0 | 3.377 → 3.393 (+0.46%) | 150 |
| 26.7.3 | large | JPG | 10/10 | 0 | 174.664 → 171.029 (-2.08%) | 6 |
| 26.7.3 | large | PNG | 9/10 | 0 | 11.485 → 11.936 (+3.92%) | 3 |
| 26.7.3 | large | WEBP | 9/10 | 0 | 10.856 → 10.781 (-0.69%) | 3 |
| 26.7.3 | large | HEIC | 10/10 | 0 | 774.544 → 745.732 (-3.72%) | 8 |
| 26.7.3 | large | AVIF | 10/10 | 0 | 285.656 → 287.346 (+0.59%) | 4 |
| 26.7.3 | large | JXL | 10/10 | 0 | 227.021 → 230.313 (+1.45%) | 5 |
| 26.7.3 | large | ALL | 58/60 | 0 | 109.534 → 109.341 (-0.18%) | 29 |
| 26.7.3 | original | JPEG | 100/100 | 0 | 4.540 → 4.473 (-1.47%) | 50 |
| 26.7.3 | original | PNG | 100/100 | 0 | 1.990 → 1.979 (-0.54%) | 47 |
| 26.7.3 | original | WEBP | 100/100 | 0 | 5.273 → 5.173 (-1.88%) | 55 |
| 26.7.3 | original | ALL | 300/300 | 0 | 3.625 → 3.578 (-1.30%) | 152 |

| Apple host | 100 JPEGs, ms | Faster files | 10 large JPEGs, ms | Faster large files |
| --- | ---: | ---: | ---: | ---: |
| macOS 26 | 4.540 → 4.473 (-1.47%) | 50/100 | 174.664 → 171.029 (-2.08%) | 6/10 |
| macOS 15 | 4.331 → 4.418 (+2.03%) | 48/100 | 127.264 → 128.554 (+1.01%) | 3/10 |

### Large JPEG and PNG buffers

GitHub could not allocate the original macOS 26 worker. The retry checked the OS version and ARM64 architecture before building the same probe. The [first three hosts](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040385) and the [macOS 26 retry](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53311744144) use the same 20 large JPEG and PNG originals. The [native probe](../tools/stage84_photos.cpp) decodes bytes in memory, checks the full image and separately measures a 256 px thumbnail from the source bytes. The time excludes disk I/O, process startup and fingerprinting. Results are geometric means of per-file medians from eight alternating pairs per input. Complete inputs must agree in both versions and with the scalar control on all four hosts. Cases with no complete result in either build are excluded. See the [measurements and pixel fingerprints](stage91-photo-codecs.csv). These are separate tests from first display.

| Host | Format | Complete | Decode, ms | 256 px thumbnail, ms |
| --- | --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | JPG | 10/10 | 171.594 → 169.946 (-0.96%) | 34.436 → 34.289 (-0.43%) |
| Windows x64 (AMD64) | PNG | 9/10 | 12.601 → 12.731 (+1.04%) | 12.580 → 12.870 (+2.31%) |
| Windows ARM64 | JPG | 10/10 | 165.175 → 165.015 (-0.10%) | 27.584 → 27.670 (+0.31%) |
| Windows ARM64 | PNG | 9/10 | 12.080 → 12.022 (-0.48%) | 11.392 → 11.431 (+0.34%) |
| macOS 15 arm64 | JPG | 10/10 | 130.005 → 127.149 (-2.20%) | 40.539 → 40.545 (+0.02%) |
| macOS 15 arm64 | PNG | 9/10 | 12.348 → 13.172 (+6.67%) | 12.965 → 13.248 (+2.18%) |
| macOS 26 arm64 | JPG | 10/10 | 160.713 → 157.063 (-2.27%) | 46.230 → 46.488 (+0.56%) |
| macOS 26 arm64 | PNG | 9/10 | 12.992 → 13.408 (+3.20%) | 13.311 → 13.844 (+4.01%) |

## Long sessions and folder navigation

The [native session test](../tests/stage85_tests.cpp) alternated 5,000 full opens and 5,000 thumbnails of JPEG, GIF, PNG and BMP images with 100 invalid requests. It compared dimensions and pixels across five thumbnail sizes. The [folder test](../tools/stage85_folder.cpp) created 10,000 supported names, 1,000 unrelated files and 100 directories with image suffixes. It checked both neighbours in both directions, wraparound, insertion and renaming.

The [navigation job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040515) ran 1.8.5, 1.8.6, 1.8.6, 1.8.5 on each runner. The paired columns give the medians of two first selections and 80 subsequent selections per version. The longer 1.8.6 session adds 10,000 selections after the initial 41. Times include selecting the next two paths. They exclude image loading. [Measurements](stage91-folders.json)

| Host | First selection, ms | Subsequent selections, ms | 1.8.6 long session median / p95, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 3.72615 → 3.98545 | 0.00060 → 0.00060 | 0.00050 / 0.00070 |
| Windows ARM64 | 5.17715 → 5.10795 | 0.00120 → 0.00100 | 0.00080 / 0.00090 |
| macOS 15 arm64 | 17.84925 → 20.44035 | 0.04088 → 0.04273 | 0.04329 / 0.07758 |
| macOS 26 arm64 | 19.79030 → 26.20895 | 0.04021 → 0.04250 | 0.04283 / 0.06546 |

On Apple silicon the viewer keeps one directory list for at most five seconds with a limit of 32,768 filenames and 1 MiB of name bytes. The first lookup still enumerates the directory. A file system event, directory identity change or expiry invalidates the list. Oversize or unwatched directories use the original bounded scan. The viewer avoids caching folders containing supported symbolic links.

The [follow-up job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040474) repeated the same test on fresh workers, alternating the builds in four ABBA sets. The [eight timings per build](stage91-navigation.csv) gave first-selection medians of 4.996 → 4.973 (-0.48%) ms on Windows ARM64 and 27.443 → 26.688 (-2.75%) ms on macOS 26. The initial observation remains in the table above. The folder probe and navigation code were unchanged.

### WebP and JPEG XL

The lossless WebP decoder reuses signed colour coefficients across each block. It can process independent scanlines in parallel. On ARM64 it uses NEON for the green additions and for saturating JPEG XL modular channels to bytes. For compatible integer JPEG XL planes the viewer computes the final transfer value once per possible code. Matrix ICC, HDR and associated-alpha processing still follow their own paths.

The [C++ probe](../tools/stage83_transforms.cpp) uses three deterministic 1,603 × 1,001 inputs. The first two measure decoding a VP8L payload with two colour transforms and a modular JPEG XL codestream. The last one isolates conversion from decoded 12-bit planes. It excludes entropy decoding. Each comparison uses the same input and complete output digest for 32 alternating pairs after two warm-ups. The table gives the median on each system. The [raw measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040564) and [digests](stage91-transforms.csv) are independent of CPV-2.

| Host | VP8L, ms | Modular JPEG XL, ms | 12-bit JPEG XL colour only, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 4.579 → 4.581 (+0.03%) | 5.001 → 5.080 (+1.58%) | 4.357 → 4.315 (-0.95%) |
| Windows ARM64 | 2.404 → 2.389 (-0.62%) | 3.337 → 3.342 (+0.15%) | 2.734 → 2.717 (-0.61%) |
| macOS 15 arm64 | 3.478 → 3.188 (-8.32%) | 3.153 → 3.361 (+6.59%) | 2.741 → 2.603 (-5.06%) |
| macOS 26 arm64 | 2.377 → 2.525 (+6.25%) | 3.393 → 3.531 (+4.08%) | 3.411 → 3.288 (-3.62%) |

### Thumbnail reduction in isolation

The [area probe](../tools/stage87_area.cpp) measures resizing an already decoded BGRA buffer. The first two inputs reduce 1,602 × 1,002 pixels to 801 × 501. The other two start at 1,501 × 999 with a 961 px long edge. Each pair covers opaque and varying alpha. Timing excludes input construction, hashing and file I/O. Each cell shows the two medians in ms over [32 alternating pairs](stage91-area.csv). The workers verify the input and full output digest, dimensions and transparency. These times exclude Quick Look and Explorer overhead.

| Host | Half size, opaque | Half size, alpha | Fractional, opaque | Fractional, alpha |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2.782 → 2.776 (-0.23%) | 2.780 → 2.777 (-0.11%) | 3.938 → 3.947 (+0.23%) | 8.103 → 8.645 (+6.68%) |
| Windows ARM64 | 0.238 → 0.236 (-0.57%) | 0.306 → 0.314 (+2.68%) | 1.639 → 1.551 (-5.40%) | 2.706 → 2.552 (-5.70%) |
| macOS 15 arm64 | 0.543 → 0.535 (-1.49%) | 0.980 → 0.934 (-4.68%) | 3.814 → 3.771 (-1.14%) | 5.639 → 5.944 (+5.40%) |
| macOS 26 arm64 | 0.362 → 0.347 (-4.16%) | 0.748 → 0.697 (-6.86%) | 3.539 → 3.605 (+1.85%) | 4.675 → 3.827 (-18.15%) |

### JPEG XL on 100 public files

A [separate run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040375) on macOS 26.7.3 then used all 100 public JPEG XL inputs. The [native probe](../tools/stage87_jxl.cpp) starts with bytes in memory and measures the first decoded image and a separate 256 px thumbnail in the same process. Animation timing is excluded. Each process checks dimensions and full pixel fingerprints against a scalar decode. This excludes disk access, screen updates and fingerprinting. Each input contributes eight alternating pairs, with a fresh process for each build in each pair. The 9 unchanged refusals are excluded from the timings and retained in the [file-level results](stage91-mac-jxl.csv).

The table uses the geometric mean of per-file medians. A faster count compares medians for the same file. The last two rows partition the first row.

| Selection | Files timed | First image, ms | Faster | 256 px, ms | Faster |
| --- | ---: | ---: | ---: | ---: | ---: |
| All accepted inputs | 91 | 15.124 → 15.087 (-0.25%) | 48 | 11.701 → 11.650 (-0.43%) | 47 |
| Ten largest from the first-display test | 10 | 213.370 → 212.399 (-0.46%) | 5 | 168.552 → 170.173 (+0.96%) | 4 |
| Other accepted inputs | 81 | 10.909 → 10.884 (-0.22%) | 43 | 8.418 → 8.367 (-0.60%) | 43 |

## Viewer launch and focused timing

The [launch test](../tools/stage25_startup.py) opens the same generated 1920 × 1080 BMP in a fresh viewer process each time. Each job records the first launch of 1.8.5 and 1.8.6, then alternates them in five blocks of old, new, new, old. Windows measures the time to the window title containing the file name. The macOS measurement includes the full application self-test and exit. These are different operations. Compare versions only within a row. The first invocation can benefit from filesystem caching and is a single observation. [All launches](stage91-startup.json) are in milliseconds.

| Host | First, ms | Subsequent median, ms | Subsequent maximum, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 81.16 → 70.42 (-13.23%) | 74.43 → 74.64 (+0.28%) | 81.71 → 81.93 (+0.28%) |
| Windows ARM64 | 66.27 → 53.67 (-19.01%) | 53.69 → 52.38 (-2.45%) | 56.48 → 55.95 (-0.93%) |
| macOS 15 arm64 | 495.70 → 181.85 (-63.31%) | 170.72 → 154.26 (-9.64%) | 211.51 → 168.85 (-20.17%) |
| macOS 26 arm64 | 607.55 → 338.00 (-44.37%) | 363.18 → 289.21 (-20.37%) | 581.79 → 468.43 (-19.48%) |

The [focused decoder test](../tests/stage33_focus.cpp) ran twice per build. Each entry is the mean of the two process medians in milliseconds. Each workload produced one fingerprint across versions and architectures. [Inputs and fingerprints](stage91-repeat.json) accompany the table.

| Host | PNG thumbnail | HEIC thumbnail | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 58.858 → 58.393 (-0.79%) | 127.409 → 111.483 (-12.50%) | 3.362 → 3.163 (-5.90%) | 13.716 → 14.099 (+2.79%) | 33.372 → 33.104 (-0.80%) |
| Windows ARM64 | 62.893 → 61.962 (-1.48%) | 98.615 → 98.451 (-0.17%) | 1.489 → 1.573 (+5.61%) | 5.546 → 5.550 (+0.06%) | 22.814 → 22.899 (+0.38%) |
| macOS 15 arm64 | 43.530 → 45.300 (+4.07%) | 98.762 → 75.172 (-23.89%) | 1.505 → 1.299 (-13.67%) | 11.541 → 10.944 (-5.17%) | 24.057 → 28.305 (+17.66%) |
| macOS 26 arm64 | 32.970 → 33.926 (+2.90%) | 53.860 → 49.844 (-7.46%) | 0.710 → 0.690 (-2.74%) | 4.032 → 3.396 (-15.79%) | 17.826 → 16.930 (-5.03%) |

## Animation and thumbnail timing

[Real animations](stage91-real-motion.json) include 24 originals each for GIF, WebP and APNG. Measured loops exclude presentation sleeps.

| Host and input | Frames | Thumbnail, ms | First frame, ms | Loop, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 GIF | 1233 | 0.426 → 0.431 (+1.31%) | 3.564 → 3.577 (+0.35%) | 8.874 → 8.320 (-6.25%) |
| Windows AMD64 WEBP | 1267 | 5.952 → 5.962 (+0.18%) | 18.252 → 18.494 (+1.32%) | 77.748 → 79.029 (+1.65%) |
| Windows AMD64 APNG | 1692 | 0.648 → 0.644 (-0.61%) | 38.961 → 38.833 (-0.33%) | 39.814 → 39.675 (-0.35%) |
| Windows AMD64 ALL | 4192 | 1.180 → 1.183 (+0.29%) | 13.634 → 13.695 (+0.45%) | 30.173 → 29.658 (-1.71%) |
| Windows ARM64 GIF | 1233 | 0.408 → 0.411 (+0.80%) | 2.601 → 2.575 (-0.97%) | 4.827 → 4.739 (-1.82%) |
| Windows ARM64 WEBP | 1267 | 4.085 → 4.107 (+0.53%) | 11.024 → 10.946 (-0.71%) | 40.621 → 40.439 (-0.45%) |
| Windows ARM64 APNG | 1692 | 0.737 → 0.738 (+0.09%) | 37.698 → 37.599 (-0.26%) | 38.460 → 38.366 (-0.24%) |
| Windows ARM64 ALL | 4192 | 1.071 → 1.076 (+0.47%) | 10.262 → 10.196 (-0.65%) | 19.610 → 19.445 (-0.84%) |
| macOS 15 GIF | 1233 | 0.235 → 0.243 (+3.25%) | 1.235 → 1.232 (-0.19%) | 4.063 → 4.047 (-0.40%) |
| macOS 15 WEBP | 1267 | 3.009 → 3.029 (+0.66%) | 10.101 → 10.087 (-0.14%) | 43.969 → 43.575 (-0.90%) |
| macOS 15 APNG | 1692 | 0.573 → 0.572 (-0.16%) | 35.283 → 35.297 (+0.04%) | 35.786 → 35.793 (+0.02%) |
| macOS 15 ALL | 4192 | 0.740 → 0.749 (+1.24%) | 7.606 → 7.598 (-0.10%) | 18.559 → 18.480 (-0.43%) |
| macOS 26 GIF | 1233 | 0.264 → 0.274 (+3.78%) | 1.615 → 1.617 (+0.10%) | 5.403 → 5.417 (+0.26%) |
| macOS 26 WEBP | 1267 | 2.899 → 2.947 (+1.63%) | 11.506 → 11.551 (+0.39%) | 55.097 → 55.508 (+0.75%) |
| macOS 26 APNG | 1692 | 0.591 → 0.594 (+0.50%) | 39.522 → 39.519 (-0.01%) | 40.089 → 40.089 (+0.00%) |
| macOS 26 ALL | 4192 | 0.768 → 0.783 (+1.96%) | 9.022 → 9.037 (+0.16%) | 22.853 → 22.929 (+0.33%) |

| Host and input | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| Windows AMD64 GIF | 2.333 → 2.382 (+2.08%) | 3.358 → 3.472 (+3.42%) | 8 |
| Windows AMD64 WebP | 9.990 → 10.060 (+0.69%) | 13.628 → 15.241 (+11.84%) | 17 |
| Windows AMD64 APNG | 25.854 → 25.861 (+0.03%) | 47.390 → 41.487 (-12.46%) | 13 |
| Windows ARM64 GIF | 1.848 → 1.776 (-3.85%) | 2.037 → 2.819 (+38.40%) | 19 |
| Windows ARM64 WebP | 5.791 → 5.713 (-1.34%) | 7.207 → 6.269 (-13.01%) | 17 |
| Windows ARM64 APNG | 29.518 → 29.364 (-0.52%) | 36.692 → 33.917 (-7.56%) | 20 |

## Apple file provider and viewer on original files

The [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53301176089) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53301176165) jobs launched a fresh native helper for each input, build and trial in balanced order. The [probe](../tools/stage76_mac.cpp) calls the same file provider as the Quick Look extension. It times 256 px, an immediate repeat, then 96, 128, 512 and 1,024 px. File reads are included. The operating system file cache was not flushed. Finder, extension start-up and physical scanout are outside these numbers. Each animation then goes through the viewer with native row packing. Timing includes preparing and advancing one entire loop, excluding scheduled sleeps and verification. All six thumbnails and every displayed frame and delay contribute to the digest.

The [input selector](../tools/stage76_mac.py) checks lengths and SHA-256 on the 40 public inputs. The table uses geometric means of four-trial per-file medians in ms. The p95 column pools all first requests in the row. Peak resident memory in MiB covers the entire process for that file. [Per-file results](stage91-provider.json) include all timed sizes.

| Host | Public files | First 256 px, ms | First p95, ms | Repeat, ms | First frame, ms | Loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 8 HEIC | 62.442 → 60.389 (-3.3%) | 982.494 → 1037.318 (+5.6%) | 25.256 → 24.214 (-4.1%) | — | — | 121.3 → 124.1 (+2.4%) |
| macOS 15 | 8 JPEG XL | 171.957 → 165.171 (-3.9%) | 551.401 → 472.888 (-14.2%) | 0.250 → 0.253 (+1.2%) | — | — | 74.1 → 73.7 (-0.5%) |
| macOS 15 | 12 WebP | 2.782 → 2.798 (+0.6%) | 6.259 → 6.110 (-2.4%) | 0.095 → 0.092 (-3.3%) | 8.509 → 8.861 (+4.1%) | 47.675 → 47.850 (+0.4%) | 25.7 → 25.7 (-0.3%) |
| macOS 15 | 12 APNG | 0.889 → 0.864 (-2.9%) | 1.744 → 1.214 (-30.4%) | 0.040 → 0.040 (-0.4%) | 41.649 → 41.937 (+0.7%) | 42.235 → 42.508 (+0.6%) | 20.6 → 20.6 (-0.1%) |
| macOS 26 | 8 HEIC | 70.791 → 73.290 (+3.5%) | 1156.242 → 1331.876 (+15.2%) | 28.179 → 29.551 (+4.9%) | — | — | 102.7 → 102.7 (-0.1%) |
| macOS 26 | 8 JPEG XL | 199.896 → 197.057 (-1.4%) | 553.807 → 602.274 (+8.8%) | 0.323 → 0.320 (-0.8%) | — | — | 70.2 → 70.5 (+0.4%) |
| macOS 26 | 12 WebP | 2.876 → 2.586 (-10.1%) | 6.582 → 6.262 (-4.9%) | 0.136 → 0.115 (-15.4%) | 9.199 → 8.466 (-8.0%) | 48.587 → 48.538 (-0.1%) | 23.3 → 23.2 (-0.6%) |
| macOS 26 | 12 APNG | 0.997 → 1.003 (+0.6%) | 1.600 → 1.777 (+11.0%) | 0.062 → 0.066 (+5.9%) | 46.689 → 46.686 (-0.0%) | 47.518 → 47.598 (+0.2%) | 21.5 → 21.6 (+0.1%) |

### Fixed inputs in the same file provider

The four CPV-2 inputs were generated in a separate process and used as files in the same test. A new helper was launched for each trial. Values are medians.

| Host | Input | First 256 px, ms | Immediate repeat, ms | Whole loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | HEIC | 74.309 → 64.199 (-13.6%) | 0.115 → 0.121 (+5.6%) | — | 116.4 → 95.4 (-18.1%) |
| macOS 15 | JPEG XL | 16.482 → 16.891 (+2.5%) | 0.123 → 0.139 (+13.0%) | — | 57.2 → 61.7 (+7.9%) |
| macOS 15 | WebP | 3.029 → 2.954 (-2.5%) | 1.509 → 1.505 (-0.3%) | 3.517 → 3.695 (+5.0%) | 57.5 → 57.4 (-0.0%) |
| macOS 15 | APNG | 4.273 → 4.304 (+0.7%) | 0.075 → 0.096 (+27.3%) | 15.030 → 17.088 (+13.7%) | 40.6 → 40.7 (+0.1%) |
| macOS 26 | HEIC | 77.633 → 73.295 (-5.6%) | 0.110 → 0.144 (+30.2%) | — | 57.2 → 57.2 (+0.1%) |
| macOS 26 | JPEG XL | 24.701 → 23.874 (-3.3%) | 0.173 → 0.172 (-0.9%) | — | 29.6 → 29.6 (-0.0%) |
| macOS 26 | WebP | 3.509 → 3.591 (+2.3%) | 1.503 → 1.565 (+4.1%) | 4.788 → 4.074 (-14.9%) | 58.3 → 58.4 (+0.2%) |
| macOS 26 | APNG | 5.021 → 5.552 (+10.6%) | 0.118 → 0.118 (-0.1%) | 19.707 → 19.445 (-1.3%) | 41.0 → 41.1 (+0.2%) |

### Isolated first request

The [fresh-process test](../tools/stage78_first.py) made one 256 px request in each new [native worker](../tools/stage78_first.cpp). Timing begins inside the process before opening the file. It excludes executable launch, Finder scheduling and display. Each version ran eight times per file in balanced order. The result includes file access and decoding, with no previous thumbnails in the process. The operating system may have cached file bytes. The two versions agreed on the dimensions, alpha and pixel digest of every pair. The [same test](../tools/stage78_first.py) compared eight cached sizes with fresh stream decodes byte for byte. See the [per-file measurements](stage91-first.json).

The figures use the geometric mean of per-file medians. The 95th percentile pools all observations in each row. This set contains HEIC, JPEG XL, animated WebP and APNG.

| System and input | Files | First request, ms | p95, ms | Faster file medians |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 HEIC | 8 | 59.096 → 57.967 (-1.91%) | 1180.125 → 1204.597 (+2.07%) | 6 |
| macOS 15 JXL | 8 | 154.700 → 153.179 (-0.98%) | 471.516 → 496.397 (+5.28%) | 5 |
| macOS 15 WEBP | 12 | 2.364 → 2.342 (-0.91%) | 5.149 → 5.083 (-1.30%) | 5 |
| macOS 15 APNG | 12 | 0.841 → 0.913 (+8.50%) | 1.451 → 1.607 (+10.75%) | 2 |
| macOS 15 ALL | 40 | 7.617 → 7.739 (+1.60%) | 562.033 → 577.792 (+2.80%) | 18 |
| macOS 26 HEIC | 8 | 68.121 → 69.291 (+1.72%) | 1166.500 → 1154.885 (-1.00%) | 3 |
| macOS 26 JXL | 8 | 192.030 → 188.069 (-2.06%) | 485.181 → 478.632 (-1.35%) | 6 |
| macOS 26 WEBP | 12 | 2.287 → 2.334 (+2.03%) | 4.607 → 7.196 (+56.18%) | 4 |
| macOS 26 APNG | 12 | 0.861 → 0.856 (-0.51%) | 1.142 → 1.307 (+14.39%) | 7 |
| macOS 26 ALL | 40 | 8.158 → 8.189 (+0.38%) | 640.224 → 632.483 (-1.21%) | 20 |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.8.5 and B is 1.8.6. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage91-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53301176089)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 13.219 → 13.221 (+0.0%) | 12.877 → 12.750 (-1.0%) | 14.538 → 14.534 (-0.0%) | 5 |
| PNG | 36.826 → 35.844 (-2.7%) | 35.655 → 35.508 (-0.4%) | 41.517 → 44.840 (+8.0%) | 3 |
| WebP | 90.804 → 88.919 (-2.1%) | 85.610 → 86.613 (+1.2%) | 100.923 → 113.446 (+12.4%) | 3 |
| HEIC | 75.712 → 58.277 (-23.0%) | 73.766 → 57.906 (-21.5%) | 93.970 → 65.865 (-29.9%) | 8 |
| AVIF | 90.264 → 92.268 (+2.2%) | 94.439 → 92.558 (-2.0%) | 119.415 → 105.701 (-11.5%) | 6 |
| JPEG XL | 24.670 → 25.403 (+3.0%) | 24.518 → 23.840 (-2.8%) | 32.905 → 28.360 (-13.8%) | 4 |
| GIF | 0.211 → 0.325 (+53.9%) | 0.121 → 0.134 (+11.0%) | 0.252 → 0.586 (+132.6%) | 3 |
| Animated WebP | 2.532 → 2.409 (-4.9%) | 2.562 → 2.426 (-5.3%) | 4.156 → 3.864 (-7.0%) | 5 |
| APNG | 5.030 → 5.139 (+2.2%) | 4.873 → 5.207 (+6.9%) | 6.546 → 9.713 (+48.4%) | 1 |
| BMP | 5.223 → 5.585 (+6.9%) | 4.838 → 5.045 (+4.3%) | 5.638 → 7.844 (+39.1%) | 2 |
| **Geometric mean** | 12.645 → 12.915 (+2.1%) | 11.724 → 11.568 (-1.3%) | 15.628 → 17.382 (+11.2%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53301176165)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 13.392 → 12.834 (-4.2%) | 13.329 → 13.092 (-1.8%) | 19.477 → 16.024 (-17.7%) | 4 |
| PNG | 36.048 → 35.262 (-2.2%) | 37.667 → 37.969 (+0.8%) | 50.632 → 48.570 (-4.1%) | 5 |
| WebP | 93.747 → 84.953 (-9.4%) | 81.215 → 77.540 (-4.5%) | 97.738 → 94.978 (-2.8%) | 4 |
| HEIC | 76.309 → 66.785 (-12.5%) | 66.873 → 54.160 (-19.0%) | 82.446 → 71.280 (-13.5%) | 7 |
| AVIF | 92.649 → 95.529 (+3.1%) | 91.332 → 89.204 (-2.3%) | 119.438 → 110.476 (-7.5%) | 6 |
| JPEG XL | 23.576 → 26.811 (+13.7%) | 22.830 → 23.413 (+2.6%) | 29.603 → 29.673 (+0.2%) | 3 |
| GIF | 0.191 → 0.200 (+4.7%) | 0.112 → 0.112 (+0.1%) | 0.147 → 0.318 (+116.5%) | 4 |
| Animated WebP | 2.378 → 2.405 (+1.1%) | 2.034 → 2.076 (+2.1%) | 2.819 → 3.925 (+39.2%) | 2 |
| APNG | 5.614 → 5.395 (-3.9%) | 5.269 → 5.210 (-1.1%) | 10.340 → 7.373 (-28.7%) | 7 |
| BMP | 4.610 → 4.674 (+1.4%) | 4.372 → 4.613 (+5.5%) | 7.578 → 7.830 (+3.3%) | 5 |
| **Geometric mean** | 12.439 → 12.307 (-1.1%) | 11.152 → 10.929 (-2.0%) | 15.702 → 16.199 (+3.2%) | |

## Frame retention on Apple silicon

The [retention test](stage91-held.json) includes decoder work and frame handoff while retaining published images.

| System | Input | Decode, ms | Advance and publish, ms | Total median, ms | Total p95, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | JPEG | 25.691 → 26.664 (+3.79%) | — | 25.691 → 26.664 (+3.79%) | 47.187 → 43.332 (-8.17%) |
| macOS 15 | PNG | 35.922 → 36.447 (+1.46%) | — | 35.922 → 36.447 (+1.46%) | 50.461 → 54.944 (+8.89%) |
| macOS 15 | WebP | 76.649 → 76.011 (-0.83%) | — | 76.649 → 76.011 (-0.83%) | 91.693 → 106.552 (+16.21%) |
| macOS 15 | GIF | 1.607 → 1.677 (+4.35%) | 0.026 → 0.025 (-2.68%) | 1.625 → 1.702 (+4.75%) | 2.746 → 2.696 (-1.84%) |
| macOS 15 | Animated WebP | 3.473 → 3.784 (+8.97%) | 9.527 → 9.510 (-0.18%) | 13.052 → 13.430 (+2.90%) | 24.612 → 33.640 (+36.68%) |
| macOS 15 | APNG | 16.020 → 17.727 (+10.66%) | 7.079 → 9.974 (+40.89%) | 23.680 → 27.711 (+17.02%) | 37.349 → 40.607 (+8.72%) |
| macOS 26 | JPEG | 28.930 → 27.882 (-3.62%) | — | 28.930 → 27.882 (-3.62%) | 38.825 → 36.415 (-6.21%) |
| macOS 26 | PNG | 36.086 → 35.341 (-2.06%) | — | 36.086 → 35.341 (-2.06%) | 41.394 → 43.695 (+5.56%) |
| macOS 26 | WebP | 69.697 → 72.178 (+3.56%) | — | 69.697 → 72.178 (+3.56%) | 81.374 → 84.415 (+3.74%) |
| macOS 26 | GIF | 0.953 → 1.065 (+11.72%) | 0.028 → 0.025 (-7.64%) | 0.984 → 1.092 (+10.97%) | 1.866 → 1.686 (-9.62%) |
| macOS 26 | Animated WebP | 5.456 → 6.149 (+12.70%) | 4.224 → 4.531 (+7.25%) | 9.848 → 10.714 (+8.79%) | 12.232 → 14.338 (+17.21%) |
| macOS 26 | APNG | 20.743 → 20.753 (+0.05%) | 4.239 → 4.313 (+1.74%) | 25.079 → 25.438 (+1.43%) | 32.096 → 34.351 (+7.03%) |

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage91-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53301176089) | GIF | 2.022 → 1.938 (-4.1%) | 2.775 → 3.169 (+14.2%) | 0.039 → 0.032 (-18.7%) | 4 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53301176089) | WebP | 8.609 → 8.281 (-3.8%) | 15.474 → 13.836 (-10.6%) | 4.810 → 4.930 (+2.5%) | 5 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53301176089) | APNG | 20.793 → 22.553 (+8.5%) | 29.652 → 36.367 (+22.6%) | 4.117 → 5.211 (+26.6%) | 3 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53301176165) | GIF | 1.041 → 1.119 (+7.5%) | 1.236 → 1.407 (+13.9%) | 0.039 → 0.045 (+14.0%) | 2 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53301176165) | WebP | 9.687 → 9.672 (-0.2%) | 11.150 → 12.197 (+9.4%) | 3.579 → 3.745 (+4.6%) | 3 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53301176165) | APNG | 25.504 → 25.236 (-1.1%) | 29.198 → 31.082 (+6.5%) | 3.626 → 3.754 (+3.5%) | 4 |

## Installers and verification

The standalone packages were compiled for Windows x64 (AMD64), Windows ARM64 and Apple silicon. The release uses the package built on macOS 26 with a macOS 15.0 minimum. Both Mac versions tested the same installer. The [installation tests](stage91-lifecycle.json) covered installing 1.8.5, upgrading to the candidate, running the viewer and removing it on all four release systems. Windows installers and the macOS package are unsigned. The macOS application uses an ad hoc signature and has no Apple notarization.

| Workflow | GitHub Actions run |
| --- | ---: |
| cameras | [53300040488](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040488) |
| corpus | [53300040603](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040603) |
| folders | [53300040515](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040515) |
| independent | [53300040649](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040649) |
| install | [53306792201](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53306792201) |
| interleave | [53300040589](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040589) |
| jxl | [53300040375](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040375) |
| loops | [53300040608](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040608) |
| mac15 | [53301176089](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53301176089) |
| mac26 | [53301176165](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53301176165) |
| main | [53301176112](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53301176112) |
| mobile | [53300040436](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040436) |
| motionwin | [53300040671](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040671) |
| navigation | [53300040474](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040474) |
| opening | [53300040611](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040611) |
| paired | [53300040668](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040668) |
| photos | [53300040385](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040385) |
| photos26 | [53311744144](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53311744144) |
| pixels | [53300040456](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040456) |
| rive | [53300040475](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040475) |
| sanitized | [53300040686](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040686) |
| sensors | [53300040387](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040387) |
| source | [53300040446](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040446) |
| suite | [53300040383](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040383) |
| transforms | [53300040564](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040564) |
| vectors | [53300040442](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040442) |
| vvc | [53300040441](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53300040441) |

## Additional measurement files

* [stage91-apple-pairs.csv](stage91-apple-pairs.csv)
* [stage91-systems.json](stage91-systems.json)
* [stage91-interleave.json](stage91-interleave.json)

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.8.6) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53313128281)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.8.5 and skipped the update from 1.8.6.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.8.6-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.6/ClassicPhotoViewer-1.8.6-Windows-ARM64-source.zip) | 2061242 | `85a7b826ce866328b47daca7dd4200846b02f2b61d149df5e75f89f6789e0abe` |
| [ClassicPhotoViewer-1.8.6-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.6/ClassicPhotoViewer-1.8.6-Windows-x64-AMD64-source.zip) | 2061092 | `ff779d6ef875458e625e0f8cab81c63bcc728587754a7aa0ce66e10e3ef5723b` |
| [ClassicPhotoViewer-1.8.6-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.6/ClassicPhotoViewer-1.8.6-macOS-Apple-silicon-arm64-source.zip) | 1917854 | `a4e22ce49fa306839a4b55d7628ae9a1916074215695228218b6a13e8d03c9fe` |
| [ClassicPhotoViewer-1.8.6-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.6/ClassicPhotoViewer-1.8.6-macOS-Apple-silicon-arm64.pkg) | 6618184 | `dd01f4b25f694168a6d04eb8943a0fcb8b13bb5ba97366729ce6199a3879b053` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.6/ClassicPhotoViewerSetup-arm64.exe) | 14301696 | `735c4ec47cc4e9462d1e4d2cce3919cfa25b1d005dfa05084b1cb5174e3669f1` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.6/ClassicPhotoViewerSetup.exe) | 15066112 | `98de86ba5b02f79b70eb5f706e5facd827848dbca0e76107dc290557de76ece9` |
