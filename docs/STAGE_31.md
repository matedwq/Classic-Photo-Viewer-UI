# Stage 31 · Classic Photo Viewer UI 1.1.8

[Development tree with tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/c3c42b3a059f5b7fee6529598759526bb8b1ca789d8b50b551a6423557a8e648) · [Roadmap](ROADMAP_AFTER_1.0.0.md)

The three production targets share the project’s native C++23 readers, display lists and thumbnail pipeline. Windows x64 (AMD64), Windows ARM64 and macOS Apple silicon (arm64) have separate installers and source packages. No external PDF interpreter, font provider or image codec was added. Reference software and independently encoded data are used only for validation.

## 1.1.6 · PDF and scanned pages

* The page tree follows the active catalog in the last ordinary trailer. A second reference to a page preserves its position. Ancestor loops are cut while depth, visits and page count remain bounded. Empty Kids arrays do not create phantom pages. Page Up and Page Down continue to select pages. Previous and Next move between files.
* PDF LZW now handles bounded streams with either EarlyChange setting. The MSB-first decoder shares the TIFF dictionary logic while retaining TIFF's existing strip length checks. Grayscale, RGB, indexed and mask rows can use predictors. ASCII transport filters can precede fax data.
* Group 3 scans support one-dimensional and mixed T.4 rows, synchronization words and byte alignment. The Group 4 path accepts a specific single-strip TIFF directory left after the two end-of-block words when its geometry and length match the decoded strip.
* Older font encodings can use Cyrillic AFII names and simple Latin Differences. Form XObjects use their bounding rectangles for clipping. Nested rectangular clips intersect on the renderer’s subpixel grid without a page-sized mask per clipping operation. Isolated transparency groups apply the parent nonstroking alpha once to the merged group. Grayscale JPEG soft masks and non-default soft mask Decode ranges are supported.

## 1.1.7 · XPS, OpenXPS and DjVu

* FixedPage rendering now understands linear scRGB, local geometry, referenced solid colours, linear and elliptical radial brushes, and more inline image fills. Fill rules accept whitespace in path and clip geometry. Reading an inline image advances the page cursor by the length of the element, without dropping the rest of a long page. ContextColor can approximate grayscale, RGB and CMYK profiles from their components. It does not execute arbitrary colour transforms.
* Embedded TrueType collections support face indices. Glyph clusters count UTF-16 units and can map several characters to a glyph or a single character to multiple positioned glyphs. Glyph advances respect odd bidi levels. XML accepts both UTF-16 byte orders, including surrogate pairs.
* Bundled DjVu uses DIRM v1 page order when all physical pages are accounted for. Unusable directory entries can retain their position. Physical order remains available for incomplete directories. Monochrome MMR pages can render from the packed fax mask, saving one byte per original pixel. Files containing only an external directory still require their page data.

## 1.1.8 · Zoom and thumbnails

PDF and XPS share embedded outline storage. The viewer retains the original display list and records conservative page-space bounds for complete text runs. At high zoom it can omit offscreen runs before parsing the visible tile. Clipping, opacity groups, overlapping letters and the antialiasing margin remain in the drawing path. This optimization applies to generated page markup only. A scanned raster has the detail present in its source.

ARM64 can integrate complete opaque boxes vertically first using NEON. The intermediate sums retain integer coverage weights. Fractional tail rows at streaming boundaries continue through the row integrator. BGRA spans can combine four alpha-weighted pixels per vector. Tests compare the optimized paths with the scalar result on odd widths, padded strides, partial batches, alpha and bottom-up rows.

On macOS, common large files can be read directly into an owned buffer after checking the size and signature. Seekable preview readers retain priority. The reader checks short reads and growth. Large HEIF and AVIF work can borrow a second idle helper slot, subject to the CPU lane limit. No decoder quality settings, thumbnail dimensions or CPV-2 reference images changed.

## Regression coverage

[Native builds and tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51792024665) · [Standalone Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51792024614) · [Apple file and thumbnail checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51792024596)

The matrix ran 888 registered tests with zero failures and zero skips. Windows x64 (AMD64) and Windows ARM64 each ran 181 tests, macOS arm64 ran 176, and Linux AMD64 and ARM64 each ran 175. The platform source packages were compiled independently. The Apple job checks the executable architecture, bundle, Quick Look extension, AppKit and package. It cannot verify every Finder cache state or Gatekeeper policy.

The wider offline replays ran throughout development. After the final page-reader changes we repeated the document, page navigation, zoom and static SVG comparisons. External renderers were used only as independent test references.

## Document coverage and limits

| First page and 256 px thumbnail | Inputs | 1.1.5 | 1.1.8 |
| --- | ---: | ---: | ---: |
| PDF | 100 | 92 | 93 |
| XPS | 100 | 96 | 99 |
| DjVu | 32 | 30 | 30 |

The additional PDF contains a fax strip with a trailing TIFF directory. XPS gains came from scRGB colours and local geometry and brush resources. Among previously displayed pages, two PDF and 17 XPS image fingerprints changed. Three PDF, 16 XPS and one PDF-compatible AI thumbnail fingerprints changed. The replay measures usable output and compatibility. Opening a page does not guarantee complete rendering of every element.

The PDF set still includes protected or malformed files and non-PDF data. The one parsed PDF page that failed to render uses an unsupported Type 4 calculator function for a gradient. One XPS input has no usable page. Two DjVu entries contain only an external directory. The reader does not fetch remote pages. Some fonts, blend modes, resource references and colour transforms remain approximate or unsupported. Image-only scans retain their original resolution.

A separate set of [120 PDF fixtures from Mozilla](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/c3c42b3a059f5b7fee6529598759526bb8b1ca789d8b50b551a6423557a8e648/tests/p524_pdf_corpus.jsonl) used distinct SHA-256 hashes from the main PDF set. Both versions displayed 114 first pages and 114 thumbnails. Three page and four thumbnail fingerprints changed. An independent comparison with Poppler exposed an early regression on a large page with nested forms. Intersecting rectangular clips without allocating a mask per form restored its 1.1.5 page and thumbnail fingerprints. Some transparency tests still differ from the reference, including Type 3 glyphs, knockout groups and stacked transparency. On these fixtures the changes can increase local pixel error. No general PDF conformance or pixel identity across different document renderers is claimed.

One 33-page XPS book exposed two issues beyond its first page. Inline brush lookahead discarded the end of page 17. Eight other pages used the spaced form of the fill-rule prefix. All 33 pages now render in the page traversal probe.

### Turning pages and zooming

The navigation exercise used all 232 PDF, XPS and DjVu inputs in the first table. The parser found 1,107 page positions in 223 files, including 53 multi-page books. The page probe renders every position and exercises a zoomed region where a vector page exists. 222 of the parsed files returned every page in this check.

| Format | Parsed page positions | Rendered in 1.1.5 | Rendered in 1.1.8 |
| --- | ---: | ---: | ---: |
| PDF | 281 | 279 | 280 |
| DjVu | 552 | 552 | 552 |
| XPS | 274 | 263 | 274 |

The new version rendered 1,106 pages, up from 1,094. All previously rendered page positions were retained. The first, second, middle and last page check counted distinct positions, yielding 328 rendered pages and 257 nonempty zoom regions. With the same retained outlines, skipping offscreen text produced identical pixel bytes to drawing every text run on all 146 tested text-bearing page regions across the full traversal. The five thumbnail sizes yielded 1,110 results, up from 1,090.

For the timing probe, the ten first pages with the most positioned runs and matching region fingerprints were selected from 88 comparable candidates. On the same Linux AMD64 host we alternated versions in 1.1.5, 1.1.8, 1.1.8, 1.1.5 order. For each file and version we took the median of three paired trials. Each trial measured six adjacent pans at 2× overview resolution, covering at most 365 × 207 pixels. Mean time per region went from 4.601 to 2.639 ms (-42.6%). Nine of ten samples were faster. This targeted test excludes opening the file and presenting the result on screen. It does not measure Finder, scrolling latency on each desktop or all document types.

## Wider regression

These additional checks ran on Linux x86-64. The sets overlap. Some include deliberately invalid or unsupported data. A matching rejection counts toward compatibility, but does not count as an opened file.

| Suite | Result |
| --- | --- |
| General compatibility | The reference outcomes matched on all 2,736 inputs. 2,718 were readable and 18 were known failures. The animation probe visited 12,123 frames. A separate set of 1,002 inputs matched at five thumbnail sizes, with 979 readable including partial images and posters. Another public set retained 257 readable and 16 expected rejections. |
| Professional and scientific | 1,071 inputs produced 1,038 displays and 1,039 thumbnails. Image and thumbnail results for 1,962 specialist files matched 1.1.5. Five-size thumbnail checks covered another 1,797 cases. Further coverage included 1,200 specialist pixel cases, 900 scientific and medical cases, 63 JPEG XT base images with thumbnails, 40 JP2 checks and 102 X3F and SRF files. |
| Raster and HDR | 144 JPEG groups, 3,412 exact TIFF matches and 237 malformed TIFF rejections. 2,100 generated rasters checked for display and two thumbnail sizes. JPEG XR suites included 66 linear images. Other checks covered ICC and transfer ramps, EXR B44, B44A, DWAA and DWAB, multipart and deep data, ACES and exchange primaries. |
| Animation | 135 GIF and 100 APNG playback logs matched. Three suites of 100 AVIS sequences and a 72-frame streaming test passed pixel and timing checks. The WebP checks covered 300 animations with 17,403 frames and seven additional YTLR animations with 337 frames. |
| Documents and layered art | 668 inputs yielded 421 displays and 422 thumbnails, up from 417 and 418. Additional replays covered 536 layered documents and 17 Procreate files. |
| Additional formats | 109 public historical files, 100 MIFF and 100 QTIF cases, and 100 CALS Type 1 round trips. The CALS comparison uses the reference palette's black and white polarity. Twelve HEIC, twelve AVIF and twelve JPEG XL pairs retained their image and thumbnail fingerprints. |
| Vectors and motion | 1,689 files. 1,573 opened with thumbnails. The player visited 76,479 frames across 368 sequences. |

## Animation and thumbnail rendering

Times in microseconds, 1.1.5 → 1.1.8. Lower is better. Both versions ran the same [timing code](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/c3c42b3a059f5b7fee6529598759526bb8b1ca789d8b50b551a6423557a8e648/tests/stage28_render.cpp) on the same host in old, new, new, old order. Each entry averages two process medians after a warm-up. Every displayed pixel contributed to the verification hash outside the timed intervals. Sequence fingerprints agreed across the four runs on each system. These tests exclude file I/O, entropy decoding, display uploads, scheduling and monitor refresh.

### Changing frames

Each process advanced 32 frames and recorded the last 31 execution times. APNG used three different 1280 × 720 full-size SOURCE frames with PREVIOUS disposal and loop resets. The Lottie solid layer changed position on a 512 × 512 canvas. SVG translated 16 quadratic paths on the same canvas size. Direct APNG presentation reuses the existing pixel buffers. Sub-microsecond results primarily reflect control flow and timer resolution. Where the measured time rounded to zero the percentage is omitted.

| Platform | APNG playback | Lottie motion | SVG motion |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.100 → 0.100 (+0.00%) | 400.750 → 409.200 (+2.11%) | 857.050 → 854.100 (-0.34%) |
| Windows ARM64 | 0.100 → 0.100 (+0.00%) | 193.400 → 195.150 (+0.90%) | 671.800 → 671.800 (+0.00%) |
| macOS Apple silicon (arm64) | 0.250 → 0.208 (-16.80%) | 130.875 → 134.563 (+2.82%) | 484.562 → 468.875 (-3.24%) |

### Canvas, holds and thumbnails

The six historical cases use nine measured samples per process. The APNG canvas test copies into an independent canvas, even when the source is full-size. GIF uses an opaque palette frame. WebP overlays a mixed-alpha patch on a base frame. Lottie and SVG advance the clock through fixed positions. These hold times illustrate avoided work and do not predict continuous motion. The SVG thumbnail case parses and renders a fresh 128-pixel image.

| Platform | GIF | APNG canvas | WebP | Lottie hold | SVG hold | SVG thumbnail |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 357.100 → 354.200 (-0.81%) | 130.000 → 130.000 (+0.00%) | 443.700 → 408.800 (-7.87%) | 0.100 → 0.100 (+0.00%) | 0.000 → 0.050 (timer limit) | 175.700 → 170.950 (-2.70%) |
| Windows ARM64 | 2273.800 → 2266.150 (-0.34%) | 100.100 → 94.300 (-5.79%) | 354.500 → 348.300 (-1.75%) | 0.000 → 0.050 (timer limit) | 0.000 → 0.050 (timer limit) | 183.900 → 184.600 (+0.38%) |
| macOS Apple silicon (arm64) | 1284.042 → 1283.292 (-0.06%) | 88.938 → 78.853 (-11.34%) | 258.875 → 262.292 (+1.32%) | 0.083 → 0.104 (+25.30%) | 0.062 → 0.146 (+133.600%) | 93.895 → 94.271 (+0.40%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.1.5 → 1.1.8 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 64.88 → 59.58 | 60.17 → 58.71 | 65.36 → 61.87 |
| Windows ARM64 | 44.55 → 36.68 | 36.22 → 35.49 | 39.89 → 48.80 |
| macOS arm64 | 343.01 → 217.65 | 168.64 → 140.75 | 225.98 → 228.07 |

The native 1.1.8 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.89 | 7.89 | 927.851 |
| Windows ARM64 | 9.37 | 9.41 | 9.41 | 541.048 |
| macOS arm64 | 8.23 | 10.02 | 10.03 | 451.851 |

## Binary sizes

KiB, 1.1.5 → 1.1.8. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6576.5 → 6612.5 | 4515.0 → 4551.0 | 12562.0 → 12634.0 | 457.5 → 457.5 |
| Windows ARM64 | 6130.0 → 6169.0 | 4084.0 → 4123.5 | 11670.5 → 11749.0 | 457.0 → 457.0 |
| macOS arm64 | 5417.4 → 5453.0 | 4864.4 → 4900.1 | 5368.2 → 5416.9 | — |

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.1.5 ports tree at [c85942a](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/c85942ae412be19a97f2ab317518f6503e8f0a316f31bb6b5826562f5af70138). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.1.5, 1.1.8, 1.1.8, 1.1.5. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.1.8 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 11569.35 → 11914.41 (+3.0%) | 14414.94 → 14390.75 (-0.2%) | 27938.70 → 27619.66 (-1.1%) | 12916.39 → 13206.47 (+2.2%) |
| Windows ARM64 | 15233.28 → 15232.91 (0.0%) | 18025.67 → 18385.70 (+2.0%) | 30355.67 → 30463.17 (+0.4%) | 16597.69 → 16636.11 (+0.2%) |
| macOS Apple silicon (arm64) | 16109.35 → 16369.24 (+1.6%) | 18077.38 → 20107.57 (+11.2%) | 31465.50 → 36044.38 (+14.6%) | 17424.04 → 18081.26 (+3.8%) |

## Per-case results

### Windows x64 (AMD64)

[Actions run 51792024665](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51792024665) · AMD EPYC 9V74 80-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 12746.1, 13211.6, 13201.4, 13086.7.
Peak working set in MiB for the entire benchmark in that order was 584.5, 584.2, 584.1, 583.9. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.1.5 | Median 1.1.8 | Time change | p95 1.1.5 | p95 1.1.8 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 57.43 | 55.50 | -3.4% | 60.28 | 62.27 |
| JPEG 24 MP progressive | 204.65 | 200.84 | -1.9% | 216.32 | 207.14 |
| JPEG 48 MP baseline | 160.01 | 148.57 | -7.1% | 173.67 | 153.15 |
| PNG 4 MP RGB | 16.80 | 16.78 | -0.1% | 16.85 | 16.91 |
| PNG 12 MP RGBA | 70.49 | 70.69 | +0.3% | 72.74 | 72.58 |
| WebP 4 MP lossless | 28.24 | 28.29 | +0.2% | 28.33 | 28.69 |
| WebP 12 MP lossy | 268.51 | 272.55 | +1.5% | 275.29 | 277.08 |
| HEIC 12 MP 8-bit | 265.41 | 238.71 | -10.1% | 269.37 | 246.06 |
| HEIC 48 MP 10-bit | 1025.49 | 910.66 | -11.2% | 1031.26 | 923.79 |
| AVIF 4 MP 8-bit | 279.69 | 279.12 | -0.2% | 285.43 | 284.71 |
| AVIF 12 MP 10-bit | 953.59 | 960.09 | +0.7% | 959.99 | 974.81 |
| JPEG XL 12 MP lossy | 185.55 | 186.24 | +0.4% | 190.64 | 191.94 |
| JPEG XL 24 MP lossless | 656.38 | 658.07 | +0.3% | 680.39 | 668.25 |
| BMP 12 MP | 7.64 | 7.64 | +0.1% | 7.68 | 8.37 |
| BMP 48 MP | 30.22 | 30.11 | -0.4% | 30.39 | 30.91 |
| JPEG 256 px | 19.08 | 19.65 | +3.0% | 22.59 | 19.86 |
| PNG 256 px | 62.09 | 63.04 | +1.5% | 62.32 | 65.37 |
| WebP 256 px | 274.40 | 274.88 | +0.2% | 279.86 | 279.08 |
| HEIC 256 px | 252.95 | 247.12 | -2.3% | 257.12 | 253.06 |
| AVIF 256 px | 284.33 | 282.21 | -0.7% | 296.94 | 288.20 |
| JPEG XL 256 px | 191.47 | 191.38 | -0.0% | 198.68 | 198.96 |
| GIF 256 px | 2.03 | 2.04 | +0.3% | 2.11 | 2.10 |
| Animated WebP 256 px | 28.04 | 28.06 | +0.1% | 28.73 | 28.17 |
| APNG 256 px | 10.16 | 10.22 | +0.6% | 10.23 | 10.30 |
| BMP 256 px | 9.99 | 9.91 | -0.8% | 10.08 | 10.19 |
| GIF 800 x 600 | 6.51 | 6.61 | +1.6% | 6.64 | 6.91 |
| Animated WebP 1080p | 143.72 | 146.35 | +1.8% | 149.36 | 150.89 |
| APNG 1080p | 59.72 | 59.80 | +0.1% | 60.86 | 61.81 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 69.7242 ms
200 MP, 600004112 bytes, peak read 480000, 256px 113.311 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 479.535 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 245.325 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51792024665](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51792024665) · Cobalt 200 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 16586.1, 16584.5, 16687.7, 16609.3.
Peak working set in MiB for the entire benchmark in that order was 590.9, 590.9, 590.9, 589.7. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.1.5 | Median 1.1.8 | Time change | p95 1.1.5 | p95 1.1.8 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 63.21 | 64.27 | +1.7% | 63.54 | 66.03 |
| JPEG 24 MP progressive | 147.91 | 148.24 | +0.2% | 149.06 | 152.35 |
| JPEG 48 MP baseline | 123.00 | 128.19 | +4.2% | 123.88 | 128.91 |
| PNG 4 MP RGB | 8.79 | 8.49 | -3.4% | 9.37 | 8.58 |
| PNG 12 MP RGBA | 62.90 | 62.81 | -0.1% | 63.32 | 63.85 |
| WebP 4 MP lossless | 26.77 | 26.73 | -0.2% | 27.32 | 26.82 |
| WebP 12 MP lossy | 175.46 | 174.03 | -0.8% | 176.04 | 175.53 |
| HEIC 12 MP 8-bit | 218.96 | 220.69 | +0.8% | 220.64 | 221.41 |
| HEIC 48 MP 10-bit | 833.98 | 837.67 | +0.4% | 838.70 | 856.57 |
| AVIF 4 MP 8-bit | 201.86 | 202.97 | +0.6% | 202.96 | 203.63 |
| AVIF 12 MP 10-bit | 694.79 | 697.60 | +0.4% | 696.32 | 699.08 |
| JPEG XL 12 MP lossy | 135.25 | 134.56 | -0.5% | 138.13 | 135.28 |
| JPEG XL 24 MP lossless | 374.76 | 375.19 | +0.1% | 382.04 | 379.63 |
| BMP 12 MP | 4.77 | 4.56 | -4.5% | 5.81 | 5.07 |
| BMP 48 MP | 19.42 | 18.71 | -3.6% | 20.29 | 19.62 |
| JPEG 256 px | 18.81 | 18.53 | -1.5% | 18.89 | 18.62 |
| PNG 256 px | 68.99 | 67.67 | -1.9% | 69.23 | 68.00 |
| WebP 256 px | 181.77 | 178.26 | -1.9% | 183.79 | 180.10 |
| HEIC 256 px | 242.43 | 240.67 | -0.7% | 243.18 | 241.45 |
| AVIF 256 px | 206.29 | 208.17 | +0.9% | 207.02 | 213.41 |
| JPEG XL 256 px | 141.91 | 138.95 | -2.1% | 144.52 | 140.15 |
| GIF 256 px | 1.12 | 1.20 | +7.3% | 1.16 | 1.27 |
| Animated WebP 256 px | 26.54 | 26.70 | +0.6% | 26.77 | 27.06 |
| APNG 256 px | 8.50 | 8.33 | -2.0% | 8.84 | 8.72 |
| BMP 256 px | 6.54 | 5.47 | -16.4% | 6.72 | 5.62 |
| GIF 800 x 600 | 11.78 | 11.70 | -0.7% | 12.31 | 12.18 |
| Animated WebP 1080p | 94.52 | 95.33 | +0.9% | 95.03 | 95.59 |
| APNG 1080p | 39.14 | 38.65 | -1.2% | 39.71 | 39.34 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 54.8025 ms
200 MP, 600004112 bytes, peak read 480000, 256px 61.7815 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 180.547 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 90.1718 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51792024665](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51792024665) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 16482.9, 17853.8, 18308.7, 18365.2.
Peak working set in MiB for the entire benchmark in that order was 938.9, 1098.7, 1127.2, 929.8. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.1.5 | Median 1.1.8 | Time change | p95 1.1.5 | p95 1.1.8 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 59.50 | 49.51 | -16.8% | 70.00 | 53.86 |
| JPEG 24 MP progressive | 163.82 | 145.29 | -11.3% | 191.83 | 152.90 |
| JPEG 48 MP baseline | 110.95 | 115.59 | +4.2% | 142.86 | 125.07 |
| PNG 4 MP RGB | 8.08 | 7.99 | -1.0% | 8.21 | 8.46 |
| PNG 12 MP RGBA | 84.21 | 87.28 | +3.7% | 90.48 | 88.68 |
| WebP 4 MP lossless | 12.39 | 12.98 | +4.8% | 12.73 | 13.55 |
| WebP 12 MP lossy | 117.30 | 119.53 | +1.9% | 127.05 | 127.93 |
| HEIC 12 MP 8-bit | 191.66 | 189.39 | -1.2% | 226.42 | 201.22 |
| HEIC 48 MP 10-bit | 772.76 | 751.61 | -2.7% | 836.61 | 845.78 |
| AVIF 4 MP 8-bit | 206.67 | 207.65 | +0.5% | 217.94 | 234.10 |
| AVIF 12 MP 10-bit | 725.70 | 690.34 | -4.9% | 891.69 | 744.79 |
| JPEG XL 12 MP lossy | 122.89 | 128.01 | +4.2% | 138.08 | 142.91 |
| JPEG XL 24 MP lossless | 454.46 | 480.87 | +5.8% | 496.96 | 555.23 |
| BMP 12 MP | 6.43 | 6.04 | -6.0% | 8.45 | 8.30 |
| BMP 48 MP | 27.22 | 28.32 | +4.1% | 41.32 | 50.37 |
| JPEG 256 px | 17.42 | 19.87 | +14.1% | 18.47 | 20.58 |
| PNG 256 px | 86.01 | 92.64 | +7.7% | 91.53 | 106.42 |
| WebP 256 px | 116.44 | 120.22 | +3.2% | 121.99 | 135.07 |
| HEIC 256 px | 213.28 | 189.67 | -11.1% | 228.95 | 197.77 |
| AVIF 256 px | 200.93 | 213.88 | +6.4% | 228.04 | 245.63 |
| JPEG XL 256 px | 139.52 | 138.31 | -0.9% | 152.09 | 170.92 |
| GIF 256 px | 1.47 | 1.45 | -1.6% | 1.62 | 1.74 |
| Animated WebP 256 px | 17.39 | 15.25 | -12.3% | 18.68 | 19.77 |
| APNG 256 px | 11.90 | 10.19 | -14.4% | 13.84 | 10.38 |
| BMP 256 px | 8.99 | 3.64 | -59.5% | 10.36 | 4.54 |
| GIF 800 x 600 | 10.05 | 8.51 | -15.3% | 10.99 | 9.05 |
| Animated WebP 1080p | 74.13 | 58.19 | -21.5% | 91.37 | 70.95 |
| APNG 1080p | 52.82 | 52.56 | -0.5% | 62.96 | 55.99 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 34.2046 ms
200 MP, 600004112 bytes, peak read 480000, 256px 44.6184 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 150.839 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 71.1509 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The [same Apple silicon runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51792024665) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.1.8, 1.1.5, 1.1.5, 1.1.8 order were 19973.7, 19825.2, 19403.6, 20226.6. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 17884.76 → 18199.12 (+1.8%) | 21423.89 → 22796.71 (+6.4%) | 37699.41 → 39241.96 (+4.1%) | 19614.43 → 20100.20 (+2.5%) |

| Case | Median 1.1.5 | Median 1.1.8 | Time change | p95 1.1.5 | p95 1.1.8 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 46.97 | 43.84 | -6.7% | 49.79 | 44.24 |
| JPEG 24 MP progressive | 134.83 | 127.86 | -5.2% | 138.82 | 131.75 |
| JPEG 48 MP baseline | 103.29 | 106.29 | +2.9% | 120.66 | 113.12 |
| PNG 4 MP RGB | 7.97 | 8.12 | +1.9% | 8.50 | 8.38 |
| PNG 12 MP RGBA | 77.97 | 77.38 | -0.8% | 80.19 | 80.16 |
| WebP 4 MP lossless | 12.40 | 12.38 | -0.2% | 13.83 | 12.61 |
| WebP 12 MP lossy | 103.87 | 106.23 | +2.3% | 106.94 | 115.31 |
| HEIC 12 MP 8-bit | 183.10 | 166.49 | -9.1% | 190.95 | 167.58 |
| HEIC 48 MP 10-bit | 662.95 | 643.63 | -2.9% | 720.65 | 689.63 |
| AVIF 4 MP 8-bit | 176.82 | 175.76 | -0.6% | 178.64 | 178.76 |
| AVIF 12 MP 10-bit | 602.33 | 607.64 | +0.9% | 640.50 | 637.45 |
| JPEG XL 12 MP lossy | 111.23 | 109.76 | -1.3% | 121.80 | 110.60 |
| JPEG XL 24 MP lossless | 446.41 | 446.77 | +0.1% | 488.78 | 475.39 |
| BMP 12 MP | 5.42 | 6.27 | +15.7% | 6.48 | 7.30 |
| BMP 48 MP | 26.40 | 22.62 | -14.3% | 29.44 | 24.95 |
| JPEG 256 px | 16.76 | 16.42 | -2.0% | 17.08 | 16.98 |
| PNG 256 px | 80.75 | 76.29 | -5.5% | 84.01 | 77.39 |
| WebP 256 px | 108.41 | 106.42 | -1.8% | 111.71 | 111.12 |
| HEIC 256 px | 184.34 | 169.02 | -8.3% | 189.97 | 173.97 |
| AVIF 256 px | 180.62 | 178.07 | -1.4% | 191.54 | 179.88 |
| JPEG XL 256 px | 117.29 | 119.58 | +2.0% | 125.42 | 124.32 |
| GIF 256 px | 1.14 | 1.31 | +15.1% | 1.35 | 1.61 |
| Animated WebP 256 px | 15.00 | 13.53 | -9.8% | 16.12 | 14.12 |
| APNG 256 px | 9.51 | 9.02 | -5.2% | 11.02 | 9.21 |
| BMP 256 px | 5.52 | 3.46 | -37.3% | 5.65 | 3.62 |
| GIF 800 x 600 | 7.94 | 7.59 | -4.4% | 8.09 | 7.74 |
| Animated WebP 1080p | 60.05 | 56.20 | -6.4% | 67.31 | 57.93 |
| APNG 1080p | 47.89 | 47.30 | -1.2% | 51.59 | 49.62 |

## Interpreting the measurements

On the virtual Apple M1, CPV-2 thumbnail throughput rose by 11.2% and 6.4% in the two orders. Reading files and generating thumbnails also includes I/O and decoder work. The sum for the 50 warm-file thumbnails fell by 0.8% in each order. Some sizes were slower, including 96 and 128 px in the reverse pass. The isolated 128 px SVG thumbnail took 0.4% longer. The gain varies by format, image size and host load.

On Windows x64 (AMD64) CPV-2 photo throughput rose by 3.0%, while thumbnail and animation throughput fell by 0.2% and 1.1%. Windows ARM64 thumbnail throughput rose by 2.0%. The small changes may reflect normal run-to-run variation. The geometric mean of warm-file times on macOS changed by -3.2% for photos and -4.9% for thumbnails (summed times -5.2% and -0.8%) in the first pass and -1.5% for photos and -0.1% for thumbnails (summed times -1.1% and -0.8%) in the reverse pass. Negative changes indicate a shorter wait.

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51792024596) on a separate Apple silicon machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.1.5, 1.1.8, 1.1.8, 1.1.5 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.1.5 sum (ms) | 1.1.8 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 3829.34 | 3630.63 | -3.2% |
| 96 px | 10 | 968.85 | 969.23 | -7.8% |
| 128 px | 10 | 1006.51 | 962.63 | -6.8% |
| 256 px | 10 | 979.33 | 982.77 | -4.8% |
| 512 px | 10 | 1037.21 | 1032.28 | -4.8% |
| 1024 px | 10 | 1069.97 | 1076.95 | -0.2% |
| All thumbnails | 50 | 5061.87 | 5023.85 | -4.9% |

Maximum individual process peak RSS in execution order (MiB) was 384.4, 383.9, 383.9, 384.6. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.1.5 → 1.1.8 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 67.44 → 74.39 | 23.05 → 20.76 | 22.09 → 22.56 | 22.58 → 21.78 | 36.49 → 38.68 | 66.49 → 63.29 |
| JPEG 24 MP progressive | 181.03 → 152.63 | — | — | — | — | — |
| JPEG 48 MP baseline | 118.41 → 107.28 | — | — | — | — | — |
| PNG 4 MP RGB | 6.27 → 6.30 | — | — | — | — | — |
| PNG 12 MP RGBA | 95.85 → 94.87 | 99.54 → 100.34 | 98.05 → 94.36 | 96.94 → 102.35 | 108.50 → 107.72 | 121.90 → 121.53 |
| WebP 4 MP lossless | 16.62 → 16.35 | — | — | — | — | — |
| WebP 12 MP lossy | 147.62 → 146.84 | 148.32 → 153.61 | 152.59 → 143.31 | 150.04 → 148.87 | 161.75 → 156.77 | 151.92 → 161.40 |
| HEIC 12 MP 8-bit | 250.50 → 224.21 | 253.93 → 265.13 | 269.73 → 250.08 | 243.75 → 267.86 | 262.13 → 261.16 | 265.41 → 254.05 |
| HEIC 48 MP 10-bit | 972.90 → 896.95 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 258.28 → 249.76 | 263.72 → 243.68 | 261.89 → 267.81 | 276.29 → 248.43 | 266.24 → 289.75 | 256.48 → 267.83 |
| AVIF 12 MP 10-bit | 872.89 → 880.24 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 146.39 → 155.59 | 143.14 → 151.85 | 164.02 → 148.56 | 148.37 → 155.18 | 156.50 → 138.26 | 153.53 → 153.96 |
| JPEG XL 24 MP lossless | 603.14 → 538.10 | — | — | — | — | — |
| GIF 800 x 600 | — | 1.99 → 1.09 | 1.75 → 1.38 | 1.83 → 1.44 | 2.00 → 2.07 | 0.80 → 0.74 |
| Animated WebP 1080p | — | 17.91 → 15.68 | 17.45 → 17.78 | 17.72 → 17.83 | 17.65 → 17.11 | 20.43 → 20.31 |
| APNG 1080p | — | 9.92 → 10.24 | 10.52 → 9.62 | 11.05 → 10.99 | 11.98 → 12.18 | 13.75 → 14.33 |
| BMP 12 MP | 13.96 → 14.87 | 7.33 → 6.86 | 8.41 → 7.18 | 10.77 → 8.04 | 13.97 → 8.58 | 19.25 → 19.51 |
| BMP 48 MP | 78.03 → 72.25 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51792024665) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.1.8, 1.1.5, 1.1.5, 1.1.8 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.1.5 sum (ms) | 1.1.8 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 2732.19 | 2701.84 | -1.5% |
| 96 px | 10 | 712.95 | 722.61 | +1.0% |
| 128 px | 10 | 723.83 | 747.82 | +1.6% |
| 256 px | 10 | 743.04 | 709.24 | -1.6% |
| 512 px | 10 | 750.64 | 730.15 | -1.3% |
| 1024 px | 10 | 794.89 | 784.68 | -0.1% |
| All thumbnails | 50 | 3725.35 | 3694.50 | -0.1% |

Maximum individual process peak RSS in execution order (MiB) was 383.4, 383.7, 384.6, 383.4. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.1.5 → 1.1.8 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 44.26 → 44.45 | 16.63 → 17.18 | 17.25 → 16.57 | 16.83 → 16.77 | 27.56 → 26.73 | 48.94 → 46.01 |
| JPEG 24 MP progressive | 130.97 → 130.28 | — | — | — | — | — |
| JPEG 48 MP baseline | 100.76 → 96.47 | — | — | — | — | — |
| PNG 4 MP RGB | 6.08 → 5.93 | — | — | — | — | — |
| PNG 12 MP RGBA | 76.35 → 75.37 | 74.41 → 75.45 | 77.19 → 76.20 | 81.13 → 77.66 | 82.21 → 80.04 | 88.32 → 88.80 |
| WebP 4 MP lossless | 12.19 → 12.31 | — | — | — | — | — |
| WebP 12 MP lossy | 122.59 → 108.54 | 119.77 → 114.90 | 118.15 → 117.98 | 125.52 → 115.76 | 126.56 → 117.24 | 130.18 → 118.21 |
| HEIC 12 MP 8-bit | 179.43 → 175.32 | 173.29 → 186.65 | 180.23 → 198.65 | 175.02 → 169.68 | 178.30 → 169.21 | 178.71 → 176.95 |
| HEIC 48 MP 10-bit | 633.23 → 655.31 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 187.01 → 175.34 | 187.80 → 186.90 | 188.23 → 188.46 | 194.97 → 185.32 | 186.09 → 190.52 | 187.80 → 195.95 |
| AVIF 12 MP 10-bit | 596.28 → 593.77 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 108.47 → 109.95 | 112.16 → 112.17 | 112.36 → 119.55 | 117.56 → 113.01 | 114.06 → 112.81 | 118.23 → 116.01 |
| JPEG XL 24 MP lossless | 464.20 → 444.46 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.87 → 0.77 | 0.85 → 0.91 | 0.94 → 1.16 | 1.11 → 1.69 | 0.60 → 0.69 |
| Animated WebP 1080p | — | 14.44 → 14.29 | 14.46 → 14.71 | 15.09 → 14.51 | 15.03 → 15.26 | 16.83 → 16.33 |
| APNG 1080p | — | 8.87 → 8.55 | 9.12 → 8.91 | 9.33 → 9.23 | 10.20 → 10.12 | 12.12 → 11.40 |
| BMP 12 MP | 14.03 → 13.87 | 4.71 → 5.73 | 5.99 → 5.87 | 6.65 → 6.13 | 9.53 → 6.53 | 13.15 → 14.33 |
| BMP 48 MP | 56.34 → 60.47 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.
