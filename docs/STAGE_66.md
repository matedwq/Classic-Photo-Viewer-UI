# Stage 66 · Classic Photo Viewer UI 1.6.1

[Download 1.6.1](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.6.1) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage66-1.6.1) · [Roadmap](ROADMAP_AFTER_1.6.0.md) · [Build instructions](RELEASE_1.6.1_README.md#build-the-self-contained-source)

This release covers Windows x64 (AMD64), Windows ARM64 and macOS 15+ on Apple silicon. The viewer, thumbnail providers, codecs, and benchmarks use original C++23. CPV-2 remains the default. CPV-3 stays optional. The benchmark input generators, scoring and workload definitions are unchanged.

## Results at a glance

The table combines all paired CPV-2 Standard measurements against 1.6.0. Each group uses the same host and compiler for both builds. The change is the geometric mean of the group score ratios, weighted by runs per version. Positive means faster. This includes the cycle and release jobs on each system and an extra eight pairs on macOS 26. Each job is also shown separately below.

| Host | Runs per version | Photos | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 6 | +2.3% | -0.7% | -0.7% | +1.7% |
| Windows ARM64 | 6 | +0.2% | +0.0% | +0.1% | +0.2% |
| macOS 15 arm64 | 8 | -3.6% | -1.2% | -0.5% | -2.8% |
| macOS 26 arm64 | 16 | +3.0% | +6.7% | +1.0% | +3.2% |

* **Compatibility.** The raster check gained 26 TIFF and nine JPEG images, including one additional partial JPEG. It also gained 39 thumbnails at 256 px. Across all six sizes, the 15,441 previously available outputs kept their dimensions and pixel fingerprints. The broader public check still lacks 89 camera files.
* **Quick Look.** On macOS 26, repeat visits to a group of four files fell from 0.585 to 0.533 ms per round (−8.8%). The first visit rose from 110.183 to 111.447 ms (+1.1%). On macOS 15 repeat time fell 36.4%, while the first visit rose 5.9%. On both systems the first visit includes decoding and the repeats validate cached data.
* **Playback.** The CPV-2 animation result on macOS 26 varied from −6.7% to +10.1% across jobs. On 300 public animations the time to process one complete loop changed from 18.706 to 18.637 ms (−0.4%). Of the 300, 153 finished faster. The 256 px thumbnails took 0.920 ms compared with 0.941 ms (−2.3%). These differences are small. The WebP group took 1.5% longer for a complete loop and its p95 rose to 88.451 ms. The short-palette GIF showed a large improvement in the synthetic check. The synthetic APNG took 11.7% longer even though the public APNG group was nearly unchanged.
* **AppKit timing.** In the extended macOS 26 test with 1,152 frame changes per build, median lateness fell from 0.129 to 0.127 ms, p95 from 1.652 to 1.276 ms and delays over 5 ms from 29 to 17. GIF accounted for the largest p95 gain. APNG and WebP p95 rose. The shorter test on a separate machine also produced a higher combined p95 (1.690 to 1.802 ms). Both tests kept the frame order and pixel fingerprints intact.
* **Other systems.** Overall CPV-2 movement was small on Windows. The macOS 15 photo score fell 3.6% and its overall score fell 2.8%. The faster cache path helps repeated thumbnail requests on that system. It has no effect on an unrelated photo opened for the first time.

## Changes to the native code

* [Standalone JPEG](../src/jpeg.cpp) accepts predictive SOF3 streams, supported DNL and marker variants, and selected component layouts. The viewer can use a bounded prefix on damaged input. [Raw sensor streams](../src/raw_jpeg.cpp) and TIFF still enforce the end of their payload. JPEG thumbnails tolerate a missing orientation and unrelated duplicate private EXIF entries. An invalid orientation or a conflicting tag still fails validation.
* [TIFF](../src/tiff.cpp) adds predictive grayscale and RGB JPEG, checked straight RGBA JPEG, split interchange headers, aligned old-style JPEG strip restarts, ZIP tag 50013, planar YCbCr and selected RGB and fax layouts. Recovery of missing restart markers runs only after a contiguous decode fails. The earlier thumbnail alpha test exposed a too-permissive SampleFormat rule during development. A single unsigned value is now accepted for three-channel RGB, keeping the stricter alpha requirement.
* [Quick Look](../ports/macos-arm64/media.hpp) compares the current bytes against immutable entries in 64 KiB bands. A hit avoids a full new snapshot. A miss can reuse only the already verified prefix. The cache still checks the source data and its end, including same-length edits. The [Apple reduction path](../src/thumbnail_rows.hpp) repeats a completed destination row only when every source row in the combined footprint compares equal within a worker band.
* [GIF](../src/gif.cpp) checks short palette indices in NEON batches on Apple silicon, preserving the separate path for out-of-table transparency. The dictionary copy uses fixed ranges for medium phrases. The [PNG and APNG inflater](../src/deflate.cpp) groups consecutive equal matches and handles long runs within the current scanline. Checksums, history limits, frame scheduling, disposal and colour precision are unchanged.
* [Regression fixtures](../tests/stage66_tests.cpp) cover sample precision and mismatches, malformed ZIP checksums, embedded and standalone stream boundaries, unavailable orientation, non-integral thumbnail weights, alpha, vertical reversal and cache edits in the middle of a file. All shipping implementation changes are in the shared sources or the Apple port.

The Windows and Apple measurements come from hosted systems. The Mac results describe the tested virtual machines and provider calls. They do not include Finder queueing or physical display scanout. The Windows ARM64 measurements do not establish performance on a particular retail Snapdragon system.

## Raster replay

The [2,653 public inputs](stage58-holdout.jsonl) use the archived lengths and SHA-256 values. The [file ledger](stage66-raster.tsv) reports the viewer outcome and the 256 px thumbnail route separately. The last two columns list size and BGRA rolling checksum for the image followed by 96, 128, 256, 512 and 1,024 px. A dash marks an unavailable output. A partial image counts as viewable.

| Group | Files | Viewer 1.6.0 → 1.6.1 | Partial in 1.6.1 | 256 px 1.6.0 → 1.6.1 | All five sizes, outputs 1.6.0 → 1.6.1 |
| --- | ---: | ---: | ---: | ---: | ---: |
| WEBP | 195 | 195 → 195 | 0 | 195 → 195 | 975 → 975 |
| BMP | 108 | 107 → 107 | 6 | 107 → 107 | 535 → 535 |
| GIF | 196 | 196 → 196 | 6 | 196 → 196 | 980 → 980 |
| TIFF | 291 | 232 → 258 | 0 | 232 → 258 | 1160 → 1290 |
| JPEG | 863 | 847 → 856 | 3 | 843 → 856 | 4216 → 4280 |
| PNG | 1000 | 1000 → 1000 | 2 | 1000 → 1000 | 5000 → 5000 |
| ALL | 2653 | 2577 → 2612 | 17 | 2573 → 2612 | 12866 → 13060 |

The earlier [reference results](stage58-outcomes.tsv) were verified again in [1.6.0](STAGE_65.md). For the 863 files in the JPEG group, [the desktop JPEG probe](../tools/stage66_view.cpp) calls the same open_jpeg_view entry point as both apps against both versions of the JPEG decoder. Entries with a different detected format, such as PNG data named .jpg, retain their native format results. The general replay uses the stricter parser for JPEG. The thumbnail checks compare file streams with memory inputs. Of the six outputs per file, 15,441 retained their reference dimensions and BGRA fingerprints and 229 became available. No earlier output disappeared. Agreement on an existing output does not prove the colour accuracy of a newly accepted file.

### What is still missing

There are 2,595 full images, 17 partial images and 41 files without a viewer or thumbnail result. The last group contains both unsupported layouts and inconsistent data. File numbers are zero-based indices in the raster ledger.

* **TIFF, 33 files.** Eighteen LZW stress cases are 32,768 pixels wide. Even the smallest would exceed the 256 MiB limit for a single full BGRA surface. The large contiguous scan path handles uncompressed strips only. Seven other inputs use CCITT Group 3 or Group 4 (571, 626, 633, 689, 726, 783 and 785). The remaining eight include tiled palette data (500), separate planes (555), SGILog (603), a multipage ZIP document (613), unusual JPEG colour coefficients (654), bilevel LZW (707), 4-bit ThunderScan (780) and subsampled planar YCbCr (784).
* **JPEG, seven files.** The decoder stops on a Huffman selector (861), progressive parameters (881), a marker boundary (943), a DC category (960), frame geometry or components (1117), duplicate component IDs (1357) and a segment length (1600). These are the first reported errors. They do not establish that every other decoder will reject the file.
* **BMP, one file.** The signed height in file 237 is −2,147,483,648. Interpreting that header as a top-down bitmap would require more rows than the viewer supports.

## Apple silicon raster comparisons

The [test program](../tools/stage66_raster.cpp) ran against both versions [on the same hosted systems](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52702330523). It generates a 1,280 × 720 graphic with horizontal bands, a stored PNG for repeated file requests, an eight-frame GIF with a 16-entry palette and an eight-frame APNG. These synthetic inputs exercise specific code paths. The public-file tests below cover a separate workload. The warm request includes file verification and the returned bitmap copy. The band reduction starts with decoded pixels. The two animations measure eager decoding, excluding playback.

Each process performs one untimed pass and 11 timed iterations. Values are medians of eight process medians per version in alternating order, in milliseconds. Lower is faster. Output dimensions, pixels or palette and index data, and delays are checked outside the timed region.

| Test | macOS 15 arm64, 1.6.0 → 1.6.1 | macOS 26 arm64, 1.6.0 → 1.6.1 |
| --- | ---: | ---: |
| 256 px band reduction | 0.224 → 0.165 (-26.1%) | 0.228 → 0.196 (-14.1%) |
| 256 px repeated PNG request | 0.566 → 0.342 (-39.6%) | 0.516 → 0.420 (-18.6%) |
| GIF decode | 2.990 → 1.157 (-61.3%) | 3.191 → 1.100 (-65.5%) |
| APNG decode | 2.975 → 3.099 (+4.1%) | 1.803 → 2.014 (+11.7%) |

[Raw observations](stage66-focused.json)

## Interleaved Quick Look requests

The [native file test](../tools/stage64_scrub.cpp) calls the Quick Look provider’s thumbnail function directly, without the Finder or OS thumbnail cache. Four generated inputs fit the byte budget together. Each process visits the four files nine times at 256 px, then changes the requested edge. The timer includes file access, comparison and returning the bitmap. Input generation, pixel verification and file creation are outside the timer. This is a repeated folder workload. The first visit and unrelated first-file measurements are separate.

Four processes per version ran in the order ABBA BAAB, with A denoting 1.6.0. Times in milliseconds are medians of the process medians. A round comprises all four visits. The hash for each input matched across versions and the in-process checks compared the pixel buffers byte for byte.

| macOS | File | First 1.6.0 | First 1.6.1 | Repeat 1.6.0 | Repeat 1.6.1 | Repeat time |
|---|---|---:|---:|---:|---:|---:|
| 15.8.3 | JPEG 12 MP | 17.158 | 18.476 | 0.421 | 0.269 | -36.1% |
| 15.8.3 | PNG 4 MP RGB | 4.983 | 4.384 | 0.067 | 0.053 | -20.6% |
| 15.8.3 | PNG 12 MP RGBA | 34.818 | 39.568 | 0.649 | 0.400 | -38.3% |
| 15.8.3 | WebP 12 MP | 89.635 | 95.106 | 0.196 | 0.128 | -34.6% |
| 15.8.3 | **Four files** | 149.763 | 158.642 | 1.372 | 0.872 | -36.4% |
| 26.7.3 | JPEG 12 MP | 15.330 | 15.118 | 0.179 | 0.166 | -7.7% |
| 26.7.3 | PNG 4 MP RGB | 3.672 | 3.671 | 0.030 | 0.028 | -6.7% |
| 26.7.3 | PNG 12 MP RGBA | 28.799 | 29.599 | 0.288 | 0.252 | -12.4% |
| 26.7.3 | WebP 12 MP | 62.739 | 62.724 | 0.084 | 0.078 | -7.9% |
| 26.7.3 | **Four files** | 110.183 | 111.447 | 0.585 | 0.533 | -8.8% |

## Real animation files on Apple silicon

The [paired replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557157) covers eight GIF, eight WebP and eight APNG files. The [selection script](../tools/stage65_animation.py) uses the eight interior ninths by compressed length from two public hosts. Eligible files were 150,000–2,000,000 bytes with 8–100 frames. This sample mostly represents animated icons. Each input was verified by byte count and SHA-256. Each A B B A B A A B block used new processes and both releases on one machine. The [C++ probe](../tools/stage65_animation.cpp) measures the viewer from in-memory bytes through the first frame, subsequent advances including the loop boundary, and a separate 256 px thumbnail request. The timer excludes fingerprinting. The two versions and hosts matched on every frame sequence, delay and thumbnail fingerprint.

Values are geometric means of the per-file medians in ms. Lower is faster. The loop measurement is the median of the combined time per file. The [individual observations](stage66-animation.json) include frame counts, fingerprints and times in ns. Each run lists the build index (0 for 1.6.0 or 1 for 1.6.1), preparation, advances and thumbnail time.

| System | Files | Prepare | Advance | Complete loop | 256 px |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | GIF | 3.837 → 3.351 (-12.7%) | 6.695 → 6.441 (-3.8%) | 10.640 → 9.941 (-6.6%) | 1.251 → 0.947 (-24.3%) |
| macOS 15 | WEBP | 6.759 → 6.621 (-2.0%) | 42.510 → 41.358 (-2.7%) | 79.956 → 77.127 (-3.5%) | 4.717 → 3.730 (-20.9%) |
| macOS 15 | APNG | 32.652 → 31.340 (-4.0%) | 0.724 → 0.761 (+5.1%) | 33.436 → 32.203 (-3.7%) | 0.617 → 0.727 (+17.9%) |
| macOS 15 | ALL | 9.461 → 8.859 (-6.4%) | 5.906 → 5.874 (-0.5%) | 30.526 → 29.119 (-4.6%) | 1.538 → 1.370 (-11.0%) |
| macOS 26 | GIF | 5.327 → 5.125 (-3.8%) | 6.959 → 7.164 (+2.9%) | 12.605 → 12.993 (+3.1%) | 1.391 → 1.192 (-14.3%) |
| macOS 26 | WEBP | 5.100 → 5.054 (-0.9%) | 29.156 → 30.001 (+2.9%) | 54.767 → 54.611 (-0.3%) | 3.619 → 3.775 (+4.3%) |
| macOS 26 | APNG | 38.003 → 37.695 (-0.8%) | 0.910 → 0.853 (-6.3%) | 38.913 → 38.703 (-0.5%) | 0.773 → 0.782 (+1.1%) |
| macOS 26 | ALL | 10.107 → 9.921 (-1.8%) | 5.694 → 5.680 (-0.2%) | 29.949 → 30.170 (+0.7%) | 1.573 → 1.521 (-3.3%) |

## Second public animation run on macOS 26

The [independent job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52699345858) used macOS 26.7.3 on Apple M1 (Virtual). The [input selection](../tools/stage66_animation.py) repeats the first 24 samples and adds 92 per format at evenly spaced size ranks, for 100 GIF, 100 WebP and 100 APNG files. All 300 matched the expected frame counts. Frame delays, pixels and the 256 px thumbnail fingerprint matched between builds in every run. The 24 repeated files also matched the first comparison.

Values are geometric means of per-file medians in milliseconds, with 1.6.0 first. Each file ran in four fresh processes per version in ABBA BAAB order. The complete loop includes preparation and all frame advances. It excludes hashing, sleeping and screen refresh. The median of the complete interval need not equal the sum of the separate medians. Lower is faster. [All inputs and observations](stage66-mac26-files.json)

| Files | Prepare | Advance | Complete loop | 256 px |
| --- | ---: | ---: | ---: | ---: |
| GIF | 2.844 → 2.682 (-5.7%) | 4.551 → 4.510 (-0.9%) | 7.543 → 7.378 (-2.2%) | 0.612 → 0.584 (-4.6%) |
| APNG | 26.128 → 26.043 (-0.3%) | 0.530 → 0.521 (-1.7%) | 26.702 → 26.612 (-0.3%) | 0.564 → 0.559 (-0.9%) |
| WEBP | 5.896 → 5.860 (-0.6%) | 9.701 → 9.699 (-0.03%) | 32.500 → 32.972 (+1.5%) | 2.416 → 2.384 (-1.3%) |
| All 300 | 7.595 → 7.425 (-2.2%) | 2.860 → 2.835 (-0.9%) | 18.706 → 18.637 (-0.4%) | 0.941 → 0.920 (-2.3%) |
| Repeated 24 | 6.883 → 6.594 (-4.2%) | 3.525 → 3.397 (-3.6%) | 18.520 → 18.329 (-1.0%) | 1.008 → 0.983 (-2.5%) |
| Additional 276 | 7.660 → 7.502 (-2.1%) | 2.809 → 2.791 (-0.6%) | 18.722 → 18.664 (-0.3%) | 0.936 → 0.915 (-2.3%) |

Across the 16,334 frames, gains depend on the input. The table below counts files with a lower median time in 1.6.1 and shows the 95th percentile of the per-file medians in milliseconds. This is the slow end of this collection. It does not measure the time between frames.

| Group | Faster complete loop | p95 loop | Faster 256 px thumbnail | p95 thumbnail |
| --- | ---: | ---: | ---: | ---: |
| GIF | 65/100 | 15.861 → 15.308 | 64/100 | 0.781 → 0.804 |
| APNG | 57/100 | 39.447 → 38.095 | 52/100 | 0.700 → 0.662 |
| WEBP | 31/100 | 77.943 → 88.451 | 44/100 | 3.737 → 3.792 |
| ALL | 153/300 | 66.603 → 66.303 | 160/300 | 3.209 → 3.254 |

## Additional macOS 26 measurements

Animation varied between shared machines. To check that variation, the [repeat job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557201) ran eight more pairs on macOS 26.7.3 (Apple M1 (Virtual)). Each pair ran both releases in fresh processes. The order was ABBA BAAB BAAB ABBA, where A is 1.6.0. All values are included in the [observations](stage66-mac26.json). Each line reports the mean CPV-2 points for both versions on the same machine. Higher is better.

| Group | Runs per version | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: | ---: |
| Cycle | 4 | 37,351.2 → 39,181.1 (+4.9%) | 44,060.4 → 45,074.9 (+2.3%) | 225,273.8 → 248,119.5 (+10.1%) | 45,368.9 → 47,740.1 (+5.2%) |
| Release | 4 | 45,043.4 → 43,762.3 (-2.8%) | 53,682.6 → 59,773.9 (+11.3%) | 265,858.8 → 288,346.2 (+8.5%) | 54,697.6 → 54,482.3 (-0.4%) |
| Repeat | 8 | 39,400.1 → 41,405.1 (+5.1%) | 45,549.6 → 48,615.6 (+6.7%) | 234,995.8 → 219,367.9 (-6.7%) | 47,691.7 → 49,660.3 (+4.1%) |

The following changes use the geometric mean of the three within-host score ratios, weighted by run count (4, 4 and 8). This gives the same weight to each run and avoids comparing absolute scores across hosts.

| Photo | Thumbnails | Animation | Overall |
| ---: | ---: | ---: | ---: |
| +3.0% | +6.7% | +1.0% | +3.2% |

The 12-frame CPV-2 workload measures decoding and frame advances. Frame presentation deadlines are measured separately. The repeat job produced the following arithmetic means of the eight per-run medians, in milliseconds. Lower is better.

| Workload | 1.6.0 → 1.6.1 |
| --- | ---: |
| GIF | 1.095 → 1.251 (+14.3%) |
| Animated WebP | 5.063 → 4.882 (-3.6%) |
| APNG | 20.637 → 20.064 (-2.8%) |

## Native regression

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 218 | 0 |
| Windows ARM64 | 218 | 0 |
| macOS 15 arm64 | 214 | 0 |
| Linux x64 | 212 | 0 |
| Linux ARM64 | 212 | 0 |
| macOS 26 arm64 | 214 | 0 |
| **Total** | **1288** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

The [Windows and Linux qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557185), [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557134) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557083) exercise the release builds. The [standalone Windows packages](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557144) build outside the development tree. Each macOS job rebuilds its source export. The [camera comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557103) includes a separate Quick Look probe for Apple silicon. The comparison runs and the release builds use the same viewer and thumbnail sources as [the qualification commit](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/77686ca61a0ccea8243efe2943f10747ad24d05df8a7fabfa3f5c35b5a9aad9d). The [DICOM comparisons](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557112) run separately from CTest.

### Public and retained inputs

These sets overlap. Their counts include known partial decodes, previews and rejections. Regression agreement is distinct from full-format coverage.

* The [public job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557193) matched 2,422 of [2,736 files](../tests/compatibility_corpus.jsonl). It flagged 314 remote inputs for local follow-up. With size and SHA-256 verification, cached inputs and alternate public sources recovered 225 more comparisons, for **2,647 verified outcomes**. The [follow-up ledger](stage66-public-rechecks.csv) lists 89 unavailable originals from raw.pixls.us. These files are excluded from the tested count. The remote jobs retain their failure status to record the fetch errors.
* All 1,443 [vector and motion controls](stage51-vectors.jsonl) matched in the [native replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557089). The raster results above list new outputs separately.
* The [playback replay](../tools/stage48_playback.cpp) compared 112,439 frames across 681 GIF, 651 animated WebP and 532 APNG inputs, including frame timing, order and the loop boundary. The [first](stage48-motion.jsonl), [additional](stage48-additional.jsonl) and [later](stage55-motion.jsonl) lists identify the files.
* The [public AVIF and JPEG XL set](stage47-public.jsonl) matched 1.6.0 at all six sizes. In the separate 187 HEIC and 100 JPEG XL checks, six HEIC and nine JPEG XL full images still had no output. The 100 JPEG XL cases also passed scalar comparison. One HEIC file timed out during a concurrent run and matched the reference on an isolated retry. The sequence checks used nine AVIF files, eight animated JPEG XL files and two progressive still images.
* All 152 [stage 64 files and pairs](stage64-images.jsonl) retained their sizes and fingerprints, including four microscopy pairs and seven negative ECW/MrSID controls. Of the 145 in the image set, 90 produced all six bitmaps. The [106 ND2 checks](stage54-nd2.jsonl) and 260 page checks retained their recorded results.
* The [256 artwork checks](stage52-artwork.jsonl) and 558 retained layered files reproduced previous outcomes, including merged images, previews and expected rejections. The 133 zoom controls compared selected regions and thumbnail outputs.
* The [HDR probe](../tools/stage61_reference.cpp) replayed 63 JPEG XT files and three gain-map JPEGs. The eight HDR results retained the expected float fingerprints and checks at different display headroom levels.

### More cross-platform controls

The [HDR and SVGA comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557164) used ABBA order for each gain-map pair. The pixel checks compare both versions on each architecture. All 111 [SVGA controls](stage61-svga-all.jsonl) produced visible thumbnails and consistent four-frame fingerprints across systems.

| System | RGB map 1∶1, ms | RGB map 1∶4, ms | SVGA 192 px median / p95, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 32.842 → 32.342 (-1.5%) | 95.006 → 94.627 (-0.4%) | 5.49 / 107.69 |
| Windows ARM64 | 21.715 → 21.672 (-0.2%) | 54.390 → 54.700 (+0.6%) | 4.77 / 56.23 |
| macOS 15 arm64 | 13.346 → 13.059 (-2.2%) | 40.620 → 40.379 (-0.6%) | 3.07 / 31.54 |
| macOS 26 arm64 | 21.829 → 22.346 (+2.4%) | 71.579 → 61.541 (-14.0%) | 6.26 / 46.11 |

The [Windows motion comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557194) and [Apple comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557157) used 12-frame sequences. Medians include frame preparation and the first traversal in milliseconds. The table includes independent Apple measurements. Lower is faster.

| Host | Path | GIF | WebP | APNG |
| --- | --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | Decoder | 2.449 → 2.333 (-4.8%) | 10.864 → 10.490 (-3.4%) | 32.562 → 26.063 (-20.0%) |
| Windows x64 (AMD64) | Viewer | 2.579 → 2.365 (-8.3%) | 18.968 → 17.870 (-5.8%) | 31.893 → 32.048 (+0.5%) |
| Windows ARM64 | Decoder | 1.531 → 1.464 (-4.4%) | 5.253 → 5.279 (+0.5%) | 24.857 → 24.280 (-2.3%) |
| Windows ARM64 | Viewer | 1.459 → 1.494 (+2.4%) | 8.878 → 8.929 (+0.6%) | 26.742 → 26.744 (+0.0%) |
| macOS 15 arm64 | Decoder | 1.639 → 1.515 (-7.6%) | 9.628 → 9.582 (-0.5%) | 25.899 → 25.081 (-3.2%) |
| macOS 15 arm64 | Viewer | 1.393 → 1.651 (+18.5%) | 9.286 → 9.551 (+2.9%) | 24.964 → 24.345 (-2.5%) |
| macOS 26 arm64 | Decoder | 1.512 → 1.072 (-29.1%) | 4.437 → 5.271 (+18.8%) | 19.985 → 22.640 (+13.3%) |
| macOS 26 arm64 | Viewer | 0.847 → 1.298 (+53.3%) | 5.232 → 7.158 (+36.8%) | 20.284 → 25.540 (+25.9%) |
| macOS 26 independent run | Decoder | 1.490 → 1.469 (-1.4%) | 5.659 → 5.112 (-9.7%) | 21.418 → 27.162 (+26.8%) |
| macOS 26 independent run | Viewer | 1.343 → 1.645 (+22.5%) | 8.088 → 7.255 (-10.3%) | 25.962 → 27.075 (+4.3%) |
| macOS 15 independent run | Decoder | 1.311 → 1.572 (+19.9%) | 8.256 → 9.999 (+21.1%) | 25.359 → 23.146 (-8.7%) |
| macOS 15 independent run | Viewer | 1.554 → 1.401 (-9.8%) | 9.615 → 9.507 (-1.1%) | 28.553 → 23.574 (-17.4%) |

## Cycle comparison

The [three-build comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557065) rebuilt 1.5.0, 1.6.0 and 1.6.1 with the same toolchain on each host. The [raw measurements](stage66-cycle.json) retain all individual scores, peak bytes, binary sizes and DICOM pixel fingerprints. The [test driver](../tools/stage66_cycle.py) uses four CPV-2 runs per release in the order ABC CBA BCA ACB. Each run includes 28 workloads. The CPV-2 data and scoring were unchanged. The separate release qualification below uses other runner instances. A small change on a shared runner can be noise.

| Host | Processor reported by OS | 1.6.1 features |
| --- | --- | --- |
| Windows x64 (AMD64) | AMD EPYC 9V45 96-Core Processor | SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512 VNNI |
| Windows ARM64 | Cobalt 100 | NEON DotProd |
| macOS 15 arm64 | Apple M1 (Virtual) | NEON DotProd |
| macOS 26 arm64 | Apple M1 (Virtual) | NEON DotProd |

Each row compares the named version with 1.6.1. Scores are arithmetic means on that host, higher is better.

| Target | From | Photo | Thumbnails | Animation | Overall |
| --- | --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 1.5.0 | 27,267 → 28,268 (+3.7%) | 34,350 → 36,272 (+5.6%) | 139,282 → 186,245 (+33.7%) | 32,842 → 34,981 (+6.5%) |
| Windows x64 (AMD64) | 1.6.0 | 27,572 → 28,268 (+2.5%) | 36,969 → 36,272 (-1.9%) | 190,187 → 186,245 (-2.1%) | 34,436 → 34,981 (+1.6%) |
| Windows ARM64 | 1.5.0 | 26,391 → 27,636 (+4.7%) | 30,097 → 32,114 (+6.7%) | 133,491 → 186,937 (+40.0%) | 31,445 → 33,964 (+8.0%) |
| Windows ARM64 | 1.6.0 | 27,660 → 27,636 (-0.1%) | 32,023 → 32,114 (+0.3%) | 184,103 → 186,937 (+1.5%) | 33,923 → 33,964 (+0.1%) |
| macOS 15 arm64 | 1.5.0 | 30,159 → 31,461 (+4.3%) | 36,019 → 37,092 (+3.0%) | 139,579 → 170,572 (+22.2%) | 35,763 → 37,859 (+5.9%) |
| macOS 15 arm64 | 1.6.0 | 32,081 → 31,461 (-1.9%) | 38,417 → 37,092 (-3.4%) | 175,013 → 170,572 (-2.5%) | 38,677 → 37,859 (-2.1%) |
| macOS 26 arm64 | 1.5.0 | 35,042 → 39,181 (+11.8%) | 38,873 → 45,075 (+16.0%) | 155,132 → 248,120 (+59.9%) | 40,877 → 47,740 (+16.8%) |
| macOS 26 arm64 | 1.6.0 | 37,351 → 39,181 (+4.9%) | 44,060 → 45,075 (+2.3%) | 225,274 → 248,120 (+10.1%) | 45,369 → 47,740 (+5.2%) |

Mean peak memory reported by CPV-2 and file sizes of the Release executables, in MiB. Peak memory includes synthetic benchmark data. The two files are the viewer and thumbnail provider before packaging.

| Target | From | Peak MiB | Viewer MiB | Provider MiB |
| --- | --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 1.5.0 | 538.29 → 538.29 (-0.0%) | 6.73 → 7.00 (+3.9%) | 4.68 → 4.92 (+5.2%) |
| Windows x64 (AMD64) | 1.6.0 | 538.21 → 538.29 (+0.0%) | 6.99 → 7.00 (+0.1%) | 4.91 → 4.92 (+0.1%) |
| Windows ARM64 | 1.5.0 | 542.79 → 545.33 (+0.5%) | 6.43 → 6.68 (+3.9%) | 4.36 → 4.58 (+5.2%) |
| Windows ARM64 | 1.6.0 | 545.02 → 545.33 (+0.1%) | 6.67 → 6.68 (+0.1%) | 4.58 → 4.58 (+0.1%) |
| macOS 15 arm64 | 1.5.0 | 810.01 → 811.71 (+0.2%) | 5.74 → 6.14 (+6.9%) | 5.11 → 5.45 (+6.6%) |
| macOS 15 arm64 | 1.6.0 | 809.54 → 811.71 (+0.3%) | 6.12 → 6.14 (+0.3%) | 5.45 → 5.45 (+0.0%) |
| macOS 26 arm64 | 1.5.0 | 908.73 → 902.02 (-0.7%) | 5.94 → 6.34 (+6.8%) | 5.28 → 5.65 (+6.9%) |
| macOS 26 arm64 | 1.6.0 | 901.96 → 902.02 (+0.0%) | 6.32 → 6.34 (+0.3%) | 5.63 → 5.65 (+0.3%) |

## DICOM on the four test systems

Each 1.6.0 and 1.6.1 pair replayed the same three SHA-256-verified [public files](../tests/p66_scientific_corpus.jsonl). Eight runs per file and release in two ABBA BAAB blocks. Every run checked all six geometries and BGRA fingerprints and compared streamed thumbnails with in-memory input. Timings include fingerprinting and exclude process startup, network and file acquisition. Tables show milliseconds, lower is better. Each summary uses the geometric mean of per-file medians.

| Host | Display | 96 px | 128 px | 256 px | 512 px | 1,024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 14.232 → 14.301 (+0.5%) | 12.129 → 12.229 (+0.8%) | 12.686 → 12.725 (+0.3%) | 14.881 → 15.354 (+3.2%) | 21.002 → 20.742 (-1.2%) | 17.107 → 17.324 (+1.3%) |
| Windows ARM64 | 15.118 → 15.087 (-0.2%) | 16.857 → 16.772 (-0.5%) | 17.481 → 17.391 (-0.5%) | 20.078 → 20.004 (-0.4%) | 25.647 → 25.641 (-0.0%) | 17.299 → 17.113 (-1.1%) |
| macOS 15 arm64 | 17.729 → 18.195 (+2.6%) | 15.978 → 16.795 (+5.1%) | 16.120 → 16.376 (+1.6%) | 18.742 → 19.743 (+5.3%) | 25.531 → 25.054 (-1.9%) | 19.381 → 18.816 (-2.9%) |
| macOS 26 arm64 | 19.582 → 20.230 (+3.3%) | 15.927 → 15.643 (-1.8%) | 16.832 → 16.516 (-1.9%) | 19.089 → 19.423 (+1.8%) | 23.707 → 23.655 (-0.2%) | 19.498 → 20.914 (+7.3%) |

| Host | Encoding | Display | 256 px |
| --- | --- | ---: | ---: |
| Windows x64 (AMD64) | JPEG XL | 42.228 → 42.942 (+1.7%) | 40.965 → 44.812 (+9.4%) |
| Windows x64 (AMD64) | Palette RLE | 2.779 → 2.735 (-1.6%) | 2.817 → 2.819 (+0.1%) |
| Windows x64 (AMD64) | Deflated RGB | 24.569 → 24.910 (+1.4%) | 28.549 → 28.654 (+0.4%) |
| Windows ARM64 | JPEG XL | 46.642 → 46.678 (+0.1%) | 45.443 → 45.578 (+0.3%) |
| Windows ARM64 | Palette RLE | 2.305 → 2.277 (-1.2%) | 4.537 → 4.523 (-0.3%) |
| Windows ARM64 | Deflated RGB | 32.142 → 32.304 (+0.5%) | 39.255 → 38.828 (-1.1%) |
| macOS 15 arm64 | JPEG XL | 53.849 → 53.516 (-0.6%) | 48.035 → 48.058 (+0.0%) |
| macOS 15 arm64 | Palette RLE | 3.147 → 3.455 (+9.8%) | 3.901 → 4.800 (+23.0%) |
| macOS 15 arm64 | Deflated RGB | 32.883 → 32.575 (-0.9%) | 35.139 → 33.367 (-5.0%) |
| macOS 26 arm64 | JPEG XL | 57.527 → 58.195 (+1.2%) | 46.410 → 53.124 (+14.5%) |
| macOS 26 arm64 | Palette RLE | 4.152 → 3.881 (-6.5%) | 4.230 → 4.078 (-3.6%) |
| macOS 26 arm64 | Deflated RGB | 31.434 → 36.651 (+16.6%) | 35.430 → 33.822 (-4.5%) |

These results apply to the three measured transfer syntaxes and images. The viewer is not qualified for clinical diagnosis.

## Performance

The reference is 1.6.0. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.6.1. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V74 80-Core Processor | 24188.51 → 24641.52 (+1.9%) | 30541.77 → 31046.61 (+1.7%) | 162688.67 → 166278.46 (+2.2%) | 29957.49 → 30520.70 (+1.9%) | 537.95 → 538.40 (+0.1%) |
| Windows ARM64 | Cobalt 100 | 28747.18 → 28998.40 (+0.9%) | 31717.87 → 31564.82 (-0.5%) | 196533.22 → 191364.94 (-2.6%) | 35184.14 → 35318.66 (+0.4%) | 545.89 → 546.04 (+0.0%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 36192.14 → 34297.68 (-5.2%) | 41437.28 → 41877.68 (+1.1%) | 168542.41 → 171365.02 (+1.7%) | 42499.08 → 41039.00 (-3.4%) | 805.27 → 807.64 (+0.3%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 45043.42 → 43762.28 (-2.8%) | 53682.58 → 59773.92 (+11.3%) | 265858.75 → 288346.21 (+8.5%) | 54697.57 → 54482.28 (-0.4%) | 902.07 → 902.00 (-0.0%) |

### Variation in CPV-2 animation scores

These are all individual scores, rounded to the nearest point. The first group ran in the order 1.6.0, 1.6.1, 1.6.1, 1.6.0. Mac hosts also ran a second group with the order reversed. Each column lists a version’s runs in chronological order. Neither the fastest nor the slowest run was discarded.

| Host | 1.6.0 | 1.6.1 |
| --- | ---: | ---: |
| Windows AMD64 | 156,514, 168,863 | 160,581, 171,976 |
| Windows ARM64 | 193,181, 199,886 | 189,408, 193,322 |
| macOS 15 | 187,419, 151,364, 233,621, 101,765 | 166,015, 182,622, 157,852, 178,971 |
| macOS 26 | 247,783, 240,020, 233,255, 342,378 | 253,334, 321,825, 308,571, 269,655 |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.6.0 → 1.6.1 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 69.63 → 73.83 | 59.69 → 59.27 | 66.61 → 71.14 |
| Windows ARM64 | 66.70 → 57.68 | 57.64 → 57.55 | 62.32 → 61.34 |
| macOS 15 arm64 | 698.90 → 471.61 | 225.55 → 207.76 | 250.23 → 258.31 |
| macOS 26 arm64 | 992.49 → 360.95 | 682.61 → 373.53 | 807.60 → 639.20 |

The native 1.6.1 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.91 | 7.91 | 958.361 |
| Windows ARM64 | 9.41 | 9.45 | 9.45 | 563.491 |
| macOS 15 arm64 | 9.88 | 9.91 | 10.48 | 344.998 |
| macOS 26 arm64 | 6.36 | 6.36 | 6.36 | 368.474 |

## Binary sizes

KiB, 1.6.0 → 1.6.1. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism. The size comparison uses the 1.6.0 package from macOS 15 and the 1.6.1 package from macOS 15. Each startup comparison uses the same host and toolchain for both versions.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7157.5 → 7164.0 | 5032.5 → 5038.5 | 13671.5 → 13684.0 | 463.0 → 463.0 |
| Windows ARM64 | 6830.5 → 6835.5 | 4688.0 → 4693.0 | 12987.0 → 12997.0 | 463.0 → 463.0 |
| macOS 15 arm64 | 6289.6 → 6306.1 | 5602.2 → 5602.7 | 6018.1 → 6021.2 | — |

## Animation presentation on Apple silicon

The [AppKit check](../tools/stage55_clock.cpp) records each assignment of the front image in an instrumented build. The probe reads the index carried by the published surface since the worker can already be ahead of it. Pixel readback and checksums run after timing. It holds playback paused, then records when the front image changes relative to its scheduled deadline over two full loops. Both versions run twice each in A B B A order on each OS. Each row covers 48 transitions per version. The checks reject early transitions, missing frames, a changed frame while paused or mismatched frame CRCs across builds or loops. These are application publication times on hosted Macs. Physical panel scanout, refresh cadence and power use are outside this measurement. Lower is better.

| Host | Animation | Median lateness ms | p95 ms | Over 5 ms |
| --- | --- | ---: | ---: | ---: |
| macOS 15 | GIF | 0.454 → 0.558 (+22.9%) | 1.671 → 1.417 (-15.2%) | 0 → 0 |
| macOS 15 | WebP | 0.349 → 0.270 (-22.5%) | 1.749 → 1.184 (-32.3%) | 0 → 0 |
| macOS 15 | APNG | 1.046 → 0.620 (-40.7%) | 2.063 → 1.325 (-35.8%) | 0 → 0 |
| macOS 15 | **Combined** | 0.557 → 0.469 (-15.7%) | 1.738 → 1.334 (-23.2%) | 0 → 0 |
| macOS 26 | GIF | 0.307 → 0.566 (+84.1%) | 0.771 → 1.822 (+136.3%) | 0 → 0 |
| macOS 26 | WebP | 0.705 → 0.414 (-41.4%) | 2.068 → 2.025 (-2.1%) | 1 → 1 |
| macOS 26 | APNG | 0.458 → 0.287 (-37.4%) | 2.131 → 1.169 (-45.1%) | 0 → 0 |
| macOS 26 | **Combined** | 0.429 → 0.419 (-2.4%) | 1.690 → 1.802 (+6.6%) | 1 → 1 |

### Preparation and memory

The [split measurement](../tools/stage55_motion.cpp) uses the same three 12-frame CPV-2 sequences in native C++. Each version runs in four processes with nine measurements per sequence per process. The table compares the 1.6.0 and 1.6.1 viewer paths, including compact-frame expansion. Prepare includes the player and the first image. Active time sums preparation and the next eleven advances inside each run, with no waiting, drawing or hashing on the clock. RSS is the median resident size sampled with the player alive after the last frame. It includes allocator state from earlier sequences. CPV-2 timing in the separate table uses the public decoders and the unchanged benchmark rules. Both paths must match every recorded image digest. Expanding compact rows shifts some work to later frames on the worker queue. Percentage changes are omitted for baselines below 0.01 ms.

| Host | Sequence | Prepare ms | Eleven advances ms | Active median ms | Active p95 ms | RSS MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | GIF | 0.786 → 0.719 (-8.5%) | 0.695 → 0.649 (-6.6%) | 1.543 → 1.413 (-8.4%) | 5.473 → 2.951 (-46.1%) | 17.188 → 18.234 (+6.1%) |
| macOS 15 | WebP | 7.195 → 6.795 (-5.6%) | 2.479 → 2.349 (-5.2%) | 9.526 → 9.269 (-2.7%) | 14.133 → 12.462 (-11.8%) | 87.953 → 89.648 (+1.9%) |
| macOS 15 | APNG | 22.915 → 20.656 (-9.9%) | 2.635 → 2.149 (-18.4%) | 26.064 → 22.879 (-12.2%) | 34.161 → 27.276 (-20.2%) | 140.484 → 141.766 (+0.9%) |
| macOS 26 | GIF | 0.562 → 0.565 (+0.6%) | 0.394 → 0.408 (+3.4%) | 0.945 → 0.991 (+4.8%) | 2.021 → 1.773 (-12.3%) | 11.062 → 11.094 (+0.3%) |
| macOS 26 | WebP | 3.462 → 3.828 (+10.6%) | 1.306 → 1.445 (+10.7%) | 4.959 → 5.374 (+8.4%) | 7.383 → 8.068 (+9.3%) | 74.750 → 74.719 (-0.0%) |
| macOS 26 | APNG | 21.232 → 20.105 (-5.3%) | 1.442 → 1.333 (-7.6%) | 22.536 → 21.398 (-5.1%) | 31.514 → 30.568 (-3.0%) | 109.195 → 109.664 (+0.4%) |

### Extended presentation check on macOS 15

A [separate timing job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557125) used the same playback code and AppKit entry point on a separate macOS 15.8.3 runner (Apple M1 (Virtual)). It started 16 processes per version in four blocks of A B B A B A A B. Each process ran two loops of each animation. All 1,152 transitions per version matched the index and pixel CRC of the original check. No frame changed early. The table keeps the two measurements separate. Each format has 384 observations per build. The last column counts process pairs where the median delay was lower in 1.6.1.

| Animation | Median lateness ms | p95 ms | p99 ms | Over 5 ms | Lower medians out of 16 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF | 0.132 → 0.129 | 0.796 → 0.984 | 12.293 → 4.651 | 5 → 3 | 9 |
| Animated WebP | 0.137 → 0.133 | 0.617 → 1.373 | 9.519 → 16.698 | 5 → 6 | 6 |
| APNG | 0.149 → 0.130 | 1.466 → 0.817 | 12.078 → 6.624 | 10 → 4 | 10 |
| **Combined** | 0.138 → 0.131 | 0.914 → 1.013 | 9.576 → 6.624 | 20 → 13 | 8 |

### Extended presentation check on macOS 26

A [separate timing job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52703304697) used the same playback code and AppKit entry point on a separate macOS 26.7.3 runner (Apple M1 (Virtual)). It started 16 processes per version in four blocks of A B B A B A A B. Each process ran two loops of each animation. All 1,152 transitions per version matched the index and pixel CRC of the original check. No frame changed early. The table keeps the two measurements separate. Each format has 384 observations per build. The last column counts process pairs where the median delay was lower in 1.6.1.

| Animation | Median lateness ms | p95 ms | p99 ms | Over 5 ms | Lower medians out of 16 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF | 0.131 → 0.124 | 2.072 → 1.130 | 25.343 → 9.967 | 15 → 7 | 10 |
| Animated WebP | 0.126 → 0.121 | 0.894 → 0.954 | 2.082 → 8.611 | 2 → 6 | 9 |
| APNG | 0.129 → 0.134 | 1.758 → 2.032 | 16.428 → 5.587 | 12 → 4 | 7 |
| **Combined** | 0.129 → 0.127 | 1.652 → 1.276 | 16.112 → 7.676 | 29 → 17 | 9 |

## Paired frame handoff on macOS 26

The [macOS 26.7.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557083) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 47.115 → 45.665 (-3.1%) | 62.011 → 58.375 (-5.9%) | 4 |
| PNG 12 MP | 37.497 → 37.716 (+0.6%) | 44.069 → 51.690 (+17.3%) | 2 |
| WebP 12 MP | 73.811 → 74.247 (+0.6%) | 88.721 → 93.292 (+5.2%) | 4 |
| GIF | 1.998 → 1.851 (-7.3%) | 3.312 → 2.458 (-25.8%) | 6 |
| Animated WebP | 8.799 → 8.508 (-3.3%) | 13.589 → 11.149 (-18.0%) | 2 |
| APNG | 25.187 → 23.035 (-8.5%) | 31.851 → 33.101 (+3.9%) | 6 |
| GIF decoder | 1.160 → 1.022 (-11.9%) | 1.526 → 1.561 (+2.3%) | 7 |
| WebP animation decoder | 4.914 → 4.834 (-1.6%) | 7.491 → 6.090 (-18.7%) | 4 |
| APNG decoder | 19.434 → 19.414 (-0.1%) | 25.223 → 24.930 (-1.2%) | 3 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 0.624 → 0.577 (-7.4%) | 1.204 → 1.190 (-1.2%) | 0.038 → 0.035 (-8.6%) |
| Animated WebP | 3.873 → 3.744 (-3.3%) | 0.004 → 0.003 (-25.3%) | 4.894 → 4.616 (-5.7%) |
| APNG | 20.131 → 18.612 (-7.5%) | 0.003 → 0.003 (+4.0%) | 4.937 → 4.645 (-5.9%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Camera timings

The [paired camera job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557103) tests the six [Kodak K25 captures](stage60-colour.json) and [26 additional RAW files](stage60-camera-inputs.jsonl). The latter cover nine formats using copies verified by size and SHA-256 against the [1.5.4 ledger](stage59-cameras.csv). This is the same 26-file set as in the 1.6.0 timing report. The measurements compare the two versions running on the same machine with the same samples. Comparing these absolute numbers with an earlier report would mix different files and hosts.

The camera probe runs A B B A B A A B on each file. Each value is the geometric mean of per-file medians, in ms. Lower values are faster. File transfer, loading the file into memory and output hashing are excluded. The thumbnail request uses a 256 px bound and precedes full display.

| System | K25 open | K25 thumbnail | Other RAW open | Other RAW thumbnail |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2.827 → 2.862 (+1.2%) | 3.938 → 3.966 (+0.7%) | 289.480 → 291.220 (+0.6%) | 20.286 → 20.105 (-0.9%) |
| Windows ARM64 | 2.460 → 2.470 (+0.4%) | 3.242 → 3.253 (+0.3%) | 167.914 → 166.718 (-0.7%) | 19.395 → 19.358 (-0.2%) |
| macOS 15 arm64 | 1.273 → 1.299 (+2.0%) | 1.946 → 1.820 (-6.5%) | 210.191 → 214.987 (+2.3%) | 16.416 → 16.186 (-1.4%) |
| macOS 26 arm64 | 1.445 → 1.675 (+16.0%) | 2.039 → 2.327 (+14.1%) | 158.053 → 157.926 (-0.1%) | 12.287 → 12.217 (-0.6%) |

All 26 sensor hashes agreed with the saved sensor buffers on all hosts. Within each comparison both versions produced the same display and thumbnail fingerprints. The six K25 captures matched the calibrated 1.6.0 reference for both versions. The [time and digest records](stage66-camera-timings.json) include the individual measurements.

## Existing scientific and texture samples

The public [texture](../tests/p63_texture_corpus.jsonl), [scientific](../tests/p66_scientific_corpus.jsonl), [XISF](stage43-xisf.jsonl) and [legacy](../tests/p64_legacy_corpus.jsonl) manifests identify the inputs. The [change list](stage66-scientific-changes.csv) includes differences in dimensions or BGRA fingerprints at all six output sizes. The table counts bitmaps, including any partial results. Failure to display does not establish a corrupt input.

| Family | Files | Full 1.6.0 → 1.6.1 | 96 px | 256 px | Changed files |
| --- | ---: | ---: | ---: | ---: | ---: |
| astc | 100 | 83 → 83 | 83 → 83 | 83 → 83 | 0 |
| basis | 87 | 52 → 52 | 52 → 52 | 52 → 52 | 0 |
| czi | 4 | 4 → 4 | 4 → 4 | 4 → 4 | 0 |
| dcm | 147 | 114 → 114 | 114 → 114 | 114 → 114 | 0 |
| dds | 115 | 112 → 112 | 112 → 112 | 112 → 112 | 0 |
| fits | 154 | 111 → 111 | 111 → 111 | 111 → 111 | 0 |
| jls | 29 | 23 → 23 | 23 → 23 | 23 → 23 | 0 |
| ktx | 104 | 104 → 104 | 104 → 104 | 104 → 104 | 0 |
| ktx2 | 104 | 93 → 93 | 93 → 93 | 93 → 93 | 0 |
| map | 19 | 2 → 2 | 2 → 2 | 2 → 2 | 0 |
| nii | 10 | 10 → 10 | 10 → 10 | 10 → 10 | 0 |
| nii.gz | 100 | 100 → 100 | 100 → 100 | 100 → 100 | 0 |
| nrrd | 15 | 15 → 15 | 15 → 15 | 15 → 15 | 0 |
| ome.tif | 1 | 1 → 1 | 1 → 1 | 1 → 1 | 0 |
| ome.tiff | 3 | 3 → 3 | 3 → 3 | 3 → 3 | 0 |
| svs | 3 | 2 → 2 | 2 → 2 | 2 → 2 | 0 |
| xisf | 198 | 187 → 187 | 186 → 186 | 186 → 186 | 0 |
| **Total** | 1,193 | 1,016 → 1,016 | 1,015 → 1,015 | 1,015 → 1,015 | 0 |

## Documents and drawings

The [public manifest](stage53-documents.jsonl) pins the source URLs, lengths and SHA-256 digests. The local AMD64 replay compares a fresh read with the recorded 1.6.0 outputs for the same bytes. For every available first page and thumbnail the [native probe](../tools/stage42_replay.cpp) records the dimensions and a fingerprint of all BGRA bytes. At 96, 128, 256, 512 and 1,024 pixels the in-memory and streamed thumbnail paths must agree byte for byte. A changed output means a different size or fingerprint at one or more sizes. The [change list](stage66-document-changes.csv) records all such cases.

| Format | Files | First image 1.6.0 → 1.6.1 | All five thumbnails | Changed files | Lost outputs |
| --- | ---: | ---: | ---: | ---: | ---: |
| PDF | 2,047 | 1,892 → 1,892 | 1,892 → 1,892 | 0 | 0 |
| DjVu | 179 | 81 → 81 | 81 → 81 | 0 | 0 |
| JBIG2 | 50 | 42 → 42 | 42 → 42 | 0 | 0 |
| PS | 230 | 40 → 40 | 40 → 40 | 0 | 0 |
| EPS | 100 | 68 → 68 | 68 → 68 | 0 | 0 |
| XPS | 100 | 99 → 99 | 99 → 99 | 0 | 0 |
| DXF | 249 | 209 → 209 | 209 → 209 | 0 | 0 |
| EMF | 100 | 78 → 78 | 78 → 78 | 0 | 0 |
| WMF | 100 | 90 → 90 | 90 → 90 | 0 | 0 |
| **Total** | 3,155 | 2,599 → 2,599 | 2,599 → 2,599 | 0 | 0 |

The replay contains incomplete documents, unsupported features and format probes. 556 files still did not produce a first image. This check cannot establish visual accuracy on every page. It does not treat an unavailable result as a displayed page.

## Time to first display

The [test entry point](../tools/stage52_paint.cpp) calls the original AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The test uses a disposable checkout. The release contains no timing entry point. The command-line test supplies a file at process entry. The deferred test supplies the name through a test environment variable and requests the file immediately after AppKit finishes launching. Earlier tests which passed the file on the command line could let AppKit request it ahead of the test callback. This version checks that there has been no earlier request. Compare versions within this run. It reports both the total time and the portion after the request. The ready-window test pumps the event loop for 350 ms before requesting the first file. For each scenario and input, eight fresh processes run in a balanced order. Each cell gives the median of four times in ms per version. Timing starts inside the C++ entry point and ends when the AppKit display call returns. The filesystem cache stays enabled. This excludes earlier loader work and physical monitor latency.

The summary is the geometric mean of 15 per-file medians. A separate pooled p95 uses the nearest rank across the 60 individual times per build and scenario. The additional GIF row covers its first frame and stays outside both aggregates. Lower times are better.

### macOS 15 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557134)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 185.31 → 167.21 (-9.77%) | 196.94 → 184.35 (-6.39%) | 51.00 → 51.55 (+1.07%) | 67.46 → 68.61 (+1.70%) |
| JPEG 24 MP progressive | 254.41 → 224.20 (-11.87%) | 315.73 → 314.16 (-0.50%) | 170.92 → 185.75 (+8.68%) | 181.44 → 173.08 (-4.61%) |
| JPEG 48 MP baseline | 229.17 → 184.81 (-19.36%) | 244.57 → 206.25 (-15.67%) | 97.21 → 85.38 (-12.17%) | 86.66 → 87.14 (+0.56%) |
| PNG 4 MP RGB | 194.71 → 160.49 (-17.57%) | 219.50 → 201.30 (-8.29%) | 47.15 → 52.84 (+12.05%) | 15.58 → 14.53 (-6.79%) |
| PNG 12 MP RGBA | 193.37 → 163.66 (-15.36%) | 188.97 → 171.10 (-9.46%) | 55.24 → 54.41 (-1.50%) | 75.60 → 72.96 (-3.50%) |
| WebP 4 MP lossless | 169.10 → 153.91 (-8.98%) | 187.15 → 153.32 (-18.08%) | 45.45 → 41.48 (-8.73%) | 8.51 → 9.60 (+12.80%) |
| WebP 12 MP lossy | 184.80 → 167.80 (-9.20%) | 261.23 → 224.02 (-14.24%) | 104.12 → 94.67 (-9.08%) | 103.30 → 101.76 (-1.49%) |
| HEIC 12 MP 8-bit | 187.77 → 173.47 (-7.62%) | 238.20 → 227.44 (-4.52%) | 96.81 → 98.38 (+1.61%) | 83.32 → 89.10 (+6.94%) |
| HEIC 48 MP 10-bit | 461.80 → 391.51 (-15.22%) | 486.81 → 443.78 (-8.84%) | 333.53 → 336.31 (+0.83%) | 329.86 → 349.45 (+5.94%) |
| AVIF 4 MP 8-bit | 190.08 → 166.73 (-12.28%) | 236.32 → 212.93 (-9.90%) | 105.55 → 100.01 (-5.25%) | 109.50 → 107.22 (-2.08%) |
| AVIF 12 MP 10-bit | 300.15 → 270.85 (-9.76%) | 346.15 → 337.46 (-2.51%) | 210.45 → 219.63 (+4.36%) | 220.56 → 216.99 (-1.62%) |
| JPEG XL 12 MP lossy | 179.90 → 166.68 (-7.35%) | 208.06 → 171.24 (-17.69%) | 58.76 → 53.70 (-8.60%) | 43.45 → 43.58 (+0.30%) |
| JPEG XL 24 MP lossless | 208.05 → 182.27 (-12.39%) | 212.91 → 191.48 (-10.07%) | 70.10 → 64.26 (-8.33%) | 72.09 → 71.28 (-1.12%) |
| GIF 800 x 600 | 210.65 → 181.27 (-13.94%) | 189.69 → 172.17 (-9.23%) | 44.05 → 42.89 (-2.64%) | 7.35 → 8.40 (+14.22%) |
| BMP 12 MP | 178.53 → 172.85 (-3.18%) | 195.53 → 161.70 (-17.31%) | 45.93 → 43.45 (-5.40%) | 27.01 → 24.16 (-10.55%) |
| BMP 48 MP | 197.54 → 189.89 (-3.87%) | 198.59 → 169.04 (-14.88%) | 53.99 → 52.10 (-3.49%) | 43.45 → 43.54 (+0.22%) |
| **Geometric mean** | 212.79 → 189.31 (-11.03%) | 239.95 → 214.23 (-10.72%) | 84.25 → 82.15 (-2.49%) | 67.38 → 67.13 (-0.37%) |
| **Pooled p95** | 426.50 → 356.29 (-16.46%) | 438.12 → 388.24 (-11.38%) | 306.33 → 290.52 (-5.16%) | 303.48 → 312.83 (+3.08%) |

The 64 launches with a command-line file generated 64 open requests in 1.6.0 and 64 in 1.6.1. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

### macOS 26 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557083)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 412.68 → 287.33 (-30.37%) | 394.21 → 311.55 (-20.97%) | 146.62 → 113.41 (-22.65%) | 107.10 → 105.19 (-1.78%) |
| JPEG 24 MP progressive | 348.53 → 308.94 (-11.36%) | 568.19 → 535.17 (-5.81%) | 291.03 → 309.93 (+6.49%) | 206.47 → 249.78 (+20.98%) |
| JPEG 48 MP baseline | 513.97 → 426.51 (-17.02%) | 1294.53 → 1249.43 (-3.48%) | 387.22 → 276.52 (-28.59%) | 229.13 → 232.60 (+1.51%) |
| PNG 4 MP RGB | 253.91 → 225.18 (-11.32%) | 368.23 → 325.12 (-11.71%) | 79.47 → 69.61 (-12.40%) | 30.54 → 37.15 (+21.66%) |
| PNG 12 MP RGBA | 326.37 → 288.55 (-11.59%) | 385.86 → 312.11 (-19.11%) | 155.44 → 113.99 (-26.67%) | 86.19 → 83.79 (-2.79%) |
| WebP 4 MP lossless | 239.69 → 227.02 (-5.28%) | 307.51 → 242.58 (-21.12%) | 70.75 → 57.47 (-18.76%) | 25.04 → 34.72 (+38.68%) |
| WebP 12 MP lossy | 271.95 → 303.22 (+11.50%) | 361.61 → 345.32 (-4.51%) | 150.10 → 132.69 (-11.60%) | 124.89 → 128.77 (+3.11%) |
| HEIC 12 MP 8-bit | 279.96 → 283.13 (+1.13%) | 350.06 → 305.06 (-12.86%) | 138.45 → 114.39 (-17.37%) | 109.56 → 112.87 (+3.01%) |
| HEIC 48 MP 10-bit | 931.80 → 988.75 (+6.11%) | 1102.03 → 1182.30 (+7.28%) | 403.44 → 412.36 (+2.21%) | 379.89 → 429.10 (+12.95%) |
| AVIF 4 MP 8-bit | 245.95 → 243.38 (-1.04%) | 382.51 → 296.86 (-22.39%) | 151.11 → 127.09 (-15.89%) | 113.29 → 119.88 (+5.82%) |
| AVIF 12 MP 10-bit | 372.38 → 312.09 (-16.19%) | 426.75 → 394.66 (-7.52%) | 232.10 → 215.87 (-6.99%) | 214.61 → 220.77 (+2.87%) |
| JPEG XL 12 MP lossy | 267.28 → 256.76 (-3.93%) | 242.60 → 244.54 (+0.80%) | 82.52 → 84.45 (+2.34%) | 73.11 → 84.70 (+15.86%) |
| JPEG XL 24 MP lossless | 336.27 → 335.91 (-0.11%) | 493.80 → 352.00 (-28.72%) | 224.29 → 177.71 (-20.77%) | 131.23 → 128.21 (-2.30%) |
| GIF 800 x 600 | 246.87 → 216.29 (-12.39%) | 251.94 → 227.97 (-9.52%) | 47.47 → 45.87 (-3.38%) | 14.42 → 20.84 (+44.52%) |
| BMP 12 MP | 274.94 → 242.30 (-11.87%) | 279.79 → 242.32 (-13.39%) | 89.23 → 83.33 (-6.62%) | 54.74 → 59.86 (+9.37%) |
| BMP 48 MP | 471.45 → 392.58 (-16.73%) | 557.67 → 511.27 (-8.32%) | 297.17 → 258.45 (-13.03%) | 244.27 → 293.45 (+20.14%) |
| **Geometric mean** | 343.87 → 314.80 (-8.45%) | 445.44 → 392.16 (-11.96%) | 166.44 → 144.34 (-13.28%) | 111.92 → 122.43 (+9.39%) |
| **Pooled p95** | 581.50 → 916.69 (+57.64%) | 1288.85 → 1216.62 (-5.60%) | 419.39 → 395.13 (-5.78%) | 374.64 → 381.06 (+1.71%) |

The 64 launches with a command-line file generated 64 open requests in 1.6.0 and 64 in 1.6.1. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

## Apple silicon file and thumbnail latency

The interleaved comparison uses the [desktop file interfaces](../tools/stage25_mac_io.cpp) in fresh processes. The four generated CPV-2 files are identical for both versions. No input generation, comparison, process start or drawing time is in these measurements. OS cache stays on. For each file the two builds alternate in a balanced order with six processes per version. This run includes the release decoder and thumbnail changes.

Each cell shows 1.6.0 → 1.6.1 in milliseconds unless noted. First open includes reading the file. Repeat uses the next five opens in the same process. A 64 MiB decoded-image budget means the large files generally require another decode. The first thumbnail measurement at each size is a cache miss. Repeat times include rereading and comparing the complete compressed file before returning a cached bitmap. A new Quick Look process or another file can prevent reuse.

### macOS 15

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557134)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 68.12 → 67.15 (-1.42%) | 95.30 → 70.99 (-25.50%) | 0.0838 → 0.0636 (-24.06%) | 174.89 → 177.92 (+1.73%) |
| HEIC 48 MP, 10-bit | 289.51 → 301.35 (+4.09%) | 394.86 → 377.48 (-4.40%) | 287.0270 → 282.4240 (-1.60%) | 356.13 → 356.66 (+0.15%) |
| JPEG XL 12 MP, VarDCT | 24.88 → 24.28 (-2.44%) | 28.14 → 26.88 (-4.46%) | 0.1485 → 0.1374 (-7.52%) | 123.79 → 123.84 (+0.04%) |
| JPEG XL 24 MP, Modular | 31.15 → 32.42 (+4.06%) | 38.59 → 41.89 (+8.56%) | 28.7208 → 28.3255 (-1.38%) | 108.81 → 108.92 (+0.10%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 72.11 → 70.36 (-2.43%) | 89.56 → 134.49 (+50.17%) | 0.0134 → 0.0142 (+6.22%) | 0.0789 → 0.0718 (-9.01%) |
| HEIC 12 MP, 8-bit | 128 | 73.11 → 72.32 (-1.07%) | 86.08 → 76.33 (-11.33%) | 0.0137 → 0.0148 (+7.90%) | 0.0674 → 0.0690 (+2.44%) |
| HEIC 12 MP, 8-bit | 256 | 73.82 → 72.18 (-2.22%) | 87.44 → 82.01 (-6.21%) | 0.0168 → 0.0179 (+6.57%) | 0.0965 → 0.0919 (-4.77%) |
| HEIC 12 MP, 8-bit | 512 | 74.67 → 71.46 (-4.29%) | 89.72 → 86.59 (-3.49%) | 0.0299 → 0.0280 (-6.14%) | 0.1318 → 0.1335 (+1.25%) |
| HEIC 12 MP, 8-bit | 1024 | 72.30 → 72.54 (+0.32%) | 80.24 → 96.68 (+20.49%) | 0.2521 → 0.2282 (-9.46%) | 0.3567 → 0.3427 (-3.90%) |
| JPEG XL 12 MP, VarDCT | 96 | 24.95 → 24.55 (-1.62%) | 25.54 → 29.27 (+14.63%) | 0.0337 → 0.0407 (+20.72%) | 0.1392 → 0.1023 (-26.57%) |
| JPEG XL 12 MP, VarDCT | 128 | 26.30 → 26.26 (-0.12%) | 30.93 → 32.99 (+6.67%) | 0.0348 → 0.0398 (+14.23%) | 0.1408 → 0.1082 (-23.18%) |
| JPEG XL 12 MP, VarDCT | 256 | 24.63 → 25.51 (+3.57%) | 29.66 → 27.15 (-8.46%) | 0.0372 → 0.0437 (+17.52%) | 0.1484 → 0.1287 (-13.27%) |
| JPEG XL 12 MP, VarDCT | 512 | 26.66 → 26.29 (-1.39%) | 30.29 → 29.11 (-3.92%) | 0.0485 → 0.0662 (+36.55%) | 0.2605 → 0.2365 (-9.20%) |
| JPEG XL 12 MP, VarDCT | 1024 | 25.60 → 27.35 (+6.83%) | 32.31 → 30.53 (-5.50%) | 0.2478 → 0.2713 (+9.49%) | 0.3665 → 0.3613 (-1.42%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### macOS 26

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557083)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 65.25 → 63.44 (-2.78%) | 70.99 → 80.52 (+13.42%) | 0.0970 → 0.0873 (-9.95%) | 137.05 → 136.96 (-0.07%) |
| HEIC 48 MP, 10-bit | 254.34 → 244.47 (-3.88%) | 278.29 → 294.56 (+5.85%) | 215.7160 → 217.2145 (+0.69%) | 346.76 → 346.72 (-0.01%) |
| JPEG XL 12 MP, VarDCT | 25.60 → 24.61 (-3.88%) | 30.11 → 27.00 (-10.32%) | 0.1726 → 0.1560 (-9.63%) | 112.81 → 112.88 (+0.06%) |
| JPEG XL 24 MP, Modular | 29.51 → 28.90 (-2.06%) | 32.47 → 32.76 (+0.89%) | 23.9538 → 23.2667 (-2.87%) | 108.43 → 108.51 (+0.07%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 52.67 → 53.32 (+1.24%) | 70.81 → 60.60 (-14.42%) | 0.0147 → 0.0143 (-2.69%) | 0.0852 → 0.0850 (-0.24%) |
| HEIC 12 MP, 8-bit | 128 | 53.01 → 64.45 (+21.58%) | 63.34 → 78.02 (+23.18%) | 0.0164 → 0.0170 (+4.21%) | 0.0852 → 0.0882 (+3.55%) |
| HEIC 12 MP, 8-bit | 256 | 55.87 → 58.84 (+5.31%) | 60.29 → 78.69 (+30.51%) | 0.0175 → 0.0181 (+3.33%) | 0.0863 → 0.0904 (+4.76%) |
| HEIC 12 MP, 8-bit | 512 | 54.12 → 55.60 (+2.73%) | 58.74 → 65.47 (+11.45%) | 0.0283 → 0.0310 (+9.72%) | 0.1551 → 0.1501 (-3.25%) |
| HEIC 12 MP, 8-bit | 1024 | 57.92 → 50.43 (-12.93%) | 63.54 → 66.26 (+4.27%) | 0.0854 → 0.0686 (-19.61%) | 0.1738 → 0.1663 (-4.28%) |
| JPEG XL 12 MP, VarDCT | 96 | 23.24 → 21.98 (-5.42%) | 26.87 → 28.01 (+4.23%) | 0.0391 → 0.0470 (+20.14%) | 0.1326 → 0.1339 (+0.99%) |
| JPEG XL 12 MP, VarDCT | 128 | 21.67 → 26.06 (+20.30%) | 23.71 → 29.59 (+24.78%) | 0.0371 → 0.0462 (+24.45%) | 0.1256 → 0.1199 (-4.51%) |
| JPEG XL 12 MP, VarDCT | 256 | 25.30 → 26.70 (+5.54%) | 27.56 → 28.96 (+5.06%) | 0.0411 → 0.0599 (+45.74%) | 0.1506 → 0.1647 (+9.35%) |
| JPEG XL 12 MP, VarDCT | 512 | 24.27 → 23.28 (-4.10%) | 39.57 → 25.01 (-36.79%) | 0.0536 → 0.0619 (+15.54%) | 0.2389 → 0.2016 (-15.60%) |
| JPEG XL 12 MP, VarDCT | 1024 | 24.93 → 25.77 (+3.37%) | 29.28 → 27.79 (-5.08%) | 0.2084 → 0.1801 (-13.58%) | 0.5960 → 0.4402 (-26.14%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### Public HEIC and JPEG XL files on macOS 15

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557134) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 175.58 → 173.03 (-1.45%) | 8.56 → 7.86 (-8.22%) | 0.2671 → 0.2098 (-21.44%) |
| HEIC 381c81913d9f | 8000×6000 | 1057.65 → 1022.65 (-3.31%) | 1095.32 → 1046.91 (-4.42%) | 1179.3450 → 1066.0650 (-9.61%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 270.49 → 269.01 (-0.55%) | 268.81 → 267.89 (-0.34%) | 0.2939 → 0.2025 (-31.12%) |
| HEIC d4ca85af5574 | 4032×3024 | 650.81 → 562.35 (-13.59%) | 8.37 → 8.11 (-3.10%) | 8.1586 → 7.9094 (-3.06%) |
| HEIC 183072b6bdb7 | 3024×4032 | 956.98 → 932.83 (-2.52%) | 1002.89 → 923.07 (-7.96%) | 920.0755 → 900.2720 (-2.15%) |
| HEIC 4a604f5f28de | 3000×4000 | 159.80 → 159.38 (-0.27%) | 4.88 → 4.81 (-1.39%) | 5.6856 → 4.3518 (-23.46%) |
| HEIC 6a185aa94b51 | 7008×4672 | 2111.53 → 2183.26 (+3.40%) | 115.95 → 112.88 (-2.65%) | 112.9515 → 104.7235 (-7.28%) |
| HEIC 7d677d740f93 | 3024×4032 | 698.43 → 626.25 (-10.33%) | 662.51 → 639.48 (-3.48%) | 622.2240 → 629.7505 (+1.21%) |
| JXL 69d2f377330a | 2268×1512 | 576.59 → 492.51 (-14.58%) | 498.67 → 510.43 (+2.36%) | 0.8022 → 0.6456 (-19.51%) |
| JXL e1772c603a30 | 2268×1512 | 500.13 → 482.45 (-3.53%) | 510.11 → 495.48 (-2.87%) | 0.8599 → 0.3850 (-55.23%) |
| JXL a30abf0a98a7 | 2268×1512 | 497.65 → 519.22 (+4.33%) | 536.31 → 498.53 (-7.05%) | 0.6981 → 0.4623 (-33.78%) |
| JXL b86339533a63 | 2268×1512 | 620.95 → 593.35 (-4.45%) | 588.67 → 572.20 (-2.80%) | 0.6921 → 0.4620 (-33.25%) |
| JXL f626d866323d | 2268×1512 | 541.51 → 504.88 (-6.76%) | 478.92 → 488.31 (+1.96%) | 1.1405 → 0.4565 (-59.97%) |
| JXL fc2f06a2c3ef | 2268×1512 | 172.27 → 180.64 (+4.86%) | 17.17 → 16.75 (-2.49%) | 0.1392 → 0.1242 (-10.80%) |
| JXL 9ecb01bed20c | 2268×1512 | 164.67 → 169.01 (+2.64%) | 156.53 → 156.73 (+0.12%) | 0.3045 → 0.2701 (-11.30%) |
| JXL 0ff5da49a712 | 2268×1512 | 96.97 → 102.87 (+6.08%) | 104.10 → 99.89 (-4.04%) | 0.2104 → 0.2137 (+1.57%) |
| **HEIC geometric mean** | 8 inputs | 541.32 → 521.15 (-3.73%) | 97.13 → 93.26 (-3.98%) | 26.9432 → 23.4854 (-12.83%) |
| **JXL geometric mean** | 8 inputs | 327.62 → 322.18 (-1.66%) | 239.33 → 234.79 (-1.89%) | 0.4912 → 0.3388 (-31.02%) |

### Public HEIC and JPEG XL files on macOS 26

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52693557083) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 146.45 → 136.96 (-6.48%) | 7.65 → 7.35 (-3.89%) | 0.2907 → 0.2572 (-11.51%) |
| HEIC 381c81913d9f | 8000×6000 | 780.63 → 742.57 (-4.87%) | 788.07 → 775.08 (-1.65%) | 768.1715 → 787.1815 (+2.47%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 189.25 → 188.79 (-0.24%) | 183.15 → 185.59 (+1.33%) | 0.2792 → 0.2114 (-24.28%) |
| HEIC d4ca85af5574 | 4032×3024 | 453.22 → 452.76 (-0.10%) | 7.44 → 7.46 (+0.23%) | 7.3027 → 7.2785 (-0.33%) |
| HEIC 183072b6bdb7 | 3024×4032 | 761.81 → 768.19 (+0.84%) | 760.45 → 755.63 (-0.63%) | 759.3930 → 749.7965 (-1.26%) |
| HEIC 4a604f5f28de | 3000×4000 | 101.73 → 105.49 (+3.70%) | 3.50 → 3.53 (+0.74%) | 3.1351 → 3.0852 (-1.59%) |
| HEIC 6a185aa94b51 | 7008×4672 | 1713.45 → 1739.20 (+1.50%) | 92.23 → 92.28 (+0.05%) | 92.0469 → 92.0165 (-0.03%) |
| HEIC 7d677d740f93 | 3024×4032 | 476.65 → 458.58 (-3.79%) | 448.56 → 458.95 (+2.32%) | 442.1275 → 449.0505 (+1.57%) |
| JXL 69d2f377330a | 2268×1512 | 356.40 → 362.88 (+1.82%) | 355.68 → 359.22 (+0.99%) | 0.5929 → 0.3916 (-33.95%) |
| JXL e1772c603a30 | 2268×1512 | 368.38 → 360.48 (-2.14%) | 363.89 → 395.41 (+8.66%) | 0.4801 → 0.3591 (-25.20%) |
| JXL a30abf0a98a7 | 2268×1512 | 372.03 → 375.21 (+0.86%) | 377.77 → 379.54 (+0.47%) | 0.5549 → 0.4196 (-24.37%) |
| JXL b86339533a63 | 2268×1512 | 435.94 → 433.94 (-0.46%) | 438.33 → 419.97 (-4.19%) | 0.6474 → 0.3679 (-43.18%) |
| JXL f626d866323d | 2268×1512 | 391.16 → 387.73 (-0.88%) | 388.98 → 391.39 (+0.62%) | 0.5486 → 0.3690 (-32.73%) |
| JXL fc2f06a2c3ef | 2268×1512 | 135.79 → 137.66 (+1.37%) | 16.79 → 17.12 (+1.94%) | 0.1532 → 0.1531 (-0.03%) |
| JXL 9ecb01bed20c | 2268×1512 | 115.43 → 115.53 (+0.09%) | 108.20 → 107.60 (-0.56%) | 0.2394 → 0.1648 (-31.15%) |
| JXL 0ff5da49a712 | 2268×1512 | 76.29 → 76.20 (-0.12%) | 73.04 → 73.41 (+0.51%) | 0.2288 → 0.1808 (-21.00%) |
| **HEIC geometric mean** | 8 inputs | 397.29 → 392.38 (-1.24%) | 74.06 → 73.91 (-0.21%) | 21.4082 → 20.3824 (-4.79%) |
| **JXL geometric mean** | 8 inputs | 237.02 → 237.16 (+0.06%) | 180.09 → 181.89 (+1.00%) | 0.3838 → 0.2788 (-27.34%) |

## Opening files through the Apple viewer

The [file probe](../tools/stage25_mac_io.cpp) opens each input through the viewer’s native Media constructor. Each case ran in both orders, one alternating group per input. This is a different measurement from decoding the entire in-memory CPV-2 suite or starting the viewer and drawing through AppKit. Times are in ms. SD is the population standard deviation across four run medians. The repeated p95 is the mean of the slowest of five opens in each run.

### macOS 15 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 68.79 → 61.44 (-10.7%) | 0.53 → 0.50 (-6.5%) | 0.90 → 0.74 (-17.3%) | 0.13 → 0.03 |
| JPEG 24 MP progressive | 157.46 → 200.76 (+27.5%) | 159.28 → 167.91 (+5.4%) | 169.32 → 191.93 (+13.4%) | 10.58 → 14.40 |
| JPEG 48 MP baseline | 83.46 → 84.19 (+0.9%) | 78.14 → 83.30 (+6.6%) | 93.99 → 89.73 (-4.5%) | 18.99 → 26.07 |
| PNG 4 MP RGB | 20.14 → 19.65 (-2.4%) | 0.09 → 0.09 (-3.3%) | 0.15 → 0.16 (+2.6%) | 0.05 → 0.03 |
| PNG 12 MP RGBA | 44.80 → 53.03 (+18.4%) | 0.85 → 0.81 (-5.1%) | 1.60 → 1.43 (-10.7%) | 0.23 → 0.17 |
| WebP 4 MP lossless | 7.71 → 9.53 (+23.5%) | 0.18 → 0.13 (-26.3%) | 0.31 → 0.24 (-23.3%) | 0.08 → 0.03 |
| WebP 12 MP lossy | 90.29 → 104.43 (+15.7%) | 0.20 → 0.18 (-8.3%) | 0.38 → 0.37 (-1.8%) | 0.06 → 0.02 |
| HEIC 12 MP 8-bit | 86.07 → 75.28 (-12.5%) | 0.08 → 0.07 (-8.4%) | 0.16 → 0.10 (-34.9%) | 0.01 → 0.01 |
| HEIC 48 MP 10-bit | 317.32 → 332.71 (+4.9%) | 322.97 → 299.81 (-7.2%) | 349.68 → 348.12 (-0.4%) | 36.35 → 26.51 |
| AVIF 4 MP 8-bit | 89.47 → 95.04 (+6.2%) | 0.06 → 0.07 (+16.6%) | 0.14 → 0.12 (-15.7%) | 0.01 → 0.01 |
| AVIF 12 MP 10-bit | 231.40 → 233.64 (+1.0%) | 0.15 → 0.17 (+12.2%) | 0.29 → 0.22 (-22.7%) | 0.02 → 0.04 |
| JPEG XL 12 MP lossy | 29.23 → 34.71 (+18.7%) | 0.13 → 0.12 (-7.0%) | 0.20 → 0.16 (-21.6%) | 0.01 → 0.01 |
| JPEG XL 24 MP lossless | 31.64 → 37.16 (+17.5%) | 30.38 → 30.11 (-0.9%) | 33.45 → 33.95 (+1.5%) | 4.33 → 1.26 |
| BMP 12 MP | 10.27 → 20.22 (+96.8%) | 6.35 → 7.26 (+14.3%) | 7.52 → 7.95 (+5.8%) | 0.78 → 1.10 |
| BMP 48 MP | 45.82 → 70.09 (+53.0%) | 27.33 → 27.97 (+2.3%) | 36.35 → 39.47 (+8.6%) | 2.56 → 3.29 |

### macOS 26 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 49.99 → 47.91 (-4.2%) | 0.33 → 0.31 (-5.0%) | 0.52 → 0.50 (-3.6%) | 0.02 → 0.02 |
| JPEG 24 MP progressive | 150.40 → 145.43 (-3.3%) | 121.17 → 116.46 (-3.9%) | 137.26 → 138.61 (+1.0%) | 11.66 → 10.33 |
| JPEG 48 MP baseline | 60.72 → 65.40 (+7.7%) | 49.18 → 45.56 (-7.4%) | 55.33 → 50.63 (-8.5%) | 5.61 → 2.17 |
| PNG 4 MP RGB | 18.77 → 13.99 (-25.5%) | 0.07 → 0.09 (+28.6%) | 0.13 → 0.11 (-12.7%) | 0.01 → 0.02 |
| PNG 12 MP RGBA | 35.99 → 39.72 (+10.4%) | 0.48 → 0.50 (+4.8%) | 0.68 → 0.67 (-1.6%) | 0.04 → 0.05 |
| WebP 4 MP lossless | 10.39 → 7.43 (-28.4%) | 0.12 → 0.15 (+23.3%) | 0.19 → 0.18 (-5.8%) | 0.02 → 0.02 |
| WebP 12 MP lossy | 76.32 → 80.86 (+6.0%) | 0.20 → 0.17 (-11.5%) | 0.23 → 0.22 (-1.8%) | 0.01 → 0.04 |
| HEIC 12 MP 8-bit | 80.15 → 67.59 (-15.7%) | 0.10 → 0.09 (-8.3%) | 0.20 → 0.10 (-50.1%) | 0.02 → 0.03 |
| HEIC 48 MP 10-bit | 255.73 → 268.63 (+5.0%) | 214.15 → 212.15 (-0.9%) | 236.54 → 244.51 (+3.4%) | 3.83 → 6.03 |
| AVIF 4 MP 8-bit | 100.80 → 90.48 (-10.2%) | 0.08 → 0.07 (-15.1%) | 0.13 → 0.11 (-19.5%) | 0.01 → 0.02 |
| AVIF 12 MP 10-bit | 209.07 → 180.32 (-13.8%) | 0.20 → 0.17 (-14.9%) | 0.23 → 0.23 (+0.6%) | 0.06 → 0.01 |
| JPEG XL 12 MP lossy | 30.83 → 26.00 (-15.6%) | 0.14 → 0.13 (-3.3%) | 0.16 → 0.17 (+4.0%) | 0.01 → 0.02 |
| JPEG XL 24 MP lossless | 27.40 → 34.05 (+24.3%) | 23.04 → 24.77 (+7.5%) | 26.47 → 28.06 (+6.0%) | 0.75 → 3.10 |
| BMP 12 MP | 10.71 → 19.89 (+85.8%) | 4.83 → 5.10 (+5.6%) | 5.48 → 5.79 (+5.6%) | 0.93 → 0.98 |
| BMP 48 MP | 41.50 → 63.42 (+52.8%) | 14.66 → 15.34 (+4.6%) | 17.92 → 17.52 (-2.3%) | 1.73 → 2.16 |

### macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.6.0 → 1.6.1. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 | 1313.9 → 1431.9 (+8.98%) | 626.7 → 618.5 (-1.31%) | 9.5 → 8.8 (-7.93%) | 62.1 → 54.7 (-11.84%) |
| macOS 26 | 1158.7 → 1151.1 (-0.66%) | 428.7 → 421.0 (-1.79%) | 9.4 → 9.0 (-4.04%) | 57.9 → 56.6 (-2.23%) |

## Navigation in large folders

The [folder test](../tools/stage53_folder.cpp) populates a separate temporary folder for each run with 10,000 supported file names in eight formats, 1,000 unsupported files and 100 directories named like images. The files are empty. The test measures the native selectors without file decoding. It checks both neighbours, wraparound in both directions and list updates after insertion and rename. Windows may reuse its directory index while the change watch remains valid. The Mac reader scans the folder and keeps the two nearest entries.

The [Windows job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/FOLDERSRUN) and both Apple jobs run the two versions twice each in balanced order. In milliseconds, the first column is the mean first lookup, followed by the median and nearest-rank p95 of the 80 following lookups per version. The last column averages the first lookup after each change. Neither selector changed in this release. These first lookups are too variable to establish a change in performance.

| Host | First | Following | Following p95 | After change |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 5.4359 → 6.2873 | 0.0009 → 0.0010 | 0.0011 → 0.0012 | 4.7366 → 4.9900 |
| Windows ARM64 | 4.9147 → 5.0964 | 0.0011 → 0.0010 | 0.0016 → 0.0013 | 4.3471 → 4.3620 |
| macOS 15 arm64 | 15.7759 → 17.2898 | 14.6891 → 14.5547 | 19.2733 → 21.7185 | 15.4802 → 18.6095 |
| macOS 26 arm64 | 16.2282 → 15.6942 | 14.3215 → 14.0355 | 16.1585 → 16.1830 | 14.8313 → 15.5304 |

## Large raster and animation checks

The [large raster test](../tests/large_raster_tests.cpp) streams generated 24-bit BMP input. The table shows a single 256 px thumbnail request per size and version in ms. Maximum read size did not increase and stayed at or below 510,000 bytes. The same suite verifies full-size crops, an overview and viewport access. These single timings indicate scale and can vary substantially.

| Host | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 51.55 → 54.13 | 66.12 → 66.37 | 101.62 → 101.10 | 203.14 → 202.16 |
| Windows ARM64 | 62.59 → 64.93 | 79.39 → 80.26 | 113.64 → 114.15 | 227.41 → 227.25 |
| macOS 15 arm64 | 33.95 → 34.27 | 56.49 → 43.29 | 73.81 → 68.71 | 161.05 → 140.52 |
| macOS 26 arm64 | 73.69 → 78.33 | 92.20 → 61.68 | 102.63 → 86.24 | 229.58 → 238.44 |

The [frame test](../tests/stage28_render.cpp) times in-memory rendering. Each value in ms is the average of the two per-run medians. Pixel fingerprints matched in every rendering, focus and colour probe. This measures rendering cost separately from playback pacing.

| Host | GIF | APNG | WebP | SVG motion | Lottie motion |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.267 → 0.267 | 0.132 → 0.131 | 0.336 → 0.331 | 0.868 → 0.890 | 0.277 → 0.276 |
| Windows ARM64 | 0.361 → 0.361 | 0.156 → 0.122 | 0.435 → 0.440 | 0.964 → 0.958 | 0.062 → 0.061 |
| macOS 15 arm64 | 0.325 → 0.581 | 0.160 → 0.142 | 0.806 → 0.348 | 0.963 → 0.599 | 0.105 → 0.099 |
| macOS 26 arm64 | 0.332 → 0.337 | 0.081 → 0.197 | 0.318 → 0.346 | 0.542 → 0.584 | 0.144 → 0.119 |

In the [Apple surface test](../tests/stage34_apple.cpp), the animation player advances through 12 GIF frames. The test retains the first 12 surfaces across 16 further loops, releases the player and verifies all retained pixels. Values are the median of four per-run medians and of four per-run maxima, in ms per loop.

| Host | Median | Maximum |
| --- | ---: | ---: |
| macOS 15 arm64 | 0.299 → 0.319 | 0.758 → 1.515 |
| macOS 26 arm64 | 0.307 → 0.312 | 1.066 → 1.336 |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The HEIC and AVIF thumbnail cases are 12 MP and 4 MP respectively, both 8-bit. JPEG XL is 12 MP lossy. The labels correspond to CPV-2 inputs 4, 7, 9 and 11. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | PNG 96 px | 39.23 → 47.99 (+22.3%) | 0.52 → 0.52 (-1.7%) | 1.13 → 0.89 (-20.7%) | 0.11 → 0.28 |
| macOS 15 arm64 | PNG 128 px | 45.02 → 55.19 (+22.6%) | 0.78 → 0.28 (-64.4%) | 0.97 → 0.43 (-55.1%) | 0.38 → 0.03 |
| macOS 15 arm64 | PNG 256 px | 43.59 → 43.97 (+0.9%) | 0.59 → 0.48 (-19.0%) | 0.92 → 0.92 (+0.5%) | 0.26 → 0.23 |
| macOS 15 arm64 | PNG 512 px | 50.74 → 46.45 (-8.4%) | 0.79 → 0.45 (-42.9%) | 1.25 → 0.66 (-47.0%) | 0.29 → 0.27 |
| macOS 15 arm64 | PNG 1024 px | 47.29 → 51.82 (+9.6%) | 1.05 → 0.68 (-35.4%) | 1.55 → 0.88 (-43.0%) | 0.25 → 0.14 |
| macOS 15 arm64 | HEIC 96 px | 78.52 → 71.40 (-9.1%) | 0.0215 → 0.0146 (-32.026%) | 0.1396 → 0.0658 (-52.876%) | 0.01 → 0.00 |
| macOS 15 arm64 | HEIC 128 px | 74.60 → 72.26 (-3.1%) | 0.0154 → 0.0153 (-0.340%) | 0.0776 → 0.0744 (-4.042%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 256 px | 75.51 → 71.60 (-5.2%) | 0.0173 → 0.0179 (+3.549%) | 0.0859 → 0.0806 (-6.210%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 512 px | 69.46 → 80.78 (+16.3%) | 0.0289 → 0.0290 (+0.361%) | 0.13 → 0.13 (+2.5%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 1024 px | 73.76 → 74.86 (+1.5%) | 0.22 → 0.23 (+5.8%) | 0.44 → 0.33 (-24.1%) | 0.06 → 0.04 |
| macOS 15 arm64 | AVIF 96 px | 96.04 → 100.81 (+5.0%) | 0.0250 → 0.0221 (-11.311%) | 0.0907 → 0.0878 (-3.136%) | 0.01 → 0.01 |
| macOS 15 arm64 | AVIF 128 px | 88.14 → 100.82 (+14.4%) | 0.0169 → 0.0272 (+61.136%) | 0.0798 → 0.0937 (+17.313%) | 0.00 → 0.02 |
| macOS 15 arm64 | AVIF 256 px | 96.69 → 100.37 (+3.8%) | 0.0291 → 0.0225 (-22.695%) | 0.1344 → 0.0915 (-31.922%) | 0.01 → 0.00 |
| macOS 15 arm64 | AVIF 512 px | 92.04 → 98.63 (+7.2%) | 0.0403 → 0.0512 (+27.135%) | 0.20 → 0.19 (-4.3%) | 0.01 → 0.02 |
| macOS 15 arm64 | AVIF 1024 px | 93.13 → 112.20 (+20.5%) | 0.37 → 0.44 (+19.2%) | 0.46 → 0.55 (+20.4%) | 0.09 → 0.16 |
| macOS 15 arm64 | JPEG XL 96 px | 25.36 → 24.95 (-1.6%) | 0.0386 → 0.0420 (+8.799%) | 0.1232 → 0.0961 (-21.981%) | 0.01 → 0.00 |
| macOS 15 arm64 | JPEG XL 128 px | 26.13 → 24.97 (-4.5%) | 0.0585 → 0.0599 (+2.458%) | 0.20 → 0.12 (-40.5%) | 0.03 → 0.03 |
| macOS 15 arm64 | JPEG XL 256 px | 26.26 → 25.28 (-3.7%) | 0.0379 → 0.0792 (+109.045%) | 0.14 → 0.16 (+12.9%) | 0.00 → 0.04 |
| macOS 15 arm64 | JPEG XL 512 px | 26.58 → 28.12 (+5.8%) | 0.0754 → 0.0635 (-15.739%) | 0.24 → 0.55 (+129.3%) | 0.04 → 0.01 |
| macOS 15 arm64 | JPEG XL 1024 px | 27.12 → 28.43 (+4.8%) | 0.29 → 0.36 (+25.4%) | 0.40 → 1.25 (+216.1%) | 0.04 → 0.12 |
| macOS 26 arm64 | PNG 96 px | 33.40 → 32.41 (-3.0%) | 0.28 → 0.28 (+1.7%) | 0.69 → 0.46 (-32.4%) | 0.02 → 0.04 |
| macOS 26 arm64 | PNG 128 px | 33.38 → 33.95 (+1.7%) | 0.27 → 0.27 (+1.3%) | 0.63 → 0.48 (-23.4%) | 0.06 → 0.04 |
| macOS 26 arm64 | PNG 256 px | 33.18 → 31.89 (-3.9%) | 0.26 → 0.25 (-3.6%) | 0.69 → 0.44 (-36.5%) | 0.01 → 0.05 |
| macOS 26 arm64 | PNG 512 px | 34.55 → 32.63 (-5.6%) | 0.34 → 0.31 (-9.1%) | 0.67 → 0.49 (-27.3%) | 0.12 → 0.05 |
| macOS 26 arm64 | PNG 1024 px | 34.33 → 35.42 (+3.2%) | 0.41 → 0.44 (+7.2%) | 0.84 → 0.79 (-5.7%) | 0.07 → 0.09 |
| macOS 26 arm64 | HEIC 96 px | 53.53 → 53.20 (-0.6%) | 0.0171 → 0.0175 (+2.315%) | 0.1122 → 0.0916 (-18.377%) | 0.00 → 0.00 |
| macOS 26 arm64 | HEIC 128 px | 52.75 → 54.64 (+3.6%) | 0.0158 → 0.0223 (+41.774%) | 0.0740 → 0.0977 (+31.996%) | 0.00 → 0.01 |
| macOS 26 arm64 | HEIC 256 px | 57.46 → 57.82 (+0.6%) | 0.0173 → 0.0182 (+5.182%) | 0.0957 → 0.0961 (+0.436%) | 0.00 → 0.00 |
| macOS 26 arm64 | HEIC 512 px | 56.91 → 59.60 (+4.7%) | 0.0316 → 0.0469 (+48.352%) | 0.19 → 0.23 (+22.5%) | 0.00 → 0.02 |
| macOS 26 arm64 | HEIC 1024 px | 54.63 → 62.44 (+14.3%) | 0.0902 → 0.0895 (-0.785%) | 0.20 → 0.16 (-16.5%) | 0.02 → 0.01 |
| macOS 26 arm64 | AVIF 96 px | 85.78 → 84.82 (-1.1%) | 0.0182 → 0.0207 (+13.303%) | 0.1003 → 0.0961 (-4.156%) | 0.00 → 0.00 |
| macOS 26 arm64 | AVIF 128 px | 82.09 → 83.16 (+1.3%) | 0.0196 → 0.0206 (+4.883%) | 0.1046 → 0.0942 (-9.940%) | 0.00 → 0.00 |
| macOS 26 arm64 | AVIF 256 px | 84.52 → 81.70 (-3.3%) | 0.0236 → 0.0246 (+4.231%) | 0.0935 → 0.0946 (+1.259%) | 0.00 → 0.00 |
| macOS 26 arm64 | AVIF 512 px | 90.21 → 85.53 (-5.2%) | 0.0657 → 0.0404 (-38.525%) | 0.15 → 0.12 (-19.7%) | 0.04 → 0.00 |
| macOS 26 arm64 | AVIF 1024 px | 89.67 → 87.34 (-2.6%) | 0.13 → 0.14 (+5.4%) | 0.50 → 0.58 (+14.9%) | 0.02 → 0.05 |
| macOS 26 arm64 | JPEG XL 96 px | 24.52 → 18.09 (-26.2%) | 0.0595 → 0.0444 (-25.441%) | 0.17 → 0.12 (-28.9%) | 0.04 → 0.00 |
| macOS 26 arm64 | JPEG XL 128 px | 20.54 → 21.34 (+3.9%) | 0.0409 → 0.0617 (+51.006%) | 0.14 → 0.15 (+6.3%) | 0.01 → 0.03 |
| macOS 26 arm64 | JPEG XL 256 px | 23.79 → 20.05 (-15.7%) | 0.0699 → 0.0439 (-37.224%) | 0.19 → 0.14 (-25.7%) | 0.03 → 0.00 |
| macOS 26 arm64 | JPEG XL 512 px | 18.38 → 20.76 (+12.9%) | 0.0808 → 0.0642 (-20.552%) | 0.27 → 0.24 (-10.4%) | 0.04 → 0.01 |
| macOS 26 arm64 | JPEG XL 1024 px | 18.15 → 23.13 (+27.4%) | 0.12 → 0.16 (+27.6%) | 0.42 → 0.49 (+14.4%) | 0.03 → 0.06 |

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. Throughput is in GPix/s. Both versions report the recorded rate directly in this unit. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 50.59 → 50.36 (-0.5%) | 54.62 → 51.03 (-6.6%) | 0.46 → 0.14 | 0.237221 → 0.238306 (+0.5%) |
| JPEG 24 MP progressive | 195.92 → 193.63 (-1.2%) | 214.60 → 199.73 (-6.9%) | 2.70 → 0.16 | 0.122521 → 0.123948 (+1.2%) |
| JPEG 48 MP baseline | 116.13 → 115.97 (-0.1%) | 125.34 → 119.00 (-5.1%) | 0.60 → 0.03 | 0.413352 → 0.413909 (+0.1%) |
| PNG 4 MP RGB | 9.78 → 9.67 (-1.1%) | 10.29 → 9.76 (-5.2%) | 0.05 → 0.02 | 0.409086 → 0.413524 (+1.1%) |
| PNG 12 MP RGBA | 51.98 → 52.72 (+1.4%) | 52.31 → 57.21 (+9.4%) | 0.18 → 0.40 | 0.230880 → 0.227638 (-1.4%) |
| WebP 4 MP lossless | 2.72 → 2.71 (-0.3%) | 2.74 → 2.75 (+0.4%) | 0.02 → 0.01 | 1.470842 → 1.475376 (+0.3%) |
| WebP 12 MP lossy | 111.72 → 111.51 (-0.2%) | 114.41 → 114.98 (+0.5%) | 0.10 → 0.24 | 0.107415 → 0.107611 (+0.2%) |
| HEIC 12 MP 8-bit | 97.34 → 89.76 (-7.8%) | 101.39 → 90.23 (-11.0%) | 9.34 → 0.94 | 0.124428 → 0.133712 (+7.5%) |
| HEIC 48 MP 10-bit | 422.78 → 389.03 (-8.0%) | 428.73 → 411.51 (-4.0%) | 40.02 → 1.13 | 0.114562 → 0.123386 (+7.7%) |
| AVIF 4 MP 8-bit | 147.90 → 145.94 (-1.3%) | 151.70 → 149.37 (-1.5%) | 0.26 → 0.25 | 0.027045 → 0.027408 (+1.3%) |
| AVIF 12 MP 10-bit | 314.66 → 310.25 (-1.4%) | 349.89 → 318.14 (-9.1%) | 0.74 → 8.77 | 0.038137 → 0.038709 (+1.5%) |
| JPEG XL 12 MP lossy | 28.07 → 27.80 (-1.0%) | 30.47 → 28.10 (-7.8%) | 0.06 → 0.05 | 0.427497 → 0.431603 (+1.0%) |
| JPEG XL 24 MP lossless | 67.24 → 65.23 (-3.0%) | 73.66 → 71.46 (-3.0%) | 2.15 → 1.17 | 0.357323 → 0.368050 (+3.0%) |
| BMP 12 MP | 7.79 → 7.81 (+0.3%) | 8.21 → 8.29 (+1.0%) | 0.00 → 0.04 | 1.541189 → 1.536027 (-0.3%) |
| BMP 48 MP | 30.25 → 30.35 (+0.3%) | 30.39 → 31.95 (+5.1%) | 0.04 → 0.01 | 1.586695 → 1.581317 (-0.3%) |
| JPEG 256 px | 16.99 → 16.93 (-0.4%) | 17.09 → 16.98 (-0.6%) | 0.09 → 0.02 | 0.002893 → 0.002904 (+0.4%) |
| PNG 256 px | 40.70 → 41.21 (+1.3%) | 42.08 → 41.69 (-0.9%) | 0.06 → 0.12 | 0.001208 → 0.001193 (-1.2%) |
| WebP 256 px | 115.72 → 116.38 (+0.6%) | 127.84 → 124.88 (-2.3%) | 0.06 → 0.68 | 0.000425 → 0.000422 (-0.6%) |
| HEIC 256 px | 99.70 → 93.81 (-5.9%) | 102.77 → 99.73 (-3.0%) | 6.62 → 0.49 | 0.000495 → 0.000524 (+5.8%) |
| AVIF 256 px | 149.39 → 147.75 (-1.1%) | 149.99 → 153.09 (+2.1%) | 0.35 → 0.60 | 0.000439 → 0.000444 (+1.1%) |
| JPEG XL 256 px | 31.61 → 31.35 (-0.8%) | 31.89 → 34.59 (+8.5%) | 0.03 → 0.07 | 0.001555 → 0.001568 (+0.8%) |
| GIF 256 px | 1.42 → 1.40 (-1.2%) | 1.43 → 1.43 (-0.2%) | 0.04 → 0.03 | 0.034630 → 0.035034 (+1.2%) |
| Animated WebP 256 px | 7.62 → 6.86 (-10.1%) | 7.74 → 6.89 (-10.9%) | 0.61 → 0.05 | 0.004868 → 0.005378 (+10.5%) |
| APNG 256 px | 7.04 → 7.08 (+0.5%) | 7.28 → 7.16 (-1.7%) | 0.03 → 0.06 | 0.005234 → 0.005210 (-0.5%) |
| BMP 256 px | 4.98 → 5.02 (+0.9%) | 5.08 → 5.18 (+2.0%) | 0.07 → 0.07 | 0.009879 → 0.009795 (-0.8%) |
| GIF 800 x 600 | 1.72 → 1.62 (-6.1%) | 1.81 → 1.82 (+0.6%) | 0.17 → 0.17 | 3.374213 → 3.595184 (+6.5%) |
| Animated WebP 1080p | 7.85 → 7.87 (+0.3%) | 7.89 → 7.92 (+0.3%) | 0.07 → 0.04 | 3.171465 → 3.161226 (-0.3%) |
| APNG 1080p | 21.07 → 20.95 (-0.6%) | 21.29 → 25.64 (+20.4%) | 0.08 → 0.09 | 1.181158 → 1.188013 (+0.6%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 57.33 → 57.33 (+0.0%) | 57.41 → 57.67 (+0.4%) | 0.20 → 0.01 | 0.209314 → 0.209308 (-0.0%) |
| JPEG 24 MP progressive | 153.15 → 152.47 (-0.4%) | 155.98 → 152.97 (-1.9%) | 0.56 → 0.11 | 0.156709 → 0.157411 (+0.4%) |
| JPEG 48 MP baseline | 81.96 → 81.41 (-0.7%) | 84.67 → 82.71 (-2.3%) | 0.29 → 0.57 | 0.585660 → 0.589661 (+0.7%) |
| PNG 4 MP RGB | 7.52 → 7.42 (-1.3%) | 7.87 → 7.98 (+1.5%) | 0.25 → 0.12 | 0.532629 → 0.539257 (+1.2%) |
| PNG 12 MP RGBA | 49.00 → 48.63 (-0.7%) | 50.34 → 49.70 (-1.3%) | 0.01 → 0.11 | 0.244891 → 0.246743 (+0.8%) |
| WebP 4 MP lossless | 1.84 → 1.72 (-6.5%) | 2.01 → 1.73 (-13.9%) | 0.05 → 0.01 | 2.175822 → 2.325712 (+6.9%) |
| WebP 12 MP lossy | 81.71 → 81.83 (+0.1%) | 82.91 → 83.68 (+0.9%) | 0.04 → 0.04 | 0.146869 → 0.146652 (-0.1%) |
| HEIC 12 MP 8-bit | 96.19 → 96.60 (+0.4%) | 97.69 → 97.25 (-0.5%) | 0.13 → 0.08 | 0.124757 → 0.124220 (-0.4%) |
| HEIC 48 MP 10-bit | 400.89 → 400.73 (-0.0%) | 404.72 → 401.55 (-0.8%) | 0.09 → 0.02 | 0.119733 → 0.119781 (+0.0%) |
| AVIF 4 MP 8-bit | 147.34 → 146.63 (-0.5%) | 147.90 → 146.84 (-0.7%) | 0.55 → 0.01 | 0.027148 → 0.027280 (+0.5%) |
| AVIF 12 MP 10-bit | 282.14 → 279.96 (-0.8%) | 284.67 → 282.83 (-0.6%) | 0.47 → 0.08 | 0.042533 → 0.042864 (+0.8%) |
| JPEG XL 12 MP lossy | 22.17 → 22.09 (-0.4%) | 22.63 → 22.43 (-0.9%) | 0.14 → 0.00 | 0.541272 → 0.543339 (+0.4%) |
| JPEG XL 24 MP lossless | 33.11 → 32.70 (-1.2%) | 33.85 → 34.45 (+1.8%) | 1.47 → 0.92 | 0.726395 → 0.734530 (+1.1%) |
| BMP 12 MP | 5.76 → 5.73 (-0.5%) | 6.42 → 5.84 (-9.1%) | 0.13 → 0.02 | 2.084939 → 2.095240 (+0.5%) |
| BMP 48 MP | 23.22 → 22.70 (-2.2%) | 23.89 → 23.93 (+0.2%) | 0.37 → 0.28 | 2.067581 → 2.114497 (+2.3%) |
| JPEG 256 px | 18.98 → 19.09 (+0.6%) | 19.03 → 19.17 (+0.7%) | 0.02 → 0.03 | 0.002590 → 0.002575 (-0.6%) |
| PNG 256 px | 62.98 → 63.62 (+1.0%) | 63.49 → 63.97 (+0.8%) | 0.48 → 0.38 | 0.000780 → 0.000773 (-1.0%) |
| WebP 256 px | 84.91 → 84.95 (+0.0%) | 85.43 → 85.42 (-0.0%) | 0.01 → 0.22 | 0.000579 → 0.000579 (-0.0%) |
| HEIC 256 px | 104.53 → 104.35 (-0.2%) | 106.30 → 105.51 (-0.7%) | 1.08 → 0.13 | 0.000470 → 0.000471 (+0.2%) |
| AVIF 256 px | 152.95 → 151.84 (-0.7%) | 153.04 → 152.62 (-0.3%) | 1.00 → 0.66 | 0.000428 → 0.000432 (+0.7%) |
| JPEG XL 256 px | 24.60 → 24.64 (+0.2%) | 25.06 → 25.09 (+0.1%) | 0.08 → 0.01 | 0.001998 → 0.001995 (-0.2%) |
| GIF 256 px | 0.97 → 0.96 (-1.0%) | 1.04 → 0.98 (-5.7%) | 0.01 → 0.00 | 0.050473 → 0.050991 (+1.0%) |
| Animated WebP 256 px | 5.37 → 5.48 (+2.0%) | 5.52 → 5.55 (+0.6%) | 0.14 → 0.02 | 0.006869 → 0.006727 (-2.1%) |
| APNG 256 px | 8.99 → 8.97 (-0.2%) | 9.30 → 9.33 (+0.3%) | 0.01 → 0.02 | 0.004100 → 0.004108 (+0.2%) |
| BMP 256 px | 5.19 → 5.35 (+3.0%) | 5.40 → 5.40 (-0.1%) | 0.26 → 0.09 | 0.009490 → 0.009193 (-3.1%) |
| GIF 800 x 600 | 1.29 → 1.41 (+9.3%) | 1.44 → 1.65 (+14.7%) | 0.05 → 0.05 | 4.459790 → 4.080331 (-8.5%) |
| Animated WebP 1080p | 5.14 → 5.08 (-1.2%) | 5.36 → 5.46 (+1.9%) | 0.08 → 0.05 | 4.840886 → 4.899797 (+1.2%) |
| APNG 1080p | 24.17 → 24.24 (+0.3%) | 27.60 → 25.71 (-6.9%) | 0.01 → 0.07 | 1.029429 → 1.026454 (-0.3%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 46.73 → 39.69 (-15.1%) | 52.23 → 45.10 (-13.6%) | 14.64 → 6.27 | 0.285486 → 0.311417 (+9.1%) |
| JPEG 24 MP progressive | 138.94 → 153.72 (+10.6%) | 157.96 → 162.10 (+2.6%) | 12.88 → 14.00 | 0.174254 → 0.157389 (-9.7%) |
| JPEG 48 MP baseline | 72.32 → 78.52 (+8.6%) | 84.37 → 119.13 (+41.2%) | 19.98 → 9.51 | 0.718599 → 0.619653 (-13.8%) |
| PNG 4 MP RGB | 4.96 → 5.46 (+10.0%) | 5.25 → 8.29 (+58.0%) | 0.87 → 0.84 | 0.829807 → 0.748609 (-9.8%) |
| PNG 12 MP RGBA | 36.85 → 41.20 (+11.8%) | 38.52 → 48.94 (+27.0%) | 3.67 → 7.04 | 0.328932 → 0.299013 (-9.1%) |
| WebP 4 MP lossless | 1.47 → 1.89 (+28.5%) | 1.80 → 2.64 (+46.7%) | 0.38 → 0.35 | 2.923375 → 2.189570 (-25.1%) |
| WebP 12 MP lossy | 77.83 → 84.09 (+8.0%) | 85.05 → 88.18 (+3.7%) | 6.33 → 5.59 | 0.155196 → 0.143345 (-7.6%) |
| HEIC 12 MP 8-bit | 76.64 → 79.33 (+3.5%) | 86.08 → 89.19 (+3.6%) | 13.14 → 7.76 | 0.160856 → 0.152833 (-5.0%) |
| HEIC 48 MP 10-bit | 332.79 → 335.57 (+0.8%) | 370.45 → 376.04 (+1.5%) | 26.91 → 26.76 | 0.145160 → 0.143953 (-0.8%) |
| AVIF 4 MP 8-bit | 95.88 → 91.70 (-4.4%) | 101.87 → 101.46 (-0.4%) | 9.16 → 11.00 | 0.042101 → 0.044211 (+5.0%) |
| AVIF 12 MP 10-bit | 199.36 → 211.51 (+6.1%) | 220.18 → 236.67 (+7.5%) | 16.55 → 15.46 | 0.060624 → 0.057064 (-5.9%) |
| JPEG XL 12 MP lossy | 21.37 → 21.18 (-0.9%) | 23.57 → 23.18 (-1.7%) | 0.92 → 1.64 | 0.562551 → 0.569943 (+1.3%) |
| JPEG XL 24 MP lossless | 27.63 → 26.83 (-2.9%) | 34.84 → 30.09 (-13.7%) | 1.91 → 2.64 | 0.872991 → 0.902410 (+3.4%) |
| BMP 12 MP | 6.23 → 5.73 (-7.9%) | 8.30 → 6.62 (-20.2%) | 0.97 → 0.26 | 1.980229 → 2.096689 (+5.9%) |
| BMP 48 MP | 25.14 → 24.80 (-1.4%) | 47.25 → 43.79 (-7.3%) | 4.31 → 2.66 | 1.976184 → 1.957361 (-1.0%) |
| JPEG 256 px | 17.35 → 16.86 (-2.8%) | 20.36 → 17.95 (-11.8%) | 2.25 → 0.84 | 0.002877 → 0.002921 (+1.6%) |
| PNG 256 px | 34.23 → 34.67 (+1.3%) | 43.43 → 41.82 (-3.7%) | 2.95 → 2.77 | 0.001446 → 0.001427 (-1.3%) |
| WebP 256 px | 86.60 → 82.25 (-5.0%) | 97.33 → 86.84 (-10.8%) | 10.46 → 5.46 | 0.000576 → 0.000600 (+4.2%) |
| HEIC 256 px | 80.09 → 77.02 (-3.8%) | 89.06 → 82.59 (-7.3%) | 10.42 → 8.35 | 0.000624 → 0.000646 (+3.5%) |
| AVIF 256 px | 90.99 → 96.12 (+5.6%) | 108.32 → 100.73 (-7.0%) | 9.72 → 8.60 | 0.000729 → 0.000687 (-5.7%) |
| JPEG XL 256 px | 26.30 → 27.26 (+3.7%) | 34.69 → 37.36 (+7.7%) | 7.96 → 0.54 | 0.002025 → 0.001803 (-11.0%) |
| GIF 256 px | 1.00 → 0.78 (-21.6%) | 1.30 → 0.98 (-24.2%) | 0.37 → 0.15 | 0.062301 → 0.065689 (+5.4%) |
| Animated WebP 256 px | 3.53 → 3.56 (+1.0%) | 4.71 → 4.90 (+4.0%) | 0.85 → 0.46 | 0.011179 → 0.010522 (-5.9%) |
| APNG 256 px | 6.15 → 5.74 (-6.6%) | 7.88 → 6.68 (-15.2%) | 1.75 → 0.63 | 0.006438 → 0.006496 (+0.9%) |
| BMP 256 px | 5.04 → 4.32 (-14.2%) | 5.83 → 4.55 (-22.0%) | 1.88 → 0.80 | 0.011204 → 0.011847 (+5.7%) |
| GIF 800 x 600 | 1.34 → 1.16 (-13.8%) | 1.57 → 1.33 (-14.9%) | 0.49 → 0.03 | 4.847087 → 4.987748 (+2.9%) |
| Animated WebP 1080p | 9.32 → 9.34 (+0.2%) | 13.01 → 11.89 (-8.6%) | 2.76 → 1.16 | 2.879211 → 2.703940 (-6.1%) |
| APNG 1080p | 27.04 → 22.86 (-15.5%) | 32.78 → 26.09 (-20.4%) | 8.35 → 2.56 | 1.008816 → 1.100717 (+9.1%) |

### macOS 26 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 46.09 → 40.35 (-12.5%) | 52.83 → 48.37 (-8.5%) | 1.61 → 7.50 | 0.260657 → 0.307738 (+18.1%) |
| JPEG 24 MP progressive | 129.16 → 128.64 (-0.4%) | 147.71 → 143.37 (-2.9%) | 3.78 → 11.37 | 0.185974 → 0.188032 (+1.1%) |
| JPEG 48 MP baseline | 60.27 → 60.22 (-0.1%) | 72.14 → 68.23 (-5.4%) | 5.69 → 3.36 | 0.803634 → 0.799518 (-0.5%) |
| PNG 4 MP RGB | 4.72 → 6.05 (+28.2%) | 4.90 → 8.12 (+65.8%) | 0.48 → 1.03 | 0.857107 → 0.681145 (-20.5%) |
| PNG 12 MP RGBA | 35.17 → 40.42 (+14.9%) | 41.95 → 49.48 (+18.0%) | 4.24 → 3.65 | 0.346307 → 0.299102 (-13.6%) |
| WebP 4 MP lossless | 0.54 → 0.65 (+20.0%) | 1.01 → 0.87 (-14.3%) | 0.16 → 0.39 | 8.078357 → 8.126988 (+0.6%) |
| WebP 12 MP lossy | 69.99 → 76.16 (+8.8%) | 73.11 → 107.05 (+46.4%) | 6.01 → 8.51 | 0.172729 → 0.159428 (-7.7%) |
| HEIC 12 MP 8-bit | 58.57 → 61.15 (+4.4%) | 80.28 → 72.11 (-10.2%) | 8.36 → 7.15 | 0.209245 → 0.198849 (-5.0%) |
| HEIC 48 MP 10-bit | 247.97 → 248.19 (+0.1%) | 261.57 → 276.50 (+5.7%) | 27.94 → 24.01 | 0.196001 → 0.195189 (-0.4%) |
| AVIF 4 MP 8-bit | 88.13 → 87.89 (-0.3%) | 94.40 → 97.74 (+3.5%) | 16.91 → 9.56 | 0.046868 → 0.046057 (-1.7%) |
| AVIF 12 MP 10-bit | 169.29 → 169.64 (+0.2%) | 184.03 → 209.12 (+13.6%) | 17.00 → 29.17 | 0.071563 → 0.072543 (+1.4%) |
| JPEG XL 12 MP lossy | 16.95 → 13.75 (-18.8%) | 21.29 → 17.90 (-15.9%) | 1.33 → 0.45 | 0.712441 → 0.873384 (+22.6%) |
| JPEG XL 24 MP lossless | 18.62 → 19.13 (+2.7%) | 26.77 → 22.30 (-16.7%) | 2.03 → 1.87 | 1.303601 → 1.266181 (-2.9%) |
| BMP 12 MP | 3.16 → 3.18 (+0.7%) | 3.35 → 3.75 (+11.8%) | 0.35 → 0.41 | 3.846079 → 3.834076 (-0.3%) |
| BMP 48 MP | 12.89 → 11.47 (-11.0%) | 15.26 → 14.95 (-2.0%) | 1.25 → 1.55 | 3.759311 → 4.264174 (+13.4%) |
| JPEG 256 px | 19.43 → 18.67 (-3.9%) | 23.25 → 21.05 (-9.5%) | 2.03 → 1.62 | 0.002558 → 0.002652 (+3.7%) |
| PNG 256 px | 34.93 → 37.56 (+7.5%) | 40.81 → 45.00 (+10.3%) | 2.78 → 4.79 | 0.001416 → 0.001328 (-6.2%) |
| WebP 256 px | 74.88 → 71.17 (-5.0%) | 85.42 → 83.39 (-2.4%) | 2.89 → 6.40 | 0.000657 → 0.000696 (+5.9%) |
| HEIC 256 px | 61.14 → 57.54 (-5.9%) | 74.08 → 65.28 (-11.9%) | 12.61 → 7.22 | 0.000834 → 0.000867 (+4.0%) |
| AVIF 256 px | 90.63 → 83.94 (-7.4%) | 105.71 → 95.31 (-9.8%) | 16.71 → 2.68 | 0.000746 → 0.000782 (+4.7%) |
| JPEG XL 256 px | 18.31 → 17.32 (-5.4%) | 21.08 → 19.13 (-9.2%) | 2.98 → 2.68 | 0.002757 → 0.002898 (+5.1%) |
| GIF 256 px | 0.35 → 0.24 (-30.0%) | 0.38 → 0.28 (-26.8%) | 0.07 → 0.07 | 0.147284 → 0.217919 (+48.0%) |
| Animated WebP 256 px | 1.75 → 1.48 (-15.4%) | 1.90 → 1.77 (-7.0%) | 0.43 → 0.14 | 0.022336 → 0.025131 (+12.5%) |
| APNG 256 px | 4.57 → 4.09 (-10.5%) | 5.66 → 4.30 (-23.9%) | 0.60 → 0.33 | 0.008199 → 0.009065 (+10.6%) |
| BMP 256 px | 4.29 → 3.07 (-28.3%) | 4.76 → 3.28 (-31.1%) | 0.90 → 0.28 | 0.012080 → 0.016122 (+33.5%) |
| GIF 800 x 600 | 0.99 → 0.83 (-16.4%) | 1.14 → 0.96 (-16.0%) | 0.19 → 0.11 | 6.076693 → 7.096598 (+16.8%) |
| Animated WebP 1080p | 4.29 → 3.99 (-7.0%) | 5.17 → 4.96 (-4.2%) | 0.99 → 0.87 | 6.094143 → 6.537803 (+7.3%) |
| APNG 1080p | 16.73 → 16.29 (-2.6%) | 21.63 → 25.08 (+15.9%) | 2.23 → 2.31 | 1.513999 → 1.558347 (+2.9%) |

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.6.1) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52709558400)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.6.0 and skipped the update from 1.6.1.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.6.1-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.1/ClassicPhotoViewer-1.6.1-Windows-ARM64-source.zip) | 1883290 | `168b882123887dc11f9ff5daa87b1e216c42ed107d519f94561a5afdba0decd8` |
| [ClassicPhotoViewer-1.6.1-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.1/ClassicPhotoViewer-1.6.1-Windows-x64-AMD64-source.zip) | 1886306 | `1b2acee7562cd3ac24b0ae02721d8277c03dfd977241b85ee6099a2c4c1e6d18` |
| [ClassicPhotoViewer-1.6.1-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.1/ClassicPhotoViewer-1.6.1-macOS-Apple-silicon-arm64-source.zip) | 1736070 | `6bea83029ff9cca4b211e2757a11440c90774b73981d2cb7116860a9a64f3528` |
| [ClassicPhotoViewer-1.6.1-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.1/ClassicPhotoViewer-1.6.1-macOS-Apple-silicon-arm64.pkg) | 6165745 | `43923f699ad0f7802db717b7084f5f9e3189b163db561d4cc99b60a99535bd2a` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.1/ClassicPhotoViewerSetup-arm64.exe) | 13308928 | `0981ca3f6754cb686893bf5f97d94ea63aa7bac3f1988161d08b4bbaca0863e0` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.1/ClassicPhotoViewerSetup.exe) | 14012416 | `6cebb9c598b5cbe75a72dd826f8d7d25cd8022fe3bb0f9c423c7799d3b9c05a9` |
