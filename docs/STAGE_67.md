# Stage 67 · Classic Photo Viewer UI 1.6.2

[Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.6.2) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage67-1.6.2) · [Roadmap](ROADMAP_AFTER_1.6.0.md)

This release covers Windows x64 (AMD64), Windows ARM64 and macOS 15 or later on Apple silicon (arm64). The same native C++23 implementations serve the viewer and the thumbnail providers. CPV-2 remains the default benchmark and CPV-3 stays selectable.

## Performance against 1.6.1

Each row compares CPV-2 Standard scores from two runs per version on one hosted machine, in old, new, new, old order. The percentages compare the arithmetic means. Higher is better. The suites and scoring are unchanged. Runs on different hosts are independent.

| Host | Photos | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | +0.66% | -0.69% | +2.39% | +0.70% |
| Windows ARM64 | -0.32% | -2.37% | +0.22% | -0.47% |
| macOS 15 arm64 | -1.65% | -0.23% | -9.81% | -2.38% |
| macOS 26 arm64 | +2.50% | +0.11% | +3.98% | +2.41% |

The Windows hosts used a Xeon Platinum 8370C and a Cobalt 100. Both Macs reported a virtual Apple M1. The tests show the behaviour of these hosts. They do not establish the same speed changes on a physical Mac or Snapdragon PC.

The macOS 15 animation score fell 9.81%. In the separate repeated frame test, the combined median time for decoding and expanding GIF increased 8.2% and WebP increased 6.1%. On macOS 26 the CPV-2 animation score rose 3.98%. The Windows ARM64 thumbnail group also deserves a repeat measurement. See the [individual cases](stage67-performance.csv) for the throughput of each workload. The repeated-tile measurements below cover a different operation. The macOS 26 frame handoff test also showed a higher 12 MP JPEG median across all eight process pairs, despite the higher aggregate CPV-2 photo score.

## Paired frame handoff on macOS 26

The [macOS 26.7.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52758524424) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 43.935 → 48.884 (+11.3%) | 58.932 → 64.042 (+8.7%) | 0 |
| PNG 12 MP | 42.902 → 43.491 (+1.4%) | 57.172 → 57.489 (+0.6%) | 3 |
| WebP 12 MP | 79.732 → 79.455 (-0.3%) | 95.905 → 102.216 (+6.6%) | 5 |
| GIF | 1.956 → 1.991 (+1.8%) | 3.396 → 2.957 (-12.9%) | 4 |
| Animated WebP | 9.316 → 9.320 (+0.0%) | 13.193 → 14.207 (+7.7%) | 4 |
| APNG | 25.930 → 25.130 (-3.1%) | 35.899 → 31.987 (-10.9%) | 3 |
| GIF decoder | 1.020 → 0.971 (-4.8%) | 1.574 → 1.571 (-0.2%) | 4 |
| WebP animation decoder | 4.990 → 5.196 (+4.1%) | 7.411 → 7.798 (+5.2%) | 3 |
| APNG decoder | 20.431 → 19.723 (-3.5%) | 26.331 → 29.366 (+11.5%) | 6 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 0.566 → 0.607 (+7.1%) | 1.280 → 1.290 (+0.7%) | 0.048 → 0.041 (-13.3%) |
| Animated WebP | 4.147 → 3.981 (-4.0%) | 0.004 → 0.004 (+8.5%) | 5.156 → 4.737 (-8.1%) |
| APNG | 20.322 → 20.216 (-0.5%) | 0.004 → 0.004 (+0.5%) | 5.126 → 4.851 (-5.4%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Image support

* [HEIC and HEIF](../src/heif_alpha.cpp) validate an explicit premultiplied-alpha link against the corresponding auxiliary plane. Colour is converted to straight BGRA using the original mask precision. Zero opacity, overshoot and malformed pairings are checked. Associated colour with an ICC conversion, an HDR transfer or incompatible transforms remains outside this path.
* [HEVC](../src/heif_grid.cpp) and [AVIF](../src/avif_raster.cpp) grids decode a repeated item once per grid and place its samples at each declared destination. Each destination retains its edge crop and position. Work budgets still account for the full declared grid. Distinct items with similar bytes remain distinct.
* [AV1](../src/av1_inter.cpp) invalidates stale references in modular frame ID order. This also releases their retained surfaces. AVIF can combine differing base resolutions when both final layers agree. A clean aperture on a scaled spatial layer uses the final coordinates. These paths require decodable enhancement data. Conflicting colour and mask tile references remain unsupported.
* [JPEG XL](../src/jxl.cpp) validates fragment order and assembles split codestreams in one allocation. Playback and refinement reuse the joined buffer. Flips and half turns use the existing surface. Quarter turns and transposes use bounded blocks. Eligible progressive images use a combined 128 MiB input and preview budget with the same final-pass limits. The viewer still needs a complete decodable stream for full quality.

### Initial AVC image support

The [AVC decoder](../src/avc_intra.cpp) and [AVCI container reader](../src/avc.cpp) use original C++23. The decoder reads length-prefixed AVC NAL units, removes emulation prevention, validates SPS and PPS syntax and decodes CAVLC residuals, PCM, intra prediction, inverse quantisation, integer transforms and the in-loop deblocking filter. The numeric [code tables](../src/avc_codes.hpp) follow [ITU-T H.264, August 2024](https://www.itu.int/rec/T-REC-H.264-202408-I/en).

AVCI still images and AVCS sequences with independent avc1 samples use the same decoder. The viewer applies conformance cropping and colour conversion. Still items support applicable HEIF transforms. The [AVCS player](../src/heif_playback.cpp) uses the sample table and presentation timing. Thumbnails request the still or the poster without expanding the animation.

Supported syntax includes progressive 8-bit 4:2:0, square pixels, a single SPS/PPS pair, default matrices and one IDR slice per picture. The coded picture limit is 32 Mi pixels, subject to the caller's lower budget. CABAC, dependent pictures, multiple slices, custom scaling, interlaced pictures and 8×8 transforms are unsupported. There is no new video file association. The registry contains 259 extensions.

The [native fixture test](../tests/stage67_tests.cpp) exercises the still, two picture samples with 100 and 125 ms delays, five thumbnail sizes, PCM, intra prediction, truncated data, mismatched dimensions, repeated slices, unsupported modes and an unrelated container brand. The [HEIF raster tests](../tests/heif_raster_tests.cpp) cover every 8, 10 and 12-bit alpha value in both straight and associated modes.

An independent development check compared all three decoded AVC planes byte for byte with FFmpeg on 96 generated single-slice baseline IDRs. The test crossed two patterns, six sizes from 16 × 16 to 640 × 364, four requested quantisers and both deblocking settings. All 96 matched. Twelve further IDRs with additional crops, full-range BT.709 signalling and nonzero filter offsets also matched. As 12 still items and 12 two-picture sequences with reversed first-frame order, the decoded still and corresponding poster agreed at all six output sizes. No external codec is part of the viewer, thumbnail provider or shipped source kits. These are synthetic controls. No real-world AVCI or AVCS library was available for a representative camera coverage estimate.

## Compatibility checks

The [before and after ledger](stage67-comparison.csv) covers 449 distinct inputs. Each entry records the dimensions and bitmap fingerprint from the same [native probe](../tools/stage42_replay.cpp) at the original size and for five requested thumbnail edges of 96, 128, 256, 512 and 1,024 pixels. A dash means the call produced no bitmap. In-memory thumbnails and seekable streams must agree byte for byte.

| Set | Files | Full raster | Thumbnail at every size | Outcomes changed from 1.6.1 |
| --- | ---: | ---: | ---: | ---: |
| HEIC and HEIF | 187 | 181 | 182 | 0 |
| AVIF | 162 | 160 | 160 | 0 |
| JPEG XL | 100 | 91 | 91 | 0 |
| Total | 449 | 432 | 433 | 0 |

The full-raster probe excludes overview-only display. A 12,240 × 16,320 HEIC also opens through the viewer at 6,120 × 8,160, with source-resolution tiles on zoom. Four 61 × 49 native regions at the top left, a tile crossing, the centre and the bottom right matched the corresponding four-part serial reads. Out-of-range reads were rejected. This gives 433 displayable files in this set. Five HEIC, two conflicting colour and alpha AVIF grids and nine JPEG XL files had no display output. One JPEG XL exceeded the concurrent run's time limit and matched on a separate retry. The unchanged outcomes include the negative cases.

* The [zoom probe](../tools/stage57_zoom.cpp) tested eight AVIF and eight JPEG XL inputs at 4×, 8× and 16× at three positions. The decoded image matched serial output and four adjoining rectangles matched one continuous region for every position.
* The [presentation probe](../tools/stage47_playback.cpp) checked 172 presentations from nine AVIF files and 178 from ten JPEG XL streams, including two still refinements. It compares frame pixels, order and delays to the serial path. All 27 JPEG XL conformance samples also retained their full-image and thumbnail fingerprints after splitting the codestream into up to 257 ordered jxlp boxes.
* The platform jobs also tested [21 HEIF tracks](../tests/stage46_tracks.py), [AV1 references and animation](../tests/stage57_sequences.py), thumbnail paths, CPV-2 and CPV-3. The test sets overlap. The counts above are separate checks.
* The [public corpus](../tests/compatibility_corpus.jsonl) has 2,736 distinct entries. The [four online shards](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52759043699) reproduced 2,422 expected outcomes. Another 225 matched through verified copies or alternate public sources. The [follow-up ledger](stage67-public-rechecks.csv) lists all 314 follow-ups. The same 89 RAW files as in 1.6.1 remained unavailable at raw.pixls.us. Those inputs are excluded from the **2,647 verified outcomes**. A match means the documented behaviour was reproduced, including known rejections.

## Repeated AVIF tile measurements

The local Linux x64 comparison used the same 1,024 × 770 input, a warm-up per binary and ten timed runs per version in alternating order. The table shows medians. The timing includes the output fingerprint and, for thumbnails, the seekable stream path and byte comparison with the memory result.

| Grid and operation | 1.6.1 | 1.6.2 | Time change |
| --- | ---: | ---: | ---: |
| Four distinct items in five positions, open | 107.51 ms | 102.85 ms | −4.3% |
| Four distinct items, five thumbnails combined | 457.72 ms | 405.65 ms | −11.4% |
| One item in five positions, open | 100.77 ms | 55.53 ms | −44.9% |
| One item, five thumbnails combined | 503.61 ms | 185.43 ms | −63.2% |

The first file is [a public repeated-grid sample](stage47-public.jsonl) with digest prefix 0a2abbe8. The one-item case is a synthetic control derived by pointing all five positions to item 2. All output fingerprints matched for both cases. The size of this saving depends on how often an item is reused.

## Native regression and package checks

| Job | Hosted targets | CTest executions | Failures | Skips |
| --- | --- | ---: | ---: | ---: |
| [Windows](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52758524798) | x64 and ARM64 | 219 + 219 | 0 | 0 |
| [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52758524185) | Apple silicon | 215 | 0 | 0 |
| [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52758524424) | Apple silicon | 215 | 0 | 0 |
| [Linux](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52758524798) | x64 and ARM64 | 213 + 213 | 0 | 0 |
| **All six jobs** | | **1,294** | **0** | **0** |

The [Windows shipping kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52759487120) and macOS kits were also compiled outside the development tree. The Windows checks cover architecture, version resources and byte equality of the embedded viewer, thumbnail DLL and uninstaller. The macOS package was built on macOS 15 with a 15.0 minimum target. Its seven files match the tested app bundle, including the arm64 Quick Look extension. These checks verify builds and package contents. An interactive installation on a physical device was not part of the run.

The Windows installers are unsigned. The macOS app and extension have ad hoc signatures. The installer is not notarised.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.6.2) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52767135320)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.6.1 and skipped the update from 1.6.2.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.6.2-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.2/ClassicPhotoViewer-1.6.2-Windows-ARM64-source.zip) | 1895839 | `13a4bc08308adfd2b063ebe78cb79d4f1c586065cdbfb442f4057e9107fffe6f` |
| [ClassicPhotoViewer-1.6.2-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.2/ClassicPhotoViewer-1.6.2-Windows-x64-AMD64-source.zip) | 1898894 | `29868103a817b5d17e170878d8cea937e64ba5dfd18e8b5ceabd5fac62552550` |
| [ClassicPhotoViewer-1.6.2-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.2/ClassicPhotoViewer-1.6.2-macOS-Apple-silicon-arm64-source.zip) | 1748733 | `c17e9893c0ba6fb25367888b03916f5707643e965c1c7f930170dd0e20ba1d34` |
| [ClassicPhotoViewer-1.6.2-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.2/ClassicPhotoViewer-1.6.2-macOS-Apple-silicon-arm64.pkg) | 6227452 | `e1fe42eb9822d326d0731cdfe2cacbfbe79c3c3243782e3efc68cc833505632a` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.2/ClassicPhotoViewerSetup-arm64.exe) | 13410304 | `00560b9d30fd5cb6156df7352b0380dfa93a1db44cf149eed23f6f951900d9ce` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.2/ClassicPhotoViewerSetup.exe) | 14118912 | `c9159b1529e8b1f50059e6c7dcc5f24ef60364e04a341d2c03ecafeb01755f0e` |
