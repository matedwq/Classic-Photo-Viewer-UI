# Classic Photo Viewer UI 1.4.9

Stage 54 covers scientific imaging, microscopy, texture formats and the evaluation of rare captures. It also targets the time to prepare animation frames and produce the first JPEG XL thumbnail on Apple silicon. The [roadmap](ROADMAP_AFTER_1.4.0.md) defines the scope. The [product and build guide](RELEASE_1.4.9_README.md) lists the supported formats for this release.

## Results at a glance

* **Image coverage.** The new reader opened 106 distinct Nikon ND2 files and generated 530 thumbnails at five sizes. The scientific comparison added six DICOM and three FITS successes. All 1,216 registered tests passed across six configurations. The [open format questions](#formats-still-under-investigation) include six camera types without verified data.
* **First JPEG XL thumbnail.** In the [interleaved tests](#apple-silicon-file-and-thumbnail-latency), first requests for a 256 px thumbnail of the 12 MP VarDCT file took 33.90 → 30.58 ms on macOS 15 and 22.73 → 21.03 ms on macOS 26. The eight public files on macOS 26 took 335.53 → 283.65 ms as a geometric mean. Different run orders and workloads give mixed results. The [broader four-run file test](#thumbnail-requests-from-files-on-apple-silicon) recorded 24.97 → 32.46 ms on macOS 15 and 27.00 → 24.50 ms on macOS 26 for the 12 MP case. The macOS 26 public-file repeat time rose 3.38%.
* **Animation.** The [12-frame GIF presentation test](#large-raster-and-animation-checks) measured a median of 0.006 ms per loop on both Apple hosts after reuse, down from 0.632 and 0.844 ms. The median of the longest loop per run increased from 1.236 to 3.131 ms on macOS 15 and from 1.539 to 4.755 ms on macOS 26. The first cycles include frame preparation and cache fill. File delays remain unchanged. The benefit depends on the layout and repeat count. The [CPV-2 animation score](#performance) rose 16.3% on macOS 15 and fell 17.2% on macOS 26. The latter host also recorded slower APNG and WebP frame rendering. The measurements do not establish a general speedup for every animation or a single cause for the differences.
* **Platform comparison.** The CPV-2 overall change was +3.1% on Windows x64 (AMD64), −0.5% on Windows ARM64, +4.0% on macOS 15 and −2.8% on macOS 26. The 15-file Apple comparison also recorded higher aggregate first-open times on both systems. When measured through [first AppKit display](#time-to-first-display) on macOS 26, the geometric mean for 15 files supplied on the command line fell from 368.98 to 340.51 ms. Opening a first file in a ready window took 120.37 → 123.01 ms. The tables below include slower cases, peak memory, binary sizes and test limitations.

## Changes in 1.4.9

All three applications use the same project-owned C++23 readers. Windows x64 (AMD64), Windows ARM64 and macOS Apple silicon (arm64) keep their native UI and shell integrations. CPV-2 remains the default offline benchmark. Its inputs and scoring, and those of CPV-3, are unchanged. The [registry](../src/format_registry.hpp) now has 248 extensions.

### Nikon microscopy

* The [ND2 reader](../src/scientific_nd2.inc) indexes full-size JPEG 2000 planes in first-generation files. In newer files it reads the chunk directory and XML or binary attributes, validates the frame payloads, skips missing acquisition slots and ignores calibration entries beyond the declared count. It handles selected single-tile, uncompressed and zlib-compressed data.
* Frame numbers are sorted numerically. A confirmed BGR camera plane is displayed in colour. Independent instrument channels are separate grayscale pages, including acquisitions with three monochrome channels. Integer precision and row padding are taken into account. The viewer does not reconstruct instrument overlays, physical scales or pseudocolour mixtures.
* [Windows](../src/main.cpp) and [macOS](../ports/macos-arm64/media.hpp) keep an open read-only file for page requests. The viewer reads the selected plane without copying an entire multi-gigabyte acquisition into the image buffer. Page Up and Page Down change the page. Left, Right and the navigation buttons change files. The [thumbnail provider](../src/thumbnail_decode.cpp) requests the first plane independently. For old ND2 it can stop at the first valid full-size codestream. For interleaved modern data the reader drops unselected channels while processing strips or inflating rows.
* Desktop ND2 access is bounded to 4 TiB per file. The parser limits the plane size to 32 Mi pixels and the unpacked acquisition to 256 MiB per frame with at most 65,536 output pages. These are safety limits. They do not indicate tested file sizes. Proprietary compression, split acquisitions, mosaics and arbitrary acquisition layouts remain outside the verified subset.

### Science and textures

* [FITS](../src/scientific_volume.inc) handles single-axis spectra, wide variable-array descriptors, PLIO masks and selected Rice-compressed, quantised floating-point tiles with per-tile scale, zero, missing values and subtractive dithering. The display keeps the existing bottom-up orientation. Arbitrary compressed binary tables, mixed fallback columns and other unsupported tiling profiles can still fail.
* [XISF](../src/scientific_xisf.inc) adds magnitude display for Complex32 and Complex64 data. It retains the channel layout for both interleaved and planar samples. This is a visual magnitude view. It does not expose the phase.
* [DICOM](../src/scientific_dicom.inc) recognises JPEG XL frame boundaries and keeps stored grayscale samples through the modality and windowing operations for supported lossless frames. It adds per-frame Deflate including bit-packed masks, segmented palettes, RLE colour lookup and a JPEG-LS dispatch correction. The colour and compression profiles are limited to the corresponding native readers. Documents, reports and some transfer syntaxes have no displayable pixel plane. These views are **for visual inspection only** and are unsuitable for clinical diagnosis.
* [DDS](../src/extra_formats.cpp) and [KTX/KTX2](../src/texture.inc) add selected integer and signed-normalised surface layouts, including byte-order handling for BGR channels and 16-bit RGB. These are visual mappings of texture channels. Unsupported GPU encodings, supercompression and specialised mip layouts remain possible.

### Animation and first JPEG XL thumbnails

* [JPEG XL entropy tables](../src/jxl_internal.hpp) store the symbol, frequency and offset in a single 32-bit entry. A 4,096-entry table occupies 16 KiB instead of 48 KiB. Streams without copy state can use a direct ANS path. The [modular decoder](../src/jxl_modular.cpp) evaluates channel and stream decisions once per plane and reuses exact integer quotients for weighted prediction. The [VarDCT path](../src/jxl_vardct.cpp) postpones clearing the small coefficient array until a nonzero AC term is present. These changes run on cache misses and preserve the existing resolution, colour and thumbnail filters.
* The [macOS image provider](../ports/macos-arm64/animation_surface.hpp) retains the expanded opaque indexed GIF frame directly. A frame still in use by Core Graphics is never overwritten. [Playback](../src/gif_playback.cpp) can recycle one unused buffer up to 16 MiB. For opaque GIFs that will play at least three times, the second loop can instead retain the expanded frames if all indexed replacements together fit within that 16 MiB budget. Larger sets keep only the spare buffer. Parallel expansion starts at 1,048,576 pixels to avoid scheduling overhead on small frames. Transparent frames keep their disposal and premultiplication paths.
* ARM64 [APNG compositing](../src/apng_canvas.cpp) uses NEON for mixed alpha over fully opaque spans with the same rounded division by 255. Partially transparent backgrounds keep the general blend path. The [PNG filter](../src/png.cpp) can omit the intermediate native-order row when a following filter will not read it. The [new regression cases](../tests/stage54_tests.cpp) include retained GIF frame lifetime, all 256 alpha values, PNG filter transitions and vector-width tails, stack order and lifetime, malformed maps, complex samples, binary medical frames and texture channels.

## File-level checks

### ND2

The [input manifest](stage54-nd2.jsonl) lists 106 unique SHA-256 digests, URLs, lengths and results. The [ND2 sample collection](https://github.com/tlambert03/nd2/releases/tag/test-data) supplied 78. A second collection added 28 distinct inputs from seven more repositories. The 106 files total 12,561,171,475 bytes. Seven exceed 384 MiB. The largest is 1,541,042,176 bytes.

The [file replay](../tools/stage54_planes.cpp) opened **106/106** through the same owned random-access reader used for page navigation. It indexed 15,303 pages and compared the first, middle and last page of each input with earlier reads. The old viewer did not support ND2, so it has no comparable ND2 times. These are three requests per file, including repeated pages in short series. It did not render all 15,303 pages. All 530 independent thumbnail requests succeeded. The `sizes` and `bgra131` arrays are in display, 96, 128, 256, 512 and 1,024 px order. The rolling checksum starts at zero and multiplies by 131 before adding each BGRA byte, modulo 2⁶⁴.

For 72 modern files an independent test in the lab extracted the selected source rows, inflated compressed samples, accounted for channel order and stride, and applied the grayscale display window. All selected BGRA checksums and page counts matched. Six legacy inputs and the additional 28 have consistency checks only. Independent sample processing is confined to validation.

The following single-pass measurements use Linux AMD64, two workers and seekable files backed by memory. Times exclude download, hashing and shell process startup. The five sizes are requested in ascending order. Each uses its own decode. These figures describe the tested file mix and are separate from the macOS before/after tests.

| Max edge | Median ms | p95 ms |
| ---: | ---: | ---: |
| 96 | 4.435 | 37.271 |
| 128 | 4.750 | 49.928 |
| 256 | 5.444 | 63.045 |
| 512 | 7.168 | 109.806 |
| 1,024 | 5.279 | 341.714 |

### Scientific and texture compatibility

The [scientific set](../tests/p66_scientific_corpus.jsonl), [XISF files](stage43-xisf.jsonl), selected [textures](../tests/p63_texture_corpus.jsonl) and [JPEG-LS controls](../tests/p64_legacy_corpus.jsonl) provide 1,193 distinct inputs outside the ND2 comparison. All previously successful sizes and BGRA checksums match 1.4.8. [Nine new successes](stage54-scientific-gains.jsonl) include six DICOM images and three FITS files, each with all five thumbnails. A separate CFITSIO reference read followed by the same display convention matched every BGRA byte of the three new FITS images, including the alpha of the missing sample. No reference library is included in the product.

The [replay](../tools/stage42_replay.cpp) compares memory and seekable streams on ordinary files. Oversized data uses the large-stream option. The 8,288 × 5,644 uncompressed 16-bit XISF attachment requires the dedicated large-plane read budget enabled by Explorer and Quick Look. It passed all five sizes in that mode on both builds. A smaller generic read budget rejects those requests.

| Extension | Checked | Opens 1.4.8 → 1.4.9 | Five thumbnails 1.4.8 → 1.4.9 |
| --- | ---: | ---: | ---: |
| astc | 100 | 83 → 83 | 83 → 83 |
| basis | 87 | 52 → 52 | 52 → 52 |
| czi | 4 | 4 → 4 | 4 → 4 |
| dcm | 147 | 107 → 113 | 107 → 113 |
| dds | 115 | 112 → 112 | 112 → 112 |
| fits | 154 | 106 → 109 | 106 → 109 |
| jls | 29 | 23 → 23 | 23 → 23 |
| ktx | 104 | 104 → 104 | 104 → 104 |
| ktx2 | 104 | 93 → 93 | 93 → 93 |
| map | 19 | 2 → 2 | 2 → 2 |
| nii | 10 | 10 → 10 | 10 → 10 |
| nii.gz | 100 | 100 → 100 | 100 → 100 |
| nrrd | 15 | 15 → 15 | 15 → 15 |
| ome.tif | 1 | 1 → 1 | 1 → 1 |
| ome.tiff | 3 | 3 → 3 | 3 → 3 |
| svs | 3 | 2 → 2 | 2 → 2 |
| xisf | 198 | 187 → 187 | 187 → 187 |
| Total | 1193 | 1004 → 1013 | 1004 → 1013 |

The sets mix valid images, negative fixtures, data-only tables, incomplete containers and unsupported profiles. The 180 failures include records without image pixels. The counts above are per file, with one successful thumbnail outcome requiring all five sizes. They are not a success-rate estimate for valid photographs. The collection sizes fall short of 100 for several rare formats. Signed texture channels, complex magnitudes and binary frame masks also have generated tests, which are not counted as real files.

### JPEG XL and animation fidelity

The same 100 public JPEG XL inputs gave 91 displays and five thumbnails each on both versions. Nine were rejected on both. All geometry and BGRA checksums matched the 1.4.8 records. The [scalar comparison](../tools/stage54_pixels.cpp) independently compares every returned byte and both dimensions across the automatic and scalar policies on the current build, including alpha. For all 91 readable files, the full image and five thumbnails were byte-identical across policies. The remaining nine were rejected by both policies. On the motion collection the [playback comparison](../tools/stage48_playback.cpp) checks every presented BGRA byte, delay, frame position, loop boundary and completion status between the two policies.

A [three-cycle GIF check](../tools/stage54_gif_cycles.cpp) exercised the Apple cache logic in a separate Linux unit build with the portable scheduler. All 119,313 presentations across 681 GIFs matched the serial path, including the last loop transition. None of those files demonstrated reuse of an indexed full-canvas surface on the third cycle. The generated 800 × 600 opaque CPV-2 example did, with 36 matching presentations. The Apple runs also check the actual Core Graphics surface lifetime. The speedup for repeated full-canvas frames cannot be extrapolated to every GIF.

## Compatibility and release checks

* The [general compatibility corpus](../tests/compatibility_corpus.jsonl) contains 2,736 distinct inputs and 35,712,662,275 bytes. All checks matched the recorded expectations for the image or playback and 256 px thumbnail. The 2,718 displayed images and 2,718 thumbnails include partial images, base images and still posters. There are 25 partial images, four base images, two posters and 18 expected rejections.
* The [motion set](stage48-motion.jsonl) and [additional inputs](stage48-additional.jsonl) matched all 1,485 expected playback, loop and thumbnail outcomes. The [playback check](../tools/stage48_playback.cpp) covered 681 GIFs with 39,771 frames, 460 APNGs with 30,818 frames and 344 animated WebPs with 19,296 frames. APNG uses its animation player for the first frame, including files for which the still PNG reader declines the animation. Total frame count was 89,885.
* The [vector and additional animation replay](stage51-vectors.jsonl) matched all 1,443 records, including 1,000 SVG, 100 SVGZ, 46 SVG-SMIL, 113 Lottie, 100 TGS, 55 dotLottie, 12 JNG, nine MNG, five BPG and three FLIF. The [design set](stage52-artwork.jsonl) matched all 256 expected outcomes, including eight files with no usable page content.
* The [layered artwork set](stage52-layers.jsonl) contains 558 records. The replay also regenerated compressed XCF variants and Procreate files without saved composites. All 770 positive variants matched the recorded representation, sizes and BGRA fingerprints. The three expected rejections remained rejections.
* The [document comparison](stage53-documents.jsonl) checked 3,155 PDF, DXF, PostScript, EPS, XPS, JBIG2, DjVu and Windows metafiles on the new build. The first image and all five thumbnail checks matched the previous release on 2,599 inputs. The 556 recorded rejections also matched. This pass checked initial rendering and thumbnails. The registered tests exercise page changes and zoom.
* These are overlapping suites. The corpus runs used native Linux builds of the shared code. The native regression table counts registered test executions on each independent host. The separate timing and corpus runs are outside the CTest count.
* The platform jobs verify the native applications and architecture, run the registered tests, exercise 21 HEIF sequences and compare CPV-2 with the preceding version. They also verify scalar outputs and exercise CPV-3. Windows runs include setup, upgrade and removal logic, Explorer thumbnail integration, diagnostics and updater selection. Apple runs cover AppKit, the bundled Quick Look extension, four zoom orientations, the large-image path and a separate build of the exported source kit.
* The separate 384-launch timing experiment ran on macOS 26. The [four attempts to schedule it on macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52280959904) ended without an assigned runner. The full registered tests and the independent 11-launch startup comparison per version completed on both Mac systems.
* This is hosted testing. It does not establish performance on every CPU, a physical Snapdragon or a cold filesystem. Manual Explorer and Finder sessions, a full in-place macOS installation and physical monitor response remain unverified. The Windows installers are unsigned. The macOS app and extension use ad hoc signatures. The installer is unsigned and has no Apple notarisation. Gatekeeper and local policy can affect installation and Quick Look availability. The macOS viewer lists `.nd2` as a document extension. Quick Look advertises image content types. Finder may omit previews for rare extensions such as ND2 when macOS does not classify the file as an image. The direct reader checks above exercise pixel generation independently of Finder routing.

## Native regression

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 206 | 0 |
| Windows ARM64 | 206 | 0 |
| macOS 15 arm64 | 202 | 0 |
| Linux x64 | 200 | 0 |
| Linux ARM64 | 200 | 0 |
| macOS 26 arm64 | 202 | 0 |
| **Total** | **1216** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

## Performance

The reference is 1.4.8. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.4.9. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V45 96-Core Processor | 25987.23 → 26923.18 (+3.6%) | 33501.16 → 33884.12 (+1.1%) | 101009.33 → 101881.84 (+0.9%) | 30530.82 → 31470.21 (+3.1%) | 538.13 → 538.41 (+0.1%) |
| Windows ARM64 | Cobalt 100 | 26372.28 → 26208.28 (-0.6%) | 30022.38 → 30043.28 (+0.1%) | 135332.23 → 135165.84 (-0.1%) | 31463.16 → 31304.87 (-0.5%) | 544.48 → 541.11 (-0.6%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 29716.14 → 30154.63 (+1.5%) | 31615.96 → 35027.24 (+10.8%) | 99381.68 → 115581.09 (+16.3%) | 33659.53 → 35002.35 (+4.0%) | 812.21 → 806.81 (-0.7%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 37633.10 → 37868.80 (+0.6%) | 44566.95 → 38479.67 (-13.7%) | 161334.00 → 133531.66 (-17.2%) | 44230.66 → 43011.41 (-2.8%) | 906.39 → 907.92 (+0.2%) |

## Apple silicon file and thumbnail latency

The interleaved comparison uses the [desktop file interfaces](../tools/stage25_mac_io.cpp) in fresh processes. The four generated CPV-2 files are identical for both versions. No input generation, comparison, process start or drawing time is in these measurements. OS cache stays on. For each file the two builds alternate in a balanced order with six processes per version. The JPEG XL decoding changes in this run are identical to the release. Subsequent scientific container changes are included in full regression.

Each cell shows 1.4.8 → 1.4.9 in milliseconds unless noted. First open includes reading the file. Repeat uses the next five opens in the same process. A 64 MiB decoded-image budget means the large files generally require another decode. The first thumbnail measurement at each size is a cache miss. Repeat times include rereading and comparing the complete compressed file before returning a cached bitmap. A new Quick Look process or another file can prevent reuse.

### macOS 15

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52278398645)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 105.45 → 105.10 (-0.34%) | 146.29 → 114.40 (-21.80%) | 0.0900 → 0.1138 (+26.35%) | 174.10 → 176.45 (+1.35%) |
| HEIC 48 MP, 10-bit | 399.16 → 368.00 (-7.81%) | 423.87 → 430.41 (+1.54%) | 404.9155 → 378.4090 (-6.55%) | 356.95 → 355.52 (-0.40%) |
| JPEG XL 12 MP, VarDCT | 29.30 → 28.28 (-3.46%) | 41.87 → 39.65 (-5.29%) | 0.1547 → 0.1417 (-8.43%) | 123.22 → 123.83 (+0.49%) |
| JPEG XL 24 MP, Modular | 32.85 → 40.37 (+22.89%) | 57.02 → 65.52 (+14.90%) | 31.6126 → 33.5048 (+5.99%) | 109.44 → 109.13 (-0.28%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 94.29 → 95.38 (+1.16%) | 134.91 → 107.31 (-20.46%) | 0.0158 → 0.0259 (+63.82%) | 0.0940 → 0.1078 (+14.65%) |
| HEIC 12 MP, 8-bit | 128 | 98.30 → 99.27 (+0.98%) | 146.94 → 116.42 (-20.77%) | 0.0156 → 0.0145 (-6.69%) | 0.0930 → 0.0733 (-21.19%) |
| HEIC 12 MP, 8-bit | 256 | 114.21 → 117.02 (+2.47%) | 165.16 → 124.92 (-24.36%) | 0.0242 → 0.0431 (+77.89%) | 0.1327 → 0.1853 (+39.61%) |
| HEIC 12 MP, 8-bit | 512 | 88.89 → 98.44 (+10.74%) | 178.29 → 105.13 (-41.03%) | 0.0365 → 0.0318 (-12.80%) | 0.2083 → 0.1585 (-23.89%) |
| HEIC 12 MP, 8-bit | 1024 | 100.05 → 103.80 (+3.75%) | 127.76 → 147.37 (+15.35%) | 0.4809 → 0.3427 (-28.73%) | 0.5583 → 0.5934 (+6.30%) |
| JPEG XL 12 MP, VarDCT | 96 | 27.01 → 24.12 (-10.67%) | 33.98 → 31.89 (-6.16%) | 0.0624 → 0.0343 (-45.01%) | 0.1959 → 0.1128 (-42.41%) |
| JPEG XL 12 MP, VarDCT | 128 | 27.13 → 24.00 (-11.54%) | 33.65 → 27.83 (-17.28%) | 0.0409 → 0.0612 (+49.75%) | 0.1527 → 0.1250 (-18.17%) |
| JPEG XL 12 MP, VarDCT | 256 | 33.90 → 30.58 (-9.80%) | 71.50 → 32.10 (-55.11%) | 0.0507 → 0.0410 (-19.00%) | 0.1629 → 0.1851 (+13.63%) |
| JPEG XL 12 MP, VarDCT | 512 | 25.34 → 22.89 (-9.67%) | 110.83 → 29.12 (-73.72%) | 0.0565 → 0.0633 (+11.94%) | 0.2066 → 0.1703 (-17.56%) |
| JPEG XL 12 MP, VarDCT | 1024 | 30.75 → 31.31 (+1.81%) | 37.59 → 41.40 (+10.12%) | 0.3280 → 0.3875 (+18.14%) | 0.5940 → 0.5843 (-1.62%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### macOS 26

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52290081361)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 66.25 → 70.58 (+6.54%) | 80.96 → 80.42 (-0.66%) | 0.0937 → 0.0977 (+4.27%) | 136.52 → 136.53 (+0.01%) |
| HEIC 48 MP, 10-bit | 243.16 → 268.56 (+10.44%) | 275.02 → 283.47 (+3.07%) | 223.2915 → 232.4340 (+4.09%) | 346.60 → 346.62 (+0.00%) |
| JPEG XL 12 MP, VarDCT | 22.03 → 21.14 (-4.06%) | 23.21 → 22.79 (-1.83%) | 0.1314 → 0.1249 (-4.92%) | 111.19 → 111.23 (+0.04%) |
| JPEG XL 24 MP, Modular | 27.15 → 27.39 (+0.85%) | 29.97 → 29.35 (-2.07%) | 20.6129 → 19.9900 (-3.02%) | 108.36 → 108.41 (+0.05%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 58.24 → 58.82 (+1.01%) | 68.15 → 75.87 (+11.33%) | 0.0182 → 0.0155 (-15.01%) | 0.1020 → 0.0960 (-5.94%) |
| HEIC 12 MP, 8-bit | 128 | 56.94 → 57.40 (+0.81%) | 61.35 → 73.34 (+19.54%) | 0.0179 → 0.0183 (+2.10%) | 0.0858 → 0.0907 (+5.78%) |
| HEIC 12 MP, 8-bit | 256 | 59.70 → 66.76 (+11.82%) | 68.43 → 91.82 (+34.19%) | 0.0185 → 0.0197 (+6.18%) | 0.0998 → 0.0975 (-2.25%) |
| HEIC 12 MP, 8-bit | 512 | 56.84 → 58.85 (+3.53%) | 60.05 → 66.13 (+10.12%) | 0.0321 → 0.0342 (+6.35%) | 0.1930 → 0.1807 (-6.41%) |
| HEIC 12 MP, 8-bit | 1024 | 66.27 → 66.87 (+0.90%) | 72.97 → 97.78 (+34.00%) | 0.1027 → 0.1406 (+36.92%) | 0.1891 → 0.2262 (+19.60%) |
| JPEG XL 12 MP, VarDCT | 96 | 19.60 → 18.87 (-3.73%) | 25.51 → 20.61 (-19.19%) | 0.0372 → 0.0409 (+9.79%) | 0.1353 → 0.1124 (-16.90%) |
| JPEG XL 12 MP, VarDCT | 128 | 19.78 → 18.78 (-5.08%) | 22.83 → 24.47 (+7.18%) | 0.0381 → 0.0401 (+5.19%) | 0.1247 → 0.1391 (+11.58%) |
| JPEG XL 12 MP, VarDCT | 256 | 22.73 → 21.03 (-7.45%) | 26.83 → 22.84 (-14.87%) | 0.0397 → 0.0389 (-2.00%) | 0.1407 → 0.1440 (+2.38%) |
| JPEG XL 12 MP, VarDCT | 512 | 18.97 → 18.58 (-2.04%) | 24.28 → 21.81 (-10.19%) | 0.0527 → 0.0559 (+6.17%) | 0.1987 → 0.1841 (-7.35%) |
| JPEG XL 12 MP, VarDCT | 1024 | 26.59 → 23.63 (-11.16%) | 29.86 → 33.89 (+13.47%) | 0.1538 → 0.1527 (-0.74%) | 0.4502 → 0.4421 (-1.81%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### Public HEIC and JPEG XL files on macOS 26

The [separate run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52278398626) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 222.53 → 252.37 (+13.41%) | 12.11 → 10.25 (-15.36%) | 0.2363 → 0.2506 (+6.08%) |
| HEIC 381c81913d9f | 8000×6000 | 1350.18 → 1137.55 (-15.75%) | 1239.74 → 1118.99 (-9.74%) | 1213.8700 → 1159.7800 (-4.46%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 286.60 → 300.42 (+4.82%) | 287.08 → 266.33 (-7.23%) | 0.3985 → 0.2461 (-38.24%) |
| HEIC d4ca85af5574 | 4032×3024 | 691.52 → 656.85 (-5.01%) | 12.14 → 14.20 (+17.04%) | 15.3103 → 10.7552 (-29.75%) |
| HEIC 183072b6bdb7 | 3024×4032 | 1122.18 → 1232.51 (+9.83%) | 1236.78 → 1170.97 (-5.32%) | 1182.0650 → 1188.6650 (+0.56%) |
| HEIC 4a604f5f28de | 3000×4000 | 174.89 → 182.00 (+4.07%) | 8.24 → 3.99 (-51.56%) | 5.8638 → 4.1382 (-29.43%) |
| HEIC 6a185aa94b51 | 7008×4672 | 2943.64 → 2640.41 (-10.30%) | 152.67 → 153.90 (+0.80%) | 141.4245 → 153.1645 (+8.30%) |
| HEIC 7d677d740f93 | 3024×4032 | 720.01 → 721.83 (+0.25%) | 720.59 → 693.16 (-3.81%) | 707.6965 → 662.7820 (-6.35%) |
| JXL 69d2f377330a | 2268×1512 | 722.98 → 560.01 (-22.54%) | 690.78 → 567.38 (-17.86%) | 1.2757 → 1.5488 (+21.41%) |
| JXL e1772c603a30 | 2268×1512 | 711.45 → 598.18 (-15.92%) | 793.27 → 581.19 (-26.73%) | 1.4320 → 1.4422 (+0.71%) |
| JXL a30abf0a98a7 | 2268×1512 | 755.68 → 634.11 (-16.09%) | 732.03 → 637.42 (-12.92%) | 0.9654 → 0.9871 (+2.25%) |
| JXL b86339533a63 | 2268×1512 | 841.96 → 843.06 (+0.13%) | 824.79 → 764.10 (-7.36%) | 1.1955 → 1.3579 (+13.59%) |
| JXL f626d866323d | 2268×1512 | 617.81 → 544.46 (-11.87%) | 590.41 → 526.82 (-10.77%) | 0.8570 → 0.9974 (+16.37%) |
| JXL fc2f06a2c3ef | 2268×1512 | 209.09 → 202.16 (-3.31%) | 33.25 → 22.79 (-31.46%) | 0.1857 → 0.1404 (-24.41%) |
| JXL 9ecb01bed20c | 2268×1512 | 190.75 → 189.79 (-0.50%) | 189.54 → 168.18 (-11.27%) | 0.2259 → 0.3005 (+33.05%) |
| JXL 0ff5da49a712 | 2268×1512 | 155.69 → 143.32 (-7.94%) | 130.48 → 129.21 (-0.97%) | 0.4191 → 0.3288 (-21.54%) |
| **HEIC geometric mean** | 8 inputs | 629.85 → 628.09 (-0.28%) | 124.76 → 110.13 (-11.72%) | 32.3982 → 28.0590 (-13.39%) |
| **JXL geometric mean** | 8 inputs | 433.86 → 390.09 (-10.09%) | 335.53 → 283.65 (-15.46%) | 0.6497 → 0.6717 (+3.38%) |

### Additional public files through the portable file probe

This separate timing pass covers all 188 public files in the two groups with a strict full image and a longer side above 256 px. The [C++ file probe](../tools/stage53_files.cpp) was built with the Mac port’s portable file and thumbnail code on Linux x64. There are no AppKit or Finder timings in this table. For each file, two processes per version ran in the order 1.4.8, 1.4.9, 1.4.9, 1.4.8. Early samples overlap with other regression work on the host. Each used a verified local copy and reported the first open, first 256 px thumbnail and one immediate repeat. Disk caches were enabled. Image and thumbnail dimensions, pixel CRCs and the thumbnail alpha flag matched within every quartet. All repeated thumbnails matched the first byte for byte. In the [HEIF sequence set](stage46-heif.jsonl), bird_burst.heic, 14.heic and 15.heic have a 1,280×720 primary item and a 640×360 playback track. The viewer selects the track in both releases. The still-image probe selects the primary item in both.

The [per-file data](stage54-photo-times.jsonl) uses the SHA-256 keys of the compatibility corpus. In each record, image lists the full width, height and CRC followed by thumbnail width, height, alpha flag and CRC. The two measurements for each version list open time, first thumbnail time, repeated thumbnail time and peak RSS in KiB. Times in ms are geometric means across files of the two-run means per file. The table also shows the number of inputs with a lower first-open or first-thumbnail time. This set includes small images and cases with embedded thumbnails, so it does not have the same profile as generated benchmark images.

| Input | Files | First open | First 256 px | Repeat 256 px | Faster opens | Faster first thumbnails |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| HEIC | 137 | 122.657 → 118.470 (-3.41%) | 73.528 → 71.116 (-3.28%) | 1.451 → 1.354 (-6.66%) | 80 | 74 |
| JPEG XL | 51 | 203.632 → 174.595 (-14.26%) | 170.431 → 148.840 (-12.67%) | 0.223 → 0.214 (-3.97%) | 40 | 36 |

## Time to first display

The [test entry point](../tools/stage52_paint.cpp) calls the original AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The test uses a disposable checkout. The release contains no timing entry point. The command-line test supplies a file at process entry. The deferred test supplies the name through a test environment variable and requests the file immediately after AppKit finishes launching. Earlier tests which passed the file on the command line could let AppKit request it ahead of the test callback. This version checks that there has been no earlier request. Compare versions within this run. It reports both the total time and the portion after the request. The ready-window test pumps the event loop for 350 ms before requesting the first file. For each scenario and input, eight fresh processes run in a balanced order. Each cell gives the median of four times in ms per version. Timing starts inside the C++ entry point and ends when the AppKit display call returns. The filesystem cache stays enabled. This excludes earlier loader work and physical monitor latency.

The summary is the geometric mean of 15 per-file medians. A separate pooled p95 uses the nearest rank across the 60 individual times per build and scenario. The additional GIF row covers its first frame and stays outside both aggregates. Lower times are better.

### macOS 26 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52290081361)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 331.18 → 253.91 (-23.33%) | 394.80 → 352.69 (-10.67%) | 151.86 → 126.38 (-16.78%) | 88.04 → 99.70 (+13.24%) |
| JPEG 24 MP progressive | 422.54 → 360.45 (-14.69%) | 565.15 → 559.66 (-0.97%) | 329.05 → 298.94 (-9.15%) | 241.86 → 247.43 (+2.31%) |
| JPEG 48 MP baseline | 476.68 → 440.81 (-7.53%) | 1158.71 → 1235.89 (+6.66%) | 278.24 → 288.72 (+3.77%) | 228.11 → 255.03 (+11.80%) |
| PNG 4 MP RGB | 258.88 → 236.66 (-8.58%) | 275.36 → 239.59 (-12.99%) | 63.99 → 60.81 (-4.97%) | 37.63 → 37.76 (+0.33%) |
| PNG 12 MP RGBA | 344.85 → 309.27 (-10.32%) | 374.47 → 333.45 (-10.95%) | 140.06 → 122.94 (-12.22%) | 94.74 → 89.97 (-5.03%) |
| WebP 4 MP lossless | 262.02 → 241.55 (-7.81%) | 269.80 → 236.89 (-12.20%) | 62.10 → 59.85 (-3.61%) | 26.50 → 35.48 (+33.87%) |
| WebP 12 MP lossy | 309.06 → 302.10 (-2.25%) | 378.71 → 346.28 (-8.56%) | 167.19 → 146.03 (-12.66%) | 137.52 → 127.60 (-7.21%) |
| HEIC 12 MP 8-bit | 323.81 → 277.69 (-14.24%) | 372.12 → 328.97 (-11.59%) | 150.64 → 136.33 (-9.50%) | 120.31 → 108.64 (-9.70%) |
| HEIC 48 MP 10-bit | 1208.22 → 1130.41 (-6.44%) | 1261.33 → 1276.61 (+1.21%) | 418.92 → 398.22 (-4.94%) | 435.65 → 436.90 (+0.29%) |
| AVIF 4 MP 8-bit | 273.24 → 325.72 (+19.20%) | 397.28 → 367.60 (-7.47%) | 156.47 → 143.10 (-8.54%) | 135.74 → 143.56 (+5.76%) |
| AVIF 12 MP 10-bit | 383.93 → 351.78 (-8.37%) | 532.18 → 484.57 (-8.95%) | 295.14 → 282.01 (-4.45%) | 293.40 → 275.99 (-5.93%) |
| JPEG XL 12 MP lossy | 272.75 → 287.80 (+5.52%) | 268.00 → 248.76 (-7.18%) | 93.10 → 91.25 (-1.98%) | 75.92 → 78.15 (+2.93%) |
| JPEG XL 24 MP lossless | 382.88 → 335.00 (-12.51%) | 391.07 → 336.18 (-14.04%) | 175.52 → 150.58 (-14.21%) | 118.50 → 117.20 (-1.09%) |
| GIF 800 x 600 | 284.69 → 234.58 (-17.60%) | 290.16 → 246.56 (-15.02%) | 58.58 → 53.13 (-9.31%) | 13.78 → 22.18 (+60.97%) |
| BMP 12 MP | 328.48 → 286.47 (-12.79%) | 396.04 → 344.83 (-12.93%) | 146.99 → 115.31 (-21.55%) | 63.54 → 68.97 (+8.54%) |
| BMP 48 MP | 471.12 → 448.04 (-4.90%) | 484.93 → 453.98 (-6.38%) | 252.12 → 245.40 (-2.66%) | 214.33 → 194.44 (-9.28%) |
| **Geometric mean** | 368.98 → 340.51 (-7.72%) | 445.70 → 410.19 (-7.97%) | 167.46 → 153.30 (-8.45%) | 120.37 → 123.01 (+2.19%) |
| **Pooled p95** | 1183.18 → 938.65 (-20.67%) | 1257.92 → 1287.13 (+2.32%) | 402.02 → 373.30 (-7.15%) | 390.31 → 397.61 (+1.87%) |

The 64 launches with a command-line file generated 64 open requests in 1.4.8 and 64 in 1.4.9. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

## Opening files through the Apple viewer

The [file probe](../tools/stage25_mac_io.cpp) opens each input through the viewer’s native Media constructor. Each case ran in both orders, one alternating group per input. This is a different measurement from decoding the entire in-memory CPV-2 suite or starting the viewer and drawing through AppKit. Times are in ms. SD is the population standard deviation across four run medians. The repeated p95 is the mean of the slowest of five opens in each run.

### macOS 15 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 43.58 → 45.67 (+4.8%) | 0.47 → 0.51 (+8.0%) | 0.55 → 0.63 (+14.4%) | 0.06 → 0.03 |
| JPEG 24 MP progressive | 159.25 → 147.31 (-7.5%) | 143.23 → 149.15 (+4.1%) | 157.07 → 161.34 (+2.7%) | 13.20 → 8.50 |
| JPEG 48 MP baseline | 73.58 → 75.05 (+2.0%) | 70.39 → 73.94 (+5.0%) | 82.44 → 81.20 (-1.5%) | 7.09 → 15.99 |
| PNG 4 MP RGB | 13.02 → 12.70 (-2.5%) | 0.13 → 0.13 (-5.3%) | 0.17 → 0.19 (+14.6%) | 0.04 → 0.02 |
| PNG 12 MP RGBA | 41.31 → 41.90 (+1.4%) | 0.86 → 0.88 (+2.5%) | 1.27 → 1.09 (-14.7%) | 0.15 → 0.28 |
| WebP 4 MP lossless | 6.92 → 6.80 (-1.7%) | 0.17 → 0.17 (-3.0%) | 0.23 → 0.24 (+4.3%) | 0.03 → 0.01 |
| WebP 12 MP lossy | 88.57 → 90.07 (+1.7%) | 0.25 → 0.21 (-16.9%) | 0.37 → 0.33 (-12.5%) | 0.04 → 0.02 |
| HEIC 12 MP 8-bit | 82.45 → 79.74 (-3.3%) | 0.09 → 0.08 (-8.1%) | 0.12 → 0.13 (+6.5%) | 0.01 → 0.01 |
| HEIC 48 MP 10-bit | 309.32 → 308.81 (-0.2%) | 297.82 → 311.39 (+4.6%) | 326.90 → 338.46 (+3.5%) | 4.86 → 20.26 |
| AVIF 4 MP 8-bit | 114.95 → 117.58 (+2.3%) | 0.09 → 0.07 (-17.3%) | 0.19 → 0.14 (-26.4%) | 0.00 → 0.01 |
| AVIF 12 MP 10-bit | 248.69 → 295.32 (+18.7%) | 0.17 → 0.17 (-0.2%) | 0.28 → 0.25 (-9.9%) | 0.02 → 0.00 |
| JPEG XL 12 MP lossy | 30.01 → 30.48 (+1.6%) | 0.14 → 0.17 (+15.5%) | 0.29 → 0.24 (-14.9%) | 0.02 → 0.03 |
| JPEG XL 24 MP lossless | 38.21 → 46.75 (+22.3%) | 34.32 → 37.38 (+8.9%) | 37.65 → 40.24 (+6.9%) | 5.86 → 5.41 |
| BMP 12 MP | 14.26 → 13.44 (-5.8%) | 7.05 → 7.85 (+11.4%) | 7.98 → 9.24 (+15.7%) | 0.51 → 0.57 |
| BMP 48 MP | 75.14 → 87.88 (+17.0%) | 32.78 → 33.60 (+2.5%) | 48.64 → 42.63 (-12.4%) | 5.60 → 9.60 |

### macOS 26 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 55.85 → 73.66 (+31.9%) | 0.36 → 0.37 (+5.1%) | 0.74 → 0.80 (+8.3%) | 0.02 → 0.03 |
| JPEG 24 MP progressive | 160.35 → 159.04 (-0.8%) | 135.75 → 134.32 (-1.0%) | 161.92 → 153.16 (-5.4%) | 16.44 → 24.25 |
| JPEG 48 MP baseline | 84.21 → 83.04 (-1.4%) | 63.16 → 63.44 (+0.4%) | 69.87 → 71.99 (+3.0%) | 7.57 → 4.90 |
| PNG 4 MP RGB | 21.46 → 13.56 (-36.8%) | 0.10 → 0.10 (-1.0%) | 0.13 → 0.14 (+10.0%) | 0.04 → 0.02 |
| PNG 12 MP RGBA | 41.01 → 44.00 (+7.3%) | 0.62 → 0.63 (+2.0%) | 0.97 → 0.88 (-9.2%) | 0.08 → 0.17 |
| WebP 4 MP lossless | 11.58 → 8.34 (-28.0%) | 0.21 → 0.16 (-22.6%) | 0.26 → 0.24 (-8.3%) | 0.05 → 0.03 |
| WebP 12 MP lossy | 103.61 → 125.08 (+20.7%) | 0.21 → 0.24 (+14.5%) | 0.31 → 0.33 (+8.0%) | 0.02 → 0.08 |
| HEIC 12 MP 8-bit | 90.52 → 83.28 (-8.0%) | 0.11 → 0.10 (-8.5%) | 0.14 → 0.17 (+18.9%) | 0.01 → 0.01 |
| HEIC 48 MP 10-bit | 309.14 → 323.77 (+4.7%) | 265.29 → 275.47 (+3.8%) | 285.22 → 293.46 (+2.9%) | 34.00 → 22.43 |
| AVIF 4 MP 8-bit | 127.07 → 133.25 (+4.9%) | 0.09 → 0.09 (+0.8%) | 0.14 → 0.12 (-16.3%) | 0.01 → 0.01 |
| AVIF 12 MP 10-bit | 226.08 → 245.43 (+8.6%) | 0.19 → 0.17 (-11.7%) | 0.26 → 0.26 (+0.4%) | 0.04 → 0.01 |
| JPEG XL 12 MP lossy | 30.50 → 30.76 (+0.8%) | 0.17 → 0.15 (-9.5%) | 0.23 → 0.25 (+12.3%) | 0.01 → 0.01 |
| JPEG XL 24 MP lossless | 39.75 → 41.62 (+4.7%) | 25.54 → 26.65 (+4.4%) | 29.34 → 29.91 (+1.9%) | 3.37 → 3.50 |
| BMP 12 MP | 11.45 → 22.00 (+92.2%) | 4.77 → 4.65 (-2.7%) | 5.24 → 4.93 (-6.0%) | 0.61 → 0.57 |
| BMP 48 MP | 57.19 → 87.96 (+53.8%) | 18.17 → 17.14 (-5.7%) | 19.45 → 19.50 (+0.3%) | 0.46 → 0.43 |

### macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.4.8 → 1.4.9. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 | 1339.3 → 1399.5 (+4.50%) | 588.0 → 615.7 (+4.71%) | 231.8 → 232.7 (+0.41%) | 1244.6 → 1264.7 (+1.61%) |
| macOS 26 | 1369.8 → 1474.8 (+7.66%) | 514.7 → 523.7 (+1.74%) | 234.6 → 238.7 (+1.75%) | 1264.2 → 1277.6 (+1.06%) |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The HEIC and AVIF thumbnail cases are 12 MP and 4 MP respectively, both 8-bit. JPEG XL is 12 MP lossy. The labels correspond to CPV-2 inputs 4, 7, 9 and 11. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | PNG 96 px | 30.79 → 33.75 (+9.6%) | 0.46 → 0.56 (+21.6%) | 0.71 → 0.74 (+4.3%) | 0.05 → 0.06 |
| macOS 15 arm64 | PNG 128 px | 32.66 → 30.65 (-6.1%) | 0.72 → 0.48 (-33.3%) | 1.01 → 0.67 (-33.7%) | 0.14 → 0.05 |
| macOS 15 arm64 | PNG 256 px | 33.47 → 34.63 (+3.5%) | 0.48 → 0.49 (+0.9%) | 0.69 → 0.97 (+40.3%) | 0.03 → 0.06 |
| macOS 15 arm64 | PNG 512 px | 30.87 → 32.78 (+6.2%) | 0.55 → 0.63 (+15.2%) | 0.81 → 0.89 (+9.5%) | 0.07 → 0.15 |
| macOS 15 arm64 | PNG 1024 px | 34.58 → 35.98 (+4.0%) | 0.93 → 0.87 (-7.3%) | 1.16 → 1.17 (+1.0%) | 0.05 → 0.12 |
| macOS 15 arm64 | HEIC 96 px | 73.80 → 78.41 (+6.2%) | 0.0154 → 0.0211 (+36.710%) | 0.0671 → 0.0847 (+26.133%) | 0.00 → 0.01 |
| macOS 15 arm64 | HEIC 128 px | 70.85 → 75.39 (+6.4%) | 0.0151 → 0.0143 (-5.167%) | 0.0885 → 0.0706 (-20.226%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 256 px | 71.59 → 72.07 (+0.7%) | 0.0166 → 0.0169 (+1.820%) | 0.0777 → 0.0935 (+20.343%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 512 px | 79.09 → 75.41 (-4.7%) | 0.0514 → 0.0299 (-41.905%) | 0.18 → 0.13 (-28.6%) | 0.02 → 0.00 |
| macOS 15 arm64 | HEIC 1024 px | 81.67 → 79.38 (-2.8%) | 0.22 → 0.29 (+28.6%) | 0.32 → 0.37 (+14.1%) | 0.01 → 0.04 |
| macOS 15 arm64 | AVIF 96 px | 107.33 → 111.81 (+4.2%) | 112.99 → 114.27 (+1.1%) | 120.59 → 118.87 (-1.4%) | 3.18 → 4.57 |
| macOS 15 arm64 | AVIF 128 px | 115.59 → 113.15 (-2.1%) | 108.66 → 113.35 (+4.3%) | 114.47 → 119.08 (+4.0%) | 4.15 → 3.18 |
| macOS 15 arm64 | AVIF 256 px | 110.09 → 125.17 (+13.7%) | 106.88 → 111.60 (+4.4%) | 114.37 → 122.72 (+7.3%) | 4.10 → 2.22 |
| macOS 15 arm64 | AVIF 512 px | 112.68 → 126.52 (+12.3%) | 114.84 → 114.26 (-0.5%) | 128.79 → 119.40 (-7.3%) | 2.25 → 4.20 |
| macOS 15 arm64 | AVIF 1024 px | 117.39 → 117.33 (-0.0%) | 116.82 → 125.19 (+7.2%) | 127.86 → 133.54 (+4.4%) | 2.74 → 17.93 |
| macOS 15 arm64 | JPEG XL 96 px | 24.62 → 28.87 (+17.3%) | 0.0373 → 0.0536 (+43.734%) | 0.12 → 0.17 (+38.9%) | 0.00 → 0.02 |
| macOS 15 arm64 | JPEG XL 128 px | 26.86 → 31.92 (+18.8%) | 0.0616 → 0.0630 (+2.181%) | 0.15 → 0.19 (+27.9%) | 0.03 → 0.04 |
| macOS 15 arm64 | JPEG XL 256 px | 24.97 → 32.46 (+30.0%) | 0.0388 → 0.0684 (+76.078%) | 0.22 → 0.27 (+22.1%) | 0.00 → 0.05 |
| macOS 15 arm64 | JPEG XL 512 px | 26.70 → 31.94 (+19.6%) | 0.0643 → 0.0820 (+27.500%) | 0.21 → 0.21 (+2.0%) | 0.01 → 0.04 |
| macOS 15 arm64 | JPEG XL 1024 px | 33.09 → 42.01 (+27.0%) | 0.35 → 0.35 (-0.5%) | 0.53 → 0.56 (+5.5%) | 0.05 → 0.04 |
| macOS 26 arm64 | PNG 96 px | 36.86 → 37.26 (+1.1%) | 0.35 → 0.47 (+33.5%) | 0.59 → 0.76 (+29.8%) | 0.05 → 0.22 |
| macOS 26 arm64 | PNG 128 px | 39.46 → 37.99 (-3.7%) | 0.41 → 0.31 (-23.2%) | 0.63 → 0.57 (-10.1%) | 0.10 → 0.02 |
| macOS 26 arm64 | PNG 256 px | 33.51 → 35.35 (+5.5%) | 0.35 → 0.38 (+8.7%) | 0.77 → 0.88 (+13.4%) | 0.05 → 0.06 |
| macOS 26 arm64 | PNG 512 px | 39.87 → 33.93 (-14.9%) | 0.38 → 0.46 (+22.1%) | 0.57 → 0.66 (+15.0%) | 0.10 → 0.16 |
| macOS 26 arm64 | PNG 1024 px | 39.30 → 39.62 (+0.8%) | 0.52 → 0.64 (+22.9%) | 0.99 → 1.08 (+9.6%) | 0.05 → 0.04 |
| macOS 26 arm64 | HEIC 96 px | 66.42 → 67.09 (+1.0%) | 0.0178 → 0.0170 (-4.679%) | 0.0916 → 0.1097 (+19.745%) | 0.00 → 0.00 |
| macOS 26 arm64 | HEIC 128 px | 76.90 → 68.41 (-11.0%) | 0.0195 → 0.0170 (-12.980%) | 0.11 → 0.12 (+11.4%) | 0.01 → 0.00 |
| macOS 26 arm64 | HEIC 256 px | 73.78 → 67.51 (-8.5%) | 0.0271 → 0.0196 (-27.472%) | 0.11 → 0.12 (+12.0%) | 0.01 → 0.00 |
| macOS 26 arm64 | HEIC 512 px | 70.53 → 73.10 (+3.6%) | 0.0552 → 0.0328 (-40.532%) | 0.54 → 0.18 (-65.9%) | 0.03 → 0.00 |
| macOS 26 arm64 | HEIC 1024 px | 79.75 → 70.51 (-11.6%) | 0.13 → 0.13 (-2.2%) | 0.19 → 0.22 (+15.8%) | 0.03 → 0.03 |
| macOS 26 arm64 | AVIF 96 px | 108.77 → 109.10 (+0.3%) | 117.86 → 118.94 (+0.9%) | 126.21 → 127.74 (+1.2%) | 16.57 → 13.70 |
| macOS 26 arm64 | AVIF 128 px | 112.68 → 117.55 (+4.3%) | 119.27 → 115.89 (-2.8%) | 130.03 → 138.22 (+6.3%) | 7.32 → 11.07 |
| macOS 26 arm64 | AVIF 256 px | 112.73 → 119.01 (+5.6%) | 115.22 → 117.82 (+2.3%) | 131.09 → 139.59 (+6.5%) | 11.32 → 15.90 |
| macOS 26 arm64 | AVIF 512 px | 109.32 → 109.88 (+0.5%) | 116.96 → 130.12 (+11.2%) | 128.73 → 148.72 (+15.5%) | 10.72 → 10.89 |
| macOS 26 arm64 | AVIF 1024 px | 108.69 → 111.61 (+2.7%) | 116.82 → 118.50 (+1.4%) | 127.32 → 132.33 (+3.9%) | 11.08 → 9.90 |
| macOS 26 arm64 | JPEG XL 96 px | 22.88 → 24.14 (+5.5%) | 0.0633 → 0.0407 (-35.671%) | 0.18 → 0.13 (-27.8%) | 0.03 → 0.00 |
| macOS 26 arm64 | JPEG XL 128 px | 23.95 → 27.71 (+15.7%) | 0.0415 → 0.0633 (+52.740%) | 0.14 → 0.16 (+14.0%) | 0.00 → 0.04 |
| macOS 26 arm64 | JPEG XL 256 px | 27.00 → 24.50 (-9.3%) | 0.0516 → 0.0412 (-20.125%) | 0.15 → 0.15 (+1.7%) | 0.02 → 0.00 |
| macOS 26 arm64 | JPEG XL 512 px | 20.32 → 23.70 (+16.6%) | 0.0600 → 0.0988 (+64.666%) | 0.21 → 0.25 (+15.8%) | 0.01 → 0.05 |
| macOS 26 arm64 | JPEG XL 1024 px | 29.67 → 34.68 (+16.9%) | 0.14 → 0.17 (+20.2%) | 0.45 → 0.52 (+13.9%) | 0.01 → 0.01 |

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. Throughput is in GPix/s. Both versions report the recorded rate directly in this unit. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 41.60 → 40.14 (-3.5%) | 44.98 → 43.37 (-3.6%) | 0.51 → 0.33 | 0.288511 → 0.298971 (+3.6%) |
| JPEG 24 MP progressive | 161.43 → 153.92 (-4.7%) | 179.23 → 159.64 (-10.9%) | 3.45 → 0.72 | 0.148740 → 0.155929 (+4.8%) |
| JPEG 48 MP baseline | 102.18 → 100.24 (-1.9%) | 109.92 → 111.96 (+1.9%) | 0.81 → 0.08 | 0.469775 → 0.478838 (+1.9%) |
| PNG 4 MP RGB | 10.10 → 9.76 (-3.4%) | 10.25 → 10.03 (-2.1%) | 0.21 → 0.24 | 0.396049 → 0.410216 (+3.6%) |
| PNG 12 MP RGBA | 52.23 → 54.41 (+4.2%) | 54.83 → 66.90 (+22.0%) | 0.37 → 1.85 | 0.229770 → 0.220785 (-3.9%) |
| WebP 4 MP lossless | 4.06 → 4.25 (+4.8%) | 4.25 → 4.74 (+11.6%) | 0.06 → 0.03 | 0.985699 → 0.940696 (-4.6%) |
| WebP 12 MP lossy | 94.11 → 93.87 (-0.2%) | 96.76 → 99.21 (+2.5%) | 0.44 → 0.51 | 0.127517 → 0.127837 (+0.3%) |
| HEIC 12 MP 8-bit | 85.66 → 73.32 (-14.4%) | 87.79 → 78.03 (-11.1%) | 10.77 → 0.46 | 0.142346 → 0.163678 (+15.0%) |
| HEIC 48 MP 10-bit | 376.60 → 323.35 (-14.1%) | 409.79 → 341.34 (-16.7%) | 53.21 → 3.90 | 0.130051 → 0.148469 (+14.2%) |
| AVIF 4 MP 8-bit | 139.97 → 138.38 (-1.1%) | 155.33 → 139.73 (-10.0%) | 3.62 → 1.04 | 0.028596 → 0.028908 (+1.1%) |
| AVIF 12 MP 10-bit | 291.02 → 279.99 (-3.8%) | 339.79 → 299.69 (-11.8%) | 7.64 → 2.46 | 0.041263 → 0.042862 (+3.9%) |
| JPEG XL 12 MP lossy | 24.64 → 23.35 (-5.2%) | 29.97 → 24.72 (-17.5%) | 0.09 → 0.31 | 0.487035 → 0.514051 (+5.5%) |
| JPEG XL 24 MP lossless | 59.81 → 61.38 (+2.6%) | 67.06 → 74.53 (+11.1%) | 1.42 → 1.53 | 0.401486 → 0.391232 (-2.6%) |
| BMP 12 MP | 7.06 → 7.16 (+1.5%) | 7.56 → 7.27 (-3.9%) | 0.14 → 0.15 | 1.701215 → 1.676789 (-1.4%) |
| BMP 48 MP | 27.16 → 27.29 (+0.5%) | 28.48 → 28.10 (-1.3%) | 0.28 → 0.55 | 1.767338 → 1.759434 (-0.4%) |
| JPEG 256 px | 13.84 → 13.64 (-1.5%) | 13.96 → 14.28 (+2.3%) | 0.07 → 0.03 | 0.003550 → 0.003603 (+1.5%) |
| PNG 256 px | 40.64 → 40.37 (-0.6%) | 40.90 → 40.74 (-0.4%) | 0.13 → 0.37 | 0.001210 → 0.001218 (+0.7%) |
| WebP 256 px | 98.16 → 100.36 (+2.2%) | 103.04 → 105.91 (+2.8%) | 0.95 → 1.66 | 0.000501 → 0.000490 (-2.2%) |
| HEIC 256 px | 85.97 → 79.22 (-7.8%) | 92.04 → 82.99 (-9.8%) | 6.69 → 0.07 | 0.000575 → 0.000620 (+7.9%) |
| AVIF 256 px | 140.35 → 139.74 (-0.4%) | 160.65 → 142.73 (-11.2%) | 0.23 → 1.50 | 0.000467 → 0.000469 (+0.5%) |
| JPEG XL 256 px | 28.95 → 28.24 (-2.4%) | 30.00 → 30.04 (+0.1%) | 0.22 → 0.03 | 0.001698 → 0.001740 (+2.5%) |
| GIF 256 px | 1.10 → 1.11 (+1.1%) | 1.16 → 1.21 (+4.5%) | 0.02 → 0.04 | 0.044616 → 0.044147 (-1.1%) |
| Animated WebP 256 px | 6.79 → 6.79 (-0.1%) | 6.81 → 6.86 (+0.9%) | 0.04 → 0.04 | 0.005429 → 0.005433 (+0.1%) |
| APNG 256 px | 6.00 → 6.02 (+0.3%) | 6.06 → 6.05 (-0.2%) | 0.03 → 0.09 | 0.006142 → 0.006128 (-0.2%) |
| BMP 256 px | 6.53 → 6.40 (-2.0%) | 6.73 → 6.70 (-0.4%) | 0.05 → 0.17 | 0.007533 → 0.007691 (+2.1%) |
| GIF 800 x 600 | 2.56 → 2.50 (-2.5%) | 2.66 → 2.75 (+3.4%) | 0.02 → 0.19 | 2.247356 → 2.316972 (+3.1%) |
| Animated WebP 1080p | 19.13 → 19.43 (+1.6%) | 21.26 → 21.88 (+2.9%) | 0.38 → 0.08 | 1.301368 → 1.280798 (-1.6%) |
| APNG 1080p | 24.13 → 23.81 (-1.3%) | 25.49 → 26.11 (+2.4%) | 0.01 → 0.19 | 1.031405 → 1.045073 (+1.3%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 58.10 → 57.92 (-0.3%) | 58.42 → 58.08 (-0.6%) | 0.07 → 0.23 | 0.206527 → 0.207193 (+0.3%) |
| JPEG 24 MP progressive | 156.88 → 163.07 (+3.9%) | 157.23 → 167.81 (+6.7%) | 0.12 → 5.34 | 0.152987 → 0.147334 (-3.7%) |
| JPEG 48 MP baseline | 86.20 → 84.90 (-1.5%) | 86.82 → 85.27 (-1.8%) | 0.60 → 0.06 | 0.556873 → 0.565399 (+1.5%) |
| PNG 4 MP RGB | 8.52 → 8.59 (+0.9%) | 8.62 → 8.65 (+0.3%) | 0.01 → 0.05 | 0.469619 → 0.465489 (-0.9%) |
| PNG 12 MP RGBA | 56.74 → 56.63 (-0.2%) | 57.01 → 57.12 (+0.2%) | 0.52 → 0.06 | 0.211498 → 0.211907 (+0.2%) |
| WebP 4 MP lossless | 2.64 → 2.68 (+1.3%) | 2.70 → 2.69 (-0.1%) | 0.02 → 0.00 | 1.513099 → 1.493765 (-1.3%) |
| WebP 12 MP lossy | 82.12 → 82.20 (+0.1%) | 84.19 → 83.99 (-0.2%) | 0.05 → 0.04 | 0.146128 → 0.145989 (-0.1%) |
| HEIC 12 MP 8-bit | 97.39 → 97.88 (+0.5%) | 98.14 → 98.63 (+0.5%) | 0.59 → 0.92 | 0.123225 → 0.122607 (-0.5%) |
| HEIC 48 MP 10-bit | 401.88 → 403.65 (+0.4%) | 414.10 → 407.49 (-1.6%) | 1.40 → 0.36 | 0.119441 → 0.118914 (-0.4%) |
| AVIF 4 MP 8-bit | 174.02 → 175.28 (+0.7%) | 174.84 → 175.61 (+0.4%) | 0.43 → 0.25 | 0.022986 → 0.022821 (-0.7%) |
| AVIF 12 MP 10-bit | 328.58 → 329.99 (+0.4%) | 329.12 → 330.87 (+0.5%) | 0.38 → 0.05 | 0.036521 → 0.036365 (-0.4%) |
| JPEG XL 12 MP lossy | 23.63 → 23.29 (-1.4%) | 23.99 → 23.85 (-0.6%) | 0.06 → 0.04 | 0.507887 → 0.515195 (+1.4%) |
| JPEG XL 24 MP lossless | 34.04 → 34.93 (+2.6%) | 35.26 → 36.41 (+3.3%) | 0.18 → 0.52 | 0.705019 → 0.687192 (-2.5%) |
| BMP 12 MP | 6.31 → 6.41 (+1.5%) | 6.38 → 6.61 (+3.6%) | 0.05 → 0.04 | 1.900670 → 1.873210 (-1.4%) |
| BMP 48 MP | 25.81 → 26.38 (+2.2%) | 26.52 → 28.21 (+6.3%) | 0.15 → 0.10 | 1.859479 → 1.819864 (-2.1%) |
| JPEG 256 px | 18.55 → 18.58 (+0.2%) | 18.65 → 18.62 (-0.2%) | 0.02 → 0.02 | 0.002649 → 0.002645 (-0.2%) |
| PNG 256 px | 54.48 → 53.77 (-1.3%) | 54.59 → 53.82 (-1.4%) | 0.03 → 0.02 | 0.000902 → 0.000914 (+1.3%) |
| WebP 256 px | 85.33 → 85.58 (+0.3%) | 86.56 → 86.13 (-0.5%) | 0.07 → 0.13 | 0.000576 → 0.000574 (-0.3%) |
| HEIC 256 px | 104.84 → 105.04 (+0.2%) | 105.21 → 105.36 (+0.1%) | 0.31 → 0.02 | 0.000469 → 0.000468 (-0.2%) |
| AVIF 256 px | 180.68 → 185.82 (+2.8%) | 181.04 → 187.61 (+3.6%) | 0.28 → 3.50 | 0.000363 → 0.000353 (-2.7%) |
| JPEG XL 256 px | 26.39 → 25.82 (-2.2%) | 27.21 → 26.28 (-3.4%) | 0.16 → 0.12 | 0.001862 → 0.001904 (+2.2%) |
| GIF 256 px | 0.88 → 0.86 (-1.8%) | 0.92 → 0.93 (+0.4%) | 0.00 → 0.02 | 0.055821 → 0.056842 (+1.8%) |
| Animated WebP 256 px | 7.50 → 7.52 (+0.3%) | 7.66 → 7.58 (-1.0%) | 0.00 → 0.04 | 0.004917 → 0.004903 (-0.3%) |
| APNG 256 px | 7.35 → 7.27 (-1.1%) | 7.57 → 7.30 (-3.5%) | 0.03 → 0.04 | 0.005013 → 0.005069 (+1.1%) |
| BMP 256 px | 8.05 → 8.21 (+2.1%) | 8.16 → 8.47 (+3.8%) | 0.07 → 0.11 | 0.006108 → 0.005985 (-2.0%) |
| GIF 800 x 600 | 1.79 → 1.81 (+1.0%) | 1.83 → 1.87 (+2.2%) | 0.03 → 0.00 | 3.215947 → 3.183643 (-1.0%) |
| Animated WebP 1080p | 11.15 → 11.19 (+0.4%) | 11.27 → 11.46 (+1.7%) | 0.01 → 0.02 | 2.232551 → 2.224137 (-0.4%) |
| APNG 1080p | 24.63 → 24.38 (-1.0%) | 24.67 → 24.52 (-0.6%) | 0.05 → 0.15 | 1.010396 → 1.020695 (+1.0%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 54.42 → 51.52 (-5.3%) | 66.07 → 57.28 (-13.3%) | 6.60 → 4.39 | 0.223492 → 0.234826 (+5.1%) |
| JPEG 24 MP progressive | 169.09 → 163.60 (-3.2%) | 189.25 → 173.95 (-8.1%) | 15.65 → 11.10 | 0.143143 → 0.147407 (+3.0%) |
| JPEG 48 MP baseline | 81.05 → 80.71 (-0.4%) | 124.20 → 105.01 (-15.5%) | 6.41 → 2.27 | 0.596158 → 0.595236 (-0.2%) |
| PNG 4 MP RGB | 5.56 → 5.83 (+4.9%) | 6.49 → 6.20 (-4.5%) | 0.75 → 0.24 | 0.734092 → 0.687451 (-6.4%) |
| PNG 12 MP RGBA | 36.29 → 36.67 (+1.1%) | 42.25 → 41.05 (-2.8%) | 2.88 → 2.20 | 0.332780 → 0.328454 (-1.3%) |
| WebP 4 MP lossless | 2.61 → 2.56 (-1.8%) | 3.47 → 2.86 (-17.4%) | 0.40 → 0.43 | 1.567893 → 1.599201 (+2.0%) |
| WebP 12 MP lossy | 84.47 → 90.41 (+7.0%) | 93.57 → 96.79 (+3.4%) | 7.72 → 6.24 | 0.143265 → 0.133406 (-6.9%) |
| HEIC 12 MP 8-bit | 86.43 → 91.23 (+5.6%) | 95.99 → 101.78 (+6.0%) | 9.68 → 13.53 | 0.140808 → 0.134517 (-4.5%) |
| HEIC 48 MP 10-bit | 371.54 → 378.63 (+1.9%) | 400.46 → 422.33 (+5.5%) | 21.33 → 41.08 | 0.129645 → 0.128461 (-0.9%) |
| AVIF 4 MP 8-bit | 131.93 → 126.95 (-3.8%) | 151.87 → 140.05 (-7.8%) | 11.89 → 15.69 | 0.030572 → 0.032006 (+4.7%) |
| AVIF 12 MP 10-bit | 288.83 → 271.40 (-6.0%) | 309.68 → 311.01 (+0.4%) | 29.73 → 17.23 | 0.041947 → 0.044406 (+5.9%) |
| JPEG XL 12 MP lossy | 26.39 → 23.51 (-10.9%) | 33.64 → 28.57 (-15.1%) | 4.44 → 2.35 | 0.466167 → 0.515227 (+10.5%) |
| JPEG XL 24 MP lossless | 35.58 → 31.60 (-11.2%) | 43.06 → 36.38 (-15.5%) | 9.85 → 6.10 | 0.716296 → 0.784452 (+9.5%) |
| BMP 12 MP | 7.11 → 6.40 (-9.9%) | 9.31 → 7.53 (-19.1%) | 0.15 → 0.88 | 1.689470 → 1.908002 (+12.9%) |
| BMP 48 MP | 33.22 → 29.02 (-12.6%) | 53.55 → 51.64 (-3.6%) | 2.19 → 3.61 | 1.451883 → 1.679336 (+15.7%) |
| JPEG 256 px | 20.19 → 21.82 (+8.1%) | 22.59 → 27.51 (+21.8%) | 1.41 → 2.60 | 0.002447 → 0.002288 (-6.5%) |
| PNG 256 px | 38.46 → 37.09 (-3.6%) | 42.22 → 42.97 (+1.8%) | 4.48 → 7.23 | 0.001298 → 0.001369 (+5.5%) |
| WebP 256 px | 98.36 → 96.97 (-1.4%) | 114.72 → 103.61 (-9.7%) | 4.55 → 10.41 | 0.000501 → 0.000513 (+2.5%) |
| HEIC 256 px | 100.77 → 93.86 (-6.9%) | 110.49 → 105.97 (-4.1%) | 3.58 → 12.29 | 0.000488 → 0.000534 (+9.4%) |
| AVIF 256 px | 155.94 → 142.31 (-8.7%) | 193.01 → 174.21 (-9.7%) | 22.99 → 21.90 | 0.000428 → 0.000473 (+10.5%) |
| JPEG XL 256 px | 37.22 → 26.83 (-27.9%) | 43.09 → 34.35 (-20.3%) | 13.52 → 1.36 | 0.001467 → 0.001837 (+25.2%) |
| GIF 256 px | 1.23 → 0.92 (-24.8%) | 1.77 → 1.33 (-24.6%) | 0.19 → 0.38 | 0.041202 → 0.063255 (+53.5%) |
| Animated WebP 256 px | 6.13 → 4.76 (-22.3%) | 7.73 → 5.78 (-25.2%) | 0.91 → 0.13 | 0.006151 → 0.007746 (+25.9%) |
| APNG 256 px | 6.25 → 6.73 (+7.8%) | 8.80 → 8.63 (-1.8%) | 0.63 → 1.34 | 0.005960 → 0.005675 (-4.8%) |
| BMP 256 px | 5.61 → 5.26 (-6.2%) | 7.35 → 6.05 (-17.6%) | 0.65 → 0.49 | 0.008867 → 0.009418 (+6.2%) |
| GIF 800 x 600 | 2.68 → 2.22 (-17.0%) | 3.28 → 3.06 (-6.7%) | 0.48 → 0.70 | 2.212751 → 2.806849 (+26.8%) |
| Animated WebP 1080p | 18.54 → 14.79 (-20.2%) | 25.38 → 16.01 (-36.9%) | 8.13 → 0.85 | 1.538957 → 1.687402 (+9.6%) |
| APNG 1080p | 30.30 → 25.42 (-16.1%) | 38.17 → 32.01 (-16.2%) | 9.66 → 1.64 | 0.887916 → 0.982761 (+10.7%) |

### macOS 26 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 44.11 → 46.18 (+4.7%) | 54.47 → 54.37 (-0.2%) | 4.46 → 3.90 | 0.274785 → 0.261607 (-4.8%) |
| JPEG 24 MP progressive | 140.32 → 155.25 (+10.6%) | 157.51 → 165.33 (+5.0%) | 8.68 → 22.59 | 0.171705 → 0.157621 (-8.2%) |
| JPEG 48 MP baseline | 63.84 → 57.57 (-9.8%) | 75.54 → 77.66 (+2.8%) | 8.05 → 3.44 | 0.763992 → 0.836863 (+9.5%) |
| PNG 4 MP RGB | 5.12 → 5.14 (+0.3%) | 5.49 → 5.55 (+1.1%) | 0.50 → 0.26 | 0.789212 → 0.780550 (-1.1%) |
| PNG 12 MP RGBA | 38.62 → 34.21 (-11.4%) | 42.07 → 37.44 (-11.0%) | 3.62 → 3.33 | 0.313505 → 0.354014 (+12.9%) |
| WebP 4 MP lossless | 1.73 → 1.55 (-10.0%) | 2.23 → 1.87 (-16.1%) | 0.07 → 0.14 | 2.318981 → 2.592549 (+11.8%) |
| WebP 12 MP lossy | 82.73 → 77.48 (-6.4%) | 94.45 → 85.40 (-9.6%) | 3.60 → 7.57 | 0.145325 → 0.156253 (+7.5%) |
| HEIC 12 MP 8-bit | 66.40 → 69.05 (+4.0%) | 75.22 → 79.20 (+5.3%) | 4.91 → 8.57 | 0.181707 → 0.176686 (-2.8%) |
| HEIC 48 MP 10-bit | 280.85 → 270.53 (-3.7%) | 297.17 → 288.43 (-2.9%) | 26.29 → 41.01 | 0.172557 → 0.181137 (+5.0%) |
| AVIF 4 MP 8-bit | 113.02 → 121.94 (+7.9%) | 125.52 → 159.78 (+27.3%) | 12.71 → 11.59 | 0.035859 → 0.033106 (-7.7%) |
| AVIF 12 MP 10-bit | 207.50 → 226.42 (+9.1%) | 235.80 → 243.59 (+3.3%) | 15.20 → 24.15 | 0.058164 → 0.053644 (-7.8%) |
| JPEG XL 12 MP lossy | 18.23 → 20.54 (+12.7%) | 20.75 → 23.56 (+13.5%) | 1.39 → 1.89 | 0.662639 → 0.589534 (-11.0%) |
| JPEG XL 24 MP lossless | 23.48 → 22.53 (-4.1%) | 26.30 → 23.91 (-9.1%) | 1.25 → 0.53 | 1.024839 → 1.065780 (+4.0%) |
| BMP 12 MP | 3.80 → 3.71 (-2.4%) | 4.46 → 4.18 (-6.3%) | 0.29 → 0.22 | 3.174935 → 3.246079 (+2.2%) |
| BMP 48 MP | 12.63 → 13.17 (+4.3%) | 14.60 → 14.59 (-0.1%) | 1.04 → 1.26 | 3.826776 → 3.679733 (-3.8%) |
| JPEG 256 px | 18.11 → 19.59 (+8.1%) | 19.37 → 21.61 (+11.6%) | 0.83 → 2.28 | 0.002719 → 0.002545 (-6.4%) |
| PNG 256 px | 31.04 → 34.32 (+10.6%) | 34.84 → 42.66 (+22.4%) | 1.27 → 3.45 | 0.001586 → 0.001447 (-8.8%) |
| WebP 256 px | 74.87 → 82.71 (+10.5%) | 82.62 → 89.85 (+8.8%) | 3.65 → 4.67 | 0.000658 → 0.000596 (-9.4%) |
| HEIC 256 px | 57.88 → 67.00 (+15.7%) | 63.10 → 76.54 (+21.3%) | 5.78 → 10.04 | 0.000858 → 0.000750 (-12.5%) |
| AVIF 256 px | 106.45 → 127.90 (+20.1%) | 116.26 → 145.72 (+25.3%) | 13.99 → 15.10 | 0.000626 → 0.000520 (-16.9%) |
| JPEG XL 256 px | 20.88 → 23.61 (+13.1%) | 24.33 → 25.69 (+5.6%) | 1.94 → 2.71 | 0.002374 → 0.002111 (-11.1%) |
| GIF 256 px | 0.83 → 1.08 (+30.0%) | 1.00 → 1.17 (+17.4%) | 0.17 → 0.15 | 0.061768 → 0.046347 (-25.0%) |
| Animated WebP 256 px | 3.71 → 4.34 (+17.0%) | 4.53 → 5.12 (+13.0%) | 0.70 → 0.47 | 0.010281 → 0.008586 (-16.5%) |
| APNG 256 px | 4.79 → 5.43 (+13.4%) | 5.39 → 6.54 (+21.4%) | 0.62 → 0.32 | 0.007841 → 0.006817 (-13.1%) |
| BMP 256 px | 4.53 → 5.36 (+18.3%) | 4.99 → 6.52 (+30.6%) | 0.36 → 0.57 | 0.010928 → 0.009283 (-15.1%) |
| GIF 800 x 600 | 1.41 → 1.79 (+26.6%) | 1.56 → 2.40 (+53.7%) | 0.11 → 0.28 | 4.101001 → 3.308614 (-19.3%) |
| Animated WebP 1080p | 11.02 → 13.12 (+19.1%) | 11.99 → 15.10 (+25.9%) | 0.38 → 2.00 | 2.261504 → 1.939560 (-14.2%) |
| APNG 1080p | 18.89 → 23.16 (+22.6%) | 21.08 → 30.37 (+44.1%) | 1.67 → 4.18 | 1.327828 → 1.111176 (-16.3%) |

## Navigation in large folders

The [folder test](../tools/stage53_folder.cpp) populates a separate temporary folder for each run with 10,000 supported file names in eight formats, 1,000 unsupported files and 100 directories named like images. The files are empty. The test measures the native selectors without file decoding. It checks both neighbours, wraparound in both directions and list updates after insertion and rename. Windows may reuse its directory index while the change watch remains valid. The Mac reader scans the folder and keeps the two nearest entries.

The [job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52280959831) runs the two versions twice each in balanced order. In milliseconds, the first column is the mean first lookup, followed by the median and nearest-rank p95 of the 80 following lookups per version. The last column averages the first lookup after each change. Neither selector changed in this release. The two x64 first lookups were 31 and 61 ms in the earlier build and 5 and 388 ms in the new one. The Windows ARM64 results also include a 241 ms outlier in the previous version. These first lookups are too variable to establish a change in performance.

| Host | First | Following | Following p95 | After change |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 23.7212 → 5.6620 | 0.0012 → 0.0009 | 0.0019 → 0.0011 | 5.0999 → 5.0188 |
| Windows ARM64 | 5.5418 → 5.2547 | 0.0014 → 0.0010 | 0.0025 → 0.0013 | 4.7061 → 4.1501 |
| macOS 26 arm64 | 29.2304 → 34.2803 | 26.8843 → 23.0713 | 45.1298 → 31.1839 | 30.1255 → 21.1432 |

## Large raster and animation checks

The [large raster test](../tests/large_raster_tests.cpp) streams generated 24-bit BMP input. The table shows a single 256 px thumbnail request per size and version in ms. Maximum read size did not increase and stayed at or below 510,000 bytes. The same suite verifies full-size crops, an overview and viewport access. These single timings indicate scale and can vary substantially.

| Host | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 40.41 → 36.11 | 58.88 → 42.26 | 69.87 → 76.92 | 139.42 → 138.08 |
| Windows ARM64 | 62.73 → 65.33 | 80.72 → 79.44 | 114.35 → 113.62 | 229.20 → 227.94 |
| macOS 15 arm64 | 36.78 → 36.35 | 42.68 → 47.78 | 90.19 → 101.48 | 196.72 → 177.10 |
| macOS 26 arm64 | 38.88 → 34.57 | 44.29 → 44.35 | 93.05 → 117.81 | 189.76 → 177.83 |

The [frame test](../tests/stage28_render.cpp) times in-memory rendering. Each value in ms is the average of the two per-run medians. Pixel fingerprints matched in every rendering, focus and colour probe. This measures rendering cost separately from playback pacing.

| Host | GIF | APNG | WebP | SVG motion | Lottie motion |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.190 → 0.192 | 0.094 → 0.104 | 0.254 → 0.266 | 0.699 → 0.702 | 0.200 → 0.206 |
| Windows ARM64 | 0.370 → 0.366 | 0.149 → 0.131 | 0.445 → 0.440 | 0.792 → 0.770 | 0.061 → 0.061 |
| macOS 15 arm64 | 0.416 → 0.408 | 0.145 → 0.141 | 0.376 → 0.417 | 0.564 → 0.524 | 0.089 → 0.101 |
| macOS 26 arm64 | 0.362 → 0.348 | 0.089 → 0.121 | 0.302 → 0.414 | 0.622 → 0.557 | 0.098 → 0.089 |

In the [Apple surface test](../tests/stage34_apple.cpp), the animation player advances through 12 GIF frames. The test retains the first 12 surfaces across 16 further loops, releases the player and verifies all retained pixels. Values are the median of four per-run medians and of four per-run maxima, in ms per loop.

| Host | Median | Maximum |
| --- | ---: | ---: |
| macOS 15 arm64 | 0.632 → 0.006 | 1.236 → 3.131 |
| macOS 26 arm64 | 0.844 → 0.006 | 1.539 → 4.755 |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.4.8 → 1.4.9 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 58.96 → 54.80 | 53.99 → 52.37 | 63.50 → 60.65 |
| Windows ARM64 | 64.94 → 56.83 | 53.17 → 54.41 | 57.74 → 58.74 |
| macOS 15 arm64 | 617.98 → 387.74 | 230.74 → 194.19 | 275.67 → 270.17 |
| macOS 26 arm64 | 869.14 → 406.75 | 671.43 → 475.21 | 828.49 → 798.40 |

The native 1.4.9 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.89 | 7.89 | 653.109 |
| Windows ARM64 | 9.39 | 9.43 | 9.43 | 621.074 |
| macOS 15 arm64 | 6.50 | 10.14 | 10.16 | 438.321 |
| macOS 26 arm64 | 6.33 | 6.33 | 6.33 | 448.051 |

## Binary sizes

KiB, 1.4.8 → 1.4.9. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism. The size comparison uses the 1.4.8 package from macOS 15 and the 1.4.9 package from macOS 15. Each startup comparison uses the same host and toolchain for both versions.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7244.5 → 7330.5 | 5122.0 → 5205.5 | 13844.5 → 14014.5 | 461.5 → 461.5 |
| Windows ARM64 | 6796.0 → 6879.0 | 4656.0 → 4735.5 | 12916.5 → 13079.5 | 461.0 → 461.0 |
| macOS 15 arm64 | 6151.3 → 6245.7 | 5501.1 → 5594.7 | 6035.3 → 6158.3 | — |

## Formats still under investigation

The release adds only `.nd2` to the registry. The production code contains no vendor SDK, system media decoder, downloaded model or third-party codec.

### Camera data

I checked 2,020 catalogue entries at [raw.pixls.us](https://raw.pixls.us/), the [RAW Samples archive](https://rawsamples.ch/index.php/en/), the [image format collection](https://sembiance.com/fileFormatSamples/image/) and public repository searches. None yielded a file for these six extensions with both a verifiable origin and the expected camera or compression structure. A matching suffix alone is insufficient. The registry and installer make no new promises for any of these six.

| Requested data | Evidence still needed |
| --- | --- |
| Casio BAY | An original camera capture with model, dimensions and a reference rendering. Casio QV CAM files are a different test. |
| Phase One CAP | A real capture with a sensor plane. The search also returned unrelated packet captures. |
| OBM | A camera original and independent image geometry. Files using this suffix for other data cannot establish support. |
| Pentax PTX | An original identified as PTX, distinct from the PEF and DNG samples already available. GPU code in PTX files is unrelated. |
| PXN | A verified camera file, its packing and a reference image. |
| Rawzor RWZ | Original encoded bytes, the matching uncompressed camera file, and a verifiable description of the lossless bitstream. A product description cannot establish bit-exact recovery. |

### Feasibility and distribution

| Format | Access and current decision |
| --- | --- |
| [JPEG AI](https://jpeg.org/jpegai/) | [ITU-T T.840.1](https://www.itu.int/rec/T-REC-T.840.1) defines core coding. The [software listing](https://jpeg.org/jpegai/software.html) is a starting point for validation. The project still needs pinned conformance bitstreams, expected samples and verified redistribution terms for the required model parameters. A native implementation would require deterministic inference, precision tests and memory limits before testing thumbnail latency. No JPEG AI inputs were qualified. |
| ECW | All three [OSGeo samples](https://download.osgeo.org/gdal/data/ecw/) were rejected by both display and thumbnail paths. The [documented SDK route](https://gdal.org/en/stable/drivers/raster/ecw.html) requires a separate licence review. I found no verified complete bitstream description sufficient to implement the wavelet and resolution levels independently. |
| MrSID | All four [OSGeo inputs](https://download.osgeo.org/gdal/data/mrsid/) were rejected, covering MG2 and lossless MG3. The [format description](https://www.loc.gov/preservation/digital/formats/fdd/fdd000031.shtml) and [SDK documentation](https://gdal.org/en/stable/drivers/raster/mrsid.html) leave the native decoding details and applicable rights unresolved. Test block access, colour and overview levels independently if the required specifications become available. |
| WSQ | The [WSQ 3.1 specification and certification route](https://fbibiospecs.fbi.gov/certifications-1/wsq), [NIST procedure](https://www.nist.gov/programs-projects/wsq-certification-procedure) and [NBIS reference](https://www.nist.gov/services-resources/software/nist-biometric-image-software-nbis) make a native decoder plausible. NIST lists raw and PGM references. No rights-cleared, compressed reference set was verified here. Start with synthetic non-biometric images, bounded marker and Huffman decoding, inverse quantisation and wavelet synthesis. Review applicable rights and conformance separately. No certification is claimed. |

The [geospatial manifest](stage54-geospatial.jsonl) records URL, byte length, digest, signature and actual rejection results. These seven files are outside the successful image counts. No image payloads are included.

## Reproducing the checks

* The [tested revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/e8781eea5ee4b5269c088fb6b8c2022988921acb0ec035df07657deaf8b49a48) contains the shipping changes. The [primary matrix](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52287214646), [macOS 26.7.3 qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52290081361) and [Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52287214657) use these production and test sources. The macOS 26 job combines the platform tests with the file and AppKit probes in a single allocation, using the same production source tree and CTest inputs. The [workflow files](../history/workflows/) are archived after publication.
* The [public photo comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52278398626) and [macOS 15 generated file timings](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52278398645) use the first performance commit. The [folder check](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52280959831) uses the subsequent scientific build. The following commits add file-backed ND2 paging and refine repeated GIF playback on macOS. The early JPEG XL and first-display probes do not exercise that GIF loop change. The final matrix measures animation again. Separate before/after measurements must be compared within their own job. Numbers from distinct machines and runs are kept separate.
* An earlier version tried dispatching palette expansion starting at 393,216 pixels. In [four macOS 26 runs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52283349360), the CPV-2 GIF test took 1.93 ms compared with 1.32 ms on 1.4.8. The [macOS 15 run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52280959955) also showed slower GIF decoding even though presentation improved. These are intermediate results. The final build restores the larger parallel threshold and reuses small opaque cycles. Its before/after timings are reported separately above.
* On the development branch, configure a Release build with CMake, build the registered tests and run CTest with `--output-on-failure`. The new checks are in [stage54_tests.cpp](../tests/stage54_tests.cpp). Link the [stack reader](../tools/stage54_planes.cpp) and [pixel comparison](../tools/stage54_pixels.cpp) separately to `cpv_thumbnail_core` and `cpv_codec` with the same include paths and platform options as the existing [corpus probe](../tools/stage42_replay.cpp). Verify length and SHA-256 before decoding each external file. Pass the path to the stack reader or supply the other probes with binary standard input. These tests are outside the shipping kits.
* The production export and source package checks cover the C++ code, build definitions and resources. Each platform package includes its own build instructions. The diagnostic and installer components remain part of the Windows build. No portable download or standalone shell extension is attached to the release.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.4.9) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52296431213)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.4.8 and skipped the update from 1.4.9.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.4.9-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.9/ClassicPhotoViewer-1.4.9-Windows-ARM64-source.zip) | 1804746 | `96a3dac86f330d216c1c5273332c97038d6f71ce02a00b270c5db4d36fc52b06` |
| [ClassicPhotoViewer-1.4.9-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.9/ClassicPhotoViewer-1.4.9-Windows-x64-AMD64-source.zip) | 1806343 | `5063419a5446c0f3aca5d80ed0d2d0b50ed2b107728f191e78accd93488d030e` |
| [ClassicPhotoViewer-1.4.9-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.9/ClassicPhotoViewer-1.4.9-macOS-Apple-silicon-arm64-source.zip) | 1653368 | `8ac3f57296ad49054267f608a1fba1cfa2cbeaa746e4102fd1ddb947cb79ad00` |
| [ClassicPhotoViewer-1.4.9-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.9/ClassicPhotoViewer-1.4.9-macOS-Apple-silicon-arm64.pkg) | 6306128 | `88d5b3e4dd26c859a139c2ff46cc48efe58def3bb96c160f298f9f85f503f0b2` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.9/ClassicPhotoViewerSetup-arm64.exe) | 13393408 | `8176be24921ca05a688deb28b7fc5b38ce800236855f3923ad16715fcd56655d` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.9/ClassicPhotoViewerSetup.exe) | 14350848 | `702b025ba37398ace080bd6efdb08990e372e51635f1b6545f3ed439ac179fa2` |
