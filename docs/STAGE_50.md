# Stage 50 · Classic Photo Viewer UI 1.4.5

[Roadmap](ROADMAP_AFTER_1.4.0.md) · [Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.4.5) · [Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.4.5)

The Windows x64 (AMD64), Windows ARM64 and macOS Apple silicon (arm64) applications share project-owned C++23 decoders. The same implementations supply thumbnails. Independent reference software runs only in offline tests. CPV-2 remains the default, CPV-3 is optional and the benchmark inputs, units and scoring are unchanged.

## Results at a glance

* Kodak DC25 K25 and Sigma Quattro development improved on the tested sensor layouts. The sensor comparison and camera preview comparison measure different things.
* Both local PDF cases and 81 complete AVIF first images now display. Additional partial results are marked separately in the recovery table.
* All 1,192 registered test executions passed across six builds. The compatibility replay matched all 2,736 expected outcomes. A separate animation test covered 89,885 frames.
* The WebP decoder uses short VP8L copy paths and skips zero contributions in the inverse transform. Apple silicon also has updated vector paths for PNG prediction, checksums, recurring byte sequences and GIF palette output. All timed CPV-2 cases verify pixel digests.

## Performance against 1.4.4

Below, 1.4.4 → 1.4.5 gives wall time. Lower is faster. Each interleaved row uses 56 samples per build on the same host. The final row uses the mean of repeated file-backed thumbnail medians and includes file handling. The full tables include p95 and each individual CPV-2 case.

| Median time in ms | macOS 15 arm64 | macOS 26 arm64 |
| --- | ---: | ---: |
| PNG 12 MP RGBA | 40.915 → 41.369 (+1.1%) | 42.690 → 40.630 (-4.8%) |
| WebP lossless | 2.279 → 2.208 (-3.1%) | 1.548 → 1.530 (-1.2%) |
| WebP lossy | 108.870 → 90.282 (-17.1%) | 109.692 → 93.150 (-15.1%) |
| GIF | 2.034 → 1.865 (-8.3%) | 1.913 → 1.667 (-12.9%) |
| Animated WebP | 14.506 → 12.974 (-10.6%) | 12.070 → 12.037 (-0.3%) |
| APNG | 22.763 → 23.727 (+4.2%) | 23.519 → 23.201 (-1.4%) |
| PNG 12 MP thumbnail, 256 px | 38.088 → 39.531 (+3.8%) | 47.721 → 45.723 (-4.2%) |
| PNG file thumbnail, 256 px | 34.19 → 32.75 (-4.2%) | 36.37 → 38.20 (+5.0%) |

In the complete CPV-2 suite, the animation score rose 15.6% on macOS 15 and 9.0% on macOS 26. Both WebP stills decoded faster on both systems. The overall Mac scores fell 0.5% and 0.2%. Individual results varied. In the separate interleaved measurements, APNG on macOS 15 took 4.2% longer, and the 256 px PNG thumbnail in memory took 3.8% longer.

The additional file test alternated 16 processes per build. The 256 px PNG warm median improved from 29.64 to 28.37 ms on macOS 15. On macOS 26 it increased from 38.18 to 39.32 ms, with eight wins in 16 pairs. The other four sizes improved on both systems. Across ten inputs at five sizes, the original file test measured a 7.98% reduction in total warm thumbnail time on macOS 15 and 5.79% on macOS 26. The sum of first file-open times before drawing rose 2.73% and 13.98% respectively. In separate AppKit launches, lossy WebP took 9.6% and 16.3% less time from the open request to first display. Lossless WebP on macOS 26 took 15.4% longer on that path. These results come from virtual Apple M1 hosts. They do not establish a speedup for every format or size.

The complete CPV-2 Standard suite averaged the per-run medians across four runs per Mac and build. The table below covers selected inputs within the 28-case suite.

| CPV-2 input, median ms | macOS 15 arm64 | macOS 26 arm64 |
| --- | ---: | ---: |
| WebP 4 MP lossless | 2.76 → 2.44 (-11.7%) | 1.73 → 1.48 (-14.2%) |
| WebP 12 MP lossy | 90.52 → 84.69 (-6.4%) | 88.42 → 74.08 (-16.2%) |
| GIF 800 x 600 | 1.98 → 1.89 (-4.6%) | 1.56 → 1.35 (-13.2%) |
| Animated WebP 1080p | 14.57 → 12.33 (-15.4%) | 11.84 → 11.23 (-5.1%) |
| APNG 1080p | 26.57 → 20.98 (-21.0%) | 20.55 → 19.83 (-3.5%) |
| PNG 256 px | 33.49 → 33.24 (-0.7%) | 39.82 → 32.50 (-18.4%) |

CPV-2 Standard scores compare 1.4.4 → 1.4.5. Higher scores are better.

| Host | Overall | Photos | Thumbnails | Animation |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 29393.23 → 30530.39 (+3.9%) | 24805.34 → 25832.42 (+4.1%) | 31144.10 → 32720.42 (+5.1%) | 107846.14 → 108439.94 (+0.6%) |
| Windows ARM64 | 28666.10 → 29530.49 (+3.0%) | 23791.23 → 24472.52 (+2.9%) | 27202.02 → 28985.65 (+6.6%) | 134249.63 → 135238.60 (+0.7%) |
| macOS 26 arm64 | 43242.25 → 43173.19 (-0.2%) | 37232.42 → 36569.93 (-1.8%) | 42073.03 → 43812.30 (+4.1%) | 148409.85 → 161800.80 (+9.0%) |
| macOS 15 arm64 | 34660.52 → 34492.75 (-0.5%) | 29355.49 → 28772.03 (-2.0%) | 38611.01 → 37035.01 (-4.1%) | 119629.49 → 138324.15 (+15.6%) |

[Per-case performance](stage50-performance.json) · [Interleaved samples](stage50-paired.json) · [PNG file measurements](stage50-streams.json) · [Playback totals](stage50-motion.json) · [Replay by format](stage50-replay.json)

## RAW colour and sensor reconstruction

The [Kodak DC25 renderer](../src/kodak_dc25.inc) develops the sensor data first. It measures fractional area averages against the camera's RGB reference at 80 × 60. Half of the patches fit a regularised global colour correction, the other half check whether to accept it. Only a bounded correction is applied, using lookup tables. The displayed detail comes from sensor samples. The mean absolute 8-bit RGB error on the validation half improved from 13.868 to 13.289 across six K25 files. The validation patches are used in model selection, so this measures consistency with the in-camera rendering. It cannot establish absolute colour accuracy.

For [Sigma Quattro](../src/camera_foveon.cpp) the renderer checks masked margins at both edges before modifying black levels. It tests for attenuation before reconstructing single or paired detector sites along the smoother direction. The three supported sensor layouts keep their original red, green and blue sampling grids. Each layer uses its own black and white levels. The original unpacked RAW data remains available without these display corrections.

| RAW sample | Mean absolute RGB error against camera reference, 1.4.4 → 1.4.5 | Sum of absolute sensor code differences, 1.4.4 → 1.4.5 |
| --- | ---: | ---: |
| K25 DC0002H.K25 | 16.211 → 16.128 | — |
| K25 DC0003H.K25 | 11.011 → 10.556 | — |
| K25 DC0004H.K25 | 10.810 → 9.993 | — |
| K25 DC0005H.K25 | 10.319 → 9.198 | — |
| K25 DC0007S.K25 | 16.900 → 16.280 | — |
| K25 DC0008S.K25 | 17.959 → 17.578 | — |
| X3F 1111 | 7.618 → 7.639 | 149,417,169 → 10,468,736 |
| X3F 2494 | 7.085 → 7.023 | 82,904,038 → 3,181,947 |
| X3F 5540 | 10.200 → 10.101 | 164,090,658 → 7,513,550 |
| X3F 6756 | 6.577 → 6.248 | 71,059,815 → 6,673,563 |

The sensor comparison covers all active stored samples on the four Quattro captures. The comparator is an independent rawpy/LibRaw unpack with its own masked-pixel corrections. Aggregate absolute error fell by 94.0%. Different interpolation choices still produce nonzero residuals. Camera RGB comparison uses centred, aspect-matched 120 × 80 samples. The DP0 camera image has a 4:3 crop. Its mean error increased by 0.021 out of 255 while the other three decreased. Camera tone curves, colour transforms and framing remain approximate.

All ten files rendered from sensor data. Memory and seekable thumbnails agreed byte for byte at five requested sizes. The wider X3F replay checked 18 captures against the [1.4.4 manifest](stage49-cameras.csv). 14 display digests and 18 thumbnail digests were unchanged. [Public source URLs, input digests and measurements](stage50-colour.json) · [X3F results](stage50-x3f.json)

## Colour and high dynamic range

* The automated suites exercise ICC handling, Display P3, CMYK, Ultra HDR gain maps, half-float values and linear output. The new analytical comparison checks all 4,096 neutral code values for each of 12-bit PQ and HLG at 203 cd/m² reference white. SDR output is within one 8-bit code per channel. No physical display luminance or EDR headroom was measured.
* 1,300 JPEG XR display and thumbnail cases passed the offline checks, including 16-bit, linear and CMYKA inputs. The 63 ISO JPEG XT streams passed for SDR bases and thumbnails. Full JPEG XT HDR residual reconstruction remains outside this result.
* 100 JP2 and 100 J2K comparisons passed. In both HTJ2K container forms, the independent comparison covered 192 lossless and 48 lossy cases. For each form 675 of 2,026,734 lossy sample comparisons differed by more than one code.
* The OpenEXR comparison covered 32 images and thumbnails each for B44, B44A, DWAA and DWAB. The maximum code error was one. Multipart and named layers, deep scanlines and tiles, premultiplied alpha and ACES AP0/AP1 white adaptation also passed.

## Display and thumbnail recovery

The figures below cover 169 local test inputs. They include damaged data and files carrying an unrelated extension. These inputs, paths and identifiers are excluded from the repository. A successful thumbnail means the viewer returned actual image pixels at requested long edges of 96, 128, 256, 512 and 1024 px, subject to the source size. Partial results remain separate from complete images.

| Input group | Files | Full first image | Partial | Rejected |
| --- | ---: | ---: | ---: | ---: |
| PDF | 2 | 2 | 0 | 0 |
| AVIF | 90 | 81 | 8 | 1 |
| Indexed bitmap fragments | 34 | 0 | 34 | 0 |
| Additional BMP inputs | 14 | 0 | 12 | 2 |
| PNG inputs | 29 | 0 | 2 | 27 |
| Total | 169 | 83 | 56 | 30 |

* **PDF.** The Standard handler accepts revision 6 files with AESV3 streams when ordinary empty-user-password authentication succeeds and the permissions block validates. A required nonempty user password remains unsupported. The renderer handles calibrated RGB and grey images, indexed palettes, indirect colour spaces and supported ICC profiles. Both previously rejected pages open. At 1191 × 1684, the mean absolute RGB differences from an independent Poppler render were 2.82 and 5.38 on an 8-bit scale. Font rendering, interpolation and edge coverage can differ.
* **AVIF.** 60 files contain multiple independent resources. The first complete AVIF is isolated before parsing its item table. It remains a still image. 21 other complete images use 4:4:4 with an inapplicable chroma position indication. Explicit auxiliary alpha items use the full resolution luma plane. A strict independent AV1 decode accepted the same 81 complete inputs. Mean absolute RGB difference from an independent AVIF render averaged 0.056 on an 8-bit scale for those files. Alpha matched exactly. Nine AV1 payloads failed strict decoding. Six had usable pixels with an invalid tail and two retained enough complete rows to show a partial image. A malformed alpha payload was rejected. The recovery path is limited to supported single-tile still pictures.
* **BMP.** Complete BGR triples in interrupted 24-bit BI_RGB rows retain their canvas positions. Missing pixels stay transparent. An indexed fragment has to match a constrained layout with a second DIB at the end of its index plane. With no reliable palette, the viewer shows the surviving indices in grey. These tones cannot reproduce the missing original colours. Two other inputs lack the bitmap signature.
* **PNG.** The thumbnail metadata walk stops at the image end or an invalid chunk type. Zero-filled tails can no longer exhaust the metadata budget before the PNG decoder examines the available rows. One interlaced image retained two complete Adam7 passes and two rows of the third. Another retained 95 whole rows out of 1,280. Of 27 other inputs with no PNG header, two contain separate embedded PNG resources and 25 contain no PNG signature. All 108 distinct embedded PNGs with valid chunk checksums opened independently. Their memory and stream thumbnails matched at all five sizes. This count is separate from the file table. The viewer does not treat arbitrary files as resource collections.

[Stage 50 regression fixtures](../tests/stage50_tests.cpp) cover public, generated cases. They exercise the PDF authentication and colour paths, loss of BMP data, interrupted PNGs, AVIF boundaries, sensor correction and transfer functions. The application, Quick Look provider and Explorer provider use the project's native decoders.

## Qualification and limits

The tested revision is [`9cebb42a8c`](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/9cebb42a8c9231b7d15857cf056bfb57627bf70dd077e70468c2e00dde6c2375). A documentation-only correction in the source packages points to this report. All code and build files match the tested revision. The production source export is [`d9b94a5743`](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/d9b94a5743e81dd2880972b34c77945a0919f4ddc10cf23a8c25751b2654c06a).

* [Windows, macOS 15 and Linux](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52139139970) · [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52139139965) · [Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52139140101) · [First display](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52139140026) · [Interleaved decode](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52139139865)
* The compatibility replay used SHA-256 checks for each fixture. 2,718 of 2,736 supplied an image and 2,718 provided a thumbnail. There were 25 partial images, 4 base images, 2 posters and 18 expected rejections. Matching a known rejection does not imply decoding that file.
* Separate [playback](../tools/stage48_playback.cpp) checks processed 1,485 APNG, GIF and WebP inputs, verified all 89,885 frames against single-thread scalar output and compared seekable and memory thumbnail pixels at five sizes. These sets overlap other test sets. Input counts must not be summed as distinct files across suites.
* Native tests cover Windows installation, removal, shell integration, the macOS application bundle, Quick Look, AppKit, and benchmark controls. Hosted runners cannot verify a particular physical display, a manual Finder or Explorer session or cold boot performance. The Windows installers are unsigned. The macOS app is ad hoc signed and its installer is unsigned and unnotarised.

## Interleaved Apple silicon measurements

Both builds run on the same runner within each comparison. Each of eight process starts per build and input includes one warm-up and seven timed samples. The process order alternates in both directions. All 56 samples per build check a digest of every decoded byte against the same CPV-2 reference. Numbers are milliseconds for one image or one thumbnail or the sum of all twelve animation frame times. Lower is better.

| Host | Case | Median ms | p95 ms |
| --- | --- | ---: | ---: |
| macOS 15 | PNG 12 MP RGBA | 40.915 → 41.369 (+1.1%) | 63.980 → 60.907 (-4.8%) |
| macOS 15 | WebP lossless | 2.279 → 2.208 (-3.1%) | 2.729 → 2.546 (-6.7%) |
| macOS 15 | WebP lossy | 108.870 → 90.282 (-17.1%) | 125.235 → 126.380 (+0.9%) |
| macOS 15 | GIF | 2.034 → 1.865 (-8.3%) | 2.723 → 3.207 (+17.8%) |
| macOS 15 | Animated WebP | 14.506 → 12.974 (-10.6%) | 18.937 → 16.705 (-11.8%) |
| macOS 15 | APNG | 22.763 → 23.727 (+4.2%) | 30.122 → 32.832 (+9.0%) |
| macOS 15 | PNG 12 MP thumbnail, 256 px | 38.088 → 39.531 (+3.8%) | 46.660 → 46.106 (-1.2%) |
| macOS 26 | PNG 12 MP RGBA | 42.690 → 40.630 (-4.8%) | 65.279 → 54.896 (-15.9%) |
| macOS 26 | WebP lossless | 1.548 → 1.530 (-1.2%) | 3.135 → 2.602 (-17.0%) |
| macOS 26 | WebP lossy | 109.692 → 93.150 (-15.1%) | 151.391 → 125.659 (-17.0%) |
| macOS 26 | GIF | 1.913 → 1.667 (-12.9%) | 2.699 → 2.681 (-0.7%) |
| macOS 26 | Animated WebP | 12.070 → 12.037 (-0.3%) | 19.909 → 15.368 (-22.8%) |
| macOS 26 | APNG | 23.519 → 23.201 (-1.4%) | 32.177 → 38.263 (+18.9%) |
| macOS 26 | PNG 12 MP thumbnail, 256 px | 47.721 → 45.723 (-4.2%) | 73.413 → 79.576 (+8.4%) |

## Further file-backed PNG measurements

The initial file test and in-memory CPV-2 results on macOS 26 differed in direction. The [additional run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52143353921) keeps the first measurements above and repeats just the 12 MP PNG file. It uses the same Quick Look entry point in [stage25_mac_io.cpp](../tools/stage25_mac_io.cpp). Each of 16 processes per version opens the file then requests thumbnails at five sizes. The order of 1.4.4 and 1.4.5 alternates in balanced blocks of eight processes. Every thumbnail matches the reference bytes at its size. This measures file access and decoding, excluding Finder and its thumbnail cache.

Cells show the median of the first request times, median of the warm process medians and range of the warm medians, in ms. Each process records nine warm requests at 256 px and five for other sizes. The win count compares warm medians in adjacent process pairs. Lower time is better.

| Host | Edge | First request | Warm median | Warm range in 1.4.4 | Warm range in 1.4.5 | Faster pairs |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 96 | 29.16 → 28.75 (-1.4%) | 29.28 → 28.24 (-3.6%) | 28.53–34.19 | 27.10–31.22 | 14/16 |
| macOS 15 | 128 | 29.07 → 28.41 (-2.3%) | 29.28 → 28.63 (-2.2%) | 28.63–34.08 | 27.60–31.97 | 13/16 |
| macOS 15 | 256 | 30.17 → 28.57 (-5.3%) | 29.64 → 28.37 (-4.3%) | 29.00–38.40 | 27.75–32.98 | 13/16 |
| macOS 15 | 512 | 29.73 → 29.45 (-0.9%) | 29.52 → 28.21 (-4.5%) | 28.97–34.07 | 27.68–32.28 | 13/16 |
| macOS 15 | 1024 | 30.52 → 29.16 (-4.5%) | 30.27 → 29.23 (-3.4%) | 29.56–36.99 | 28.61–34.39 | 13/16 |
| macOS 26 | 96 | 37.23 → 37.76 (+1.4%) | 38.67 → 36.58 (-5.4%) | 32.19–53.22 | 30.07–51.92 | 11/16 |
| macOS 26 | 128 | 39.92 → 37.90 (-5.1%) | 38.59 → 37.20 (-3.6%) | 30.02–63.29 | 29.11–53.92 | 11/16 |
| macOS 26 | 256 | 36.09 → 40.14 (+11.2%) | 38.18 → 39.32 (+3.0%) | 32.14–53.45 | 30.27–48.99 | 8/16 |
| macOS 26 | 512 | 43.13 → 34.13 (-20.9%) | 37.41 → 34.13 (-8.8%) | 30.79–56.19 | 29.34–48.29 | 12/16 |
| macOS 26 | 1024 | 43.09 → 36.85 (-14.5%) | 40.96 → 37.63 (-8.1%) | 32.45–59.10 | 30.46–52.72 | 11/16 |

For each process, the following table sums its five edge times and then takes the median of those sums over the 16 processes for each build. This aggregate is sensitive to sustained host load.

| Host | Five first requests | Five warm medians |
| --- | ---: | ---: |
| macOS 15 | 152.29 → 145.18 (-4.7%) | 148.76 → 142.94 (-3.9%) |
| macOS 26 | 224.97 → 193.25 (-14.1%) | 211.17 → 186.03 (-11.9%) |

## Time to first display across all 15 still images

The [test entry point](../tools/stage45_paint.cpp) invokes the original viewer’s AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The [test builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52139140026) use a disposable checkout. The release app contains no timing entry point. Each file runs in eight fresh processes, alternating old, new, new, old and the reverse. Each cell is the median of four timings in ms per build. Tests use the CPV-2 files on disk with filesystem caching. The first column starts at the C++ entry point, excluding earlier loader work. The second starts at the open request. Both stop when AppKit’s display call returns. Compositor and monitor latency are outside the measurement.

### Full set on macOS 26 arm64

| Input | Entry to display | Open request to display |
| --- | ---: | ---: |
| JPEG 12 MP baseline | 545.59 → 541.34 (-0.78%) | 228.38 → 210.42 (-7.87%) |
| JPEG 24 MP progressive | 862.30 → 781.72 (-9.34%) | 507.40 → 418.26 (-17.57%) |
| JPEG 48 MP baseline | 1537.53 → 869.47 (-43.45%) | 568.50 → 490.43 (-13.73%) |
| PNG 4 MP RGB | 595.44 → 532.84 (-10.51%) | 116.72 → 95.57 (-18.12%) |
| PNG 12 MP RGBA | 538.42 → 613.92 (+14.02%) | 216.98 → 251.50 (+15.91%) |
| WebP 4 MP lossless | 413.50 → 423.03 (+2.30%) | 132.70 → 153.11 (+15.38%) |
| WebP 12 MP lossy | 614.31 → 610.69 (-0.59%) | 348.08 → 291.32 (-16.31%) |
| HEIC 12 MP 8-bit | 663.40 → 617.64 (-6.90%) | 311.79 → 343.90 (+10.30%) |
| HEIC 48 MP 10-bit | 2463.82 → 2558.10 (+3.83%) | 1195.10 → 1192.76 (-0.20%) |
| AVIF 4 MP 8-bit | 678.28 → 722.88 (+6.58%) | 354.75 → 329.53 (-7.11%) |
| AVIF 12 MP 10-bit | 1007.58 → 944.58 (-6.25%) | 698.86 → 642.11 (-8.12%) |
| JPEG XL 12 MP lossy | 598.09 → 587.58 (-1.76%) | 232.03 → 242.25 (+4.40%) |
| JPEG XL 24 MP lossless | 952.84 → 1085.99 (+13.97%) | 564.47 → 618.11 (+9.50%) |
| GIF 800 x 600 | 463.16 → 460.64 (-0.55%) | 87.87 → 83.81 (-4.62%) |
| BMP 12 MP | 521.16 → 531.26 (+1.94%) | 181.36 → 159.39 (-12.11%) |
| BMP 48 MP | 1333.76 → 2015.82 (+51.14%) | 499.21 → 653.09 (+30.82%) |
| **Sum of 15 still-image medians** | 13326.03 → 13436.86 (+0.83%) | 6156.32 → 6091.73 (-1.05%) |

### Full set on macOS 15 arm64

| Input | Entry to display | Open request to display |
| --- | ---: | ---: |
| JPEG 12 MP baseline | 296.23 → 312.35 (+5.44%) | 123.24 → 124.95 (+1.39%) |
| JPEG 24 MP progressive | 445.04 → 505.70 (+13.63%) | 288.27 → 262.57 (-8.92%) |
| JPEG 48 MP baseline | 384.17 → 358.06 (-6.80%) | 206.60 → 201.01 (-2.70%) |
| PNG 4 MP RGB | 205.02 → 227.20 (+10.82%) | 46.68 → 57.95 (+24.14%) |
| PNG 12 MP RGBA | 212.73 → 195.50 (-8.10%) | 91.12 → 74.19 (-18.58%) |
| WebP 4 MP lossless | 203.67 → 202.04 (-0.80%) | 49.76 → 48.72 (-2.09%) |
| WebP 12 MP lossy | 436.52 → 392.12 (-10.17%) | 251.39 → 227.28 (-9.59%) |
| HEIC 12 MP 8-bit | 344.78 → 420.01 (+21.82%) | 213.24 → 239.02 (+12.09%) |
| HEIC 48 MP 10-bit | 1042.66 → 1085.19 (+4.08%) | 880.85 → 921.65 (+4.63%) |
| AVIF 4 MP 8-bit | 305.19 → 326.68 (+7.04%) | 205.82 → 220.13 (+6.95%) |
| AVIF 12 MP 10-bit | 538.78 → 526.58 (-2.26%) | 406.45 → 410.85 (+1.08%) |
| JPEG XL 12 MP lossy | 256.72 → 231.14 (-9.97%) | 104.20 → 100.03 (-4.00%) |
| JPEG XL 24 MP lossless | 532.63 → 509.09 (-4.42%) | 364.14 → 345.84 (-5.03%) |
| GIF 800 x 600 | 214.91 → 214.56 (-0.16%) | 48.86 → 48.64 (-0.44%) |
| BMP 12 MP | 225.44 → 211.38 (-6.24%) | 52.81 → 55.16 (+4.43%) |
| BMP 48 MP | 369.28 → 317.70 (-13.97%) | 160.66 → 146.87 (-8.58%) |
| **Sum of 15 still-image medians** | 5798.89 → 5820.74 (+0.38%) | 3445.24 → 3436.21 (-0.26%) |

### macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.4.4 → 1.4.5. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 26 | 1709.8 → 1948.9 (+13.98%) | 781.5 → 806.6 (+3.22%) | 393.5 → 369.7 (-6.06%) | 2097.2 → 1975.8 (-5.79%) |
| macOS 15 | 1683.1 → 1729.1 (+2.73%) | 914.0 → 871.9 (-4.61%) | 430.0 → 396.4 (-7.82%) | 2226.0 → 2048.4 (-7.98%) |

## Opening files through the Apple viewer

The [file probe](../tools/stage25_mac_io.cpp) opens each input through the viewer’s native Media constructor. Each case ran in both orders, one alternating group per input. This is a different measurement from decoding the entire in-memory CPV-2 suite or starting the viewer and drawing through AppKit. Times are in ms. SD is the population standard deviation across four run medians. The repeated p95 is the mean of the slowest of five opens in each run.

### macOS 15 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 59.53 → 60.44 (+1.5%) | 0.53 → 0.56 (+5.7%) | 0.70 → 0.71 (+0.4%) | 0.10 → 0.05 |
| JPEG 24 MP progressive | 162.38 → 175.58 (+8.1%) | 151.08 → 156.83 (+3.8%) | 176.75 → 166.49 (-5.8%) | 25.84 → 40.86 |
| JPEG 48 MP baseline | 81.97 → 89.45 (+9.1%) | 75.54 → 67.00 (-11.3%) | 84.93 → 73.16 (-13.9%) | 19.45 → 13.69 |
| PNG 4 MP RGB | 18.66 → 17.99 (-3.6%) | 0.11 → 0.11 (-6.1%) | 0.16 → 0.14 (-9.5%) | 0.07 → 0.06 |
| PNG 12 MP RGBA | 42.38 → 48.31 (+14.0%) | 0.74 → 0.77 (+5.0%) | 0.92 → 1.01 (+8.9%) | 0.07 → 0.08 |
| WebP 4 MP lossless | 12.78 → 16.59 (+29.8%) | 0.17 → 0.19 (+8.6%) | 0.42 → 0.28 (-33.0%) | 0.09 → 0.09 |
| WebP 12 MP lossy | 111.23 → 101.11 (-9.1%) | 0.22 → 0.19 (-13.4%) | 0.39 → 0.29 (-27.0%) | 0.09 → 0.02 |
| HEIC 12 MP 8-bit | 109.18 → 106.14 (-2.8%) | 0.10 → 0.08 (-20.3%) | 0.13 → 0.15 (+11.6%) | 0.03 → 0.02 |
| HEIC 48 MP 10-bit | 384.69 → 385.78 (+0.3%) | 409.89 → 371.24 (-9.4%) | 451.18 → 405.22 (-10.2%) | 41.83 → 19.80 |
| AVIF 4 MP 8-bit | 107.09 → 102.99 (-3.8%) | 0.09 → 0.08 (-11.8%) | 0.18 → 0.12 (-33.1%) | 0.02 → 0.02 |
| AVIF 12 MP 10-bit | 227.81 → 263.99 (+15.9%) | 0.17 → 0.20 (+20.6%) | 0.20 → 0.42 (+113.3%) | 0.02 → 0.06 |
| JPEG XL 12 MP lossy | 49.19 → 44.50 (-9.5%) | 0.17 → 0.14 (-16.0%) | 0.31 → 0.20 (-36.0%) | 0.06 → 0.02 |
| JPEG XL 24 MP lossless | 223.34 → 216.49 (-3.1%) | 204.84 → 205.49 (+0.3%) | 221.09 → 222.42 (+0.6%) | 13.17 → 12.18 |
| BMP 12 MP | 20.29 → 24.71 (+21.8%) | 15.08 → 14.59 (-3.2%) | 16.00 → 15.73 (-1.7%) | 1.68 → 0.82 |
| BMP 48 MP | 72.60 → 75.05 (+3.4%) | 55.25 → 54.41 (-1.5%) | 58.97 → 56.65 (-3.9%) | 1.17 → 1.48 |

### macOS 26 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 50.23 → 62.38 (+24.2%) | 0.35 → 0.31 (-11.4%) | 0.49 → 0.54 (+10.6%) | 0.06 → 0.03 |
| JPEG 24 MP progressive | 176.75 → 197.42 (+11.7%) | 134.47 → 138.06 (+2.7%) | 148.67 → 154.52 (+3.9%) | 12.80 → 16.69 |
| JPEG 48 MP baseline | 71.55 → 78.03 (+9.0%) | 58.61 → 59.76 (+2.0%) | 65.79 → 66.63 (+1.3%) | 8.72 → 8.57 |
| PNG 4 MP RGB | 18.97 → 18.76 (-1.1%) | 0.08 → 0.09 (+13.5%) | 0.12 → 0.12 (+2.6%) | 0.02 → 0.02 |
| PNG 12 MP RGBA | 37.30 → 49.38 (+32.4%) | 0.53 → 0.62 (+17.1%) | 0.87 → 1.02 (+18.0%) | 0.11 → 0.18 |
| WebP 4 MP lossless | 13.03 → 13.68 (+5.0%) | 0.17 → 0.18 (+10.5%) | 0.25 → 0.23 (-8.1%) | 0.04 → 0.01 |
| WebP 12 MP lossy | 100.68 → 99.13 (-1.5%) | 0.19 → 0.19 (+3.5%) | 0.24 → 0.25 (+4.4%) | 0.03 → 0.02 |
| HEIC 12 MP 8-bit | 96.07 → 92.00 (-4.2%) | 0.07 → 0.08 (+15.1%) | 0.08 → 0.10 (+19.1%) | 0.02 → 0.01 |
| HEIC 48 MP 10-bit | 366.02 → 366.42 (+0.1%) | 327.68 → 314.89 (-3.9%) | 346.12 → 374.13 (+8.1%) | 22.12 → 6.85 |
| AVIF 4 MP 8-bit | 122.34 → 132.24 (+8.1%) | 0.09 → 0.14 (+44.2%) | 0.17 → 0.19 (+8.9%) | 0.03 → 0.06 |
| AVIF 12 MP 10-bit | 227.48 → 241.34 (+6.1%) | 0.16 → 0.17 (+7.0%) | 0.17 → 0.27 (+54.0%) | 0.03 → 0.02 |
| JPEG XL 12 MP lossy | 54.78 → 62.67 (+14.4%) | 0.17 → 0.17 (+2.0%) | 0.25 → 0.18 (-26.8%) | 0.03 → 0.05 |
| JPEG XL 24 MP lossless | 258.17 → 430.73 (+66.8%) | 199.66 → 233.19 (+16.8%) | 225.77 → 243.23 (+7.7%) | 9.86 → 39.27 |
| BMP 12 MP | 28.72 → 29.13 (+1.4%) | 12.63 → 12.87 (+2.0%) | 14.29 → 13.87 (-2.9%) | 0.60 → 0.95 |
| BMP 48 MP | 87.70 → 75.56 (-13.8%) | 46.65 → 45.90 (-1.6%) | 53.89 → 49.98 (-7.3%) | 1.85 → 0.78 |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.4.4 → 1.4.5 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 51.95 → 49.85 | 48.87 → 48.95 | 52.84 → 53.44 |
| Windows ARM64 | 61.43 → 53.49 | 52.04 → 52.58 | 59.61 → 55.22 |
| macOS arm64 | 891.83 → 367.40 | 438.77 → 336.89 | 748.25 → 651.09 |

The native 1.4.5 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.83 | 7.86 | 7.86 | 616.486 |
| Windows ARM64 | 9.39 | 9.43 | 9.43 | 600.355 |
| macOS arm64 | 6.34 | 6.34 | 6.34 | 371.85 |

## Binary sizes

KiB, 1.4.4 → 1.4.5. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7021.0 → 7059.5 | 4900.0 → 4938.5 | 13397.5 → 13474.5 | 460.5 → 460.5 |
| Windows ARM64 | 6595.0 → 6622.0 | 4455.5 → 4483.5 | 12512.5 → 12567.5 | 459.5 → 459.5 |
| macOS arm64 | 6207.3 → 6228.3 | 5556.0 → 5593.0 | 5927.3 → 5966.0 | — |

## Native regression

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 202 | 0 |
| Windows ARM64 | 202 | 0 |
| macOS 26 arm64 | 198 | 0 |
| Linux x64 | 196 | 0 |
| Linux ARM64 | 196 | 0 |
| macOS 15 arm64 | 198 | 0 |
| **Total** | **1192** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

## Performance

The reference is 1.4.4. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.4.5. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V45 96-Core Processor | 24805.34 → 25832.42 (+4.1%) | 31144.10 → 32720.42 (+5.1%) | 107846.14 → 108439.94 (+0.6%) | 29393.23 → 30530.39 (+3.9%) | 584.52 → 584.08 (-0.1%) |
| Windows ARM64 | Cobalt 100 | 23791.23 → 24472.52 (+2.9%) | 27202.02 → 28985.65 (+6.6%) | 134249.63 → 135238.60 (+0.7%) | 28666.10 → 29530.49 (+3.0%) | 586.34 → 588.80 (+0.4%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 37232.42 → 36569.93 (-1.8%) | 42073.03 → 43812.30 (+4.1%) | 148409.85 → 161800.80 (+9.0%) | 43242.25 → 43173.19 (-0.2%) | 1081.26 → 1091.23 (+0.9%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 29355.49 → 28772.03 (-2.0%) | 38611.01 → 37035.01 (-4.1%) | 119629.49 → 138324.15 (+15.6%) | 34660.52 → 34492.75 (-0.5%) | 1020.06 → 1072.60 (+5.2%) |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The HEIC and AVIF thumbnail cases are 12 MP and 4 MP respectively, both 8-bit. JPEG XL is 12 MP lossy. The labels correspond to CPV-2 inputs 4, 7, 9 and 11. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 26 arm64 | PNG 96 px | 33.30 → 40.75 (+22.4%) | 32.74 → 41.31 (+26.2%) | 34.54 → 47.18 (+36.6%) | 1.12 → 12.28 |
| macOS 26 arm64 | PNG 128 px | 32.31 → 38.95 (+20.5%) | 34.06 → 38.48 (+13.0%) | 38.57 → 42.84 (+11.1%) | 1.93 → 8.07 |
| macOS 26 arm64 | PNG 256 px | 32.95 → 36.49 (+10.7%) | 36.37 → 38.20 (+5.0%) | 43.69 → 46.85 (+7.2%) | 4.02 → 3.79 |
| macOS 26 arm64 | PNG 512 px | 35.44 → 34.52 (-2.6%) | 35.30 → 37.93 (+7.4%) | 38.58 → 45.30 (+17.4%) | 2.61 → 10.53 |
| macOS 26 arm64 | PNG 1024 px | 37.58 → 43.02 (+14.5%) | 37.01 → 35.55 (-4.0%) | 45.10 → 39.68 (-12.0%) | 2.44 → 5.77 |
| macOS 26 arm64 | HEIC 96 px | 76.21 → 74.90 (-1.7%) | 75.71 → 73.43 (-3.0%) | 79.73 → 82.72 (+3.8%) | 1.44 → 2.79 |
| macOS 26 arm64 | HEIC 128 px | 71.86 → 69.38 (-3.4%) | 77.44 → 72.15 (-6.8%) | 80.41 → 73.47 (-8.6%) | 4.27 → 2.16 |
| macOS 26 arm64 | HEIC 256 px | 81.15 → 75.37 (-7.1%) | 76.19 → 73.76 (-3.2%) | 91.14 → 80.97 (-11.2%) | 4.46 → 5.00 |
| macOS 26 arm64 | HEIC 512 px | 70.60 → 70.57 (-0.0%) | 73.43 → 71.80 (-2.2%) | 78.55 → 74.48 (-5.2%) | 1.15 → 1.82 |
| macOS 26 arm64 | HEIC 1024 px | 75.83 → 73.40 (-3.2%) | 80.24 → 78.90 (-1.7%) | 95.60 → 88.69 (-7.2%) | 2.79 → 3.49 |
| macOS 26 arm64 | AVIF 96 px | 110.84 → 102.37 (-7.6%) | 111.48 → 104.32 (-6.4%) | 123.30 → 108.22 (-12.2%) | 12.52 → 11.74 |
| macOS 26 arm64 | AVIF 128 px | 117.49 → 109.83 (-6.5%) | 116.99 → 106.77 (-8.7%) | 130.17 → 114.94 (-11.7%) | 21.79 → 8.25 |
| macOS 26 arm64 | AVIF 256 px | 111.08 → 108.87 (-2.0%) | 109.51 → 102.54 (-6.4%) | 143.21 → 119.29 (-16.7%) | 8.87 → 9.57 |
| macOS 26 arm64 | AVIF 512 px | 125.97 → 104.63 (-16.9%) | 114.08 → 103.91 (-8.9%) | 120.49 → 110.32 (-8.4%) | 16.86 → 6.33 |
| macOS 26 arm64 | AVIF 1024 px | 113.18 → 107.85 (-4.7%) | 112.30 → 109.55 (-2.4%) | 128.64 → 116.04 (-9.8%) | 11.39 → 11.36 |
| macOS 26 arm64 | JPEG XL 96 px | 45.87 → 46.03 (+0.3%) | 51.70 → 47.80 (-7.5%) | 57.45 → 51.25 (-10.8%) | 14.41 → 10.61 |
| macOS 26 arm64 | JPEG XL 128 px | 50.26 → 47.02 (-6.5%) | 48.88 → 47.36 (-3.1%) | 52.72 → 53.47 (+1.4%) | 6.71 → 9.08 |
| macOS 26 arm64 | JPEG XL 256 px | 53.78 → 51.29 (-4.6%) | 42.59 → 45.27 (+6.3%) | 49.47 → 50.39 (+1.9%) | 4.63 → 12.40 |
| macOS 26 arm64 | JPEG XL 512 px | 42.96 → 60.84 (+41.6%) | 52.55 → 49.47 (-5.9%) | 62.05 → 59.79 (-3.6%) | 14.62 → 10.29 |
| macOS 26 arm64 | JPEG XL 1024 px | 57.22 → 73.11 (+27.8%) | 60.61 → 72.60 (+19.8%) | 99.45 → 113.26 (+13.9%) | 15.60 → 35.20 |
| macOS 15 arm64 | PNG 96 px | 32.14 → 34.08 (+6.0%) | 36.31 → 34.43 (-5.2%) | 41.23 → 39.27 (-4.7%) | 8.98 → 7.70 |
| macOS 15 arm64 | PNG 128 px | 33.36 → 36.66 (+9.9%) | 35.06 → 34.22 (-2.4%) | 41.39 → 36.76 (-11.2%) | 6.17 → 6.03 |
| macOS 15 arm64 | PNG 256 px | 34.93 → 34.54 (-1.1%) | 34.19 → 32.75 (-4.2%) | 37.40 → 39.66 (+6.0%) | 5.43 → 3.91 |
| macOS 15 arm64 | PNG 512 px | 35.93 → 34.95 (-2.7%) | 35.95 → 34.89 (-2.9%) | 37.99 → 37.12 (-2.3%) | 6.29 → 6.94 |
| macOS 15 arm64 | PNG 1024 px | 36.05 → 36.02 (-0.1%) | 35.44 → 38.20 (+7.8%) | 37.81 → 40.81 (+7.9%) | 4.93 → 10.03 |
| macOS 15 arm64 | HEIC 96 px | 96.90 → 99.32 (+2.5%) | 104.42 → 98.14 (-6.0%) | 124.65 → 100.41 (-19.4%) | 7.33 → 10.35 |
| macOS 15 arm64 | HEIC 128 px | 116.43 → 91.97 (-21.0%) | 105.03 → 96.22 (-8.4%) | 130.58 → 104.15 (-20.2%) | 6.82 → 10.99 |
| macOS 15 arm64 | HEIC 256 px | 105.60 → 97.61 (-7.6%) | 106.67 → 100.12 (-6.1%) | 125.42 → 116.69 (-7.0%) | 13.96 → 8.30 |
| macOS 15 arm64 | HEIC 512 px | 100.27 → 93.67 (-6.6%) | 104.26 → 97.17 (-6.8%) | 113.31 → 108.96 (-3.8%) | 12.79 → 13.17 |
| macOS 15 arm64 | HEIC 1024 px | 103.70 → 103.22 (-0.5%) | 101.90 → 102.89 (+1.0%) | 114.31 → 112.11 (-1.9%) | 5.11 → 12.78 |
| macOS 15 arm64 | AVIF 96 px | 106.99 → 105.64 (-1.3%) | 106.48 → 104.39 (-2.0%) | 113.03 → 107.17 (-5.2%) | 6.98 → 3.61 |
| macOS 15 arm64 | AVIF 128 px | 108.06 → 106.74 (-1.2%) | 112.68 → 101.32 (-10.1%) | 122.21 → 110.09 (-9.9%) | 8.47 → 1.54 |
| macOS 15 arm64 | AVIF 256 px | 111.55 → 108.08 (-3.1%) | 109.31 → 103.35 (-5.5%) | 123.50 → 117.61 (-4.8%) | 13.74 → 4.16 |
| macOS 15 arm64 | AVIF 512 px | 117.67 → 115.79 (-1.6%) | 111.85 → 105.35 (-5.8%) | 117.69 → 118.54 (+0.7%) | 5.97 → 5.34 |
| macOS 15 arm64 | AVIF 1024 px | 117.63 → 105.96 (-9.9%) | 110.31 → 105.47 (-4.4%) | 114.68 → 125.34 (+9.3%) | 4.69 → 4.24 |
| macOS 15 arm64 | JPEG XL 96 px | 42.06 → 38.86 (-7.6%) | 45.99 → 40.99 (-10.9%) | 49.78 → 45.25 (-9.1%) | 8.62 → 4.34 |
| macOS 15 arm64 | JPEG XL 128 px | 46.70 → 37.71 (-19.2%) | 44.13 → 37.68 (-14.6%) | 50.81 → 39.59 (-22.1%) | 5.44 → 2.59 |
| macOS 15 arm64 | JPEG XL 256 px | 43.14 → 40.66 (-5.7%) | 43.18 → 38.23 (-11.5%) | 52.82 → 46.41 (-12.1%) | 6.80 → 2.44 |
| macOS 15 arm64 | JPEG XL 512 px | 45.70 → 38.82 (-15.1%) | 44.68 → 36.79 (-17.7%) | 51.47 → 38.66 (-24.9%) | 6.65 → 1.57 |
| macOS 15 arm64 | JPEG XL 1024 px | 57.46 → 43.24 (-24.8%) | 48.86 → 43.14 (-11.7%) | 55.92 → 49.61 (-11.3%) | 8.23 → 3.02 |

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. Throughput is in GPix/s. Both versions report the recorded rate directly in this unit. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 38.08 → 38.51 (+1.1%) | 48.10 → 43.20 (-10.2%) | 0.12 → 0.65 | 0.315110 → 0.311674 (-1.1%) |
| JPEG 24 MP progressive | 143.91 → 147.08 (+2.2%) | 152.85 → 162.92 (+6.6%) | 0.93 → 0.60 | 0.166783 → 0.163174 (-2.2%) |
| JPEG 48 MP baseline | 91.84 → 92.90 (+1.2%) | 104.96 → 99.00 (-5.7%) | 0.43 → 1.10 | 0.522665 → 0.516760 (-1.1%) |
| PNG 4 MP RGB | 9.35 → 9.23 (-1.3%) | 10.10 → 9.74 (-3.6%) | 0.12 → 0.09 | 0.427964 → 0.433476 (+1.3%) |
| PNG 12 MP RGBA | 50.67 → 50.78 (+0.2%) | 53.87 → 50.98 (-5.4%) | 0.09 → 0.34 | 0.236831 → 0.236338 (-0.2%) |
| WebP 4 MP lossless | 3.48 → 3.68 (+5.7%) | 3.55 → 3.80 (+7.0%) | 0.02 → 0.09 | 1.148189 → 1.086769 (-5.3%) |
| WebP 12 MP lossy | 138.30 → 91.90 (-33.6%) | 153.49 → 98.04 (-36.1%) | 1.95 → 2.29 | 0.086785 → 0.130660 (+50.6%) |
| HEIC 12 MP 8-bit | 102.98 → 89.32 (-13.3%) | 104.91 → 92.18 (-12.1%) | 10.60 → 2.33 | 0.117779 → 0.134439 (+14.1%) |
| HEIC 48 MP 10-bit | 437.65 → 386.22 (-11.8%) | 450.62 → 414.93 (-7.9%) | 46.37 → 6.13 | 0.110921 → 0.124314 (+12.1%) |
| AVIF 4 MP 8-bit | 137.74 → 141.56 (+2.8%) | 141.63 → 148.23 (+4.7%) | 1.01 → 1.67 | 0.029042 → 0.028261 (-2.7%) |
| AVIF 12 MP 10-bit | 292.80 → 298.08 (+1.8%) | 328.78 → 310.29 (-5.6%) | 4.38 → 1.05 | 0.040993 → 0.040258 (-1.8%) |
| JPEG XL 12 MP lossy | 39.35 → 38.90 (-1.1%) | 44.31 → 39.52 (-10.8%) | 0.26 → 0.41 | 0.305001 → 0.308521 (+1.2%) |
| JPEG XL 24 MP lossless | 154.29 → 157.14 (+1.8%) | 162.77 → 164.26 (+0.9%) | 1.12 → 1.89 | 0.155557 → 0.152753 (-1.8%) |
| BMP 12 MP | 6.40 → 6.33 (-1.1%) | 6.81 → 7.22 (+6.0%) | 0.40 → 0.41 | 1.883284 → 1.904695 (+1.1%) |
| BMP 48 MP | 23.31 → 23.33 (+0.1%) | 25.34 → 24.19 (-4.6%) | 0.06 → 0.22 | 2.059608 → 2.057391 (-0.1%) |
| JPEG 256 px | 13.95 → 13.59 (-2.6%) | 14.10 → 14.14 (+0.3%) | 0.00 → 0.05 | 0.003523 → 0.003616 (+2.6%) |
| PNG 256 px | 40.79 → 40.14 (-1.6%) | 42.17 → 43.00 (+2.0%) | 0.04 → 0.07 | 0.001205 → 0.001224 (+1.6%) |
| WebP 256 px | 144.40 → 95.18 (-34.1%) | 147.50 → 102.97 (-30.2%) | 1.63 → 0.73 | 0.000340 → 0.000516 (+51.7%) |
| HEIC 256 px | 98.68 → 93.80 (-4.9%) | 113.43 → 99.01 (-12.7%) | 2.10 → 0.10 | 0.000498 → 0.000524 (+5.2%) |
| AVIF 256 px | 141.31 → 142.36 (+0.7%) | 155.37 → 156.70 (+0.9%) | 1.17 → 0.82 | 0.000464 → 0.000460 (-0.7%) |
| JPEG XL 256 px | 43.28 → 42.62 (-1.5%) | 43.99 → 43.75 (-0.6%) | 0.13 → 0.19 | 0.001136 → 0.001153 (+1.6%) |
| GIF 256 px | 1.06 → 1.04 (-2.2%) | 1.10 → 1.07 (-3.3%) | 0.00 → 0.00 | 0.046224 → 0.047253 (+2.2%) |
| Animated WebP 256 px | 6.37 → 6.42 (+0.7%) | 7.13 → 7.17 (+0.5%) | 0.00 → 0.03 | 0.005785 → 0.005744 (-0.7%) |
| APNG 256 px | 5.77 → 5.74 (-0.5%) | 6.46 → 6.94 (+7.4%) | 0.03 → 0.01 | 0.006387 → 0.006421 (+0.5%) |
| BMP 256 px | 6.02 → 6.30 (+4.6%) | 6.20 → 6.49 (+4.6%) | 0.05 → 0.29 | 0.008164 → 0.007820 (-4.2%) |
| GIF 800 x 600 | 2.34 → 2.38 (+1.8%) | 2.60 → 2.57 (-1.3%) | 0.13 → 0.04 | 2.473437 → 2.422946 (-2.0%) |
| Animated WebP 1080p | 18.12 → 17.69 (-2.4%) | 19.03 → 18.45 (-3.1%) | 0.09 → 0.00 | 1.373156 → 1.406268 (+2.4%) |
| APNG 1080p | 23.00 → 22.72 (-1.2%) | 23.52 → 23.35 (-0.7%) | 0.19 → 0.05 | 1.082101 → 1.095407 (+1.2%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 57.02 → 59.31 (+4.0%) | 58.34 → 59.51 (+2.0%) | 0.25 → 2.06 | 0.210465 → 0.202584 (-3.7%) |
| JPEG 24 MP progressive | 156.92 → 152.20 (-3.0%) | 162.65 → 153.49 (-5.6%) | 4.72 → 0.76 | 0.153082 → 0.157694 (+3.0%) |
| JPEG 48 MP baseline | 81.50 → 81.98 (+0.6%) | 83.16 → 83.35 (+0.2%) | 0.19 → 0.11 | 0.588994 → 0.585522 (-0.6%) |
| PNG 4 MP RGB | 7.94 → 8.07 (+1.6%) | 8.54 → 8.34 (-2.3%) | 0.04 → 0.13 | 0.503671 → 0.495695 (-1.6%) |
| PNG 12 MP RGBA | 54.31 → 54.08 (-0.4%) | 54.91 → 54.65 (-0.5%) | 0.08 → 0.02 | 0.220941 → 0.221882 (+0.4%) |
| WebP 4 MP lossless | 2.50 → 2.46 (-1.7%) | 2.54 → 2.47 (-2.6%) | 0.02 → 0.07 | 1.600064 → 1.628822 (+1.8%) |
| WebP 12 MP lossy | 121.02 → 80.20 (-33.7%) | 121.60 → 81.92 (-32.6%) | 0.08 → 0.25 | 0.099157 → 0.149632 (+50.9%) |
| HEIC 12 MP 8-bit | 122.47 → 122.43 (-0.0%) | 124.55 → 123.99 (-0.5%) | 0.61 → 0.79 | 0.097987 → 0.098015 (+0.0%) |
| HEIC 48 MP 10-bit | 501.32 → 504.88 (+0.7%) | 503.68 → 506.10 (+0.5%) | 0.68 → 1.78 | 0.095748 → 0.095073 (-0.7%) |
| AVIF 4 MP 8-bit | 172.20 → 172.97 (+0.4%) | 172.64 → 173.50 (+0.5%) | 0.10 → 0.15 | 0.023229 → 0.023126 (-0.4%) |
| AVIF 12 MP 10-bit | 324.54 → 324.92 (+0.1%) | 325.53 → 326.42 (+0.3%) | 0.43 → 0.24 | 0.036975 → 0.036932 (-0.1%) |
| JPEG XL 12 MP lossy | 38.88 → 38.89 (+0.0%) | 39.20 → 39.15 (-0.1%) | 0.15 → 0.02 | 0.308615 → 0.308543 (-0.0%) |
| JPEG XL 24 MP lossless | 151.50 → 150.35 (-0.8%) | 162.17 → 152.50 (-6.0%) | 1.70 → 0.71 | 0.158431 → 0.159632 (+0.8%) |
| BMP 12 MP | 6.17 → 5.54 (-10.1%) | 7.05 → 5.70 (-19.2%) | 0.76 → 0.00 | 1.976540 → 2.164581 (+9.5%) |
| BMP 48 MP | 23.60 → 22.51 (-4.6%) | 24.75 → 23.06 (-6.9%) | 1.07 → 0.12 | 2.037942 → 2.132010 (+4.6%) |
| JPEG 256 px | 18.43 → 18.48 (+0.3%) | 18.46 → 18.62 (+0.9%) | 0.07 → 0.11 | 0.002667 → 0.002659 (-0.3%) |
| PNG 256 px | 52.83 → 53.65 (+1.6%) | 52.96 → 53.92 (+1.8%) | 0.03 → 0.01 | 0.000930 → 0.000916 (-1.5%) |
| WebP 256 px | 124.84 → 83.87 (-32.8%) | 127.34 → 84.56 (-33.6%) | 0.40 → 0.23 | 0.000394 → 0.000586 (+48.8%) |
| HEIC 256 px | 130.10 → 129.52 (-0.5%) | 131.81 → 132.69 (+0.7%) | 0.04 → 0.41 | 0.000378 → 0.000380 (+0.5%) |
| AVIF 256 px | 179.12 → 178.70 (-0.2%) | 180.00 → 179.87 (-0.1%) | 0.58 → 0.09 | 0.000366 → 0.000367 (+0.2%) |
| JPEG XL 256 px | 41.75 → 41.28 (-1.1%) | 41.94 → 41.42 (-1.2%) | 0.58 → 0.00 | 0.001178 → 0.001191 (+1.1%) |
| GIF 256 px | 0.93 → 0.84 (-9.6%) | 0.98 → 0.87 (-11.5%) | 0.07 → 0.02 | 0.053026 → 0.058348 (+10.0%) |
| Animated WebP 256 px | 6.99 → 6.60 (-5.6%) | 7.12 → 6.76 (-5.0%) | 0.08 → 0.06 | 0.005275 → 0.005587 (+5.9%) |
| APNG 256 px | 7.11 → 6.97 (-2.0%) | 7.15 → 7.01 (-2.0%) | 0.14 → 0.05 | 0.005189 → 0.005293 (+2.0%) |
| BMP 256 px | 8.32 → 7.78 (-6.4%) | 8.38 → 8.31 (-0.9%) | 0.57 → 0.15 | 0.005939 → 0.006318 (+6.4%) |
| GIF 800 x 600 | 1.95 → 1.94 (-0.4%) | 2.01 → 2.08 (+3.5%) | 0.14 → 0.04 | 2.973091 → 2.971169 (-0.1%) |
| Animated WebP 1080p | 10.72 → 10.58 (-1.2%) | 11.03 → 10.70 (-3.0%) | 0.18 → 0.02 | 2.322605 → 2.351328 (+1.2%) |
| APNG 1080p | 24.24 → 24.01 (-0.9%) | 25.43 → 24.07 (-5.3%) | 0.20 → 0.10 | 1.026685 → 1.036374 (+0.9%) |

### macOS 26 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 37.87 → 39.56 (+4.4%) | 58.37 → 45.97 (-21.2%) | 4.90 → 3.97 | 0.321767 → 0.306147 (-4.9%) |
| JPEG 24 MP progressive | 117.15 → 124.42 (+6.2%) | 130.43 → 140.73 (+7.9%) | 10.11 → 12.69 | 0.206366 → 0.194867 (-5.6%) |
| JPEG 48 MP baseline | 52.86 → 53.29 (+0.8%) | 60.21 → 61.25 (+1.7%) | 11.36 → 4.32 | 0.942967 → 0.906879 (-3.8%) |
| PNG 4 MP RGB | 4.74 → 4.07 (-14.2%) | 5.04 → 4.78 (-5.2%) | 0.79 → 0.30 | 0.866116 → 0.988210 (+14.1%) |
| PNG 12 MP RGBA | 33.56 → 33.66 (+0.3%) | 39.58 → 38.20 (-3.5%) | 3.01 → 1.78 | 0.360321 → 0.357499 (-0.8%) |
| WebP 4 MP lossless | 1.73 → 1.48 (-14.2%) | 1.91 → 1.62 (-15.5%) | 0.47 → 0.05 | 2.454920 → 2.702425 (+10.1%) |
| WebP 12 MP lossy | 88.42 → 74.08 (-16.2%) | 98.33 → 79.95 (-18.7%) | 5.45 → 6.08 | 0.136239 → 0.163075 (+19.7%) |
| HEIC 12 MP 8-bit | 79.21 → 82.32 (+3.9%) | 90.37 → 93.03 (+2.9%) | 6.31 → 10.31 | 0.152433 → 0.147939 (-2.9%) |
| HEIC 48 MP 10-bit | 302.08 → 333.76 (+10.5%) | 312.62 → 361.91 (+15.8%) | 14.02 → 45.16 | 0.159242 → 0.146325 (-8.1%) |
| AVIF 4 MP 8-bit | 97.25 → 114.74 (+18.0%) | 100.35 → 136.57 (+36.1%) | 4.91 → 11.88 | 0.041235 → 0.035214 (-14.6%) |
| AVIF 12 MP 10-bit | 186.09 → 198.47 (+6.7%) | 210.32 → 216.86 (+3.1%) | 9.17 → 13.06 | 0.064634 → 0.060711 (-6.1%) |
| JPEG XL 12 MP lossy | 30.47 → 32.99 (+8.3%) | 34.53 → 38.29 (+10.9%) | 1.38 → 5.11 | 0.394618 → 0.371331 (-5.9%) |
| JPEG XL 24 MP lossless | 176.60 → 183.92 (+4.1%) | 193.25 → 218.07 (+12.8%) | 8.39 → 6.89 | 0.136199 → 0.130667 (-4.1%) |
| BMP 12 MP | 2.77 → 3.46 (+25.0%) | 3.47 → 3.90 (+12.4%) | 0.35 → 0.49 | 4.400962 → 3.546695 (-19.4%) |
| BMP 48 MP | 11.90 → 12.47 (+4.8%) | 15.30 → 14.81 (-3.2%) | 1.50 → 0.55 | 4.100365 → 3.858069 (-5.9%) |
| JPEG 256 px | 17.42 → 18.02 (+3.4%) | 21.42 → 20.11 (-6.1%) | 0.87 → 1.83 | 0.002828 → 0.002755 (-2.6%) |
| PNG 256 px | 39.82 → 32.50 (-18.4%) | 48.50 → 35.77 (-26.2%) | 7.65 → 1.61 | 0.001281 → 0.001516 (+18.3%) |
| WebP 256 px | 90.51 → 71.61 (-20.9%) | 100.48 → 78.22 (-22.2%) | 5.98 → 2.46 | 0.000546 → 0.000687 (+26.0%) |
| HEIC 256 px | 76.73 → 76.53 (-0.3%) | 85.36 → 85.10 (-0.3%) | 1.68 → 2.85 | 0.000641 → 0.000643 (+0.4%) |
| AVIF 256 px | 97.70 → 97.03 (-0.7%) | 108.92 → 106.40 (-2.3%) | 1.97 → 5.28 | 0.000671 → 0.000677 (+0.9%) |
| JPEG XL 256 px | 35.78 → 34.25 (-4.3%) | 45.40 → 41.61 (-8.3%) | 3.34 → 2.98 | 0.001387 → 0.001446 (+4.3%) |
| GIF 256 px | 0.74 → 0.71 (-4.3%) | 0.85 → 0.92 (+8.2%) | 0.24 → 0.28 | 0.075236 → 0.079989 (+6.3%) |
| Animated WebP 256 px | 3.26 → 3.31 (+1.5%) | 4.01 → 3.90 (-2.8%) | 0.20 → 0.29 | 0.011340 → 0.011214 (-1.1%) |
| APNG 256 px | 4.56 → 4.50 (-1.4%) | 5.44 → 6.09 (+12.0%) | 0.21 → 0.22 | 0.008095 → 0.008215 (+1.5%) |
| BMP 256 px | 3.53 → 3.79 (+7.6%) | 4.03 → 4.19 (+4.0%) | 0.38 → 0.38 | 0.014096 → 0.013082 (-7.2%) |
| GIF 800 x 600 | 1.56 → 1.35 (-13.2%) | 1.63 → 1.45 (-11.1%) | 0.12 → 0.12 | 3.716297 → 4.288782 (+15.4%) |
| Animated WebP 1080p | 11.84 → 11.23 (-5.1%) | 14.20 → 13.38 (-5.7%) | 1.03 → 1.04 | 2.118579 → 2.234622 (+5.5%) |
| APNG 1080p | 20.55 → 19.83 (-3.5%) | 22.61 → 22.08 (-2.3%) | 2.45 → 4.68 | 1.227708 → 1.318024 (+7.4%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 39.40 → 52.71 (+33.8%) | 42.54 → 58.09 (+36.6%) | 0.63 → 3.56 | 0.304640 → 0.228670 (-24.9%) |
| JPEG 24 MP progressive | 149.25 → 153.28 (+2.7%) | 171.13 → 171.99 (+0.5%) | 19.36 → 19.30 | 0.163702 → 0.159292 (-2.7%) |
| JPEG 48 MP baseline | 77.66 → 74.60 (-3.9%) | 89.23 → 79.88 (-10.5%) | 14.96 → 10.35 | 0.639502 → 0.656658 (+2.7%) |
| PNG 4 MP RGB | 5.95 → 5.33 (-10.4%) | 6.67 → 5.80 (-13.0%) | 1.19 → 0.72 | 0.696823 → 0.763755 (+9.6%) |
| PNG 12 MP RGBA | 37.45 → 37.01 (-1.2%) | 42.01 → 39.06 (-7.0%) | 4.61 → 4.86 | 0.325042 → 0.329901 (+1.5%) |
| WebP 4 MP lossless | 2.76 → 2.44 (-11.7%) | 3.09 → 2.81 (-9.0%) | 0.60 → 0.08 | 1.506433 → 1.640224 (+8.9%) |
| WebP 12 MP lossy | 90.52 → 84.69 (-6.4%) | 95.80 → 89.95 (-6.1%) | 5.01 → 9.61 | 0.132965 → 0.143515 (+7.9%) |
| HEIC 12 MP 8-bit | 93.21 → 106.32 (+14.1%) | 103.51 → 119.20 (+15.2%) | 4.70 → 16.34 | 0.129080 → 0.115627 (-10.4%) |
| HEIC 48 MP 10-bit | 393.49 → 406.05 (+3.2%) | 520.23 → 458.34 (-11.9%) | 24.22 → 54.49 | 0.122460 → 0.120412 (-1.7%) |
| AVIF 4 MP 8-bit | 123.20 → 114.29 (-7.2%) | 148.35 → 125.15 (-15.6%) | 44.21 → 18.95 | 0.035724 → 0.035993 (+0.8%) |
| AVIF 12 MP 10-bit | 207.45 → 231.70 (+11.7%) | 247.88 → 269.28 (+8.6%) | 29.40 → 23.91 | 0.058892 → 0.052351 (-11.1%) |
| JPEG XL 12 MP lossy | 39.00 → 40.54 (+3.9%) | 41.50 → 47.95 (+15.5%) | 6.24 → 4.42 | 0.315364 → 0.299570 (-5.0%) |
| JPEG XL 24 MP lossless | 211.05 → 220.45 (+4.5%) | 231.98 → 240.26 (+3.6%) | 16.36 → 13.47 | 0.114419 → 0.109274 (-4.5%) |
| BMP 12 MP | 6.07 → 6.01 (-1.0%) | 6.51 → 6.37 (-2.2%) | 0.88 → 0.78 | 2.019292 → 2.032315 (+0.6%) |
| BMP 48 MP | 26.89 → 27.16 (+1.0%) | 55.66 → 45.80 (-17.7%) | 4.09 → 5.84 | 1.827517 → 1.860072 (+1.8%) |
| JPEG 256 px | 16.96 → 19.40 (+14.4%) | 18.41 → 21.44 (+16.5%) | 0.36 → 3.18 | 0.002899 → 0.002602 (-10.2%) |
| PNG 256 px | 33.49 → 33.24 (-0.7%) | 36.73 → 36.16 (-1.6%) | 4.95 → 4.23 | 0.001498 → 0.001502 (+0.3%) |
| WebP 256 px | 93.50 → 85.89 (-8.1%) | 97.67 → 92.80 (-5.0%) | 9.81 → 9.34 | 0.000531 → 0.000579 (+9.1%) |
| HEIC 256 px | 99.18 → 110.38 (+11.3%) | 101.58 → 116.81 (+15.0%) | 15.47 → 21.34 | 0.000506 → 0.000463 (-8.6%) |
| AVIF 256 px | 108.18 → 113.96 (+5.3%) | 118.29 → 126.81 (+7.2%) | 11.70 → 14.06 | 0.000612 → 0.000584 (-4.6%) |
| JPEG XL 256 px | 41.17 → 40.47 (-1.7%) | 48.25 → 45.42 (-5.8%) | 4.63 → 4.41 | 0.001210 → 0.001229 (+1.6%) |
| GIF 256 px | 0.83 → 0.88 (+6.3%) | 0.95 → 1.24 (+30.6%) | 0.23 → 0.22 | 0.063299 → 0.059250 (-6.4%) |
| Animated WebP 256 px | 4.52 → 4.61 (+2.1%) | 4.75 → 4.93 (+3.8%) | 0.34 → 0.54 | 0.008200 → 0.008097 (-1.2%) |
| APNG 256 px | 5.09 → 5.27 (+3.5%) | 5.52 → 6.24 (+13.0%) | 0.15 → 0.94 | 0.007243 → 0.007190 (-0.7%) |
| BMP 256 px | 3.38 → 4.30 (+27.1%) | 3.76 → 4.98 (+32.4%) | 0.38 → 1.27 | 0.014712 → 0.012432 (-15.5%) |
| GIF 800 x 600 | 1.98 → 1.89 (-4.6%) | 2.38 → 2.45 (+3.0%) | 0.30 → 0.50 | 2.981915 → 3.221579 (+8.0%) |
| Animated WebP 1080p | 14.57 → 12.33 (-15.4%) | 16.73 → 14.42 (-13.9%) | 2.21 → 0.84 | 1.753730 → 2.028411 (+15.7%) |
| APNG 1080p | 26.57 → 20.98 (-21.0%) | 32.88 → 23.29 (-29.2%) | 4.58 → 2.44 | 0.965893 → 1.202346 (+24.5%) |

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.4.5) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52147183501)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.4.4 and skipped the update from 1.4.5.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.4.5-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.5/ClassicPhotoViewer-1.4.5-Windows-ARM64-source.zip) | 1758708 | `31914efdc6f3626041465cf415b6d25acba7364d4ad557df3a7d3b24de4844fa` |
| [ClassicPhotoViewer-1.4.5-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.5/ClassicPhotoViewer-1.4.5-Windows-x64-AMD64-source.zip) | 1760386 | `4d15f2770125f68f978a4adaeffdab6036d014be185fb47ab1110b52dc755b14` |
| [ClassicPhotoViewer-1.4.5-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.5/ClassicPhotoViewer-1.4.5-macOS-Apple-silicon-arm64-source.zip) | 1604172 | `0d9601abd488acbb2e29b63366db17f200428e9da909c7f3917aef6494eea67c` |
| [ClassicPhotoViewer-1.4.5-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.5/ClassicPhotoViewer-1.4.5-macOS-Apple-silicon-arm64.pkg) | 6109214 | `134502966d78a455f22d4889c8e2bc34b06ed9ed45a131d2823603e7b24f1221` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.5/ClassicPhotoViewerSetup-arm64.exe) | 12869120 | `b74ab457d1f3aac766e32e993bc17292e27d11b0a15e6a919f5d84a17d606194` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.5/ClassicPhotoViewerSetup.exe) | 13797888 | `ec65b884e5d346413d76078161c73b09d2b5ed87fcc85caa11c1f76740d86c7f` |
