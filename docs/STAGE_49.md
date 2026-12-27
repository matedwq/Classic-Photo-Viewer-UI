# Stage 49 · Classic Photo Viewer UI 1.4.4

[Roadmap](ROADMAP_AFTER_1.4.0.md) · [Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.4.4) · [Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.4.4)

The Windows x64 (AMD64), Windows ARM64 and macOS Apple silicon (arm64) applications share project-owned C++23 codecs. Build, measurement and comparison tools stay in the development archive. No external decoder or downloaded benchmark pack is needed.

## Results at a glance

* 159 camera files that did not yield sensor samples in 1.4.3 now render from the capture. The test set includes crop modes, full-resolution captures and reduced RAW recorded by the camera.
* All 1,201 camera inputs rendered through the viewer and supplied a seekable 256 px thumbnail. Previously supported inputs retained the same unpacked samples. The active image on four Sigma Quattro captures still differs from the external reader.
* Capture One EIP opens supported originals using the manifest. A 150 MP Phase One test case takes under 2.2 MB of reads for its thumbnail in either tested package.
* All 1,186 registered test executions passed across six builds. The replay matched 2,736 expected outcomes and a separate playback check covered 89,885 frames.

The CPV-2 Standard comparison alternates 1.4.3 and 1.4.4 on the same host. The cells give mean per-run medians in milliseconds, with input generated in memory. Lower is faster. File-backed thumbnail times and separate interleaved measurements follow below.

| Host | PNG 4 MP RGB | PNG 12 MP RGBA | PNG 12 MP to 256 px |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 10.95 → 10.78 (-1.5%) | 60.56 → 58.46 (-3.5%) | 50.26 → 46.32 (-7.8%) |
| Windows ARM64 | 8.61 → 8.31 (-3.5%) | 58.27 → 54.54 (-6.4%) | 56.73 → 53.04 (-6.5%) |
| macOS 26 arm64 | 5.80 → 5.33 (-8.2%) | 58.08 → 40.54 (-30.2%) | 38.49 → 41.79 (+8.6%) |
| macOS 15 arm64 | 7.42 → 6.18 (-16.7%) | 67.01 → 38.33 (-42.8%) | 41.30 → 34.86 (-15.6%) |

CPV-2 Standard scores compare 1.4.3 → 1.4.4. Higher scores are better.

| Host | Overall | Photos | Thumbnails | Animation |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 22982.80 → 23257.58 (+1.2%) | 19787.25 → 20034.57 (+1.2%) | 23641.29 → 23734.81 (+0.4%) | 74031.36 → 75171.69 (+1.5%) |
| Windows ARM64 | 28545.07 → 28763.86 (+0.8%) | 23493.60 → 23760.53 (+1.1%) | 27713.96 → 27393.91 (-1.2%) | 139672.58 → 139315.16 (-0.3%) |
| macOS 26 arm64 | 40208.72 → 37570.83 (-6.6%) | 33238.85 → 31985.36 (-3.8%) | 44727.54 → 37981.57 (-15.1%) | 168006.66 → 137221.53 (-18.3%) |
| macOS 15 arm64 | 31089.18 → 33348.77 (+7.3%) | 26356.90 → 28107.45 (+6.6%) | 32411.21 → 34526.83 (+6.5%) | 112683.41 → 126881.85 (+12.6%) |

### What the speed tests show

* Large PNG decoding improved on both Macs. The full CPV-2 suite gives 67.01 → 38.33 ms on macOS 15 and 58.08 → 40.54 ms on macOS 26 for the 12 MP RGBA case. Windows x64 (AMD64) went from 60.56 to 58.46 ms and Windows ARM64 from 58.27 to 54.54 ms.
* The file-backed Quick Look function returned a first 256 px PNG thumbnail in 39.15 → 36.72 ms on macOS 15 and 35.30 → 31.36 ms on macOS 26. Repeated requests took 41.28 → 33.02 ms and 37.80 → 31.58 ms respectively. All five repeated PNG sizes improved, including their p95. The first 96 px request on macOS 26 took 5.1% longer.
* The wider results are mixed. The in-memory CPV-2 PNG thumbnail took 15.6% less time on macOS 15 and 8.6% more on macOS 26. On macOS 26 the overall score fell 6.6%, including lower photo, thumbnail and animation scores. The separate file test across ten formats also took 4.1% longer at 256 px there. On Windows ARM64 the thumbnail score fell 1.2%. These results are retained alongside the dedicated PNG measurements.
* In the interleaved tests the 12 MP PNG median fell by 45.6% on macOS 15 and 42.0% on macOS 26. The 256 px PNG thumbnail took 13.8% and 10.7% less time respectively. All six PNG medians and all six PNG p95 timings declined. On macOS 15 the JPEG control median fell 9.6% while its p95 rose 22.9%. The WebP control median fell 2.7%.
* The isolated macOS 26 tests include two controls. The 12 MP JPEG median declined 8.1%, while the 4 MP lossless WebP median increased from 1.645 to 2.220 ms (+34.9%). The macOS 26 WebP file test gave a faster first open on the same input, while the macOS 15 file test was slower. An improvement for every photo format is unproven.
* A faster decoder does not guarantee faster startup or display. For the 12 MP PNG the first file open including image construction took 45.47 → 49.56 ms on macOS 15 and 49.48 → 37.87 ms on macOS 26. Across 15 photos the summed first-open time increased 4.8% on macOS 15 and was nearly unchanged on macOS 26. The hosted Apple machines showed considerable run-to-run variation.
* For the same PNG, time from application entry to first drawing fell from 287.84 to 262.85 ms on macOS 15 and 631.47 to 615.50 ms on macOS 26. Starting the timer at the file-open request instead gave 130.17 → 106.56 ms and 241.86 → 247.81 ms respectively. For all 15 stills together, summed entry-to-display medians rose 1.72% and 6.60%. Summed request-to-display medians changed by +0.81% and −3.70%.

[Per-case numeric results](stage49-performance.json) give median time, p95, dispersion and GPix/s. [Interleaved timings](stage49-paired.json) provide individual samples and pixel checks.

## Camera capture modes

* The Panasonic reader now handles version 5 pages with ten 12-bit codes per block as well as nine 14-bit codes. Page rotation resets every 16 KiB. The G9 12-bit path accepts bounded whole-page padding after the sensor. Another 111 crop and aspect combinations reuse the same body's calibration only if the stored dimensions, packing version and depth match. Full-size FZ35, FZ38 aspect variants and high-resolution GH6 have separate crops.
* Nikon NEF accepts packed 12-bit rows with an exact tight or aligned stride when predictor metadata is absent. It handles additional D500, D6, D850 and Z-series sizes, selects the correct level scale for 12- and 14-bit ADC codes and recognises reduced D4S exposures. A small NEF already contains subsampled colour. Its nominal inverse response remains approximate.
* Sony ARW adds capture sizes on the α1, α7C II, α7S and α6700. Fujifilm adds uncompressed 6,160 × 4,032 X-Trans modes on X100F, X-E3 and X-Pro2. Olympus high-resolution ORF includes E-M1 Mark II and PEN-F. The sensor size can include optically masked margins.
* Single-plane Bayer DNG can retain 24-bit floating-point samples in binary32, including subnormals. The tested implementation handles finite values with no predictor, in stored or DEFLATE blocks, without integer quantisation. Integer DNG retains its integer lookup paths. This does not imply support for all floating-point predictors, opcodes or camera-specific rendering.
* The existing CR3 and C-RAW, Nikon high-efficiency streams, GFX, Leica RWL, ORI, PEF Pixel Shift, 3FR, FFF, IIQ, X3F and mobile DNG paths are covered by the camera replay. A successful sensor comparison does not measure monitor colour or certify every mode of a camera.

## Capture One EIP

The file picker, OS registration, diagnostic tool and thumbnail integrations now recognise 241 extensions. An EIP uses its manifest to identify one original. The reader validates the local and central directory data, name, member extent and signature. Full rendering verifies the CRC. Stored members borrow the source bytes. Compressed members use the project's own DEFLATE reader. The 256 MiB original limit remains in force. No files are extracted to disk. Capture One adjustments and recipes are not applied.

The original metadata fixture available for this stage contained a 576-byte IIQ stub. It was unsuitable for validating image output. The 30 integration cases use **15 real RAW captures in generated packages** based on the observed manifest structure. The stored and DEFLATE variants matched the original sensor digest, full render and 256 px thumbnail in all 14 camera formats in the table below. They include Phase One P40+ and IQ4, Panasonic DC-LX100M2, Apple iPhone 12 Pro, Canon EOS R6 Mark III C-RAW and Fujifilm X100F. The [replay results](stage49-replay.json) record the capture IDs, packaging method and bytes read. A full camera export produced directly in Capture One is still wanted for interoperability testing.

For the 210,980,864-byte IQ4 original, the preview sits near the end of the TIFF. The stored package read 975,220 bytes for its thumbnail. The DEFLATE package read 2,163,022 bytes. For that layout the thumbnail reader checks a bounded prefix and can restart on consecutive stored blocks supplying a full 32 KiB of history. The decoded suffix must terminate at the member boundary. The thumbnail path only checks the bytes it uses. A late preview without an independently decodable suffix can still exceed the shell budget. The full viewer has a separate path.

## PNG on Apple silicon

For eligible large non-interlaced 8-bit RGB and RGBA photographs the native decoder overlaps DEFLATE and scanline reconstruction using two bounded buffers. A complete filtered image is no longer needed on this path. The ARM64 Sub filter separates the prefix sum from the previous vector's carry. The shared DEFLATE prefix table also holds the length and distance bases and extra-bit counts. Scalar, long-code and recovery paths remain available.

The tests compare all decoded bytes on RGB and RGBA images and at five thumbnail sizes. CPV-2 stays the default. This stage does not alter either benchmark corpus, scoring, thread policy or reference pixels. Both suites retain GPix/s and the selected instruction set.

## Camera validation

The [camera manifest](stage49-cameras.csv) identifies each public input by URL and SHA-256. These are [raw.pixls.us](https://raw.pixls.us/) originals. No camera files ship in the repository. Run `stage49_camera --samples` with the original on standard input. Hash its binary output as little-endian 16-bit values, or binary32 for the FP24 case. The separate `--view` and `--sizes` runs report display and thumbnail results. The two builds were checked by capture mode, without treating an embedded JPEG as sensor data.

There are 1,201 distinct real files (39.61 GB) and 1,017 distinct camera and mode labels. Some labels omit compression or crop details. 1,042 previously decoded sensor streams retained their exact SHA-256. Of 159 additional sensor decodes, 158 matched the independent checks exactly. All 1,201 files also rendered a full image and a seekable 256 px thumbnail. The additions are 123 RW2, 23 NEF, 6 ARW, 3 RAF, 3 ORF and 1 DNG. The sample changes are not percentages of market coverage.

| Format | Real files | 1.4.3 sensor | 1.4.4 sensor | Newly decoded | Full render checked | Seekable 256 | Exact reference | Different |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 3FR | 11 | 11 | 11 | 0 | 11 | 11 | 11 | 0 |
| ARW | 127 | 121 | 127 | 6 | 127 | 127 | 91 | 1 |
| CR3 | 100 | 100 | 100 | 0 | 100 | 100 | 39 | 0 |
| DNG | 100 | 99 | 100 | 1 | 100 | 100 | 13 | 0 |
| FFF | 11 | 11 | 11 | 0 | 11 | 11 | 5 | 0 |
| IIQ | 35 | 35 | 35 | 0 | 35 | 35 | 7 | 0 |
| NEF | 202 | 179 | 202 | 23 | 202 | 202 | 152 | 7 |
| ORF | 93 | 90 | 93 | 3 | 93 | 93 | 48 | 0 |
| ORI | 19 | 19 | 19 | 0 | 19 | 19 | 0 | 0 |
| PEF | 42 | 42 | 42 | 0 | 42 | 42 | 19 | 0 |
| RAF | 100 | 97 | 100 | 3 | 100 | 100 | 65 | 0 |
| RW2 | 323 | 200 | 323 | 123 | 323 | 323 | 299 | 0 |
| RWL | 20 | 20 | 20 | 0 | 20 | 20 | 8 | 0 |
| X3F | 18 | 18 | 18 | 0 | 18 | 18 | 11 | 4 |
| Total | 1201 | 1042 | 1201 | 159 | 1201 | 1201 | 768 | 12 |

The full-render column counts the separate viewer runs with output dimensions and bitmap digests. The thumbnail column uses seekable input. Exact and different columns cover only the files with an independent comparison. The per-format 100-file goal remains open where the table is below 100. Sample 3839 has a DNG suffix but is a JFIF JPEG. It opened at 4016 × 1892 with a 256 × 121 thumbnail and was excluded from the RAW totals.

### Reference methods and limits

* External camera checks use rawpy 0.28 as a test oracle only, outside the shipped code. Where the same file had an independent reference in [stage 38](stage38-cameras.csv), that reference was also available. The project does not link or call the reference reader in any product. The mobile DNG check compares the three actual colour channels when the reference buffer has an unused fourth lane. The iPhone 12 Pro and Galaxy S21 Ultra checks cover samples 4264 and 6728.
* Nikon HE and HE* checks include Z5 II sample 7738 and Z f sample 6886. Both have a 6,064 × 4,040 plane. The JPEG XS header lengths are 9,186,816 and 15,311,360 bytes, corresponding to approximately 3 and 5 bits per site. Both produced exactly the same unpacked samples as 1.4.3. The catalogue labels these as 8-bit compressed files. The viewer chooses the sensor decoder from the actual stream. Pixel Shift samples include PEF 2471, 3353, 5833 and 5834.
* We also compared the sensor parameters logged by both builds for 706 existing decodes. Seven Nikon files changed their black and white reference range to match the capture precision. D500 files 2510 and 2512 use 400–16,383. Z 6 file 3585 uses 252–4,095. Z 6II files 4160–4162 use 1,008–16,383. D810 file 2033 uses 150–4,095. All seven corrected ranges agree with the external reader. Both builds have identical sensor words and embedded thumbnail pixels. As expected, the full image changes after the level correction. The manifest includes the previous display digests for these files.
* For FP24 sample 4183 an independent exponent and mantissa calculation matched all 23,384,000 float values. For Panasonic DMC-FZ38 samples 1778 and 1779 the external reader stopped with errors. A separate bit-plane calculation checked all 128 bits per group and the reference result on sample 1780 before comparing both cropped captures. The DMC-FZ38 comparisons use the camera's complete 16 KiB pages.
* Nikon D4S small NEF 2227 uses reconstructed RGB. After removing the unused reference channel the mean absolute differences in R, G and B were 3.19, 2.22 and 3.73 out of 16,383. The largest was 14. It is included in the different column. The manifest also marks pre-existing layout or value differences. A matching earlier CPV result cannot establish independent accuracy, particularly for Nikon HE modes with no reference or the layers of a Sigma Quattro.
* There were 780 sample comparisons and 421 without an independent digest. The table retains the initial full-buffer comparisons even where extra rows beyond the image could vary between reference reads. For the eleven pre-existing differences, three further reference decodes per file checked exactly the active rectangle using its advertised dimensions and offset. All visible samples matched for Nikon 1 J2, J5, V2, J1, V1 and S1 and Sony DSLR-A350. The four Sigma Quattro files still differed within the active area. The camera manifest includes both active-area digests for these rechecks. The viewer produced the same sensor values as 1.4.3 on all eleven files.
* The [thumbnail manifest](stage49-thumbnails.csv) covers 42 captures at 96, 128, 256, 512 and 1024 px. All 210 seekable requests succeeded. The bounded memory endpoint accepted 160. All 50 remaining requests were over its 64 MiB input limit. The shell uses the seekable path. Of 160 matched request pairs, 154 had identical pixel digests. For Phase One P40+ 8010 the stream used the camera's own 304 × 220 preview at five sizes while the memory path used the sensor. D4S 2227 used two different preview levels at 1024 px and differed by one row. The thumbnail tests do not imply identical crops for every embedded preview.

## File and playback regression

* The [compatibility replay](stage49-replay.json) compared 2,736 expected results (2,736 unique files, 35.71 GB). It matched all recorded outcomes, including known failures. 2,718 displayed an image and 2,718 returned a thumbnail. The remaining rejections are not counted as successful opens. The set includes partial, poster, base and preview results. Affected camera groups were repeated with the final executable.
* The additional [animation set](stage48-motion.jsonl) and [additional images](stage48-additional.jsonl) supplied 1,485 APNG, GIF and animated WebP inputs. The [native playback comparison](../tools/stage48_playback.cpp) checked 89,885 frames against serial scalar execution, including delays, completion and loop transitions. All 7,425 thumbnail sizes passed the recorded dimension and pixel digest checks. The APNG first-frame test uses the animation reader used by the viewer. The initial static-only harness rejected APNG still opens and was corrected before repeating those cases.

## Qualification and limits

The tested revision is [`67e9df3553`](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/67e9df35538b5a8910d98226029d72a92de6f6c7528e424ea9d3a41a5caaff11). The production code is exported into [`c9fc15dd5d`](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/c9fc15dd5d1a746c4512bf748db4a109c0b73d7a4536d0bc6cd5d34f8c0731f4).

* [Windows, macOS 15 and Linux](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52125001956), [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52125001963), [Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52125001961), [first display](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52125001960) and [interleaved Apple comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52125001950) provide the build logs. The Linux builds test portable code on two architectures and are not additional product downloads.
* The suites exercise the Windows dialogs, shell thumbnail code, installer and removal fixtures, macOS bundle and Quick Look extension, AppKit self-test, benchmark controls and platform source builds. The application and its matching installed components are checked inside each package.
* The measurements use hosted machines. No physical Snapdragon-specific lab, Finder or Explorer interaction, cold boot, OS upgrade, physical display calibration or hardware counter session is claimed. Windows installers lack a publisher signature. The macOS application is ad hoc signed and the installer is unsigned and not notarised.

## Interleaved Apple silicon measurements

Both builds run on the same runner within each comparison. Each of eight process starts per build and input includes one warm-up and seven timed samples. The process order alternates in both directions. All 56 samples per build check a digest of every decoded byte against the same CPV-2 reference. Numbers are milliseconds for one image or one thumbnail. Lower is better.

| Host | Case | Median ms | p95 ms |
| --- | --- | ---: | ---: |
| macOS 15 | JPEG 12 MP | 52.262 → 47.243 (-9.6%) | 68.871 → 84.656 (+22.9%) |
| macOS 15 | PNG 4 MP RGB | 9.127 → 6.233 (-31.7%) | 12.179 → 7.923 (-35.0%) |
| macOS 15 | PNG 12 MP RGBA | 78.767 → 42.834 (-45.6%) | 102.518 → 55.517 (-45.8%) |
| macOS 15 | WebP | 2.383 → 2.319 (-2.7%) | 4.273 → 3.182 (-25.6%) |
| macOS 15 | PNG 12 MP thumbnail, 256 px | 50.158 → 43.229 (-13.8%) | 58.571 → 54.426 (-7.1%) |
| macOS 26 | JPEG 12 MP | 56.730 → 52.158 (-8.1%) | 72.447 → 65.521 (-9.6%) |
| macOS 26 | PNG 4 MP RGB | 6.377 → 5.654 (-11.3%) | 10.636 → 7.398 (-30.4%) |
| macOS 26 | PNG 12 MP RGBA | 75.970 → 44.043 (-42.0%) | 102.138 → 53.441 (-47.7%) |
| macOS 26 | WebP | 1.645 → 2.220 (+34.9%) | 3.449 → 3.948 (+14.5%) |
| macOS 26 | PNG 12 MP thumbnail, 256 px | 52.342 → 46.742 (-10.7%) | 75.257 → 69.976 (-7.0%) |

## Time to first display across all 15 still images

The [test entry point](../tools/stage45_paint.cpp) invokes the original viewer’s AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The [test builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52125001960) use a disposable checkout. The release app contains no timing entry point. Each file runs in eight fresh processes, alternating old, new, new, old and the reverse. Each cell is the median of four timings in ms per build. Tests use the CPV-2 files on disk with filesystem caching. The first column starts at the C++ entry point, excluding earlier loader work. The second starts at the open request. Both stop when AppKit’s display call returns. Compositor and monitor latency are outside the measurement.

### Full set on macOS 26 arm64

| Input | Entry to display | Open request to display |
| --- | ---: | ---: |
| JPEG 12 MP baseline | 617.04 → 568.55 (-7.86%) | 233.71 → 206.69 (-11.56%) |
| JPEG 24 MP progressive | 958.15 → 915.69 (-4.43%) | 550.50 → 497.25 (-9.67%) |
| JPEG 48 MP baseline | 769.48 → 1769.97 (+130.02%) | 496.35 → 468.41 (-5.63%) |
| PNG 4 MP RGB | 684.09 → 528.67 (-22.72%) | 117.50 → 106.32 (-9.51%) |
| PNG 12 MP RGBA | 631.47 → 615.50 (-2.53%) | 241.86 → 247.81 (+2.46%) |
| WebP 4 MP lossless | 502.17 → 422.77 (-15.81%) | 117.93 → 110.88 (-5.98%) |
| WebP 12 MP lossy | 558.70 → 608.59 (+8.93%) | 285.13 → 305.64 (+7.19%) |
| HEIC 12 MP 8-bit | 626.82 → 651.81 (+3.99%) | 320.04 → 300.82 (-6.01%) |
| HEIC 48 MP 10-bit | 1990.95 → 2685.98 (+34.91%) | 1219.59 → 1225.07 (+0.45%) |
| AVIF 4 MP 8-bit | 725.00 → 657.77 (-9.27%) | 380.81 → 329.87 (-13.38%) |
| AVIF 12 MP 10-bit | 995.79 → 925.58 (-7.05%) | 668.71 → 640.82 (-4.17%) |
| JPEG XL 12 MP lossy | 585.60 → 566.90 (-3.19%) | 264.07 → 220.98 (-16.32%) |
| JPEG XL 24 MP lossless | 840.54 → 912.09 (+8.51%) | 531.75 → 659.67 (+24.06%) |
| GIF 800 x 600 | 442.26 → 408.60 (-7.61%) | 93.62 → 90.03 (-3.84%) |
| BMP 12 MP | 460.36 → 436.77 (-5.12%) | 170.81 → 153.88 (-9.91%) |
| BMP 48 MP | 1613.41 → 1121.65 (-30.48%) | 430.33 → 331.80 (-22.90%) |
| **Sum of 15 still-image medians** | 12559.57 → 13388.31 (+6.60%) | 6029.09 → 5805.90 (-3.70%) |

### Full set on macOS 15 arm64

| Input | Entry to display | Open request to display |
| --- | ---: | ---: |
| JPEG 12 MP baseline | 226.85 → 252.97 (+11.51%) | 93.63 → 110.51 (+18.03%) |
| JPEG 24 MP progressive | 396.64 → 384.44 (-3.08%) | 234.41 → 206.41 (-11.94%) |
| JPEG 48 MP baseline | 322.98 → 340.43 (+5.40%) | 183.19 → 177.38 (-3.17%) |
| PNG 4 MP RGB | 261.06 → 234.75 (-10.08%) | 63.54 → 65.32 (+2.79%) |
| PNG 12 MP RGBA | 287.84 → 262.85 (-8.68%) | 130.17 → 106.56 (-18.13%) |
| WebP 4 MP lossless | 199.25 → 176.09 (-11.62%) | 46.97 → 50.81 (+8.17%) |
| WebP 12 MP lossy | 331.30 → 344.39 (+3.95%) | 204.17 → 202.29 (-0.92%) |
| HEIC 12 MP 8-bit | 326.39 → 366.24 (+12.21%) | 221.18 → 234.44 (+5.99%) |
| HEIC 48 MP 10-bit | 1491.61 → 1591.86 (+6.72%) | 1315.14 → 1372.58 (+4.37%) |
| AVIF 4 MP 8-bit | 361.65 → 368.51 (+1.90%) | 227.04 → 243.76 (+7.36%) |
| AVIF 12 MP 10-bit | 615.71 → 599.28 (-2.67%) | 483.38 → 473.59 (-2.03%) |
| JPEG XL 12 MP lossy | 279.36 → 288.42 (+3.25%) | 123.21 → 111.14 (-9.80%) |
| JPEG XL 24 MP lossless | 506.71 → 489.60 (-3.38%) | 309.02 → 317.61 (+2.78%) |
| GIF 800 x 600 | 209.05 → 234.21 (+12.04%) | 52.01 → 53.21 (+2.30%) |
| BMP 12 MP | 240.45 → 253.57 (+5.45%) | 64.35 → 72.28 (+12.32%) |
| BMP 48 MP | 309.09 → 309.24 (+0.05%) | 151.03 → 137.03 (-9.27%) |
| **Sum of 15 still-image medians** | 6156.90 → 6262.64 (+1.72%) | 3850.44 → 3881.70 (+0.81%) |

### macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.4.3 → 1.4.4. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 26 | 1547.2 → 1548.2 (+0.07%) | 706.6 → 683.0 (-3.33%) | 352.0 → 366.3 (+4.06%) | 1859.8 → 1839.6 (-1.09%) |
| macOS 15 | 1677.8 → 1758.6 (+4.82%) | 867.9 → 932.2 (+7.41%) | 407.8 → 405.2 (-0.64%) | 2148.9 → 2136.2 (-0.59%) |

## Opening files through the Apple viewer

The [file probe](../tools/stage25_mac_io.cpp) opens each input through the viewer’s native Media constructor. Each case ran in both orders, one alternating group per input. This is a different measurement from decoding the entire in-memory CPV-2 suite or starting the viewer and drawing through AppKit. Times are in ms. SD is the population standard deviation across four run medians. The repeated p95 is the mean of the slowest of five opens in each run.

### macOS 15 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 82.82 → 68.59 (-17.2%) | 0.56 → 0.66 (+17.7%) | 0.77 → 1.05 (+36.7%) | 0.10 → 0.19 |
| JPEG 24 MP progressive | 153.78 → 211.26 (+37.4%) | 145.04 → 171.01 (+17.9%) | 156.21 → 189.25 (+21.2%) | 4.32 → 19.38 |
| JPEG 48 MP baseline | 61.70 → 75.26 (+22.0%) | 70.31 → 75.06 (+6.8%) | 77.42 → 83.67 (+8.1%) | 11.32 → 16.27 |
| PNG 4 MP RGB | 19.17 → 18.95 (-1.1%) | 0.06 → 0.07 (+7.8%) | 0.10 → 0.09 (-9.0%) | 0.01 → 0.02 |
| PNG 12 MP RGBA | 45.47 → 49.56 (+9.0%) | 0.75 → 0.75 (-0.6%) | 0.97 → 1.17 (+20.5%) | 0.12 → 0.09 |
| WebP 4 MP lossless | 7.23 → 13.31 (+84.2%) | 0.12 → 0.10 (-18.1%) | 0.27 → 0.23 (-15.2%) | 0.03 → 0.01 |
| WebP 12 MP lossy | 95.79 → 102.21 (+6.7%) | 0.17 → 0.17 (-2.8%) | 0.29 → 0.29 (+0.2%) | 0.02 → 0.02 |
| HEIC 12 MP 8-bit | 107.76 → 105.13 (-2.4%) | 0.08 → 0.08 (-4.5%) | 0.13 → 0.10 (-19.3%) | 0.02 → 0.01 |
| HEIC 48 MP 10-bit | 360.41 → 374.24 (+3.8%) | 346.84 → 391.87 (+13.0%) | 371.97 → 429.52 (+15.5%) | 8.16 → 61.37 |
| AVIF 4 MP 8-bit | 106.64 → 107.45 (+0.8%) | 0.07 → 0.05 (-17.2%) | 0.12 → 0.14 (+23.2%) | 0.03 → 0.01 |
| AVIF 12 MP 10-bit | 231.22 → 217.96 (-5.7%) | 0.15 → 0.17 (+14.7%) | 0.22 → 0.23 (+3.6%) | 0.01 → 0.03 |
| JPEG XL 12 MP lossy | 48.34 → 54.06 (+11.8%) | 0.15 → 0.16 (+11.1%) | 0.22 → 0.26 (+17.1%) | 0.03 → 0.04 |
| JPEG XL 24 MP lossless | 262.42 → 256.16 (-2.4%) | 231.22 → 216.41 (-6.4%) | 273.11 → 238.95 (-12.5%) | 20.26 → 10.48 |
| BMP 12 MP | 22.19 → 24.91 (+12.3%) | 13.96 → 14.70 (+5.3%) | 15.64 → 16.28 (+4.1%) | 0.36 → 0.45 |
| BMP 48 MP | 72.84 → 79.60 (+9.3%) | 58.44 → 60.92 (+4.2%) | 64.62 → 66.83 (+3.4%) | 2.62 → 6.85 |

### macOS 26 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 45.43 → 56.09 (+23.5%) | 0.32 → 0.32 (+0.6%) | 0.59 → 0.63 (+7.0%) | 0.02 → 0.04 |
| JPEG 24 MP progressive | 131.74 → 115.91 (-12.0%) | 113.01 → 118.69 (+5.0%) | 132.50 → 126.89 (-4.2%) | 5.17 → 3.92 |
| JPEG 48 MP baseline | 70.97 → 56.62 (-20.2%) | 50.34 → 51.19 (+1.7%) | 62.86 → 64.31 (+2.3%) | 7.61 → 8.78 |
| PNG 4 MP RGB | 12.06 → 11.59 (-3.9%) | 0.06 → 0.06 (+4.3%) | 0.09 → 0.12 (+33.7%) | 0.01 → 0.02 |
| PNG 12 MP RGBA | 49.48 → 37.87 (-23.5%) | 0.44 → 0.44 (+1.3%) | 0.68 → 0.67 (-1.4%) | 0.01 → 0.03 |
| WebP 4 MP lossless | 9.04 → 7.46 (-17.5%) | 0.12 → 0.13 (+10.1%) | 0.19 → 0.19 (+0.1%) | 0.01 → 0.02 |
| WebP 12 MP lossy | 87.74 → 100.63 (+14.7%) | 0.17 → 0.17 (-2.9%) | 0.19 → 0.19 (-2.0%) | 0.02 → 0.02 |
| HEIC 12 MP 8-bit | 90.15 → 97.30 (+7.9%) | 0.06 → 0.07 (+20.5%) | 0.08 → 0.10 (+23.8%) | 0.01 → 0.01 |
| HEIC 48 MP 10-bit | 379.49 → 386.15 (+1.8%) | 308.63 → 287.63 (-6.8%) | 348.36 → 309.36 (-11.2%) | 26.22 → 33.23 |
| AVIF 4 MP 8-bit | 110.10 → 111.30 (+1.1%) | 0.06 → 0.07 (+9.7%) | 0.10 → 0.11 (+5.0%) | 0.03 → 0.04 |
| AVIF 12 MP 10-bit | 191.61 → 192.84 (+0.6%) | 0.14 → 0.14 (-1.8%) | 0.15 → 0.17 (+8.2%) | 0.01 → 0.01 |
| JPEG XL 12 MP lossy | 47.90 → 39.43 (-17.7%) | 0.12 → 0.11 (-7.6%) | 0.21 → 0.12 (-42.5%) | 0.01 → 0.02 |
| JPEG XL 24 MP lossless | 217.60 → 224.82 (+3.3%) | 177.69 → 164.92 (-7.2%) | 185.08 → 171.43 (-7.4%) | 24.14 → 1.38 |
| BMP 12 MP | 23.41 → 28.86 (+23.3%) | 11.06 → 11.94 (+8.0%) | 11.40 → 14.49 (+27.1%) | 0.41 → 0.22 |
| BMP 48 MP | 80.46 → 81.35 (+1.1%) | 44.34 → 47.13 (+6.3%) | 48.23 → 50.58 (+4.9%) | 3.10 → 6.24 |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.4.3 → 1.4.4 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 63.24 → 67.49 | 58.43 → 60.56 | 64.83 → 64.94 |
| Windows ARM64 | 65.38 → 65.98 | 54.82 → 56.06 | 58.64 → 79.24 |
| macOS arm64 | 914.38 → 463.09 | 571.64 → 417.54 | 869.43 → 708.47 |

The native 1.4.4 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.90 | 7.90 | 963.879 |
| Windows ARM64 | 9.39 | 9.43 | 9.43 | 614.385 |
| macOS arm64 | 6.33 | 6.33 | 6.33 | 522.319 |

## Binary sizes

KiB, 1.4.3 → 1.4.4. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7002.5 → 7021.0 | 4882.0 → 4900.0 | 13359.5 → 13397.5 | 459.5 → 460.5 |
| Windows ARM64 | 6574.0 → 6595.0 | 4434.5 → 4455.5 | 12470.0 → 12512.5 | 459.5 → 459.5 |
| macOS arm64 | 6186.8 → 6207.3 | 5519.5 → 5556.0 | 5909.4 → 5927.3 | — |

## Native regression

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 201 | 0 |
| Windows ARM64 | 201 | 0 |
| macOS 26 arm64 | 197 | 0 |
| Linux x64 | 195 | 0 |
| Linux ARM64 | 195 | 0 |
| macOS 15 arm64 | 197 | 0 |
| **Total** | **1186** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

## Performance

The reference is 1.4.3. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.4.4. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V74 80-Core Processor | 19787.25 → 20034.57 (+1.2%) | 23641.29 → 23734.81 (+0.4%) | 74031.36 → 75171.69 (+1.5%) | 22982.80 → 23257.58 (+1.2%) | 584.53 → 584.39 (-0.0%) |
| Windows ARM64 | Cobalt 100 | 23493.60 → 23760.53 (+1.1%) | 27713.96 → 27393.91 (-1.2%) | 139672.58 → 139315.16 (-0.3%) | 28545.07 → 28763.86 (+0.8%) | 590.04 → 585.88 (-0.7%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 33238.85 → 31985.36 (-3.8%) | 44727.54 → 37981.57 (-15.1%) | 168006.66 → 137221.53 (-18.3%) | 40208.72 → 37570.83 (-6.6%) | 1090.74 → 1091.59 (+0.1%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 26356.90 → 28107.45 (+6.6%) | 32411.21 → 34526.83 (+6.5%) | 112683.41 → 126881.85 (+12.6%) | 31089.18 → 33348.77 (+7.3%) | 1073.45 → 1084.97 (+1.1%) |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The HEIC and AVIF thumbnail cases are 12 MP and 4 MP respectively, both 8-bit. JPEG XL is 12 MP lossy. The labels correspond to CPV-2 inputs 4, 7, 9 and 11. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 26 arm64 | PNG 96 px | 36.67 → 38.54 (+5.1%) | 39.09 → 33.33 (-14.7%) | 40.84 → 35.32 (-13.5%) | 4.27 → 4.42 |
| macOS 26 arm64 | PNG 128 px | 36.11 → 31.81 (-11.9%) | 36.87 → 32.50 (-11.8%) | 40.96 → 34.32 (-16.2%) | 2.59 → 2.58 |
| macOS 26 arm64 | PNG 256 px | 35.30 → 31.36 (-11.2%) | 37.80 → 31.58 (-16.4%) | 43.84 → 38.24 (-12.8%) | 3.67 → 1.48 |
| macOS 26 arm64 | PNG 512 px | 36.83 → 32.03 (-13.0%) | 38.12 → 31.86 (-16.4%) | 42.21 → 35.02 (-17.0%) | 1.62 → 0.89 |
| macOS 26 arm64 | PNG 1024 px | 36.84 → 35.18 (-4.5%) | 38.79 → 33.51 (-13.6%) | 41.25 → 36.63 (-11.2%) | 2.94 → 2.13 |
| macOS 26 arm64 | HEIC 96 px | 74.40 → 73.93 (-0.6%) | 70.27 → 78.29 (+11.4%) | 72.85 → 91.21 (+25.2%) | 5.38 → 13.27 |
| macOS 26 arm64 | HEIC 128 px | 67.57 → 78.01 (+15.5%) | 72.60 → 76.79 (+5.8%) | 77.56 → 84.26 (+8.6%) | 7.37 → 10.18 |
| macOS 26 arm64 | HEIC 256 px | 69.95 → 82.39 (+17.8%) | 70.97 → 82.89 (+16.8%) | 76.58 → 99.02 (+29.3%) | 6.50 → 14.84 |
| macOS 26 arm64 | HEIC 512 px | 69.50 → 74.75 (+7.5%) | 70.33 → 75.74 (+7.7%) | 73.52 → 81.64 (+11.0%) | 4.19 → 8.89 |
| macOS 26 arm64 | HEIC 1024 px | 71.10 → 76.42 (+7.5%) | 77.44 → 80.72 (+4.2%) | 80.30 → 86.64 (+7.9%) | 6.65 → 8.77 |
| macOS 26 arm64 | AVIF 96 px | 91.04 → 100.26 (+10.1%) | 91.93 → 96.87 (+5.4%) | 95.36 → 105.28 (+10.4%) | 5.43 → 4.98 |
| macOS 26 arm64 | AVIF 128 px | 91.68 → 93.66 (+2.2%) | 91.05 → 92.39 (+1.5%) | 95.95 → 92.77 (-3.3%) | 3.37 → 4.63 |
| macOS 26 arm64 | AVIF 256 px | 91.50 → 102.30 (+11.8%) | 92.23 → 102.24 (+10.9%) | 97.99 → 116.29 (+18.7%) | 6.30 → 11.77 |
| macOS 26 arm64 | AVIF 512 px | 93.91 → 92.19 (-1.8%) | 99.06 → 93.89 (-5.2%) | 111.42 → 109.84 (-1.4%) | 15.57 → 3.48 |
| macOS 26 arm64 | AVIF 1024 px | 93.36 → 100.80 (+8.0%) | 95.39 → 95.74 (+0.4%) | 101.29 → 113.63 (+12.2%) | 3.29 → 5.68 |
| macOS 26 arm64 | JPEG XL 96 px | 33.81 → 39.39 (+16.5%) | 32.86 → 32.34 (-1.6%) | 37.10 → 42.53 (+14.6%) | 3.58 → 2.13 |
| macOS 26 arm64 | JPEG XL 128 px | 35.36 → 31.73 (-10.3%) | 36.68 → 30.94 (-15.6%) | 39.85 → 39.82 (-0.1%) | 10.21 → 0.73 |
| macOS 26 arm64 | JPEG XL 256 px | 39.77 → 33.47 (-15.8%) | 34.73 → 34.51 (-0.6%) | 44.37 → 46.96 (+5.8%) | 3.80 → 4.64 |
| macOS 26 arm64 | JPEG XL 512 px | 39.11 → 36.89 (-5.7%) | 37.52 → 34.32 (-8.5%) | 40.40 → 36.58 (-9.5%) | 9.44 → 5.63 |
| macOS 26 arm64 | JPEG XL 1024 px | 40.58 → 38.73 (-4.6%) | 36.66 → 40.19 (+9.6%) | 38.89 → 42.65 (+9.7%) | 1.76 → 6.56 |
| macOS 15 arm64 | PNG 96 px | 38.19 → 35.66 (-6.6%) | 41.11 → 35.48 (-13.7%) | 45.61 → 39.69 (-13.0%) | 5.45 → 4.71 |
| macOS 15 arm64 | PNG 128 px | 42.45 → 35.49 (-16.4%) | 40.39 → 34.11 (-15.5%) | 44.30 → 37.52 (-15.3%) | 5.36 → 4.12 |
| macOS 15 arm64 | PNG 256 px | 39.15 → 36.72 (-6.2%) | 41.28 → 33.02 (-20.0%) | 46.64 → 39.35 (-15.6%) | 5.72 → 3.23 |
| macOS 15 arm64 | PNG 512 px | 42.96 → 37.78 (-12.1%) | 43.45 → 34.41 (-20.8%) | 46.30 → 42.12 (-9.0%) | 7.82 → 4.23 |
| macOS 15 arm64 | PNG 1024 px | 42.46 → 39.95 (-5.9%) | 41.57 → 34.90 (-16.0%) | 45.36 → 40.15 (-11.5%) | 5.86 → 3.37 |
| macOS 15 arm64 | HEIC 96 px | 101.68 → 101.66 (-0.0%) | 92.81 → 98.74 (+6.4%) | 106.96 → 103.60 (-3.1%) | 5.17 → 14.96 |
| macOS 15 arm64 | HEIC 128 px | 98.20 → 100.16 (+2.0%) | 92.77 → 95.23 (+2.6%) | 96.94 → 103.24 (+6.5%) | 5.48 → 6.91 |
| macOS 15 arm64 | HEIC 256 px | 95.80 → 98.06 (+2.4%) | 89.51 → 94.96 (+6.1%) | 100.18 → 107.50 (+7.3%) | 3.45 → 7.94 |
| macOS 15 arm64 | HEIC 512 px | 94.42 → 93.81 (-0.6%) | 88.06 → 93.05 (+5.7%) | 115.02 → 96.76 (-15.9%) | 0.83 → 2.25 |
| macOS 15 arm64 | HEIC 1024 px | 96.00 → 103.64 (+8.0%) | 95.51 → 97.26 (+1.8%) | 99.32 → 101.46 (+2.2%) | 1.71 → 0.44 |
| macOS 15 arm64 | AVIF 96 px | 101.04 → 97.36 (-3.6%) | 97.80 → 99.87 (+2.1%) | 102.45 → 104.77 (+2.3%) | 1.05 → 3.98 |
| macOS 15 arm64 | AVIF 128 px | 97.41 → 103.23 (+6.0%) | 97.27 → 102.98 (+5.9%) | 101.15 → 113.51 (+12.2%) | 0.28 → 4.64 |
| macOS 15 arm64 | AVIF 256 px | 106.22 → 101.26 (-4.7%) | 102.90 → 98.51 (-4.3%) | 113.83 → 105.22 (-7.6%) | 5.03 → 1.76 |
| macOS 15 arm64 | AVIF 512 px | 101.82 → 103.18 (+1.3%) | 101.99 → 101.53 (-0.5%) | 108.03 → 106.72 (-1.2%) | 3.17 → 3.43 |
| macOS 15 arm64 | AVIF 1024 px | 103.97 → 104.47 (+0.5%) | 102.32 → 107.94 (+5.5%) | 105.11 → 119.64 (+13.8%) | 0.30 → 5.26 |
| macOS 15 arm64 | JPEG XL 96 px | 44.50 → 41.31 (-7.2%) | 43.29 → 43.97 (+1.6%) | 46.26 → 49.52 (+7.1%) | 4.00 → 2.82 |
| macOS 15 arm64 | JPEG XL 128 px | 42.86 → 45.85 (+7.0%) | 44.21 → 44.77 (+1.3%) | 46.84 → 47.70 (+1.8%) | 2.37 → 4.28 |
| macOS 15 arm64 | JPEG XL 256 px | 44.59 → 45.97 (+3.1%) | 41.81 → 43.32 (+3.6%) | 46.69 → 53.07 (+13.7%) | 2.97 → 2.10 |
| macOS 15 arm64 | JPEG XL 512 px | 42.38 → 45.47 (+7.3%) | 42.92 → 44.39 (+3.4%) | 45.41 → 48.30 (+6.4%) | 1.03 → 2.24 |
| macOS 15 arm64 | JPEG XL 1024 px | 49.07 → 50.07 (+2.0%) | 51.27 → 50.28 (-1.9%) | 55.67 → 53.76 (-3.4%) | 2.41 → 2.04 |

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. Throughput is in GPix/s. Both versions report the recorded rate directly in this unit. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 50.36 → 51.06 (+1.4%) | 59.18 → 55.87 (-5.6%) | 0.14 → 0.01 | 0.238291 → 0.235017 (-1.4%) |
| JPEG 24 MP progressive | 199.90 → 197.37 (-1.3%) | 207.83 → 202.29 (-2.7%) | 2.13 → 0.09 | 0.120075 → 0.121596 (+1.3%) |
| JPEG 48 MP baseline | 116.32 → 118.06 (+1.5%) | 117.70 → 129.33 (+9.9%) | 0.11 → 2.37 | 0.412651 → 0.406735 (-1.4%) |
| PNG 4 MP RGB | 10.95 → 10.78 (-1.5%) | 11.08 → 10.88 (-1.8%) | 0.05 → 0.06 | 0.365318 → 0.371028 (+1.6%) |
| PNG 12 MP RGBA | 60.56 → 58.46 (-3.5%) | 62.01 → 60.34 (-2.7%) | 0.24 → 0.08 | 0.198140 → 0.205263 (+3.6%) |
| WebP 4 MP lossless | 4.92 → 4.96 (+0.7%) | 5.00 → 5.04 (+0.7%) | 0.02 → 0.01 | 0.812795 → 0.806884 (-0.7%) |
| WebP 12 MP lossy | 173.78 → 174.00 (+0.1%) | 177.38 → 183.59 (+3.5%) | 0.42 → 0.25 | 0.069052 → 0.068964 (-0.1%) |
| HEIC 12 MP 8-bit | 120.36 → 117.80 (-2.1%) | 123.28 → 118.91 (-3.5%) | 9.69 → 1.13 | 0.100354 → 0.101880 (+1.5%) |
| HEIC 48 MP 10-bit | 514.69 → 501.66 (-2.5%) | 517.68 → 507.27 (-2.0%) | 38.75 → 3.33 | 0.093791 → 0.095686 (+2.0%) |
| AVIF 4 MP 8-bit | 171.35 → 167.99 (-2.0%) | 174.30 → 169.82 (-2.6%) | 0.03 → 0.47 | 0.023344 → 0.023812 (+2.0%) |
| AVIF 12 MP 10-bit | 367.88 → 346.80 (-5.7%) | 391.54 → 363.43 (-7.2%) | 22.85 → 2.17 | 0.032746 → 0.034603 (+5.7%) |
| JPEG XL 12 MP lossy | 52.11 → 51.87 (-0.5%) | 55.50 → 55.29 (-0.4%) | 0.11 → 0.05 | 0.230291 → 0.231341 (+0.5%) |
| JPEG XL 24 MP lossless | 190.76 → 190.69 (-0.0%) | 199.54 → 203.00 (+1.7%) | 0.59 → 1.79 | 0.125812 → 0.125872 (+0.0%) |
| BMP 12 MP | 7.78 → 7.68 (-1.3%) | 7.82 → 7.76 (-0.8%) | 0.08 → 0.02 | 1.542942 → 1.562872 (+1.3%) |
| BMP 48 MP | 30.59 → 30.15 (-1.4%) | 30.87 → 32.59 (+5.5%) | 0.15 → 0.18 | 1.569077 → 1.591994 (+1.5%) |
| JPEG 256 px | 17.04 → 17.08 (+0.2%) | 17.08 → 17.25 (+1.0%) | 0.00 → 0.01 | 0.002885 → 0.002878 (-0.2%) |
| PNG 256 px | 50.26 → 46.32 (-7.8%) | 51.02 → 50.09 (-1.8%) | 0.05 → 0.09 | 0.000978 → 0.001061 (+8.5%) |
| WebP 256 px | 179.06 → 179.05 (-0.0%) | 191.07 → 182.42 (-4.5%) | 0.24 → 0.14 | 0.000275 → 0.000275 (+0.0%) |
| HEIC 256 px | 118.33 → 123.36 (+4.3%) | 123.26 → 124.29 (+0.8%) | 1.12 → 0.14 | 0.000415 → 0.000398 (-4.1%) |
| AVIF 256 px | 174.36 → 170.80 (-2.0%) | 180.42 → 176.82 (-2.0%) | 0.62 → 0.05 | 0.000376 → 0.000384 (+2.1%) |
| JPEG XL 256 px | 56.98 → 56.97 (-0.0%) | 57.40 → 64.77 (+12.8%) | 0.03 → 0.07 | 0.000863 → 0.000863 (+0.0%) |
| GIF 256 px | 1.66 → 1.80 (+8.5%) | 1.69 → 1.93 (+14.5%) | 0.00 → 0.20 | 0.029644 → 0.027663 (-6.7%) |
| Animated WebP 256 px | 9.89 → 9.86 (-0.4%) | 9.95 → 10.04 (+0.9%) | 0.49 → 0.19 | 0.003735 → 0.003742 (+0.2%) |
| APNG 256 px | 8.03 → 7.65 (-4.8%) | 8.60 → 7.80 (-9.3%) | 0.06 → 0.15 | 0.004591 → 0.004821 (+5.0%) |
| BMP 256 px | 7.75 → 7.72 (-0.4%) | 8.21 → 7.77 (-5.4%) | 0.00 → 0.03 | 0.006342 → 0.006366 (+0.4%) |
| GIF 800 x 600 | 3.50 → 3.48 (-0.6%) | 3.77 → 3.63 (-3.7%) | 0.05 → 0.06 | 1.647972 → 1.657450 (+0.6%) |
| Animated WebP 1080p | 25.98 → 25.75 (-0.9%) | 26.15 → 25.84 (-1.2%) | 0.26 → 0.04 | 0.958012 → 0.966507 (+0.9%) |
| APNG 1080p | 33.08 → 32.06 (-3.1%) | 35.43 → 34.75 (-1.9%) | 0.17 → 0.20 | 0.752222 → 0.776169 (+3.2%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 57.04 → 57.33 (+0.5%) | 57.73 → 57.60 (-0.2%) | 0.23 → 0.21 | 0.210377 → 0.209306 (-0.5%) |
| JPEG 24 MP progressive | 153.05 → 152.60 (-0.3%) | 155.99 → 153.66 (-1.5%) | 0.85 → 0.72 | 0.156815 → 0.157281 (+0.3%) |
| JPEG 48 MP baseline | 80.64 → 81.36 (+0.9%) | 82.37 → 81.88 (-0.6%) | 0.05 → 0.40 | 0.595243 → 0.589969 (-0.9%) |
| PNG 4 MP RGB | 8.61 → 8.31 (-3.5%) | 9.08 → 8.49 (-6.5%) | 0.14 → 0.15 | 0.464586 → 0.481353 (+3.6%) |
| PNG 12 MP RGBA | 58.27 → 54.54 (-6.4%) | 59.19 → 55.33 (-6.5%) | 0.13 → 0.02 | 0.205922 → 0.220024 (+6.8%) |
| WebP 4 MP lossless | 2.58 → 2.50 (-3.1%) | 2.61 → 2.56 (-1.6%) | 0.03 → 0.00 | 1.548614 → 1.598658 (+3.2%) |
| WebP 12 MP lossy | 121.55 → 121.25 (-0.2%) | 122.06 → 121.44 (-0.5%) | 0.37 → 0.04 | 0.098729 → 0.098971 (+0.2%) |
| HEIC 12 MP 8-bit | 124.88 → 124.64 (-0.2%) | 125.45 → 125.18 (-0.2%) | 0.34 → 0.36 | 0.096094 → 0.096276 (+0.2%) |
| HEIC 48 MP 10-bit | 508.25 → 505.87 (-0.5%) | 511.25 → 507.21 (-0.8%) | 0.67 → 1.82 | 0.094441 → 0.094887 (+0.5%) |
| AVIF 4 MP 8-bit | 173.81 → 172.55 (-0.7%) | 174.41 → 173.13 (-0.7%) | 0.18 → 0.15 | 0.023014 → 0.023182 (+0.7%) |
| AVIF 12 MP 10-bit | 325.15 → 326.11 (+0.3%) | 325.97 → 337.48 (+3.5%) | 0.57 → 1.76 | 0.036906 → 0.036799 (-0.3%) |
| JPEG XL 12 MP lossy | 38.86 → 38.75 (-0.3%) | 39.50 → 39.05 (-1.1%) | 0.12 → 0.10 | 0.308834 → 0.309675 (+0.3%) |
| JPEG XL 24 MP lossless | 149.74 → 149.30 (-0.3%) | 155.61 → 150.65 (-3.2%) | 0.17 → 0.21 | 0.160283 → 0.160747 (+0.3%) |
| BMP 12 MP | 5.52 → 5.71 (+3.4%) | 5.71 → 6.13 (+7.4%) | 0.05 → 0.24 | 2.173468 → 2.106186 (-3.1%) |
| BMP 48 MP | 22.65 → 22.30 (-1.5%) | 24.04 → 24.18 (+0.6%) | 0.07 → 0.00 | 2.119364 → 2.152645 (+1.6%) |
| JPEG 256 px | 18.43 → 18.46 (+0.1%) | 18.48 → 18.48 (+0.0%) | 0.08 → 0.06 | 0.002666 → 0.002663 (-0.1%) |
| PNG 256 px | 56.73 → 53.04 (-6.5%) | 56.84 → 53.13 (-6.5%) | 0.00 → 0.01 | 0.000866 → 0.000927 (+6.9%) |
| WebP 256 px | 125.60 → 124.72 (-0.7%) | 126.52 → 125.69 (-0.7%) | 0.01 → 0.07 | 0.000391 → 0.000394 (+0.7%) |
| HEIC 256 px | 131.13 → 132.25 (+0.9%) | 131.89 → 133.89 (+1.5%) | 0.61 → 0.41 | 0.000375 → 0.000372 (-0.8%) |
| AVIF 256 px | 178.83 → 178.58 (-0.1%) | 179.18 → 179.09 (-0.1%) | 0.46 → 0.01 | 0.000366 → 0.000367 (+0.1%) |
| JPEG XL 256 px | 41.52 → 41.49 (-0.1%) | 42.42 → 41.86 (-1.3%) | 0.02 → 0.14 | 0.001184 → 0.001185 (+0.1%) |
| GIF 256 px | 0.87 → 0.89 (+1.8%) | 0.91 → 0.93 (+1.6%) | 0.01 → 0.02 | 0.056182 → 0.055223 (-1.7%) |
| Animated WebP 256 px | 6.33 → 6.86 (+8.5%) | 6.71 → 6.93 (+3.3%) | 0.46 → 0.10 | 0.005859 → 0.005371 (-8.3%) |
| APNG 256 px | 6.52 → 7.04 (+8.0%) | 6.63 → 7.29 (+9.9%) | 0.59 → 0.02 | 0.005702 → 0.005237 (-8.1%) |
| BMP 256 px | 8.20 → 8.19 (-0.1%) | 8.75 → 8.32 (-5.0%) | 0.10 → 0.16 | 0.005997 → 0.006006 (+0.1%) |
| GIF 800 x 600 | 1.75 → 1.80 (+2.5%) | 1.83 → 1.89 (+3.3%) | 0.06 → 0.07 | 3.287943 → 3.208744 (-2.4%) |
| Animated WebP 1080p | 10.57 → 10.45 (-1.2%) | 10.83 → 10.70 (-1.2%) | 0.01 → 0.00 | 2.354491 → 2.381931 (+1.2%) |
| APNG 1080p | 24.14 → 24.02 (-0.5%) | 24.42 → 24.27 (-0.6%) | 0.04 → 0.03 | 1.030578 → 1.035958 (+0.5%) |

### macOS 26 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 42.97 → 47.64 (+10.9%) | 45.66 → 57.17 (+25.2%) | 11.17 → 11.27 | 0.299330 → 0.263576 (-11.9%) |
| JPEG 24 MP progressive | 132.57 → 147.88 (+11.5%) | 138.60 → 158.24 (+14.2%) | 32.98 → 30.57 | 0.192946 → 0.168787 (-12.5%) |
| JPEG 48 MP baseline | 61.29 → 64.08 (+4.6%) | 65.31 → 74.73 (+14.4%) | 16.76 → 14.46 | 0.847639 → 0.785871 (-7.3%) |
| PNG 4 MP RGB | 5.80 → 5.33 (-8.2%) | 7.42 → 6.29 (-15.3%) | 0.64 → 0.73 | 0.697765 → 0.765084 (+9.6%) |
| PNG 12 MP RGBA | 58.08 → 40.54 (-30.2%) | 63.18 → 48.66 (-23.0%) | 9.19 → 7.26 | 0.211838 → 0.305151 (+44.0%) |
| WebP 4 MP lossless | 1.58 → 1.96 (+24.1%) | 1.93 → 2.64 (+36.9%) | 0.33 → 0.82 | 2.630719 → 2.318304 (-11.9%) |
| WebP 12 MP lossy | 84.77 → 97.49 (+15.0%) | 94.68 → 106.51 (+12.5%) | 12.04 → 13.31 | 0.144475 → 0.125320 (-13.3%) |
| HEIC 12 MP 8-bit | 90.31 → 90.07 (-0.3%) | 97.26 → 103.16 (+6.1%) | 21.14 → 17.18 | 0.140455 → 0.137680 (-2.0%) |
| HEIC 48 MP 10-bit | 369.17 → 382.22 (+3.5%) | 402.09 → 403.34 (+0.3%) | 77.81 → 97.18 | 0.136031 → 0.133994 (-1.5%) |
| AVIF 4 MP 8-bit | 111.25 → 122.96 (+10.5%) | 132.07 → 130.35 (-1.3%) | 23.64 → 29.30 | 0.037631 → 0.034470 (-8.4%) |
| AVIF 12 MP 10-bit | 203.01 → 217.95 (+7.4%) | 241.87 → 259.81 (+7.4%) | 40.11 → 45.12 | 0.061512 → 0.057250 (-6.9%) |
| JPEG XL 12 MP lossy | 30.93 → 39.25 (+26.9%) | 34.37 → 46.19 (+34.4%) | 2.08 → 6.50 | 0.389793 → 0.314192 (-19.4%) |
| JPEG XL 24 MP lossless | 174.40 → 195.59 (+12.1%) | 186.66 → 214.26 (+14.8%) | 11.02 → 34.04 | 0.138148 → 0.126200 (-8.6%) |
| BMP 12 MP | 2.94 → 3.93 (+33.6%) | 3.76 → 4.56 (+21.3%) | 0.42 → 0.58 | 4.172375 → 3.124373 (-25.1%) |
| BMP 48 MP | 11.45 → 13.91 (+21.5%) | 11.96 → 16.57 (+38.5%) | 1.53 → 1.67 | 4.273389 → 3.504637 (-18.0%) |
| JPEG 256 px | 17.83 → 21.59 (+21.1%) | 20.03 → 25.09 (+25.2%) | 3.76 → 5.34 | 0.002860 → 0.002408 (-15.8%) |
| PNG 256 px | 38.49 → 41.79 (+8.6%) | 41.60 → 54.71 (+31.5%) | 5.47 → 7.25 | 0.001300 → 0.001211 (-6.9%) |
| WebP 256 px | 83.37 → 101.64 (+21.9%) | 91.39 → 108.26 (+18.5%) | 7.91 → 19.63 | 0.000595 → 0.000502 (-15.5%) |
| HEIC 256 px | 77.08 → 97.40 (+26.4%) | 82.41 → 104.12 (+26.3%) | 2.66 → 24.55 | 0.000638 → 0.000539 (-15.5%) |
| AVIF 256 px | 98.19 → 124.65 (+27.0%) | 110.95 → 131.53 (+18.6%) | 8.57 → 34.48 | 0.000673 → 0.000570 (-15.3%) |
| JPEG XL 256 px | 32.99 → 45.33 (+37.4%) | 35.27 → 48.96 (+38.8%) | 2.28 → 15.54 | 0.001497 → 0.001229 (-17.9%) |
| GIF 256 px | 0.55 → 0.82 (+50.6%) | 0.65 → 1.11 (+70.3%) | 0.16 → 0.40 | 0.097702 → 0.077131 (-21.1%) |
| Animated WebP 256 px | 3.12 → 3.44 (+10.5%) | 4.31 → 4.27 (-0.9%) | 0.17 → 0.52 | 0.011865 → 0.010971 (-7.5%) |
| APNG 256 px | 4.87 → 5.62 (+15.4%) | 5.17 → 6.86 (+32.5%) | 0.18 → 1.42 | 0.007575 → 0.006992 (-7.7%) |
| BMP 256 px | 3.02 → 4.71 (+56.0%) | 3.37 → 5.53 (+64.4%) | 0.29 → 2.24 | 0.016435 → 0.012715 (-22.6%) |
| GIF 800 x 600 | 1.39 → 1.84 (+32.2%) | 1.65 → 2.40 (+45.1%) | 0.21 → 0.57 | 4.233036 → 3.466426 (-18.1%) |
| Animated WebP 1080p | 9.86 → 14.39 (+46.0%) | 11.53 → 16.32 (+41.6%) | 0.47 → 4.49 | 2.529312 → 1.911173 (-24.4%) |
| APNG 1080p | 19.21 → 24.34 (+26.7%) | 21.15 → 27.59 (+30.5%) | 1.18 → 7.99 | 1.300125 → 1.145890 (-11.9%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 43.27 → 46.04 (+6.4%) | 53.33 → 54.17 (+1.6%) | 4.92 → 3.55 | 0.281091 → 0.262350 (-6.7%) |
| JPEG 24 MP progressive | 146.45 → 148.69 (+1.5%) | 164.57 → 171.09 (+4.0%) | 18.84 → 10.65 | 0.166645 → 0.162265 (-2.6%) |
| JPEG 48 MP baseline | 74.45 → 79.20 (+6.4%) | 113.21 → 89.06 (-21.3%) | 10.19 → 5.65 | 0.655725 → 0.609127 (-7.1%) |
| PNG 4 MP RGB | 7.42 → 6.18 (-16.7%) | 9.71 → 11.78 (+21.3%) | 0.55 → 1.01 | 0.541895 → 0.662142 (+22.2%) |
| PNG 12 MP RGBA | 67.01 → 38.33 (-42.8%) | 69.32 → 41.14 (-40.7%) | 7.50 → 3.87 | 0.181388 → 0.316361 (+74.4%) |
| WebP 4 MP lossless | 2.25 → 2.35 (+4.5%) | 2.81 → 2.53 (-9.8%) | 0.07 → 0.12 | 1.780372 → 1.706599 (-4.1%) |
| WebP 12 MP lossy | 97.83 → 94.47 (-3.4%) | 104.70 → 98.30 (-6.1%) | 9.29 → 9.49 | 0.123804 → 0.128316 (+3.6%) |
| HEIC 12 MP 8-bit | 109.10 → 105.27 (-3.5%) | 121.00 → 115.67 (-4.4%) | 14.50 → 12.74 | 0.112200 → 0.115885 (+3.3%) |
| HEIC 48 MP 10-bit | 421.56 → 408.00 (-3.2%) | 479.12 → 441.78 (-7.8%) | 72.97 → 43.77 | 0.117301 → 0.119072 (+1.5%) |
| AVIF 4 MP 8-bit | 124.02 → 116.10 (-6.4%) | 134.16 → 126.38 (-5.8%) | 19.89 → 11.26 | 0.033188 → 0.034817 (+4.9%) |
| AVIF 12 MP 10-bit | 244.47 → 224.58 (-8.1%) | 260.47 → 240.66 (-7.6%) | 36.29 → 9.38 | 0.050177 → 0.053530 (+6.7%) |
| JPEG XL 12 MP lossy | 40.87 → 42.17 (+3.2%) | 59.81 → 44.54 (-25.5%) | 7.99 → 3.57 | 0.303898 → 0.286668 (-5.7%) |
| JPEG XL 24 MP lossless | 219.35 → 223.05 (+1.7%) | 234.60 → 244.67 (+4.3%) | 17.60 → 10.35 | 0.110111 → 0.107842 (-2.1%) |
| BMP 12 MP | 5.93 → 6.57 (+10.7%) | 7.36 → 8.05 (+9.4%) | 0.46 → 0.55 | 2.036059 → 1.841175 (-9.6%) |
| BMP 48 MP | 30.72 → 28.92 (-5.9%) | 67.36 → 55.41 (-17.7%) | 8.10 → 6.68 | 1.677001 → 1.741029 (+3.8%) |
| JPEG 256 px | 18.49 → 19.46 (+5.2%) | 24.68 → 23.88 (-3.2%) | 2.09 → 2.21 | 0.002692 → 0.002562 (-4.8%) |
| PNG 256 px | 41.30 → 34.86 (-15.6%) | 45.77 → 41.32 (-9.7%) | 6.23 → 4.11 | 0.001218 → 0.001430 (+17.4%) |
| WebP 256 px | 99.78 → 102.45 (+2.7%) | 112.00 → 112.29 (+0.3%) | 10.72 → 8.88 | 0.000498 → 0.000484 (-2.9%) |
| HEIC 256 px | 109.37 → 108.51 (-0.8%) | 125.48 → 116.52 (-7.1%) | 14.26 → 15.32 | 0.000458 → 0.000463 (+1.1%) |
| AVIF 256 px | 114.11 → 118.71 (+4.0%) | 121.48 → 135.23 (+11.3%) | 15.97 → 14.44 | 0.000586 → 0.000561 (-4.3%) |
| JPEG XL 256 px | 49.84 → 44.44 (-10.8%) | 57.05 → 47.85 (-16.1%) | 7.08 → 1.95 | 0.001005 → 0.001108 (+10.3%) |
| GIF 256 px | 1.13 → 1.03 (-8.3%) | 1.56 → 1.41 (-10.1%) | 0.19 → 0.30 | 0.045026 → 0.051846 (+15.1%) |
| Animated WebP 256 px | 4.92 → 5.10 (+3.5%) | 5.85 → 6.31 (+7.7%) | 0.54 → 0.95 | 0.007571 → 0.007496 (-1.0%) |
| APNG 256 px | 6.65 → 5.55 (-16.5%) | 7.59 → 6.37 (-16.1%) | 1.00 → 0.37 | 0.005677 → 0.006675 (+17.6%) |
| BMP 256 px | 5.36 → 4.21 (-21.6%) | 6.18 → 4.99 (-19.3%) | 1.50 → 0.65 | 0.009746 → 0.011978 (+22.9%) |
| GIF 800 x 600 | 2.06 → 1.85 (-10.6%) | 2.77 → 2.35 (-15.1%) | 0.39 → 0.27 | 2.877170 → 3.182398 (+10.6%) |
| Animated WebP 1080p | 16.01 → 13.91 (-13.1%) | 17.54 → 15.39 (-12.3%) | 2.94 → 0.32 | 1.600013 → 1.789576 (+11.8%) |
| APNG 1080p | 28.71 → 23.62 (-17.7%) | 30.12 → 25.39 (-15.7%) | 7.16 → 1.37 | 0.910847 → 1.056953 (+16.0%) |

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.4.4) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52132665479)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.4.3 and skipped the update from 1.4.4.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.4.4-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.4/ClassicPhotoViewer-1.4.4-Windows-ARM64-source.zip) | 1746432 | `17127e9eb25a1790e6ff6476c0a9cf8b6e00c8384473d70be59ff99d20c5840d` |
| [ClassicPhotoViewer-1.4.4-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.4/ClassicPhotoViewer-1.4.4-Windows-x64-AMD64-source.zip) | 1748452 | `e74c06b9353ea810f61c21c9800060e70590941043f5893d7755c8b83c6f1918` |
| [ClassicPhotoViewer-1.4.4-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.4/ClassicPhotoViewer-1.4.4-macOS-Apple-silicon-arm64-source.zip) | 1591906 | `3678f480f17b33a571bc111c633863e2b7343d9818ca5ce0b29ba6088028668c` |
| [ClassicPhotoViewer-1.4.4-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.4/ClassicPhotoViewer-1.4.4-macOS-Apple-silicon-arm64.pkg) | 6069603 | `90e8d82dcd36ed1df3503b0c0301c4ee13449a34081a9a9ade1cb6f2f1c3b95a` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.4/ClassicPhotoViewerSetup-arm64.exe) | 12812800 | `2c1df91d631aaf61be56f903ea624a107db52a1ea4ac36bbb9ea8089ad7b00d4` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.4/ClassicPhotoViewerSetup.exe) | 13719040 | `db92cfdcfcb2bcc8a893a34c952b62fe6e04f8b6a9a5284d73bf2069db594c6a` |
