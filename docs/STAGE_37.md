# Stage 37 · Classic Photo Viewer UI 1.3.2

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.3.2) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage37-1.3.2) · [Roadmap](ROADMAP_AFTER_1.3.0.md)

The shared C++23 decoders run on Windows x64 (AMD64), Windows ARM64 and macOS Apple silicon (arm64). The build adds no codec dependency. The CPV-2 inputs, scoring and defaults are unchanged.

## Photo opening on macOS

* Ordinary photos skip the extra file status and size queries used to select a large TIFF or flat raster. The opened descriptor still verifies the file type and length. The Mac viewer requests an advisory read of up to 8 MiB when it is already going to read an entire file of at least 4 MiB. Its serial decode queue runs at user-initiated priority. Large independent row and tile batches can share the system worker pool within the existing concurrency budget. Shorter batches keep dedicated C++ helpers.
* Apple silicon processes eight pixels at a time for eligible 8, 10 and 12 bit SDR BT.601 and BT.709 rows with subsampled chroma. The NEON path retains the full interpolation weights. When a fixed-point result lies close enough to a rounding boundary for its last bit to be uncertain, the original integer formula recomputes that group. HDR and unsupported matrices keep their existing conversions.
* Back and forward navigation can reuse two recently decoded stills with a combined 64 MiB limit for input bytes and display pixels. Reuse requires matching path, display headroom and the complete file contents. A file replaced in place with an identical size and timestamp is covered by the native port test. The application rereads the file on every open.
* Opaque cached images share immutable storage with the display provider. Transparent surfaces keep straight alpha in the cache and premultiply a separate presentation copy. The cache excludes previews, partial images, document state, timelines, refinement sources and linear HDR buffers. Quick Look uses its own thumbnail path.

## Modern codec coverage

* HEIF sequences support a subset of 2N×2N inter coding. The decoder reads split, skip, merge, motion differences, reference direction and luma DC syntax. It interpolates luma at quarter-pixel and 4:2:0 chroma at eighth-pixel offsets with edge replication and high-precision intermediate samples. Updates read an immutable source plane. Repeated pictures retain their individual delays. A worker can prepare one upcoming image.
* AV1 can select ascending spatial outputs in a temporal unit, including show-existing references. The operating point, frame IDs, tile group layer IDs and sample dimensions remain checked. AVIF playback retains the decoder reference slots and a single pending presentation. A static monochrome auxiliary track can span the color timeline when its duration matches. Mask expansion uses its own depth. Small sequences can present the first image without compositing all later samples.
* JPEG XL animations scan the frame directory for timing, then decode on demand with replay from the beginning at a loop boundary. Encoded VarDCT XYB reference frames can supply filtered floating-point patch colors. Eligible integer modular patch blends accumulate in floating point. Extra plane destinations are allocated before independent groups run in parallel.
* For eligible stills the viewer can first present the initial VarDCT AC pass, then replace it with the complete decode. Direct image decoding, diagnostic checks and thumbnail generation retain separate paths. The progressive path requires an independent multi-pass XYB frame of 262,144 to 8,388,608 pixels, at most 32 MiB compressed, with no extra channels, patches, noise or splines.

## Focused checks and boundaries

The HEVC test data consists of synthetic planes encoded offline. The [pixel tests](../tests/stage37_tests.cpp) compare each channel with independently decoded YUV data. They also exercise JPEG XL patch references and verify that a two-pass still first displays a different raster and then reaches the exact full image. The [AVIF tests](../tests/thumbnail_avif_tests.cpp) exercise simultaneous spatial and temporal identifiers, a 225 ms static mask across two color samples and rejection of a 60 ms mask for the same timeline. Two additional 600×500 synthetic inputs with two and three AC passes each refined to the full raster byte for byte.

The HEVC inter implementation requires compatible short-term references to the same reconstructed source. It does not cover arbitrary multi-reference B frames, all partition shapes, nonzero temporal motion predictors, inter AC or chroma residuals, or all filter and weighting combinations. Multiple moving blocks require one active P reference. An unsupported sequence may fall back to its poster. AV1 still requires compatible scalable bitstreams and bounded references. Independently retimed multi-sample mattes remain unsupported. Complex nested JPEG XL references, some channel combinations and unsupported patch operations remain limited. A later frame can still fail after the first frame is visible. The exact CPV-2 and fixture checks below cover the tested inputs only.

## Performance summary

CPV-2 Standard with automatic scheduling and SIMD, in points. Higher is better. Each pair compares 1.3.1 with 1.3.2 on the same host. The table uses the arithmetic mean of every completed automatic run per version in this qualification. For Apple silicon it includes both test orders. The tables below show the two orders separately. Hosted CPUs are shared. Treat small changes and differences between test orders with caution.

| Platform | Runs per version | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2 | 13,368.2 → 13,563.8 (+1.5%) | 17,308.2 → 17,177.9 (-0.8%) | 58,257.2 → 58,335.9 (+0.1%) | 15,893.0 → 16,069.1 (+1.1%) |
| Windows ARM64 | 2 | 16,712.3 → 16,894.5 (+1.1%) | 21,329.4 → 21,348.7 (+0.1%) | 89,712.8 → 89,299.3 (-0.5%) | 20,258.6 → 20,427.7 (+0.8%) |
| macOS Apple silicon (arm64) | 4 | 17,834.1 → 18,161.1 (+1.8%) | 21,776.8 → 23,689.8 (+8.8%) | 67,885.1 → 74,577.1 (+9.9%) | 20,786.2 → 21,469.5 (+3.3%) |

On the virtual Apple M1 the photo score rose 4.6% in one test order and fell 0.5% in the other. Averaging the four per-version CPV-2 medians, HEIC 12 MP fell from 204.77 to 185.18 ms and HEIC 48 MP from 757.32 to 697.75 ms. JPEG XL 12 MP fell from 135.93 to 126.71 ms. Some inputs took longer, including AVIF 12 MP (684.10 to 703.28 ms), PNG 12 MP (66.96 to 69.93 ms) and lossless WebP 4 MP (4.43 to 4.73 ms). The separate short 256 px HEIC test on Mac slowed 8.8%. The Windows AMD64 thumbnail score and ARM64 animation score declined slightly. The Windows AMD64 median warmed launch rose from 62.56 to 64.26 ms, with the slowest of ten rising from 68.08 to 85.01 ms.

The [on-disk test](#opening-files-on-apple-silicon) measures a different operation. The viewer rereads the original file and can reuse the complete decoded image on repeat visits. Photos larger than the cache budget still need decoding. The time saved on repeat visits depends on image size, file contents and navigation order.

Across the 15 photo files, the mean total time for repeated opens fell 49.2%, from 2,730 to 1,386 ms. With an empty viewer cache, the median of the four run totals fell 3.3% from 2,873 to 2,778 ms. Their mean rose 2.5% from 2,819 to 2,890 ms. The first candidate run in this comparison took 3,412 ms. Every run is included. The HEIC 48 MP and AVIF 12 MP first opens took 6.3% and 5.6% less time on average. Several others took longer, particularly BMP and lossless JPEG XL. These results do not establish a consistent first-open speedup. The mean summed time for the 50 thumbnail cases fell 2.1%, from 3,528 to 3,455 ms.

## Opening files on Apple silicon

The 15 files contain the generated CPV-2 photo streams written to disk under extensionless names. The two orders each contribute two runs per version. Each run starts a separate process per input. The first open includes the file read and production Media constructor with an empty viewer cache. The filesystem cache stays enabled. Repeated opens can use the viewer cache. A repeat is the median of the next five opens. The test excludes executable launch, display conversion to Core Graphics and drawing. Full image dimensions and CRC32 agree on every open. Quick Look checks all output bytes independently.

Each input below shows the mean of four first opens and the mean of four repeat medians in milliseconds. The total is a sum across the 15 inputs. The total percentage compares the sums. Negative percentages mean less time.

| Input | First 1.3.1 | First 1.3.2 | Change | Repeat 1.3.1 | Repeat 1.3.2 | Change |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 58.642 | 60.162 | +2.592% | 50.062 | 0.435 | -99.131% |
| JPEG 24 MP progressive | 149.344 | 155.445 | +4.085% | 147.451 | 143.427 | -2.729% |
| JPEG 48 MP baseline | 107.452 | 104.575 | -2.677% | 106.208 | 103.394 | -2.650% |
| PNG 4 MP RGB | 11.809 | 16.229 | +37.427% | 5.167 | 0.058 | -98.886% |
| PNG 12 MP RGBA | 53.869 | 57.633 | +6.987% | 51.398 | 0.739 | -98.562% |
| WebP 4 MP lossless | 9.669 | 13.457 | +39.173% | 4.268 | 0.136 | -96.825% |
| WebP 12 MP lossy | 117.404 | 132.717 | +13.044% | 116.297 | 0.179 | -99.846% |
| HEIC 12 MP 8-bit | 181.762 | 197.273 | +8.534% | 180.096 | 0.069 | -99.962% |
| HEIC 48 MP 10-bit | 665.853 | 624.061 | -6.277% | 652.272 | 606.598 | -7.002% |
| AVIF 4 MP 8-bit | 180.897 | 186.605 | +3.155% | 176.560 | 0.072 | -99.959% |
| AVIF 12 MP 10-bit | 611.888 | 577.705 | -5.586% | 598.166 | 0.138 | -99.977% |
| JPEG XL 12 MP lossy | 115.201 | 117.368 | +1.881% | 107.125 | 0.109 | -99.898% |
| JPEG XL 24 MP lossless | 462.614 | 505.260 | +9.219% | 467.400 | 463.859 | -0.757% |
| BMP 12 MP | 21.350 | 48.610 | +127.681% | 13.816 | 13.446 | -2.676% |
| BMP 48 MP | 71.192 | 93.103 | +30.776% | 53.820 | 53.150 | -1.246% |
| **Total** | 2818.948 | 2890.203 | +2.528% | 2730.104 | 1385.807 | -49.240% |

The following table keeps the four runs separate. Runs 1 and 2 put the new version first in the four-process comparison for each file. Runs 3 and 4 put the old version first. Each cell is a sum over the 15 inputs in milliseconds. The median gives the middle of the four run totals. Relative variation is the population standard deviation divided by the mean.

| Operation | Version | Run 1 | Run 2 | Run 3 | Run 4 | Median | Relative variation |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| First | 1.3.1 | 2881.25 | 2865.56 | 2906.44 | 2622.55 | 2873.40 | 4.06% |
| First | 1.3.2 | 3412.04 | 2759.68 | 2796.68 | 2592.41 | 2778.18 | 10.76% |
| Repeat | 1.3.1 | 2841.16 | 2790.17 | 2702.75 | 2586.33 | 2746.46 | 3.54% |
| Repeat | 1.3.2 | 1437.82 | 1461.65 | 1355.60 | 1288.16 | 1396.71 | 4.96% |

## JPEG XL playback on the Linux AMD64 test host

The input below is a complete in-memory file. Time starts before the playback constructor and ends with the first displayable frame. A separate process visits one loop per file and verifies the combined frame-byte and delay fingerprint. The timing is the median of four launches per version, in reversed pairs, with process peak RSS from the complete loop. The host uses the release C++ modules with the previous JPEG XL translation units rebuilt from 1.3.1 for the comparison. The samples come from the public compatibility manifest. The process high-water mark includes the launcher, so equal low RSS readings near 13 MiB can conceal smaller differences. These Linux results do not measure AppKit or Windows presentation.

| Manifest line | Frames | First 1.3.1 ms | First 1.3.2 ms | Peak 1.3.1 MiB | Peak 1.3.2 MiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| 2114 | 48 | 282.04 | 23.72 | 13.12 | 13.12 |
| 2117 | 36 | 440.36 | 65.62 | 28.51 | 13.75 |
| 2121 | 60 | 3111.97 | 58.45 | 29.13 | 13.12 |
| 2166 | 16 | 45.94 | 7.80 | 13.12 | 13.12 |

## Release qualification

[Windows and portable revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/4f0baed1ff4b89e2d701662ae8b7914aeb12b81b0a551f4f5c46e8a4139d354b) · [Full suite](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51909424270) · [Mac scheduling revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/33332c36f87222f384233808a44ec4d220f23989d9181b8903f0e8e118f1e80c) · [Mac retest](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51912147959) · [Apple silicon final](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/9813ee611ec4e1b65af8aa35d783b29ede90bb8cc437f52859ed8bb36ef5ffff) · [Final Mac qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51914398774) · [Final Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51914398842)

The first candidate passed all five native suites. Its Mac CPV-2 animation score fell 13.2% across the two run orders. We restricted system pool scheduling to batches of at least 64 work items and adjusted the Mac read path. In the second run the Mac animation score changed by −0.3%, with a 5.6% decline in the photo score. Reopening files took 47.0% less time in total, but the 15 first opens took 0.9% longer. We added a vectorized color conversion for Apple silicon and reran the complete Mac suite. The table uses the Windows and Linux tests from the full run and the final Mac tests. Preprocessing the three affected production headers for non-Apple ARM64 and AMD64 showed identical code. Both Windows source kits were built again at the final revision. The Mac results below use the final candidate against 1.3.1 on its own runner.

The installer targets are Windows x64, Windows ARM64 and Apple silicon. Linux runs the portable regression suite on both CPU architectures. The last two columns show one synthetic 16,000 × 12,500 grayscale JPEG and a 1,027 × 513 corner region, timed separately in milliseconds. They measure a generated fixture in a test process, without disk I/O or window presentation.

| Platform | CTest passed | Failed | Skipped | Overview ms | Region ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 187 | 0 | 0 | 754.37 | 2.15 |
| Windows ARM64 | 187 | 0 | 0 | 1052.98 | 1.69 |
| macOS Apple silicon (arm64) | 183 | 0 | 0 | 577.56 | 1.61 |
| Linux AMD64 | 181 | 0 | 0 | 853.49 | 2.37 |
| Linux ARM64 | 181 | 0 | 0 | 847.97 | 1.78 |

The Windows checks exercise install and cleanup, update selection, viewer and diagnostic windows, report export, Explorer components and the benchmark UI. The Apple run checks the AppKit bundle, Quick Look extension, native architecture and package contents. The three platform source builds exclude development fixtures. The release gate checks the tag's production files, the architecture and embedded Windows payloads, and the six uploaded digests. The macOS app carries an ad hoc signature. The package is unsigned and has no Apple notarisation. The Windows installers are unsigned. Hosted checks cannot cover every physical monitor, local policy or shell cache.

### Compatibility replay

The [compatibility corpus](../tests/compatibility_corpus.jsonl) covered 2,736 entries (2,736 distinct SHA-256 digests, 35.71 GB). All expected classifications matched. Both display and thumbnail succeeded for 2,718 entries. These include 25 partial images, 5 base results and 2 posters. The animation pass checked 12,123 frame records. These are compatibility outcomes. Pixel equivalence was tested separately.

The 18 remaining rejections are unchanged from 1.3.1. Five HEICs hit a container range, box size, item information, location or HEVC coefficient check. Nine JPEG XL files hit directory, prefix, split, brand, reference or size limits. Three GIFs and one APNG were rejected by their stream parsers. Some are negative fixtures. This is not an estimate of the share of valid photos that fail in everyday use.

| Group | Files | Image | Thumbnail | Partial | Base | Poster | Frames |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| animated-gif | 135 | 135 | 135 | 0 | 0 | 0 | 6125 |
| animated-webp | 108 | 108 | 108 | 0 | 0 | 0 | 5998 |
| apng | 100 | 99 | 99 | 18 | 0 | 2 | 0 |
| arw | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| avif | 100 | 100 | 100 | 0 | 1 | 0 | 0 |
| bigtiff | 120 | 120 | 120 | 0 | 0 | 0 | 0 |
| bmp | 100 | 100 | 100 | 5 | 0 | 0 | 0 |
| cr2 | 104 | 104 | 104 | 0 | 0 | 0 | 0 |
| cr3 | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| dng | 104 | 104 | 104 | 0 | 0 | 0 | 0 |
| gif | 100 | 97 | 97 | 0 | 0 | 0 | 0 |
| heic | 187 | 182 | 182 | 0 | 4 | 0 | 0 |
| jpg | 200 | 200 | 200 | 1 | 0 | 0 | 0 |
| jxl | 100 | 91 | 91 | 0 | 0 | 0 | 0 |
| nef | 104 | 104 | 104 | 0 | 0 | 0 | 0 |
| nrw | 174 | 174 | 174 | 0 | 0 | 0 | 0 |
| orf | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| pef | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| png | 100 | 100 | 100 | 1 | 0 | 0 | 0 |
| raf | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| rw2 | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| srw | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| tiff | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| webp | 100 | 100 | 100 | 0 | 0 | 0 | 0 |

Supplementary replays overlap with the main corpus. Counts are kept separate.

* The 1,002-file Internet set matched the expected first-image and thumbnail results at all five sizes. There were 979 readable files, including partial and poster results, and 23 expected rejections.
* The 273-file set matched 257 readable cases and 16 known rejections.
* WebP animation set — 300 successful cases with 17,403 frames.
* YouTube certification WebP set — 13 successful cases with 337 frames.

A separate thumbnail test passed 49,868 checks. The portable media test verified all 28 pinned display, animation and thumbnail outputs. The AVIF and thumbnail suite passed 8,391 checks. A separate offline run compared the timing and decoded BGRA data of 100 independent AVIS sequences, 100 predictive grayscale sequences and 100 predictive YUV420 sequences with the expected pixels. All 300 passed.

The compatibility probes were built at c097a80. The later change to sample counts affects the auxiliary track in AVIF playback. Neither the still-image probe nor the WebP and GIF playback probe links AvifPlayback. The Linux AVIS comparisons use 4f0baed. The subsequent Apple scheduling and color changes have no effect on these Linux decoders. The independent HEVC fixtures include P and B luma residuals and horizontal motion. Their reconstructed frames matched the reference YUV converted to display pixels in both serial and automatic mode.

### Unchanged rejections by manifest line

The table identifies the exact inputs for which both display and thumbnail generation failed. The reason is the first-image decoder's diagnostic after applying the [expected outcome updates](../tests/compatibility_updates.json). The input set includes intentionally malformed streams such as the HEIC bit-flip case and six JPEG XL files labelled partial. A rejection alone does not establish whether the file is invalid.

| Line | Group | Input | Bytes | Decoder result |
| ---: | --- | --- | ---: | --- |
| [L1576](../tests/compatibility_corpus.jsonl#L1576) | APNG | syntax_num_frames_zero.png | 65 | invalid or unsupported PNG |
| [L1636](../tests/compatibility_corpus.jsonl#L1636) | GIF | bug00005_0.gif | 7,332 | invalid or unsupported GIF |
| [L1659](../tests/compatibility_corpus.jsonl#L1659) | GIF | php_bug_75571.gif | 1,731 | invalid or unsupported GIF |
| [L1683](../tests/compatibility_corpus.jsonl#L1683) | GIF | issue2012_drona1.gif | 10,508 | invalid or unsupported GIF |
| [L1876](../tests/compatibility_corpus.jsonl#L1876) | HEIC | pclr_zero_columns.heic | 3,173 | HEIF extent range/budget |
| [L1921](../tests/compatibility_corpus.jsonl#L1921) | HEIC | NegativeArraySizeException.HeifReader.processBoxes.heif | 41,389 | BMFF box size |
| [L1922](../tests/compatibility_corpus.jsonl#L1922) | HEIC | NegativeArraySizeException.ItemInfoBox.init.heif | 41,389 | HEIF infe size |
| [L1923](../tests/compatibility_corpus.jsonl#L1923) | HEIC | NullPointerException.HeifPictureHandler.processBox.heif | 41,389 | HEIF unknown/duplicate location |
| [L1973](../tests/compatibility_corpus.jsonl#L1973) | HEIC | bitflip_c002.heic | 111,897 | CTU 13,9: HEVC coefficient remainder range |
| [L2074](../tests/compatibility_corpus.jsonl#L2074) | JXL | smoothing-444-owner-partial.jxl | 112 | Invalid JPEG XL directory index |
| [L2078](../tests/compatibility_corpus.jsonl#L2078) | JXL | ac-matrices-custom-partial.jxl | 270 | JPEG XL image size limit |
| [L2089](../tests/compatibility_corpus.jsonl#L2089) | JXL | progressive-lz-owner-partial.jxl | 94 | Incomplete JPEG XL prefix tree |
| [L2098](../tests/compatibility_corpus.jsonl#L2098) | JXL | patches_ec_upsampling_dim_shift.jxl | 49 | JPEG XL converted reference |
| [L2099](../tests/compatibility_corpus.jsonl#L2099) | JXL | modular_xyb_8_owner.jxl | 176 | Invalid JPEG XL split |
| [L2115](../tests/compatibility_corpus.jsonl#L2115) | JXL | upsample4-custom-33x5-owner-partial.jxl | 141 | JPEG XL oversubscribed lengths |
| [L2131](../tests/compatibility_corpus.jsonl#L2131) | JXL | upsample8-custom-33x5-owner-partial.jxl | 451 | JPEG XL oversubscribed lengths |
| [L2147](../tests/compatibility_corpus.jsonl#L2147) | JXL | splines-duplicate-fragment.jxl | 162 | Invalid JPEG XL brand |
| [L2163](../tests/compatibility_corpus.jsonl#L2163) | JXL | subsampled-qf-owner-partial.jxl | 74 | Invalid JPEG XL directory index |

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.3.1 ports tree at [67e2b27](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/67e2b2776f7512b0b613f18bd65dd86cfa6fdc7a9bc14c64a3f681af21f68745). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.3.1, 1.3.2, 1.3.2, 1.3.1. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.3.2 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 13368.17 → 13563.78 (+1.5%) | 17308.24 → 17177.88 (-0.8%) | 58257.21 → 58335.92 (+0.1%) | 15893.05 → 16069.06 (+1.1%) |
| Windows ARM64 | 16712.25 → 16894.55 (+1.1%) | 21329.43 → 21348.68 (+0.1%) | 89712.84 → 89299.30 (-0.5%) | 20258.64 → 20427.67 (+0.8%) |
| macOS Apple silicon (arm64) | 16249.41 → 16996.88 (+4.6%) | 20842.49 → 21815.27 (+4.7%) | 67115.73 → 74611.70 (+11.2%) | 19197.56 → 20199.58 (+5.2%) |

## Variation between runs

CPV-2 scores are points. Each cell below is the population standard deviation divided by the mean of the two runs for that version. Two runs provide a check on variability, without establishing statistical significance. Signed changes in the throughput table include slower cases.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 1.35% → 0.15% | 0.12% → 0.56% | 0.62% → 1.29% | 1.01% → 0.07% |
| Windows ARM64 | 0.30% → 0.32% | 0.73% → 0.38% | 0.28% → 0.14% | 0.29% → 0.28% |
| macOS Apple silicon (arm64) | 1.91% → 1.97% | 2.82% → 4.87% | 2.11% → 1.95% | 2.02% → 0.89% |

## Targeted decoder timings

Times in milliseconds, 1.3.1 → 1.3.2. Lower times are better. The [targeted run](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/4f0baed1ff4b89e2d701662ae8b7914aeb12b81b0a551f4f5c46e8a4139d354b/tests/stage33_focus.cpp) used unchanged CPV-2 inputs in memory. PNG and 8-bit HEIC use 12 MP sources. Each animation has 12 frames at 800 × 600 for GIF and 1,920 × 1,080 for WebP and APNG. Each entry is the average of two nine-sample medians in baseline, candidate, candidate, baseline order. Each process warmed the decoder first and compared the pixel fingerprint of every measured result with its warm-up. The four fingerprints also had to match between processes for each case on each platform. Image generation, verification and display are outside the timed intervals. The animation tests time decoding and compositing. They exclude playback delays.

| Platform | PNG 256 px | HEIC 256 px | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 47.84 → 47.64 (-0.4%) | 239.50 → 238.54 (-0.4%) | 3.68 → 3.88 (+5.4%) | 49.83 → 50.73 (+1.8%) | 36.09 → 35.39 (-1.9%) |
| Windows ARM64 | 53.84 → 53.16 (-1.3%) | 246.66 → 246.13 (-0.2%) | 2.47 → 2.45 (-1.0%) | 29.82 → 29.80 (-0.1%) | 24.90 → 25.12 (+0.9%) |
| macOS arm64 | 58.73 → 59.94 (+2.1%) | 196.02 → 213.17 (+8.8%) | 3.64 → 3.32 (-8.8%) | 39.23 → 36.20 (-7.7%) | 35.54 → 36.61 (+3.0%) |

## Large streaming thumbnails

Elapsed time in milliseconds for a single native 256-pixel thumbnail of generated 24-bit BMP data, 1.3.1 → 1.3.2. The reader generated constant scanlines in memory. These tests exercise the complete reduction, check every output byte and enforce a 512 KiB limit per read. They exclude physical disk latency. The single timing pair is indicative only.

| Platform | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 51.60 → 52.75 (+2.2%) | 65.44 → 66.59 (+1.8%) | 110.30 → 101.58 (-7.9%) | 200.93 → 203.38 (+1.2%) |
| Windows ARM64 | 53.90 → 55.17 (+2.3%) | 61.60 → 61.56 (-0.1%) | 91.60 → 91.12 (-0.5%) | 182.66 → 182.35 (-0.2%) |
| macOS arm64 | 37.41 → 36.76 (-1.7%) | 47.92 → 45.55 (-5.0%) | 73.26 → 72.82 (-0.6%) | 154.65 → 155.03 (+0.2%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.3.1 → 1.3.2 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 67.39 → 65.72 | 62.56 → 64.26 | 68.08 → 85.01 |
| Windows ARM64 | 49.95 → 41.03 | 40.64 → 39.65 | 42.95 → 40.77 |
| macOS arm64 | 453.26 → 249.66 | 203.56 → 175.35 | 254.08 → 222.35 |

The native 1.3.2 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.88 | 7.93 | 7.93 | 944.124 |
| Windows ARM64 | 9.38 | 9.42 | 9.42 | 482.06 |
| macOS arm64 | 7.42 | 10.17 | 10.17 | 399.714 |

## Binary sizes

KiB, 1.3.1 → 1.3.2. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6740.5 → 6772.0 | 4599.5 → 4613.5 | 12812.5 → 12858.0 | 458.5 → 458.5 |
| Windows ARM64 | 6295.5 → 6326.0 | 4169.0 → 4183.0 | 11922.5 → 11967.0 | 458.0 → 458.0 |
| macOS arm64 | 5561.8 → 5627.2 | 4987.9 → 5032.6 | 5493.8 → 5532.5 | — |

## Animation and thumbnail rendering

Times in microseconds, 1.3.1 → 1.3.2. Lower is better. Both versions ran the same [timing code](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/4f0baed1ff4b89e2d701662ae8b7914aeb12b81b0a551f4f5c46e8a4139d354b/tests/stage28_render.cpp) on the same host in old, new, new, old order. Each entry averages two process medians after a warm-up. Every displayed pixel contributed to the verification hash outside the timed intervals. Sequence fingerprints agreed across the four runs on each system. These tests exclude file I/O, entropy decoding, display uploads, scheduling and monitor refresh.

### Changing frames

Each process advanced 32 frames and recorded the last 31 execution times. APNG used three different 1280 × 720 full-size SOURCE frames with PREVIOUS disposal and loop resets. The Lottie solid layer changed position on a 512 × 512 canvas. SVG translated 16 quadratic paths on the same canvas size. Direct APNG presentation reuses the existing pixel buffers. Sub-microsecond results primarily reflect control flow and timer resolution. Where the measured time rounded to zero the percentage is omitted.

| Platform | APNG playback | Lottie motion | SVG motion |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.200 → 0.250 (+25.00%) | 434.450 → 427.800 (-1.53%) | 872.550 → 893.550 (+2.41%) |
| Windows ARM64 | 0.100 → 0.050 (-50.00%) | 192.450 → 192.200 (-0.13%) | 671.800 → 672.950 (+0.17%) |
| macOS Apple silicon (arm64) | 0.458 → 0.521 (+13.76%) | 173.375 → 145.000 (-16.37%) | 558.771 → 575.146 (+2.93%) |

### Canvas, holds and thumbnails

The six historical cases use nine measured samples per process. The APNG canvas test copies into an independent canvas, even when the source is full-size. GIF uses an opaque palette frame. WebP overlays a mixed-alpha patch on a base frame. Lottie and SVG advance the clock through fixed positions. These hold times illustrate avoided work and do not predict continuous motion. The SVG thumbnail case parses and renders a fresh 128-pixel image.

| Platform | GIF | APNG canvas | WebP | Lottie hold | SVG hold | SVG thumbnail |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 273.750 → 273.600 (-0.05%) | 159.850 → 164.000 (+2.60%) | 391.800 → 422.200 (+7.76%) | 0.150 → 0.100 (-33.33%) | 0.100 → 0.100 (+0.00%) | 175.250 → 175.500 (+0.14%) |
| Windows ARM64 | 258.850 → 259.000 (+0.06%) | 101.900 → 102.250 (+0.34%) | 363.250 → 364.450 (+0.33%) | 0.100 → 0.050 (-50.00%) | 0.050 → 0.050 (+0.00%) | 185.150 → 185.150 (+0.00%) |
| macOS Apple silicon (arm64) | 310.000 → 310.459 (+0.15%) | 86.812 → 94.395 (+8.73%) | 285.042 → 289.312 (+1.50%) | 0.895 → 0.438 (-51.09%) | 0.167 → 0.104 (-37.54%) | 192.396 → 96.792 (-49.69%) |

### Opaque thumbnail reduction

The 12 MP cases reduce 4,000 × 3,000 rows to 256 × 192 using the shell area filter. The timing includes accumulator setup and filtering of padded BGR and BGRX rows. It excludes decoding and IO. Lower times in microseconds are better.

| Platform | BGR | BGRX |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 5167.300 → 5312.200 (+2.80%) | 5604.950 → 5653.400 (+0.86%) |
| Windows ARM64 | 2897.000 → 2826.850 (-2.42%) | 2918.900 → 2875.400 (-1.49%) |
| macOS Apple silicon (arm64) | 2939.729 → 3545.041 (+20.59%) | 6210.980 → 5895.355 (-5.08%) |

## Apple silicon GIF display preparation

The native 12-frame, 800 × 600 GIF in CPV-2 was decoded before timing. Each process measured sixteen loops after a warm-up and retained all twelve original images for the lifetime check. The timer includes advancement and creation of the Core Graphics image for each frame. It excludes entropy decoding, drawing to a window, delays and the pixel check. The final column gives the ratio of mean loop medians. All times are milliseconds for a complete loop.

| Order | 1.3.1 | 1.3.2 | Time change |
| --- | ---: | ---: | ---: |
| 1.3.1 first | 1.6031 | 1.3516 | -15.7% |
| 1.3.2 first | 1.3547 | 1.3539 | -0.1% |
| Both orders | 1.4789 | 1.3527 | -8.5% |

## Per-case results


### Windows x64 (AMD64)

[Actions run 51909424270](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51909424270) · AMD EPYC 9V74 80-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 15732.8, 16058.3, 16079.8, 16053.3.
Peak working set in MiB for the entire benchmark in that order was 584.5, 584.0, 584.0, 583.8. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.1 | Median 1.3.2 | Time change | p95 1.3.1 | p95 1.3.2 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 57.82 | 57.76 | -0.1% | 63.71 | 59.07 |
| JPEG 24 MP progressive | 210.95 | 207.29 | -1.7% | 233.28 | 215.11 |
| JPEG 48 MP baseline | 159.37 | 162.36 | +1.9% | 168.92 | 171.49 |
| PNG 4 MP RGB | 10.63 | 10.69 | +0.6% | 10.67 | 10.79 |
| PNG 12 MP RGBA | 59.74 | 58.75 | -1.7% | 60.39 | 59.16 |
| WebP 4 MP lossless | 7.42 | 7.34 | -1.2% | 7.46 | 7.38 |
| WebP 12 MP lossy | 269.16 | 274.07 | +1.8% | 272.20 | 282.75 |
| HEIC 12 MP 8-bit | 238.90 | 222.67 | -6.8% | 240.21 | 229.05 |
| HEIC 48 MP 10-bit | 1037.61 | 956.55 | -7.8% | 1042.82 | 962.90 |
| AVIF 4 MP 8-bit | 277.92 | 277.76 | -0.1% | 282.40 | 288.25 |
| AVIF 12 MP 10-bit | 967.90 | 972.97 | +0.5% | 977.57 | 982.14 |
| JPEG XL 12 MP lossy | 186.14 | 186.63 | +0.3% | 190.86 | 193.22 |
| JPEG XL 24 MP lossless | 664.93 | 660.37 | -0.7% | 673.32 | 678.54 |
| BMP 12 MP | 8.08 | 7.94 | -1.8% | 8.12 | 8.01 |
| BMP 48 MP | 30.78 | 30.79 | +0.0% | 31.79 | 34.03 |
| JPEG 256 px | 19.05 | 19.32 | +1.4% | 19.35 | 19.45 |
| PNG 256 px | 47.94 | 47.77 | -0.4% | 48.04 | 47.89 |
| WebP 256 px | 273.45 | 273.83 | +0.1% | 277.74 | 291.28 |
| HEIC 256 px | 224.22 | 225.89 | +0.7% | 235.15 | 230.77 |
| AVIF 256 px | 279.65 | 279.90 | +0.1% | 295.63 | 281.94 |
| JPEG XL 256 px | 190.69 | 192.91 | +1.2% | 204.12 | 194.97 |
| GIF 256 px | 1.62 | 1.62 | +0.3% | 1.66 | 1.64 |
| Animated WebP 256 px | 13.74 | 13.89 | +1.1% | 13.84 | 14.30 |
| APNG 256 px | 8.09 | 8.09 | +0.0% | 8.30 | 8.96 |
| BMP 256 px | 7.74 | 7.98 | +3.0% | 7.95 | 8.15 |
| GIF 800 x 600 | 3.56 | 3.39 | -4.9% | 3.69 | 3.42 |
| Animated WebP 1080p | 49.20 | 50.58 | +2.8% | 50.63 | 58.25 |
| APNG 1080p | 35.17 | 35.86 | +1.9% | 36.85 | 36.27 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 52.7502 ms
200 MP, 600004112 bytes, peak read 480000, 256px 66.5888 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 203.381 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 101.583 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51909424270](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51909424270) · Cobalt 200 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 20316.8, 20370.3, 20485.1, 20200.5.
Peak working set in MiB for the entire benchmark in that order was 591.7, 593.3, 591.0, 591.4. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.1 | Median 1.3.2 | Time change | p95 1.3.1 | p95 1.3.2 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 63.75 | 64.36 | +1.0% | 64.64 | 65.40 |
| JPEG 24 MP progressive | 149.12 | 150.77 | +1.1% | 150.00 | 152.39 |
| JPEG 48 MP baseline | 124.33 | 129.57 | +4.2% | 125.28 | 130.84 |
| PNG 4 MP RGB | 8.38 | 8.29 | -1.1% | 8.77 | 8.82 |
| PNG 12 MP RGBA | 56.42 | 56.48 | +0.1% | 57.03 | 57.04 |
| WebP 4 MP lossless | 5.73 | 5.64 | -1.5% | 5.87 | 5.68 |
| WebP 12 MP lossy | 174.29 | 175.97 | +1.0% | 175.28 | 177.26 |
| HEIC 12 MP 8-bit | 228.64 | 219.50 | -4.0% | 230.85 | 220.38 |
| HEIC 48 MP 10-bit | 868.78 | 825.44 | -5.0% | 870.89 | 827.36 |
| AVIF 4 MP 8-bit | 205.14 | 203.86 | -0.6% | 205.81 | 204.42 |
| AVIF 12 MP 10-bit | 704.24 | 697.31 | -1.0% | 707.83 | 707.38 |
| JPEG XL 12 MP lossy | 139.00 | 141.23 | +1.6% | 140.02 | 142.03 |
| JPEG XL 24 MP lossless | 386.33 | 373.54 | -3.3% | 456.97 | 374.14 |
| BMP 12 MP | 5.59 | 4.78 | -14.5% | 6.67 | 5.15 |
| BMP 48 MP | 19.54 | 19.66 | +0.6% | 20.77 | 20.17 |
| JPEG 256 px | 18.49 | 18.72 | +1.2% | 18.62 | 18.81 |
| PNG 256 px | 53.11 | 52.73 | -0.7% | 53.87 | 53.04 |
| WebP 256 px | 180.74 | 180.08 | -0.4% | 184.77 | 188.13 |
| HEIC 256 px | 247.45 | 239.57 | -3.2% | 251.46 | 240.97 |
| AVIF 256 px | 209.51 | 207.35 | -1.0% | 212.59 | 208.29 |
| JPEG XL 256 px | 141.97 | 143.95 | +1.4% | 142.73 | 145.76 |
| GIF 256 px | 0.89 | 0.94 | +5.2% | 0.92 | 1.00 |
| Animated WebP 256 px | 11.25 | 11.13 | -1.0% | 11.76 | 11.30 |
| APNG 256 px | 6.89 | 6.90 | +0.2% | 6.90 | 7.16 |
| BMP 256 px | 5.74 | 5.60 | -2.6% | 5.97 | 5.76 |
| GIF 800 x 600 | 2.28 | 2.32 | +1.4% | 2.41 | 2.46 |
| Animated WebP 1080p | 29.80 | 29.71 | -0.3% | 30.02 | 30.09 |
| APNG 1080p | 24.80 | 24.87 | +0.3% | 24.98 | 25.14 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 55.1669 ms
200 MP, 600004112 bytes, peak read 480000, 256px 61.5587 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 182.355 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 91.1195 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51914398774](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51914398774) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 18809.5, 20379.8, 20019.4, 19585.7.
Peak working set in MiB for the entire benchmark in that order was 1049.1, 1098.9, 1139.7, 1070.6. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.1 | Median 1.3.2 | Time change | p95 1.3.1 | p95 1.3.2 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 61.68 | 53.01 | -14.1% | 65.78 | 56.82 |
| JPEG 24 MP progressive | 165.55 | 161.02 | -2.7% | 222.66 | 170.89 |
| JPEG 48 MP baseline | 130.11 | 129.03 | -0.8% | 156.58 | 138.91 |
| PNG 4 MP RGB | 7.23 | 7.24 | +0.2% | 15.73 | 10.96 |
| PNG 12 MP RGBA | 72.17 | 76.77 | +6.4% | 90.60 | 84.04 |
| WebP 4 MP lossless | 4.85 | 5.22 | +7.7% | 5.92 | 6.51 |
| WebP 12 MP lossy | 131.04 | 129.26 | -1.4% | 142.17 | 137.45 |
| HEIC 12 MP 8-bit | 232.50 | 203.16 | -12.6% | 291.73 | 211.29 |
| HEIC 48 MP 10-bit | 862.98 | 747.72 | -13.4% | 927.51 | 791.41 |
| AVIF 4 MP 8-bit | 222.05 | 218.98 | -1.4% | 236.70 | 257.14 |
| AVIF 12 MP 10-bit | 741.20 | 775.10 | +4.6% | 800.92 | 836.06 |
| JPEG XL 12 MP lossy | 151.49 | 134.99 | -10.9% | 176.28 | 143.45 |
| JPEG XL 24 MP lossless | 546.24 | 518.86 | -5.0% | 613.34 | 579.45 |
| BMP 12 MP | 6.66 | 5.55 | -16.7% | 7.92 | 6.10 |
| BMP 48 MP | 28.56 | 24.72 | -13.4% | 42.92 | 50.43 |
| JPEG 256 px | 18.48 | 21.05 | +13.9% | 23.32 | 25.68 |
| PNG 256 px | 60.01 | 64.44 | +7.4% | 75.82 | 70.54 |
| WebP 256 px | 127.77 | 137.06 | +7.3% | 142.05 | 160.61 |
| HEIC 256 px | 201.87 | 197.58 | -2.1% | 216.81 | 215.22 |
| AVIF 256 px | 221.34 | 224.83 | +1.6% | 269.66 | 232.79 |
| JPEG XL 256 px | 140.22 | 154.24 | +10.0% | 174.65 | 174.83 |
| GIF 256 px | 1.53 | 1.14 | -25.9% | 2.14 | 1.32 |
| Animated WebP 256 px | 9.74 | 9.16 | -6.0% | 11.01 | 12.55 |
| APNG 256 px | 7.91 | 7.32 | -7.5% | 9.54 | 11.01 |
| BMP 256 px | 6.38 | 4.50 | -29.5% | 10.10 | 6.10 |
| GIF 800 x 600 | 3.25 | 2.95 | -9.1% | 5.02 | 4.69 |
| Animated WebP 1080p | 35.39 | 29.32 | -17.2% | 39.77 | 31.05 |
| APNG 1080p | 35.30 | 34.00 | -3.7% | 48.69 | 39.53 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 36.7634 ms
200 MP, 600004112 bytes, peak read 480000, 256px 45.545 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 155.031 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 72.8204 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The [same Apple silicon runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51914398774) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.3.2, 1.3.1, 1.3.1, 1.3.2 order were 22896.7, 22658.5, 22091.4, 22582.0. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 19418.77 → 19325.22 (-0.5%) | 22711.17 → 25564.38 (+12.6%) | 68654.52 → 74542.44 (+8.6%) | 22374.94 → 22739.37 (+1.6%) |

| Case | Median 1.3.1 | Median 1.3.2 | Time change | p95 1.3.1 | p95 1.3.2 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 51.85 | 46.35 | -10.6% | 55.29 | 49.80 |
| JPEG 24 MP progressive | 154.31 | 158.30 | +2.6% | 158.00 | 166.25 |
| JPEG 48 MP baseline | 107.07 | 111.11 | +3.8% | 111.05 | 136.30 |
| PNG 4 MP RGB | 6.62 | 7.07 | +6.8% | 7.11 | 7.73 |
| PNG 12 MP RGBA | 61.74 | 63.08 | +2.2% | 63.95 | 64.41 |
| WebP 4 MP lossless | 4.01 | 4.24 | +5.9% | 4.12 | 4.28 |
| WebP 12 MP lossy | 106.05 | 108.31 | +2.1% | 117.68 | 112.58 |
| HEIC 12 MP 8-bit | 177.04 | 167.21 | -5.6% | 183.25 | 178.88 |
| HEIC 48 MP 10-bit | 651.66 | 647.78 | -0.6% | 667.17 | 687.51 |
| AVIF 4 MP 8-bit | 177.45 | 171.91 | -3.1% | 210.32 | 177.11 |
| AVIF 12 MP 10-bit | 626.99 | 631.46 | +0.7% | 683.42 | 710.26 |
| JPEG XL 12 MP lossy | 120.36 | 118.42 | -1.6% | 137.24 | 136.65 |
| JPEG XL 24 MP lossless | 526.69 | 528.81 | +0.4% | 578.96 | 599.25 |
| BMP 12 MP | 5.52 | 6.59 | +19.5% | 6.21 | 7.47 |
| BMP 48 MP | 24.11 | 22.97 | -4.7% | 56.53 | 24.67 |
| JPEG 256 px | 16.26 | 16.28 | +0.1% | 16.83 | 16.72 |
| PNG 256 px | 49.16 | 50.23 | +2.2% | 49.46 | 52.11 |
| WebP 256 px | 107.58 | 112.57 | +4.6% | 109.46 | 128.83 |
| HEIC 256 px | 170.45 | 167.61 | -1.7% | 177.12 | 177.64 |
| AVIF 256 px | 179.17 | 189.54 | +5.8% | 180.89 | 195.75 |
| JPEG XL 256 px | 123.15 | 120.75 | -2.0% | 149.94 | 132.04 |
| GIF 256 px | 1.82 | 1.15 | -37.1% | 2.26 | 1.29 |
| Animated WebP 256 px | 9.90 | 8.08 | -18.4% | 20.67 | 8.25 |
| APNG 256 px | 8.50 | 6.73 | -20.8% | 12.65 | 7.71 |
| BMP 256 px | 5.91 | 4.03 | -31.8% | 15.59 | 4.17 |
| GIF 800 x 600 | 3.10 | 2.80 | -9.6% | 4.07 | 3.78 |
| Animated WebP 1080p | 34.81 | 30.08 | -13.6% | 36.42 | 32.23 |
| APNG 1080p | 35.58 | 35.39 | -0.5% | 40.21 | 36.75 |

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51914398774) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.1, 1.3.2, 1.3.2, 1.3.1 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.1 sum (ms) | 1.3.2 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 2644.54 | 1321.88 | -50.0% | -97.4% |
| 96 px | 10 | 639.11 | 644.46 | +0.8% | -2.2% |
| 128 px | 10 | 666.02 | 659.56 | -1.0% | -2.5% |
| 256 px | 10 | 653.10 | 648.16 | -0.8% | -2.0% |
| 512 px | 10 | 692.16 | 676.59 | -2.3% | -4.6% |
| 1024 px | 10 | 743.86 | 762.39 | +2.5% | -2.3% |
| All thumbnails | 50 | 3394.25 | 3391.16 | -0.1% | -2.7% |

Maximum individual process peak RSS in execution order (MiB) was 383.7, 384.1, 383.4, 384.2. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.1 → 1.3.2 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 50.61 → 0.43 | 18.03 → 16.93 | 17.51 → 19.64 | 18.26 → 16.45 | 27.45 → 27.24 | 48.34 → 48.61 |
| JPEG 24 MP progressive | 133.75 → 133.64 | — | — | — | — | — |
| JPEG 48 MP baseline | 102.03 → 98.87 | — | — | — | — | — |
| PNG 4 MP RGB | 5.27 → 0.06 | — | — | — | — | — |
| PNG 12 MP RGBA | 51.04 → 0.65 | 48.95 → 48.73 | 48.42 → 47.57 | 50.30 → 51.55 | 59.57 → 53.83 | 63.42 → 62.86 |
| WebP 4 MP lossless | 4.28 → 0.12 | — | — | — | — | — |
| WebP 12 MP lossy | 105.08 → 0.18 | 102.90 → 110.96 | 115.16 → 107.97 | 108.47 → 108.38 | 111.45 → 104.31 | 116.65 → 113.18 |
| HEIC 12 MP 8-bit | 170.14 → 0.06 | 170.27 → 167.22 | 171.97 → 163.57 | 165.16 → 165.42 | 174.40 → 158.82 | 187.20 → 210.67 |
| HEIC 48 MP 10-bit | 665.82 → 621.41 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 175.19 → 0.06 | 176.14 → 173.34 | 178.87 → 179.05 | 183.01 → 174.80 | 180.28 → 180.83 | 182.41 → 179.15 |
| AVIF 12 MP 10-bit | 582.92 → 0.14 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 102.23 → 0.11 | 103.18 → 109.19 | 113.75 → 122.31 | 107.20 → 111.40 | 115.63 → 128.97 | 110.72 → 115.91 |
| JPEG XL 24 MP lossless | 431.35 → 403.01 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.56 → 0.55 | 0.63 → 0.55 | 0.81 → 0.75 | 1.11 → 0.88 | 0.39 → 0.35 |
| Animated WebP 1080p | — | 8.11 → 7.49 | 8.10 → 8.56 | 8.59 → 7.67 | 9.43 → 9.31 | 11.25 → 11.11 |
| APNG 1080p | — | 6.60 → 5.74 | 5.96 → 5.47 | 6.34 → 6.60 | 7.09 → 6.71 | 8.79 → 8.58 |
| BMP 12 MP | 13.38 → 12.38 | 4.38 → 4.31 | 5.64 → 4.87 | 4.97 → 5.14 | 5.76 → 5.69 | 14.68 → 11.98 |
| BMP 48 MP | 51.45 → 50.77 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51914398774) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.2, 1.3.1, 1.3.1, 1.3.2 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.1 sum (ms) | 1.3.2 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 2815.67 | 1449.73 | -48.5% | -97.3% |
| 96 px | 10 | 718.69 | 683.87 | -4.8% | -4.4% |
| 128 px | 10 | 722.83 | 682.17 | -5.6% | -2.9% |
| 256 px | 10 | 705.66 | 683.83 | -3.1% | -1.8% |
| 512 px | 10 | 713.66 | 705.30 | -1.2% | +5.2% |
| 1024 px | 10 | 801.54 | 763.18 | -4.8% | -2.3% |
| All thumbnails | 50 | 3662.38 | 3518.36 | -3.9% | -1.3% |

Maximum individual process peak RSS in execution order (MiB) was 385.1, 383.8, 383.6, 384.9. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.1 → 1.3.2 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 49.51 → 0.44 | 19.88 → 16.24 | 16.46 → 18.35 | 16.51 → 17.76 | 26.51 → 30.00 | 48.90 → 50.03 |
| JPEG 24 MP progressive | 161.15 → 153.22 | — | — | — | — | — |
| JPEG 48 MP baseline | 110.38 → 107.92 | — | — | — | — | — |
| PNG 4 MP RGB | 5.06 → 0.06 | — | — | — | — | — |
| PNG 12 MP RGBA | 51.75 → 0.82 | 55.74 → 50.42 | 55.06 → 48.47 | 57.03 → 49.49 | 56.12 → 53.05 | 65.23 → 61.69 |
| WebP 4 MP lossless | 4.26 → 0.15 | — | — | — | — | — |
| WebP 12 MP lossy | 127.51 → 0.17 | 139.76 → 125.67 | 150.71 → 125.00 | 130.11 → 125.55 | 130.69 → 128.26 | 149.36 → 131.06 |
| HEIC 12 MP 8-bit | 190.05 → 0.07 | 172.04 → 179.04 | 170.60 → 176.74 | 181.06 → 175.07 | 170.93 → 166.75 | 186.76 → 174.59 |
| HEIC 48 MP 10-bit | 638.72 → 591.79 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 177.94 → 0.09 | 184.15 → 175.02 | 184.44 → 175.17 | 182.08 → 176.63 | 184.78 → 177.63 | 187.06 → 180.08 |
| AVIF 12 MP 10-bit | 613.42 → 0.14 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 112.02 → 0.11 | 123.93 → 114.83 | 123.10 → 115.88 | 114.89 → 115.39 | 116.58 → 119.22 | 122.24 → 123.35 |
| JPEG XL 24 MP lossless | 503.45 → 524.71 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.62 → 0.72 | 0.62 → 0.60 | 1.05 → 1.03 | 1.49 → 2.01 | 0.39 → 0.39 |
| Animated WebP 1080p | — | 8.63 → 8.61 | 8.68 → 8.61 | 8.86 → 8.70 | 10.13 → 10.93 | 12.50 → 12.77 |
| APNG 1080p | — | 7.03 → 6.64 | 6.72 → 6.82 | 6.74 → 6.73 | 8.34 → 9.00 | 10.76 → 10.90 |
| BMP 12 MP | 14.25 → 14.52 | 6.92 → 6.70 | 6.44 → 6.53 | 7.32 → 7.47 | 8.09 → 8.45 | 18.34 → 18.34 |
| BMP 48 MP | 56.19 → 55.53 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.3.2) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51916654399) · [Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.3.2)

The publication job checked the platform source contents against the qualification exports and the production tree against the tag. It verified the installer payloads and all six uploaded digests. The 1.3.1 updater parser selected the expected installer URL, SHA-256 and size from the published release JSON for each Windows architecture. When supplied 1.3.2 as the installed version it reported no newer release.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.3.2-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.2/ClassicPhotoViewer-1.3.2-Windows-ARM64-source.zip) | 1,657,807 | `39e24fa5cbc3aee2dbcd34083798f1dadb679e7d721949364c62f7f49cb0b928` |
| [ClassicPhotoViewer-1.3.2-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.2/ClassicPhotoViewer-1.3.2-Windows-x64-AMD64-source.zip) | 1,661,125 | `2a3537652b1d2855232f6cf7ee746e0a3866d3450614912d18ef2e5468b310ed` |
| [ClassicPhotoViewer-1.3.2-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.2/ClassicPhotoViewer-1.3.2-macOS-Apple-silicon-arm64-source.zip) | 1,501,881 | `ebb94b0517eb59576f0460559140d22763542f2b6fe362b3d05ae80fa4e5e763` |
| [ClassicPhotoViewer-1.3.2-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.2/ClassicPhotoViewer-1.3.2-macOS-Apple-silicon-arm64.pkg) | 5,665,289 | `d7f5733ef1f45e0af2bf678dcb2f45d4a4b45c0d13ee523a613ccbc5ec839e2e` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.2/ClassicPhotoViewerSetup-arm64.exe) | 12,254,208 | `f9d58edc74cfad3e1b0722598e0860dd5494441ab1d846683d0b0bff52008b93` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.2/ClassicPhotoViewerSetup.exe) | 13,166,592 | `e24629eb94b0550cf588d40d7a994729ce349852622a8c54f9b59975b8850950` |
