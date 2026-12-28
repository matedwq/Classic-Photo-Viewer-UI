# Stage 52 · Classic Photo Viewer UI 1.4.7

[Roadmap](ROADMAP_AFTER_1.4.0.md) · [Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.4.7) · [Tested revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/a0082b10b09176822614cd3c48266f5b8f6f802c1940c9685e4ecd2a4f2448cb) · [Production sources](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/663499fd5225842678c6c9769410b5767b5155cc2cff001a49d6046127b79128)

The same native C++23 artwork and thumbnail decoders ship on Windows x64 (AMD64), Windows ARM64 and macOS Apple silicon (arm64). All production decoding remains in project code. CPV-2 stays selected by default. Both benchmark suites retain their existing workloads and scores.

## First photo on Apple silicon

AppKit can return the file supplied on the command line as an open-document event. This used to cancel the first request and queue another decode. The Mac viewer recognises the original file even when the event uses a different spelling of its path. The check expires after the launch events. Opening the same photo later still checks its current contents. The initial window title is prepared during decoding, and the one-off colour space and CPU setup for a blank launch runs on the auxiliary queue.

The viewer reads ordinary large 24-bit BGR bitmaps in independent strips with at most three workers. Complete opaque JPEGs and those bitmaps skip an extra alpha scan. Large transparent stills use the same premultiplication in disjoint bands. HDR handling, the interpolation setting, resolution and codec quality remain unchanged.

Values are milliseconds, 1.4.6 → 1.4.7. Lower is better. Each cell is the geometric mean of the per-file medians for 15 stills, with four separate processes per version per input. The two rows excluding BMP show how much the bitmap optimisation affects the aggregate. The first display in an already running viewer is measured 350 ms after AppKit launch.

| Scenario | macOS 15 |
| --- | ---: |
| File supplied at startup to first display | 212.77 → 156.32 (-26.5%) |
| File supplied at startup, excluding BMP | 225.23 → 160.96 (-28.5%) |
| Deferred file, including startup | 176.36 → 175.97 (-0.2%) |
| Request immediately after launch to display | 76.71 → 72.77 (-5.1%) |
| First request in a ready window to display | 57.57 → 49.71 (-13.7%) |
| Ready window, excluding BMP | 60.77 → 59.73 (-1.7%) |

| Host | Faster files at launch | Faster after deferred request | Faster in ready window | Ready-window p95 (ms) |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 | 15/15 | 12/15 | 8/15 | 347.34 → 354.53 (+2.1%) |

On the macOS 15 host, opening with a file produced 128 open requests for 64 launches in 1.4.6, and 64 in 1.4.7. Every one of the 15 stills reached first display sooner by its median in that scenario. The deferred request improved on 12 files, and the ready-window request on eight. The ready-window p95 rose 2.1%. Both BMP sizes contributed materially to the ready-window improvement. JPEG and the lossless WebP also improved there, while the HEIC and JPEG XL samples took longer. Display dimensions and pixel CRCs agreed across 384 measured processes including the GIF first-frame control.

The request tests use an environment variable only in the test entry point to prevent implicit AppKit file-open events before the timer starts. A prior [development measurement](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52240538605) on macOS 15 still showed two requests per launch and a 3.4% slowdown for the ready window. The final build moved preparation off the foreground decode queue, changed the window ordering and fixed duplicate detection. The user-facing comparison uses the final revision and its paired 1.4.6 runs. Absolute times vary between hosted machines.

## CPV-2 Standard summary

Higher scores are better. The tests below measure generated data in memory. Startup, physical file reads and drawing have separate measurements.

| Platform | Overall | Photos | Thumbnails | Animation |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 19,803.04 → 20,149.59 (+1.7%) | 17,040.06 → 17,376.36 (+2.0%) | 20,532.17 → 20,300.35 (-1.1%) | 63,571.98 → 65,386.87 (+2.9%) |
| Windows ARM64 | 28,943.56 → 29,040.26 (+0.3%) | 24,028.60 → 24,070.35 (+0.2%) | 28,380.74 → 27,931.60 (-1.6%) | 130,871.39 → 135,554.00 (+3.6%) |
| macOS 15 arm64 | 34,497.75 → 33,629.67 (-2.5%) | 29,122.73 → 28,688.68 (-1.5%) | 36,903.13 → 33,157.76 (-10.1%) | 125,449.53 → 122,627.32 (-2.2%) |

The Apple silicon in-memory thumbnail score fell 10.1%. The separate file test had mixed results. The sum of 15 first reads and image constructions rose 3.3%, while the sum of repeated thumbnail medians across 50 input and size combinations fell 2.0%. In the longer interleaved test the first 256 px PNG request took 6.4% longer on macOS 15 and 4.5% less time on macOS 26. Both systems returned identical thumbnail pixels. The first-display measurements include the AppKit work and user-visible ordering that the file and memory tests exclude.

## Artwork and interoperability

The [registry](../src/format_registry.hpp) now lists 247 extensions. The six additions are `.sketch`, `.pxm`, `.pxd`, `.xwd`, `.xcfgz` and `.xcfbz2`. Folder navigation recognises `.xcf.gz` and `.xcf.bz2` without taking over other gzip or bzip2 files. XWD is a full raster. A stored composite is a flattened canvas saved by the editor. A preview can have a lower resolution. An embedded asset on its own is insufficient to represent a design.

| Group | Inputs | What the viewer displayed |
| --- | ---: | --- |
| PSD and PSB | 100 + 55 | 147 stored composites and six other decoded images. Two PSD rejections. |
| Procreate | 15 | All 15 used the saved composite. Removing those composites exercised the new layer path separately. |
| Clip Studio Paint | 12 | Six full root surfaces, two reconstructed raster stacks and four PNG previews. |
| Affinity Photo and Designer | 2 + 100 | One reconstructed Photo file. One Photo and all 100 Designer files used previews. |
| CorelDRAW | 13 | All 13 used page previews. A generated test verifies reconstruction and fallback. |
| Sketch | 125 | 115 document previews, two embedded images only, eight empty projects without a renderable page. |
| Pixelmator | 15 PXM + 3 PXD | 18 previews. Single-file PXD only. |
| GIMP XCF | 100 | All rendered from the projects. Both compressed variants of each project matched the original at all six sizes. |
| X11 XWD | 11 | Eleven full rasters. Seven matched the independent reader byte for byte. Four more matched after normalising nonstandard header fields only in the reference copies. |

### Implementation and limits

* **Photoshop.** Added per-channel curves, channel levels, raster mask feathering and selected RGB overlays and drop shadows. The blur uses three separable box passes. The filter is an approximation. A complete saved composite takes precedence for complex effects. [Channel fixtures](../tests/stage41_tests.cpp) cover both PSD and PSB. The sample counts above measure document compatibility, and only some files exercise layer effects.
* **Procreate.** The layer path reads keyed archive objects, resolves visible layer tiles by UUID and combines LZ4 or LZO raster tiles with the document background, orientation and layer opacity. It handles normal, unclipped paint layers. Masks, unusual blend modes, groups and colour transformations can require the saved image. All 15 derived files with their composite tiles removed rendered from layers. Only two matched the respective authoring composite pixel for pixel. The original files retain the saved image.
* **Clip Studio Paint.** A bounded, read-only reader follows named columns, layer references and compressed paint tiles. The thumbnail path can use the stored PNG without constructing the layer stack. No database engine or external resource is used.
* **Affinity and CorelDRAW.** The supported subset covers simple filled rectangles and ellipses. Affinity checks the interior of the reconstruction against the stored image. The CorelDRAW reader uses page geometry, resolution and local object records in supported ZIP projects. Its result must reproduce the stored page at the reference dimensions. Complex text, effects, strokes, curves and linked assets remain limitations. The [generated test](../tests/stage52_tests.cpp) changes the reference to verify fallback.
* **Sketch and Pixelmator.** Sketch reads the named page preview. Two projects without it expose only an embedded image via the existing container reader. Pixelmator supports TIFF representations in PXM and TIFF, HEIC or WebP representations in supported PXD packages. A broken TIFF strip can trigger a retry with the alternate representation. Directory bundles and full design reconstruction remain outside this support.
* **Compressed XCF.** Both formats feed the existing layer renderer. The project-owned bzip2 reader checks block and stream checksums and limits the output size. Obsolete randomised bzip2 blocks remain unsupported. The 200 compressed inputs are derived from the 100 XCF projects. They are counted separately.
* **XWD.** The reader uses X11 version 7 geometry, byte order, bit order, stride, colour masks and palette data. The offline comparison used ImageMagick. `MARBLES.XWD` declares 24 bits per pixel but has a four-byte stride per pixel. `betyboop.dmp`, `cccgirl1.dmp` and `woman-with-ban.dmp` use an unusual two-entry monochrome palette layout. The viewer follows the observed row pitch and leading palette padding. A second offline reader, FFmpeg, also disagreed on the stride, rejected the three unusual palettes and disagreed with ImageMagick on the standard monochrome `screen.xwd` palette. For a controlled check, copies supplied only to ImageMagick changed the declared bits per pixel from 24 to 32 in the first file and shifted the palette padding from the leading to the trailing byte in each of the other three. The raster data was identical before and after these header corrections. All eleven reference hashes then matched the viewer reading the original files.
* **PaintTool SAI.** No verified SAI 1 sample and specification were available to validate an original reader. `.sai` stays unregistered. The existing SAI 2 path is unchanged.

### Artwork checks

The [earlier layered corpus](../tests/p61_layers_corpus.jsonl), [MDP set](stage41-mdp.jsonl) and additional archived samples yielded [558 records](stage52-layers.jsonl) with 554 distinct digests. The 555 positive records produced the same display and 256 px BGRA hashes as 1.4.6. The same three records were rejected. They are `group-divider-blend-mode.psd`, `100x100multichannel8.psd` and `zero_frames.aseprite`. The [additional manifest](stage52-artwork.jsonl) records 256 other public inputs by URL, byte count and SHA-256. Re-fetching and replaying all 256 reproduced every recorded outcome. Of those, 248 yielded an image and thumbnails, including the two embedded-only cases.

The five thumbnail sizes were 96, 128, 256, 512 and 1,024 px. For every successful input, the in-memory and seekable-stream thumbnail paths returned byte-identical bitmaps at each edge. Including 200 compressed XCF derivatives and 15 modified Procreate files, that gives 5,090 comparisons. This checks agreement between input paths. It cannot establish that every editor would rasterise a project the same way.

To reproduce, link [stage42_replay.cpp](../tools/stage42_replay.cpp) with `cpv_thumbnail_core` and `cpv_codec` in that order. Verify the downloaded file against the manifest and send it to `--artwork` on standard input. A successful run prints an image category and six triples of dimensions, pixel checksum and microseconds. The display image comes first, then the five edges in ascending order. The checksum accumulates BGRA bytes as `h = 131 * h + byte` in unsigned 64-bit arithmetic, starting at zero. The manifest refines the generic scene label for full XWD rasters and embedded-only Sketch results. A rejection exits with 1. Disagreement between the thumbnail paths exits with 3.

The table gives actual counts. Several proprietary formats and XWD fall short of 100 real examples. Generated fixtures and modified copies do not increase the public sample counts.

## Verification

* [Native platform builds and tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52243337662) cover Windows x64 (AMD64), Windows ARM64 and macOS 15 on Apple silicon. The Linux x64 and ARM64 jobs test the portable core. The macOS 15 job supplies the Apple installer and the full AppKit and Quick Look checks. GitHub never assigned a machine in three attempts each for the additional [macOS 26 build](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52243337710) and first-display comparison. The [alternate runner request](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52249347080) also expired without a runner. Only the dedicated PNG comparison ran on macOS 26. No full-suite or first-display numbers for that OS are inferred from other builds.
* [Independent Windows builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52243337714) and the separate Apple source build exercise the exported source packages. The [first-display comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52243337591) and [PNG comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52243337650) use separate hosts. These timing runs do not contribute to the CTest count.
* The [compatibility replay](../tests/compatibility_corpus.jsonl) verified the byte length and SHA-256 of 2,736 distinct inputs totalling 35,712,662,275 bytes. All 2,736 expected outcomes matched, including 2,718 images and 2,718 thumbnails. Those include 25 partial images, four base layers and two posters. One APNG, three GIFs, five HEIC files and nine JPEG XL files remained rejected. A local relink interrupted seven probe starts. Repeating the affected batch with the final binaries confirmed the same results. [Counts by format](stage52-compatibility.json).
* The [animation replay](stage48-motion.jsonl) and [additional samples](stage48-additional.jsonl) checked 681 GIFs (39,771 frames), 460 APNGs (30,818 frames) and 344 animated WebPs (19,296 frames). All 1,485 matched the recorded playback, wrap and thumbnail checks over 89,885 frames. A separate platform pass compared 21 HEIF sequences and five thumbnail sizes using [stage46_tracks.py](../tests/stage46_tracks.py).
* The [stage 51 replay](stage51-vectors.jsonl) checked all 1,443 records using the same public inputs and reference results. These include SVG and SVGZ, SMIL, Lottie, dotLottie, TGS, BPG, FLIF, MNG and JNG. It checks 1,361 opens with five thumbnail sizes and 82 previous rejections. The timeline checks cover 278 complete cycles and 46 bounded SMIL tests, totalling 85,153 steps. Frame timing budgets depend on host load and were excluded from equality checks.
* Corpus replays use the native Linux build. Test sets can overlap. The total below counts CTest executions per host, including repeated tests on different architectures. Independent readers and fixture generators run only in testing.
* The Windows tests cover setup, upgrade and removal logic, thumbnail integration, diagnostics and update selection. Apple checks cover AppKit, the Quick Look provider, bundle metadata and signatures. The macOS test opens a 100 MP PGM. The package payload is checked against the qualified app. The installers use native code and the OS integration APIs. No external image decoder ships with the product.
* These were hosted tests. Physical Snapdragon hardware, a manual Finder or Explorer session, physical screen response, cold-boot testing and a full range of CPU models were unavailable. There was no manual in-place macOS installation test. The Windows installers are unsigned. The macOS app uses an ad hoc signature. The macOS installer is unsigned and unnotarised.

[Benchmark and file results](stage52-performance.json) · [First display samples](stage52-first.json) · [Interleaved PNG samples](stage52-streams.json)

## Native regression

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 204 | 0 |
| Windows ARM64 | 204 | 0 |
| macOS 15 arm64 | 200 | 0 |
| Linux x64 | 198 | 0 |
| Linux ARM64 | 198 | 0 |
| **Total** | **1004** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

## Performance

The reference is 1.4.6. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.4.7. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 7763 64-Core Processor | 17040.06 → 17376.36 (+2.0%) | 20532.17 → 20300.35 (-1.1%) | 63571.98 → 65386.87 (+2.9%) | 19803.04 → 20149.59 (+1.7%) | 584.17 → 584.08 (-0.0%) |
| Windows ARM64 | Cobalt 100 | 24028.60 → 24070.35 (+0.2%) | 28380.74 → 27931.60 (-1.6%) | 130871.39 → 135554.00 (+3.6%) | 28943.56 → 29040.26 (+0.3%) | 587.08 → 588.33 (+0.2%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 29122.73 → 28688.68 (-1.5%) | 36903.13 → 33157.76 (-10.1%) | 125449.53 → 122627.32 (-2.2%) | 34497.75 → 33629.67 (-2.5%) | 1078.11 → 1042.76 (-3.3%) |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The HEIC and AVIF thumbnail cases are 12 MP and 4 MP respectively, both 8-bit. JPEG XL is 12 MP lossy. The labels correspond to CPV-2 inputs 4, 7, 9 and 11. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | PNG 96 px | 28.49 → 28.62 (+0.5%) | 0.44 → 0.43 (-3.0%) | 0.66 → 0.66 (+0.0%) | 0.02 → 0.05 |
| macOS 15 arm64 | PNG 128 px | 28.99 → 28.59 (-1.4%) | 0.51 → 0.46 (-9.1%) | 0.67 → 0.67 (-0.2%) | 0.03 → 0.05 |
| macOS 15 arm64 | PNG 256 px | 29.10 → 29.01 (-0.3%) | 0.46 → 0.43 (-6.5%) | 0.67 → 0.66 (-1.6%) | 0.02 → 0.06 |
| macOS 15 arm64 | PNG 512 px | 30.29 → 29.24 (-3.4%) | 0.49 → 0.55 (+11.7%) | 0.67 → 0.79 (+18.1%) | 0.02 → 0.05 |
| macOS 15 arm64 | PNG 1024 px | 33.27 → 33.24 (-0.1%) | 0.90 → 0.84 (-6.1%) | 1.09 → 1.07 (-2.1%) | 0.07 → 0.04 |
| macOS 15 arm64 | HEIC 96 px | 106.24 → 96.84 (-8.8%) | 101.72 → 90.72 (-10.8%) | 114.56 → 98.81 (-13.7%) | 10.96 → 4.45 |
| macOS 15 arm64 | HEIC 128 px | 96.21 → 90.36 (-6.1%) | 104.20 → 93.47 (-10.3%) | 123.78 → 99.01 (-20.0%) | 11.36 → 5.38 |
| macOS 15 arm64 | HEIC 256 px | 120.44 → 101.73 (-15.5%) | 101.94 → 97.34 (-4.5%) | 121.78 → 109.72 (-9.9%) | 14.83 → 14.76 |
| macOS 15 arm64 | HEIC 512 px | 98.32 → 95.31 (-3.1%) | 109.22 → 97.56 (-10.7%) | 130.07 → 120.47 (-7.4%) | 16.52 → 14.30 |
| macOS 15 arm64 | HEIC 1024 px | 108.91 → 109.25 (+0.3%) | 111.59 → 108.72 (-2.6%) | 126.54 → 130.56 (+3.2%) | 10.79 → 14.85 |
| macOS 15 arm64 | AVIF 96 px | 99.37 → 99.90 (+0.5%) | 106.94 → 103.76 (-3.0%) | 112.39 → 124.41 (+10.7%) | 8.69 → 9.67 |
| macOS 15 arm64 | AVIF 128 px | 112.60 → 102.91 (-8.6%) | 105.72 → 101.78 (-3.7%) | 117.31 → 107.47 (-8.4%) | 8.06 → 6.70 |
| macOS 15 arm64 | AVIF 256 px | 109.53 → 111.90 (+2.2%) | 103.83 → 99.88 (-3.8%) | 120.68 → 110.52 (-8.4%) | 4.59 → 2.47 |
| macOS 15 arm64 | AVIF 512 px | 103.74 → 103.40 (-0.3%) | 101.60 → 102.31 (+0.7%) | 110.56 → 111.11 (+0.5%) | 1.30 → 3.71 |
| macOS 15 arm64 | AVIF 1024 px | 108.26 → 106.67 (-1.5%) | 106.82 → 110.25 (+3.2%) | 113.46 → 129.23 (+13.9%) | 6.19 → 9.68 |
| macOS 15 arm64 | JPEG XL 96 px | 43.20 → 49.50 (+14.6%) | 44.87 → 52.45 (+16.9%) | 48.66 → 66.10 (+35.8%) | 2.28 → 13.96 |
| macOS 15 arm64 | JPEG XL 128 px | 45.77 → 86.87 (+89.8%) | 46.01 → 51.72 (+12.4%) | 50.47 → 59.57 (+18.0%) | 4.63 → 16.02 |
| macOS 15 arm64 | JPEG XL 256 px | 48.57 → 50.77 (+4.5%) | 46.96 → 50.68 (+7.9%) | 50.56 → 64.17 (+26.9%) | 3.13 → 12.58 |
| macOS 15 arm64 | JPEG XL 512 px | 43.86 → 88.27 (+101.3%) | 47.14 → 46.32 (-1.7%) | 55.89 → 51.09 (-8.6%) | 6.07 → 3.61 |
| macOS 15 arm64 | JPEG XL 1024 px | 48.71 → 51.08 (+4.9%) | 57.68 → 54.95 (-4.7%) | 89.74 → 60.07 (-33.1%) | 11.79 → 4.58 |

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. Throughput is in GPix/s. Both versions report the recorded rate directly in this unit. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 65.28 → 64.71 (-0.9%) | 69.21 → 71.75 (+3.7%) | 0.05 → 0.07 | 0.183825 → 0.185449 (+0.9%) |
| JPEG 24 MP progressive | 222.41 → 221.58 (-0.4%) | 231.30 → 241.50 (+4.4%) | 0.47 → 2.24 | 0.107908 → 0.108323 (+0.4%) |
| JPEG 48 MP baseline | 131.09 → 128.38 (-2.1%) | 139.04 → 146.29 (+5.2%) | 0.43 → 0.11 | 0.366172 → 0.373876 (+2.1%) |
| PNG 4 MP RGB | 11.82 → 11.67 (-1.3%) | 12.02 → 12.20 (+1.6%) | 0.01 → 0.12 | 0.338266 → 0.342905 (+1.4%) |
| PNG 12 MP RGBA | 66.50 → 65.83 (-1.0%) | 67.01 → 66.63 (-0.6%) | 0.05 → 0.05 | 0.180447 → 0.182286 (+1.0%) |
| WebP 4 MP lossless | 6.14 → 6.08 (-1.1%) | 6.26 → 6.10 (-2.5%) | 0.05 → 0.01 | 0.651141 → 0.658061 (+1.1%) |
| WebP 12 MP lossy | 136.07 → 136.48 (+0.3%) | 139.72 → 144.03 (+3.1%) | 0.04 → 0.20 | 0.088187 → 0.087926 (-0.3%) |
| HEIC 12 MP 8-bit | 161.36 → 150.59 (-6.7%) | 170.00 → 155.30 (-8.6%) | 11.72 → 0.60 | 0.074760 → 0.079688 (+6.6%) |
| HEIC 48 MP 10-bit | 682.37 → 639.53 (-6.3%) | 694.42 → 644.85 (-7.1%) | 44.04 → 1.39 | 0.070638 → 0.075055 (+6.3%) |
| AVIF 4 MP 8-bit | 222.43 → 223.96 (+0.7%) | 231.00 → 232.29 (+0.6%) | 0.72 → 1.43 | 0.017984 → 0.017861 (-0.7%) |
| AVIF 12 MP 10-bit | 448.92 → 450.30 (+0.3%) | 496.65 → 457.42 (-7.9%) | 1.37 → 5.27 | 0.026731 → 0.026652 (-0.3%) |
| JPEG XL 12 MP lossy | 65.72 → 64.52 (-1.8%) | 66.69 → 74.10 (+11.1%) | 1.52 → 0.09 | 0.182682 → 0.185982 (+1.8%) |
| JPEG XL 24 MP lossless | 215.73 → 219.24 (+1.6%) | 228.32 → 225.32 (-1.3%) | 1.77 → 2.21 | 0.111257 → 0.109480 (-1.6%) |
| BMP 12 MP | 8.09 → 7.48 (-7.5%) | 8.41 → 7.61 (-9.5%) | 0.56 → 0.03 | 1.489779 → 1.603819 (+7.7%) |
| BMP 48 MP | 29.84 → 29.60 (-0.8%) | 30.79 → 30.41 (-1.3%) | 0.10 → 0.07 | 1.608618 → 1.621610 (+0.8%) |
| JPEG 256 px | 21.35 → 21.80 (+2.1%) | 24.48 → 23.68 (-3.3%) | 0.02 → 0.33 | 0.002302 → 0.002255 (-2.1%) |
| PNG 256 px | 57.96 → 56.60 (-2.3%) | 61.65 → 62.04 (+0.6%) | 0.16 → 0.12 | 0.000848 → 0.000868 (+2.4%) |
| WebP 256 px | 143.11 → 142.35 (-0.5%) | 155.79 → 150.88 (-3.2%) | 0.86 → 0.12 | 0.000343 → 0.000345 (+0.5%) |
| HEIC 256 px | 156.95 → 156.47 (-0.3%) | 160.37 → 165.89 (+3.4%) | 0.88 → 1.26 | 0.000313 → 0.000314 (+0.3%) |
| AVIF 256 px | 225.67 → 225.76 (+0.0%) | 235.12 → 233.19 (-0.8%) | 0.92 → 1.13 | 0.000290 → 0.000290 (-0.0%) |
| JPEG XL 256 px | 70.06 → 70.04 (-0.0%) | 78.86 → 75.49 (-4.3%) | 0.01 → 0.15 | 0.000702 → 0.000702 (+0.0%) |
| GIF 256 px | 1.75 → 1.75 (+0.2%) | 1.77 → 1.78 (+0.6%) | 0.00 → 0.01 | 0.028120 → 0.028078 (-0.1%) |
| Animated WebP 256 px | 11.67 → 12.73 (+9.1%) | 11.83 → 14.16 (+19.6%) | 0.06 → 0.04 | 0.003160 → 0.002897 (-8.3%) |
| APNG 256 px | 8.71 → 8.59 (-1.4%) | 8.84 → 8.73 (-1.2%) | 0.03 → 0.08 | 0.004232 → 0.004294 (+1.5%) |
| BMP 256 px | 9.64 → 10.17 (+5.4%) | 9.84 → 10.32 (+4.8%) | 0.06 → 0.62 | 0.005097 → 0.004852 (-4.8%) |
| GIF 800 x 600 | 3.88 → 3.78 (-2.6%) | 4.26 → 4.00 (-6.2%) | 0.10 → 0.04 | 1.485658 → 1.523804 (+2.6%) |
| Animated WebP 1080p | 33.94 → 33.65 (-0.8%) | 34.61 → 34.50 (-0.3%) | 0.16 → 0.23 | 0.733277 → 0.739562 (+0.9%) |
| APNG 1080p | 36.04 → 34.29 (-4.9%) | 38.10 → 35.32 (-7.3%) | 0.18 → 1.01 | 0.690393 → 0.726357 (+5.2%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 57.41 → 58.15 (+1.3%) | 58.42 → 58.67 (+0.4%) | 0.14 → 0.55 | 0.209022 → 0.206381 (-1.3%) |
| JPEG 24 MP progressive | 155.03 → 153.82 (-0.8%) | 155.95 → 155.66 (-0.2%) | 0.50 → 1.04 | 0.154807 → 0.156034 (+0.8%) |
| JPEG 48 MP baseline | 82.28 → 83.01 (+0.9%) | 84.82 → 85.97 (+1.4%) | 0.18 → 0.86 | 0.583378 → 0.578307 (-0.9%) |
| PNG 4 MP RGB | 8.39 → 8.33 (-0.7%) | 8.70 → 9.21 (+5.9%) | 0.06 → 0.03 | 0.476980 → 0.480360 (+0.7%) |
| PNG 12 MP RGBA | 55.33 → 54.72 (-1.1%) | 56.43 → 56.22 (-0.4%) | 0.47 → 0.35 | 0.216908 → 0.219313 (+1.1%) |
| WebP 4 MP lossless | 2.48 → 2.50 (+0.6%) | 2.61 → 2.67 (+2.3%) | 0.01 → 0.04 | 1.610557 → 1.600925 (-0.6%) |
| WebP 12 MP lossy | 81.20 → 81.57 (+0.5%) | 82.17 → 82.93 (+0.9%) | 0.02 → 0.70 | 0.147784 → 0.147129 (-0.4%) |
| HEIC 12 MP 8-bit | 125.67 → 126.15 (+0.4%) | 127.00 → 126.86 (-0.1%) | 0.25 → 0.33 | 0.095486 → 0.095122 (-0.4%) |
| HEIC 48 MP 10-bit | 513.89 → 512.86 (-0.2%) | 520.89 → 516.70 (-0.8%) | 1.95 → 2.34 | 0.093406 → 0.093596 (+0.2%) |
| AVIF 4 MP 8-bit | 174.88 → 175.10 (+0.1%) | 176.96 → 175.71 (-0.7%) | 0.54 → 0.07 | 0.022874 → 0.022843 (-0.1%) |
| AVIF 12 MP 10-bit | 327.95 → 328.27 (+0.1%) | 330.14 → 329.11 (-0.3%) | 0.43 → 0.63 | 0.036591 → 0.036556 (-0.1%) |
| JPEG XL 12 MP lossy | 39.49 → 39.25 (-0.6%) | 41.52 → 40.11 (-3.4%) | 0.19 → 0.02 | 0.303863 → 0.305727 (+0.6%) |
| JPEG XL 24 MP lossless | 151.21 → 153.25 (+1.3%) | 155.00 → 154.31 (-0.4%) | 0.06 → 0.19 | 0.158718 → 0.156610 (-1.3%) |
| BMP 12 MP | 6.61 → 5.98 (-9.5%) | 6.90 → 6.58 (-4.6%) | 0.89 → 0.17 | 1.849750 → 2.009263 (+8.6%) |
| BMP 48 MP | 23.04 → 23.39 (+1.5%) | 23.82 → 23.63 (-0.8%) | 0.31 → 0.01 | 2.083809 → 2.052418 (-1.5%) |
| JPEG 256 px | 18.56 → 18.60 (+0.2%) | 18.69 → 18.66 (-0.2%) | 0.09 → 0.03 | 0.002649 → 0.002643 (-0.2%) |
| PNG 256 px | 53.25 → 54.06 (+1.5%) | 53.31 → 54.30 (+1.9%) | 0.09 → 0.18 | 0.000923 → 0.000909 (-1.5%) |
| WebP 256 px | 84.43 → 85.14 (+0.8%) | 86.18 → 85.68 (-0.6%) | 0.10 → 0.20 | 0.000582 → 0.000577 (-0.8%) |
| HEIC 256 px | 133.83 → 133.10 (-0.5%) | 136.03 → 135.21 (-0.6%) | 0.98 → 0.45 | 0.000367 → 0.000369 (+0.5%) |
| AVIF 256 px | 181.18 → 180.22 (-0.5%) | 181.89 → 181.88 (-0.0%) | 0.40 → 0.34 | 0.000362 → 0.000364 (+0.5%) |
| JPEG XL 256 px | 42.62 → 42.27 (-0.8%) | 43.99 → 42.83 (-2.6%) | 0.10 → 0.20 | 0.001153 → 0.001163 (+0.8%) |
| GIF 256 px | 0.94 → 0.92 (-2.3%) | 1.10 → 0.96 (-12.0%) | 0.03 → 0.00 | 0.052370 → 0.053569 (+2.3%) |
| Animated WebP 256 px | 6.39 → 6.97 (+9.0%) | 6.84 → 7.28 (+6.5%) | 0.68 → 0.03 | 0.005832 → 0.005292 (-9.3%) |
| APNG 256 px | 6.59 → 7.21 (+9.4%) | 6.63 → 7.31 (+10.2%) | 0.63 → 0.08 | 0.005648 → 0.005115 (-9.4%) |
| BMP 256 px | 8.79 → 8.67 (-1.4%) | 8.96 → 8.92 (-0.4%) | 0.13 → 0.07 | 0.005592 → 0.005669 (+1.4%) |
| GIF 800 x 600 | 2.02 → 1.88 (-6.9%) | 2.26 → 2.00 (-11.5%) | 0.08 → 0.09 | 2.852677 → 3.065408 (+7.5%) |
| Animated WebP 1080p | 10.86 → 10.73 (-1.2%) | 11.48 → 11.36 (-1.0%) | 0.17 → 0.04 | 2.291860 → 2.319870 (+1.2%) |
| APNG 1080p | 24.81 → 24.26 (-2.2%) | 26.42 → 24.50 (-7.3%) | 0.61 → 0.04 | 1.003550 → 1.025818 (+2.2%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 43.55 → 44.46 (+2.1%) | 50.88 → 49.73 (-2.3%) | 5.21 → 3.76 | 0.279026 → 0.271766 (-2.6%) |
| JPEG 24 MP progressive | 151.69 → 149.47 (-1.5%) | 165.67 → 171.02 (+3.2%) | 7.97 → 8.80 | 0.158649 → 0.161135 (+1.6%) |
| JPEG 48 MP baseline | 73.44 → 75.70 (+3.1%) | 88.72 → 89.07 (+0.4%) | 7.87 → 7.78 | 0.660985 → 0.641478 (-3.0%) |
| PNG 4 MP RGB | 6.04 → 5.74 (-4.9%) | 6.59 → 6.09 (-7.6%) | 0.47 → 0.41 | 0.666297 → 0.700242 (+5.1%) |
| PNG 12 MP RGBA | 34.55 → 35.46 (+2.6%) | 36.51 → 40.13 (+9.9%) | 2.01 → 2.65 | 0.348573 → 0.340400 (-2.3%) |
| WebP 4 MP lossless | 2.24 → 2.52 (+12.5%) | 2.76 → 3.78 (+37.4%) | 0.10 → 0.23 | 1.789179 → 1.600879 (-10.5%) |
| WebP 12 MP lossy | 84.45 → 85.45 (+1.2%) | 88.01 → 90.65 (+3.0%) | 6.44 → 6.10 | 0.142950 → 0.141199 (-1.2%) |
| HEIC 12 MP 8-bit | 99.48 → 99.96 (+0.5%) | 120.58 → 119.44 (-0.9%) | 7.81 → 10.23 | 0.121378 → 0.121425 (+0.0%) |
| HEIC 48 MP 10-bit | 417.95 → 428.60 (+2.5%) | 467.11 → 480.02 (+2.8%) | 65.83 → 38.73 | 0.117762 → 0.112992 (-4.1%) |
| AVIF 4 MP 8-bit | 113.14 → 112.45 (-0.6%) | 116.76 → 121.51 (+4.1%) | 15.96 → 13.86 | 0.036073 → 0.036131 (+0.2%) |
| AVIF 12 MP 10-bit | 237.85 → 230.12 (-3.2%) | 256.53 → 248.77 (-3.0%) | 13.63 → 8.93 | 0.050627 → 0.052228 (+3.2%) |
| JPEG XL 12 MP lossy | 42.45 → 41.14 (-3.1%) | 44.64 → 44.09 (-1.2%) | 4.64 → 1.46 | 0.285752 → 0.292039 (+2.2%) |
| JPEG XL 24 MP lossless | 219.05 → 234.59 (+7.1%) | 224.78 → 269.12 (+19.7%) | 4.46 → 14.42 | 0.109611 → 0.102680 (-6.3%) |
| BMP 12 MP | 5.89 → 6.47 (+9.8%) | 8.06 → 7.61 (-5.6%) | 0.49 → 0.88 | 2.051323 → 1.886817 (-8.0%) |
| BMP 48 MP | 27.97 → 28.12 (+0.5%) | 57.20 → 43.02 (-24.8%) | 4.14 → 1.51 | 1.754003 → 1.712303 (-2.4%) |
| JPEG 256 px | 17.05 → 19.89 (+16.7%) | 18.41 → 21.94 (+19.2%) | 1.27 → 1.46 | 0.002898 → 0.002484 (-14.3%) |
| PNG 256 px | 31.14 → 34.96 (+12.3%) | 34.24 → 40.30 (+17.7%) | 3.41 → 4.33 | 0.001596 → 0.001427 (-10.6%) |
| WebP 256 px | 82.56 → 87.75 (+6.3%) | 89.83 → 98.81 (+10.0%) | 5.99 → 3.66 | 0.000598 → 0.000561 (-6.2%) |
| HEIC 256 px | 102.66 → 105.61 (+2.9%) | 109.80 → 115.27 (+5.0%) | 14.23 → 14.75 | 0.000488 → 0.000475 (-2.7%) |
| AVIF 256 px | 108.57 → 113.17 (+4.2%) | 113.20 → 117.27 (+3.6%) | 15.44 → 14.70 | 0.000615 → 0.000589 (-4.2%) |
| JPEG XL 256 px | 43.10 → 44.45 (+3.1%) | 44.62 → 50.72 (+13.7%) | 0.60 → 3.53 | 0.001141 → 0.001112 (-2.5%) |
| GIF 256 px | 0.93 → 1.47 (+57.9%) | 1.30 → 1.70 (+30.3%) | 0.20 → 0.38 | 0.054836 → 0.035798 (-34.7%) |
| Animated WebP 256 px | 4.82 → 5.32 (+10.4%) | 5.16 → 6.23 (+20.8%) | 0.45 → 0.96 | 0.007707 → 0.007140 (-7.4%) |
| APNG 256 px | 5.20 → 5.81 (+11.9%) | 6.07 → 7.03 (+15.7%) | 0.43 → 1.41 | 0.007143 → 0.006647 (-6.9%) |
| BMP 256 px | 4.80 → 4.93 (+2.7%) | 5.38 → 5.39 (+0.2%) | 0.24 → 0.51 | 0.010258 → 0.010077 (-1.8%) |
| GIF 800 x 600 | 1.94 → 2.18 (+12.0%) | 2.39 → 2.80 (+17.3%) | 0.15 → 0.42 | 2.981999 → 2.755211 (-7.6%) |
| Animated WebP 1080p | 14.12 → 13.85 (-1.9%) | 15.36 → 15.31 (-0.3%) | 0.42 → 0.80 | 1.764039 → 1.802564 (+2.2%) |
| APNG 1080p | 22.63 → 22.84 (+0.9%) | 29.80 → 26.16 (-12.2%) | 0.89 → 1.85 | 1.101400 → 1.096071 (-0.5%) |

## Time to first display

The [test entry point](../tools/stage52_paint.cpp) calls the original AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The [run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52243337591) uses a disposable checkout. The release contains no timing entry point. The command-line test supplies a file at process entry. The deferred test supplies the name through a test environment variable and requests the file immediately after AppKit finishes launching. Earlier tests which passed the file on the command line could let AppKit request it ahead of the test callback. This version checks that there has been no earlier request. Compare versions within this run. It reports both the total time and the portion after the request. The ready-window test pumps the event loop for 350 ms before requesting the first file. For each scenario and input, eight fresh processes run in a balanced order. Each cell gives the median of four times in ms per version. Timing starts inside the C++ entry point and ends when the AppKit display call returns. The filesystem cache stays enabled. This excludes earlier loader work and physical monitor latency.

The summary is the geometric mean of 15 per-file medians. A separate pooled p95 uses the nearest rank across the 60 individual times per build and scenario. The additional GIF row covers its first frame and stays outside both aggregates. Lower times are better.

### macOS 15 arm64

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 134.63 → 131.72 (-2.16%) | 131.24 → 130.19 (-0.81%) | 43.07 → 38.25 (-11.19%) | 33.25 → 30.91 (-7.02%) |
| JPEG 24 MP progressive | 334.63 → 174.52 (-47.85%) | 214.97 → 229.70 (+6.86%) | 129.41 → 130.58 (+0.90%) | 134.71 → 133.53 (-0.88%) |
| JPEG 48 MP baseline | 175.95 → 133.58 (-24.08%) | 152.83 → 148.03 (-3.14%) | 66.63 → 60.93 (-8.55%) | 67.91 → 60.24 (-11.30%) |
| PNG 4 MP RGB | 119.31 → 118.12 (-0.99%) | 118.63 → 117.59 (-0.88%) | 30.65 → 30.08 (-1.87%) | 6.93 → 7.47 (+7.77%) |
| PNG 12 MP RGBA | 134.53 → 121.88 (-9.40%) | 129.21 → 151.61 (+17.33%) | 41.42 → 46.39 (+12.01%) | 39.72 → 38.83 (-2.24%) |
| WebP 4 MP lossless | 119.30 → 117.58 (-1.44%) | 143.47 → 136.87 (-4.60%) | 37.85 → 34.61 (-8.57%) | 4.86 → 3.76 (-22.57%) |
| WebP 12 MP lossy | 189.72 → 126.14 (-33.51%) | 169.58 → 166.20 (-1.99%) | 80.65 → 78.12 (-3.14%) | 78.34 → 80.05 (+2.19%) |
| HEIC 12 MP 8-bit | 229.14 → 140.94 (-38.49%) | 175.75 → 172.89 (-1.63%) | 87.35 → 86.29 (-1.22%) | 91.75 → 95.95 (+4.58%) |
| HEIC 48 MP 10-bit | 710.43 → 385.27 (-45.77%) | 420.39 → 420.92 (+0.13%) | 334.00 → 333.06 (-0.28%) | 372.57 → 374.70 (+0.57%) |
| AVIF 4 MP 8-bit | 243.95 → 145.56 (-40.33%) | 185.31 → 181.73 (-1.94%) | 100.57 → 94.68 (-5.86%) | 100.30 → 100.54 (+0.24%) |
| AVIF 12 MP 10-bit | 410.94 → 233.81 (-43.10%) | 264.50 → 266.01 (+0.57%) | 175.48 → 174.09 (-0.79%) | 185.92 → 183.55 (-1.27%) |
| JPEG XL 12 MP lossy | 167.86 → 144.39 (-13.98%) | 138.26 → 142.40 (+2.99%) | 49.95 → 50.91 (+1.94%) | 37.01 → 39.23 (+5.99%) |
| JPEG XL 24 MP lossless | 486.60 → 278.16 (-42.84%) | 298.54 → 298.69 (+0.05%) | 211.64 → 211.48 (-0.07%) | 204.64 → 217.92 (+6.49%) |
| GIF 800 x 600 | 122.31 → 123.70 (+1.14%) | 115.45 → 118.54 (+2.68%) | 28.72 → 29.07 (+1.24%) | 3.48 → 2.76 (-20.61%) |
| BMP 12 MP | 127.87 → 123.75 (-3.23%) | 129.14 → 137.99 (+6.85%) | 37.10 → 35.76 (-3.62%) | 20.19 → 8.23 (-59.25%) |
| BMP 48 MP | 168.98 → 135.00 (-20.11%) | 159.91 → 129.55 (-18.98%) | 64.42 → 40.61 (-36.96%) | 81.34 → 27.55 (-66.13%) |
| **Geometric mean** | 212.77 → 156.32 (-26.53%) | 176.36 → 175.97 (-0.22%) | 76.71 → 72.77 (-5.13%) | 57.57 → 49.71 (-13.66%) |
| **Pooled p95** | 705.81 → 378.77 (-46.34%) | 417.61 → 416.44 (-0.28%) | 331.68 → 329.53 (-0.65%) | 347.34 → 354.53 (+2.07%) |

The 64 launches with a command-line file generated 128 open requests in 1.4.6 and 64 in 1.4.7. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

## Opening files through the Apple viewer

The [file probe](../tools/stage25_mac_io.cpp) opens each input through the viewer’s native Media constructor. Each case ran in both orders, one alternating group per input. This is a different measurement from decoding the entire in-memory CPV-2 suite or starting the viewer and drawing through AppKit. Times are in ms. SD is the population standard deviation across four run medians. The repeated p95 is the mean of the slowest of five opens in each run.

### macOS 15 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 61.20 → 73.39 (+19.9%) | 0.51 → 0.52 (+1.1%) | 0.80 → 0.87 (+7.9%) | 0.07 → 0.07 |
| JPEG 24 MP progressive | 153.44 → 162.12 (+5.7%) | 147.77 → 145.52 (-1.5%) | 153.40 → 152.22 (-0.8%) | 4.49 → 1.08 |
| JPEG 48 MP baseline | 64.64 → 64.26 (-0.6%) | 64.68 → 61.61 (-4.7%) | 71.16 → 67.13 (-5.7%) | 4.70 → 0.91 |
| PNG 4 MP RGB | 12.16 → 11.87 (-2.4%) | 0.06 → 0.06 (-7.0%) | 0.12 → 0.12 (-2.4%) | 0.01 → 0.01 |
| PNG 12 MP RGBA | 34.84 → 33.78 (-3.1%) | 0.68 → 0.71 (+4.3%) | 0.72 → 0.85 (+18.0%) | 0.02 → 0.03 |
| WebP 4 MP lossless | 8.88 → 6.50 (-26.8%) | 0.13 → 0.13 (-2.8%) | 0.21 → 0.21 (+1.2%) | 0.01 → 0.01 |
| WebP 12 MP lossy | 79.26 → 77.47 (-2.3%) | 0.16 → 0.18 (+10.1%) | 0.23 → 0.23 (-2.8%) | 0.01 → 0.01 |
| HEIC 12 MP 8-bit | 109.59 → 108.94 (-0.6%) | 0.07 → 0.10 (+34.9%) | 0.15 → 0.17 (+18.4%) | 0.01 → 0.01 |
| HEIC 48 MP 10-bit | 410.81 → 394.56 (-4.0%) | 381.51 → 385.46 (+1.0%) | 416.27 → 436.13 (+4.8%) | 36.61 → 60.66 |
| AVIF 4 MP 8-bit | 110.79 → 116.15 (+4.8%) | 0.07 → 0.06 (-11.7%) | 0.12 → 0.11 (-8.5%) | 0.03 → 0.00 |
| AVIF 12 MP 10-bit | 255.93 → 231.47 (-9.6%) | 0.16 → 0.15 (-3.8%) | 0.29 → 0.24 (-17.5%) | 0.01 → 0.02 |
| JPEG XL 12 MP lossy | 47.95 → 84.36 (+75.9%) | 0.14 → 0.14 (-5.0%) | 0.23 → 0.21 (-7.7%) | 0.02 → 0.02 |
| JPEG XL 24 MP lossless | 230.40 → 290.15 (+25.9%) | 218.95 → 251.72 (+15.0%) | 244.83 → 314.55 (+28.5%) | 5.61 → 48.18 |
| BMP 12 MP | 21.37 → 20.75 (-2.9%) | 14.62 → 7.43 (-49.2%) | 15.75 → 7.97 (-49.4%) | 0.31 → 0.26 |
| BMP 48 MP | 79.41 → 60.39 (-23.9%) | 59.54 → 28.66 (-51.9%) | 65.66 → 39.46 (-39.9%) | 3.41 → 1.05 |

### macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.4.6 → 1.4.7. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 | 1680.7 → 1736.2 (+3.30%) | 889.1 → 882.4 (-0.74%) | 367.5 → 362.9 (-1.25%) | 1959.2 → 1920.0 (-2.00%) |

## Further file-backed PNG measurements

The [interleaved test](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52243337650) measures a 12 MP RGBA PNG on disk. The first request at each size cannot use the prior thumbnail because the edge changes. Subsequent requests for the same size in both versions check the complete compressed file against the cached bytes and return identical pixels on a match. It uses the same Quick Look entry point in [stage25_mac_io.cpp](../tools/stage25_mac_io.cpp). Each of 16 processes per version opens the file then requests thumbnails at five sizes. The order of 1.4.6 and 1.4.7 alternates in balanced blocks of eight processes. Every thumbnail matches the reference bytes at its size. This measures file access and decoding, excluding Finder and its thumbnail cache.

Cells show the median of the first request times, median of the warm process medians and range of the warm medians, in ms. Each process records nine warm requests at 256 px and five for other sizes. The win count compares warm medians in adjacent process pairs. Lower time is better.

| Host | Edge | First request | Warm median | Warm range in 1.4.6 | Warm range in 1.4.7 | Faster pairs |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 96 | 34.74 → 31.63 (-8.9%) | 0.50 → 0.50 (-0.2%) | 0.34–1.12 | 0.37–1.07 | 6/16 |
| macOS 15 | 128 | 33.19 → 34.34 (+3.5%) | 0.62 → 0.50 (-19.2%) | 0.36–1.13 | 0.38–1.22 | 9/16 |
| macOS 15 | 256 | 34.68 → 36.90 (+6.4%) | 0.54 → 0.50 (-8.5%) | 0.45–1.05 | 0.45–0.95 | 9/16 |
| macOS 15 | 512 | 33.77 → 33.89 (+0.4%) | 0.57 → 0.53 (-7.0%) | 0.40–1.38 | 0.45–1.32 | 7/16 |
| macOS 15 | 1024 | 38.38 → 38.28 (-0.3%) | 1.03 → 0.97 (-6.4%) | 0.75–1.77 | 0.68–2.16 | 10/16 |
| macOS 26 | 96 | 40.18 → 40.83 (+1.6%) | 0.38 → 0.34 (-11.9%) | 0.26–0.85 | 0.26–0.81 | 8/16 |
| macOS 26 | 128 | 43.35 → 38.51 (-11.2%) | 0.33 → 0.36 (+9.8%) | 0.24–0.88 | 0.26–0.94 | 5/16 |
| macOS 26 | 256 | 42.63 → 40.70 (-4.5%) | 0.71 → 0.36 (-49.6%) | 0.29–0.98 | 0.26–1.08 | 12/16 |
| macOS 26 | 512 | 38.07 → 36.14 (-5.1%) | 0.39 → 0.42 (+5.6%) | 0.28–0.96 | 0.32–1.02 | 5/16 |
| macOS 26 | 1024 | 41.67 → 42.19 (+1.2%) | 0.59 → 0.71 (+20.5%) | 0.48–1.14 | 0.51–1.39 | 5/16 |

For each process, the following table sums its five edge times and then takes the median of those sums over the 16 processes for each build. This aggregate is sensitive to sustained host load.

| Host | Five first requests | Five warm medians |
| --- | ---: | ---: |
| macOS 15 | 183.01 → 176.93 (-3.3%) | 3.54 → 3.33 (-6.0%) |
| macOS 26 | 207.74 → 196.97 (-5.2%) | 2.48 → 2.73 (+10.0%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.4.6 → 1.4.7 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 79.78 → 83.05 | 79.54 → 79.08 | 93.46 → 86.08 |
| Windows ARM64 | 67.74 → 61.91 | 56.43 → 57.61 | 63.63 → 59.62 |
| macOS 15 arm64 | 776.23 → 526.02 | 222.46 → 198.77 | 308.25 → 219.89 |

The native 1.4.7 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.89 | 7.89 | 1074.51 |
| Windows ARM64 | 9.39 | 9.43 | 9.43 | 625.68 |
| macOS 15 arm64 | 6.52 | 10.05 | 10.64 | 543.501 |

## Binary sizes

KiB, 1.4.6 → 1.4.7. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism. The sizes compare the actual 1.4.6 package from macOS 26 against 1.4.7 from macOS 15. The separate startup comparison uses the same macOS 15 host and toolchain for both versions.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7100.5 → 7208.0 | 4979.5 → 5086.0 | 13556.5 → 13772.0 | 460.5 → 461.5 |
| Windows ARM64 | 6661.5 → 6764.5 | 4522.5 → 4624.5 | 12646.0 → 12853.5 | 459.5 → 461.0 |
| macOS 15 arm64 | 6308.1 → 6115.9 | 5654.7 → 5465.8 | 6032.3 → 5997.8 | — |

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.4.7) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52251677425)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.4.6 and skipped the update from 1.4.7.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.4.7-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.7/ClassicPhotoViewer-1.4.7-Windows-ARM64-source.zip) | 1788836 | `06fffb4cc0eef7fc2d8ad7c944d2eb1860ec5cb0361b6934c25e6f3754a36bff` |
| [ClassicPhotoViewer-1.4.7-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.7/ClassicPhotoViewer-1.4.7-Windows-x64-AMD64-source.zip) | 1790570 | `095396ea764a21c20a7153f4a5f6cb500f307125c8a3550191cad81b1c76c83a` |
| [ClassicPhotoViewer-1.4.7-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.7/ClassicPhotoViewer-1.4.7-macOS-Apple-silicon-arm64-source.zip) | 1637033 | `2fb5f41ce2ef3aeb5da95cfda899b55b0ceacab73d707288b7182d605a3b388a` |
| [ClassicPhotoViewer-1.4.7-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.7/ClassicPhotoViewer-1.4.7-macOS-Apple-silicon-arm64.pkg) | 6141773 | `20eb31d0fdf66da703ad99e75ff158a0008dd70b3bf5a9e1c4a8aca190b88b3a` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.7/ClassicPhotoViewerSetup-arm64.exe) | 13161984 | `aeef5fbb7686603b7b97062fe5fa7059c3059600c845fa475efad769f83a5885` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.7/ClassicPhotoViewerSetup.exe) | 14102528 | `b4dd8f93df4cb75bb1c7e0eaa71d0dcc1162de19f31b8b799010c1ee62bb2b82` |
