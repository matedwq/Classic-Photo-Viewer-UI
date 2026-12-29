# Stage 63 · Classic Photo Viewer UI 1.5.8

[Download 1.5.8](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.5.8) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage63-1.5.8) · [Roadmap](ROADMAP_AFTER_1.5.0.md) · [Build instructions](RELEASE_1.5.8_README.md#build-the-self-contained-source)

Classic Photo Viewer UI 1.5.8 targets Windows x64 (AMD64), Windows ARM64 and macOS 15 or later on Apple silicon (arm64). All viewer, decoder, thumbnail and benchmark changes use original native C++23. The file registry, default CPV-2 benchmark, optional CPV-3 suite and scoring rules are unchanged.

## Results compared with 1.5.7

* For 256 px Kodak DC25 thumbnails, the decoder took 17.7% less time on Windows x64, 19.4% less on Windows ARM64, 2.6% less on macOS 15 and 18.2% less on macOS 26. The five-size comparison retained all the original image fingerprints.
* In the extended macOS 26 Quick Look measurement, the first K25 request fell from 2.106 to 1.900 ms and a repeated request from 1.934 to 0.021 ms. On macOS 15 the shorter series measured 2.112 to 1.845 ms on the first request and 1.818 to 0.022 ms on repeats.
* On macOS 26, the extended AppKit measurement recorded 18 → 0 delays over 100 ms in 1,152 transitions per build. The 99th percentile fell from 282.2 to 8.3 ms. The median rose from 0.104 to 0.121 ms. A separate short run still saw one 106 ms WebP delay. The tests measure frame delivery to AppKit on virtual Macs.
* The 3,155-file document and drawing replay retained all previous outputs. The first page or at least one thumbnail changed for 57 inputs. All 427 page visits in a separate set matched a fresh reader byte for byte.
* CPV-2 Overall changed by +1.6% on Windows AMD64 and −1.2% on Windows ARM64 in the main comparison. Across eight pairs on each Mac version it changed by −0.72% on macOS 15 and +4.45% on macOS 26. Results were mixed. The macOS 15 thumbnail and animation scores fell by 5.7% and 2.5%, and the Windows AMD64 animation score fell by 3.6%. CPV-2 scores measure decoder throughput. The AppKit probe measures frame deadlines.
* All 1,270 registered tests passed. The public comparison verified 2,647 of 2,736 recorded outcomes. The remaining 89 original RAW files were unavailable.

## What changed

### Reading documents

* **PDF and embedded fonts.** The [font reader](../src/document_font.inc) keeps a Microsoft symbol character map separate from Unicode. An unmapped byte can select a glyph in the font’s private U+F000 range. The [PDF reader](../src/document_print.inc) honours explicitly named Windows Cyrillic base encodings, glyph differences, Unicode mappings and indirect fill and stroke opacity values. A blank page in a book may contain only balanced coordinate transforms. Missing drawing resources and incomplete matrices still produce errors.
* **PostScript and EPS.** The bounded print reader recognises numeric `selectfont` sizes, explicitly named Cyrillic variants and multi-part line dashes with a phase offset. It never executes the input as a program.
* **XPS.** Nested dictionaries resolve relative to their own part within the package. The importer visits each part once, limits nesting and avoids cycles. A solid opacity mask takes both the colour alpha and the brush opacity into account.
* **DjVu.** Adjacent pages can reuse the last successfully decoded JB2 dictionary for the same source span in the same book. The reader keeps up to 8 MiB of immutable dictionary data. Local symbols remain separate and cached symbols consume the same decoding work allowance as a fresh read.
* **Zoom and navigation.** The viewer can skip offscreen image commands as well as text when refining a PDF or XPS tile. A large intervening page no longer evicts every smaller page behind it in the 64 MiB history. The Apple viewer aligns interior document tiles in backing pixels and reuses matching tiles when panning. It clips the perimeter to the visible region, keeps the old detail until the new set is ready and discards late work after a page or orientation change. Page Up and Page Down turn pages. Arrow keys and the navigation buttons switch files.

### Drawings

* **EMF and WMF.** Triangle colours use barycentric interpolation in the transformed drawing. Compound polygons use one fill rule for all their loops so holes can remain open. Standard dashed pens and Windows Cyrillic character sets are recognised.
* **DXF.** HATCH line families support dash lengths, gaps, points and a phase shift between parallel lines. Drawing units are retained through scaling and rotation.
* **Shared stroke renderer.** The renderer handles multi-part patterns, including odd arrays repeated twice. The scan converter charges the existing work budget for sorting, covered bounds and active edges. This keeps the four-by-four sample grid even for dense diagonal strokes. The regression fixture `pyemf-selectclippath1.emf` from the public corpus exposed an overestimate in that budget during development.
* **Limits.** Complex text shaping, unsupported font programs, non-solid masks, transparency groups, arbitrary PostScript programs and some CAD entities can still differ from the authoring tool. The EMF importer limits the number of gradient elements. Tiny dashes and device-dependent styles can differ from a plotter. A raster scan contains only the detail in its source pixels.

### Kodak DC25 and animation

The [K25 path](../src/kodak_dc25.inc) interpolates four neighbouring output positions with SSE2 or NEON, retaining scalar operation order and rounding. The colour fit uses exact integer patch sums. The final colour transform groups channel contributions by source value. A 256 px thumbnail still uses the sensor strip. The 80 × 60 reference cannot replace that image. The camera colour model remains approximate.

On macOS, a strict one-shot timer signals a run-loop source in common modes. The main thread checks the current monotonic deadline, playback state and prepared frames. It continues to own the display. Pausing or changing files invalidates the pending presentation. On macOS 26 a fully visible, unrotated SDR frame at 1:1 can become the contents of a layer directly. The worker can prepare a smaller presentation surface at the exact display size using the same high-quality interpolation and white sRGB background. It counts both images against the 32 MiB lookahead allowance. Resizing invalidates a mismatched surface. Magnification, rotation, HDR and fitted frames above four megapixels use the existing drawing path. No frame skipping, reduced sampling, quality preset changes or benchmark input changes were introduced.

## Camera timings

The [paired camera job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52515217077) tests the six [Kodak K25 captures](stage60-colour.json) and [26 additional RAW files](stage60-camera-inputs.jsonl). The latter cover nine formats using copies verified by size and SHA-256 against the [1.5.4 ledger](stage59-cameras.csv). This is the same 26-file set as in the 1.5.7 timing report. The measurements compare the two versions running on the same machine with the same samples. Comparing these absolute numbers with an earlier report would mix different files and hosts.

The camera probe runs A B B A B A A B on each file. Each value is the geometric mean of per-file medians, in ms. Lower values are faster. File transfer, loading the file into memory and output hashing are excluded. The thumbnail request uses a 256 px bound and precedes full display.

| System | K25 open | K25 thumbnail | Other RAW open | Other RAW thumbnail |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2.986 → 2.288 (-23.4%) | 3.928 → 3.232 (-17.7%) | 238.190 → 240.286 (+0.9%) | 16.223 → 16.515 (+1.8%) |
| Windows ARM64 | 3.200 → 2.438 (-23.8%) | 4.027 → 3.247 (-19.4%) | 165.989 → 165.949 (-0.0%) | 19.504 → 19.421 (-0.4%) |
| macOS 15 arm64 | 1.491 → 1.337 (-10.3%) | 1.965 → 1.915 (-2.6%) | 234.204 → 232.401 (-0.8%) | 17.591 → 17.575 (-0.1%) |
| macOS 26 arm64 | 1.622 → 1.287 (-20.6%) | 2.166 → 1.773 (-18.2%) | 190.540 → 191.805 (+0.7%) | 14.434 → 14.789 (+2.5%) |

All 26 sensor hashes agreed with the saved sensor buffers on all hosts. Within each comparison both versions produced the same display and thumbnail fingerprints. The six K25 captures matched the calibrated 1.5.7 reference for both versions. The [time and digest records](stage63-camera-timings.json) include the individual measurements.

The local AMD64 [camera probe](../tools/stage49_camera.cpp) repeated each of the [60 combinations](stage63-k25-bounds.csv) of six captures, five sizes and two input routes 16 times per build. All dimensions and pixel fingerprints matched the saved full-colour references. In each process the probe requests all sizes in ascending order, first from memory and then from a seekable stream. Each value is the geometric mean of six per-file medians in ms.

| Edge | Memory | Stream |
| ---: | ---: | ---: |
| 96 px | 5.542 → 3.706 (-33.1%) | 5.150 → 3.485 (-32.3%) |
| 128 px | 4.734 → 3.290 (-30.5%) | 4.800 → 3.303 (-31.2%) |
| 256 px | 5.153 → 3.453 (-33.0%) | 5.083 → 3.637 (-28.4%) |
| 512 px | 4.098 → 2.582 (-37.0%) | 4.306 → 2.597 (-39.7%) |
| 1024 px | 4.197 → 2.629 (-37.4%) | 4.166 → 2.633 (-36.8%) |

### Quick Look entry point for K25

The [native probe](../tools/stage63_k25.cpp) times the 256 px file request, including the file read and excluding process launch, Finder and checksum calculation. Each new process makes a first request and seven identical requests. Four processes per build per file ran in the order above. Each cell shows the geometric mean over six files in ms, using the median over processes and the median of seven requests within a process for repeats. A fresh process does not imply a cold disk cache. All repeats matched the initial pixels, a fresh scalar decode and the saved 256 px digest.

| System | First request | Repeat request |
| --- | ---: | ---: |
| macOS 15 arm64 | 2.1120 → 1.8446 (-12.7%) | 1.8179 → 0.0223 (-98.8%) |
| macOS 26 arm64 | 1.9912 → 2.0642 (+3.7%) | 1.8596 → 0.0264 (-98.6%) |

The first four-process macOS 26 result was slower for the first request. The [longer measurement](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52533992562) below repeats the same test on another host. It uses 16 fresh processes per file and build in four alternating blocks. The [individual results](stage63-quicklook.json) use nanoseconds.

| System | First request | Repeat request |
| --- | ---: | ---: |
| macOS 26 arm64 · 16 pairs | 2.1060 → 1.9001 (-9.8%) | 1.9340 → 0.0212 (-98.9%) |

### Extended presentation check on macOS 26

A [separate timing job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52543410947) used the same playback code and AppKit entry point on a separate macOS 26.7.3 runner (Apple M1 (Virtual)). It started 16 processes per version in four blocks of A B B A B A A B. Each process ran two loops of each animation. All 1,152 transitions per version matched the index and pixel CRC of the original check. No frame changed early. The table keeps the two measurements separate. Each format has 384 observations per build. The last column counts process pairs where the median delay was lower in 1.5.8.

| Animation | Median lateness ms | p95 ms | p99 ms | Over 5 ms | Lower medians out of 16 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF | 0.110 → 0.127 | 25.073 → 1.603 | 404.684 → 21.504 | 32 → 9 | 6 |
| Animated WebP | 0.100 → 0.120 | 2.264 → 1.072 | 69.988 → 6.436 | 12 → 5 | 5 |
| APNG | 0.103 → 0.121 | 1.943 → 1.327 | 32.239 → 9.223 | 12 → 6 | 5 |
| **Combined** | 0.104 → 0.121 | 4.175 → 1.330 | 282.207 → 8.296 | 56 → 20 | 4 |

This measures when the viewer publishes a frame to AppKit. Physical display latency is outside the measurement. The final run recorded 18 → 0 delays above 100 ms, with a maximum of 1183.58 → 87.20 ms. At the first GIF transition to frame 10, 15 → 0 presentations across the 16 processes exceeded 100 ms.

In an [earlier test](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52514759774), changing the timer alone reduced combined p95 from 8.10 to 2.61 ms, while p99 rose from 166.35 to 260.24 ms. The [AppKit profile](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52521571182) showed synchronous waits in Core Animation when reusing the window backing store. A [follow-up run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52533992562) showed that the hosted Mac was fitting an 800 × 600 GIF into a 1,000 × 594 viewport at 99%. Optimising only the 1:1 path left a stall on the first pass. The final viewer can present both native and fitted frames directly from immutable images. The [scale checks](../tools/stage63_layer.inc) compare the full-size layer with its CGImage, check every visible pixel of the fitted sample frames against the previous high-quality transform, then verify that magnification uses the original drawing path. The profile and the paired timing jobs ran on separate virtual Macs.

## Documents and drawings

The [public manifest](stage53-documents.jsonl) pins the source URLs, lengths and SHA-256 digests. Both local AMD64 builds read each source again. For every available first page and thumbnail the [native probe](../tools/stage42_replay.cpp) records the dimensions and a fingerprint of all BGRA bytes. At 96, 128, 256, 512 and 1,024 pixels the in-memory and streamed thumbnail paths must agree byte for byte. A changed output means a different size or fingerprint at one or more sizes. The [change list](stage63-document-changes.csv) records all such cases.

| Format | Files | First image 1.5.7 → 1.5.8 | All five thumbnails | Changed files | Lost outputs |
| --- | ---: | ---: | ---: | ---: | ---: |
| PDF | 2,047 | 1,892 → 1,892 | 1,892 → 1,892 | 21 | 0 |
| DjVu | 179 | 81 → 81 | 81 → 81 | 0 | 0 |
| JBIG2 | 50 | 42 → 42 | 42 → 42 | 0 | 0 |
| PS | 230 | 40 → 40 | 40 → 40 | 6 | 0 |
| EPS | 100 | 68 → 68 | 68 → 68 | 3 | 0 |
| XPS | 100 | 99 → 99 | 99 → 99 | 0 | 0 |
| DXF | 249 | 209 → 209 | 209 → 209 | 0 | 0 |
| EMF | 100 | 78 → 78 | 78 → 78 | 15 | 0 |
| WMF | 100 | 90 → 90 | 90 → 90 | 12 | 0 |
| **Total** | 3,155 | 2,599 → 2,599 | 2,599 → 2,599 | 57 | 0 |

The replay contains incomplete documents, unsupported features and format probes. 556 files still did not produce a first image. This check cannot establish visual accuracy on every page. It does not treat an unavailable result as a displayed page.

### Revisiting pages

A [second probe](../tools/stage63_pages.cpp) compared a retained book with a fresh reader for each of seven page requests at 384 px. It visited the first page, second page, first page, middle page, last page, second page and first page in that order. The 24 DjVu books with shared dictionary references, 19 PDFs with embedded font data and 18 XPS documents supplied 194 distinct page positions. All **427 requests** yielded matching dimensions and bytes. Each visit compares readers of the same version. It does not compare the pages against another viewer.

In [issue14847.pdf](https://raw.githubusercontent.com/mozilla/pdf.js/fee7cd0a70f98f3b3daed070ea6a3e16596b842d/test/pdfs/issue14847.pdf) the blank second and sixth pages contain transforms without drawing commands. The first run rejected those pages on three visits. They now render white. Missing resources and incomplete matrices are separate negative tests.

## First photo and thumbnail latency

The [independent comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52515232315) runs the [file probe](../tools/stage25_mac_io.cpp) in a fresh process per input. The probe measures the first construction of the viewer's Media object. The timer excludes process startup, UI painting and synthetic data generation. OS file caches are left intact. A separate AppKit comparison below measures launch through first display.

The four pairs run in the orders AB, BA, BA and AB, with A denoting 1.5.7. The display dimensions and CRCs match, and each complete thumbnail at each size is compared byte for byte. For thumbnails the first request is recorded separately from the median of nine repeats at 256 pixels and five repeats at the other sizes. The table sums the median time for each input and edge across the four process pairs. It also shows individual run sums for context. Lower times are better.

### macOS 15.8.3 · Apple silicon

| Operation | Inputs × edges | 1.5.7 → 1.5.8, ms | Four sums for 1.5.7 | Four sums for 1.5.8 |
|---|---:|---:|---:|---:|
| First open | 15 | 1265.686 → 1252.197 (-1.1%) | 1368.9 / 1198.5 / 1383.9 / 1295.0 | 1204.7 / 1385.0 / 1282.2 / 1196.4 |
| First thumbnail, 256 px | 10 | 405.096 → 391.940 (-3.2%) | 368.3 / 380.5 / 418.3 / 462.4 | 397.4 / 397.5 / 405.0 / 344.1 |
| Repeated thumbnail, 256 px | 10 | 11.201 → 10.648 (-4.9%) | 11.4 / 12.0 / 10.8 / 11.3 | 10.3 / 10.9 / 12.3 / 10.9 |
| First request at each size | 50 | 1926.415 → 1952.943 (+1.4%) | 1833.9 / 1938.7 / 2148.5 / 1961.0 | 1967.6 / 2000.2 / 2080.5 / 1814.1 |
| Repeated request at each size | 50 | 71.548 → 69.400 (-3.0%) | 74.0 / 73.9 / 72.9 / 67.9 | 67.4 / 67.3 / 76.1 / 74.6 |

| Input | First open, ms | First thumbnail at 256 px, ms | Repeat at 256 px, ms |
|---|---:|---:|---:|
| JPEG 12 MP baseline | 55.942 → 52.458 (-6.2%) | 22.301 → 18.167 (-18.5%) | 0.244 → 0.239 (-2.0%) |
| JPEG 24 MP progressive | 162.099 → 158.695 (-2.1%) | — | — |
| JPEG 48 MP baseline | 76.136 → 77.017 (+1.2%) | — | — |
| PNG 4 MP RGB | 5.436 → 5.787 (+6.5%) | — | — |
| PNG 12 MP RGBA | 45.091 → 38.945 (-13.6%) | 39.761 → 38.182 (-4.0%) | 0.480 → 0.449 (-6.5%) |
| WebP 4 MP lossless | 2.543 → 1.762 (-30.7%) | — | — |
| WebP 12 MP lossy | 89.941 → 87.974 (-2.2%) | 88.331 → 86.768 (-1.8%) | 0.068 → 0.058 (-15.6%) |
| HEIC 12 MP 8-bit | 76.505 → 81.053 (+5.9%) | 84.514 → 95.391 (+12.9%) | 0.017 → 0.018 (+6.5%) |
| HEIC 48 MP 10-bit | 324.307 → 338.980 (+4.5%) | — | — |
| AVIF 4 MP 8-bit | 101.511 → 90.349 (-11.0%) | 122.356 → 106.480 (-13.0%) | 0.023 → 0.052 (+127.7%) |
| AVIF 12 MP 10-bit | 205.522 → 215.686 (+4.9%) | — | — |
| JPEG XL 12 MP lossy | 34.945 → 28.339 (-18.9%) | 25.184 → 27.086 (+7.6%) | 0.037 → 0.039 (+6.5%) |
| JPEG XL 24 MP lossless | 35.712 → 31.069 (-13.0%) | — | — |
| GIF 800 x 600 | — | 1.390 → 1.425 (+2.5%) | 0.032 → 0.032 (-1.1%) |
| Animated WebP 1080p | — | 6.863 → 4.371 (-36.3%) | 2.679 → 2.653 (-1.0%) |
| APNG 1080p | — | 6.374 → 6.569 (+3.1%) | 0.627 → 0.475 (-24.2%) |
| BMP 12 MP | 11.838 → 8.913 (-24.7%) | 8.022 → 7.502 (-6.5%) | 6.994 → 6.634 (-5.1%) |
| BMP 48 MP | 38.161 → 35.169 (-7.8%) | — | — |

### macOS 26.7.3 · Apple silicon

| Operation | Inputs × edges | 1.5.7 → 1.5.8, ms | Four sums for 1.5.7 | Four sums for 1.5.8 |
|---|---:|---:|---:|---:|
| First open | 15 | 1297.507 → 1548.069 (+19.3%) | 1411.7 / 1496.8 / 1124.1 / 1257.0 | 1823.5 / 2231.6 / 1311.3 / 1271.3 |
| First thumbnail, 256 px | 10 | 372.925 → 420.105 (+12.7%) | 389.8 / 492.2 / 352.0 / 378.1 | 471.7 / 690.5 / 377.5 / 341.7 |
| Repeated thumbnail, 256 px | 10 | 10.890 → 11.944 (+9.7%) | 10.8 / 13.8 / 9.2 / 10.9 | 14.8 / 15.3 / 8.7 / 9.4 |
| First request at each size | 50 | 1777.109 → 1992.816 (+12.1%) | 1745.3 / 2191.7 / 1635.5 / 1865.1 | 2316.6 / 2794.2 / 1765.8 / 1668.9 |
| Repeated request at each size | 50 | 62.863 → 72.360 (+15.1%) | 68.8 / 71.7 / 56.5 / 67.7 | 90.1 / 96.4 / 51.2 / 57.9 |

| Input | First open, ms | First thumbnail at 256 px, ms | Repeat at 256 px, ms |
|---|---:|---:|---:|
| JPEG 12 MP baseline | 47.415 → 52.400 (+10.5%) | 19.429 → 18.967 (-2.4%) | 0.181 → 0.181 (-0.1%) |
| JPEG 24 MP progressive | 190.250 → 240.138 (+26.2%) | — | — |
| JPEG 48 MP baseline | 105.977 → 97.579 (-7.9%) | — | — |
| PNG 4 MP RGB | 5.786 → 6.588 (+13.9%) | — | — |
| PNG 12 MP RGBA | 38.515 → 55.602 (+44.4%) | 40.691 → 43.408 (+6.7%) | 0.591 → 0.328 (-44.6%) |
| WebP 4 MP lossless | 3.993 → 2.617 (-34.5%) | — | — |
| WebP 12 MP lossy | 88.540 → 86.253 (-2.6%) | 86.997 → 92.613 (+6.5%) | 0.063 → 0.066 (+4.2%) |
| HEIC 12 MP 8-bit | 70.852 → 73.677 (+4.0%) | 69.778 → 78.504 (+12.5%) | 0.020 → 0.040 (+95.5%) |
| HEIC 48 MP 10-bit | 309.090 → 344.683 (+11.5%) | — | — |
| AVIF 4 MP 8-bit | 111.959 → 101.451 (-9.4%) | 102.106 → 122.383 (+19.9%) | 0.022 → 0.053 (+138.0%) |
| AVIF 12 MP 10-bit | 201.858 → 272.073 (+34.8%) | — | — |
| JPEG XL 12 MP lossy | 26.953 → 41.136 (+52.6%) | 26.009 → 33.442 (+28.6%) | 0.040 → 0.048 (+18.0%) |
| JPEG XL 24 MP lossless | 43.555 → 50.265 (+15.4%) | — | — |
| GIF 800 x 600 | — | 1.095 → 1.730 (+58.0%) | 0.022 → 0.041 (+84.7%) |
| Animated WebP 1080p | — | 7.983 → 13.124 (+64.4%) | 2.282 → 3.098 (+35.7%) |
| APNG 1080p | — | 10.844 → 7.560 (-30.3%) | 0.352 → 0.370 (+5.1%) |
| BMP 12 MP | 12.646 → 24.192 (+91.3%) | 7.993 → 8.374 (+4.8%) | 7.315 → 7.721 (+5.6%) |
| BMP 48 MP | 40.117 → 99.413 (+147.8%) | — | — |

### Interleaved runs on the qualification hosts

The main jobs repeated the probe in both orders, alternating versions per input. The following tables apply the same sums of per-file medians as above. Arithmetic means and per-input p95 results are listed later in the report.

### macOS 15 · Apple silicon

| Operation | Inputs × edges | 1.5.7 → 1.5.8, ms | Four sums for 1.5.7 | Four sums for 1.5.8 |
|---|---:|---:|---:|---:|
| First open | 15 | 1160.946 → 1173.634 (+1.1%) | 1192.8 / 1095.8 / 1355.3 / 1113.9 | 1442.1 / 1101.6 / 1202.9 / 1164.6 |
| First thumbnail, 256 px | 10 | 330.943 → 324.966 (-1.8%) | 332.1 / 359.7 / 340.6 / 351.0 | 381.5 / 356.9 / 324.3 / 325.5 |
| Repeated thumbnail, 256 px | 10 | 10.697 → 10.855 (+1.5%) | 11.3 / 10.5 / 10.8 / 10.6 | 10.6 / 11.1 / 10.9 / 10.9 |
| First request at each size | 50 | 1780.688 → 1743.706 (-2.1%) | 1830.1 / 1832.7 / 1762.7 / 1813.2 | 1778.8 / 1803.2 / 1762.9 / 1755.6 |
| Repeated request at each size | 50 | 68.925 → 67.522 (-2.0%) | 66.8 / 73.4 / 67.3 / 72.2 | 69.1 / 69.7 / 66.6 / 69.6 |

| Input | First open, ms | First thumbnail at 256 px, ms | Repeat at 256 px, ms |
|---|---:|---:|---:|
| JPEG 12 MP baseline | 55.237 → 73.442 (+33.0%) | 19.616 → 16.317 (-16.8%) | 0.227 → 0.237 (+4.1%) |
| JPEG 24 MP progressive | 153.898 → 152.954 (-0.6%) | — | — |
| JPEG 48 MP baseline | 71.052 → 66.101 (-7.0%) | — | — |
| PNG 4 MP RGB | 20.100 → 18.648 (-7.2%) | — | — |
| PNG 12 MP RGBA | 37.272 → 37.144 (-0.3%) | 32.218 → 32.162 (-0.2%) | 0.432 → 0.439 (+1.8%) |
| WebP 4 MP lossless | 8.394 → 9.517 (+13.4%) | — | — |
| WebP 12 MP lossy | 76.648 → 76.759 (+0.1%) | 79.361 → 77.852 (-1.9%) | 0.055 → 0.055 (-0.5%) |
| HEIC 12 MP 8-bit | 81.322 → 73.094 (-10.1%) | 69.863 → 68.105 (-2.5%) | 0.017 → 0.016 (-1.4%) |
| HEIC 48 MP 10-bit | 265.971 → 282.901 (+6.4%) | — | — |
| AVIF 4 MP 8-bit | 100.663 → 83.249 (-17.3%) | 84.663 → 85.160 (+0.6%) | 0.021 → 0.020 (-2.7%) |
| AVIF 12 MP 10-bit | 188.435 → 198.903 (+5.6%) | — | — |
| JPEG XL 12 MP lossy | 28.814 → 25.081 (-13.0%) | 25.859 → 25.353 (-2.0%) | 0.037 → 0.040 (+8.4%) |
| JPEG XL 24 MP lossless | 32.323 → 31.929 (-1.2%) | — | — |
| GIF 800 x 600 | — | 1.202 → 1.225 (+1.9%) | 0.018 → 0.019 (+4.3%) |
| Animated WebP 1080p | — | 4.133 → 5.052 (+22.2%) | 2.581 → 2.618 (+1.4%) |
| APNG 1080p | — | 7.181 → 6.606 (-8.0%) | 0.481 → 0.477 (-0.9%) |
| BMP 12 MP | 9.357 → 11.212 (+19.8%) | 6.846 → 7.136 (+4.2%) | 6.828 → 6.933 (+1.5%) |
| BMP 48 MP | 31.461 → 32.698 (+3.9%) | — | — |

### macOS 26 · Apple silicon

| Operation | Inputs × edges | 1.5.7 → 1.5.8, ms | Four sums for 1.5.7 | Four sums for 1.5.8 |
|---|---:|---:|---:|---:|
| First open | 15 | 970.338 → 910.605 (-6.2%) | 1047.8 / 900.4 / 1054.7 / 917.1 | 1083.3 / 884.4 / 906.6 / 937.5 |
| First thumbnail, 256 px | 10 | 279.900 → 273.737 (-2.2%) | 291.9 / 275.7 / 284.6 / 276.2 | 329.2 / 272.3 / 274.6 / 275.1 |
| Repeated thumbnail, 256 px | 10 | 7.577 → 7.825 (+3.3%) | 7.2 / 7.3 / 8.0 / 8.1 | 8.0 / 7.2 / 7.6 / 8.3 |
| First request at each size | 50 | 1425.343 → 1412.486 (-0.9%) | 1444.9 / 1418.9 / 1431.7 / 1438.8 | 1472.5 / 1404.3 / 1419.0 / 1425.4 |
| Repeated request at each size | 50 | 45.998 → 47.662 (+3.6%) | 44.6 / 44.6 / 47.8 / 48.3 | 49.3 / 44.2 / 48.0 / 49.6 |

| Input | First open, ms | First thumbnail at 256 px, ms | Repeat at 256 px, ms |
|---|---:|---:|---:|
| JPEG 12 MP baseline | 44.053 → 38.065 (-13.6%) | 16.625 → 16.136 (-2.9%) | 0.140 → 0.130 (-7.3%) |
| JPEG 24 MP progressive | 122.201 → 120.441 (-1.4%) | — | — |
| JPEG 48 MP baseline | 54.131 → 54.422 (+0.5%) | — | — |
| PNG 4 MP RGB | 17.971 → 4.753 (-73.6%) | — | — |
| PNG 12 MP RGBA | 32.210 → 32.817 (+1.9%) | 30.352 → 29.564 (-2.6%) | 0.231 → 0.215 (-7.1%) |
| WebP 4 MP lossless | 8.442 → 1.570 (-81.4%) | — | — |
| WebP 12 MP lossy | 70.967 → 67.892 (-4.3%) | 65.803 → 66.690 (+1.3%) | 0.055 → 0.057 (+3.9%) |
| HEIC 12 MP 8-bit | 71.745 → 57.147 (-20.3%) | 53.293 → 51.215 (-3.9%) | 0.017 → 0.018 (+0.7%) |
| HEIC 48 MP 10-bit | 220.159 → 225.236 (+2.3%) | — | — |
| AVIF 4 MP 8-bit | 90.486 → 79.264 (-12.4%) | 78.290 → 77.790 (-0.6%) | 0.022 → 0.021 (-3.8%) |
| AVIF 12 MP 10-bit | 154.450 → 154.793 (+0.2%) | — | — |
| JPEG XL 12 MP lossy | 28.150 → 19.244 (-31.6%) | 17.584 → 17.959 (+2.1%) | 0.036 → 0.038 (+5.4%) |
| JPEG XL 24 MP lossless | 24.717 → 24.616 (-0.4%) | — | — |
| GIF 800 x 600 | — | 3.909 → 0.779 (-80.1%) | 0.020 → 0.018 (-9.3%) |
| Animated WebP 1080p | — | 3.680 → 3.266 (-11.2%) | 2.089 → 2.016 (-3.5%) |
| APNG 1080p | — | 5.746 → 5.527 (-3.8%) | 0.321 → 0.319 (-0.6%) |
| BMP 12 MP | 6.937 → 6.521 (-6.0%) | 4.619 → 4.811 (+4.2%) | 4.646 → 4.994 (+7.5%) |
| BMP 48 MP | 23.716 → 23.825 (+0.5%) | — | — |

## Regression coverage

### Native tests

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 215 | 0 |
| Windows ARM64 | 215 | 0 |
| macOS 15 arm64 | 211 | 0 |
| Linux x64 | 209 | 0 |
| Linux ARM64 | 209 | 0 |
| macOS 26 arm64 | 211 | 0 |
| **Total** | **1270** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

The last change to the application only affected AppKit. The AMD64 and ARM64 Windows source packages before and after that change had identical file names and contents. The [Windows and Linux jobs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52520909575), [macOS 15 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52543441641) and [macOS 26 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52543441637) used the release code. The [Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52543410854) and both Mac jobs also built independent platform exports. Tests covered HEIF sequences, AV1 reference and alpha handling, app launch, shell integration, thumbnails, native package contents and architecture. Release packages are unsigned. Apple binaries use ad hoc signatures without Apple notarization. Gatekeeper and Finder extension activation depend on the local Mac.

### Public and retained inputs

The separate camera, file, HDR and decoding measurements use the same relevant code as the release. The AppKit clock checks include the final presentation change. These sets overlap. Matching a previous result includes known rejections and explicitly identified previews, composites or partial images. Counts from different sets should not be added together.

* The [public replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52518319522) flagged 366 files for local follow-up. Of [2,736 distinct entries](../tests/compatibility_corpus.jsonl), 2,370 matched on GitHub Actions. The RAW server was unavailable for 257 entries. Another 57 transfers failed and 52 responses had the wrong size. Local copies and alternate sources with the recorded byte lengths and SHA-256 digests reproduced 277 more outcomes. **2,647 of 2,736** entries were verified. The [follow-up ledger](stage63-public-rechecks.csv) includes the remaining 89 unavailable originals from raw.pixls.us. They are the same 57 DNG, 16 CR3, four NEF, three ORF, three RW2, two ARW, two RAF, one CR2 and one PEF entries that could not be checked in 1.5.7. They are excluded from the verified count.

* The [vector and motion replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52518319685) checks 1,443 [inputs](stage51-vectors.jsonl). Two W3C SVGs that used to be rejected now render six-part and four-part dash patterns. Their previous rejections remain in the original manifest. The [supplementary fingerprints](stage63-vector-changes.json) cover both full images and all five thumbnails.
* The [2,653 raster files](stage58-holdout.jsonl) reproduced the [earlier outcomes](stage58-outcomes.tsv), including 16 partial displays and 76 known rejections.
* The [playback comparison](../tools/stage48_playback.cpp) checked 112,439 frames across 681 GIF, 651 animated WebP and 532 APNG inputs from the [first](stage48-motion.jsonl), [additional](stage48-additional.jsonl) and [later](stage55-motion.jsonl) manifests. It compared pixels, frame timing, order and the loop boundary against serial playback. The 1,864 files also went through the thumbnail replay.
* The [79 AVIF and 27 JPEG XL files](stage47-public.jsonl) matched 1.5.7 at six sizes. A further 187 HEIC and 100 JPEG XL comparisons retained six and nine full-image rejections respectively. The latter set also passed a scalar check. The sequence tests covered nine AVIF, eight animated JPEG XL and two progressive stills. At 4×, 8× and 16×, 131 [zoom checks](../tools/stage57_zoom.cpp) matched adjacent tiles with a single request. Two known AVIF grid rejections remained.
* All [106 ND2 comparisons](stage54-nd2.jsonl) and 1,193 scientific, medical and texture outcomes matched, including 1,013 displayed images and 1,012 first-size thumbnails.

* The [HDR comparison](../tools/stage61_reference.cpp) replayed 63 JPEG XT inputs and three gain-map JPEGs. The eight HDR results retained the linear float fingerprints and checked display headroom values from 1.5.7.

### Additional cross-platform checks

The [HDR and SVGA job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52515232350) used four processes in ABBA order for each gain-map pair. The checks compare old and new pixel fingerprints on the same architecture. In the [SVGA set](stage61-svga-all.jsonl), all 111 animations produced visible thumbnails and their four-frame fingerprints agreed on the four Windows and Apple hosts.

| System | RGB map 1∶1, ms | RGB map 1∶4, ms | SVGA 192 px median / p95, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 33.836 → 33.179 (-1.9%) | 95.175 → 95.285 (+0.1%) | 5.56 / 112.87 |
| Windows ARM64 | 21.637 → 21.739 (+0.5%) | 55.584 → 54.573 (-1.8%) | 4.68 / 55.50 |
| macOS 15 arm64 | 15.889 → 15.354 (-3.4%) | 60.607 → 53.085 (-12.4%) | 4.21 / 38.93 |
| macOS 26 arm64 | 13.485 → 19.694 (+46.0%) | 51.517 → 56.355 (+9.4%) | 3.75 / 39.52 |

The [animation check](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52515232325) compares 12-frame generated sequences. Values are median times in milliseconds, including preparation and playback. For each probe and build there are 34 trials across two processes in ABBA order. Frame fingerprints were equal between versions on each host. Hosted workloads can vary between jobs.

| Host | Path | GIF | WebP | APNG |
|---|---|---:|---:|---:|
| Windows x64 (AMD64) | Viewer | 2.370 → 2.388 (+0.8%) | 15.217 → 15.215 (-0.0%) | 30.514 → 30.429 (-0.3%) |
| Windows x64 (AMD64) | Eager decode | 2.332 → 2.441 (+4.7%) | 8.866 → 8.987 (+1.4%) | 25.387 → 25.668 (+1.1%) |
| Windows ARM64 | Viewer | 2.064 → 1.932 (-6.4%) | 9.785 → 9.711 (-0.8%) | 34.305 → 27.659 (-19.4%) |
| Windows ARM64 | Eager decode | 1.898 → 1.988 (+4.7%) | 5.687 → 6.144 (+8.0%) | 27.025 → 25.123 (-7.0%) |
| macOS 15 arm64 | Viewer | 1.295 → 1.264 (-2.4%) | 8.779 → 8.070 (-8.1%) | 23.068 → 22.366 (-3.0%) |
| macOS 15 arm64 | Eager decode | 1.478 → 1.341 (-9.3%) | 8.543 → 9.428 (+10.4%) | 22.853 → 23.387 (+2.3%) |
| macOS 26 arm64 | Viewer | 1.348 → 0.762 (-43.4%) | 5.391 → 4.523 (-16.1%) | 20.291 → 16.108 (-20.6%) |
| macOS 26 arm64 | Eager decode | 0.989 → 0.873 (-11.7%) | 4.567 → 3.699 (-19.0%) | 18.994 → 15.175 (-20.1%) |

## Performance across platforms

Each job ran both versions on the same host. Higher scores and rates are better. Lower times and memory usage are better. A small change on a hosted runner may reverse on another run. Presentation measurements describe the hosted window server. They cannot establish physical display latency.

### CPV-2 Standard

The reference is 1.5.7. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.5.8. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V74 80-Core Processor | 23399.97 → 23949.91 (+2.4%) | 28394.47 → 28608.83 (+0.8%) | 155798.32 → 150188.39 (-3.6%) | 28835.76 → 29292.45 (+1.6%) | 538.26 → 538.36 (+0.0%) |
| Windows ARM64 | Cobalt 100 | 27101.82 → 26783.14 (-1.2%) | 29164.35 → 28489.87 (-2.3%) | 179347.52 → 179282.20 (-0.0%) | 32980.07 → 32590.90 (-1.2%) | 543.74 → 541.05 (-0.5%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 32366.73 → 33126.05 (+2.3%) | 39170.20 → 37635.95 (-3.9%) | 163280.67 → 152021.82 (-6.9%) | 38782.08 → 38981.05 (+0.5%) | 814.42 → 813.42 (-0.1%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 52503.56 → 54958.20 (+4.7%) | 57269.14 → 57410.30 (+0.2%) | 304007.97 → 304648.51 (+0.2%) | 63094.25 → 65384.36 (+3.6%) | 900.66 → 902.42 (+0.2%) |

### Variation in CPV-2 animation scores

These are all individual scores, rounded to the nearest point. The first group ran in the order 1.5.7, 1.5.8, 1.5.8, 1.5.7. Mac hosts also ran a second group with the order reversed. Each column lists a version’s runs in chronological order. Neither the fastest nor the slowest run was discarded.

| Host | 1.5.7 | 1.5.8 |
| --- | ---: | ---: |
| Windows AMD64 | 150,073, 161,523 | 151,475, 148,902 |
| Windows ARM64 | 179,593, 179,102 | 179,890, 178,674 |
| macOS 15 | 150,475, 159,574, 160,799, 182,275 | 178,136, 154,881, 150,259, 124,812 |
| macOS 26 | 328,006, 232,502, 323,736, 331,788 | 318,731, 220,992, 345,387, 333,484 |

### Extra CPV-2 comparison on macOS 15

A [second job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52515232358) ran the same tests with four more pairs on a separate macOS 15 host. Each set used the order A B B A B A A B, with A denoting 1.5.7. The last row gives the arithmetic means of all eight scores per version. These measurements are from virtual machines. The timing of physical displays is outside this test.

| Set | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| First job | 32,367 → 33,126 (+2.35%) | 39,170 → 37,636 (-3.92%) | 163,281 → 152,022 (-6.90%) | 38,782 → 38,981 (+0.51%) |
| Second job | 32,524 → 32,024 (-1.54%) | 39,316 → 36,405 (-7.40%) | 175,711 → 178,628 (+1.66%) | 39,211 → 38,451 (-1.94%) |
| All pairs | 32,446 → 32,575 (+0.40%) | 39,243 → 37,020 (-5.66%) | 169,496 → 165,325 (-2.46%) | 38,996 → 38,716 (-0.72%) |

### Extra CPV-2 comparison on macOS 26

A [second job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52515232378) ran the same tests with four more pairs on a separate macOS 26 host. Each set used the order A B B A B A A B, with A denoting 1.5.7. The last row gives the arithmetic means of all eight scores per version. These measurements are from virtual machines. The timing of physical displays is outside this test.

| Set | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| First job | 52,504 → 54,958 (+4.68%) | 57,269 → 57,410 (+0.25%) | 304,008 → 304,649 (+0.21%) | 63,094 → 65,384 (+3.63%) |
| Second job | 36,868 → 38,901 (+5.51%) | 40,244 → 40,927 (+1.70%) | 210,354 → 230,515 (+9.58%) | 44,225 → 46,709 (+5.62%) |
| All pairs | 44,686 → 46,930 (+5.02%) | 48,757 → 49,169 (+0.85%) | 257,181 → 267,582 (+4.04%) | 53,659 → 56,047 (+4.45%) |

## Animation presentation on Apple silicon

The [AppKit check](../tools/stage55_clock.cpp) records each assignment of the front image in an instrumented build. The probe reads the index carried by the published surface since the worker can already be ahead of it. Pixel readback and checksums run after timing. It holds playback paused, then records when the front image changes relative to its scheduled deadline over two full loops. Both versions run twice each in A B B A order on each OS. Each row covers 48 transitions per version. The checks reject early transitions, missing frames, a changed frame while paused or mismatched frame CRCs across builds or loops. These are application publication times on hosted Macs. Physical panel scanout, refresh cadence and power use are outside this measurement. Lower is better.

| Host | Animation | Median lateness ms | p95 ms | Over 5 ms |
| --- | --- | ---: | ---: | ---: |
| macOS 15 | GIF | 0.218 → 0.475 (+117.7%) | 1.549 → 1.992 (+28.6%) | 0 → 1 |
| macOS 15 | WebP | 0.466 → 0.432 (-7.4%) | 2.167 → 1.747 (-19.4%) | 0 → 0 |
| macOS 15 | APNG | 0.752 → 0.318 (-57.8%) | 1.995 → 1.438 (-27.9%) | 0 → 0 |
| macOS 15 | **Combined** | 0.466 → 0.447 (-4.2%) | 1.976 → 1.664 (-15.8%) | 0 → 1 |
| macOS 26 | GIF | 0.620 → 0.392 (-36.9%) | 2.385 → 2.063 (-13.5%) | 2 → 0 |
| macOS 26 | WebP | 0.206 → 0.426 (+106.6%) | 1.899 → 2.177 (+14.6%) | 0 → 1 |
| macOS 26 | APNG | 0.457 → 0.369 (-19.3%) | 1.689 → 1.252 (-25.8%) | 0 → 0 |
| macOS 26 | **Combined** | 0.375 → 0.391 (+4.3%) | 1.899 → 2.063 (+8.6%) | 2 → 1 |

### Preparation and memory

The [split measurement](../tools/stage55_motion.cpp) uses the same three 12-frame CPV-2 sequences in native C++. Each version runs in four processes with nine measurements per sequence per process. The table compares the 1.5.7 and 1.5.8 viewer paths, including compact-frame expansion. Prepare includes the player and the first image. Active time sums preparation and the next eleven advances inside each run, with no waiting, drawing or hashing on the clock. RSS is the median resident size sampled with the player alive after the last frame. It includes allocator state from earlier sequences. CPV-2 timing in the separate table uses the public decoders and the unchanged benchmark rules. Both paths must match every recorded image digest. Expanding compact rows shifts some work to later frames on the worker queue. Percentage changes are omitted for baselines below 0.01 ms.

| Host | Sequence | Prepare ms | Eleven advances ms | Active median ms | Active p95 ms | RSS MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | GIF | 0.601 → 0.463 (-22.9%) | 0.555 → 0.519 (-6.4%) | 1.226 → 0.973 (-20.7%) | 3.495 → 2.529 (-27.6%) | 15.812 → 18.609 (+17.7%) |
| macOS 15 | WebP | 6.102 → 5.238 (-14.2%) | 2.197 → 1.917 (-12.8%) | 8.810 → 7.174 (-18.6%) | 13.475 → 10.371 (-23.0%) | 94.578 → 93.430 (-1.2%) |
| macOS 15 | APNG | 18.918 → 15.901 (-15.9%) | 2.105 → 1.945 (-7.6%) | 20.984 → 18.349 (-12.6%) | 30.888 → 33.884 (+9.7%) | 146.703 → 138.703 (-5.5%) |
| macOS 26 | GIF | 0.465 → 0.534 (+14.8%) | 0.366 → 0.390 (+6.6%) | 0.832 → 0.923 (+10.9%) | 2.441 → 2.612 (+7.0%) | 11.078 → 11.031 (-0.4%) |
| macOS 26 | WebP | 4.066 → 4.234 (+4.1%) | 1.639 → 1.408 (-14.1%) | 5.594 → 5.680 (+1.5%) | 13.763 → 7.766 (-43.6%) | 74.711 → 75.742 (+1.4%) |
| macOS 26 | APNG | 17.811 → 19.055 (+7.0%) | 1.427 → 1.656 (+16.1%) | 19.322 → 20.644 (+6.8%) | 31.737 → 70.421 (+121.9%) | 109.500 → 109.094 (-0.4%) |

## Paired frame handoff on macOS 26

The [macOS 26.7.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52543441637) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 32.025 → 31.919 (-0.3%) | 51.642 → 52.946 (+2.5%) | 3 |
| PNG 12 MP | 34.486 → 31.153 (-9.7%) | 46.979 → 37.011 (-21.2%) | 7 |
| WebP 12 MP | 70.320 → 63.996 (-9.0%) | 79.388 → 76.559 (-3.6%) | 7 |
| GIF | 1.681 → 1.426 (-15.2%) | 2.836 → 2.888 (+1.8%) | 4 |
| Animated WebP | 7.409 → 6.290 (-15.1%) | 11.849 → 9.959 (-16.0%) | 6 |
| APNG | 19.663 → 20.772 (+5.6%) | 28.531 → 31.070 (+8.9%) | 3 |
| GIF decoder | 0.883 → 0.766 (-13.2%) | 1.309 → 2.109 (+61.1%) | 5 |
| WebP animation decoder | 3.761 → 3.342 (-11.1%) | 6.885 → 6.292 (-8.6%) | 5 |
| APNG decoder | 17.154 → 17.009 (-0.8%) | 26.063 → 25.989 (-0.3%) | 3 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 0.474 → 0.372 (-21.5%) | 1.100 → 1.028 (-6.6%) | 0.027 → 0.022 (-16.3%) |
| Animated WebP | 3.560 → 2.747 (-22.9%) | 0.002 → 0.002 (-0.0%) | 3.748 → 3.523 (-6.0%) |
| APNG | 16.040 → 16.600 (+3.5%) | 0.002 → 0.002 (-6.6%) | 3.667 → 3.868 (+5.5%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.5.7 → 1.5.8 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 58.96 → 62.25 | 59.76 → 60.64 | 67.44 → 64.70 |
| Windows ARM64 | 70.93 → 58.85 | 56.30 → 56.05 | 65.39 → 59.32 |
| macOS 15 arm64 | 619.70 → 410.96 | 206.54 → 179.41 | 299.05 → 274.93 |
| macOS 26 arm64 | 752.61 → 473.90 | 332.44 → 269.01 | 621.32 → 457.45 |

The native 1.5.8 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.89 | 7.92 | 7.92 | 943.326 |
| Windows ARM64 | 9.39 | 9.44 | 9.44 | 619.513 |
| macOS 15 arm64 | 8.27 | 9.88 | 9.88 | 399.953 |
| macOS 26 arm64 | 6.31 | 6.31 | 6.31 | 312.969 |

## Binary sizes

KiB, 1.5.7 → 1.5.8. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism. The size comparison uses the 1.5.7 package from macOS 15 and the 1.5.8 package from macOS 15. Each startup comparison uses the same host and toolchain for both versions.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7116.5 → 7129.5 | 4990.5 → 5003.5 | 13586.0 → 13612.0 | 462.0 → 462.0 |
| Windows ARM64 | 6798.5 → 6813.0 | 4655.0 → 4670.0 | 12919.5 → 12949.0 | 462.0 → 462.0 |
| macOS 15 arm64 | 6204.9 → 6230.2 | 5520.5 → 5542.7 | 5935.5 → 5962.7 | — |

## Time to first display

The [test entry point](../tools/stage52_paint.cpp) calls the original AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The test uses a disposable checkout. The release contains no timing entry point. The command-line test supplies a file at process entry. The deferred test supplies the name through a test environment variable and requests the file immediately after AppKit finishes launching. Earlier tests which passed the file on the command line could let AppKit request it ahead of the test callback. This version checks that there has been no earlier request. Compare versions within this run. It reports both the total time and the portion after the request. The ready-window test pumps the event loop for 350 ms before requesting the first file. For each scenario and input, eight fresh processes run in a balanced order. Each cell gives the median of four times in ms per version. Timing starts inside the C++ entry point and ends when the AppKit display call returns. The filesystem cache stays enabled. This excludes earlier loader work and physical monitor latency.

The summary is the geometric mean of 15 per-file medians. A separate pooled p95 uses the nearest rank across the 60 individual times per build and scenario. The additional GIF row covers its first frame and stays outside both aggregates. Lower times are better.

### macOS 15 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52543441641)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 202.58 → 175.91 (-13.16%) | 210.44 → 190.74 (-9.36%) | 56.70 → 62.97 (+11.05%) | 61.71 → 67.61 (+9.55%) |
| JPEG 24 MP progressive | 250.09 → 228.96 (-8.45%) | 300.39 → 294.22 (-2.05%) | 163.47 → 179.15 (+9.59%) | 164.62 → 159.33 (-3.21%) |
| JPEG 48 MP baseline | 197.82 → 181.75 (-8.12%) | 228.79 → 194.28 (-15.09%) | 77.47 → 79.17 (+2.20%) | 73.46 → 75.53 (+2.82%) |
| PNG 4 MP RGB | 187.96 → 159.48 (-15.15%) | 174.50 → 150.32 (-13.86%) | 38.05 → 40.19 (+5.61%) | 13.91 → 20.90 (+50.27%) |
| PNG 12 MP RGBA | 184.46 → 171.76 (-6.88%) | 193.08 → 170.88 (-11.50%) | 54.96 → 54.62 (-0.62%) | 84.08 → 80.00 (-4.85%) |
| WebP 4 MP lossless | 183.00 → 160.25 (-12.43%) | 172.25 → 153.78 (-10.73%) | 44.21 → 43.15 (-2.40%) | 8.09 → 10.62 (+31.27%) |
| WebP 12 MP lossy | 171.02 → 171.79 (+0.45%) | 242.12 → 225.33 (-6.94%) | 95.28 → 98.07 (+2.93%) | 116.21 → 114.08 (-1.83%) |
| HEIC 12 MP 8-bit | 144.68 → 129.47 (-10.52%) | 224.25 → 195.16 (-12.97%) | 83.98 → 86.90 (+3.49%) | 81.23 → 88.18 (+8.55%) |
| HEIC 48 MP 10-bit | 452.00 → 413.96 (-8.42%) | 503.33 → 447.23 (-11.15%) | 347.50 → 328.74 (-5.40%) | 325.05 → 317.84 (-2.22%) |
| AVIF 4 MP 8-bit | 188.59 → 172.96 (-8.29%) | 203.20 → 190.01 (-6.49%) | 94.42 → 96.18 (+1.86%) | 118.28 → 124.54 (+5.29%) |
| AVIF 12 MP 10-bit | 300.33 → 266.02 (-11.43%) | 344.90 → 345.06 (+0.05%) | 211.51 → 226.90 (+7.28%) | 273.96 → 263.98 (-3.64%) |
| JPEG XL 12 MP lossy | 220.67 → 224.28 (+1.63%) | 192.53 → 171.74 (-10.80%) | 45.09 → 47.99 (+6.42%) | 54.12 → 55.68 (+2.88%) |
| JPEG XL 24 MP lossless | 207.31 → 179.08 (-13.61%) | 201.46 → 175.47 (-12.90%) | 57.75 → 61.01 (+5.65%) | 60.31 → 53.34 (-11.55%) |
| GIF 800 x 600 | 178.14 → 156.70 (-12.03%) | 182.33 → 153.90 (-15.59%) | 37.79 → 39.77 (+5.25%) | 7.25 → 7.22 (-0.49%) |
| BMP 12 MP | 201.64 → 168.78 (-16.30%) | 183.12 → 159.56 (-12.87%) | 45.40 → 42.87 (-5.59%) | 24.01 → 17.89 (-25.50%) |
| BMP 48 MP | 202.05 → 172.80 (-14.47%) | 195.32 → 166.75 (-14.63%) | 53.13 → 49.12 (-7.55%) | 48.86 → 47.55 (-2.67%) |
| **Geometric mean** | 211.36 → 190.62 (-9.81%) | 227.28 → 204.13 (-10.19%) | 77.80 → 79.47 (+2.15%) | 67.40 → 69.01 (+2.40%) |
| **Pooled p95** | 385.96 → 369.01 (-4.39%) | 467.63 → 387.85 (-17.06%) | 341.08 → 285.19 (-16.38%) | 317.69 → 297.62 (-6.32%) |

The 64 launches with a command-line file generated 64 open requests in 1.5.7 and 64 in 1.5.8. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

### macOS 26 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52543441637)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 251.21 → 228.22 (-9.15%) | 373.16 → 315.22 (-15.53%) | 128.40 → 103.92 (-19.06%) | 100.53 → 97.38 (-3.14%) |
| JPEG 24 MP progressive | 346.33 → 321.92 (-7.05%) | 482.89 → 436.06 (-9.70%) | 289.28 → 235.23 (-18.69%) | 206.38 → 224.78 (+8.92%) |
| JPEG 48 MP baseline | 410.49 → 395.74 (-3.59%) | 1220.20 → 911.66 (-25.29%) | 289.14 → 317.46 (+9.79%) | 219.77 → 228.99 (+4.20%) |
| PNG 4 MP RGB | 241.10 → 235.49 (-2.33%) | 255.70 → 245.63 (-3.94%) | 59.08 → 62.14 (+5.18%) | 39.66 → 41.39 (+4.38%) |
| PNG 12 MP RGBA | 253.69 → 238.94 (-5.81%) | 273.93 → 235.19 (-14.14%) | 98.76 → 95.07 (-3.74%) | 92.35 → 105.49 (+14.23%) |
| WebP 4 MP lossless | 214.98 → 199.02 (-7.42%) | 252.13 → 240.15 (-4.75%) | 63.31 → 63.23 (-0.14%) | 32.41 → 38.51 (+18.80%) |
| WebP 12 MP lossy | 318.79 → 277.80 (-12.86%) | 340.28 → 305.45 (-10.24%) | 143.85 → 126.15 (-12.30%) | 128.49 → 148.27 (+15.39%) |
| HEIC 12 MP 8-bit | 339.28 → 291.93 (-13.95%) | 288.85 → 255.38 (-11.59%) | 108.61 → 105.91 (-2.49%) | 112.65 → 120.36 (+6.84%) |
| HEIC 48 MP 10-bit | 1120.21 → 998.45 (-10.87%) | 1164.46 → 1135.45 (-2.49%) | 411.29 → 397.70 (-3.30%) | 395.14 → 412.59 (+4.42%) |
| AVIF 4 MP 8-bit | 238.62 → 207.29 (-13.13%) | 267.37 → 265.71 (-0.62%) | 106.58 → 108.05 (+1.37%) | 124.56 → 140.79 (+13.03%) |
| AVIF 12 MP 10-bit | 282.91 → 250.49 (-11.46%) | 473.44 → 358.78 (-24.22%) | 260.01 → 210.11 (-19.19%) | 212.21 → 232.20 (+9.42%) |
| JPEG XL 12 MP lossy | 246.96 → 244.68 (-0.92%) | 289.48 → 255.70 (-11.67%) | 101.93 → 99.70 (-2.19%) | 70.14 → 95.71 (+36.46%) |
| JPEG XL 24 MP lossless | 411.97 → 365.39 (-11.31%) | 330.46 → 284.35 (-13.96%) | 164.86 → 134.12 (-18.64%) | 144.98 → 151.87 (+4.75%) |
| GIF 800 x 600 | 294.24 → 246.07 (-16.37%) | 214.68 → 194.85 (-9.24%) | 37.70 → 39.35 (+4.38%) | 17.14 → 23.96 (+39.81%) |
| BMP 12 MP | 248.72 → 237.81 (-4.38%) | 240.07 → 242.14 (+0.86%) | 81.59 → 81.41 (-0.22%) | 100.90 → 101.07 (+0.17%) |
| BMP 48 MP | 394.95 → 337.57 (-14.53%) | 427.77 → 362.67 (-15.22%) | 229.35 → 207.11 (-9.70%) | 202.65 → 205.17 (+1.24%) |
| **Geometric mean** | 320.34 → 292.52 (-8.68%) | 382.68 → 339.98 (-11.16%) | 143.37 → 133.80 (-6.67%) | 120.80 → 131.55 (+8.90%) |
| **Pooled p95** | 1105.12 → 880.07 (-20.36%) | 1192.06 → 1146.68 (-3.81%) | 381.78 → 385.84 (+1.06%) | 379.62 → 387.37 (+2.04%) |

The 64 launches with a command-line file generated 64 open requests in 1.5.7 and 64 in 1.5.8. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

## Apple silicon file and thumbnail latency

The interleaved comparison uses the [desktop file interfaces](../tools/stage25_mac_io.cpp) in fresh processes. The four generated CPV-2 files are identical for both versions. No input generation, comparison, process start or drawing time is in these measurements. OS cache stays on. For each file the two builds alternate in a balanced order with six processes per version. The JPEG XL decoding changes in this run are identical to the release. Subsequent scientific container changes are included in full regression.

Each cell shows 1.5.7 → 1.5.8 in milliseconds unless noted. First open includes reading the file. Repeat uses the next five opens in the same process. A 64 MiB decoded-image budget means the large files generally require another decode. The first thumbnail measurement at each size is a cache miss. Repeat times include rereading and comparing the complete compressed file before returning a cached bitmap. A new Quick Look process or another file can prevent reuse.

### macOS 15

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52543441641)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 66.99 → 66.43 (-0.85%) | 77.80 → 73.06 (-6.09%) | 0.0641 → 0.0729 (+13.78%) | 177.02 → 176.98 (-0.03%) |
| HEIC 48 MP, 10-bit | 273.94 → 268.01 (-2.16%) | 294.27 → 296.59 (+0.79%) | 272.8925 → 272.8795 (-0.00%) | 355.59 → 356.08 (+0.14%) |
| JPEG XL 12 MP, VarDCT | 23.97 → 24.38 (+1.72%) | 30.42 → 28.07 (-7.72%) | 0.1170 → 0.1177 (+0.55%) | 124.21 → 122.68 (-1.23%) |
| JPEG XL 24 MP, Modular | 28.36 → 30.03 (+5.86%) | 30.88 → 31.70 (+2.64%) | 28.2907 → 27.6153 (-2.39%) | 108.55 → 109.11 (+0.51%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 69.81 → 69.55 (-0.37%) | 73.14 → 72.11 (-1.40%) | 0.0131 → 0.0129 (-1.74%) | 0.0759 → 0.0680 (-10.43%) |
| HEIC 12 MP, 8-bit | 128 | 71.13 → 69.37 (-2.48%) | 83.66 → 84.40 (+0.88%) | 0.0140 → 0.0154 (+10.15%) | 0.0728 → 0.0837 (+15.02%) |
| HEIC 12 MP, 8-bit | 256 | 70.03 → 69.22 (-1.15%) | 73.50 → 80.92 (+10.10%) | 0.0164 → 0.0163 (-1.01%) | 0.0837 → 0.0840 (+0.35%) |
| HEIC 12 MP, 8-bit | 512 | 70.28 → 70.92 (+0.92%) | 84.10 → 80.40 (-4.41%) | 0.0273 → 0.0272 (-0.53%) | 0.1281 → 0.1313 (+2.49%) |
| HEIC 12 MP, 8-bit | 1024 | 79.55 → 78.95 (-0.76%) | 98.66 → 83.07 (-15.80%) | 0.2426 → 0.2308 (-4.85%) | 0.3326 → 0.3345 (+0.55%) |
| JPEG XL 12 MP, VarDCT | 96 | 24.53 → 25.29 (+3.09%) | 27.23 → 26.46 (-2.82%) | 0.0340 → 0.0357 (+4.90%) | 0.1339 → 0.1324 (-1.10%) |
| JPEG XL 12 MP, VarDCT | 128 | 25.23 → 28.17 (+11.66%) | 27.23 → 33.57 (+23.28%) | 0.0423 → 0.0364 (-13.80%) | 0.1157 → 0.1276 (+10.32%) |
| JPEG XL 12 MP, VarDCT | 256 | 26.29 → 26.47 (+0.67%) | 27.52 → 30.11 (+9.41%) | 0.0385 → 0.0370 (-3.90%) | 0.1689 → 0.1855 (+9.88%) |
| JPEG XL 12 MP, VarDCT | 512 | 26.16 → 24.92 (-4.73%) | 34.49 → 31.96 (-7.35%) | 0.0485 → 0.0589 (+21.39%) | 0.1837 → 0.1769 (-3.69%) |
| JPEG XL 12 MP, VarDCT | 1024 | 34.43 → 32.09 (-6.80%) | 35.32 → 39.55 (+12.00%) | 0.3016 → 0.2878 (-4.59%) | 0.3913 → 0.4381 (+11.97%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### macOS 26

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52543441637)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 57.16 → 57.71 (+0.96%) | 61.90 → 58.35 (-5.74%) | 0.0817 → 0.0718 (-12.09%) | 136.67 → 136.59 (-0.06%) |
| HEIC 48 MP, 10-bit | 222.81 → 220.30 (-1.13%) | 224.30 → 242.11 (+7.94%) | 197.5520 → 197.0155 (-0.27%) | 346.70 → 346.66 (-0.01%) |
| JPEG XL 12 MP, VarDCT | 18.58 → 18.05 (-2.84%) | 20.88 → 22.19 (+6.28%) | 0.1123 → 0.1182 (+5.29%) | 111.31 → 111.28 (-0.03%) |
| JPEG XL 24 MP, Modular | 24.39 → 26.40 (+8.25%) | 28.38 → 29.49 (+3.92%) | 18.7350 → 18.6478 (-0.47%) | 108.46 → 108.48 (+0.02%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 49.19 → 49.08 (-0.23%) | 49.44 → 49.99 (+1.11%) | 0.0137 → 0.0144 (+4.71%) | 0.0868 → 0.0860 (-0.84%) |
| HEIC 12 MP, 8-bit | 128 | 49.54 → 48.87 (-1.35%) | 50.12 → 50.57 (+0.89%) | 0.0144 → 0.0143 (-0.72%) | 0.0780 → 0.0845 (+8.39%) |
| HEIC 12 MP, 8-bit | 256 | 51.43 → 51.76 (+0.64%) | 54.34 → 52.30 (-3.75%) | 0.0172 → 0.0166 (-3.64%) | 0.0801 → 0.0875 (+9.20%) |
| HEIC 12 MP, 8-bit | 512 | 48.79 → 50.73 (+3.96%) | 50.23 → 53.06 (+5.63%) | 0.0282 → 0.0315 (+11.91%) | 0.1667 → 0.1590 (-4.64%) |
| HEIC 12 MP, 8-bit | 1024 | 55.67 → 55.04 (-1.12%) | 56.82 → 59.19 (+4.17%) | 0.0850 → 0.0765 (-9.95%) | 0.1725 → 0.1733 (+0.46%) |
| JPEG XL 12 MP, VarDCT | 96 | 16.60 → 17.39 (+4.77%) | 23.83 → 21.44 (-10.04%) | 0.0382 → 0.0364 (-4.63%) | 0.1113 → 0.0997 (-10.39%) |
| JPEG XL 12 MP, VarDCT | 128 | 16.22 → 17.06 (+5.20%) | 17.27 → 17.60 (+1.91%) | 0.0347 → 0.0347 (-0.24%) | 0.1203 → 0.1223 (+1.64%) |
| JPEG XL 12 MP, VarDCT | 256 | 19.49 → 18.49 (-5.13%) | 22.14 → 22.01 (-0.56%) | 0.0389 → 0.0372 (-4.29%) | 0.1455 → 0.1386 (-4.70%) |
| JPEG XL 12 MP, VarDCT | 512 | 16.34 → 16.17 (-1.01%) | 17.55 → 18.35 (+4.56%) | 0.0525 → 0.0501 (-4.45%) | 0.1863 → 0.1848 (-0.81%) |
| JPEG XL 12 MP, VarDCT | 1024 | 21.98 → 21.91 (-0.33%) | 23.54 → 25.13 (+6.74%) | 0.1251 → 0.1292 (+3.30%) | 0.4063 → 0.4348 (+7.03%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### Public HEIC and JPEG XL files on macOS 15

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52543441641) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 219.24 → 189.78 (-13.44%) | 8.88 → 8.56 (-3.61%) | 0.2528 → 0.2850 (+12.72%) |
| HEIC 381c81913d9f | 8000×6000 | 818.08 → 922.55 (+12.77%) | 972.32 → 971.47 (-0.09%) | 972.2730 → 972.0580 (-0.02%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 242.33 → 231.32 (-4.54%) | 247.28 → 256.01 (+3.53%) | 0.2767 → 0.2664 (-3.73%) |
| HEIC d4ca85af5574 | 4032×3024 | 575.88 → 608.20 (+5.61%) | 8.27 → 8.28 (+0.01%) | 7.9566 → 8.0436 (+1.09%) |
| HEIC 183072b6bdb7 | 3024×4032 | 864.87 → 881.81 (+1.96%) | 851.58 → 847.46 (-0.48%) | 854.2315 → 826.4805 (-3.25%) |
| HEIC 4a604f5f28de | 3000×4000 | 151.24 → 160.73 (+6.27%) | 5.35 → 4.50 (-15.93%) | 4.3770 → 4.2812 (-2.19%) |
| HEIC 6a185aa94b51 | 7008×4672 | 1799.77 → 1872.68 (+4.05%) | 99.91 → 104.61 (+4.71%) | 96.7226 → 103.7585 (+7.27%) |
| HEIC 7d677d740f93 | 3024×4032 | 495.39 → 469.35 (-5.26%) | 572.58 → 474.03 (-17.21%) | 544.0890 → 505.1320 (-7.16%) |
| JXL 69d2f377330a | 2268×1512 | 359.43 → 429.52 (+19.50%) | 367.18 → 424.04 (+15.48%) | 0.6914 → 0.6129 (-11.35%) |
| JXL e1772c603a30 | 2268×1512 | 472.38 → 433.51 (-8.23%) | 463.00 → 428.94 (-7.36%) | 0.8030 → 0.5773 (-28.10%) |
| JXL a30abf0a98a7 | 2268×1512 | 534.52 → 540.28 (+1.08%) | 563.62 → 496.42 (-11.92%) | 0.7950 → 0.7001 (-11.94%) |
| JXL b86339533a63 | 2268×1512 | 642.59 → 649.01 (+1.00%) | 622.16 → 620.85 (-0.21%) | 0.6130 → 0.6583 (+7.38%) |
| JXL f626d866323d | 2268×1512 | 568.88 → 510.06 (-10.34%) | 506.76 → 456.16 (-9.98%) | 0.9414 → 0.8402 (-10.74%) |
| JXL fc2f06a2c3ef | 2268×1512 | 160.21 → 194.74 (+21.55%) | 20.27 → 18.24 (-9.99%) | 0.2257 → 0.1820 (-19.37%) |
| JXL 9ecb01bed20c | 2268×1512 | 146.59 → 150.98 (+2.99%) | 144.91 → 129.57 (-10.58%) | 0.3487 → 0.2592 (-25.68%) |
| JXL 0ff5da49a712 | 2268×1512 | 81.97 → 85.91 (+4.81%) | 77.69 → 84.39 (+8.63%) | 0.2273 → 0.2259 (-0.61%) |
| **HEIC geometric mean** | 8 inputs | 482.12 → 485.14 (+0.63%) | 90.76 → 87.16 (-3.97%) | 23.9007 → 24.0001 (+0.42%) |
| **JXL geometric mean** | 8 inputs | 298.99 → 309.47 (+3.50%) | 226.36 → 218.00 (-3.69%) | 0.5097 → 0.4421 (-13.26%) |

### Public HEIC and JPEG XL files on macOS 26

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52543441637) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 208.82 → 193.39 (-7.39%) | 8.39 → 9.00 (+7.22%) | 0.2271 → 0.2641 (+16.26%) |
| HEIC 381c81913d9f | 8000×6000 | 1182.36 → 1025.10 (-13.30%) | 1080.61 → 1032.66 (-4.44%) | 966.9620 → 1010.4150 (+4.49%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 221.28 → 229.43 (+3.68%) | 252.09 → 200.57 (-20.43%) | 0.2643 → 0.2682 (+1.51%) |
| HEIC d4ca85af5574 | 4032×3024 | 543.95 → 641.15 (+17.87%) | 8.34 → 8.01 (-3.96%) | 8.3156 → 8.0376 (-3.34%) |
| HEIC 183072b6bdb7 | 3024×4032 | 874.87 → 884.40 (+1.09%) | 877.48 → 872.94 (-0.52%) | 883.6200 → 874.4835 (-1.03%) |
| HEIC 4a604f5f28de | 3000×4000 | 134.84 → 135.08 (+0.17%) | 4.13 → 3.89 (-5.66%) | 4.4813 → 3.6203 (-19.21%) |
| HEIC 6a185aa94b51 | 7008×4672 | 1947.53 → 1897.24 (-2.58%) | 105.24 → 95.18 (-9.57%) | 106.6785 → 95.3543 (-10.62%) |
| HEIC 7d677d740f93 | 3024×4032 | 507.59 → 469.82 (-7.44%) | 457.78 → 472.01 (+3.11%) | 509.8185 → 454.4655 (-10.86%) |
| JXL 69d2f377330a | 2268×1512 | 428.44 → 462.87 (+8.04%) | 408.34 → 430.48 (+5.42%) | 0.7761 → 0.6968 (-10.22%) |
| JXL e1772c603a30 | 2268×1512 | 407.08 → 431.09 (+5.90%) | 414.62 → 439.90 (+6.10%) | 0.6297 → 0.6375 (+1.25%) |
| JXL a30abf0a98a7 | 2268×1512 | 463.30 → 467.30 (+0.86%) | 443.90 → 456.04 (+2.73%) | 0.4943 → 0.6962 (+40.85%) |
| JXL b86339533a63 | 2268×1512 | 556.53 → 559.07 (+0.46%) | 569.99 → 571.54 (+0.27%) | 0.9393 → 0.7062 (-24.82%) |
| JXL f626d866323d | 2268×1512 | 494.83 → 475.52 (-3.90%) | 456.65 → 456.07 (-0.13%) | 0.6533 → 0.9422 (+44.21%) |
| JXL fc2f06a2c3ef | 2268×1512 | 153.83 → 191.06 (+24.20%) | 17.03 → 22.18 (+30.23%) | 0.1564 → 0.2195 (+40.33%) |
| JXL 9ecb01bed20c | 2268×1512 | 161.35 → 145.06 (-10.09%) | 158.89 → 139.30 (-12.33%) | 0.2163 → 0.2093 (-3.23%) |
| JXL 0ff5da49a712 | 2268×1512 | 100.13 → 102.43 (+2.30%) | 92.74 → 99.86 (+7.67%) | 0.2217 → 0.2368 (+6.80%) |
| **HEIC geometric mean** | 8 inputs | 492.58 → 485.86 (-1.36%) | 87.15 → 83.13 (-4.62%) | 23.8285 → 23.0224 (-3.38%) |
| **JXL geometric mean** | 8 inputs | 293.66 → 302.64 (+3.06%) | 216.96 → 226.58 (+4.43%) | 0.4273 → 0.4664 (+9.14%) |

## Opening files through the Apple viewer

The [file probe](../tools/stage25_mac_io.cpp) opens each input through the viewer’s native Media constructor. Each case ran in both orders, one alternating group per input. This is a different measurement from decoding the entire in-memory CPV-2 suite or starting the viewer and drawing through AppKit. Times are in ms. SD is the population standard deviation across four run medians. The repeated p95 is the mean of the slowest of five opens in each run.

### macOS 15 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 57.50 → 71.00 (+23.5%) | 0.47 → 0.48 (+1.4%) | 0.60 → 0.84 (+39.6%) | 0.01 → 0.01 |
| JPEG 24 MP progressive | 157.25 → 152.00 (-3.3%) | 148.50 → 148.22 (-0.2%) | 167.36 → 154.62 (-7.6%) | 5.89 → 8.21 |
| JPEG 48 MP baseline | 69.87 → 66.50 (-4.8%) | 66.11 → 62.26 (-5.8%) | 74.97 → 68.20 (-9.0%) | 4.66 → 2.91 |
| PNG 4 MP RGB | 20.14 → 18.84 (-6.5%) | 0.05 → 0.06 (+16.7%) | 0.10 → 0.11 (+11.0%) | 0.00 → 0.01 |
| PNG 12 MP RGBA | 37.15 → 37.10 (-0.1%) | 0.70 → 0.71 (+1.5%) | 0.87 → 0.74 (-14.3%) | 0.03 → 0.02 |
| WebP 4 MP lossless | 8.76 → 11.13 (+27.1%) | 0.11 → 0.12 (+5.8%) | 0.19 → 0.22 (+12.5%) | 0.01 → 0.00 |
| WebP 12 MP lossy | 77.08 → 79.04 (+2.5%) | 0.17 → 0.17 (+1.3%) | 0.23 → 0.23 (+1.0%) | 0.02 → 0.01 |
| HEIC 12 MP 8-bit | 81.57 → 75.52 (-7.4%) | 0.09 → 0.07 (-18.5%) | 0.16 → 0.09 (-44.5%) | 0.02 → 0.01 |
| HEIC 48 MP 10-bit | 266.38 → 285.17 (+7.1%) | 268.54 → 278.41 (+3.7%) | 273.83 → 299.02 (+9.2%) | 4.43 → 23.70 |
| AVIF 4 MP 8-bit | 97.14 → 83.56 (-14.0%) | 0.05 → 0.05 (+1.6%) | 0.14 → 0.10 (-27.2%) | 0.00 → 0.00 |
| AVIF 12 MP 10-bit | 196.29 → 198.80 (+1.3%) | 0.14 → 0.16 (+13.1%) | 0.22 → 0.20 (-11.8%) | 0.01 → 0.02 |
| JPEG XL 12 MP lossy | 31.00 → 27.64 (-10.8%) | 0.13 → 0.13 (+3.1%) | 0.18 → 0.24 (+29.1%) | 0.01 → 0.02 |
| JPEG XL 24 MP lossless | 32.74 → 36.43 (+11.3%) | 30.77 → 30.29 (-1.6%) | 33.79 → 31.97 (-5.4%) | 1.59 → 2.55 |
| BMP 12 MP | 11.03 → 19.63 (+78.0%) | 7.50 → 7.33 (-2.2%) | 8.04 → 8.29 (+3.1%) | 0.25 → 0.18 |
| BMP 48 MP | 45.55 → 65.46 (+43.7%) | 28.28 → 27.74 (-1.9%) | 31.64 → 39.95 (+26.2%) | 0.66 → 1.39 |

### macOS 26 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 44.28 → 37.31 (-15.7%) | 0.32 → 0.32 (-1.4%) | 0.56 → 0.54 (-4.0%) | 0.02 → 0.02 |
| JPEG 24 MP progressive | 123.92 → 122.51 (-1.1%) | 101.66 → 102.41 (+0.7%) | 110.13 → 112.40 (+2.1%) | 4.91 → 5.31 |
| JPEG 48 MP baseline | 54.42 → 54.50 (+0.2%) | 42.15 → 42.31 (+0.4%) | 44.22 → 43.29 (-2.1%) | 0.33 → 0.41 |
| PNG 4 MP RGB | 18.33 → 4.76 (-74.1%) | 0.07 → 0.07 (-0.5%) | 0.10 → 0.11 (+3.8%) | 0.01 → 0.01 |
| PNG 12 MP RGBA | 32.38 → 32.70 (+1.0%) | 0.47 → 0.46 (-0.4%) | 0.62 → 0.82 (+32.2%) | 0.02 → 0.02 |
| WebP 4 MP lossless | 8.73 → 1.57 (-82.1%) | 0.12 → 0.11 (-6.3%) | 0.21 → 0.16 (-22.4%) | 0.01 → 0.00 |
| WebP 12 MP lossy | 73.78 → 68.87 (-6.7%) | 0.17 → 0.16 (-4.4%) | 0.18 → 0.17 (-5.7%) | 0.01 → 0.01 |
| HEIC 12 MP 8-bit | 71.94 → 57.96 (-19.4%) | 0.06 → 0.07 (+18.6%) | 0.07 → 0.09 (+35.8%) | 0.01 → 0.01 |
| HEIC 48 MP 10-bit | 220.42 → 225.48 (+2.3%) | 194.78 → 203.60 (+4.5%) | 198.19 → 209.56 (+5.7%) | 1.76 → 6.92 |
| AVIF 4 MP 8-bit | 91.89 → 78.76 (-14.3%) | 0.06 → 0.06 (+5.8%) | 0.08 → 0.08 (+5.5%) | 0.00 → 0.01 |
| AVIF 12 MP 10-bit | 155.48 → 155.34 (-0.1%) | 0.16 → 0.15 (-4.7%) | 0.16 → 0.17 (+2.8%) | 0.01 → 0.01 |
| JPEG XL 12 MP lossy | 28.76 → 20.04 (-30.3%) | 0.12 → 0.13 (+2.3%) | 0.14 → 0.14 (+1.1%) | 0.00 → 0.01 |
| JPEG XL 24 MP lossless | 24.86 → 31.19 (+25.5%) | 18.69 → 18.85 (+0.9%) | 19.63 → 19.72 (+0.4%) | 0.10 → 0.36 |
| BMP 12 MP | 7.11 → 17.34 (+143.9%) | 3.66 → 3.69 (+0.8%) | 4.15 → 4.35 (+4.7%) | 0.12 → 0.13 |
| BMP 48 MP | 23.69 → 44.62 (+88.3%) | 12.82 → 12.61 (-1.6%) | 13.52 → 13.35 (-1.3%) | 0.45 → 0.15 |

### macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.5.7 → 1.5.8. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 | 1189.4 → 1227.8 (+3.23%) | 551.6 → 556.2 (+0.83%) | 10.8 → 10.9 (+0.52%) | 69.9 → 68.7 (-1.65%) |
| macOS 26 | 980.0 → 953.0 (-2.76%) | 375.3 → 385.0 (+2.59%) | 7.6 → 7.8 (+2.18%) | 46.3 → 47.8 (+3.12%) |

## Navigation in large folders

The [folder test](../tools/stage53_folder.cpp) populates a separate temporary folder for each run with 10,000 supported file names in eight formats, 1,000 unsupported files and 100 directories named like images. The files are empty. The test measures the native selectors without file decoding. It checks both neighbours, wraparound in both directions and list updates after insertion and rename. Windows may reuse its directory index while the change watch remains valid. The Mac reader scans the folder and keeps the two nearest entries.

The [Windows job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52514759839) and both Apple jobs run the two versions twice each in balanced order. In milliseconds, the first column is the mean first lookup, followed by the median and nearest-rank p95 of the 80 following lookups per version. The last column averages the first lookup after each change. Neither selector changed in this release. These first lookups are too variable to establish a change in performance.

| Host | First | Following | Following p95 | After change |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 5.8207 → 5.6872 | 0.0011 → 0.0010 | 0.0015 → 0.0013 | 5.3258 → 5.3025 |
| Windows ARM64 | 260.9526 → 3.7979 | 0.0006 → 0.0006 | 0.0011 → 0.0009 | 3.2500 → 3.1972 |
| macOS 15 arm64 | 16.0888 → 15.8697 | 14.2250 → 14.7058 | 15.6601 → 16.9062 | 15.3294 → 15.2610 |
| macOS 26 arm64 | 21.6384 → 23.7773 | 19.8848 → 22.6450 | 31.0259 → 28.5707 | 24.7360 → 23.4791 |

## Large raster and animation checks

The [large raster test](../tests/large_raster_tests.cpp) streams generated 24-bit BMP input. The table shows a single 256 px thumbnail request per size and version in ms. Maximum read size did not increase and stayed at or below 510,000 bytes. The same suite verifies full-size crops, an overview and viewport access. These single timings indicate scale and can vary substantially.

| Host | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 51.49 → 53.00 | 65.53 → 65.99 | 103.45 → 101.40 | 201.68 → 204.48 |
| Windows ARM64 | 62.42 → 65.08 | 79.54 → 80.09 | 113.83 → 113.72 | 227.49 → 227.15 |
| macOS 15 arm64 | 36.22 → 34.01 | 43.46 → 42.67 | 89.35 → 82.27 | 177.42 → 162.98 |
| macOS 26 arm64 | 35.21 → 35.06 | 45.02 → 44.71 | 71.98 → 72.50 | 144.53 → 145.90 |

The [frame test](../tests/stage28_render.cpp) times in-memory rendering. Each value in ms is the average of the two per-run medians. Pixel fingerprints matched in every rendering, focus and colour probe. This measures rendering cost separately from playback pacing.

| Host | GIF | APNG | WebP | SVG motion | Lottie motion |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.273 → 0.271 | 0.144 → 0.139 | 0.382 → 0.343 | 0.888 → 0.888 | 0.291 → 0.285 |
| Windows ARM64 | 0.367 → 0.363 | 0.117 → 0.112 | 0.438 → 0.449 | 0.777 → 0.973 | 0.059 → 0.062 |
| macOS 15 arm64 | 0.314 → 0.329 | 0.078 → 0.089 | 0.272 → 0.262 | 0.517 → 0.507 | 0.063 → 0.066 |
| macOS 26 arm64 | 0.327 → 0.328 | 0.080 → 0.085 | 0.261 → 0.271 | 0.611 → 0.506 | 0.105 → 0.078 |

In the [Apple surface test](../tests/stage34_apple.cpp), the animation player advances through 12 GIF frames. The test retains the first 12 surfaces across 16 further loops, releases the player and verifies all retained pixels. Values are the median of four per-run medians and of four per-run maxima, in ms per loop.

| Host | Median | Maximum |
| --- | ---: | ---: |
| macOS 15 arm64 | 0.265 → 0.280 | 0.781 → 0.637 |
| macOS 26 arm64 | 0.300 → 0.288 | 0.704 → 0.748 |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The HEIC and AVIF thumbnail cases are 12 MP and 4 MP respectively, both 8-bit. JPEG XL is 12 MP lossy. The labels correspond to CPV-2 inputs 4, 7, 9 and 11. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | PNG 96 px | 32.85 → 31.50 (-4.1%) | 0.43 → 0.41 (-4.9%) | 0.67 → 0.67 (+0.8%) | 0.04 → 0.03 |
| macOS 15 arm64 | PNG 128 px | 33.09 → 31.39 (-5.1%) | 0.40 → 0.41 (+1.4%) | 0.63 → 0.59 (-6.6%) | 0.01 → 0.02 |
| macOS 15 arm64 | PNG 256 px | 32.40 → 32.00 (-1.2%) | 0.44 → 0.43 (-0.5%) | 0.67 → 0.67 (+0.2%) | 0.02 → 0.03 |
| macOS 15 arm64 | PNG 512 px | 33.92 → 31.89 (-6.0%) | 0.45 → 0.46 (+2.7%) | 0.74 → 0.67 (-10.0%) | 0.02 → 0.03 |
| macOS 15 arm64 | PNG 1024 px | 37.34 → 35.26 (-5.6%) | 0.77 → 0.75 (-2.2%) | 0.96 → 0.98 (+2.0%) | 0.05 → 0.06 |
| macOS 15 arm64 | HEIC 96 px | 76.55 → 68.40 (-10.6%) | 0.0140 → 0.0129 (-7.653%) | 0.0703 → 0.0641 (-8.812%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 128 px | 92.69 → 70.25 (-24.2%) | 0.0328 → 0.0209 (-36.220%) | 0.1091 → 0.0828 (-24.086%) | 0.02 → 0.01 |
| macOS 15 arm64 | HEIC 256 px | 77.88 → 75.34 (-3.3%) | 0.0165 → 0.0168 (+1.887%) | 0.0816 → 0.0872 (+6.801%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 512 px | 79.37 → 76.00 (-4.3%) | 0.0286 → 0.0395 (+38.016%) | 0.13 → 0.15 (+8.3%) | 0.00 → 0.02 |
| macOS 15 arm64 | HEIC 1024 px | 77.38 → 83.98 (+8.5%) | 0.23 → 0.23 (-0.1%) | 0.34 → 0.33 (-2.4%) | 0.02 → 0.02 |
| macOS 15 arm64 | AVIF 96 px | 86.06 → 87.89 (+2.1%) | 0.0171 → 0.0167 (-1.831%) | 0.0922 → 0.0796 (-13.652%) | 0.00 → 0.00 |
| macOS 15 arm64 | AVIF 128 px | 85.58 → 85.38 (-0.2%) | 0.0172 → 0.0172 (-0.242%) | 0.0814 → 0.0787 (-3.275%) | 0.00 → 0.00 |
| macOS 15 arm64 | AVIF 256 px | 84.71 → 85.02 (+0.4%) | 0.0220 → 0.0204 (-7.149%) | 0.1226 → 0.0935 (-23.730%) | 0.00 → 0.00 |
| macOS 15 arm64 | AVIF 512 px | 88.22 → 87.29 (-1.1%) | 0.0708 → 0.0342 (-51.598%) | 0.20 → 0.14 (-29.3%) | 0.06 → 0.00 |
| macOS 15 arm64 | AVIF 1024 px | 90.70 → 92.20 (+1.7%) | 0.33 → 0.30 (-6.5%) | 0.47 → 0.42 (-12.2%) | 0.01 → 0.01 |
| macOS 15 arm64 | JPEG XL 96 px | 26.23 → 27.33 (+4.2%) | 0.0468 → 0.0345 (-26.153%) | 0.16 → 0.15 (-1.9%) | 0.02 → 0.00 |
| macOS 15 arm64 | JPEG XL 128 px | 24.20 → 24.03 (-0.7%) | 0.0416 → 0.0525 (+26.384%) | 0.14 → 0.18 (+32.2%) | 0.00 → 0.02 |
| macOS 15 arm64 | JPEG XL 256 px | 25.81 → 25.87 (+0.2%) | 0.0371 → 0.0530 (+42.665%) | 0.18 → 0.17 (-2.7%) | 0.00 → 0.02 |
| macOS 15 arm64 | JPEG XL 512 px | 24.35 → 25.85 (+6.2%) | 0.0743 → 0.0511 (-31.165%) | 0.24 → 0.18 (-26.0%) | 0.05 → 0.00 |
| macOS 15 arm64 | JPEG XL 1024 px | 31.50 → 33.84 (+7.4%) | 0.25 → 0.33 (+31.6%) | 0.36 → 0.39 (+7.6%) | 0.02 → 0.12 |
| macOS 26 arm64 | PNG 96 px | 29.99 → 29.40 (-1.9%) | 0.25 → 0.22 (-9.6%) | 0.59 → 0.60 (+2.4%) | 0.05 → 0.01 |
| macOS 26 arm64 | PNG 128 px | 29.52 → 29.31 (-0.7%) | 0.21 → 0.24 (+13.8%) | 0.54 → 0.60 (+10.3%) | 0.01 → 0.03 |
| macOS 26 arm64 | PNG 256 px | 30.23 → 29.55 (-2.3%) | 0.25 → 0.22 (-11.6%) | 0.62 → 0.63 (+2.6%) | 0.03 → 0.00 |
| macOS 26 arm64 | PNG 512 px | 30.14 → 29.46 (-2.3%) | 0.29 → 0.28 (-3.8%) | 0.60 → 0.61 (+2.0%) | 0.02 → 0.01 |
| macOS 26 arm64 | PNG 1024 px | 31.23 → 30.88 (-1.1%) | 0.42 → 0.41 (-4.1%) | 0.86 → 0.93 (+7.2%) | 0.03 → 0.05 |
| macOS 26 arm64 | HEIC 96 px | 51.10 → 49.38 (-3.4%) | 0.0147 → 0.0147 (+0.213%) | 0.0721 → 0.0842 (+16.725%) | 0.00 → 0.00 |
| macOS 26 arm64 | HEIC 128 px | 50.84 → 49.87 (-1.9%) | 0.0150 → 0.0159 (+5.771%) | 0.0708 → 0.0846 (+19.544%) | 0.00 → 0.00 |
| macOS 26 arm64 | HEIC 256 px | 54.01 → 51.34 (-4.9%) | 0.0174 → 0.0188 (+7.760%) | 0.0702 → 0.1162 (+65.588%) | 0.00 → 0.00 |
| macOS 26 arm64 | HEIC 512 px | 50.56 → 49.77 (-1.6%) | 0.0294 → 0.0264 (-10.309%) | 0.14 → 0.17 (+18.3%) | 0.00 → 0.00 |
| macOS 26 arm64 | HEIC 1024 px | 56.69 → 55.11 (-2.8%) | 0.0883 → 0.0852 (-3.504%) | 0.16 → 0.16 (-3.6%) | 0.01 → 0.01 |
| macOS 26 arm64 | AVIF 96 px | 77.38 → 77.11 (-0.3%) | 0.0181 → 0.0178 (-1.499%) | 0.0974 → 0.0906 (-6.970%) | 0.00 → 0.00 |
| macOS 26 arm64 | AVIF 128 px | 77.27 → 76.57 (-0.9%) | 0.0181 → 0.0180 (-0.632%) | 0.0896 → 0.0817 (-8.794%) | 0.00 → 0.00 |
| macOS 26 arm64 | AVIF 256 px | 78.36 → 77.75 (-0.8%) | 0.0220 → 0.0219 (-0.567%) | 0.0960 → 0.1039 (+8.315%) | 0.00 → 0.00 |
| macOS 26 arm64 | AVIF 512 px | 79.79 → 78.62 (-1.5%) | 0.0344 → 0.0356 (+3.483%) | 0.16 → 0.15 (-10.0%) | 0.00 → 0.00 |
| macOS 26 arm64 | AVIF 1024 px | 81.25 → 80.75 (-0.6%) | 0.12 → 0.13 (+12.9%) | 0.45 → 0.46 (+2.0%) | 0.01 → 0.01 |
| macOS 26 arm64 | JPEG XL 96 px | 15.85 → 15.89 (+0.2%) | 0.0358 → 0.0373 (+4.249%) | 0.15 → 0.15 (-0.5%) | 0.00 → 0.00 |
| macOS 26 arm64 | JPEG XL 128 px | 16.12 → 15.71 (-2.6%) | 0.0359 → 0.0367 (+2.177%) | 0.13 → 0.11 (-18.3%) | 0.00 → 0.00 |
| macOS 26 arm64 | JPEG XL 256 px | 17.55 → 17.93 (+2.2%) | 0.0364 → 0.0382 (+4.745%) | 0.15 → 0.15 (+0.4%) | 0.00 → 0.00 |
| macOS 26 arm64 | JPEG XL 512 px | 15.76 → 15.74 (-0.2%) | 0.0522 → 0.0505 (-3.274%) | 0.18 → 0.17 (-6.0%) | 0.00 → 0.01 |
| macOS 26 arm64 | JPEG XL 1024 px | 21.23 → 21.75 (+2.4%) | 0.11 → 0.11 (-4.2%) | 0.41 → 0.41 (-1.3%) | 0.01 → 0.01 |

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. Throughput is in GPix/s. Both versions report the recorded rate directly in this unit. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 50.34 → 50.25 (-0.2%) | 59.05 → 54.50 (-7.7%) | 0.30 → 0.31 | 0.238388 → 0.238836 (+0.2%) |
| JPEG 24 MP progressive | 195.73 → 193.67 (-1.1%) | 203.52 → 198.93 (-2.3%) | 1.06 → 0.02 | 0.122619 → 0.123920 (+1.1%) |
| JPEG 48 MP baseline | 114.78 → 114.90 (+0.1%) | 122.89 → 127.79 (+4.0%) | 0.18 → 0.11 | 0.418195 → 0.417750 (-0.1%) |
| PNG 4 MP RGB | 10.84 → 10.60 (-2.2%) | 11.15 → 10.66 (-4.3%) | 0.00 → 0.01 | 0.369085 → 0.377491 (+2.3%) |
| PNG 12 MP RGBA | 59.14 → 58.30 (-1.4%) | 59.69 → 58.67 (-1.7%) | 0.08 → 0.07 | 0.202899 → 0.205841 (+1.5%) |
| WebP 4 MP lossless | 2.78 → 2.76 (-0.5%) | 2.80 → 2.86 (+2.4%) | 0.03 → 0.01 | 1.440999 → 1.447559 (+0.5%) |
| WebP 12 MP lossy | 113.38 → 112.75 (-0.6%) | 119.83 → 117.10 (-2.3%) | 0.92 → 0.38 | 0.105845 → 0.106427 (+0.6%) |
| HEIC 12 MP 8-bit | 99.09 → 90.34 (-8.8%) | 100.00 → 93.79 (-6.2%) | 8.85 → 1.24 | 0.122077 → 0.132855 (+8.8%) |
| HEIC 48 MP 10-bit | 433.42 → 391.43 (-9.7%) | 445.17 → 398.52 (-10.5%) | 38.08 → 1.15 | 0.111608 → 0.122627 (+9.9%) |
| AVIF 4 MP 8-bit | 152.26 → 150.75 (-1.0%) | 153.58 → 154.21 (+0.4%) | 0.26 → 0.13 | 0.026271 → 0.026534 (+1.0%) |
| AVIF 12 MP 10-bit | 326.08 → 322.90 (-1.0%) | 378.00 → 331.99 (-12.2%) | 1.02 → 4.17 | 0.036801 → 0.037169 (+1.0%) |
| JPEG XL 12 MP lossy | 28.13 → 28.24 (+0.4%) | 29.59 → 28.35 (-4.2%) | 0.06 → 0.03 | 0.426541 → 0.424993 (-0.4%) |
| JPEG XL 24 MP lossless | 71.70 → 73.04 (+1.9%) | 77.62 → 77.23 (-0.5%) | 2.82 → 0.31 | 0.335253 → 0.328597 (-2.0%) |
| BMP 12 MP | 7.82 → 7.75 (-0.9%) | 7.91 → 7.88 (-0.3%) | 0.00 → 0.01 | 1.534488 → 1.549119 (+1.0%) |
| BMP 48 MP | 30.45 → 30.42 (-0.1%) | 31.77 → 31.96 (+0.6%) | 0.05 → 0.07 | 1.576448 → 1.578102 (+0.1%) |
| JPEG 256 px | 17.22 → 17.12 (-0.6%) | 19.11 → 17.26 (-9.7%) | 0.11 → 0.13 | 0.002854 → 0.002872 (+0.6%) |
| PNG 256 px | 45.65 → 45.46 (-0.4%) | 45.97 → 45.61 (-0.8%) | 0.28 → 0.06 | 0.001077 → 0.001081 (+0.4%) |
| WebP 256 px | 116.69 → 116.61 (-0.1%) | 121.14 → 123.99 (+2.4%) | 0.02 → 0.09 | 0.000421 → 0.000422 (+0.1%) |
| HEIC 256 px | 96.11 → 95.91 (-0.2%) | 106.16 → 98.83 (-6.9%) | 0.85 → 0.04 | 0.000511 → 0.000512 (+0.2%) |
| AVIF 256 px | 154.54 → 151.93 (-1.7%) | 161.75 → 154.18 (-4.7%) | 0.08 → 0.01 | 0.000424 → 0.000431 (+1.7%) |
| JPEG XL 256 px | 32.58 → 32.27 (-1.0%) | 34.86 → 38.85 (+11.4%) | 0.27 → 0.06 | 0.001509 → 0.001523 (+1.0%) |
| GIF 256 px | 1.60 → 1.58 (-1.1%) | 1.74 → 1.66 (-4.2%) | 0.01 → 0.00 | 0.030732 → 0.031073 (+1.1%) |
| Animated WebP 256 px | 7.16 → 7.14 (-0.2%) | 7.67 → 7.16 (-6.6%) | 0.09 → 0.08 | 0.005152 → 0.005161 (+0.2%) |
| APNG 256 px | 7.41 → 7.35 (-0.7%) | 7.58 → 7.46 (-1.5%) | 0.08 → 0.03 | 0.004976 → 0.005013 (+0.7%) |
| BMP 256 px | 7.82 → 7.70 (-1.5%) | 8.03 → 7.84 (-2.3%) | 0.05 → 0.02 | 0.006288 → 0.006384 (+1.5%) |
| GIF 800 x 600 | 1.83 → 1.97 (+7.3%) | 1.93 → 2.16 (+12.0%) | 0.20 → 0.12 | 3.179502 → 2.937690 (-7.6%) |
| Animated WebP 1080p | 8.10 → 8.10 (-0.1%) | 9.32 → 8.32 (-10.6%) | 0.01 → 0.01 | 3.070372 → 3.072309 (+0.1%) |
| APNG 1080p | 21.86 → 22.63 (+3.5%) | 25.14 → 28.48 (+13.3%) | 0.04 → 0.81 | 1.138228 → 1.101091 (-3.3%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 57.73 → 57.87 (+0.2%) | 57.81 → 58.11 (+0.5%) | 0.03 → 0.06 | 0.207872 → 0.207359 (-0.2%) |
| JPEG 24 MP progressive | 158.50 → 158.56 (+0.0%) | 159.33 → 203.59 (+27.8%) | 0.62 → 0.48 | 0.151424 → 0.151364 (-0.0%) |
| JPEG 48 MP baseline | 85.47 → 85.93 (+0.5%) | 85.99 → 98.77 (+14.9%) | 0.43 → 0.59 | 0.561606 → 0.558631 (-0.5%) |
| PNG 4 MP RGB | 8.65 → 8.97 (+3.7%) | 8.70 → 9.09 (+4.5%) | 0.05 → 0.05 | 0.462661 → 0.446067 (-3.6%) |
| PNG 12 MP RGBA | 56.19 → 57.06 (+1.5%) | 56.36 → 57.78 (+2.5%) | 0.25 → 0.48 | 0.213563 → 0.210337 (-1.5%) |
| WebP 4 MP lossless | 1.85 → 2.04 (+10.0%) | 1.88 → 2.29 (+21.5%) | 0.03 → 0.12 | 2.160666 → 1.970626 (-8.8%) |
| WebP 12 MP lossy | 84.06 → 84.93 (+1.0%) | 84.97 → 86.16 (+1.4%) | 0.35 → 1.07 | 0.142753 → 0.141322 (-1.0%) |
| HEIC 12 MP 8-bit | 100.44 → 101.42 (+1.0%) | 100.95 → 103.95 (+3.0%) | 0.05 → 0.27 | 0.119471 → 0.118319 (-1.0%) |
| HEIC 48 MP 10-bit | 420.77 → 415.46 (-1.3%) | 442.02 → 416.03 (-5.9%) | 6.02 → 0.03 | 0.114101 → 0.115534 (+1.3%) |
| AVIF 4 MP 8-bit | 151.32 → 151.27 (-0.0%) | 154.45 → 151.75 (-1.7%) | 0.13 → 0.00 | 0.026434 → 0.026443 (+0.0%) |
| AVIF 12 MP 10-bit | 291.85 → 293.19 (+0.5%) | 292.41 → 294.63 (+0.8%) | 0.22 → 0.54 | 0.041117 → 0.040929 (-0.5%) |
| JPEG XL 12 MP lossy | 23.37 → 23.35 (-0.1%) | 23.55 → 23.70 (+0.6%) | 0.07 → 0.07 | 0.513493 → 0.513904 (+0.1%) |
| JPEG XL 24 MP lossless | 36.00 → 35.33 (-1.9%) | 36.96 → 35.78 (-3.2%) | 0.24 → 0.57 | 0.666627 → 0.679579 (+1.9%) |
| BMP 12 MP | 6.46 → 6.47 (+0.2%) | 6.65 → 6.69 (+0.6%) | 0.08 → 0.02 | 1.858189 → 1.854604 (-0.2%) |
| BMP 48 MP | 26.03 → 26.34 (+1.2%) | 26.56 → 26.71 (+0.6%) | 0.20 → 0.12 | 1.844020 → 1.822060 (-1.2%) |
| JPEG 256 px | 18.83 → 18.87 (+0.2%) | 18.88 → 18.96 (+0.4%) | 0.29 → 0.09 | 0.002612 → 0.002605 (-0.2%) |
| PNG 256 px | 67.20 → 67.44 (+0.4%) | 67.44 → 67.71 (+0.4%) | 0.16 → 0.03 | 0.000731 → 0.000729 (-0.4%) |
| WebP 256 px | 86.90 → 86.99 (+0.1%) | 87.93 → 87.50 (-0.5%) | 0.05 → 0.20 | 0.000566 → 0.000565 (-0.1%) |
| HEIC 256 px | 107.75 → 108.09 (+0.3%) | 108.11 → 108.71 (+0.6%) | 0.02 → 0.15 | 0.000456 → 0.000455 (-0.3%) |
| AVIF 256 px | 157.04 → 157.30 (+0.2%) | 157.64 → 159.20 (+1.0%) | 0.55 → 0.59 | 0.000417 → 0.000417 (-0.2%) |
| JPEG XL 256 px | 25.94 → 26.12 (+0.7%) | 26.36 → 26.42 (+0.2%) | 0.11 → 0.11 | 0.001895 → 0.001882 (-0.7%) |
| GIF 256 px | 0.92 → 1.14 (+24.8%) | 0.97 → 1.18 (+21.9%) | 0.01 → 0.21 | 0.053711 → 0.044568 (-17.0%) |
| Animated WebP 256 px | 6.43 → 6.42 (-0.2%) | 6.58 → 6.60 (+0.3%) | 0.07 → 0.12 | 0.005732 → 0.005743 (+0.2%) |
| APNG 256 px | 9.57 → 9.65 (+0.9%) | 9.74 → 9.70 (-0.4%) | 0.00 → 0.03 | 0.003854 → 0.003819 (-0.9%) |
| BMP 256 px | 8.29 → 8.35 (+0.7%) | 8.47 → 8.52 (+0.6%) | 0.04 → 0.12 | 0.005930 → 0.005891 (-0.7%) |
| GIF 800 x 600 | 1.50 → 1.51 (+0.8%) | 1.54 → 1.59 (+2.9%) | 0.00 → 0.00 | 3.844102 → 3.812679 (-0.8%) |
| Animated WebP 1080p | 5.62 → 5.58 (-0.7%) | 5.88 → 6.14 (+4.3%) | 0.01 → 0.02 | 4.428024 → 4.457316 (+0.7%) |
| APNG 1080p | 25.09 → 25.07 (-0.1%) | 25.71 → 26.50 (+3.1%) | 0.13 → 0.17 | 0.991883 → 0.992404 (+0.1%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 48.11 → 50.61 (+5.2%) | 59.99 → 59.09 (-1.5%) | 8.22 → 10.02 | 0.256265 → 0.245203 (-4.3%) |
| JPEG 24 MP progressive | 152.30 → 153.91 (+1.1%) | 187.18 → 164.59 (-12.1%) | 7.04 → 12.51 | 0.157913 → 0.156962 (-0.6%) |
| JPEG 48 MP baseline | 94.27 → 75.18 (-20.2%) | 110.05 → 109.88 (-0.2%) | 23.59 → 12.63 | 0.535848 → 0.656945 (+22.6%) |
| PNG 4 MP RGB | 5.56 → 5.62 (+1.1%) | 6.04 → 6.71 (+10.9%) | 0.31 → 0.23 | 0.721637 → 0.713124 (-1.2%) |
| PNG 12 MP RGBA | 42.11 → 39.09 (-7.2%) | 46.19 → 45.29 (-1.9%) | 3.66 → 4.92 | 0.287260 → 0.311779 (+8.5%) |
| WebP 4 MP lossless | 1.73 → 2.18 (+25.5%) | 2.42 → 2.58 (+6.8%) | 0.23 → 0.70 | 2.344811 → 2.024439 (-13.7%) |
| WebP 12 MP lossy | 86.19 → 82.23 (-4.6%) | 93.18 → 88.41 (-5.1%) | 7.68 → 8.11 | 0.140397 → 0.147340 (+4.9%) |
| HEIC 12 MP 8-bit | 79.56 → 78.95 (-0.8%) | 88.92 → 93.70 (+5.4%) | 8.88 → 13.62 | 0.152908 → 0.156508 (+2.4%) |
| HEIC 48 MP 10-bit | 355.61 → 330.79 (-7.0%) | 406.76 → 357.63 (-12.1%) | 49.30 → 56.14 | 0.138048 → 0.149392 (+8.2%) |
| AVIF 4 MP 8-bit | 111.45 → 104.67 (-6.1%) | 139.68 → 117.36 (-16.0%) | 16.51 → 14.00 | 0.036804 → 0.038986 (+5.9%) |
| AVIF 12 MP 10-bit | 201.44 → 203.69 (+1.1%) | 228.60 → 222.09 (-2.8%) | 11.55 → 19.37 | 0.059779 → 0.059472 (-0.5%) |
| JPEG XL 12 MP lossy | 22.27 → 24.80 (+11.4%) | 25.46 → 28.09 (+10.4%) | 1.28 → 2.52 | 0.540590 → 0.488663 (-9.6%) |
| JPEG XL 24 MP lossless | 29.05 → 30.07 (+3.5%) | 32.29 → 33.21 (+2.8%) | 3.36 → 2.60 | 0.837627 → 0.804641 (-3.9%) |
| BMP 12 MP | 6.20 → 5.84 (-5.8%) | 9.72 → 6.73 (-30.8%) | 0.96 → 0.41 | 1.975173 → 2.064239 (+4.5%) |
| BMP 48 MP | 28.76 → 29.28 (+1.8%) | 63.57 → 53.65 (-15.6%) | 5.05 → 7.07 | 1.717469 → 1.720855 (+0.2%) |
| JPEG 256 px | 17.22 → 18.51 (+7.5%) | 18.23 → 21.84 (+19.8%) | 1.84 → 1.86 | 0.002884 → 0.002682 (-7.0%) |
| PNG 256 px | 38.86 → 37.55 (-3.4%) | 43.34 → 44.26 (+2.1%) | 4.56 → 3.28 | 0.001283 → 0.001320 (+2.9%) |
| WebP 256 px | 92.41 → 92.19 (-0.2%) | 110.44 → 99.62 (-9.8%) | 8.34 → 9.05 | 0.000536 → 0.000539 (+0.5%) |
| HEIC 256 px | 83.06 → 88.20 (+6.2%) | 99.47 → 108.69 (+9.3%) | 12.40 → 13.75 | 0.000605 → 0.000572 (-5.5%) |
| AVIF 256 px | 105.01 → 102.08 (-2.8%) | 114.34 → 113.06 (-1.1%) | 14.72 → 10.93 | 0.000637 → 0.000650 (+2.0%) |
| JPEG XL 256 px | 27.62 → 28.03 (+1.5%) | 35.55 → 32.30 (-9.1%) | 2.10 → 1.34 | 0.001790 → 0.001758 (-1.8%) |
| GIF 256 px | 0.99 → 0.89 (-10.1%) | 1.25 → 0.99 (-20.8%) | 0.27 → 0.31 | 0.052918 → 0.062184 (+17.5%) |
| Animated WebP 256 px | 3.60 → 3.90 (+8.2%) | 4.47 → 5.42 (+21.4%) | 0.46 → 0.48 | 0.010406 → 0.009602 (-7.7%) |
| APNG 256 px | 5.29 → 6.15 (+16.3%) | 6.07 → 8.05 (+32.7%) | 0.28 → 0.86 | 0.006992 → 0.006112 (-12.6%) |
| BMP 256 px | 4.77 → 5.96 (+25.1%) | 5.42 → 7.30 (+34.6%) | 0.44 → 1.43 | 0.010403 → 0.008728 (-16.1%) |
| GIF 800 x 600 | 1.40 → 1.43 (+2.5%) | 1.53 → 1.78 (+16.4%) | 0.25 → 0.33 | 4.271930 → 4.254244 (-0.4%) |
| Animated WebP 1080p | 8.80 → 11.18 (+27.1%) | 10.57 → 15.38 (+45.5%) | 0.57 → 2.11 | 2.840056 → 2.305670 (-18.8%) |
| APNG 1080p | 23.49 → 23.56 (+0.3%) | 36.51 → 27.69 (-24.2%) | 1.81 → 4.03 | 1.065725 → 1.084954 (+1.8%) |

### macOS 26 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 32.27 → 27.15 (-15.9%) | 35.55 → 32.30 (-9.1%) | 6.43 → 0.98 | 0.385049 → 0.442528 (+14.9%) |
| JPEG 24 MP progressive | 117.96 → 106.07 (-10.1%) | 128.06 → 110.16 (-14.0%) | 17.67 → 5.27 | 0.207990 → 0.226840 (+9.1%) |
| JPEG 48 MP baseline | 46.91 → 45.19 (-3.7%) | 51.80 → 49.03 (-5.3%) | 1.07 → 2.47 | 1.023765 → 1.065302 (+4.1%) |
| PNG 4 MP RGB | 4.17 → 3.54 (-15.0%) | 4.41 → 3.86 (-12.3%) | 0.35 → 0.10 | 0.965948 → 1.129621 (+16.9%) |
| PNG 12 MP RGBA | 33.02 → 30.38 (-8.0%) | 36.10 → 30.99 (-14.2%) | 3.04 → 1.22 | 0.366173 → 0.395642 (+8.0%) |
| WebP 4 MP lossless | 0.41 → 0.38 (-5.8%) | 1.05 → 0.45 (-57.5%) | 0.03 → 0.02 | 9.937746 → 10.517448 (+5.8%) |
| WebP 12 MP lossy | 66.16 → 65.44 (-1.1%) | 67.96 → 66.33 (-2.4%) | 2.98 → 3.73 | 0.181765 → 0.183973 (+1.2%) |
| HEIC 12 MP 8-bit | 51.53 → 51.41 (-0.2%) | 53.78 → 53.22 (-1.0%) | 3.78 → 2.93 | 0.234068 → 0.234243 (+0.1%) |
| HEIC 48 MP 10-bit | 213.84 → 211.63 (-1.0%) | 222.80 → 243.24 (+9.2%) | 5.24 → 5.69 | 0.224606 → 0.226966 (+1.1%) |
| AVIF 4 MP 8-bit | 75.76 → 87.51 (+15.5%) | 78.48 → 97.00 (+23.6%) | 1.91 → 16.17 | 0.052835 → 0.047107 (-10.8%) |
| AVIF 12 MP 10-bit | 146.56 → 145.68 (-0.6%) | 160.28 → 156.67 (-2.3%) | 6.80 → 6.74 | 0.082053 → 0.082545 (+0.6%) |
| JPEG XL 12 MP lossy | 13.55 → 13.65 (+0.7%) | 14.25 → 14.58 (+2.3%) | 0.20 → 0.31 | 0.886079 → 0.879822 (-0.7%) |
| JPEG XL 24 MP lossless | 17.00 → 17.34 (+2.0%) | 18.26 → 19.50 (+6.8%) | 0.12 → 1.43 | 1.411555 → 1.392504 (-1.3%) |
| BMP 12 MP | 3.18 → 2.85 (-10.4%) | 3.50 → 3.42 (-2.3%) | 0.77 → 0.22 | 3.973211 → 4.234074 (+6.6%) |
| BMP 48 MP | 10.21 → 10.21 (-0.0%) | 11.63 → 11.31 (-2.8%) | 0.25 → 0.48 | 4.704374 → 4.712687 (+0.2%) |
| JPEG 256 px | 16.40 → 16.47 (+0.4%) | 18.35 → 17.95 (-2.2%) | 0.82 → 0.31 | 0.003005 → 0.002986 (-0.6%) |
| PNG 256 px | 31.26 → 32.12 (+2.8%) | 38.58 → 34.20 (-11.4%) | 1.65 → 0.93 | 0.001576 → 0.001531 (-2.9%) |
| WebP 256 px | 68.36 → 70.16 (+2.6%) | 72.30 → 73.33 (+1.4%) | 5.18 → 6.30 | 0.000723 → 0.000706 (-2.4%) |
| HEIC 256 px | 53.82 → 62.34 (+15.8%) | 57.49 → 70.38 (+22.4%) | 6.95 → 18.17 | 0.000927 → 0.000843 (-9.1%) |
| AVIF 256 px | 82.10 → 88.62 (+7.9%) | 85.38 → 98.51 (+15.4%) | 6.69 → 15.87 | 0.000803 → 0.000760 (-5.3%) |
| JPEG XL 256 px | 16.51 → 16.02 (-3.0%) | 19.60 → 18.17 (-7.3%) | 1.65 → 1.67 | 0.003005 → 0.003099 (+3.1%) |
| GIF 256 px | 0.56 → 0.53 (-4.9%) | 0.78 → 0.58 (-25.2%) | 0.23 → 0.28 | 0.100250 → 0.111854 (+11.6%) |
| Animated WebP 256 px | 1.61 → 1.59 (-1.7%) | 2.06 → 1.95 (-5.7%) | 0.19 → 0.34 | 0.023158 → 0.024168 (+4.4%) |
| APNG 256 px | 3.93 → 4.01 (+1.9%) | 4.27 → 4.42 (+3.7%) | 0.21 → 0.53 | 0.009395 → 0.009338 (-0.6%) |
| BMP 256 px | 3.49 → 3.17 (-9.0%) | 3.95 → 3.88 (-1.7%) | 0.78 → 0.43 | 0.014725 → 0.015738 (+6.9%) |
| GIF 800 x 600 | 0.77 → 0.94 (+21.6%) | 0.90 → 1.05 (+16.1%) | 0.04 → 0.32 | 7.491961 → 6.750798 (-9.9%) |
| Animated WebP 1080p | 3.91 → 3.43 (-12.3%) | 5.15 → 4.20 (-18.4%) | 1.08 → 0.45 | 6.761541 → 7.370021 (+9.0%) |
| APNG 1080p | 15.65 → 14.99 (-4.2%) | 19.12 → 17.37 (-9.1%) | 3.12 → 1.77 | 1.642940 → 1.680644 (+2.3%) |

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.5.8) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52555859727)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.5.7 and skipped the update from 1.5.8.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.5.8-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.8/ClassicPhotoViewer-1.5.8-Windows-ARM64-source.zip) | 1858956 | `caa233b3eb9c7d8aae08bc8593f197f417084e81947482d3ba3f2e44f5b3b72f` |
| [ClassicPhotoViewer-1.5.8-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.8/ClassicPhotoViewer-1.5.8-Windows-x64-AMD64-source.zip) | 1859972 | `b5cf6bc46bdb0c0aafbcf1235a6e7395ff751812ae9dae1b642afc611c0d3d79` |
| [ClassicPhotoViewer-1.5.8-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.8/ClassicPhotoViewer-1.5.8-macOS-Apple-silicon-arm64-source.zip) | 1711095 | `5f922636281b7c1bba7a261374be803de48e3fbc8beb3a7b3763d6d47bc73bbe` |
| [ClassicPhotoViewer-1.5.8-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.8/ClassicPhotoViewer-1.5.8-macOS-Apple-silicon-arm64.pkg) | 6105754 | `24f43cf1a88e2ef20b1cf6b98753e9baab16e9ddd961aa810f63614366c0cb3c` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.8/ClassicPhotoViewerSetup-arm64.exe) | 13259776 | `2591aa25db356560cc2f8e453b70fde638b5d77185228752609bb9083926a1bc` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.8/ClassicPhotoViewerSetup.exe) | 13938688 | `6c539fa556afb86372fb1c6d5bbe229c28809891cb645f5f7009de9639ba72b9` |
