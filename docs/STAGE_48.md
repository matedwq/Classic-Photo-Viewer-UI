# Stage 48 · Classic Photo Viewer UI 1.4.3

[Roadmap](ROADMAP_AFTER_1.4.0.md) · [Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.4.3) · [Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.4.3)

The stage covers Windows x64 (AMD64), Windows ARM64 and macOS on Apple silicon (arm64). The viewer, thumbnail paths, benchmark generator and decoders use the project's native C++23. Build and test scripts stay in the development archive. No external codec or benchmark download is required.

## Results at a glance

All 1,180 registered test executions passed across six builds. The same 2,736 recorded file outcomes were reproduced. Two formerly unavailable progressive JPEG thumbnail sizes now decode on the separate pixel comparison. The new benchmark display uses GPix/s throughout and shows the instruction sets enabled by the selected policy.

CPV-2 Standard compares 1.4.2 → 1.4.3 within one host. Higher points and lower times are better. The JPEG XL columns show averages of per-run medians.

| Host | Overall points | Animation points | JXL 12 MP lossy, ms | JXL 24 MP lossless, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 21334.71 → 23573.79 (+10.5%) | 63985.05 → 74761.07 (+16.8%) | 175.98 → 52.49 (-70.2%) | 421.49 → 192.10 (-54.4%) |
| Windows ARM64 | 24647.53 → 28651.75 (+16.2%) | 95550.64 → 140207.37 (+46.7%) | 163.53 → 38.74 (-76.3%) | 296.52 → 149.42 (-49.6%) |
| macOS 26 arm64 | 32047.74 → 32974.92 (+2.9%) | 91001.28 → 121775.11 (+33.8%) | 126.79 → 42.66 (-66.4%) | 374.70 → 213.42 (-43.0%) |
| macOS 15 arm64 | 29842.61 → 30665.93 (+2.8%) | 103838.23 → 117734.02 (+13.4%) | 121.58 → 41.24 (-66.1%) | 337.22 → 230.52 (-31.6%) |

The [paired Apple timings](#interleaved-apple-silicon-measurements) isolate each animation or JPEG XL input. In this comparison the median time for a 12 MP JPEG XL fell by about 68% on both Mac hosts. The 24 MP lossless case took 23.8% less time on macOS 15 and 39.7% less on macOS 26. All three animation medians improved on both systems. The p95 rose by 15.5% for APNG on macOS 15 and 1.8% for WebP on macOS 26.

The two Mac hosts also showed lower total times in the file-backed checks. For the 15 still images, first reads took 5.2% less time on macOS 15 and 4.1% less on macOS 26. Across 50 thumbnail cases the totals fell by 13.3% and 13.1%. Some measurements moved in the opposite direction. On macOS 15 the sum for five PNG thumbnail sizes rose by 4.7% and CPV-2 peak memory rose by 5.6%. On macOS 26 the CPV-2 photo score fell by 2.5% and the sum of launch-to-display medians rose by 1.3%. The tables separate process startup, file reads, the first AppKit display and memory-only decoding.

### Development measurements

An earlier [interleaved test](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52109044265) found slower animated WebP on both Mac hosts. The final implementation reads a matching run immediately after a literal on ARM64 and avoids parallel palette expansion on small GIF frames. Only measurements of the final implementation are used in the results below.

[Numeric results](stage48-performance.json) include per-case median time, p95 time, dispersion and GPix/s, in that order. [Interleaved timings](stage48-paired.json) preserve the per-sample milliseconds and the expected output fingerprints. Results refer to the hosted machines and these inputs. They do not predict performance on all hardware or all encodings.

## Image decoding and display

* **Progressive JPEG.** A reduced overview can now retain an immutable source of original coefficients for zoom. The decoder keeps DC coefficients separately and stores nonzero AC values in groups when the dense representation would exceed its budget. Refinement scans edit a bounded working group. The region decoder reconstructs the requested area with neighbouring chroma samples and applies the same colour management. The thumbnail reader charges narrowly scoped progressive scans by the spectral bands they touch, subject to a minimum cost per block. Custom work limits remain conservative.
* **PNG, TIFF and BigTIFF.** For a non-interlaced indexed PNG with an invalid palette index, display recovery discards the offending row and all later rows. For a physically cut, uncompressed strip raster the TIFF reader validates the directory, layout and strip offsets before exposing complete rows. The path is limited to bounded, single-page, contiguous unsigned 8- or 16-bit greyscale or RGB layouts with ordinary orientation. The viewer, diagnostic and thumbnail paths can use the recovered prefix. Strict decode still reports invalid input.
* **GIF.** Consecutive full data sub-blocks use fixed-size copies. ARM64 palette expansion can reuse a colour across verified runs of identical indices. Apple silicon splits sufficiently large independent opaque frames across available lanes. Smaller frames stay on the caller. Dependent rectangles retain the canvas and disposal logic.
* **WebP.** The lossless reader handles short Huffman literals and distance-one runs directly in a bounded input window when the codebooks permit it. On ARM64 it can read a literal and the following run together, then write repeated BGRA values with NEON. The checked decoder handles the remaining bits, longer codes, other distances and partial tails.
* **APNG.** Single-chunk frame payloads can borrow the original bytes until all frame jobs join. Multi-chunk payloads are assembled on demand. The first frame can participate in the initial decode batch. Short repeated DEFLATE patterns use bounded copies. Presentation order, alpha, disposal and frame delays stay independent of worker completion order.
* **JPEG XL.** Modular decoding uses prefix lookups for eligible zero and west prediction without LZ matches. VarDCT can write supported full-resolution YCbCr blocks directly to BGRA, avoid redundant transforms on constant blocks and parallelise final conversion on subsampled images.

Large progressive JPEGs still depend on the actual number of nonzero coefficients, precision, coding mode and the 256 MiB decoder budget. A high-entropy panorama can exceed that budget. A recovered prefix is always incomplete. Missing pixels, unsupported animation frames and malformed directories cannot be reconstructed reliably.

## Benchmark display and saved comparisons

Both CPV-2 and CPV-3 use **GPix/s** in the results, previous-run column and TXT, CSV and JSON exports. One GPix is one billion output pixels. Thumbnail throughput counts the actual output dimensions after aspect fitting. Animation throughput counts every displayed frame. First image and folder step use one displayed image per median operation. Median and p95 durations stay in milliseconds. The timing boundaries, generated inputs, reference digests, weights and score formulas are unchanged. CPV-2 remains the default.

The Instructions line shows the instruction sets allowed by the selected policy on this CPU. In Auto the decoder chooses a suitable path for each operation. Scalar disables optional SIMD dispatch. AVX2 excludes AVX-512. The list describes enabled paths. Individual operations may use a subset. Reports retain the requested mode, the CPU features and the effective instruction list separately.

The comparison reader recognises legacy units for the matching task and converts new GPix/s values back to the internal reference units before scoring. Six standard 1.4.2 reports covering 168 rows were imported and exported again. All numeric rates matched an independent conversion and the scores agreed within a relative tolerance of 10⁻¹². Automated checks also exercise CPV-3 latency conversion and reject incompatible units. For machine-readable output use the numeric `rate` with its `unit`. The formatted `performance` string rounds only for display.

## Image and playback checks

The tables count inputs by the source manifest, including malformed files. A successful display may be partial. A thumbnail does not certify a complete image or an animation. Subsets overlap, so totals from separate checks should not be added.

| Family | Distinct public inputs checked |
| --- | ---: |
| JPEG | 1,155 |
| PNG, excluding the separate APNG set | 1,108 |
| TIFF and BigTIFF | 1,054 |
| GIF, including animations | 1,023 |
| WebP, including animations | 1,034 |
| APNG | 569 |
| JPEG XL | 104 |

The counts use SHA-256 within each family from the [main corpus](../tests/compatibility_corpus.jsonl), [internet corpus](../tests/p525_internet_corpus.jsonl), [WebP set](../tests/p52_webp.csv), [held-out tests](stage48-extended.jsonl), [playback tests](stage48-motion.jsonl) and [supplement](stage48-additional.jsonl). Dimensions, timing tests, repeated runs and generated files do not inflate the file counts. JPEG XL was a focused performance check with a smaller public set. These totals do not measure prevalence on the internet.

### Large photographs and partial data

* The [progressive colour test](../tools/stage48_panorama.cpp) decodes periodic 4:2:0 images at 12,003 × 4,103 and 26,003 × 8,003. The overviews use 1/4 and 1/8 scale respectively. All 50 full-resolution crops matched the dense small reference byte for byte, including edges. Peak process RSS in this Linux x64 test was 164,100 KiB.
* The [regression cases](../tests/stage48_tests.cpp) cover 20,000 × 10,000 baseline and progressive JPEGs, 256 px thumbnails, zoom, invalid indexed PNG, incomplete TIFF and BigTIFF in both byte orders, DEFLATE matches crossing row boundaries, APNG transparency, disposal and exact presentation time. The [independent JPEG pairs](../tests/jpeg_progressive_tests.cpp) matched on four baseline/progressive pairs and rejected 2,609 malformed or truncated variations under strict decoding.
* [Pixel comparison against 1.4.2](stage48-pixels.jsonl) used 1,263 public files and six requests each. The probes compared dimensions and full BGRA fingerprints. There were 7,371 identical successful results, 205 unavailable in both versions and two newly available previews. The 7,680 × 4,320 JPEG now yields 512 × 288 and 1,024 × 576 thumbnails. No previously successful result changed. For the five thumbnail edges, 1,252 files went through memory and seekable inputs. Eleven oversized BigTIFFs used the large-file stream. The strict still-image probe intentionally excludes APNG playback.

### Playback

* The [native playback probe](../tools/stage48_playback.cpp) compares all BGRA bytes, frame order, delays, completion and the first loop boundary between automatic dispatch and serial scalar execution. The original set had 135 animated GIFs, 108 animated WebPs and 100 APNG inputs. The APNG group included 73 full animations, 18 partial results, six single frames, two posters and one failure. Two poster-only files also failed the animation-only probe.
* The fresh public set from Microsoft Fluent Emoji and Google Noto Emoji covered 1,485 animations and 89,885 frames. The 7,425 thumbnail requests checked memory and stream agreement at 96, 128, 256, 512 and 1,024 px. These checks compare native paths and do not rely on an external renderer.
* After the last ARM64 run-length changes, [490 GIF and WebP files](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52110847642) passed on both ARM64 and AMD64, including 28,937 frames and 2,450 thumbnail requests per architecture. A separate replay of 443 GIF and WebP inputs confirmed the previously recorded pixel results. The earlier 300-file animated WebP set passed at 17,403 frames. The 13 YTLR samples passed at 337 frames including still cases.
* The JPEG XL playback probe reproduced all 1.4.2 outcomes for 100 public and 12 generated files. Nine unsupported public inputs still failed. All 27 separate conformance inputs passed the playback check.

### Full replay and additional checks

The [full replay](stage48-replay.json) reproduced the expected outcomes for all 2,736 distinct inputs. There were 2,718 image results and 2,718 thumbnails. The image count includes 25 partial images, four base layers and two posters. Eighteen expected rejections remain. The separate 1,002-file set matched all outcomes at five sizes, with 979 readable inputs including partial results and posters. The additional 273-file regression produced 257 accepted pairs and 16 expected rejections.

The held-out set included 1,704 files. Every case with an unavailable strict result, display or thumbnail was repeated on 1.4.2. All 264 such cases had the same outcome. The separate TIFF supplement added 538 cases, of which 175 needed this comparison. The sources include small test fixtures, malformed data and specialist variants. Unavailable samples and download failures are excluded from the counts.

| Set | Files | Displayed | Thumbnail at 256 px | All five thumbnail sizes |
| --- | ---: | ---: | ---: | ---: |
| APNG | 7 | 5 | 5 | 5 |
| GIF | 72 | 66 | 66 | 66 |
| JPG | 809 | 705 | 695 | 695 |
| PNG | 485 | 460 | 460 | 460 |
| TIFF | 190 | 139 | 139 | 139 |
| WEBP | 141 | 134 | 134 | 134 |
| TIFF supplement | 538 | 365 | 363 | 363 |

## Qualification and limits

The tested code revision is [`c65cdcc537`](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/c65cdcc5374bea5c7a130bc2e54c3bd023e798644e2b110c5d66336c37780f0f). The production tree is exported into [`8e10f0c4e8`](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/8e10f0c4e89c1c26627513518d4ceae1bcf9516a356cf1a4151525f0d3885375). The branch includes additional test tools and documentation.

* [Windows ARM64, macOS 15, Linux x64 and Linux ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52110512414) passed. In this run the Windows AMD64 CTest suite passed, then the external HEIF server returned repeated HTTP 503 responses. The job did not finish. The [first retry](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52112621439) verified the 21 sequences but lacked the separate predicted still C044 in its local cache. [The complete Windows AMD64 run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52114806211) checked out the exact code revision above, rebuilt it and completed the full set. Both download paths verify the original byte lengths and SHA-256 hashes of all 22 inputs.
* [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52110512354), [both Windows exports](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52110512338), [first display](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52110512408) and [paired timings](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52110512382) ran independently. The macOS 15 timing jobs required new runner allocations.
* Windows checks cover the native dialogs, installer fixtures, removal, shell integration and thumbnail DLL. Apple checks include the native bundle, Quick Look extension, AppKit self-test, benchmark controls, source-kit build and installer payload. The Windows installers embed the verified viewer, thumbnail provider and small uninstaller. The macOS package contains the verified application and extension.
* Tests used hosted machines and fixtures. There was no physical Snapdragon or Mac lab, manual Explorer or Finder session, or manual OS upgrade. Windows setup files have no publisher signature. The macOS app is ad hoc signed and the package is not notarised. No trusted signing identity was used.

## Interleaved Apple silicon measurements

Both builds run on the same runner within each comparison. Each of eight process starts per build and input includes one warm-up and seven timed samples. The process order alternates in both directions. All 56 samples per build verify all decoded bytes against the same CPV-2 reference. Numbers are milliseconds for one full cycle or one image. Lower is better.

| Host | Case | Median ms | p95 ms |
| --- | --- | ---: | ---: |
| macOS 15 | JPEG XL 12 MP lossy | 107.498 → 34.579 (-67.8%) | 166.450 → 80.476 (-51.7%) |
| macOS 15 | JPEG XL 24 MP lossless | 297.358 → 226.713 (-23.8%) | 417.827 → 270.993 (-35.1%) |
| macOS 15 | GIF 800 × 600 | 2.402 → 2.123 (-11.6%) | 4.601 → 3.981 (-13.5%) |
| macOS 15 | Animated WebP 1080p | 14.927 → 12.476 (-16.4%) | 19.847 → 16.766 (-15.5%) |
| macOS 15 | APNG 1080p | 24.369 → 21.411 (-12.1%) | 30.784 → 35.569 (+15.5%) |
| macOS 26 | JPEG XL 12 MP lossy | 136.442 → 43.762 (-67.9%) | 170.160 → 61.006 (-64.1%) |
| macOS 26 | JPEG XL 24 MP lossless | 343.822 → 207.262 (-39.7%) | 445.027 → 314.876 (-29.2%) |
| macOS 26 | GIF 800 × 600 | 2.285 → 2.122 (-7.1%) | 4.372 → 3.718 (-14.9%) |
| macOS 26 | Animated WebP 1080p | 16.927 → 13.777 (-18.6%) | 39.210 → 39.918 (+1.8%) |
| macOS 26 | APNG 1080p | 30.412 → 28.651 (-5.8%) | 44.692 → 42.483 (-4.9%) |

## Time to first display across all 15 still images

The [test entry point](../tools/stage45_paint.cpp) invokes the original viewer’s AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The [test builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52110512408) use a disposable checkout. The release app contains no timing entry point. Each file runs in eight fresh processes, alternating old, new, new, old and the reverse. Each cell is the median of four timings in ms per build. Tests use the CPV-2 files on disk with filesystem caching. The first column starts at the C++ entry point, excluding earlier loader work. The second starts at the open request. Both stop when AppKit’s display call returns. Compositor and monitor latency are outside the measurement.

### Full set on macOS 26 arm64

| Input | Entry to display | Open request to display |
| --- | ---: | ---: |
| JPEG 12 MP baseline | 620.32 → 728.50 (+17.44%) | 256.35 → 258.25 (+0.74%) |
| JPEG 24 MP progressive | 867.70 → 969.20 (+11.70%) | 437.20 → 580.70 (+32.82%) |
| JPEG 48 MP baseline | 1337.47 → 1982.04 (+48.19%) | 447.82 → 480.28 (+7.25%) |
| PNG 4 MP RGB | 506.08 → 467.76 (-7.57%) | 105.08 → 111.05 (+5.69%) |
| PNG 12 MP RGBA | 578.93 → 671.80 (+16.04%) | 244.95 → 236.98 (-3.25%) |
| WebP 4 MP lossless | 450.34 → 414.86 (-7.88%) | 102.79 → 123.38 (+20.04%) |
| WebP 12 MP lossy | 694.19 → 734.83 (+5.85%) | 327.81 → 351.88 (+7.34%) |
| HEIC 12 MP 8-bit | 698.98 → 896.88 (+28.31%) | 353.30 → 411.86 (+16.58%) |
| HEIC 48 MP 10-bit | 2867.98 → 3188.36 (+11.17%) | 1396.23 → 1397.41 (+0.08%) |
| AVIF 4 MP 8-bit | 851.29 → 812.61 (-4.54%) | 410.62 → 369.71 (-9.96%) |
| AVIF 12 MP 10-bit | 1054.29 → 1126.19 (+6.82%) | 701.76 → 710.83 (+1.29%) |
| JPEG XL 12 MP lossy | 784.04 → 505.08 (-35.58%) | 464.96 → 221.77 (-52.30%) |
| JPEG XL 24 MP lossless | 1066.52 → 966.26 (-9.40%) | 656.61 → 497.88 (-24.17%) |
| GIF 800 x 600 | 448.40 → 417.66 (-6.86%) | 86.69 → 91.57 (+5.63%) |
| BMP 12 MP | 462.36 → 435.54 (-5.80%) | 179.54 → 163.20 (-9.10%) |
| BMP 48 MP | 2056.51 → 1192.23 (-42.03%) | 624.52 → 468.99 (-24.90%) |
| **Sum of 15 still-image medians** | 14897.01 → 15092.16 (+1.31%) | 6709.56 → 6384.19 (-4.85%) |

### Full set on macOS 15 arm64

| Input | Entry to display | Open request to display |
| --- | ---: | ---: |
| JPEG 12 MP baseline | 203.15 → 203.96 (+0.40%) | 86.32 → 79.53 (-7.87%) |
| JPEG 24 MP progressive | 419.39 → 520.24 (+24.05%) | 280.77 → 261.34 (-6.92%) |
| JPEG 48 MP baseline | 264.78 → 284.45 (+7.43%) | 160.89 → 166.57 (+3.53%) |
| PNG 4 MP RGB | 156.56 → 156.92 (+0.23%) | 39.71 → 36.53 (-8.02%) |
| PNG 12 MP RGBA | 210.89 → 216.00 (+2.42%) | 104.13 → 112.70 (+8.23%) |
| WebP 4 MP lossless | 132.92 → 135.64 (+2.04%) | 35.33 → 33.06 (-6.42%) |
| WebP 12 MP lossy | 288.70 → 309.52 (+7.21%) | 188.04 → 200.39 (+6.57%) |
| HEIC 12 MP 8-bit | 297.74 → 282.07 (-5.27%) | 190.62 → 185.15 (-2.87%) |
| HEIC 48 MP 10-bit | 854.49 → 884.68 (+3.53%) | 751.13 → 767.50 (+2.18%) |
| AVIF 4 MP 8-bit | 312.21 → 300.30 (-3.81%) | 212.79 → 201.45 (-5.33%) |
| AVIF 12 MP 10-bit | 461.85 → 465.50 (+0.79%) | 363.80 → 371.31 (+2.07%) |
| JPEG XL 12 MP lossy | 335.59 → 211.06 (-37.11%) | 225.11 → 94.98 (-57.81%) |
| JPEG XL 24 MP lossless | 387.03 → 331.15 (-14.44%) | 291.61 → 228.95 (-21.49%) |
| GIF 800 x 600 | 132.58 → 135.59 (+2.28%) | 32.91 → 31.98 (-2.83%) |
| BMP 12 MP | 142.19 → 137.59 (-3.24%) | 44.57 → 35.47 (-20.41%) |
| BMP 48 MP | 181.06 → 184.46 (+1.88%) | 84.24 → 86.12 (+2.23%) |
| **Sum of 15 still-image medians** | 4648.55 → 4623.52 (-0.54%) | 3059.08 → 2861.07 (-6.47%) |

### macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.4.2 → 1.4.3. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 26 | 2175.0 → 2085.2 (-4.13%) | 932.7 → 852.3 (-8.62%) | 501.3 → 424.8 (-15.26%) | 2612.2 → 2271.0 (-13.06%) |
| macOS 15 | 1932.8 → 1832.9 (-5.17%) | 1023.3 → 994.6 (-2.80%) | 519.3 → 432.3 (-16.75%) | 2613.0 → 2266.4 (-13.27%) |

## Opening files through the Apple viewer

The [file probe](../tools/stage25_mac_io.cpp) opens each input through the viewer’s native Media constructor. Each case ran in both orders, one alternating group per input. This is a different measurement from decoding the entire in-memory CPV-2 suite or starting the viewer and drawing through AppKit. Times are in ms. SD is the population standard deviation across four run medians. The repeated p95 is the mean of the slowest of five opens in each run.

### macOS 15 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 48.40 → 54.67 (+13.0%) | 0.49 → 0.48 (-1.9%) | 0.67 → 0.64 (-4.8%) | 0.02 → 0.02 |
| JPEG 24 MP progressive | 138.58 → 140.03 (+1.0%) | 132.07 → 146.89 (+11.2%) | 138.07 → 155.33 (+12.5%) | 5.02 → 16.61 |
| JPEG 48 MP baseline | 67.41 → 71.28 (+5.8%) | 63.38 → 72.68 (+14.7%) | 68.61 → 86.02 (+25.4%) | 2.74 → 3.16 |
| PNG 4 MP RGB | 17.79 → 13.80 (-22.4%) | 0.08 → 0.07 (-1.1%) | 0.10 → 0.10 (-0.1%) | 0.01 → 0.02 |
| PNG 12 MP RGBA | 44.33 → 48.85 (+10.2%) | 0.72 → 0.74 (+3.0%) | 0.90 → 0.89 (-0.8%) | 0.03 → 0.02 |
| WebP 4 MP lossless | 12.28 → 8.27 (-32.7%) | 0.16 → 0.15 (-4.1%) | 0.27 → 0.24 (-11.3%) | 0.03 → 0.01 |
| WebP 12 MP lossy | 109.37 → 108.40 (-0.9%) | 0.21 → 0.23 (+8.8%) | 0.33 → 0.31 (-5.9%) | 0.06 → 0.05 |
| HEIC 12 MP 8-bit | 114.97 → 118.13 (+2.7%) | 0.09 → 0.09 (-2.4%) | 0.13 → 0.11 (-19.8%) | 0.02 → 0.01 |
| HEIC 48 MP 10-bit | 410.70 → 439.33 (+7.0%) | 381.29 → 439.84 (+15.4%) | 408.42 → 486.82 (+19.2%) | 16.04 → 67.54 |
| AVIF 4 MP 8-bit | 112.73 → 106.04 (-5.9%) | 0.08 → 0.06 (-27.8%) | 0.14 → 0.12 (-18.5%) | 0.03 → 0.01 |
| AVIF 12 MP 10-bit | 227.73 → 229.29 (+0.7%) | 0.18 → 0.17 (-7.2%) | 0.25 → 0.23 (-9.3%) | 0.03 → 0.02 |
| JPEG XL 12 MP lossy | 130.16 → 50.58 (-61.1%) | 0.17 → 0.16 (-3.4%) | 0.29 → 0.20 (-30.7%) | 0.02 → 0.03 |
| JPEG XL 24 MP lossless | 361.33 → 321.70 (-11.0%) | 355.13 → 246.63 (-30.6%) | 391.19 → 295.74 (-24.4%) | 16.58 → 16.13 |
| BMP 12 MP | 27.53 → 32.18 (+16.9%) | 16.49 → 16.28 (-1.3%) | 19.65 → 19.68 (+0.1%) | 1.91 → 1.29 |
| BMP 48 MP | 109.49 → 90.30 (-17.5%) | 72.74 → 70.09 (-3.6%) | 85.94 → 77.39 (-10.0%) | 4.60 → 4.87 |

### macOS 26 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 89.85 → 237.53 (+164.4%) | 0.47 → 0.51 (+8.6%) | 1.88 → 0.75 (-60.2%) | 0.10 → 0.18 |
| JPEG 24 MP progressive | 177.66 → 185.26 (+4.3%) | 142.07 → 145.74 (+2.6%) | 153.99 → 169.15 (+9.8%) | 16.52 → 15.48 |
| JPEG 48 MP baseline | 69.45 → 85.59 (+23.2%) | 62.80 → 63.15 (+0.6%) | 73.93 → 74.49 (+0.7%) | 10.74 → 6.47 |
| PNG 4 MP RGB | 19.09 → 20.68 (+8.3%) | 0.07 → 0.08 (+8.2%) | 0.13 → 0.13 (-2.3%) | 0.01 → 0.02 |
| PNG 12 MP RGBA | 57.90 → 55.52 (-4.1%) | 0.61 → 0.51 (-17.6%) | 1.11 → 0.85 (-22.9%) | 0.14 → 0.03 |
| WebP 4 MP lossless | 14.66 → 13.27 (-9.5%) | 0.13 → 0.14 (+6.6%) | 0.31 → 0.24 (-21.0%) | 0.01 → 0.01 |
| WebP 12 MP lossy | 106.52 → 105.80 (-0.7%) | 0.19 → 0.19 (+2.8%) | 0.24 → 0.27 (+12.6%) | 0.03 → 0.01 |
| HEIC 12 MP 8-bit | 120.77 → 125.57 (+4.0%) | 0.13 → 0.12 (-6.6%) | 0.15 → 0.21 (+42.3%) | 0.03 → 0.03 |
| HEIC 48 MP 10-bit | 436.56 → 370.28 (-15.2%) | 331.92 → 334.79 (+0.9%) | 388.74 → 365.44 (-6.0%) | 17.74 → 32.04 |
| AVIF 4 MP 8-bit | 127.19 → 142.76 (+12.2%) | 0.08 → 0.10 (+16.6%) | 0.12 → 0.14 (+19.5%) | 0.05 → 0.03 |
| AVIF 12 MP 10-bit | 238.03 → 251.90 (+5.8%) | 0.17 → 0.15 (-8.0%) | 0.21 → 0.19 (-9.2%) | 0.02 → 0.01 |
| JPEG XL 12 MP lossy | 182.20 → 63.30 (-65.3%) | 0.19 → 0.16 (-16.6%) | 0.28 → 0.32 (+12.8%) | 0.01 → 0.02 |
| JPEG XL 24 MP lossless | 398.67 → 298.29 (-25.2%) | 315.82 → 229.27 (-27.4%) | 338.28 → 258.78 (-23.5%) | 20.62 → 28.03 |
| BMP 12 MP | 36.80 → 31.65 (-14.0%) | 15.41 → 15.93 (+3.4%) | 18.18 → 18.13 (-0.3%) | 2.24 → 0.98 |
| BMP 48 MP | 99.59 → 97.78 (-1.8%) | 62.68 → 61.49 (-1.9%) | 68.75 → 71.40 (+3.8%) | 14.90 → 7.57 |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.4.2 → 1.4.3 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 61.18 → 60.23 | 59.31 → 58.94 | 61.33 → 62.86 |
| Windows ARM64 | 65.09 → 57.33 | 53.77 → 53.74 | 55.61 → 61.99 |
| macOS arm64 | 1409.97 → 527.00 | 676.60 → 405.42 | 936.27 → 704.66 |

The native 1.4.3 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.85 | 7.89 | 7.89 | 952.865 |
| Windows ARM64 | 9.39 | 9.43 | 9.43 | 605.622 |
| macOS arm64 | 6.30 | 6.30 | 6.30 | 584.319 |

## Binary sizes

KiB, 1.4.2 → 1.4.3. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6980.5 → 7002.5 | 4865.5 → 4882.0 | 13321.0 → 13359.5 | 459.5 → 459.5 |
| Windows ARM64 | 6552.5 → 6574.0 | 4419.0 → 4434.5 | 12433.0 → 12470.0 | 459.5 → 459.5 |
| macOS arm64 | 6166.3 → 6186.8 | 5499.3 → 5519.5 | 5887.5 → 5909.4 | — |

## Native regression

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 200 | 0 |
| Windows ARM64 | 200 | 0 |
| macOS 26 arm64 | 196 | 0 |
| Linux x64 | 194 | 0 |
| Linux ARM64 | 194 | 0 |
| macOS 15 arm64 | 196 | 0 |
| **Total** | **1180** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

## Performance

The reference is 1.4.2. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.4.3. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V74 80-Core Processor | 18642.37 → 20369.18 (+9.3%) | 20934.65 → 23924.45 (+14.3%) | 63985.05 → 74761.07 (+16.8%) | 21334.71 → 23573.79 (+10.5%) | 584.31 → 584.32 (+0.0%) |
| Windows ARM64 | Cobalt 100 | 21124.44 → 23620.08 (+11.8%) | 21838.46 → 27446.87 (+25.7%) | 95550.64 → 140207.37 (+46.7%) | 24647.53 → 28651.75 (+16.2%) | 591.81 → 588.07 (-0.6%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 28558.56 → 27838.85 (-2.5%) | 28759.35 → 34924.85 (+21.4%) | 91001.28 → 121775.11 (+33.8%) | 32047.74 → 32974.92 (+2.9%) | 1090.24 → 1090.92 (+0.1%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 25361.55 → 25670.98 (+1.2%) | 31893.71 → 33290.13 (+4.4%) | 103838.23 → 117734.02 (+13.4%) | 29842.61 → 30665.93 (+2.8%) | 997.30 → 1052.74 (+5.6%) |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The HEIC and AVIF thumbnail cases are 12 MP and 4 MP respectively, both 8-bit. JPEG XL is 12 MP lossy. The labels correspond to CPV-2 inputs 4, 7, 9 and 11. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 26 arm64 | PNG 96 px | 47.61 → 42.02 (-11.8%) | 48.42 → 43.15 (-10.9%) | 58.17 → 48.13 (-17.2%) | 5.56 → 3.62 |
| macOS 26 arm64 | PNG 128 px | 55.33 → 39.61 (-28.4%) | 50.82 → 40.19 (-20.9%) | 149.99 → 43.06 (-71.3%) | 13.15 → 0.87 |
| macOS 26 arm64 | PNG 256 px | 43.70 → 42.45 (-2.9%) | 48.51 → 43.83 (-9.7%) | 60.66 → 50.79 (-16.3%) | 3.72 → 3.09 |
| macOS 26 arm64 | PNG 512 px | 50.93 → 39.29 (-22.9%) | 48.71 → 43.69 (-10.3%) | 67.29 → 50.56 (-24.9%) | 6.93 → 2.46 |
| macOS 26 arm64 | PNG 1024 px | 45.92 → 41.91 (-8.7%) | 48.86 → 43.27 (-11.4%) | 58.09 → 49.93 (-14.0%) | 4.56 → 2.75 |
| macOS 26 arm64 | HEIC 96 px | 88.85 → 97.32 (+9.5%) | 88.30 → 92.18 (+4.4%) | 94.98 → 111.53 (+17.4%) | 7.70 → 4.04 |
| macOS 26 arm64 | HEIC 128 px | 86.92 → 91.89 (+5.7%) | 86.43 → 92.60 (+7.1%) | 110.99 → 104.98 (-5.4%) | 11.62 → 2.58 |
| macOS 26 arm64 | HEIC 256 px | 95.22 → 99.20 (+4.2%) | 95.71 → 84.62 (-11.6%) | 120.13 → 108.12 (-10.0%) | 13.18 → 5.63 |
| macOS 26 arm64 | HEIC 512 px | 89.99 → 97.99 (+8.9%) | 85.78 → 85.85 (+0.1%) | 99.24 → 96.25 (-3.0%) | 17.42 → 5.88 |
| macOS 26 arm64 | HEIC 1024 px | 93.57 → 90.35 (-3.4%) | 95.70 → 91.96 (-3.9%) | 104.48 → 100.12 (-4.2%) | 14.83 → 8.80 |
| macOS 26 arm64 | AVIF 96 px | 97.02 → 118.45 (+22.1%) | 112.83 → 116.11 (+2.9%) | 149.37 → 135.37 (-9.4%) | 21.74 → 16.61 |
| macOS 26 arm64 | AVIF 128 px | 120.09 → 114.92 (-4.3%) | 112.50 → 119.61 (+6.3%) | 122.23 → 144.51 (+18.2%) | 17.42 → 7.62 |
| macOS 26 arm64 | AVIF 256 px | 118.15 → 126.34 (+6.9%) | 107.25 → 121.75 (+13.5%) | 120.66 → 162.84 (+35.0%) | 11.29 → 13.01 |
| macOS 26 arm64 | AVIF 512 px | 125.37 → 115.25 (-8.1%) | 120.47 → 120.14 (-0.3%) | 152.74 → 137.01 (-10.3%) | 12.51 → 11.96 |
| macOS 26 arm64 | AVIF 1024 px | 126.75 → 139.56 (+10.1%) | 121.90 → 116.51 (-4.4%) | 138.70 → 130.40 (-6.0%) | 19.61 → 14.29 |
| macOS 26 arm64 | JPEG XL 96 px | 127.25 → 49.72 (-60.9%) | 107.18 → 48.50 (-54.7%) | 131.03 → 65.29 (-50.2%) | 13.04 → 12.99 |
| macOS 26 arm64 | JPEG XL 128 px | 122.81 → 50.45 (-58.9%) | 113.88 → 47.07 (-58.7%) | 127.69 → 55.30 (-56.7%) | 11.98 → 15.02 |
| macOS 26 arm64 | JPEG XL 256 px | 129.37 → 50.99 (-60.6%) | 113.13 → 44.40 (-60.8%) | 151.80 → 52.77 (-65.2%) | 13.64 → 13.59 |
| macOS 26 arm64 | JPEG XL 512 px | 117.34 → 45.48 (-61.2%) | 119.73 → 47.65 (-60.2%) | 135.75 → 54.83 (-59.6%) | 3.79 → 12.19 |
| macOS 26 arm64 | JPEG XL 1024 px | 117.75 → 58.48 (-50.3%) | 122.30 → 50.87 (-58.4%) | 139.12 → 63.80 (-54.1%) | 12.39 → 8.21 |
| macOS 15 arm64 | PNG 96 px | 36.71 → 37.94 (+3.4%) | 35.54 → 37.88 (+6.6%) | 39.32 → 39.34 (+0.0%) | 0.87 → 1.33 |
| macOS 15 arm64 | PNG 128 px | 38.66 → 39.98 (+3.4%) | 36.68 → 37.99 (+3.6%) | 39.72 → 40.01 (+0.7%) | 1.33 → 1.53 |
| macOS 15 arm64 | PNG 256 px | 36.52 → 38.22 (+4.6%) | 36.41 → 38.27 (+5.1%) | 39.25 → 40.50 (+3.2%) | 1.04 → 1.51 |
| macOS 15 arm64 | PNG 512 px | 36.47 → 38.30 (+5.0%) | 36.04 → 38.68 (+7.3%) | 38.22 → 43.49 (+13.8%) | 0.60 → 3.02 |
| macOS 15 arm64 | PNG 1024 px | 37.60 → 41.72 (+11.0%) | 37.71 → 38.20 (+1.3%) | 42.45 → 40.85 (-3.8%) | 1.82 → 1.33 |
| macOS 15 arm64 | HEIC 96 px | 97.09 → 104.70 (+7.8%) | 95.24 → 98.87 (+3.8%) | 110.14 → 103.64 (-5.9%) | 4.25 → 5.89 |
| macOS 15 arm64 | HEIC 128 px | 96.08 → 102.75 (+6.9%) | 96.58 → 97.71 (+1.2%) | 104.82 → 108.52 (+3.5%) | 1.82 → 8.54 |
| macOS 15 arm64 | HEIC 256 px | 111.70 → 115.85 (+3.7%) | 105.04 → 105.37 (+0.3%) | 127.15 → 116.45 (-8.4%) | 14.60 → 16.58 |
| macOS 15 arm64 | HEIC 512 px | 98.98 → 97.95 (-1.0%) | 107.45 → 109.86 (+2.2%) | 120.85 → 124.54 (+3.0%) | 12.13 → 12.49 |
| macOS 15 arm64 | HEIC 1024 px | 120.49 → 127.81 (+6.1%) | 109.36 → 122.51 (+12.0%) | 121.28 → 136.67 (+12.7%) | 8.12 → 28.79 |
| macOS 15 arm64 | AVIF 96 px | 110.11 → 115.02 (+4.5%) | 108.58 → 104.07 (-4.2%) | 115.15 → 114.99 (-0.1%) | 8.73 → 5.26 |
| macOS 15 arm64 | AVIF 128 px | 109.34 → 118.55 (+8.4%) | 106.14 → 104.81 (-1.3%) | 114.03 → 120.63 (+5.8%) | 6.42 → 4.54 |
| macOS 15 arm64 | AVIF 256 px | 109.88 → 104.92 (-4.5%) | 109.99 → 106.24 (-3.4%) | 117.99 → 125.82 (+6.6%) | 5.48 → 6.19 |
| macOS 15 arm64 | AVIF 512 px | 112.89 → 109.51 (-3.0%) | 110.31 → 104.87 (-4.9%) | 121.18 → 110.54 (-8.8%) | 7.23 → 2.04 |
| macOS 15 arm64 | AVIF 1024 px | 117.51 → 106.84 (-9.1%) | 114.04 → 106.71 (-6.4%) | 121.66 → 114.14 (-6.2%) | 8.52 → 2.19 |
| macOS 15 arm64 | JPEG XL 96 px | 127.77 → 50.04 (-60.8%) | 117.34 → 50.27 (-57.2%) | 124.57 → 54.49 (-56.3%) | 8.36 → 7.21 |
| macOS 15 arm64 | JPEG XL 128 px | 117.62 → 52.70 (-55.2%) | 127.69 → 48.46 (-62.0%) | 135.73 → 53.43 (-60.6%) | 18.99 → 6.69 |
| macOS 15 arm64 | JPEG XL 256 px | 135.57 → 47.52 (-65.0%) | 133.96 → 44.97 (-66.4%) | 151.90 → 53.64 (-64.7%) | 19.27 → 5.50 |
| macOS 15 arm64 | JPEG XL 512 px | 128.10 → 49.59 (-61.3%) | 127.85 → 55.18 (-56.8%) | 146.64 → 84.28 (-42.5%) | 23.90 → 11.34 |
| macOS 15 arm64 | JPEG XL 1024 px | 132.20 → 58.58 (-55.7%) | 128.45 → 56.51 (-56.0%) | 137.53 → 65.39 (-52.5%) | 20.67 → 7.89 |

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. Throughput is in GPix/s. For 1.4.2 the recorded rates are converted using the number of output pixels per thumbnail or frame. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 49.90 → 49.71 (-0.4%) | 50.06 → 53.54 (+6.9%) | 0.03 → 0.06 | 0.240469 → 0.241393 (+0.4%) |
| JPEG 24 MP progressive | 189.16 → 197.17 (+4.2%) | 197.47 → 207.53 (+5.1%) | 0.03 → 3.14 | 0.126875 → 0.121752 (-4.0%) |
| JPEG 48 MP baseline | 114.56 → 115.98 (+1.2%) | 126.36 → 131.01 (+3.7%) | 0.12 → 1.92 | 0.419001 → 0.413969 (-1.2%) |
| PNG 4 MP RGB | 10.44 → 10.66 (+2.0%) | 10.50 → 10.72 (+2.1%) | 0.01 → 0.06 | 0.382975 → 0.375416 (-2.0%) |
| PNG 12 MP RGBA | 59.94 → 59.36 (-1.0%) | 61.28 → 60.05 (-2.0%) | 0.12 → 0.04 | 0.200215 → 0.202145 (+1.0%) |
| WebP 4 MP lossless | 5.96 → 4.84 (-18.8%) | 6.13 → 4.87 (-20.5%) | 0.07 → 0.01 | 0.670927 → 0.826149 (+23.1%) |
| WebP 12 MP lossy | 173.92 → 173.15 (-0.4%) | 178.85 → 181.56 (+1.5%) | 0.42 → 0.23 | 0.068997 → 0.069305 (+0.4%) |
| HEIC 12 MP 8-bit | 121.31 → 111.13 (-8.4%) | 123.06 → 111.90 (-9.1%) | 9.55 → 0.91 | 0.099539 → 0.107989 (+8.5%) |
| HEIC 48 MP 10-bit | 516.09 → 471.36 (-8.7%) | 521.35 → 478.73 (-8.2%) | 41.89 → 3.25 | 0.093623 → 0.101838 (+8.8%) |
| AVIF 4 MP 8-bit | 171.00 → 169.23 (-1.0%) | 173.29 → 174.24 (+0.5%) | 1.42 → 0.54 | 0.023393 → 0.023636 (+1.0%) |
| AVIF 12 MP 10-bit | 349.53 → 342.05 (-2.1%) | 388.18 → 358.70 (-7.6%) | 11.87 → 2.66 | 0.034371 → 0.035084 (+2.1%) |
| JPEG XL 12 MP lossy | 175.98 → 52.49 (-70.2%) | 180.01 → 53.93 (-70.0%) | 0.22 → 0.19 | 0.068189 → 0.228612 (+235.3%) |
| JPEG XL 24 MP lossless | 421.49 → 192.10 (-54.4%) | 432.55 → 197.39 (-54.4%) | 1.39 → 0.60 | 0.056942 → 0.124936 (+119.4%) |
| BMP 12 MP | 7.66 → 7.65 (-0.2%) | 8.02 → 7.68 (-4.2%) | 0.01 → 0.02 | 1.565957 → 1.568553 (+0.2%) |
| BMP 48 MP | 30.10 → 30.04 (-0.2%) | 30.36 → 30.92 (+1.9%) | 0.06 → 0.04 | 1.594945 → 1.597609 (+0.2%) |
| JPEG 256 px | 17.15 → 17.12 (-0.2%) | 17.47 → 17.25 (-1.2%) | 0.08 → 0.08 | 0.002866 → 0.002871 (+0.2%) |
| PNG 256 px | 49.77 → 50.05 (+0.6%) | 50.02 → 52.68 (+5.3%) | 0.04 → 0.05 | 0.000988 → 0.000982 (-0.6%) |
| WebP 256 px | 178.61 → 178.40 (-0.1%) | 184.37 → 186.82 (+1.3%) | 0.87 → 0.03 | 0.000275 → 0.000276 (+0.1%) |
| HEIC 256 px | 117.31 → 116.39 (-0.8%) | 132.11 → 118.53 (-10.3%) | 0.21 → 0.26 | 0.000419 → 0.000422 (+0.8%) |
| AVIF 256 px | 172.20 → 172.72 (+0.3%) | 173.82 → 187.93 (+8.1%) | 0.34 → 2.25 | 0.000381 → 0.000379 (-0.3%) |
| JPEG XL 256 px | 179.89 → 56.99 (-68.3%) | 188.66 → 63.11 (-66.5%) | 0.15 → 0.27 | 0.000273 → 0.000863 (+215.7%) |
| GIF 256 px | 1.60 → 1.65 (+3.1%) | 1.61 → 1.68 (+4.1%) | 0.01 → 0.00 | 0.030811 → 0.029869 (-3.1%) |
| Animated WebP 256 px | 11.79 → 9.35 (-20.7%) | 12.64 → 9.39 (-25.7%) | 0.57 → 0.05 | 0.003135 → 0.003944 (+25.8%) |
| APNG 256 px | 7.90 → 7.94 (+0.4%) | 7.99 → 8.13 (+1.8%) | 0.00 → 0.01 | 0.004664 → 0.004645 (-0.4%) |
| BMP 256 px | 7.54 → 7.63 (+1.3%) | 7.76 → 7.79 (+0.4%) | 0.06 → 0.02 | 0.006521 → 0.006439 (-1.3%) |
| GIF 800 x 600 | 3.50 → 3.49 (-0.1%) | 3.92 → 3.78 (-3.8%) | 0.20 → 0.07 | 1.653266 → 1.650495 (-0.2%) |
| Animated WebP 1080p | 37.82 → 25.62 (-32.3%) | 39.22 → 27.26 (-30.5%) | 0.21 → 0.04 | 0.658027 → 0.971253 (+47.6%) |
| APNG 1080p | 35.29 → 32.61 (-7.6%) | 36.67 → 36.71 (+0.1%) | 0.69 → 0.15 | 0.705432 → 0.762979 (+8.2%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 56.87 → 56.95 (+0.1%) | 58.60 → 57.27 (-2.3%) | 0.16 → 0.08 | 0.211006 → 0.210698 (-0.1%) |
| JPEG 24 MP progressive | 152.12 → 152.46 (+0.2%) | 160.63 → 153.15 (-4.7%) | 1.04 → 0.22 | 0.157779 → 0.157421 (-0.2%) |
| JPEG 48 MP baseline | 81.29 → 80.65 (-0.8%) | 83.08 → 81.51 (-1.9%) | 0.16 → 0.29 | 0.590482 → 0.595201 (+0.8%) |
| PNG 4 MP RGB | 8.16 → 8.62 (+5.6%) | 8.21 → 8.96 (+9.1%) | 0.04 → 0.06 | 0.489960 → 0.463813 (-5.3%) |
| PNG 12 MP RGBA | 57.52 → 57.72 (+0.3%) | 58.44 → 58.16 (-0.5%) | 0.01 → 0.21 | 0.208618 → 0.207903 (-0.3%) |
| WebP 4 MP lossless | 5.40 → 2.49 (-53.9%) | 5.59 → 2.51 (-55.1%) | 0.00 → 0.01 | 0.741269 → 1.606498 (+116.7%) |
| WebP 12 MP lossy | 121.05 → 121.31 (+0.2%) | 122.44 → 122.48 (+0.0%) | 0.12 → 0.06 | 0.099133 → 0.098917 (-0.2%) |
| HEIC 12 MP 8-bit | 124.60 → 123.90 (-0.6%) | 125.49 → 124.78 (-0.6%) | 0.19 → 0.02 | 0.096309 → 0.096852 (+0.6%) |
| HEIC 48 MP 10-bit | 505.86 → 505.22 (-0.1%) | 507.64 → 505.96 (-0.3%) | 0.96 → 0.30 | 0.094889 → 0.095009 (+0.1%) |
| AVIF 4 MP 8-bit | 173.37 → 173.46 (+0.1%) | 174.49 → 173.98 (-0.3%) | 0.06 → 0.44 | 0.023072 → 0.023060 (-0.1%) |
| AVIF 12 MP 10-bit | 325.63 → 324.85 (-0.2%) | 327.60 → 325.94 (-0.5%) | 0.10 → 0.42 | 0.036852 → 0.036940 (+0.2%) |
| JPEG XL 12 MP lossy | 163.53 → 38.74 (-76.3%) | 164.39 → 39.16 (-76.2%) | 0.66 → 0.02 | 0.073382 → 0.309761 (+322.1%) |
| JPEG XL 24 MP lossless | 296.52 → 149.42 (-49.6%) | 297.96 → 152.05 (-49.0%) | 0.73 → 0.25 | 0.080939 → 0.160625 (+98.5%) |
| BMP 12 MP | 5.64 → 5.49 (-2.6%) | 5.81 → 5.59 (-3.8%) | 0.03 → 0.01 | 2.129255 → 2.186354 (+2.7%) |
| BMP 48 MP | 23.11 → 22.70 (-1.8%) | 23.88 → 24.12 (+1.0%) | 0.03 → 0.11 | 2.077117 → 2.114620 (+1.8%) |
| JPEG 256 px | 18.57 → 18.34 (-1.2%) | 18.64 → 18.38 (-1.4%) | 0.06 → 0.00 | 0.002647 → 0.002680 (+1.2%) |
| PNG 256 px | 56.96 → 56.82 (-0.2%) | 57.03 → 57.07 (+0.1%) | 0.10 → 0.11 | 0.000863 → 0.000865 (+0.2%) |
| WebP 256 px | 124.45 → 124.46 (+0.0%) | 125.28 → 125.42 (+0.1%) | 0.49 → 0.17 | 0.000395 → 0.000395 (-0.0%) |
| HEIC 256 px | 132.56 → 131.20 (-1.0%) | 133.13 → 134.26 (+0.8%) | 0.45 → 0.19 | 0.000371 → 0.000375 (+1.0%) |
| AVIF 256 px | 178.79 → 178.78 (-0.0%) | 180.26 → 179.02 (-0.7%) | 0.04 → 0.66 | 0.000367 → 0.000367 (+0.0%) |
| JPEG XL 256 px | 167.14 → 41.42 (-75.2%) | 167.96 → 41.74 (-75.1%) | 0.14 → 0.12 | 0.000294 → 0.001187 (+303.6%) |
| GIF 256 px | 1.19 → 0.85 (-28.0%) | 1.21 → 0.91 (-25.1%) | 0.03 → 0.01 | 0.041503 → 0.057630 (+38.9%) |
| Animated WebP 256 px | 10.98 → 6.73 (-38.8%) | 11.04 → 7.05 (-36.2%) | 0.07 → 0.01 | 0.003357 → 0.005481 (+63.3%) |
| APNG 256 px | 7.06 → 7.05 (-0.1%) | 7.23 → 7.17 (-0.9%) | 0.00 → 0.01 | 0.005221 → 0.005228 (+0.1%) |
| BMP 256 px | 8.48 → 8.11 (-4.4%) | 8.80 → 8.38 (-4.7%) | 0.03 → 0.14 | 0.005795 → 0.006064 (+4.6%) |
| GIF 800 x 600 | 2.03 → 1.72 (-15.3%) | 2.11 → 1.80 (-14.5%) | 0.02 → 0.02 | 2.839636 → 3.352387 (+18.1%) |
| Animated WebP 1080p | 27.61 → 10.65 (-61.4%) | 27.73 → 10.90 (-60.7%) | 0.09 → 0.08 | 0.901247 → 2.337471 (+159.4%) |
| APNG 1080p | 24.94 → 24.17 (-3.1%) | 25.25 → 24.46 (-3.1%) | 0.09 → 0.00 | 0.997633 → 1.029497 (+3.2%) |

### macOS 26 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 49.39 → 49.43 (+0.1%) | 55.70 → 57.25 (+2.8%) | 9.19 → 7.46 | 0.252170 → 0.248235 (-1.6%) |
| JPEG 24 MP progressive | 135.04 → 161.22 (+19.4%) | 150.21 → 181.52 (+20.8%) | 16.54 → 14.11 | 0.180532 → 0.149995 (-16.9%) |
| JPEG 48 MP baseline | 60.51 → 67.89 (+12.2%) | 83.51 → 75.76 (-9.3%) | 11.08 → 7.95 | 0.823033 → 0.717529 (-12.8%) |
| PNG 4 MP RGB | 5.90 → 6.27 (+6.3%) | 7.27 → 7.25 (-0.3%) | 0.52 → 0.31 | 0.683433 → 0.639574 (-6.4%) |
| PNG 12 MP RGBA | 61.96 → 71.09 (+14.7%) | 72.13 → 74.99 (+4.0%) | 7.76 → 3.52 | 0.197020 → 0.169222 (-14.1%) |
| WebP 4 MP lossless | 1.63 → 1.54 (-5.2%) | 2.25 → 2.06 (-8.3%) | 0.17 → 0.07 | 2.489455 → 2.601191 (+4.5%) |
| WebP 12 MP lossy | 96.30 → 96.83 (+0.6%) | 107.03 → 106.40 (-0.6%) | 10.34 → 9.39 | 0.126094 → 0.125126 (-0.8%) |
| HEIC 12 MP 8-bit | 90.20 → 98.17 (+8.8%) | 108.47 → 110.32 (+1.7%) | 8.92 → 9.53 | 0.134391 → 0.123379 (-8.2%) |
| HEIC 48 MP 10-bit | 383.37 → 401.09 (+4.6%) | 462.73 → 478.03 (+3.3%) | 47.10 → 36.03 | 0.127133 → 0.120642 (-5.1%) |
| AVIF 4 MP 8-bit | 122.66 → 139.75 (+13.9%) | 146.37 → 167.09 (+14.2%) | 17.89 → 21.86 | 0.033357 → 0.029296 (-12.2%) |
| AVIF 12 MP 10-bit | 231.84 → 257.17 (+10.9%) | 245.07 → 283.53 (+15.7%) | 31.89 → 20.40 | 0.052887 → 0.046957 (-11.2%) |
| JPEG XL 12 MP lossy | 126.79 → 42.66 (-66.4%) | 139.37 → 54.64 (-60.8%) | 26.03 → 3.60 | 0.098139 → 0.283368 (+188.7%) |
| JPEG XL 24 MP lossless | 374.70 → 213.42 (-43.0%) | 414.91 → 225.94 (-45.5%) | 69.09 → 8.46 | 0.066269 → 0.112628 (+70.0%) |
| BMP 12 MP | 3.82 → 4.07 (+6.7%) | 4.66 → 4.42 (-5.2%) | 0.22 → 0.35 | 3.152816 → 2.967404 (-5.9%) |
| BMP 48 MP | 14.76 → 14.08 (-4.6%) | 19.99 → 16.95 (-15.2%) | 1.50 → 1.99 | 3.286043 → 3.469993 (+5.6%) |
| JPEG 256 px | 23.32 → 21.05 (-9.8%) | 26.54 → 24.49 (-7.7%) | 2.48 → 2.83 | 0.002131 → 0.002374 (+11.4%) |
| PNG 256 px | 46.16 → 46.84 (+1.5%) | 55.09 → 53.77 (-2.4%) | 3.06 → 3.08 | 0.001069 → 0.001054 (-1.4%) |
| WebP 256 px | 101.35 → 107.13 (+5.7%) | 114.31 → 117.59 (+2.9%) | 9.13 → 11.92 | 0.000489 → 0.000465 (-5.0%) |
| HEIC 256 px | 106.99 → 101.47 (-5.2%) | 121.92 → 117.21 (-3.9%) | 18.82 → 14.03 | 0.000475 → 0.000495 (+4.3%) |
| AVIF 256 px | 137.53 → 123.84 (-10.0%) | 146.24 → 134.97 (-7.7%) | 28.86 → 15.27 | 0.000500 → 0.000537 (+7.4%) |
| JPEG XL 256 px | 135.83 → 43.73 (-67.8%) | 149.88 → 49.28 (-67.1%) | 17.59 → 9.49 | 0.000368 → 0.001170 (+218.0%) |
| GIF 256 px | 0.98 → 0.69 (-29.7%) | 1.31 → 0.73 (-44.1%) | 0.19 → 0.08 | 0.052124 → 0.072170 (+38.5%) |
| Animated WebP 256 px | 5.53 → 4.03 (-27.2%) | 9.23 → 5.26 (-43.0%) | 2.23 → 0.77 | 0.007596 → 0.009466 (+24.6%) |
| APNG 256 px | 6.51 → 6.44 (-1.1%) | 7.75 → 8.74 (+12.8%) | 0.52 → 0.40 | 0.005700 → 0.005751 (+0.9%) |
| BMP 256 px | 4.17 → 4.01 (-3.8%) | 6.54 → 6.04 (-7.6%) | 0.37 → 0.16 | 0.011885 → 0.012266 (+3.2%) |
| GIF 800 x 600 | 2.16 → 1.67 (-22.8%) | 2.90 → 2.01 (-30.6%) | 0.48 → 0.09 | 2.774066 → 3.461421 (+24.8%) |
| Animated WebP 1080p | 19.07 → 14.69 (-23.0%) | 26.69 → 17.10 (-35.9%) | 2.88 → 2.26 | 1.332433 → 1.732344 (+30.0%) |
| APNG 1080p | 42.69 → 28.65 (-32.9%) | 54.74 → 46.80 (-14.5%) | 9.65 → 4.73 | 0.610400 → 0.889257 (+45.7%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 42.11 → 44.86 (+6.5%) | 48.24 → 50.01 (+3.7%) | 6.54 → 1.82 | 0.290981 → 0.267944 (-7.9%) |
| JPEG 24 MP progressive | 146.40 → 150.59 (+2.9%) | 185.95 → 167.43 (-10.0%) | 14.12 → 8.70 | 0.165453 → 0.159895 (-3.4%) |
| JPEG 48 MP baseline | 71.68 → 71.20 (-0.7%) | 85.96 → 91.03 (+5.9%) | 11.10 → 7.17 | 0.683562 → 0.681960 (-0.2%) |
| PNG 4 MP RGB | 7.63 → 8.28 (+8.6%) | 8.02 → 9.01 (+12.4%) | 0.55 → 0.47 | 0.526952 → 0.484582 (-8.0%) |
| PNG 12 MP RGBA | 65.07 → 67.77 (+4.2%) | 67.86 → 74.18 (+9.3%) | 3.97 → 6.00 | 0.185090 → 0.178458 (-3.6%) |
| WebP 4 MP lossless | 2.68 → 2.84 (+6.1%) | 3.35 → 4.02 (+20.1%) | 0.18 → 0.67 | 1.500655 → 1.472869 (-1.9%) |
| WebP 12 MP lossy | 93.48 → 98.69 (+5.6%) | 101.14 → 114.96 (+13.7%) | 4.35 → 8.59 | 0.128656 → 0.122518 (-4.8%) |
| HEIC 12 MP 8-bit | 99.65 → 100.61 (+1.0%) | 115.02 → 105.71 (-8.1%) | 7.59 → 9.72 | 0.121100 → 0.120404 (-0.6%) |
| HEIC 48 MP 10-bit | 417.73 → 402.99 (-3.5%) | 461.53 → 461.70 (+0.0%) | 38.02 → 30.60 | 0.115921 → 0.119858 (+3.4%) |
| AVIF 4 MP 8-bit | 114.42 → 124.62 (+8.9%) | 122.02 → 136.72 (+12.0%) | 14.84 → 25.14 | 0.035558 → 0.033321 (-6.3%) |
| AVIF 12 MP 10-bit | 234.94 → 226.16 (-3.7%) | 255.83 → 282.47 (+10.4%) | 13.46 → 25.52 | 0.051244 → 0.053777 (+4.9%) |
| JPEG XL 12 MP lossy | 121.58 → 41.24 (-66.1%) | 129.28 → 47.17 (-63.5%) | 4.95 → 3.51 | 0.098862 → 0.293075 (+196.4%) |
| JPEG XL 24 MP lossless | 337.22 → 230.52 (-31.6%) | 390.17 → 265.32 (-32.0%) | 47.67 → 14.89 | 0.072651 → 0.104549 (+43.9%) |
| BMP 12 MP | 5.91 → 7.63 (+29.1%) | 7.19 → 8.73 (+21.5%) | 0.80 → 1.20 | 2.072487 → 1.619488 (-21.9%) |
| BMP 48 MP | 28.99 → 29.34 (+1.2%) | 48.05 → 64.67 (+34.6%) | 1.84 → 3.62 | 1.662012 → 1.660710 (-0.1%) |
| JPEG 256 px | 17.69 → 21.31 (+20.4%) | 19.89 → 25.05 (+25.9%) | 0.85 → 3.23 | 0.002785 → 0.002360 (-15.3%) |
| PNG 256 px | 38.66 → 42.13 (+9.0%) | 42.21 → 49.86 (+18.1%) | 2.84 → 5.92 | 0.001278 → 0.001187 (-7.1%) |
| WebP 256 px | 97.83 → 101.38 (+3.6%) | 106.50 → 113.20 (+6.3%) | 10.61 → 10.48 | 0.000508 → 0.000490 (-3.5%) |
| HEIC 256 px | 103.14 → 104.11 (+0.9%) | 111.75 → 116.25 (+4.0%) | 9.76 → 9.72 | 0.000481 → 0.000476 (-1.0%) |
| AVIF 256 px | 113.22 → 115.82 (+2.3%) | 128.33 → 123.28 (-3.9%) | 11.67 → 12.00 | 0.000585 → 0.000572 (-2.2%) |
| JPEG XL 256 px | 128.32 → 41.42 (-67.7%) | 141.48 → 45.99 (-67.5%) | 12.24 → 2.98 | 0.000387 → 0.001192 (+208.2%) |
| GIF 256 px | 0.89 → 0.88 (-1.2%) | 1.06 → 1.17 (+9.6%) | 0.35 → 0.14 | 0.063697 → 0.057663 (-9.5%) |
| Animated WebP 256 px | 5.06 → 5.15 (+1.8%) | 5.70 → 7.34 (+28.7%) | 0.36 → 0.53 | 0.007324 → 0.007237 (-1.2%) |
| APNG 256 px | 6.04 → 6.96 (+15.3%) | 6.62 → 8.01 (+21.1%) | 0.36 → 1.18 | 0.006129 → 0.005445 (-11.2%) |
| BMP 256 px | 3.88 → 4.57 (+17.9%) | 5.22 → 5.77 (+10.4%) | 0.77 → 0.34 | 0.013225 → 0.010820 (-18.2%) |
| GIF 800 x 600 | 2.85 → 1.93 (-32.1%) | 3.66 → 2.89 (-21.1%) | 1.18 → 0.13 | 2.418479 → 2.990912 (+23.7%) |
| Animated WebP 1080p | 17.02 → 15.54 (-8.7%) | 22.24 → 23.09 (+3.8%) | 1.35 → 1.87 | 1.470726 → 1.623370 (+10.4%) |
| APNG 1080p | 25.64 → 25.25 (-1.5%) | 28.44 → 33.13 (+16.5%) | 2.23 → 2.02 | 0.978224 → 0.991912 (+1.4%) |

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.4.3) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52117457121)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.4.2 and skipped the update from 1.4.3.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.4.3-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.3/ClassicPhotoViewer-1.4.3-Windows-ARM64-source.zip) | 1740046 | `d183408483a9a4b24cd304e54bb7b70efcce31ee297e4d55c3a820cf5944b86a` |
| [ClassicPhotoViewer-1.4.3-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.3/ClassicPhotoViewer-1.4.3-Windows-x64-AMD64-source.zip) | 1742139 | `ba517981539257f32cbcddf07da18c780916f8b730c49b96384c707dd9aa1a0f` |
| [ClassicPhotoViewer-1.4.3-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.3/ClassicPhotoViewer-1.4.3-macOS-Apple-silicon-arm64-source.zip) | 1585475 | `e778036236637b2471fa384938fc1a2573266116388ca344b1b450bf5c969867` |
| [ClassicPhotoViewer-1.4.3-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.3/ClassicPhotoViewer-1.4.3-macOS-Apple-silicon-arm64.pkg) | 6051211 | `e65f16f7d733053bc3d1ff32c116976de08dc089ba0215bb84294c99fbbebcde` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.3/ClassicPhotoViewerSetup-arm64.exe) | 12769280 | `7d7ade99349ae91c0aa69f76365828df0ceb53d3c62a4e6293356a272cf414b0` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.3/ClassicPhotoViewerSetup.exe) | 13680128 | `d1b35f01beb0ebd973a9c4818339b9ca3e45e71527761521a67a9375c4294d0b` |
