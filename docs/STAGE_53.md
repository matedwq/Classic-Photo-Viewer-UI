# 1.4.8 · Documents, HEIC and JPEG XL

[Stage 53 roadmap](ROADMAP_AFTER_1.4.0.md) · [Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.4.8) · [Production sources](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.4.8) · [Native document tests](../tests/stage53_tests.cpp)

Windows x64 (AMD64), Windows ARM64 and macOS on Apple silicon (arm64) share the native C++23 readers. The product adds no external codecs or rendering dependencies. The benchmark inputs, scoring and default CPV-2 selection are unchanged. System services still provide the window, installer and thumbnail integration.

## Measured impact

On the interleaved tests with generated files, opening HEIC and JPEG XL for the first time took less time on both Apple silicon hosts. The first 256 px thumbnails improved even when the previously rendered image was unavailable. The timings below are medians in ms from six independent processes per version using generated 12 MP images. They include the file read and exclude application launch. See [file measurements](#apple-silicon-file-and-thumbnail-latency) and [first display](#time-to-first-display) for the two different timing boundaries.

| macOS | Format | First open, 1.4.7 → 1.4.8 | First 256 px thumbnail, 1.4.7 → 1.4.8 |
| --- | --- | ---: | ---: |
| 15 | HEIC | 106.21 → 90.43 | 114.13 → 104.00 |
| 15 | JPEG XL | 66.05 → 32.28 | 59.04 → 35.76 |
| 26 | HEIC | 120.89 → 97.95 | 125.02 → 82.37 |
| 26 | JPEG XL | 45.05 → 29.64 | 51.45 → 30.90 |

The [public samples](#public-heic-and-jpeg-xl-files-on-macos-26) show a smaller effect. On macOS 26, geometric mean open time across eight HEIC files fell by 3.24% and across eight JPEG XL files by 3.17%. The initial 256 px thumbnail was 1.97% faster for HEIC and 4.90% slower for JPEG XL. The largest slowdown in the JPEG XL group was the first thumbnail of the bitdepth_8.jxl fixture (753.98 to 987.12 ms). The repeated request fell by 76.63% for HEIC and 99.81% for JPEG XL. The latter group fit the cache. Six of the eight initial JPEG XL thumbnails were slower. This remains a target for further work.

The biggest change was the generated 24 MP lossless JPEG XL. On macOS 15 its first open went from 270.31 to 42.89 ms and process peak memory from 383.88 to 108.97 MiB. This case benefits from both group output and long runs of predictable samples. The gain depends on the file. The same reader falls back to the general path when those conditions do not apply.

With the window ready, all four target files reached first display sooner on both systems. The reduction ranged from 0.45% to 87.27%. Launch results varied more. The first four command-line starts per version on macOS 15 showed a slowdown for the 12 MP JPEG XL (230.95 to 268.40 ms). The [20-start follow-up](#additional-launch-timings-on-macos-15) on a different runner measured 154.56 to 142.51 ms. On that runner the HEIC at 12 MP improved by only 1.55% and its p95 rose by 1.47%.

Across 15 still images on macOS 26, the geometric mean of command-line launches fell by 0.81% but pooled p95 rose by 28.65%. The CPV-2 animation score also fell by 6.3% there, with slower GIF and APNG playback. Repeated 256 px PNG requests on that host went from 0.36 to 0.47 ms. These measurements use hosted machines. They cannot establish the exact change on an individual Mac or distinguish small changes from scheduling noise.

In a separate Linux run of the [portable file code](#additional-public-files-through-the-portable-file-probe), 51 public JPEG XL inputs showed a 2.21% increase in open time and a 0.47% increase in first-thumbnail time. Repeated thumbnail requests improved on both formats.

## What changed

* **HEIC.** For a transform block with only a DC level, the HEVC reconstructor can carry a single dequantised value. It keeps both integer rounding stages and scaling-list handling. Transform skip, bypass, the 4×4 luma transform and coefficient inspection retain the general path. The decoder reuses block storage within a picture and checks overlap and missing samples with reductions. These changes also apply inside thumbnail decoding.
* **JPEG XL.** The Modular reader finishes independent single-pass, 8-bit sRGB groups in the final BGRA buffer when there is no global channel transform, blend, extra channel, profile or filter work. That avoids three full-frame integer planes. The prefix reader batches runs of zero differences only for an invariant predictor and stays within the current row. Plain 8×8 constant YCbCr blocks in eligible VarDCT images use one colour conversion, including clipped edge blocks. The general and scalar paths remain available.
* **Quick Look.** One recent bitmap can be reused after verifying the requested edge and the entire compressed input. The maximum retained input is 2 MiB for selected HEIF brands, 12 MiB for JPEG XL or 8 MiB for PNG. The bitmap limit is 4 MiB. Larger HEIF files keep the seekable path to embedded thumbnails. The [file tests](../tests/port_media_tests.cpp) include replacing file contents under the same name, size and timestamp. The image cache budget is unchanged. First-request latency and repeated-request latency are reported separately.
* **PDF and PostScript.** The PDF reader recognises additional Cyrillic, Greek and Latin glyph names, ligatures and AFII codes. Axial ramps are clipped in shading space. Nested radial ramps honour inner and outer extension, including reversed radii. EPS and PS can paint inline shading dictionaries and set fill and stroke opacity independently. The print reader interprets bounded drawing instructions and never executes arbitrary PostScript.
* **XPS.** Paths accept inline fill and stroke brushes and shared resources, including linear and radial gradients. Solid brush opacity combines with the colour alpha. Brush identifiers in the internal display list are generated locally.
* **DjVu and JBIG2.** The DjVu reader divides independent output rows among workers and counts aligned groups of eight mask samples in packed MMR scans. JBIG2 computes weighted black coverage once for the three grey channels. The original box areas and rounding are retained. Full resolution still uses the original bilevel samples.
* **EMF, WMF and DXF.** The metafile reader paints six hatch styles with transparent or opaque backgrounds and horizontal or vertical EMF rectangular gradients. DXF adds continuous hatch families, fill opacity and two-colour linear ramps inside boundary loops. Surface sampling uses drawing coordinates at the requested size.
* **Navigation.** Page Up and Page Down change pages. Arrows and navigation buttons change files. Windows retains compatible tiles while new ones are pending. macOS now reprojects the last rendered tiles during zoom, pan and resize until the replacement is ready. Shared edges are rounded to the same device coordinates. File, frame, page and rotation changes invalidate detail. A revision check prevents late workers from painting a previous view. The [AppKit self-test](../ports/macos-arm64/main.cpp) checks tile retention and invalidation for four orientations.

## Limits

Document fidelity depends on the available fonts, character maps and supported operators. A page can open with missing or approximate marks. Advanced text shaping, colour management, non-nested radial gradients, arbitrary PostScript programs, complex masks and some XPS resources remain incomplete. EMF triangle meshes, device-specific hatch spacing, DXF dash sequences and custom gradient shapes are outside the new paths. Scans can only show detail present in the source. The public replay checks the first image. It does not compare every page of every book. No decoder limit was raised to pass a test.

## Documents and scans

The [public replay](stage53-documents.jsonl) records the input URL, length and SHA-256, then the dimensions and BGRA fingerprints of the first image and thumbnails at 96, 128, 256, 512 and 1,024 px. The [probe](../tools/stage42_replay.cpp) requires the in-memory and seekable thumbnail paths to agree byte for byte at each size. A dash is an unavailable output. Where an output changed, the previous results are included. Formats come from the fixture lists. The files include incomplete documents and format tests, so the counts measure coverage of this corpus. They do not estimate the percentage of arbitrary files that will open.

| Format | Public files | First image, 1.4.7 → 1.4.8 | All five thumbnail sizes | Changed inputs | Lost outputs |
| --- | ---: | ---: | ---: | ---: | ---: |
| PDF | 2,047 | 1,891 → 1,892 | 1,891 → 1,892 | 6 | 0 |
| DjVu | 179 | 81 → 81 | 81 → 81 | 0 | 0 |
| EPS | 100 | 68 → 68 | 68 → 68 | 0 | 0 |
| PostScript | 230 | 40 → 40 | 40 → 40 | 0 | 0 |
| XPS | 100 | 99 → 99 | 99 → 99 | 10 | 0 |
| JBIG2 | 50 | 42 → 42 | 42 → 42 | 0 | 0 |
| EMF | 100 | 78 → 78 | 78 → 78 | 1 | 0 |
| WMF | 100 | 90 → 90 | 90 → 90 | 2 | 0 |
| DXF | 249 | 209 → 209 | 209 → 209 | 3 | 0 |
| Total | 3,155 | 2,598 → 2,599 | 2,598 → 2,599 | 22 | 0 |

The initial 3,008 inputs produced 2,547 first images in 1.4.7 and 2,548 in 1.4.8. The extra 147 DjVu inputs added 51 more in both builds. Of those 147, 72 rejected single-page files have external dictionary references and 23 rejected multipage containers carry a DJVM header. The reader does not fetch missing companion files. Across both lists, 556 inputs did not produce a first image. A second PDF gained 96, 128 and 256 px thumbnails only. No previously successful size was lost. A successful first page does not establish that every page or feature is reproduced.

The 22 changed records include six PDF, ten XPS, three DXF, two WMF and one EMF. The [native tests](../tests/stage53_tests.cpp) check coverage at a shading boundary, partial opacity, a transformed page region against a crop of the full render, XPS property elements and pattern spacing. The [font probe](../tools/stage53_pdf_font.cpp) checked eight glyph names against explicit Unicode values and compared fill, stroke and combined text painting with an external DejaVu Sans fixture. No font is bundled.

A separate offline Poppler comparison used the first page at matching dimensions, white background and mean absolute error across RGB channels on a 0–255 scale. Lower is closer. The external renderer is used only to measure deviations. Small differences include antialiasing. Colour spaces and composite gradients still have substantial errors on some pages.

| PDF SHA-256 prefix | Comparison size | 1.4.7 | 1.4.8 |
| --- | ---: | ---: | ---: |
| f71e22d12020 | 1191x1684 | 42.672 | 2.447 |
| f71e22d12020 | 181x256 | 44.417 | 5.147 |
| 3c6dfd684e8f | 1224x1584 | 81.327 | 81.327 |
| 3c6dfd684e8f | 198x256 | 70.973 | 62.203 |
| 5a55e75b09f2 | 400x400 | 0.104 | 0.0 |
| 5a55e75b09f2 | 256x256 | 0.101 | 0.0 |
| 7c7df480e9f1 | 1191x1684 | 8.618 | 8.616 |
| 7c7df480e9f1 | 181x256 | 5.947 | 5.948 |
| cdc90615abde | 198x256 | n/a | 95.789 |
| fa595b383aef | 1000x1000 | n/a | 0.131 |
| fa595b383aef | 256x256 | n/a | 0.499 |

The [native generator](../tools/stage53_scans.cpp) supplies another 100 standalone JBIG2 pages and 100 DjVu Smmr pages with controlled T.6 runs. Each was checked at full size and all five thumbnail sizes. All 1,200 dimensions and fingerprints matched 1.4.7. These are separate from the public files. The public JBIG2 set fell short of 100. The additional DjVu cases include indirect resources.

The [embedded scan check](stage53-jbig2-streams.jsonl) used 95 distinct JBIG2 segment streams inside the PDF set. For each record, find the parent PDF by its SHA-256 in the document manifest, take the specified byte interval starting at the zero-based offset, verify its SHA-256 and prepend the nine bytes `97 4a 42 32 0d 0a 1a 0a 03` for the sequential file probe. This supplies a container header without changing the segments. The full image and all five thumbnail sizes matched for the 73 supported streams. Both builds rejected the other 22, which include custom Huffman tables, context reuse, skipped halftone cells and incomplete data. These are format fixtures, separate from the count of standalone JBIG2 files.

## HEIC and JPEG XL output checks

A separate comparison on the two groups from the [compatibility corpus](../tests/compatibility_corpus.jsonl) found no changed dimensions, available outputs or BGRA fingerprints for any of the 287 inputs. The same in-memory and seekable checks cover 96 to 1,024 px. The strict full-image probe decoded 181 of 187 HEIC files and 91 of 100 JPEG XL files. Another HEIC exposes its base image through the viewer and produces all five thumbnails, so 182 HEIC files had thumbnail output. The other five HEIC and nine JPEG XL rejections matched their previous outcomes. These counts overlap the general compatibility run.

## Compatibility and release checks

* The [general compatibility corpus](../tests/compatibility_corpus.jsonl) contains 2,736 distinct inputs and 35,712,662,275 bytes. All checks matched the recorded expectations for the image or playback and 256 px thumbnail. The 2,718 displayed images and 2,718 thumbnails include partial images, base images and still posters. There are 25 partial images, four base images, two posters and 18 expected rejections.
* The [motion set](stage48-motion.jsonl) and [additional inputs](stage48-additional.jsonl) matched all 1,485 expected playback, loop and thumbnail outcomes. The [playback check](../tools/stage48_playback.cpp) covered 681 GIFs with 39,771 frames, 460 APNGs with 30,818 frames and 344 animated WebPs with 19,296 frames. APNG uses its animation player for the first frame, including files for which the still PNG reader declines the animation. Total frame count was 89,885.
* The [vector and additional animation replay](stage51-vectors.jsonl) matched all 1,443 records, including 1,000 SVG, 100 SVGZ, 46 SVG-SMIL, 113 Lottie, 100 TGS, 55 dotLottie, 12 JNG, nine MNG, five BPG and three FLIF. The [design set](stage52-artwork.jsonl) matched all 256 expected outcomes, including eight files with no usable page content.
* The [layered artwork set](stage52-layers.jsonl) contains 558 records. The replay also regenerated compressed XCF variants and Procreate files without saved composites. All 770 positive variants matched the recorded representation, sizes and BGRA fingerprints. The three expected rejections remained rejections.
* These are overlapping suites. The corpus runs used native Linux builds of the shared code. The table below counts registered test executions on each independent host. The separate timing and corpus runs are outside the CTest count.
* The platform jobs verify the native applications and architecture, run the registered tests, exercise 21 HEIF sequences and compare CPV-2 with the preceding version. They also verify scalar outputs and exercise CPV-3. Windows runs include setup, upgrade and removal logic, Explorer thumbnail integration, diagnostics and updater selection. Apple runs cover AppKit, the bundled Quick Look extension, four zoom orientations, the large-image path and a separate build of the exported source kit.
* This is hosted testing. It does not establish performance on every CPU, a physical Snapdragon or a cold filesystem. Manual Explorer and Finder sessions, a full in-place macOS installation and physical monitor response remain unverified. The Windows installers are unsigned. The macOS app and extension use ad hoc signatures. The installer is unsigned and has no Apple notarisation. Gatekeeper and local policy can affect installation and Quick Look availability.

## Native regression

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 205 | 0 |
| Windows ARM64 | 205 | 0 |
| macOS 15 arm64 | 201 | 0 |
| Linux x64 | 199 | 0 |
| Linux ARM64 | 199 | 0 |
| macOS 26 arm64 | 201 | 0 |
| **Total** | **1210** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

## Performance

The reference is 1.4.7. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.4.8. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | INTEL(R) XEON(R) PLATINUM 8573C | 15550.85 → 17214.08 (+10.7%) | 20070.53 → 21653.13 (+7.9%) | 52642.66 → 55050.40 (+4.6%) | 18017.92 → 19784.93 (+9.8%) | 584.56 → 538.29 (-7.9%) |
| Windows ARM64 | Cobalt 200 | 28081.49 → 32061.72 (+14.2%) | 33931.90 → 36973.11 (+9.0%) | 153608.40 → 158260.30 (+3.0%) | 33918.22 → 38151.17 (+12.5%) | 594.68 → 546.14 (-8.2%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 28103.46 → 31556.80 (+12.3%) | 33123.70 → 39682.88 (+19.8%) | 121602.36 → 132088.29 (+8.6%) | 33015.02 → 37196.91 (+12.7%) | 1041.59 → 813.00 (-21.9%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 36030.37 → 39818.97 (+10.5%) | 40741.94 → 45549.68 (+11.8%) | 152515.60 → 142865.44 (-6.3%) | 42129.29 → 45798.76 (+8.7%) | 1088.81 → 907.66 (-16.6%) |

## Apple silicon file and thumbnail latency

The [interleaved comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52263689378) uses the [desktop file interfaces](../tools/stage25_mac_io.cpp) in fresh processes. The four generated CPV-2 files are identical for both versions. No input generation, comparison, process start or drawing time is in these measurements. OS cache stays on. For each file the two builds alternate in a balanced order with six processes per version. The HEVC, JPEG XL and Quick Look changes in this run are identical to the release. Later changes to document readers and window drawing are covered in the full run.

Each cell shows 1.4.7 → 1.4.8 in milliseconds unless noted. First open includes reading the file. Repeat uses the next five opens in the same process. A 64 MiB decoded-image budget means the large files generally require another decode. The first thumbnail measurement at each size is a cache miss. Repeat times include rereading and comparing the complete compressed file before returning a cached bitmap. A new Quick Look process or another file can prevent reuse.

### macOS 15

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 106.21 → 90.43 (-14.85%) | 143.37 → 110.08 (-23.22%) | 0.0883 → 0.0831 (-5.90%) | 188.03 → 179.07 (-4.77%) |
| HEIC 48 MP, 10-bit | 508.34 → 375.55 (-26.12%) | 613.70 → 459.63 (-25.10%) | 518.6410 → 385.6010 (-25.65%) | 356.52 → 356.47 (-0.01%) |
| JPEG XL 12 MP, VarDCT | 66.05 → 32.28 (-51.12%) | 87.54 → 42.36 (-51.61%) | 0.1651 → 0.1835 (+11.20%) | 130.62 → 125.92 (-3.60%) |
| JPEG XL 24 MP, Modular | 270.31 → 42.89 (-84.13%) | 379.02 → 74.70 (-80.29%) | 244.1180 → 34.1493 (-86.01%) | 383.88 → 108.97 (-71.61%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 109.12 → 87.33 (-19.97%) | 141.67 → 117.52 (-17.05%) | 108.5110 → 0.0161 (-99.99%) | 134.1900 → 0.0751 (-99.94%) |
| HEIC 12 MP, 8-bit | 128 | 105.41 → 82.61 (-21.63%) | 130.87 → 91.42 (-30.14%) | 114.1190 → 0.0160 (-99.99%) | 134.0945 → 0.0732 (-99.95%) |
| HEIC 12 MP, 8-bit | 256 | 114.13 → 104.00 (-8.88%) | 136.19 → 116.55 (-14.42%) | 112.0870 → 0.0169 (-99.98%) | 129.4335 → 0.0691 (-99.95%) |
| HEIC 12 MP, 8-bit | 512 | 100.13 → 85.01 (-15.10%) | 106.34 → 109.47 (+2.95%) | 110.7715 → 0.0290 (-99.97%) | 141.8225 → 0.1379 (-99.90%) |
| HEIC 12 MP, 8-bit | 1024 | 127.79 → 87.43 (-31.58%) | 134.33 → 108.58 (-19.17%) | 119.7530 → 0.2746 (-99.77%) | 150.9265 → 0.3700 (-99.75%) |
| JPEG XL 12 MP, VarDCT | 96 | 49.49 → 32.56 (-34.21%) | 70.00 → 53.82 (-23.11%) | 58.1296 → 0.0834 (-99.86%) | 75.8417 → 0.1824 (-99.76%) |
| JPEG XL 12 MP, VarDCT | 128 | 57.17 → 33.00 (-42.28%) | 59.57 → 39.67 (-33.41%) | 52.1155 → 0.0862 (-99.83%) | 65.6300 → 0.1779 (-99.73%) |
| JPEG XL 12 MP, VarDCT | 256 | 59.04 → 35.76 (-39.44%) | 90.55 → 58.48 (-35.42%) | 53.3223 → 0.0457 (-99.91%) | 69.8580 → 0.2872 (-99.59%) |
| JPEG XL 12 MP, VarDCT | 512 | 52.27 → 32.60 (-37.64%) | 79.61 → 47.82 (-39.94%) | 51.9421 → 0.1417 (-99.73%) | 67.0189 → 0.2995 (-99.55%) |
| JPEG XL 12 MP, VarDCT | 1024 | 68.69 → 46.07 (-32.94%) | 74.36 → 72.25 (-2.83%) | 63.4791 → 0.3818 (-99.40%) | 83.9480 → 0.9858 (-98.83%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### macOS 26

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 120.89 → 97.95 (-18.97%) | 269.99 → 168.10 (-37.74%) | 0.1227 → 0.0870 (-29.12%) | 140.94 → 136.52 (-3.14%) |
| HEIC 48 MP, 10-bit | 421.27 → 331.60 (-21.29%) | 592.16 → 474.58 (-19.86%) | 385.4165 → 303.0065 (-21.38%) | 346.66 → 346.61 (-0.02%) |
| JPEG XL 12 MP, VarDCT | 45.05 → 29.64 (-34.21%) | 56.69 → 32.98 (-41.83%) | 0.1729 → 0.1642 (-5.04%) | 108.42 → 111.16 (+2.52%) |
| JPEG XL 24 MP, Modular | 284.86 → 44.28 (-84.45%) | 436.39 → 86.81 (-80.11%) | 236.4530 → 30.2492 (-87.21%) | 383.08 → 108.34 (-71.72%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 132.72 → 79.20 (-40.32%) | 162.87 → 93.62 (-42.52%) | 115.3910 → 0.0238 (-99.98%) | 133.3375 → 0.1043 (-99.92%) |
| HEIC 12 MP, 8-bit | 128 | 126.58 → 76.12 (-39.87%) | 181.50 → 88.62 (-51.17%) | 113.2765 → 0.0430 (-99.96%) | 121.5125 → 0.1189 (-99.90%) |
| HEIC 12 MP, 8-bit | 256 | 125.02 → 82.37 (-34.11%) | 147.31 → 99.51 (-32.45%) | 118.8645 → 0.0216 (-99.98%) | 171.3650 → 0.1251 (-99.93%) |
| HEIC 12 MP, 8-bit | 512 | 114.01 → 67.95 (-40.40%) | 137.99 → 106.72 (-22.66%) | 115.7615 → 0.0556 (-99.95%) | 135.0370 → 0.3684 (-99.73%) |
| HEIC 12 MP, 8-bit | 1024 | 119.86 → 71.41 (-40.42%) | 144.80 → 121.18 (-16.31%) | 127.8040 → 0.1201 (-99.91%) | 174.9495 → 0.2154 (-99.88%) |
| JPEG XL 12 MP, VarDCT | 96 | 45.87 → 24.25 (-47.14%) | 52.11 → 35.02 (-32.79%) | 49.5016 → 0.0479 (-99.90%) | 53.9940 → 0.1448 (-99.73%) |
| JPEG XL 12 MP, VarDCT | 128 | 53.69 → 23.38 (-56.46%) | 86.02 → 28.51 (-66.86%) | 50.7722 → 0.0408 (-99.92%) | 58.1357 → 0.1357 (-99.77%) |
| JPEG XL 12 MP, VarDCT | 256 | 51.45 → 30.90 (-39.94%) | 56.15 → 38.98 (-30.58%) | 48.7543 → 0.0419 (-99.91%) | 55.3975 → 0.1676 (-99.70%) |
| JPEG XL 12 MP, VarDCT | 512 | 54.56 → 24.92 (-54.33%) | 63.48 → 31.55 (-50.30%) | 52.8000 → 0.0752 (-99.86%) | 63.1850 → 0.2885 (-99.54%) |
| JPEG XL 12 MP, VarDCT | 1024 | 62.06 → 34.02 (-45.19%) | 77.74 → 50.26 (-35.35%) | 55.9615 → 0.1838 (-99.67%) | 63.8199 → 0.4753 (-99.26%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### Public HEIC and JPEG XL files on macOS 26

The [separate run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52273729301) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 274.30 → 255.19 (-6.97%) | 10.89 → 11.13 (+2.20%) | 13.3261 → 0.2364 (-98.23%) |
| HEIC 381c81913d9f | 8000×6000 | 1097.38 → 1127.20 (+2.72%) | 1146.22 → 1188.54 (+3.69%) | 1257.7500 → 1185.3050 (-5.76%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 315.17 → 307.69 (-2.37%) | 307.17 → 279.70 (-8.94%) | 306.4855 → 0.2478 (-99.92%) |
| HEIC d4ca85af5574 | 4032×3024 | 715.51 → 716.00 (+0.07%) | 10.87 → 11.59 (+6.60%) | 9.9858 → 11.4902 (+15.06%) |
| HEIC 183072b6bdb7 | 3024×4032 | 1209.86 → 1268.06 (+4.81%) | 1241.34 → 1183.05 (-4.70%) | 1219.1750 → 1125.5600 (-7.68%) |
| HEIC 4a604f5f28de | 3000×4000 | 174.72 → 141.23 (-19.17%) | 4.77 → 5.08 (+6.38%) | 6.9356 → 4.2028 (-39.40%) |
| HEIC 6a185aa94b51 | 7008×4672 | 3087.49 → 2871.98 (-6.98%) | 172.43 → 159.94 (-7.24%) | 158.9795 → 159.5475 (+0.36%) |
| HEIC 7d677d740f93 | 3024×4032 | 751.28 → 784.84 (+4.47%) | 804.58 → 709.44 (-11.82%) | 699.6565 → 711.6670 (+1.72%) |
| JXL 69d2f377330a | 2268×1512 | 959.09 → 853.35 (-11.02%) | 879.38 → 790.87 (-10.06%) | 909.7150 → 1.5244 (-99.83%) |
| JXL e1772c603a30 | 2268×1512 | 910.51 → 985.70 (+8.26%) | 753.98 → 987.12 (+30.92%) | 821.2895 → 1.1239 (-99.86%) |
| JXL a30abf0a98a7 | 2268×1512 | 870.09 → 780.17 (-10.33%) | 739.15 → 778.21 (+5.29%) | 820.0650 → 1.0840 (-99.87%) |
| JXL b86339533a63 | 2268×1512 | 799.44 → 800.98 (+0.19%) | 819.30 → 789.58 (-3.63%) | 759.4210 → 1.2863 (-99.83%) |
| JXL f626d866323d | 2268×1512 | 700.80 → 606.71 (-13.43%) | 675.85 → 693.38 (+2.59%) | 637.8890 → 1.4917 (-99.77%) |
| JXL fc2f06a2c3ef | 2268×1512 | 262.09 → 221.27 (-15.58%) | 32.17 → 32.40 (+0.72%) | 48.5091 → 0.2282 (-99.53%) |
| JXL 9ecb01bed20c | 2268×1512 | 251.36 → 266.52 (+6.03%) | 237.05 → 249.94 (+5.44%) | 245.4615 → 0.3442 (-99.86%) |
| JXL 0ff5da49a712 | 2268×1512 | 178.91 → 206.21 (+15.26%) | 176.20 → 198.53 (+12.68%) | 168.4450 → 0.3728 (-99.78%) |
| **HEIC geometric mean** | 8 inputs | 653.55 → 632.40 (-3.24%) | 116.64 → 114.34 (-1.97%) | 121.7400 → 28.4449 (-76.63%) |
| **JXL geometric mean** | 8 inputs | 515.89 → 499.55 (-3.17%) | 371.73 → 389.96 (+4.90%) | 395.2235 → 0.7539 (-99.81%) |

### Additional public files through the portable file probe

This separate timing pass covers all 188 public files in the two groups with a strict full image and a longer side above 256 px. The [C++ file probe](../tools/stage53_files.cpp) was built with the Mac port’s portable file and thumbnail code on Linux x64. There are no AppKit or Finder timings in this table. For each file, two processes per version ran in the order 1.4.7, 1.4.8, 1.4.8, 1.4.7. Each used a verified local copy and reported the first open, first 256 px thumbnail and one immediate repeat. Disk caches were enabled. Image and thumbnail dimensions, pixel CRCs and the thumbnail alpha flag matched within every quartet. All repeated thumbnails matched the first byte for byte. In the [HEIF sequence set](stage46-heif.jsonl), bird_burst.heic, 14.heic and 15.heic have a 1,280×720 primary item and a 640×360 playback track. The viewer selects the track in both releases. The still-image probe selects the primary item in both.

The [per-file data](stage53-photo-times.jsonl) uses the SHA-256 keys of the compatibility corpus. In each record, image lists the full width, height and CRC followed by thumbnail width, height, alpha flag and CRC. The two measurements for each version list open time, first thumbnail time, repeated thumbnail time and peak RSS in KiB. Times in ms are geometric means across files of the two-run means per file. The table also shows the number of inputs with a lower first-open or first-thumbnail time. This set includes small images and cases with embedded thumbnails, so it does not have the same profile as generated benchmark images.

| Input | Files | First open | First 256 px | Repeat 256 px | Faster opens | Faster first thumbnails |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| HEIC | 137 | 102.304 → 99.826 (-2.42%) | 64.332 → 62.000 (-3.62%) | 60.784 → 1.208 (-98.01%) | 79 | 75 |
| JPEG XL | 51 | 166.980 → 170.675 (+2.21%) | 138.300 → 138.943 (+0.47%) | 138.920 → 0.175 (-99.87%) | 26 | 23 |

## Time to first display

The [test entry point](../tools/stage52_paint.cpp) calls the original AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The [run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52265328539) uses a disposable checkout. The release contains no timing entry point. The command-line test supplies a file at process entry. The deferred test supplies the name through a test environment variable and requests the file immediately after AppKit finishes launching. Earlier tests which passed the file on the command line could let AppKit request it ahead of the test callback. This version checks that there has been no earlier request. Compare versions within this run. It reports both the total time and the portion after the request. The ready-window test pumps the event loop for 350 ms before requesting the first file. For each scenario and input, eight fresh processes run in a balanced order. Each cell gives the median of four times in ms per version. Timing starts inside the C++ entry point and ends when the AppKit display call returns. The filesystem cache stays enabled. This excludes earlier loader work and physical monitor latency.

The summary is the geometric mean of 15 per-file medians. A separate pooled p95 uses the nearest rank across the 60 individual times per build and scenario. The additional GIF row covers its first frame and stays outside both aggregates. Lower times are better.

### macOS 15 arm64

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 209.95 → 195.23 (-7.01%) | 251.81 → 263.02 (+4.45%) | 70.80 → 68.23 (-3.63%) | 45.54 → 54.28 (+19.19%) |
| JPEG 24 MP progressive | 248.19 → 234.06 (-5.69%) | 419.73 → 502.75 (+19.78%) | 256.65 → 270.66 (+5.46%) | 172.12 → 166.51 (-3.26%) |
| JPEG 48 MP baseline | 207.52 → 218.49 (+5.29%) | 240.26 → 239.11 (-0.48%) | 77.35 → 92.81 (+19.98%) | 62.73 → 86.08 (+37.22%) |
| PNG 4 MP RGB | 184.56 → 187.20 (+1.43%) | 227.15 → 198.34 (-12.68%) | 50.65 → 42.16 (-16.76%) | 8.52 → 9.94 (+16.59%) |
| PNG 12 MP RGBA | 194.30 → 197.20 (+1.49%) | 174.37 → 173.85 (-0.30%) | 45.47 → 45.91 (+0.98%) | 46.56 → 50.16 (+7.74%) |
| WebP 4 MP lossless | 215.84 → 198.27 (-8.14%) | 186.89 → 165.39 (-11.50%) | 37.90 → 46.68 (+23.15%) | 5.99 → 4.94 (-17.56%) |
| WebP 12 MP lossy | 248.10 → 302.91 (+22.09%) | 243.10 → 253.85 (+4.42%) | 103.04 → 99.18 (-3.75%) | 111.38 → 135.90 (+22.01%) |
| HEIC 12 MP 8-bit | 288.97 → 289.26 (+0.10%) | 279.25 → 263.03 (-5.81%) | 122.77 → 115.84 (-5.64%) | 155.88 → 126.51 (-18.84%) |
| HEIC 48 MP 10-bit | 677.43 → 518.16 (-23.51%) | 657.35 → 551.45 (-16.11%) | 516.45 → 403.89 (-21.80%) | 607.78 → 471.07 (-22.49%) |
| AVIF 4 MP 8-bit | 231.76 → 245.78 (+6.05%) | 286.63 → 302.36 (+5.49%) | 143.48 → 138.03 (-3.80%) | 127.08 → 138.88 (+9.28%) |
| AVIF 12 MP 10-bit | 429.07 → 372.18 (-13.26%) | 386.40 → 393.42 (+1.82%) | 250.91 → 257.58 (+2.66%) | 235.76 → 216.81 (-8.04%) |
| JPEG XL 12 MP lossy | 230.95 → 268.40 (+16.21%) | 225.02 → 192.95 (-14.25%) | 72.78 → 52.01 (-28.54%) | 57.34 → 29.88 (-47.88%) |
| JPEG XL 24 MP lossless | 409.49 → 216.05 (-47.24%) | 426.13 → 210.81 (-50.53%) | 287.63 → 67.18 (-76.65%) | 360.21 → 45.84 (-87.27%) |
| GIF 800 x 600 | 226.68 → 225.25 (-0.63%) | 193.11 → 181.17 (-6.18%) | 44.67 → 44.51 (-0.36%) | 4.80 → 4.16 (-13.33%) |
| BMP 12 MP | 225.57 → 233.41 (+3.48%) | 197.38 → 192.45 (-2.50%) | 49.90 → 48.16 (-3.48%) | 25.08 → 28.84 (+14.97%) |
| BMP 48 MP | 257.18 → 277.33 (+7.84%) | 213.81 → 219.41 (+2.62%) | 57.15 → 58.93 (+3.10%) | 41.72 → 39.65 (-4.96%) |
| **Geometric mean** | 264.89 → 253.38 (-4.34%) | 274.37 → 256.35 (-6.57%) | 103.69 → 91.25 (-12.00%) | 72.47 → 61.79 (-14.73%) |
| **Pooled p95** | 621.31 → 474.38 (-23.65%) | 584.55 → 551.50 (-5.65%) | 454.36 → 373.58 (-17.78%) | 590.89 → 437.43 (-25.97%) |

The 64 launches with a command-line file generated 64 open requests in 1.4.7 and 64 in 1.4.8. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

### macOS 26 arm64

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 472.24 → 475.46 (+0.68%) | 786.41 → 784.05 (-0.30%) | 232.23 → 185.38 (-20.17%) | 103.63 → 136.86 (+32.06%) |
| JPEG 24 MP progressive | 468.75 → 542.21 (+15.67%) | 878.09 → 930.34 (+5.95%) | 480.07 → 415.30 (-13.49%) | 317.71 → 334.89 (+5.41%) |
| JPEG 48 MP baseline | 683.11 → 607.80 (-11.02%) | 2037.34 → 2498.45 (+22.63%) | 472.41 → 523.26 (+10.76%) | 405.44 → 383.26 (-5.47%) |
| PNG 4 MP RGB | 425.19 → 449.44 (+5.70%) | 573.75 → 476.56 (-16.94%) | 130.36 → 111.91 (-14.15%) | 58.14 → 66.04 (+13.58%) |
| PNG 12 MP RGBA | 499.48 → 515.85 (+3.28%) | 502.37 → 569.12 (+13.29%) | 169.10 → 171.27 (+1.28%) | 125.36 → 121.97 (-2.70%) |
| WebP 4 MP lossless | 397.36 → 400.77 (+0.86%) | 456.98 → 415.78 (-9.02%) | 119.52 → 107.01 (-10.47%) | 45.88 → 43.02 (-6.23%) |
| WebP 12 MP lossy | 411.58 → 455.53 (+10.68%) | 506.45 → 521.29 (+2.93%) | 175.20 → 243.12 (+38.76%) | 151.36 → 188.03 (+24.23%) |
| HEIC 12 MP 8-bit | 468.67 → 442.83 (-5.51%) | 540.74 → 467.52 (-13.54%) | 223.69 → 209.05 (-6.54%) | 179.32 → 148.91 (-16.96%) |
| HEIC 48 MP 10-bit | 1712.72 → 1422.37 (-16.95%) | 2231.08 → 2114.69 (-5.22%) | 917.06 → 671.53 (-26.77%) | 774.50 → 771.01 (-0.45%) |
| AVIF 4 MP 8-bit | 368.37 → 374.67 (+1.71%) | 748.06 → 630.51 (-15.71%) | 253.46 → 262.08 (+3.40%) | 133.23 → 127.76 (-4.10%) |
| AVIF 12 MP 10-bit | 508.89 → 549.85 (+8.05%) | 660.42 → 685.91 (+3.86%) | 342.83 → 415.02 (+21.06%) | 257.79 → 293.26 (+13.76%) |
| JPEG XL 12 MP lossy | 412.72 → 379.74 (-7.99%) | 469.87 → 449.13 (-4.41%) | 199.74 → 170.20 (-14.79%) | 94.36 → 71.28 (-24.46%) |
| JPEG XL 24 MP lossless | 585.19 → 485.36 (-17.06%) | 852.22 → 575.69 (-32.45%) | 546.47 → 228.18 (-58.24%) | 340.06 → 163.11 (-52.03%) |
| GIF 800 x 600 | 369.40 → 362.56 (-1.85%) | 382.84 → 372.38 (-2.73%) | 94.30 → 97.03 (+2.89%) | 18.98 → 21.26 (+12.00%) |
| BMP 12 MP | 390.62 → 405.02 (+3.69%) | 417.28 → 455.20 (+9.09%) | 157.98 → 140.15 (-11.29%) | 66.90 → 70.39 (+5.22%) |
| BMP 48 MP | 488.47 → 501.71 (+2.71%) | 616.08 → 633.10 (+2.76%) | 311.86 → 339.98 (+9.02%) | 235.76 → 225.13 (-4.51%) |
| **Geometric mean** | 505.93 → 501.82 (-0.81%) | 709.06 → 684.77 (-3.43%) | 265.76 → 241.88 (-8.99%) | 163.74 → 157.46 (-3.84%) |
| **Pooled p95** | 864.51 → 1112.22 (+28.65%) | 2249.10 → 2184.28 (-2.88%) | 736.53 → 652.38 (-11.43%) | 602.13 → 517.54 (-14.05%) |

The 64 launches with a command-line file generated 64 open requests in 1.4.7 and 64 in 1.4.8. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

### Additional launch timings on macOS 15

The initial four launches for each build gave mixed results. In particular, JPEG XL at 12 MP opened faster through the file reader but took longer to reach the first display on macOS 15 in the command-line test. The [follow-up run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52267654849) repeated that scenario on another hosted runner. It used the same four HEIC and JPEG XL files, with 20 new processes per file and version, in five blocks of eight launches. Every launch made one request. The display dimensions and pixel CRC matched in all 160 launches. Times are in ms. The p95 here is observation 19 out of 20 in ascending order.

| Input | Median | p95 | SD |
| --- | ---: | ---: | ---: |
| HEIC 12 MP | 143.86 → 141.63 (-1.55%) | 147.22 → 149.37 (+1.47%) | 3.23 → 5.43 (+68.48%) |
| HEIC 48 MP | 419.38 → 343.43 (-18.11%) | 435.00 → 377.95 (-13.12%) | 15.97 → 20.71 (+29.66%) |
| JPEG XL 12 MP | 154.56 → 142.51 (-7.80%) | 194.32 → 161.13 (-17.08%) | 12.77 → 7.63 (-40.24%) |
| JPEG XL 24 MP | 291.91 → 149.92 (-48.64%) | 322.98 → 152.27 (-52.86%) | 14.40 → 6.80 (-52.74%) |

## Opening files through the Apple viewer

The [file probe](../tools/stage25_mac_io.cpp) opens each input through the viewer’s native Media constructor. Each case ran in both orders, one alternating group per input. This is a different measurement from decoding the entire in-memory CPV-2 suite or starting the viewer and drawing through AppKit. Times are in ms. SD is the population standard deviation across four run medians. The repeated p95 is the mean of the slowest of five opens in each run.

### macOS 15 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 58.30 → 51.29 (-12.0%) | 0.49 → 0.51 (+4.8%) | 0.82 → 0.65 (-20.4%) | 0.04 → 0.05 |
| JPEG 24 MP progressive | 135.13 → 143.36 (+6.1%) | 143.76 → 137.12 (-4.6%) | 155.91 → 149.56 (-4.1%) | 6.65 → 5.52 |
| JPEG 48 MP baseline | 63.54 → 64.42 (+1.4%) | 62.40 → 61.89 (-0.8%) | 64.48 → 69.25 (+7.4%) | 6.65 → 6.73 |
| PNG 4 MP RGB | 11.94 → 11.61 (-2.8%) | 0.07 → 0.07 (+2.1%) | 0.11 → 0.14 (+28.3%) | 0.01 → 0.02 |
| PNG 12 MP RGBA | 31.13 → 33.32 (+7.1%) | 0.69 → 0.69 (-0.2%) | 0.75 → 0.97 (+28.7%) | 0.04 → 0.03 |
| WebP 4 MP lossless | 6.23 → 7.98 (+28.2%) | 0.16 → 0.17 (+6.9%) | 0.27 → 0.26 (-2.1%) | 0.04 → 0.06 |
| WebP 12 MP lossy | 83.24 → 86.43 (+3.8%) | 0.19 → 0.22 (+16.0%) | 0.27 → 1.15 (+322.4%) | 0.03 → 0.05 |
| HEIC 12 MP 8-bit | 98.42 → 80.12 (-18.6%) | 0.08 → 0.08 (+7.1%) | 0.10 → 0.11 (+11.2%) | 0.01 → 0.03 |
| HEIC 48 MP 10-bit | 423.11 → 304.49 (-28.0%) | 395.02 → 306.47 (-22.4%) | 448.74 → 341.60 (-23.9%) | 26.09 → 31.58 |
| AVIF 4 MP 8-bit | 123.94 → 124.81 (+0.7%) | 0.10 → 0.09 (-5.3%) | 0.19 → 0.13 (-30.5%) | 0.03 → 0.05 |
| AVIF 12 MP 10-bit | 233.33 → 218.12 (-6.5%) | 0.17 → 0.16 (-4.7%) | 0.24 → 0.30 (+22.7%) | 0.03 → 0.03 |
| JPEG XL 12 MP lossy | 45.72 → 28.36 (-38.0%) | 0.16 → 0.15 (-1.5%) | 0.36 → 0.33 (-10.4%) | 0.03 → 0.03 |
| JPEG XL 24 MP lossless | 283.55 → 42.46 (-85.0%) | 229.13 → 34.30 (-85.0%) | 293.13 → 40.56 (-86.2%) | 23.57 → 4.04 |
| BMP 12 MP | 19.73 → 12.00 (-39.2%) | 6.82 → 7.06 (+3.6%) | 7.58 → 7.86 (+3.7%) | 0.41 → 1.80 |
| BMP 48 MP | 68.13 → 45.43 (-33.3%) | 33.46 → 29.58 (-11.6%) | 38.24 → 34.62 (-9.5%) | 5.41 → 9.15 |

### macOS 26 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 83.72 → 81.54 (-2.6%) | 0.43 → 0.50 (+16.9%) | 0.66 → 0.91 (+39.1%) | 0.11 → 0.21 |
| JPEG 24 MP progressive | 228.01 → 253.04 (+11.0%) | 181.16 → 174.77 (-3.5%) | 259.91 → 218.90 (-15.8%) | 48.38 → 47.21 |
| JPEG 48 MP baseline | 105.22 → 165.71 (+57.5%) | 82.94 → 76.05 (-8.3%) | 107.88 → 101.52 (-5.9%) | 31.46 → 25.69 |
| PNG 4 MP RGB | 20.38 → 14.84 (-27.2%) | 0.11 → 0.11 (+5.6%) | 0.16 → 0.14 (-8.6%) | 0.04 → 0.05 |
| PNG 12 MP RGBA | 47.13 → 57.09 (+21.1%) | 0.80 → 0.72 (-9.5%) | 1.28 → 1.71 (+33.7%) | 0.14 → 0.18 |
| WebP 4 MP lossless | 12.61 → 7.31 (-42.0%) | 0.16 → 0.18 (+7.8%) | 0.27 → 0.26 (-4.5%) | 0.04 → 0.06 |
| WebP 12 MP lossy | 112.94 → 101.79 (-9.9%) | 0.24 → 0.23 (-5.1%) | 0.52 → 0.44 (-15.3%) | 0.09 → 0.05 |
| HEIC 12 MP 8-bit | 105.23 → 70.99 (-32.5%) | 0.09 → 0.09 (-1.4%) | 0.18 → 0.11 (-39.7%) | 0.01 → 0.01 |
| HEIC 48 MP 10-bit | 355.65 → 257.04 (-27.7%) | 294.31 → 216.55 (-26.4%) | 311.29 → 244.16 (-21.6%) | 15.87 → 3.32 |
| AVIF 4 MP 8-bit | 109.97 → 110.93 (+0.9%) | 0.07 → 0.07 (-6.0%) | 0.09 → 0.09 (-9.8%) | 0.00 → 0.01 |
| AVIF 12 MP 10-bit | 230.92 → 246.47 (+6.7%) | 0.16 → 0.17 (+8.2%) | 0.22 → 0.25 (+11.9%) | 0.01 → 0.03 |
| JPEG XL 12 MP lossy | 58.46 → 30.59 (-47.7%) | 0.14 → 0.13 (-4.8%) | 0.23 → 0.17 (-26.9%) | 0.01 → 0.01 |
| JPEG XL 24 MP lossless | 298.75 → 38.78 (-87.0%) | 208.14 → 22.37 (-89.3%) | 230.23 → 24.82 (-89.2%) | 18.75 → 2.87 |
| BMP 12 MP | 10.51 → 24.96 (+137.4%) | 4.83 → 4.87 (+0.8%) | 5.29 → 5.61 (+6.1%) | 0.42 → 0.81 |
| BMP 48 MP | 36.72 → 74.33 (+102.4%) | 17.55 → 16.91 (-3.6%) | 21.00 → 20.24 (-3.6%) | 1.92 → 1.26 |

### macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.4.7 → 1.4.8. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 | 1685.4 → 1254.2 (-25.59%) | 872.7 → 578.6 (-33.70%) | 381.7 → 241.6 (-36.71%) | 2026.2 → 1265.8 (-37.53%) |
| macOS 26 | 1816.2 → 1535.4 (-15.46%) | 791.1 → 513.7 (-35.07%) | 355.9 → 226.7 (-36.31%) | 1872.1 → 1234.3 (-34.07%) |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The HEIC and AVIF thumbnail cases are 12 MP and 4 MP respectively, both 8-bit. JPEG XL is 12 MP lossy. The labels correspond to CPV-2 inputs 4, 7, 9 and 11. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | PNG 96 px | 29.81 → 30.69 (+3.0%) | 0.45 → 0.39 (-14.5%) | 0.68 → 0.62 (-8.6%) | 0.12 → 0.05 |
| macOS 15 arm64 | PNG 128 px | 28.62 → 29.86 (+4.3%) | 0.39 → 0.41 (+5.0%) | 0.60 → 0.65 (+8.9%) | 0.03 → 0.07 |
| macOS 15 arm64 | PNG 256 px | 28.98 → 29.84 (+3.0%) | 0.42 → 0.43 (+3.1%) | 0.65 → 0.67 (+3.7%) | 0.05 → 0.04 |
| macOS 15 arm64 | PNG 512 px | 29.00 → 28.93 (-0.2%) | 0.52 → 0.46 (-10.2%) | 0.74 → 0.68 (-8.7%) | 0.13 → 0.05 |
| macOS 15 arm64 | PNG 1024 px | 30.59 → 30.66 (+0.2%) | 0.78 → 0.77 (-2.3%) | 0.95 → 1.02 (+6.4%) | 0.16 → 0.11 |
| macOS 15 arm64 | HEIC 96 px | 105.80 → 75.98 (-28.2%) | 94.8437 → 0.0250 (-99.974%) | 107.45 → 0.13 (-99.9%) | 12.25 → 0.02 |
| macOS 15 arm64 | HEIC 128 px | 94.76 → 74.33 (-21.6%) | 90.1212 → 0.0173 (-99.981%) | 99.8792 → 0.0901 (-99.910%) | 2.74 → 0.00 |
| macOS 15 arm64 | HEIC 256 px | 90.99 → 70.74 (-22.3%) | 93.8736 → 0.0165 (-99.982%) | 124.0613 → 0.0959 (-99.923%) | 7.83 → 0.00 |
| macOS 15 arm64 | HEIC 512 px | 87.78 → 72.05 (-17.9%) | 97.8698 → 0.0299 (-99.969%) | 105.56 → 0.14 (-99.9%) | 17.47 → 0.00 |
| macOS 15 arm64 | HEIC 1024 px | 101.92 → 73.21 (-28.2%) | 104.78 → 0.24 (-99.8%) | 112.87 → 0.31 (-99.7%) | 17.87 → 0.04 |
| macOS 15 arm64 | AVIF 96 px | 114.46 → 113.93 (-0.5%) | 115.52 → 111.74 (-3.3%) | 119.13 → 115.26 (-3.3%) | 11.76 → 14.31 |
| macOS 15 arm64 | AVIF 128 px | 118.20 → 112.72 (-4.6%) | 120.48 → 110.21 (-8.5%) | 129.38 → 116.43 (-10.0%) | 23.22 → 13.35 |
| macOS 15 arm64 | AVIF 256 px | 115.90 → 119.21 (+2.9%) | 119.39 → 117.57 (-1.5%) | 142.64 → 138.84 (-2.7%) | 12.08 → 21.77 |
| macOS 15 arm64 | AVIF 512 px | 133.92 → 113.28 (-15.4%) | 124.08 → 110.77 (-10.7%) | 135.87 → 127.31 (-6.3%) | 20.11 → 12.59 |
| macOS 15 arm64 | AVIF 1024 px | 125.66 → 133.02 (+5.9%) | 122.73 → 127.10 (+3.6%) | 128.71 → 133.04 (+3.4%) | 19.95 → 22.68 |
| macOS 15 arm64 | JPEG XL 96 px | 51.49 → 26.98 (-47.6%) | 51.4999 → 0.0741 (-99.856%) | 65.16 → 0.21 (-99.7%) | 5.17 → 0.03 |
| macOS 15 arm64 | JPEG XL 128 px | 50.35 → 26.70 (-47.0%) | 50.9232 → 0.0380 (-99.925%) | 56.64 → 0.18 (-99.7%) | 3.01 → 0.00 |
| macOS 15 arm64 | JPEG XL 256 px | 48.49 → 28.20 (-41.9%) | 46.1943 → 0.0389 (-99.916%) | 52.12 → 0.26 (-99.5%) | 2.96 → 0.00 |
| macOS 15 arm64 | JPEG XL 512 px | 54.23 → 27.86 (-48.6%) | 49.9828 → 0.0520 (-99.896%) | 54.54 → 0.19 (-99.6%) | 2.12 → 0.00 |
| macOS 15 arm64 | JPEG XL 1024 px | 62.79 → 36.72 (-41.5%) | 59.91 → 0.38 (-99.4%) | 64.85 → 0.63 (-99.0%) | 1.99 → 0.06 |
| macOS 26 arm64 | PNG 96 px | 44.30 → 50.20 (+13.3%) | 0.33 → 0.40 (+22.8%) | 0.62 → 0.65 (+5.0%) | 0.03 → 0.10 |
| macOS 26 arm64 | PNG 128 px | 48.10 → 46.61 (-3.1%) | 0.41 → 0.32 (-23.2%) | 0.69 → 0.52 (-24.6%) | 0.06 → 0.05 |
| macOS 26 arm64 | PNG 256 px | 50.66 → 52.83 (+4.3%) | 0.36 → 0.47 (+29.1%) | 1.04 → 0.84 (-19.1%) | 0.06 → 0.18 |
| macOS 26 arm64 | PNG 512 px | 46.18 → 54.64 (+18.3%) | 0.39 → 0.66 (+68.4%) | 0.60 → 1.36 (+127.0%) | 0.05 → 0.29 |
| macOS 26 arm64 | PNG 1024 px | 53.06 → 54.92 (+3.5%) | 0.79 → 0.84 (+5.4%) | 1.24 → 1.31 (+5.3%) | 0.44 → 0.10 |
| macOS 26 arm64 | HEIC 96 px | 78.45 → 53.04 (-32.4%) | 78.0996 → 0.0153 (-99.980%) | 88.9055 → 0.0860 (-99.903%) | 5.22 → 0.00 |
| macOS 26 arm64 | HEIC 128 px | 71.55 → 51.47 (-28.1%) | 75.9064 → 0.0178 (-99.977%) | 89.1070 → 0.0801 (-99.910%) | 3.65 → 0.00 |
| macOS 26 arm64 | HEIC 256 px | 81.00 → 56.15 (-30.7%) | 80.0678 → 0.0189 (-99.976%) | 89.6436 → 0.0876 (-99.902%) | 6.00 → 0.00 |
| macOS 26 arm64 | HEIC 512 px | 81.28 → 54.64 (-32.8%) | 81.2055 → 0.0296 (-99.964%) | 91.58 → 0.20 (-99.8%) | 6.93 → 0.00 |
| macOS 26 arm64 | HEIC 1024 px | 80.60 → 61.47 (-23.7%) | 86.1437 → 0.0904 (-99.895%) | 96.36 → 0.21 (-99.8%) | 7.95 → 0.02 |
| macOS 26 arm64 | AVIF 96 px | 96.47 → 104.17 (+8.0%) | 99.39 → 101.17 (+1.8%) | 109.75 → 109.68 (-0.1%) | 6.00 → 4.35 |
| macOS 26 arm64 | AVIF 128 px | 103.27 → 99.93 (-3.2%) | 104.93 → 104.13 (-0.8%) | 112.32 → 120.68 (+7.5%) | 9.95 → 9.29 |
| macOS 26 arm64 | AVIF 256 px | 113.48 → 102.04 (-10.1%) | 104.17 → 101.79 (-2.3%) | 121.51 → 119.45 (-1.7%) | 12.56 → 9.95 |
| macOS 26 arm64 | AVIF 512 px | 108.60 → 108.82 (+0.2%) | 104.65 → 115.88 (+10.7%) | 118.99 → 122.05 (+2.6%) | 6.60 → 21.71 |
| macOS 26 arm64 | AVIF 1024 px | 105.81 → 111.09 (+5.0%) | 111.08 → 113.64 (+2.3%) | 132.89 → 136.85 (+3.0%) | 10.69 → 10.99 |
| macOS 26 arm64 | JPEG XL 96 px | 42.77 → 22.80 (-46.7%) | 46.5001 → 0.0742 (-99.840%) | 56.22 → 0.15 (-99.7%) | 11.18 → 0.04 |
| macOS 26 arm64 | JPEG XL 128 px | 40.43 → 22.57 (-44.2%) | 38.7697 → 0.0555 (-99.857%) | 46.59 → 0.17 (-99.6%) | 0.42 → 0.03 |
| macOS 26 arm64 | JPEG XL 256 px | 48.83 → 24.43 (-50.0%) | 43.3580 → 0.0412 (-99.905%) | 52.33 → 0.15 (-99.7%) | 5.46 → 0.00 |
| macOS 26 arm64 | JPEG XL 512 px | 46.33 → 22.10 (-52.3%) | 46.3818 → 0.0845 (-99.818%) | 53.45 → 0.22 (-99.6%) | 11.26 → 0.06 |
| macOS 26 arm64 | JPEG XL 1024 px | 48.37 → 27.72 (-42.7%) | 47.83 → 0.16 (-99.7%) | 53.48 → 0.77 (-98.6%) | 2.68 → 0.06 |

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. Throughput is in GPix/s. Both versions report the recorded rate directly in this unit. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 59.28 → 59.01 (-0.5%) | 62.96 → 59.32 (-5.8%) | 0.32 → 0.23 | 0.202440 → 0.203371 (+0.5%) |
| JPEG 24 MP progressive | 229.33 → 224.89 (-1.9%) | 235.57 → 237.43 (+0.8%) | 2.79 → 0.55 | 0.104668 → 0.106720 (+2.0%) |
| JPEG 48 MP baseline | 150.21 → 150.61 (+0.3%) | 160.36 → 155.47 (-3.1%) | 0.20 → 1.11 | 0.319555 → 0.318727 (-0.3%) |
| PNG 4 MP RGB | 14.60 → 14.47 (-0.9%) | 14.89 → 14.60 (-1.9%) | 0.01 → 0.10 | 0.273894 → 0.276502 (+1.0%) |
| PNG 12 MP RGBA | 79.81 → 79.54 (-0.3%) | 84.23 → 80.26 (-4.7%) | 0.06 → 0.23 | 0.150363 → 0.150875 (+0.3%) |
| WebP 4 MP lossless | 8.42 → 8.09 (-3.9%) | 8.68 → 8.20 (-5.5%) | 0.31 → 0.06 | 0.475585 → 0.494366 (+3.9%) |
| WebP 12 MP lossy | 131.45 → 125.92 (-4.2%) | 135.92 → 129.15 (-5.0%) | 6.46 → 0.10 | 0.091512 → 0.095297 (+4.1%) |
| HEIC 12 MP 8-bit | 141.22 → 116.33 (-17.6%) | 148.07 → 117.30 (-20.8%) | 0.11 → 0.29 | 0.084976 → 0.103159 (+21.4%) |
| HEIC 48 MP 10-bit | 612.41 → 517.95 (-15.4%) | 617.67 → 526.61 (-14.7%) | 6.06 → 1.23 | 0.078386 → 0.092673 (+18.2%) |
| AVIF 4 MP 8-bit | 230.99 → 187.14 (-19.0%) | 235.34 → 191.59 (-18.6%) | 39.19 → 0.54 | 0.017830 → 0.021374 (+19.9%) |
| AVIF 12 MP 10-bit | 413.66 → 409.44 (-1.0%) | 435.51 → 430.86 (-1.1%) | 1.69 → 2.33 | 0.029010 → 0.029309 (+1.0%) |
| JPEG XL 12 MP lossy | 64.56 → 42.94 (-33.5%) | 76.02 → 43.64 (-42.6%) | 0.31 → 0.26 | 0.185883 → 0.279454 (+50.3%) |
| JPEG XL 24 MP lossless | 296.34 → 100.69 (-66.0%) | 302.14 → 114.27 (-62.2%) | 2.15 → 1.09 | 0.080991 → 0.238389 (+194.3%) |
| BMP 12 MP | 16.69 → 16.52 (-1.0%) | 17.16 → 17.29 (+0.7%) | 0.02 → 0.18 | 0.719159 → 0.726464 (+1.0%) |
| BMP 48 MP | 66.66 → 66.30 (-0.5%) | 68.51 → 68.34 (-0.2%) | 0.22 → 0.17 | 0.720056 → 0.724034 (+0.6%) |
| JPEG 256 px | 18.45 → 18.17 (-1.5%) | 18.57 → 18.60 (+0.1%) | 0.03 → 0.03 | 0.002664 → 0.002705 (+1.5%) |
| PNG 256 px | 52.22 → 51.72 (-1.0%) | 52.90 → 53.83 (+1.7%) | 0.54 → 0.08 | 0.000941 → 0.000950 (+1.0%) |
| WebP 256 px | 133.13 → 132.92 (-0.2%) | 138.13 → 138.46 (+0.2%) | 0.29 → 0.34 | 0.000369 → 0.000370 (+0.2%) |
| HEIC 256 px | 149.15 → 123.53 (-17.2%) | 152.92 → 131.19 (-14.2%) | 0.38 → 0.48 | 0.000330 → 0.000398 (+20.7%) |
| AVIF 256 px | 196.86 → 189.25 (-3.9%) | 201.07 → 197.35 (-1.8%) | 1.44 → 0.13 | 0.000333 → 0.000346 (+4.0%) |
| JPEG XL 256 px | 72.50 → 49.57 (-31.6%) | 82.80 → 50.43 (-39.1%) | 1.34 → 0.00 | 0.000678 → 0.000992 (+46.2%) |
| GIF 256 px | 1.91 → 1.86 (-2.2%) | 2.02 → 1.89 (-6.2%) | 0.04 → 0.01 | 0.025779 → 0.026356 (+2.2%) |
| Animated WebP 256 px | 15.88 → 15.07 (-5.1%) | 17.33 → 15.87 (-8.4%) | 0.91 → 0.04 | 0.002330 → 0.002447 (+5.0%) |
| APNG 256 px | 10.44 → 10.00 (-4.2%) | 10.94 → 10.57 (-3.3%) | 0.47 → 0.06 | 0.003539 → 0.003686 (+4.1%) |
| BMP 256 px | 11.02 → 10.88 (-1.3%) | 11.37 → 11.18 (-1.7%) | 0.50 → 0.01 | 0.004471 → 0.004519 (+1.1%) |
| GIF 800 x 600 | 4.90 → 4.56 (-7.0%) | 5.34 → 4.77 (-10.7%) | 0.26 → 0.09 | 1.179455 → 1.264883 (+7.2%) |
| Animated WebP 1080p | 43.01 → 39.96 (-7.1%) | 47.39 → 41.37 (-12.7%) | 2.71 → 0.09 | 0.580868 → 0.622725 (+7.2%) |
| APNG 1080p | 39.89 → 40.14 (+0.6%) | 41.85 → 42.30 (+1.1%) | 0.28 → 0.04 | 0.623762 → 0.619980 (-0.6%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 52.49 → 52.58 (+0.2%) | 54.39 → 54.25 (-0.3%) | 0.12 → 0.19 | 0.228600 → 0.228245 (-0.2%) |
| JPEG 24 MP progressive | 137.29 → 137.70 (+0.3%) | 138.80 → 141.58 (+2.0%) | 1.16 → 0.90 | 0.174819 → 0.174299 (-0.3%) |
| JPEG 48 MP baseline | 69.08 → 69.24 (+0.2%) | 70.65 → 70.93 (+0.4%) | 0.47 → 0.45 | 0.694884 → 0.693248 (-0.2%) |
| PNG 4 MP RGB | 7.90 → 7.87 (-0.4%) | 8.16 → 7.94 (-2.7%) | 0.11 → 0.05 | 0.506175 → 0.508349 (+0.4%) |
| PNG 12 MP RGBA | 48.22 → 48.51 (+0.6%) | 49.19 → 48.93 (-0.5%) | 0.37 → 0.77 | 0.248894 → 0.247415 (-0.6%) |
| WebP 4 MP lossless | 2.12 → 2.12 (-0.0%) | 2.16 → 2.14 (-1.2%) | 0.02 → 0.00 | 1.884774 → 1.885326 (+0.0%) |
| WebP 12 MP lossy | 74.27 → 74.22 (-0.1%) | 75.50 → 74.76 (-1.0%) | 0.22 → 0.14 | 0.161565 → 0.161683 (+0.1%) |
| HEIC 12 MP 8-bit | 104.62 → 73.98 (-29.3%) | 105.66 → 76.98 (-27.1%) | 0.73 → 0.77 | 0.114708 → 0.162219 (+41.4%) |
| HEIC 48 MP 10-bit | 426.89 → 311.47 (-27.0%) | 430.00 → 314.16 (-26.9%) | 3.33 → 1.38 | 0.112447 → 0.154112 (+37.1%) |
| AVIF 4 MP 8-bit | 129.37 → 133.48 (+3.2%) | 129.56 → 134.45 (+3.8%) | 0.31 → 1.79 | 0.030920 → 0.029971 (-3.1%) |
| AVIF 12 MP 10-bit | 256.81 → 257.87 (+0.4%) | 259.58 → 258.18 (-0.5%) | 0.37 → 0.09 | 0.046727 → 0.046534 (-0.4%) |
| JPEG XL 12 MP lossy | 33.80 → 17.77 (-47.4%) | 34.64 → 18.12 (-47.7%) | 0.01 → 0.10 | 0.355000 → 0.675149 (+90.2%) |
| JPEG XL 24 MP lossless | 139.91 → 27.33 (-80.5%) | 140.71 → 27.77 (-80.3%) | 0.28 → 0.66 | 0.171541 → 0.878603 (+412.2%) |
| BMP 12 MP | 5.12 → 4.60 (-10.3%) | 5.28 → 4.70 (-10.9%) | 0.45 → 0.03 | 2.359911 → 2.611548 (+10.7%) |
| BMP 48 MP | 18.98 → 19.62 (+3.3%) | 20.87 → 20.53 (-1.6%) | 0.24 → 1.00 | 2.529143 → 2.453271 (-3.0%) |
| JPEG 256 px | 16.24 → 16.51 (+1.7%) | 16.34 → 16.61 (+1.7%) | 0.13 → 0.16 | 0.003027 → 0.002977 (-1.6%) |
| PNG 256 px | 45.71 → 46.38 (+1.5%) | 46.25 → 46.68 (+0.9%) | 0.18 → 0.05 | 0.001075 → 0.001060 (-1.4%) |
| WebP 256 px | 77.78 → 78.39 (+0.8%) | 80.45 → 81.60 (+1.4%) | 0.08 → 0.52 | 0.000632 → 0.000627 (-0.8%) |
| HEIC 256 px | 111.81 → 81.67 (-27.0%) | 113.10 → 83.29 (-26.4%) | 0.04 → 0.75 | 0.000440 → 0.000602 (+36.9%) |
| AVIF 256 px | 134.43 → 136.26 (+1.4%) | 134.62 → 136.65 (+1.5%) | 0.06 → 0.77 | 0.000488 → 0.000481 (-1.3%) |
| JPEG XL 256 px | 36.12 → 20.08 (-44.4%) | 37.16 → 20.54 (-44.7%) | 0.14 → 0.10 | 0.001361 → 0.002448 (+79.9%) |
| GIF 256 px | 0.82 → 0.81 (-0.8%) | 0.89 → 0.89 (+0.3%) | 0.16 → 0.12 | 0.062689 → 0.062084 (-1.0%) |
| Animated WebP 256 px | 5.82 → 5.82 (-0.0%) | 6.01 → 6.29 (+4.7%) | 0.02 → 0.01 | 0.006333 → 0.006334 (+0.0%) |
| APNG 256 px | 6.11 → 6.05 (-1.0%) | 6.38 → 6.26 (-1.8%) | 0.04 → 0.02 | 0.006036 → 0.006094 (+1.0%) |
| BMP 256 px | 5.58 → 5.56 (-0.3%) | 5.68 → 5.66 (-0.2%) | 0.24 → 0.01 | 0.008824 → 0.008833 (+0.1%) |
| GIF 800 x 600 | 1.63 → 1.47 (-10.0%) | 1.76 → 1.65 (-6.3%) | 0.09 → 0.04 | 3.548393 → 3.931561 (+10.8%) |
| Animated WebP 1080p | 9.76 → 9.91 (+1.6%) | 9.91 → 10.18 (+2.7%) | 0.01 → 0.03 | 2.549992 → 2.510987 (-1.5%) |
| APNG 1080p | 21.20 → 21.17 (-0.2%) | 21.33 → 21.44 (+0.5%) | 0.00 → 0.03 | 1.173573 → 1.175487 (+0.2%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 42.91 → 45.89 (+7.0%) | 48.24 → 54.78 (+13.6%) | 3.74 → 0.83 | 0.281764 → 0.261555 (-7.2%) |
| JPEG 24 MP progressive | 158.98 → 157.80 (-0.7%) | 176.58 → 195.41 (+10.7%) | 18.95 → 6.11 | 0.153192 → 0.152322 (-0.6%) |
| JPEG 48 MP baseline | 81.72 → 82.23 (+0.6%) | 107.63 → 105.27 (-2.2%) | 13.53 → 8.53 | 0.606788 → 0.589975 (-2.8%) |
| PNG 4 MP RGB | 5.06 → 5.87 (+16.1%) | 5.42 → 6.41 (+18.3%) | 0.65 → 0.27 | 0.803686 → 0.682833 (-15.0%) |
| PNG 12 MP RGBA | 39.30 → 37.27 (-5.2%) | 45.63 → 40.88 (-10.4%) | 9.81 → 4.88 | 0.321882 → 0.327345 (+1.7%) |
| WebP 4 MP lossless | 2.43 → 2.54 (+4.4%) | 2.94 → 2.89 (-1.8%) | 0.31 → 0.12 | 1.669265 → 1.578479 (-5.4%) |
| WebP 12 MP lossy | 83.64 → 80.85 (-3.3%) | 90.36 → 89.10 (-1.4%) | 9.22 → 5.98 | 0.145257 → 0.149205 (+2.7%) |
| HEIC 12 MP 8-bit | 103.50 → 74.26 (-28.2%) | 134.07 → 81.01 (-39.6%) | 17.85 → 7.05 | 0.119322 → 0.163143 (+36.7%) |
| HEIC 48 MP 10-bit | 474.58 → 330.57 (-30.3%) | 623.02 → 366.67 (-41.1%) | 49.57 → 29.50 | 0.102180 → 0.146402 (+43.3%) |
| AVIF 4 MP 8-bit | 123.41 → 125.73 (+1.9%) | 142.43 → 152.74 (+7.2%) | 10.28 → 15.99 | 0.032635 → 0.032351 (-0.9%) |
| AVIF 12 MP 10-bit | 244.90 → 255.49 (+4.3%) | 277.21 → 294.92 (+6.4%) | 12.07 → 13.13 | 0.049124 → 0.047092 (-4.1%) |
| JPEG XL 12 MP lossy | 36.10 → 23.73 (-34.3%) | 42.45 → 27.98 (-34.1%) | 3.35 → 2.51 | 0.335081 → 0.511577 (+52.7%) |
| JPEG XL 24 MP lossless | 220.31 → 34.82 (-84.2%) | 245.26 → 42.26 (-82.8%) | 12.90 → 7.07 | 0.109320 → 0.725620 (+563.8%) |
| BMP 12 MP | 7.49 → 6.73 (-10.2%) | 10.15 → 10.00 (-1.5%) | 0.48 → 1.26 | 1.609454 → 1.850035 (+14.9%) |
| BMP 48 MP | 29.93 → 29.56 (-1.2%) | 64.74 → 36.97 (-42.9%) | 1.62 → 4.96 | 1.608604 → 1.670504 (+3.8%) |
| JPEG 256 px | 19.94 → 18.78 (-5.8%) | 22.15 → 21.43 (-3.2%) | 3.53 → 1.29 | 0.002536 → 0.002630 (+3.7%) |
| PNG 256 px | 33.73 → 31.55 (-6.4%) | 50.06 → 35.08 (-29.9%) | 5.22 → 4.78 | 0.001492 → 0.001590 (+6.6%) |
| WebP 256 px | 96.47 → 88.68 (-8.1%) | 111.21 → 97.15 (-12.6%) | 14.13 → 7.48 | 0.000521 → 0.000558 (+7.2%) |
| HEIC 256 px | 119.77 → 89.90 (-24.9%) | 139.59 → 102.67 (-26.4%) | 24.01 → 3.87 | 0.000425 → 0.000548 (+28.9%) |
| AVIF 256 px | 132.80 → 109.39 (-17.6%) | 159.41 → 129.16 (-19.0%) | 27.36 → 10.60 | 0.000511 → 0.000604 (+18.2%) |
| JPEG XL 256 px | 46.26 → 22.64 (-51.1%) | 55.13 → 27.01 (-51.0%) | 7.19 → 1.55 | 0.001093 → 0.002181 (+99.5%) |
| GIF 256 px | 1.11 → 0.87 (-21.6%) | 2.77 → 1.08 (-61.1%) | 0.50 → 0.22 | 0.054365 → 0.060644 (+11.5%) |
| Animated WebP 256 px | 5.12 → 4.90 (-4.3%) | 6.66 → 5.65 (-15.1%) | 0.58 → 0.39 | 0.007300 → 0.007566 (+3.6%) |
| APNG 256 px | 6.18 → 5.86 (-5.2%) | 7.94 → 6.93 (-12.7%) | 0.68 → 0.93 | 0.006043 → 0.006426 (+6.4%) |
| BMP 256 px | 5.35 → 4.05 (-24.2%) | 6.34 → 4.47 (-29.4%) | 1.53 → 0.94 | 0.009837 → 0.012790 (+30.0%) |
| GIF 800 x 600 | 2.27 → 1.78 (-21.9%) | 2.90 → 2.19 (-24.4%) | 0.33 → 0.25 | 2.582653 → 3.306612 (+28.0%) |
| Animated WebP 1080p | 13.99 → 19.14 (+36.8%) | 16.27 → 32.34 (+98.7%) | 1.75 → 11.04 | 1.807251 → 1.630353 (-9.8%) |
| APNG 1080p | 22.57 → 19.21 (-14.9%) | 24.69 → 21.83 (-11.6%) | 3.66 → 1.63 | 1.136718 → 1.304796 (+14.8%) |

### macOS 26 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 38.74 → 38.82 (+0.2%) | 46.06 → 49.69 (+7.9%) | 2.80 → 3.03 | 0.311546 → 0.310834 (-0.2%) |
| JPEG 24 MP progressive | 123.95 → 131.14 (+5.8%) | 144.79 → 145.35 (+0.4%) | 7.28 → 15.48 | 0.194284 → 0.185319 (-4.6%) |
| JPEG 48 MP baseline | 55.95 → 55.96 (+0.0%) | 62.94 → 67.41 (+7.1%) | 1.30 → 5.49 | 0.858411 → 0.867093 (+1.0%) |
| PNG 4 MP RGB | 4.62 → 5.40 (+16.7%) | 4.86 → 6.94 (+42.7%) | 0.56 → 1.34 | 0.879625 → 0.784590 (-10.8%) |
| PNG 12 MP RGBA | 32.28 → 35.30 (+9.4%) | 36.26 → 40.02 (+10.4%) | 0.99 → 3.22 | 0.372063 → 0.343000 (-7.8%) |
| WebP 4 MP lossless | 1.52 → 1.60 (+5.1%) | 1.64 → 2.10 (+28.1%) | 0.05 → 0.13 | 2.627710 → 2.513055 (-4.4%) |
| WebP 12 MP lossy | 74.49 → 75.27 (+1.0%) | 84.32 → 85.18 (+1.0%) | 3.89 → 5.59 | 0.161537 → 0.160315 (-0.8%) |
| HEIC 12 MP 8-bit | 81.36 → 61.50 (-24.4%) | 90.88 → 70.49 (-22.4%) | 8.67 → 7.89 | 0.149150 → 0.198433 (+33.0%) |
| HEIC 48 MP 10-bit | 323.07 → 271.50 (-16.0%) | 355.49 → 296.59 (-16.6%) | 22.23 → 60.78 | 0.149322 → 0.185134 (+24.0%) |
| AVIF 4 MP 8-bit | 106.26 → 116.77 (+9.9%) | 129.25 → 138.84 (+7.4%) | 1.16 → 20.35 | 0.037648 → 0.035318 (-6.2%) |
| AVIF 12 MP 10-bit | 208.20 → 230.31 (+10.6%) | 224.03 → 261.01 (+16.5%) | 14.49 → 45.18 | 0.057927 → 0.054038 (-6.7%) |
| JPEG XL 12 MP lossy | 37.36 → 18.60 (-50.2%) | 47.67 → 22.91 (-51.9%) | 4.18 → 3.42 | 0.325267 → 0.666773 (+105.0%) |
| JPEG XL 24 MP lossless | 196.23 → 21.70 (-88.9%) | 213.34 → 26.02 (-87.8%) | 15.06 → 3.50 | 0.123004 → 1.135512 (+823.2%) |
| BMP 12 MP | 3.57 → 3.67 (+2.9%) | 4.19 → 6.38 (+52.2%) | 0.57 → 1.09 | 3.471965 → 3.535088 (+1.8%) |
| BMP 48 MP | 12.44 → 13.36 (+7.4%) | 13.65 → 14.76 (+8.1%) | 1.73 → 0.73 | 3.940612 → 3.604715 (-8.5%) |
| JPEG 256 px | 18.51 → 19.07 (+3.0%) | 20.53 → 20.70 (+0.8%) | 1.90 → 4.19 | 0.002681 → 0.002682 (+0.0%) |
| PNG 256 px | 37.40 → 35.42 (-5.3%) | 42.69 → 42.42 (-0.6%) | 7.60 → 6.63 | 0.001366 → 0.001432 (+4.8%) |
| WebP 256 px | 78.80 → 81.71 (+3.7%) | 86.20 → 93.78 (+8.8%) | 8.64 → 8.21 | 0.000631 → 0.000607 (-3.8%) |
| HEIC 256 px | 85.27 → 69.92 (-18.0%) | 100.21 → 76.45 (-23.7%) | 10.17 → 10.83 | 0.000584 → 0.000720 (+23.2%) |
| AVIF 256 px | 107.53 → 113.23 (+5.3%) | 120.56 → 134.57 (+11.6%) | 8.03 → 14.23 | 0.000613 → 0.000588 (-4.1%) |
| JPEG XL 256 px | 41.05 → 20.24 (-50.7%) | 68.61 → 23.79 (-65.3%) | 2.50 → 1.76 | 0.001202 → 0.002448 (+103.7%) |
| GIF 256 px | 0.71 → 0.55 (-22.3%) | 0.82 → 0.64 (-21.7%) | 0.26 → 0.14 | 0.078900 → 0.094895 (+20.3%) |
| Animated WebP 256 px | 3.31 → 3.57 (+8.0%) | 3.73 → 4.24 (+13.5%) | 0.19 → 0.46 | 0.011185 → 0.010497 (-6.1%) |
| APNG 256 px | 4.55 → 4.39 (-3.7%) | 5.26 → 5.35 (+1.6%) | 0.59 → 0.17 | 0.008216 → 0.008418 (+2.5%) |
| BMP 256 px | 4.17 → 3.97 (-4.7%) | 5.97 → 5.08 (-14.8%) | 0.40 → 0.56 | 0.011894 → 0.012621 (+6.1%) |
| GIF 800 x 600 | 1.50 → 1.73 (+15.1%) | 1.86 → 2.12 (+14.4%) | 0.08 → 0.16 | 3.842155 → 3.355880 (-12.7%) |
| Animated WebP 1080p | 11.67 → 11.89 (+1.8%) | 13.14 → 13.39 (+1.9%) | 0.55 → 1.49 | 2.136275 → 2.130383 (-0.3%) |
| APNG 1080p | 19.73 → 20.68 (+4.8%) | 21.83 → 23.48 (+7.6%) | 1.42 → 1.65 | 1.267625 → 1.210553 (-4.5%) |

## Navigation in large folders

The [folder test](../tools/stage53_folder.cpp) populates a separate temporary folder for each run with 10,000 supported file names in eight formats, 1,000 unsupported files and 100 directories named like images. The files are empty. The test measures the native selectors without file decoding. It checks both neighbours, wraparound in both directions and list updates after insertion and rename. Windows may reuse its directory index while the change watch remains valid. The Mac reader scans the folder and keeps the two nearest entries.

The [job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52269840495) runs the two versions twice each in balanced order. In milliseconds, the first column is the mean first lookup, followed by the median and nearest-rank p95 of the 80 following lookups per version. The last column averages the first lookup after each change. Neither selector changed in this release. The two x64 first lookups were 31 and 61 ms in the earlier build and 5 and 388 ms in the new one. The Windows ARM64 results also include a 241 ms outlier in the previous version. These first lookups are too variable to establish a change in performance.

| Host | First | Following | Following p95 | After change |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 45.9708 → 196.6217 | 0.0009 → 0.0012 | 0.0014 → 0.0022 | 4.3283 → 4.2996 |
| Windows ARM64 | 123.0132 → 19.4544 | 0.0010 → 0.0010 | 0.0013 → 0.0012 | 4.1341 → 3.9923 |
| macOS 26 arm64 | 22.6863 → 23.8698 | 22.9599 → 23.6593 | 30.9763 → 33.3105 | 28.5113 → 22.8444 |

## Large raster and animation checks

The [large raster test](../tests/large_raster_tests.cpp) streams generated 24-bit BMP input. The table shows a single 256 px thumbnail request per size and version in ms. Maximum read size did not increase and stayed at or below 510,000 bytes. The same suite verifies full-size crops, an overview and viewport access. These single timings indicate scale and can vary substantially.

| Host | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 53.68 → 54.34 | 73.53 → 73.20 | 125.24 → 121.58 | 242.14 → 242.01 |
| Windows ARM64 | 53.96 → 54.73 | 61.62 → 61.52 | 91.21 → 91.31 | 182.08 → 182.85 |
| macOS 15 arm64 | 33.51 → 34.93 | 42.20 → 42.46 | 71.95 → 85.12 | 141.15 → 150.48 |
| macOS 26 arm64 | 37.27 → 34.58 | 44.40 → 42.11 | 84.89 → 71.71 | 146.18 → 136.06 |

The [frame test](../tests/stage28_render.cpp) times in-memory rendering. Each value in ms is the average of the two per-run medians. Pixel fingerprints matched in every rendering, focus and colour probe. This measures rendering cost separately from playback pacing.

| Host | GIF | APNG | WebP | SVG motion | Lottie motion |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.216 → 0.215 | 0.227 → 0.226 | 0.520 → 0.513 | 1.119 → 1.213 | 0.417 → 0.422 |
| Windows ARM64 | 0.276 → 0.277 | 0.107 → 0.106 | 0.358 → 0.354 | 0.680 → 0.684 | 0.047 → 0.047 |
| macOS 15 arm64 | 0.332 → 0.320 | 0.104 → 0.091 | 0.280 → 0.282 | 0.487 → 0.504 | 0.065 → 0.080 |
| macOS 26 arm64 | 0.326 → 0.317 | 0.086 → 0.082 | 0.301 → 0.297 | 0.557 → 0.500 | 0.080 → 0.075 |

In the [Apple surface test](../tests/stage34_apple.cpp), the animation player advances through 12 GIF frames. The test retains the first 12 surfaces across 16 further loops, releases the player and verifies all retained pixels. Values are the median of four per-run medians and of four per-run maxima, in ms per loop.

| Host | Median | Maximum |
| --- | ---: | ---: |
| macOS 15 arm64 | 0.641 → 0.579 | 1.183 → 1.236 |
| macOS 26 arm64 | 0.596 → 0.635 | 1.008 → 1.393 |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.4.7 → 1.4.8 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 72.91 → 69.95 | 65.04 → 66.78 | 72.42 → 92.76 |
| Windows ARM64 | 46.70 → 40.72 | 35.59 → 35.51 | 37.57 → 37.70 |
| macOS 15 arm64 | 611.60 → 505.87 | 222.87 → 201.14 | 262.59 → 219.69 |
| macOS 26 arm64 | 971.25 → 526.10 | 724.18 → 572.77 | 942.62 → 850.20 |

The native 1.4.8 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.87 | 7.90 | 7.90 | 1040.14 |
| Windows ARM64 | 9.38 | 9.43 | 9.43 | 469.942 |
| macOS 15 arm64 | 8.27 | 10.05 | 10.12 | 334.12 |
| macOS 26 arm64 | 6.33 | 6.33 | 6.33 | 447.404 |

## Binary sizes

KiB, 1.4.7 → 1.4.8. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism. The size comparison uses the 1.4.7 package from macOS 15 and the 1.4.8 package from macOS 15. Each startup comparison uses the same host and toolchain for both versions.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7208.0 → 7244.5 | 5086.0 → 5122.0 | 13772.0 → 13844.5 | 461.5 → 461.5 |
| Windows ARM64 | 6764.5 → 6796.0 | 4624.5 → 4656.0 | 12853.5 → 12916.5 | 461.0 → 461.0 |
| macOS 15 arm64 | 6115.9 → 6151.3 | 5465.8 → 5501.1 | 5997.8 → 6035.3 | — |

## Reproduction

* [Windows, macOS 15 and Linux qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52265328537) and [macOS 26 qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52265328652) build the common release revision [4a1cde3](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/4a1cde3ec1672a778923565fe093ce3676c3228fce8c39d47d8e325b7459d6ee). The same runners build [1.4.7](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage52-1.4.7) as the timing reference. [Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52265328517) cover the unified tree and the standalone kits. The Apple jobs also build the standalone source kit and check the architecture. The public installer comes from the macOS 15 job. Both it and the independently produced macOS 26 package passed the payload check against their respective app bundles. The two Apple hosts compile the same source with their local toolchains.
* The hosted macOS 15 runner pool was temporarily full. Cancellations before assignment have no test results. The platform qualification and supplemental launch timing were retried, and the [public photo comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52273729301) moved to macOS 26.
* The [release build guide](RELEASE_1.4.8_README.md) describes the product sources. To run the tests use the development branch and follow its [native test instructions](../README.md). The [archived jobs](../history/workflows/) record the parameters used to generate inputs, run the platform probes, compare outputs and publish. Additional test drivers and reports on the development branch do not change the production code.
* The previous Windows version in the installer rollback and upgrade tests is simulated with versioned fixtures. The separate release check uses the public update metadata. The folder, file and presentation tests have their own timing boundaries. They do not include a network drive, Finder or Explorer UI delays. The machines above expose only their available CPU features. There are no hardware performance counters for individual core schedules, unified memory traffic or display timing.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.4.8) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52276135592)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.4.7 and skipped the update from 1.4.8.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.4.8-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.8/ClassicPhotoViewer-1.4.8-Windows-ARM64-source.zip) | 1794163 | `c2ac41db990bf597b8a6fc61df2a5749117b467981c0a3eeed8b6477c6604cd4` |
| [ClassicPhotoViewer-1.4.8-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.8/ClassicPhotoViewer-1.4.8-Windows-x64-AMD64-source.zip) | 1795897 | `773783f1b1510a070f0b0773d02b7f10f096a42a7cf23f44687051e7dc302ea8` |
| [ClassicPhotoViewer-1.4.8-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.8/ClassicPhotoViewer-1.4.8-macOS-Apple-silicon-arm64-source.zip) | 1642842 | `8c10e39839b20011c867671892f77166865b9c98652a3c0959cd75126cd698d0` |
| [ClassicPhotoViewer-1.4.8-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.8/ClassicPhotoViewer-1.4.8-macOS-Apple-silicon-arm64.pkg) | 6180194 | `f31b54ee94acc3f1cf930b82e6c29d58bffade54206145213401b584fe18d26a` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.8/ClassicPhotoViewerSetup-arm64.exe) | 13226496 | `8a1479fe7908f690c09ea85b363afe7b74f33b3feefe9f0f2ba9f7b8535922c2` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.8/ClassicPhotoViewerSetup.exe) | 14176768 | `677c9da9767e3921a149eb414d97ba11ac9326c94477ee471786225205704d79` |
