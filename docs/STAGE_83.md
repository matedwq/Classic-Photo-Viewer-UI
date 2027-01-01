# Stage 83 · Classic Photo Viewer UI 1.7.8

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.7.8) · [Roadmap](ROADMAP_AFTER_1.7.0.md) · [Source under test](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/e7a8b8a76fd2530955435ebaad803ad44bd2bb637823c49822f4d421eb3649ae)

The tables compare 1.7.7 → 1.7.8. Lower latency and memory are better. Higher GPix/s and benchmark scores are better. The viewer, thumbnail providers and benchmark still use the project's own native C++ code. The CPV-2 default, CPV-3 option, benchmark inputs, timing scope and scoring are unchanged.

## Results at a glance

* The viewer produced **21 more first images** on the document panel, covering eight PDF and thirteen DjVu files. The same 21 gained thumbnails at all five tested sizes. In 263 multipage files, 63 of 2,305 indexed positions still failed at 160 px. The results below distinguish a first image from complete page coverage.
* On the camera panel, 522 available records passed and eight originals were unavailable. The separate floating-point RGB test went from zero views and thumbnails to **48 of 48**. It covers 48 generated variants of a single photograph. On 49 timed originals, full-image latency changed by +0.57% on Windows AMD64, +0.36% on Windows ARM64, −0.97% on macOS 15 and −0.86% on macOS 26.
* On macOS 26 the geometric mean time to first display fell from **3.201 to 3.099 ms** on 300 JPEG, PNG and WebP files (−3.16%) and from **98.226 to 96.129 ms** on 58 larger files (−2.13%). Large WebP and JPEG XL files improved by 11.28% and 8.05%. Large JPEG and PNG files took 3.15% and 3.56% longer. On macOS 15, the two panels improved by 1.29% and 2.66% respectively.
* On macOS 26, eight real JPEG XL files took **143.271 → 127.961 ms** for the first 256 px thumbnail and **174.865 → 156.910 ms** for the next four sizes combined. The first HEIC thumbnail took 0.83% longer. In 32 alternating pairs on fixed inputs the lossless WebP colour-transform workload took 82.63% less time, and the isolated 12-bit JPEG XL conversion took 85.69% less. These gains depend on the encoded pixel layout.
* On 72 real animations, time per complete loop changed by −0.98% on Windows AMD64, +0.08% on Windows ARM64, +1.07% on macOS 15 and −0.06% on macOS 26. On macOS 15 the in-memory GIF control slowed by 11.23%. On 24 real GIFs that host took 5.100 ms per loop compared with 5.054 ms before.
* Both macOS 26 CPV-2 runs scored lower overall (−1.58% and −1.66%). In alternating tests the three groups of photo, thumbnail and animation latencies changed by +0.64%, +0.19% and −0.24%. The Apple tests ran on virtual M1 machines. They establish improvements for specific inputs. They do not establish a general speedup.

## RAW

DNG LinearRaw supports interleaved and separate floating-point RGB at 16, 24 and 32 bits. The reader uses channel-aware byte strides for predictive Deflate. MapTable and MapPolynomial can select a rectangular area, a plane range and a sampling pitch. Stored-sample mappings run in their original order around defective pixel repairs. TrimBounds updates the visible crop without shifting colour filter positions. Selected WarpFisheye records use the angle of the normalized radius.

The [new tests](../tests/stage83_tests.cpp) compare complete pixel buffers and thumbnails with explicitly corrected Bayer data. They check floating-point bit patterns and compare planar and interleaved paths with and without differencing. Negative checks include invalid pitch, a truncated lens correction and an incomplete final IW44 chunk. Real camera coverage below is separate from the generated cases.

A [second C++ test](../tools/stage83_dng_matrix.cpp) used the developed RGB data from Canon input `db78660d48589130d99e0bc621424851eb0f84df052634fb5bc89c7a02fe7033` from the additional panel. It sampled 1,049 × 683 pixels and divided each channel value by 256 for an exactly representable fraction. The test generated eight strips per plane, including a short final strip. It covered both byte orders, both channel layouts, all three precisions, uncompressed data and Deflate with predictors 3, 34894 and 34895. These are 48 synthetic variants of one image. With 1.7.7 the inventory produced zero views and zero thumbnails. With 1.7.8 all 103,171,248 unpacked values matched the expected fractions exactly. All 48 full views and 256 px thumbnails were byte-identical to the corresponding outputs from the uncompressed 32-bit layout on Linux AMD64.

The [sensor inventory](stage83-sensors.csv) covers 530 camera records. **522 records** (521 distinct inputs in 13 formats) matched the sensor reference and produced identical full-image and 256 px thumbnail fingerprints in 1.7.7 and 1.7.8. These include 103 DNGs. The 8 unavailable sources remain unverified. The original host returned HTTP 503 for seven DNG files and one PEF. This inventory overlaps the timed and public sets.

Files were checked by length and SHA-256 against the [original inventory](stage80-sensors.csv). The native probe recorded SHA-256 of unpacked samples against the stored sensor reference. Separate display checks compared dimensions, thumbnail source and rolling pixel digests. These checks used offline captures and a 230-record [supplementary replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510404) with the [same two camera probes](../tools/stage82_sensors.py). They test consistency on available inputs. The new correction operations were tested on explicitly constructed sensor planes. Colour accuracy on every camera, every proprietary compression mode and full DNG opcode coverage remain open.

| Host | Full sensor image, ms | 256 px RAW thumbnail, ms | 256 px JPEG preview path, ms | Faster thumbnails |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 156.231 → 157.120 (+0.57%) | 12.564 → 12.475 (-0.71%) | 10.841 → 10.746 (-0.88%) | 27/49 |
| Windows ARM64 | 157.598 → 158.171 (+0.36%) | 16.633 → 16.557 (-0.45%) | 14.615 → 14.536 (-0.54%) | 25/49 |
| macOS 15 arm64 | 185.834 → 184.023 (-0.97%) | 12.658 → 12.880 (+1.75%) | 10.934 → 11.131 (+1.80%) | 20/49 |
| macOS 26 arm64 | 154.385 → 153.056 (-0.86%) | 10.512 → 10.470 (-0.40%) | 8.997 → 8.920 (-0.85%) | 21/49 |

The [camera tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510335) used [49 real originals](stage80-camera-inputs.jsonl) with pinned lengths and SHA-256 values. The [comparison driver](../tools/stage81_cameras.py) ran the binaries in opposite orders on each file. The table gives geometric means of per-file averages. All 196 pairs matched in source selection, requested byte count, thumbnail dimensions, full dimensions and pixel hashes. The same 49 image and poster hashes also matched across the four hosts. Independent scalar runs also matched the candidate on each host. See [file-level timings and hashes](stage83-camera-comparison.csv). The JPEG column covers 44 files. Three GPR and two DNG files use other paths.

The [additional panel](stage83-additional.csv) covers 57 different files outside the 530-record inventory, including 32 RAW, 16 CRW, seven CR2, one MDC and one MOS. All 57 produced a full viewer image and a thumbnail, with identical size, thumbnail path and pixel fingerprints across both versions and the scalar control. See the [source manifest](stage80-additional.csv). These checks use retained input bytes on Linux AMD64.

## Documents and drawings

The PDF reader handles inline image dictionaries and abbreviated colour names. It uses the actual packed row size for uncompressed data so an embedded EI byte pair cannot end the image early. The page can continue with vector drawing and text. DjVu can follow more than one nested reference to a shared dictionary within the same book. It retains INFO-only blank leaves in bound volumes and decodes empty IW44 refinement chunks between consecutive parts using the bounded termination bit reader. A truncated final chunk remains invalid. The XPS reader also accepts standalone UTF-8 and UTF-16 FixedPage XML. It applies brush opacity in the fallback drawing path.

PostScript and EPS accept CR-separated page records, single-operator aliases and top-level showpage boundaries. Encoded text can select ISO-8859-5. DXF understands additional drafting symbols, WMF and EMF handle font rotation and horizontal alignment, and EMF can read several text runs in a record. The [native tests](../tests/stage83_tests.cpp) check specific glyphs, colours and page transitions.

The [public manifest](stage53-documents.jsonl) pins URLs, byte lengths and SHA-256. The [replay](../tools/stage42_replay.cpp) checked both revisions on Linux AMD64. It compares file and memory reads at 96, 128, 256, 512 and 1,024 px. See [per-file results](stage83-documents.csv) and [sizes and pixel fingerprints of changed outputs](stage83-document-changes.csv). A first image may be a partial rendering or preview. The inputs include malformed documents, incomplete parts and scripts without a supported drawing.

| Input | Files | First image | All five thumbnail sizes | Image or thumbnail changed | Outputs lost |
| --- | ---: | ---: | ---: | ---: | ---: |
| PDF | 2,047 | 1,894 → 1,902 | 1,894 → 1,902 | 16 | 0 |
| DJVU | 179 | 81 → 94 | 81 → 94 | 13 | 0 |
| JB2 | 50 | 42 → 42 | 42 → 42 | 0 | 0 |
| PS | 230 | 40 → 40 | 40 → 40 | 0 | 0 |
| EPS | 100 | 68 → 68 | 68 → 68 | 1 | 0 |
| XPS | 100 | 99 → 99 | 99 → 99 | 0 | 0 |
| DXF | 249 | 209 → 209 | 209 → 209 | 1 | 0 |
| EMF | 100 | 81 → 81 | 81 → 81 | 12 | 0 |
| WMF | 100 | 90 → 90 | 90 → 90 | 5 | 0 |
| All | 3,155 | 2,604 → 2,625 | 2,604 → 2,625 | 48 | 0 |

The [page probe](../tools/stage83_pages.cpp) requested every page at 160 px on 263 multipage inputs, then repeated all 2,305 page positions in reverse order. It obtained 2,242 images. The other 63 positions in 29 files could not be rendered at that size. Success, failure, dimensions and pixel fingerprints were repeatable on every revisit. For each file with a missing position the comparison log records the one-based numbers in both versions. Some PostScript files now expose separate pages. These checks do not verify visual fidelity against every authoring program.

The [zoom check](../tools/stage72_regions.cpp) compared 5,384 tiles from 1,346 pages with and without the text index at twice the initial scale. Every pair matched byte for byte. On zoom the viewer keeps the image visible until replacement tiles arrive. Page Up and Page Down turn pages. Arrows and transport buttons change files. Testing did not measure physical display flicker or every combination of installed fonts.

## Pixel processing

### WebP and JPEG XL

The lossless WebP decoder reuses signed colour coefficients across each block. It can process independent scanlines in parallel. On ARM64 it uses NEON for the green additions and for saturating JPEG XL modular channels to bytes. For compatible integer JPEG XL planes the viewer computes the final transfer value once per possible code. Matrix ICC, HDR and associated-alpha processing still follow their own paths.

The [C++ probe](../tools/stage83_transforms.cpp) uses three deterministic 1,603 × 1,001 inputs. The first two measure decoding a VP8L payload with two colour transforms and a modular JPEG XL codestream. The last one isolates conversion from decoded 12-bit planes. It excludes entropy decoding. Each comparison uses the same input and complete output digest for 32 alternating pairs after two warm-ups. The table gives the median on each system. The [raw measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510374) and [digests](stage83-transforms.csv) are independent of CPV-2.

| Host | VP8L, ms | Modular JPEG XL, ms | 12-bit JPEG XL colour only, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 17.525 → 4.604 (-73.73%) | 6.663 → 6.705 (+0.63%) | 34.680 → 6.038 (-82.59%) |
| Windows ARM64 | 10.134 → 1.972 (-80.54%) | 3.218 → 3.210 (-0.25%) | 33.502 → 2.490 (-92.57%) |
| macOS 15 arm64 | 14.250 → 2.427 (-82.97%) | 3.422 → 3.440 (+0.52%) | 24.536 → 3.659 (-85.09%) |
| macOS 26 arm64 | 14.119 → 2.452 (-82.63%) | 3.324 → 3.146 (-5.34%) | 26.798 → 3.835 (-85.69%) |

### Animated WebP

| Host | First frame, ms | Loop, ms | Faster loop medians |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 20.556 → 20.723 (+0.81%) | 88.564 → 89.378 (+0.92%) | 7/24 |
| Windows ARM64 | 12.813 → 12.865 (+0.40%) | 46.685 → 46.783 (+0.21%) | 13/24 |
| macOS 15 arm64 | 11.701 → 11.759 (+0.50%) | 54.668 → 55.535 (+1.59%) | 8/24 |
| macOS 26 arm64 | 7.910 → 7.884 (-0.33%) | 33.408 → 33.265 (-0.43%) | 18/24 |

Each row covers 24 animations and 1,267 frames with eight alternating pairs per input. These are geometric means of per-file medians. The loop time includes preparation and advancing the frame. It excludes display delays and verification. Workers may prepare future rectangles during readback.

### Apple timing controls

The GIF columns use 24 real files and the separate three-frame queue control. The last two columns cover 40 real file provider inputs. First means the first 256 px request in a process. The next four requests share that process.

| Host | GIF first frame, ms | GIF loop, ms | GIF rolling median, ms | First 256 px, ms | Four more sizes, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 1.740 → 1.744 (+0.21%) | 5.054 → 5.100 (+0.91%) | 1.599 → 1.540 (-3.72%) | 8.278 → 8.200 (-0.94%) | 6.490 → 6.295 (-3.00%) |
| macOS 26 | 0.953 → 0.956 (+0.31%) | 3.748 → 3.756 (+0.22%) | 0.649 → 0.641 (-1.28%) | 6.519 → 6.372 (-2.26%) | 5.042 → 4.924 (-2.33%) |

## Performance

The [scores](stage83-scores.csv) average the two ABBA runs of each version. The [28 individual cases](stage83-performance.csv) include GPix/s, the mean of process medians and the mean of p95 timings. The scalar control checks dispatch separately. Benchmarks generate their inputs in memory before timing. Hosted runners have variable load. Small changes in either direction can reflect scheduling. The data describe these machines and do not guarantee equal changes on other CPUs.

| Host and CPU | Photo score | Thumbnail score | Animation score | Overall score | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) · AMD EPYC 7763 64-Core Processor | 19750.8 → 19871.7 (+0.61%) | 33831.2 → 34826.5 (+2.94%) | 135271.2 → 135087.4 (-0.14%) | 25261.1 → 25458.8 (+0.78%) | 538.2 → 538.5 (+0.04%) |
| Windows ARM64 · Cobalt 200 | 35043.7 → 34874.4 (-0.48%) | 49020.3 → 49085.8 (+0.13%) | 249233.7 → 255715.9 (+2.60%) | 44094.6 → 44042.8 (-0.12%) | 547.5 → 543.1 (-0.80%) |
| macOS 15 arm64 · Apple M1 (Virtual) | 36433.2 → 35590.8 (-2.31%) | 50782.4 → 51573.0 (+1.56%) | 169044.1 → 177721.3 (+5.13%) | 43903.8 → 43348.5 (-1.26%) | 814.7 → 813.5 (-0.15%) |
| macOS 26 arm64 · Apple M1 (Virtual) | 61709.5 → 60734.0 (-1.58%) | 71701.6 → 72004.9 (+0.42%) | 309884.2 → 297468.3 (-4.01%) | 73560.4 → 72398.4 (-1.58%) | 901.3 → 903.8 (+0.28%) |

### Independent Apple repeat

Two [fresh Apple workers](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510376) rebuilt exactly the same two revisions. Each ran CPV-2 in ABBA then BAAB order. A denotes 1.7.7 and B denotes 1.7.8. These means of four scores per version are separate from the first measurements above. See [all 16 runs](stage83-apple-repeat.csv). Results from virtual machines include scheduling effects.

| System | Photo score | Thumbnail score | Animation score | Overall score |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | 31164 → 32338 (+3.77%) | 45279 → 46901 (+3.58%) | 159763 → 170207 (+6.54%) | 38056 → 39610 (+4.08%) |
| macOS 26 arm64 | 37112 → 36206 (-2.44%) | 49160 → 45831 (-6.77%) | 174793 → 195808 (+12.02%) | 44555 → 43817 (-1.66%) |

### First display with public originals

The [Apple replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53135775991) used separate processes for every request. Timing starts inside the [native helper](../tools/stage72_open.cpp) just before the viewer opens the file and ends when it has selected the first image. This includes reads and decoding. Process startup, hashing and display refresh are excluded. The OS file cache was left intact. Dimensions, the preview flag and a digest over all pixel bytes must match in both versions on the same host.

The [selection script](../tools/stage72_original.py) took the ten largest eligible files by byte length for each of six formats from the compatibility list. It timed eight alternating pairs per file. The second panel uses 100 JPEG, 100 PNG and 100 WebP originals from the existing holdout, with four alternating pairs per file. Both panels were fixed before timing. Rows show geometric means of file medians. A preview counts as a first image only. Downloads that failed digest or size verification cannot contribute to timings. [File-level comparisons](stage83-open.csv) identify each input and its outcome.

The two panels contain 360 distinct files. On both systems 358 opened with matching full-frame fingerprints, with no initial previews. The other two have expected partial results in the [compatibility updates](../tests/compatibility_updates.json). Both versions returned a partial image for tiger_3layer_3res_layer1.png and lossless_color_transform.webp, so both files are excluded from the timings. The WebP is three bytes shorter than the length recorded in its RIFF header.

| Apple host | Panel | File type | Timed / selected | Initial previews | First display, ms | Faster |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| 15.8.3 | large | JPG | 10/10 | 0 | 111.880 → 110.262 (-1.45%) | 7 |
| 15.8.3 | large | PNG | 9/10 | 0 | 10.428 → 10.389 (-0.37%) | 5 |
| 15.8.3 | large | WEBP | 9/10 | 0 | 8.630 → 8.021 (-7.05%) | 6 |
| 15.8.3 | large | HEIC | 10/10 | 0 | 558.953 → 570.843 (+2.13%) | 4 |
| 15.8.3 | large | AVIF | 10/10 | 0 | 298.976 → 297.327 (-0.55%) | 7 |
| 15.8.3 | large | JXL | 10/10 | 0 | 199.811 → 182.979 (-8.42%) | 6 |
| 15.8.3 | large | ALL | 58/60 | 0 | 89.877 → 87.489 (-2.66%) | 35 |
| 15.8.3 | original | JPEG | 100/100 | 0 | 4.581 → 4.632 (+1.10%) | 47 |
| 15.8.3 | original | PNG | 100/100 | 0 | 1.774 → 1.790 (+0.92%) | 53 |
| 15.8.3 | original | WEBP | 100/100 | 0 | 5.283 → 4.980 (-5.74%) | 55 |
| 15.8.3 | original | ALL | 300/300 | 0 | 3.501 → 3.456 (-1.29%) | 155 |
| 26.7.3 | large | JPG | 10/10 | 0 | 134.685 → 138.923 (+3.15%) | 4 |
| 26.7.3 | large | PNG | 9/10 | 0 | 13.807 → 14.299 (+3.56%) | 4 |
| 26.7.3 | large | WEBP | 9/10 | 0 | 11.433 → 10.143 (-11.28%) | 7 |
| 26.7.3 | large | HEIC | 10/10 | 0 | 622.905 → 623.614 (+0.11%) | 6 |
| 26.7.3 | large | AVIF | 10/10 | 0 | 235.916 → 236.614 (+0.30%) | 4 |
| 26.7.3 | large | JXL | 10/10 | 0 | 190.524 → 175.182 (-8.05%) | 5 |
| 26.7.3 | large | ALL | 58/60 | 0 | 98.226 → 96.129 (-2.13%) | 30 |
| 26.7.3 | original | JPEG | 100/100 | 0 | 3.719 → 3.708 (-0.31%) | 51 |
| 26.7.3 | original | PNG | 100/100 | 0 | 1.935 → 1.911 (-1.23%) | 57 |
| 26.7.3 | original | WEBP | 100/100 | 0 | 4.555 → 4.201 (-7.78%) | 64 |
| 26.7.3 | original | ALL | 300/300 | 0 | 3.201 → 3.099 (-3.16%) | 172 |

### CPV-2 timing controls

| Host | GIF 800 × 600, ms | GIF 256 px, ms | PNG 256 px, ms | HEIC 256 px, ms | AVIF 256 px, ms | JPEG XL 256 px, ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 1.943 → 1.945 (+0.10%) | 0.211 → 0.188 (-10.90%) | 53.020 → 53.000 (-0.04%) | 115.574 → 117.572 (+1.73%) | 199.656 → 200.612 (+0.48%) | 31.196 → 30.752 (-1.42%) |
| Windows ARM64 | 0.933 → 0.866 (-7.24%) | 0.186 → 0.194 (+4.25%) | 51.342 → 50.709 (-1.23%) | 77.850 → 77.402 (-0.58%) | 117.428 → 115.266 (-1.84%) | 15.715 → 15.772 (+0.36%) |
| macOS 15 arm64 | 1.133 → 1.186 (+4.70%) | 0.104 → 0.110 (+6.09%) | 35.409 → 37.956 (+7.19%) | 82.956 → 82.466 (-0.59%) | 107.861 → 115.274 (+6.87%) | 26.918 → 22.826 (-15.20%) |
| macOS 26 arm64 | 0.735 → 0.784 (+6.62%) | 0.098 → 0.098 (+0.11%) | 31.761 → 31.507 (-0.80%) | 51.845 → 51.803 (-0.08%) | 79.678 → 82.268 (+3.25%) | 15.547 → 15.234 (-2.02%) |

### Real animations

The [selector](../tools/stage77_motion.py) samples 24 GIF, 24 animated WebP and 24 APNG files across the retained test sets. The [native probe](../tools/stage77_motion.cpp) alternated reference and candidate, using eight pairs per input. It checked the decoded outputs and frame counts. Entries below are geometric means of per-file medians. The [individual results](stage83-real-motion.json) include all 72 file hashes and timings per host.

| Host and input | Frames | Thumbnail, ms | First frame, ms | Loop, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 GIF | 1233 | 0.556 → 0.546 (-1.93%) | 5.312 → 5.310 (-0.04%) | 11.446 → 11.078 (-3.21%) |
| Windows AMD64 WEBP | 1267 | 7.020 → 6.960 (-0.86%) | 20.556 → 20.723 (+0.81%) | 88.564 → 89.378 (+0.92%) |
| Windows AMD64 APNG | 1692 | 0.844 → 0.868 (+2.93%) | 49.447 → 49.148 (-0.60%) | 50.513 → 50.207 (-0.60%) |
| Windows AMD64 ALL | 4192 | 1.488 → 1.488 (+0.02%) | 17.543 → 17.553 (+0.05%) | 37.134 → 36.770 (-0.98%) |
| Windows ARM64 GIF | 1233 | 0.499 → 0.506 (+1.39%) | 2.957 → 2.964 (+0.23%) | 5.435 → 5.471 (+0.68%) |
| Windows ARM64 WEBP | 1267 | 5.025 → 5.053 (+0.55%) | 12.813 → 12.865 (+0.40%) | 46.685 → 46.783 (+0.21%) |
| Windows ARM64 APNG | 1692 | 0.855 → 0.850 (-0.58%) | 42.672 → 42.389 (-0.66%) | 43.567 → 43.285 (-0.65%) |
| Windows ARM64 ALL | 4192 | 1.290 → 1.296 (+0.45%) | 11.737 → 11.736 (-0.01%) | 22.276 → 22.293 (+0.08%) |
| macOS 15 GIF | 1233 | 0.275 → 0.271 (-1.61%) | 1.740 → 1.744 (+0.21%) | 5.054 → 5.100 (+0.91%) |
| macOS 15 WEBP | 1267 | 3.368 → 3.437 (+2.06%) | 11.701 → 11.759 (+0.50%) | 54.668 → 55.535 (+1.59%) |
| macOS 15 APNG | 1692 | 0.674 → 0.713 (+5.91%) | 43.627 → 43.929 (+0.69%) | 44.203 → 44.522 (+0.72%) |
| macOS 15 ALL | 4192 | 0.855 → 0.872 (+2.07%) | 9.613 → 9.658 (+0.47%) | 23.030 → 23.276 (+1.07%) |
| macOS 26 GIF | 1233 | 0.205 → 0.204 (-0.25%) | 0.953 → 0.956 (+0.31%) | 3.748 → 3.756 (+0.22%) |
| macOS 26 WEBP | 1267 | 2.292 → 2.284 (-0.34%) | 7.910 → 7.884 (-0.33%) | 33.408 → 33.265 (-0.43%) |
| macOS 26 APNG | 1692 | 0.574 → 0.574 (+0.00%) | 37.704 → 37.719 (+0.04%) | 38.179 → 38.193 (+0.04%) |
| macOS 26 ALL | 4192 | 0.646 → 0.644 (-0.20%) | 6.576 → 6.576 (+0.01%) | 16.846 → 16.836 (-0.06%) |

### Alternating in-memory controls

The [timing worker](../tools/stage70_interleave.cpp) ran 32 pairs per case. It checks the input and output outside the timer. Windows used three animated formats. Apple silicon also repeated ten thumbnail and three photo inputs. See [Windows pairs](stage83-interleave.json) and [Apple pairs](stage83-applepairs.json).

| Host and input | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| Windows AMD64 GIF | 1.843 → 1.837 (-0.28%) | 2.109 → 2.065 (-2.07%) | 19 |
| Windows AMD64 WebP | 8.055 → 8.125 (+0.88%) | 10.414 → 10.416 (+0.03%) | 8 |
| Windows AMD64 APNG | 21.457 → 21.549 (+0.43%) | 23.414 → 27.304 (+16.61%) | 8 |
| Windows ARM64 GIF | 1.699 → 1.689 (-0.62%) | 2.328 → 1.885 (-19.00%) | 18 |
| Windows ARM64 WebP | 7.090 → 7.021 (-0.97%) | 9.994 → 9.946 (-0.48%) | 19 |
| Windows ARM64 APNG | 31.409 → 31.040 (-1.17%) | 44.673 → 44.025 (-1.45%) | 16 |

| Host and task | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| macOS 15 GIF animation | 1.410 → 1.569 (+11.23%) | 2.251 → 2.072 (-7.96%) | 17 |
| macOS 15 Animated WebP animation | 8.019 → 8.339 (+4.00%) | 9.724 → 10.039 (+3.24%) | 13 |
| macOS 15 APNG animation | 25.907 → 25.716 (-0.74%) | 34.139 → 33.376 (-2.23%) | 21 |
| macOS 15 JPEG XL thumbnail | 21.237 → 21.533 (+1.39%) | 25.669 → 25.511 (-0.61%) | 15 |
| macOS 15 all animation cases | 6.642 → 6.955 (+4.71%) | — | — |
| macOS 15 all photo cases | 48.873 → 49.135 (+0.54%) | — | — |
| macOS 15 all thumbnail cases | 11.756 → 11.936 (+1.54%) | — | — |
| macOS 26 GIF animation | 0.831 → 0.831 (+0.01%) | 0.875 → 1.017 (+16.20%) | 19 |
| macOS 26 Animated WebP animation | 3.024 → 3.001 (-0.77%) | 3.567 → 3.452 (-3.23%) | 23 |
| macOS 26 APNG animation | 14.098 → 14.102 (+0.03%) | 14.347 → 14.324 (-0.16%) | 13 |
| macOS 26 JPEG XL thumbnail | 13.895 → 14.124 (+1.65%) | 21.301 → 20.868 (-2.03%) | 4 |
| macOS 26 all animation cases | 3.284 → 3.276 (-0.24%) | — | — |
| macOS 26 all photo cases | 33.325 → 33.540 (+0.64%) | — | — |
| macOS 26 all thumbnail cases | 8.504 → 8.520 (+0.19%) | — | — |

### Isolated first request

The [fresh-process test](../tools/stage78_first.py) made one 256 px request in each new [native worker](../tools/stage78_first.cpp). Timing begins inside the process before opening the file. It excludes executable launch, Finder scheduling and display. Each version ran eight times per file in balanced order. The result includes file access and decoding, with no previous thumbnails in the process. The operating system may have cached file bytes. The two versions agreed on the dimensions, alpha and pixel digest of every pair. The [same test](../tools/stage78_first.py) compared eight cached sizes with fresh stream decodes byte for byte. See the [per-file measurements](stage83-first.json).

The figures use the geometric mean of per-file medians. The 95th percentile pools all observations in each row. This set contains HEIC, JPEG XL, animated WebP and APNG.

| System and input | Files | First request, ms | p95, ms | Faster file medians |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 HEIC | 8 | 57.531 → 59.483 (+3.39%) | 1024.486 → 1083.857 (+5.80%) | 1 |
| macOS 15 JXL | 8 | 169.156 → 155.541 (-8.05%) | 492.581 → 515.777 (+4.71%) | 6 |
| macOS 15 WEBP | 12 | 2.484 → 2.475 (-0.35%) | 7.281 → 5.393 (-25.94%) | 6 |
| macOS 15 APNG | 12 | 0.851 → 0.822 (-3.50%) | 1.527 → 1.530 (+0.24%) | 6 |
| macOS 15 ALL | 40 | 7.856 → 7.686 (-2.16%) | 538.415 → 524.817 (-2.53%) | 19 |
| macOS 26 HEIC | 8 | 52.399 → 52.596 (+0.38%) | 794.518 → 796.865 (+0.30%) | 2 |
| macOS 26 JXL | 8 | 142.846 → 127.860 (-10.49%) | 434.201 → 333.961 (-23.09%) | 7 |
| macOS 26 WEBP | 12 | 1.875 → 1.884 (+0.51%) | 3.924 → 3.983 (+1.50%) | 6 |
| macOS 26 APNG | 12 | 0.705 → 0.706 (+0.05%) | 0.862 → 1.362 (+58.09%) | 6 |
| macOS 26 ALL | 40 | 6.475 → 6.348 (-1.95%) | 451.145 → 437.688 (-2.98%) | 21 |

## Apple file provider and viewer on original files

The [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510433) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510424) jobs launched a fresh native helper for each input, build and trial in balanced order. The [probe](../tools/stage76_mac.cpp) calls the same file provider as the Quick Look extension. It times 256 px, an immediate repeat, then 96, 128, 512 and 1,024 px. File reads are included. The operating system file cache was not flushed. Finder, extension start-up and physical scanout are outside these numbers. Each animation then goes through the viewer with native row packing. Timing includes preparing and advancing one entire loop, excluding scheduled sleeps and verification. All six thumbnails and every displayed frame and delay contribute to the digest.

The [input selector](../tools/stage76_mac.py) checks lengths and SHA-256 on the 40 public inputs. The table uses geometric means of four-trial per-file medians in ms. The p95 column pools all first requests in the row. Peak resident memory in MiB covers the entire process for that file. [Per-file results](stage83-provider.json) include all timed sizes.

| Host | Public files | First 256 px, ms | First p95, ms | Repeat, ms | First frame, ms | Loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 8 HEIC | 58.722 → 57.161 (-2.7%) | 1054.651 → 1048.798 (-0.6%) | 24.310 → 23.230 (-4.4%) | — | — | 122.5 → 122.9 (+0.4%) |
| macOS 15 | 8 JPEG XL | 196.456 → 182.156 (-7.3%) | 528.023 → 487.647 (-7.6%) | 0.291 → 0.274 (-6.0%) | — | — | 73.5 → 73.6 (+0.1%) |
| macOS 15 | 12 WebP | 2.569 → 2.580 (+0.4%) | 4.864 → 5.325 (+9.5%) | 0.070 → 0.070 (+0.0%) | 8.196 → 8.286 (+1.1%) | 45.288 → 46.501 (+2.7%) | 25.6 → 25.6 (+0.2%) |
| macOS 15 | 12 APNG | 0.875 → 0.904 (+3.3%) | 1.596 → 1.714 (+7.4%) | 0.033 → 0.034 (+3.7%) | 44.232 → 43.932 (-0.7%) | 44.986 → 44.655 (-0.7%) | 20.6 → 20.6 (+0.1%) |
| macOS 26 | 8 HEIC | 52.718 → 53.155 (+0.8%) | 787.395 → 790.197 (+0.4%) | 21.906 → 21.924 (+0.1%) | — | — | 102.6 → 102.6 (+0.0%) |
| macOS 26 | 8 JPEG XL | 143.271 → 127.961 (-10.7%) | 412.883 → 355.297 (-13.9%) | 0.246 → 0.242 (-1.5%) | — | — | 70.8 → 70.7 (-0.1%) |
| macOS 26 | 12 WebP | 1.895 → 1.886 (-0.5%) | 3.994 → 3.983 (-0.3%) | 0.049 → 0.048 (-1.3%) | 5.462 → 5.447 (-0.3%) | 28.175 → 28.028 (-0.5%) | 23.0 → 23.1 (+0.2%) |
| macOS 26 | 12 APNG | 0.710 → 0.708 (-0.2%) | 1.347 → 0.852 (-36.8%) | 0.026 → 0.025 (-1.1%) | 37.298 → 37.297 (-0.0%) | 37.876 → 37.892 (+0.0%) | 21.4 → 21.4 (+0.0%) |

### Fixed inputs in the same file provider

The four CPV-2 inputs were generated in a separate process and used as files in the same test. A new helper was launched for each trial. Values are medians.

| Host | Input | First 256 px, ms | Immediate repeat, ms | Whole loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | HEIC | 72.855 → 80.357 (+10.3%) | 0.101 → 0.086 (-14.2%) | — | 108.3 → 97.5 (-10.0%) |
| macOS 15 | JPEG XL | 26.796 → 21.629 (-19.3%) | 0.151 → 0.151 (-0.2%) | — | 50.8 → 67.1 (+32.0%) |
| macOS 15 | WebP | 3.110 → 2.790 (-10.3%) | 1.448 → 1.442 (-0.4%) | 3.023 → 2.977 (-1.5%) | 57.4 → 57.4 (-0.0%) |
| macOS 15 | APNG | 5.233 → 5.265 (+0.6%) | 0.123 → 0.124 (+0.6%) | 19.376 → 19.116 (-1.3%) | 40.6 → 40.6 (-0.0%) |
| macOS 26 | HEIC | 55.657 → 56.032 (+0.7%) | 0.093 → 0.089 (-4.4%) | — | 57.1 → 57.1 (-0.0%) |
| macOS 26 | JPEG XL | 15.481 → 15.319 (-1.0%) | 0.141 → 0.144 (+1.9%) | — | 29.5 → 29.5 (+0.1%) |
| macOS 26 | WebP | 2.747 → 2.701 (-1.7%) | 1.707 → 1.714 (+0.4%) | 3.281 → 3.160 (-3.7%) | 58.3 → 58.2 (-0.1%) |
| macOS 26 | APNG | 4.219 → 4.166 (-1.3%) | 0.057 → 0.055 (-3.6%) | 13.334 → 13.459 (+0.9%) | 40.9 → 40.8 (-0.2%) |

### Multiple sizes from one original

| Host and format | Files | First 256 px, ms | First p95, ms | Repeat, ms | Four other sizes, ms | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 JXL | 8 | 196.456 → 182.156 (-7.28%) | 528.023 → 487.647 (-7.65%) | 0.291 → 0.274 (-6.04%) | 247.487 → 222.716 (-10.01%) | 73.515 → 73.620 (+0.14%) |
| macOS 15 HEIC | 8 | 58.722 → 57.161 (-2.66%) | 1054.651 → 1048.798 (-0.55%) | 24.310 → 23.230 (-4.44%) | 940.565 → 929.451 (-1.18%) | 122.461 → 122.920 (+0.37%) |
| macOS 15 APNG | 12 | 0.875 → 0.904 (+3.29%) | 1.596 → 1.714 (+7.35%) | 0.033 → 0.034 (+3.67%) | 0.191 → 0.187 (-1.67%) | 20.573 → 20.587 (+0.07%) |
| macOS 15 WEBP | 12 | 2.569 → 2.580 (+0.44%) | 4.864 → 5.325 (+9.48%) | 0.070 → 0.070 (+0.04%) | 0.707 → 0.703 (-0.64%) | 25.568 → 25.623 (+0.22%) |
| macOS 26 JXL | 8 | 143.271 → 127.961 (-10.69%) | 412.883 → 355.297 (-13.95%) | 0.246 → 0.242 (-1.55%) | 174.865 → 156.910 (-10.27%) | 70.774 → 70.707 (-0.09%) |
| macOS 26 HEIC | 8 | 52.718 → 53.155 (+0.83%) | 787.395 → 790.197 (+0.36%) | 21.906 → 21.924 (+0.08%) | 753.088 → 753.600 (+0.07%) | 102.584 → 102.597 (+0.01%) |
| macOS 26 APNG | 12 | 0.710 → 0.708 (-0.18%) | 1.347 → 0.852 (-36.75%) | 0.026 → 0.025 (-1.09%) | 0.159 → 0.158 (-0.10%) | 21.411 → 21.414 (+0.01%) |
| macOS 26 WEBP | 12 | 1.895 → 1.886 (-0.46%) | 3.994 → 3.983 (-0.28%) | 0.049 → 0.048 (-1.27%) | 0.535 → 0.532 (-0.60%) | 23.037 → 23.081 (+0.19%) |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.7.7 and B is 1.7.8. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage83-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510433)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 13.857 → 13.816 (-0.3%) | 13.062 → 13.666 (+4.6%) | 21.232 → 19.076 (-10.2%) | 2 |
| PNG | 32.335 → 35.150 (+8.7%) | 34.602 → 34.318 (-0.8%) | 48.986 → 42.147 (-14.0%) | 4 |
| WebP | 86.148 → 84.418 (-2.0%) | 82.927 → 82.336 (-0.7%) | 103.254 → 102.780 (-0.5%) | 4 |
| HEIC | 75.688 → 72.235 (-4.6%) | 69.580 → 71.439 (+2.7%) | 83.666 → 85.391 (+2.1%) | 4 |
| AVIF | 89.158 → 90.562 (+1.6%) | 87.558 → 90.642 (+3.5%) | 107.103 → 117.035 (+9.3%) | 1 |
| JPEG XL | 17.902 → 19.337 (+8.0%) | 17.406 → 18.782 (+7.9%) | 30.175 → 25.380 (-15.9%) | 2 |
| GIF | 0.224 → 0.271 (+21.0%) | 0.100 → 0.120 (+20.4%) | 0.193 → 0.330 (+71.5%) | 1 |
| Animated WebP | 2.171 → 2.338 (+7.7%) | 2.063 → 2.222 (+7.7%) | 3.412 → 3.919 (+14.9%) | 3 |
| APNG | 4.951 → 5.151 (+4.0%) | 4.519 → 4.601 (+1.8%) | 4.989 → 6.429 (+28.9%) | 2 |
| BMP | 3.911 → 4.239 (+8.4%) | 3.533 → 3.583 (+1.4%) | 5.859 → 5.317 (-9.2%) | 4 |
| **Geometric mean** | 11.596 → 12.179 (+5.0%) | 10.272 → 10.755 (+4.7%) | 14.950 → 15.731 (+5.2%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510424)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 12.429 → 12.366 (-0.5%) | 12.403 → 12.240 (-1.3%) | 13.410 → 13.078 (-2.5%) | 4 |
| PNG | 30.980 → 30.990 (+0.0%) | 30.850 → 30.845 (-0.0%) | 33.325 → 32.249 (-3.2%) | 4 |
| WebP | 66.272 → 66.662 (+0.6%) | 63.554 → 63.565 (+0.0%) | 67.285 → 69.125 (+2.7%) | 3 |
| HEIC | 56.359 → 56.156 (-0.4%) | 48.523 → 48.943 (+0.9%) | 50.774 → 53.095 (+4.6%) | 2 |
| AVIF | 80.432 → 78.322 (-2.6%) | 75.789 → 75.552 (-0.3%) | 79.369 → 76.308 (-3.9%) | 7 |
| JPEG XL | 14.374 → 14.416 (+0.3%) | 13.844 → 13.733 (-0.8%) | 17.663 → 14.853 (-15.9%) | 5 |
| GIF | 0.142 → 0.148 (+4.2%) | 0.097 → 0.098 (+0.8%) | 0.115 → 0.109 (-4.8%) | 4 |
| Animated WebP | 1.316 → 1.290 (-1.9%) | 1.132 → 1.142 (+0.9%) | 1.273 → 1.250 (-1.8%) | 2 |
| APNG | 3.935 → 3.950 (+0.4%) | 3.858 → 3.864 (+0.2%) | 3.948 → 4.630 (+17.3%) | 2 |
| BMP | 2.890 → 2.854 (-1.2%) | 2.780 → 2.816 (+1.3%) | 3.205 → 3.555 (+10.9%) | 1 |
| **Geometric mean** | 9.014 → 9.002 (-0.1%) | 8.247 → 8.260 (+0.2%) | 9.116 → 9.113 (-0.0%) | |

## Retained images on Apple silicon

The [surface probe](../tools/stage58_surface.cpp) opens three stills and three generated animations. For animations it keeps all 12 published pictures alive until the player has been released, then checks them. Each version ran in eight processes, alternating ABBA BAAB twice. Every process ran one warm-up and five timed iterations per input. The [individual results](stage83-held.json) separate decoding, advancing and creating Core Graphics images. Totals exclude verification and display delays. Component medians need not add up to the median total.

| System | Input | Decode, ms | Advance and publish, ms | Total median, ms | Total p95, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | JPEG | 25.471 → 28.026 (+10.03%) | — | 25.471 → 28.026 (+10.03%) | 42.367 → 47.643 (+12.45%) |
| macOS 15 | PNG | 35.224 → 35.824 (+1.70%) | — | 35.224 → 35.824 (+1.70%) | 50.208 → 52.679 (+4.92%) |
| macOS 15 | WebP | 76.532 → 77.015 (+0.63%) | — | 76.532 → 77.015 (+0.63%) | 106.449 → 91.849 (-13.72%) |
| macOS 15 | GIF | 1.384 → 1.453 (+5.02%) | 0.023 → 0.025 (+5.06%) | 1.408 → 1.478 (+4.99%) | 2.449 → 2.393 (-2.29%) |
| macOS 15 | Animated WebP | 3.474 → 3.018 (-13.12%) | 8.862 → 7.331 (-17.28%) | 12.463 → 10.460 (-16.08%) | 20.098 → 19.129 (-4.83%) |
| macOS 15 | APNG | 16.185 → 17.628 (+8.92%) | 6.900 → 7.632 (+10.61%) | 22.923 → 25.313 (+10.43%) | 38.457 → 37.806 (-1.69%) |
| macOS 26 | JPEG | 19.905 → 20.569 (+3.34%) | — | 19.905 → 20.569 (+3.34%) | 25.618 → 25.525 (-0.36%) |
| macOS 26 | PNG | 31.310 → 32.204 (+2.86%) | — | 31.310 → 32.204 (+2.86%) | 37.411 → 35.911 (-4.01%) |
| macOS 26 | WebP | 63.914 → 64.542 (+0.98%) | — | 63.914 → 64.542 (+0.98%) | 76.053 → 74.671 (-1.82%) |
| macOS 26 | GIF | 0.592 → 0.618 (+4.42%) | 0.025 → 0.027 (+6.30%) | 0.623 → 0.650 (+4.19%) | 0.894 → 0.829 (-7.25%) |
| macOS 26 | Animated WebP | 2.138 → 2.053 (-3.95%) | 3.231 → 3.204 (-0.83%) | 5.457 → 5.307 (-2.74%) | 6.706 → 6.277 (-6.40%) |
| macOS 26 | APNG | 14.285 → 13.485 (-5.60%) | 3.201 → 3.393 (+5.99%) | 17.527 → 17.413 (-0.65%) | 24.131 → 23.843 (-1.19%) |

### Sequential decoder control

The [single-playback test](../tools/stage55_motion.cpp) measured preparation plus frame advancement without the presentation queue. The median covers 36 repeats per version on each Apple host. The two versions agreed on the pixel digest. This control shows the difference between decoding one stream in a tight loop and preparing three frames ahead.

| Host | GIF, ms | WebP, ms | APNG, ms |
| --- | ---: | ---: | ---: |
| macOS 15 | 1.880 → 1.785 (-5.06%) | 4.324 → 4.056 (-6.19%) | 18.081 → 15.586 (-13.80%) |
| macOS 26 | 0.636 → 0.596 (-6.25%) | 2.484 → 2.468 (-0.66%) | 13.066 → 12.962 (-0.79%) |

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage83-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510433) | GIF | 1.599 → 1.540 (-3.7%) | 2.268 → 2.654 (+17.0%) | 0.033 → 0.032 (-0.6%) | 4 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510433) | WebP | 7.333 → 6.887 (-6.1%) | 12.171 → 9.547 (-21.6%) | 4.096 → 3.801 (-7.2%) | 6 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510433) | APNG | 21.509 → 20.412 (-5.1%) | 34.081 → 31.330 (-8.1%) | 4.360 → 4.019 (-7.8%) | 5 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510424) | GIF | 0.649 → 0.641 (-1.3%) | 0.801 → 0.810 (+1.1%) | 0.034 → 0.035 (+3.9%) | 4 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510424) | WebP | 5.234 → 4.894 (-6.5%) | 6.329 → 6.432 (+1.6%) | 2.607 → 2.693 (+3.3%) | 3 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510424) | APNG | 15.939 → 16.131 (+1.2%) | 19.760 → 19.954 (+1.0%) | 2.607 → 2.643 (+1.4%) | 4 |

## Viewer launch and focused timing

The [launch test](../tools/stage25_startup.py) opens the same generated 1920 × 1080 BMP in a fresh viewer process each time. Each job records the first launch of 1.7.7 and 1.7.8, then alternates them in five blocks of old, new, new, old. Windows measures the time to the window title containing the file name. The macOS measurement includes the full application self-test and exit. These are different operations. Compare versions only within a row. The first invocation can benefit from filesystem caching and is a single observation. [All launches](stage83-startup.json) are in milliseconds.

| Host | First, ms | Subsequent median, ms | Subsequent maximum, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 83.29 → 77.40 (-7.07%) | 77.34 → 84.87 (+9.73%) | 88.38 → 90.51 (+2.42%) |
| Windows ARM64 | 48.69 → 41.99 (-13.75%) | 38.72 → 38.71 (-0.02%) | 39.96 → 64.35 (+61.04%) |
| macOS 15 arm64 | 770.20 → 442.85 (-42.50%) | 255.45 → 227.37 (-10.99%) | 340.88 → 256.18 (-24.85%) |
| macOS 26 arm64 | 533.90 → 355.01 (-33.51%) | 258.93 → 234.90 (-9.28%) | 286.92 → 339.32 (+18.27%) |

The [focused decoder test](../tests/stage33_focus.cpp) ran twice per build. Each entry is the mean of the two process medians in milliseconds. Each workload produced one fingerprint across versions and architectures. [Inputs and fingerprints](stage83-repeat.json) accompany the table.

| Host | PNG thumbnail | HEIC thumbnail | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 53.581 → 53.431 (-0.28%) | 117.285 → 116.779 (-0.43%) | 2.181 → 2.183 (+0.11%) | 9.915 → 10.054 (+1.40%) | 25.862 → 25.434 (-1.65%) |
| Windows ARM64 | 51.154 → 51.085 (-0.14%) | 79.231 → 78.389 (-1.06%) | 1.223 → 1.218 (-0.42%) | 4.523 → 4.603 (+1.78%) | 18.623 → 18.811 (+1.01%) |
| macOS 15 arm64 | 31.119 → 32.349 (+3.95%) | 71.585 → 74.735 (+4.40%) | 0.920 → 1.469 (+59.70%) | 8.613 → 8.076 (-6.24%) | 19.109 → 21.589 (+12.98%) |
| macOS 26 arm64 | 30.909 → 32.190 (+4.15%) | 52.068 → 50.542 (-2.93%) | 0.766 → 0.669 (-12.74%) | 3.516 → 3.014 (-14.27%) | 14.152 → 14.427 (+1.94%) |

## Release checks

Release binaries were built from [the candidate](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/e7a8b8a76fd2530955435ebaad803ad44bd2bb637823c49822f4d421eb3649ae).

* The [Clang jobs on Linux x64 and ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510355) each ran 15 suites with AddressSanitizer and UndefinedBehaviorSanitizer. All 30 completed. Leak detection was disabled.
* [Windows AMD64 and ARM64, Linux x64 and ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510489), [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510433) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510424) ran 1,384 CTest invocations without failures or skips. Counts by host are Windows x64 (AMD64) 234, Windows ARM64 234, macOS 15 arm64 230, Linux x64 228, Linux ARM64 228, macOS 26 arm64 230. Linux validates the shared code. It has no release package.
* [The four animation shards](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510405), [the two full Windows checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510399) and the two Apple jobs each covered 681 GIF, 651 animated WebP and 532 APNG files. Each system checked 1,864 loops with 112,439 frames plus five thumbnail sizes, as well as the previous raster and regional checks. These sets overlap. Counts refer to separate tests.
* [Vector and animation checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510393) matched 1,443 recorded results and 111 SVGA controls.
* [The 2,736-file public regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510397) reproduced 2,422 recorded outcomes in the first pass. [The replay ledger](stage83-public-rechecks.csv) records the 314 remaining inputs, lengths, SHA-256 identifiers and mirror results. Rechecks brought the total to 2,651. The 85 missing originals were unavailable from the source and verified mirrors. They remain untested in this run. Reproduced outcomes include expected refusals.
* [Windows source kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53133510412) and the Apple jobs also compiled independently exported sources. [Installer lifecycle tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53137704041) covered installation of 1.7.7, upgrade to 1.7.8 and removal on four hosts. The Windows checks include Explorer registration. The Apple package includes the viewer and Quick Look extension. The public release contains three installers and three architecture-specific source kits only.

Windows packages are unsigned. The macOS application and Quick Look extension are ad hoc signed. The installer has no Developer ID signature or Apple notarization. The Windows ARM64 host does not measure a physical Snapdragon laptop. Apple measurements use virtual Apple silicon hosts. Manual interaction on individual devices remains outside these automated checks.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.7.8) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53138919413)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.7.7 and skipped the update from 1.7.8.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.7.8-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.8/ClassicPhotoViewer-1.7.8-Windows-ARM64-source.zip) | 1985730 | `984fc2e1b60a1798223cb67d4f8195a17d0837822f0b3cd475d0b03061e1b255` |
| [ClassicPhotoViewer-1.7.8-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.8/ClassicPhotoViewer-1.7.8-Windows-x64-AMD64-source.zip) | 1986398 | `b49d4c2e732b13b2679d1869146fb7f3e2e58ee23c1cdc47f41d6d840e085e07` |
| [ClassicPhotoViewer-1.7.8-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.8/ClassicPhotoViewer-1.7.8-macOS-Apple-silicon-arm64-source.zip) | 1841251 | `c70ec7e11bfd768315997639b01cb62f892b628604f0f1a11c0ffc7735224b72` |
| [ClassicPhotoViewer-1.7.8-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.8/ClassicPhotoViewer-1.7.8-macOS-Apple-silicon-arm64.pkg) | 6364665 | `1ee4936e8daaa3ae2bddcec34f20cfb4f937e1cb5f4b9562638dbc16bba02128` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.8/ClassicPhotoViewerSetup-arm64.exe) | 13918720 | `d58b3699bf305a1f797d833272ebea83dc461d33b8902785d78139d9371c5aff` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.8/ClassicPhotoViewerSetup.exe) | 14657536 | `f073f51722bc6ae75cbaba2909d5516bbac078a413abd581c1d510c99072e998` |
