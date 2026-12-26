# Stage 39 · Classic Photo Viewer UI 1.3.4

[Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.3.4) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage39-1.3.4) · [Roadmap](ROADMAP_AFTER_1.3.0.md)

The release targets Windows x64 (AMD64), Windows ARM64 and macOS 15 or later on Apple silicon (arm64). Image decoding and animation rendering use project-owned C++23. CPV-2 keeps its existing inputs, generation, scoring and default mode.

## Vector graphics and playback

* SVG and SVGZ now apply CSS transforms from matching selectors. Translation along one axis, percentage scaling, angles expressed in degrees, radians, gradians or turns, and view-box transform origins work with the existing matrix pipeline. Text supports case selection for the built-in Latin and Cyrillic glyphs and alignment of the baseline. Gradient stops can use the gradient or stop colour through `currentColor`. Referenced stops also pick up stylesheet rules.
* The displacement filter reads the selected colour or alpha channels from a local input. It transforms the offset into canvas coordinates and samples the source with bilinear interpolation in premultiplied colour. Outside pixels are transparent. A mask can select alpha or luminance through `mask-mode`. Canvas, layer and operation limits still apply. The renderer keeps scripts and external resource loading disabled.
* Lottie, dotLottie and TGS sample skew and skew axis on the same timeline as rotation and scale. The tests check the first thumbnail, a shifted frame and the return to the first frame. MNG and ANI use their existing native players. Regression checks cover MNG grouped presentation and cursor timing.
* The viewer keeps rational APNG delays and WebP millisecond delays down to a limit of 240 frames per second. A zero duration retains the 10 ms fallback. Existing millisecond reporting remains unchanged. The [timing test](../tests/stage39_tests.cpp) advances the real deadline calculation against virtual refresh ticks at 60, 90, 120, 144, 165 and 240 Hz. It checks a finite cycle and a late wake-up. This measures scheduling logic only. No physical 240 Hz display or display latency was measured.

## Decode and presentation work

* JPEG uses a short-code table for eligible progressive AC scans and skips the full transform for uniform 8-bit blocks. The ARM64 path also recognises sparse low-frequency blocks. Its colour conversion retains the original floating-point calculation at the two chroma pairs where green rounding can depend on luma.
* PNG reconstructs RGB and RGBA Average and Paeth rows with independent channel state. On ARM64 the Sub path can emit BGRA while preserving the original row for subsequent predictors. DEFLATE reuses checked windows across literals, shortens long-prefix lookup and copies eligible row matches directly. Checksums and limits are unchanged.
* Lossy WebP buffers VP8 arithmetic decisions within each partition and uses an ARM64 colour kernel. Lossless WebP can read several literal channels from one bounded window. [Partition tests](../tests/stage39_tests.cpp) compare decisions and truncation with a bit-at-a-time reference. [Pixel tests](../tests/stage39_pixels.cpp) compare the JPEG and VP8 paths with scalar output over all 16,777,216 colour triples per conversion, sparse JPEG transforms and PNG row boundaries.
* Apple silicon can schedule independent GIF, APNG and WebP frame work on the system dispatch pool. Eligible APNG and WebP batches can use four lanes within the shared worker budget. For immutable opaque frames, the macOS presenter retains the frame owner through the lifetime of the displayed surface. Mutable or translucent output still follows the copy and premultiplication path. Compositing, frame disposal and recovery continue to use the native players.

This is a bounded viewer. SVG text uses a small built-in face. Full browser layout, arbitrary filters, unrestricted animation graphs and all MNG object operations remain outside its coverage. Imported vector graphics may look different when an author-specified transformation, colour or mask now takes effect.

## Performance summary

CPV-2 Standard with automatic scheduling and SIMD, in points. Higher is better. Each pair compares 1.3.3 with 1.3.4 on the same host. The table uses the arithmetic mean of every completed automatic run per version in this qualification. For Apple silicon it includes both test orders. The tables below show the two orders separately. Hosted CPUs are shared. Treat small changes and differences between test orders with caution.

| Platform | Runs per version | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2 | 10,082.3 → 10,315.6 (+2.3%) | 13,337.9 → 13,195.4 (-1.1%) | 41,760.9 → 44,266.2 (+6.0%) | 11,951.2 → 12,230.4 (+2.3%) |
| Windows ARM64 | 2 | 17,992.8 → 18,785.3 (+4.4%) | 22,521.5 → 23,326.0 (+3.6%) | 89,086.0 → 98,557.8 (+10.6%) | 21,593.3 → 22,657.1 (+4.9%) |
| macOS Apple silicon (arm64) | 4 | 20,426.0 → 21,652.2 (+6.0%) | 24,150.7 → 25,408.7 (+5.2%) | 74,202.7 → 86,160.8 (+16.1%) | 23,619.4 → 25,245.0 (+6.9%) |

### Interpreting the results

* **Apple silicon.** Across the two CPV-2 test orders, animation scored 16.1% higher, photos 6.0% higher and thumbnails 5.2% higher. The animation gain ranged from 3.1% in the first order to 28.0% in the second. Animated WebP took 29.3% less time per test and APNG took 6.2% less. APNG p95 went up. The GIF decode case took 5.2% longer in CPV-2 and 9.1% less time in the separate targeted test. The GIF surface handoff also varied with order and averaged 10.1% slower. These results do not establish a consistent GIF speedup.
* **Apple stills.** The two baseline JPEG cases took 8.9% and 16.0% less time. Progressive JPEG took 0.6% longer. PNG took 5.7–7.1% less time and the two WebP cases took 6.4% and 37.3% less time. Individual 256-pixel JPEG, PNG and WebP thumbnail times increased by 3.4%, 5.5% and 4.9% respectively. These are operation times on a hosted Apple M1. End-to-end display includes other work.
* **Opening generated files.** The first-open sum for 15 files changed by −0.26% and the sum of repeat medians rose 3.34%. The 12 MP baseline JPEG and 12 MP lossy WebP took longer to open in this test. Both PNGs and the two larger JPEGs took less time. The combined time for 50 Quick Look thumbnail operations fell 0.2% and 2.9% in the two orders.
* **Public files on macOS 15.** On a separate Apple silicon host the sum of first-open medians fell 1.7% across all 18 images. Five JPEGs took 3.3% less time combined, two PNGs 46.1% less and the single lossy WebP 10.4% less. Five HEICs took 4.8% more. These are small groups and the workloads differ from the generated test files. All 144 outputs matched the expected dimensions and per-file pixel SHA-256 across versions.
* **Windows.** ARM64 improved in all three score categories. On AMD64 the aggregate scores rose for photos and animation and fell by 1.1% for thumbnails, including a 12.1% increase in PNG thumbnail time. Windows x64 and ARM64 installers each passed architecture, resource version and embedded payload checks.

### Apple silicon timings for the requested formats

The table uses the mean of the reported per-run medians and p95 values for each CPV-2 case on Apple M1 (Virtual). Each version has 4 runs. A negative time change means less time. The two run orders and all other cases appear below.

| Input | 1.3.3 ms | 1.3.4 ms | Time change | p95 ms, 1.3.3 → 1.3.4 |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 56.39 | 51.40 | -8.9% | 68.37 → 60.48 |
| JPEG 24 MP progressive | 139.62 | 140.43 | +0.6% | 154.03 → 162.53 |
| JPEG 48 MP baseline | 121.81 | 102.36 | -16.0% | 150.08 → 110.76 |
| PNG 4 MP RGB | 6.34 | 5.98 | -5.7% | 8.40 → 7.62 |
| PNG 12 MP RGBA | 73.24 | 68.01 | -7.1% | 77.53 → 73.04 |
| WebP 4 MP lossless | 4.65 | 2.92 | -37.3% | 5.14 → 3.64 |
| WebP 12 MP lossy | 125.27 | 117.28 | -6.4% | 132.71 → 129.38 |
| JPEG 256 px | 19.71 | 20.37 | +3.4% | 23.74 → 22.05 |
| PNG 256 px | 61.84 | 65.26 | +5.5% | 67.77 → 70.52 |
| WebP 256 px | 121.00 | 126.97 | +4.9% | 137.05 → 158.52 |
| GIF 800 x 600 | 3.06 | 3.22 | +5.2% | 3.48 → 4.02 |
| Animated WebP 1080p | 31.18 | 22.05 | -29.3% | 34.04 → 26.66 |
| APNG 1080p | 31.84 | 29.87 | -6.2% | 35.79 → 46.89 |

## Opening files on Apple silicon

The 15 files contain the generated CPV-2 photo streams written to disk under extensionless names. The two orders each contribute two runs per version. Each run starts a separate process per input. The first open includes the file read and production Media constructor with an empty viewer cache. The filesystem cache stays enabled. Repeated opens can use the viewer cache. A repeat is the median of the next five opens. The test excludes executable launch, display conversion to Core Graphics and drawing. Full image dimensions and CRC32 agree on every open. Quick Look checks all output bytes independently.

Each input below shows the mean of four first opens and the mean of four repeat medians in milliseconds. The total is a sum across the 15 inputs. The total percentage compares the sums. Negative percentages mean less time.

| Input | First 1.3.3 | First 1.3.4 | Change | Repeat 1.3.3 | Repeat 1.3.4 | Change |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 66.166 | 80.977 | +22.385% | 0.401 | 0.405 | +1.064% |
| JPEG 24 MP progressive | 198.618 | 180.308 | -9.218% | 167.706 | 138.222 | -17.580% |
| JPEG 48 MP baseline | 165.382 | 141.450 | -14.471% | 117.239 | 117.999 | +0.648% |
| PNG 4 MP RGB | 20.428 | 19.116 | -6.420% | 0.101 | 0.098 | -2.615% |
| PNG 12 MP RGBA | 70.385 | 69.792 | -0.841% | 0.606 | 0.550 | -9.207% |
| WebP 4 MP lossless | 14.481 | 14.678 | +1.356% | 0.183 | 0.168 | -8.111% |
| WebP 12 MP lossy | 129.737 | 155.660 | +19.982% | 0.243 | 0.246 | +0.851% |
| HEIC 12 MP 8-bit | 174.112 | 183.539 | +5.415% | 0.122 | 0.118 | -3.533% |
| HEIC 48 MP 10-bit | 636.878 | 663.775 | +4.223% | 521.420 | 584.026 | +12.007% |
| AVIF 4 MP 8-bit | 169.093 | 213.830 | +26.457% | 0.090 | 0.123 | +36.007% |
| AVIF 12 MP 10-bit | 483.200 | 458.854 | -5.038% | 0.196 | 0.175 | -10.746% |
| JPEG XL 12 MP lossy | 156.416 | 145.342 | -7.080% | 0.193 | 0.153 | -20.683% |
| JPEG XL 24 MP lossless | 801.482 | 762.388 | -4.878% | 711.710 | 728.026 | +2.293% |
| BMP 12 MP | 31.353 | 29.635 | -5.481% | 14.226 | 14.221 | -0.034% |
| BMP 48 MP | 107.427 | 97.552 | -9.192% | 54.878 | 57.872 | +5.456% |
| **Total** | 3225.156 | 3216.898 | -0.256% | 1589.314 | 1642.402 | +3.340% |

The following table keeps the four runs separate. Runs 1 and 2 put the new version first in the four-process comparison for each file. Runs 3 and 4 put the old version first. Each cell is a sum over the 15 inputs in milliseconds. The median gives the middle of the four run totals. Relative variation is the population standard deviation divided by the mean.

| Operation | Version | Run 1 | Run 2 | Run 3 | Run 4 | Median | Relative variation |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| First | 1.3.3 | 3487.91 | 3044.90 | 3191.51 | 3176.31 | 3183.91 | 5.02% |
| First | 1.3.4 | 3470.87 | 2937.51 | 3114.77 | 3344.44 | 3229.60 | 6.39% |
| Repeat | 1.3.3 | 1742.00 | 1617.50 | 1523.27 | 1474.48 | 1570.39 | 6.42% |
| Repeat | 1.3.4 | 1610.87 | 1685.11 | 1501.54 | 1772.10 | 1647.99 | 6.05% |

## First opens on public files

[Separate Apple silicon run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51948469296) · [Measurement tool](../tools/stage38_first.cpp) · [Input manifest](../tests/compatibility_corpus.jsonl)

Each input is identified by its one-based manifest line and verified against its SHA-256 before opening. Four separate processes per input and version use the two orders ABBA and BAAB. A is 1.3.3 and B is 1.3.4. The timer includes reading the local file and constructing the macOS viewer’s Media object up to the first image. It excludes launching the executable, drawing to the screen and verifying the entire BGRA surface. The operating system file cache remains enabled. All eight results for each file had the same dimensions and pixel SHA-256. RSS measures the peak for each separate process just after opening, including process overhead.

The rows show medians in milliseconds and peak RSS in MiB across four runs. The total time adds the per-file medians. The last row uses the largest measured RSS in each version.

| Line | File | Dimensions | 1.3.3 ms | 1.3.4 ms | Change | Peak RSS 1.3.3 → 1.3.4 |
| ---: | --- | --- | ---: | ---: | ---: | ---: |
| 1190 | JPG | 4032 × 3024 | 236.19 | 206.93 | -12.4% | 61.2 → 61.3 |
| 1187 | JPG | 4608 × 3456 | 209.69 | 205.85 | -1.8% | 75.2 → 75.2 |
| 1220 | JPG | 4080 × 3072 | 178.95 | 170.57 | -4.7% | 60.5 → 60.6 |
| 1235 | JPG | 4032 × 3024 | 150.40 | 168.80 | +12.2% | 56.6 → 56.6 |
| 1280 | JPG | 3264 × 2448 | 84.37 | 79.30 | -6.0% | 38.1 → 38.2 |
| 1915 | HEIC | 3024 × 4032 | 681.62 | 708.09 | +3.9% | 97.2 → 97.6 |
| 1887 | HEIC | 4032 × 3024 | 566.68 | 601.06 | +6.1% | 96.4 → 97.0 |
| 1888 | HEIC | 3024 × 4032 | 490.84 | 564.01 | +14.9% | 142.5 → 142.2 |
| 1899 | HEIC | 3024 × 4032 | 1014.50 | 994.13 | -2.0% | 95.2 → 95.2 |
| 1909 | HEIC | 3000 × 4000 | 129.72 | 155.19 | +19.6% | 138.2 → 139.3 |
| 1986 | AVIF | 2048 × 858 | 479.32 | 486.38 | +1.5% | 48.2 → 59.9 |
| 2048 | AVIF | 6400 × 2880 | 977.41 | 901.80 | -7.7% | 175.3 → 172.2 |
| 1977 | AVIF | 3078 × 2048 | 343.51 | 312.64 | -9.0% | 77.8 → 77.7 |
| 2041 | AVIF | 2048 × 858 | 226.44 | 217.26 | -4.1% | 34.0 → 36.2 |
| 1479 | PNG | 2048 × 1641 | 117.17 | 59.98 | -48.8% | 34.3 → 34.2 |
| 1485 | PNG | 2048 × 858 | 50.95 | 30.59 | -40.0% | 14.2 → 14.3 |
| 1708 | WEBP | 3648 × 2736 | 243.33 | 217.93 | -10.4% | 85.5 → 85.4 |
| 2158 | JXL | 2268 × 1512 | 129.31 | 123.82 | -4.2% | 62.3 → 62.3 |
| | **Total** | | **6310.39** | **6204.34** | **-1.7%** | 178.6 → 177.8 |

Across all 72 opens per version, the median was 235.04 → 218.04 ms and nearest-rank p95 was 1023.02 → 977.38 ms. The sample emphasises HEIC, AVIF and phone JPEGs. These timings depend on the chosen files and the host.

## Offline vector and animation replay

The [manifest](../tests/p59_vector_corpus.jsonl) supplies the file digests. The [native vector test](../tests/p59_vector_probe.cpp) requested a 256-pixel thumbnail and a full image. For timed scenes it followed the native scene player through one cycle and checked dimensions, delays and loop state. Static SVG in this test covers the first image. Separate tests exercise animated SVG, compressed SVG and timing. The frame column counts timed scene frames only. Rows include legacy metafiles. The comparison uses the saved stage 35 replay of the same inputs. A change in a fingerprint identifies a difference in the first image or thumbnail and does not by itself establish rendering quality.

| Type | Inputs | Passed | Rejected | Frames | Newly passed | Newly rejected | Changed fingerprints |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| ani | 100 | 99 | 1 | 2,973 | 0 | 0 | 0 |
| emf | 100 | 78 | 22 | 0 | 0 | 0 | 0 |
| jng | 12 | 12 | 0 | 0 | 0 | 0 | 0 |
| json | 98 | 97 | 1 | 15,993 | 0 | 0 | 0 |
| lottie | 70 | 70 | 0 | 44,706 | 0 | 0 | 1 |
| mng | 9 | 7 | 2 | 132 | 0 | 0 | 0 |
| svg | 1,000 | 950 | 50 | 0 | 0 | 0 | 0 |
| svgz | 100 | 71 | 29 | 0 | 0 | 0 | 0 |
| tgs | 100 | 99 | 1 | 12,675 | 0 | 0 | 0 |
| wmf | 100 | 90 | 10 | 0 | 0 | 0 | 0 |
| Total | 1,689 | 1,573 | 116 | 76,479 | 0 | 0 | 1 |

The changed dotLottie file (SHA-256 prefix 58505efdcaa8) includes a 26° skew that now affects both the poster and first frame. Both runs completed 168 frames in 7,000 ms of source time. The rejected files include unsupported constructs and inputs that require external resources. No new file started failing.

## Release qualification

[Qualified revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/ced9a6c37168757706b50c0c1d4f27799fd1bd19c10f217b542cc86c1b93b81b) · [Native suites and benchmarks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51945191264) · [Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51945191295)

The installer targets are Windows x64, Windows ARM64 and Apple silicon. Linux runs the portable regression suite on both CPU architectures. The last two columns show one synthetic 16,000 × 12,500 grayscale JPEG and a 1,027 × 513 corner region, timed separately in milliseconds. They measure a generated fixture in a test process, without disk I/O or window presentation.

| Platform | CTest passed | Failed | Skipped | Overview ms | Region ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 190 | 0 | 0 | 980.71 | 2.90 |
| Windows ARM64 | 190 | 0 | 0 | 1056.60 | 1.73 |
| macOS Apple silicon (arm64) | 186 | 0 | 0 | 681.33 | 2.94 |
| Linux AMD64 | 184 | 0 | 0 | 1051.89 | 2.91 |
| Linux ARM64 | 184 | 0 | 0 | 876.35 | 1.80 |

The Windows checks exercise install and cleanup, update selection, viewer and diagnostic windows, report export, Explorer components and the benchmark UI. The Apple run checks the AppKit bundle, Quick Look extension, native architecture and package contents. The three platform source builds exclude development fixtures. The release gate checks the tag's production files, the architecture and embedded Windows payloads, and the six uploaded digests. The macOS app carries an ad hoc signature. The package is unsigned and has no Apple notarisation. The Windows installers are unsigned. Hosted checks cannot cover every physical monitor, local policy or shell cache.

### Compatibility replay

The [compatibility corpus](../tests/compatibility_corpus.jsonl) covered 2,736 entries (2,736 distinct SHA-256 digests, 35.71 GB). All expected classifications matched. Both display and thumbnail succeeded for 2,718 entries. These include 25 partial images, 5 base results and 2 posters. The animation pass checked 12,123 frame records. These are compatibility outcomes. Pixel equivalence was tested separately.

The 18 remaining rejections are unchanged from 1.3.3. Five HEICs hit a container range, box size, item information, location or HEVC coefficient check. Nine JPEG XL files hit directory, prefix, split, brand, reference or size limits. Three GIFs and one APNG were rejected by their stream parsers. Some are negative fixtures. This is not an estimate of the share of valid photos that fail in everyday use.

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

* The Linux AMD64 comparison used both native builds on the same 200 JPEG, 100 PNG and 100 WebP files from the compatibility corpus. The output dimensions and 64-bit pixel fingerprints matched for full images and 256-pixel thumbnails. Two damaged files (lines 1223 and 1480) used the production partial-image path in both versions. The same checks also matched for all 36 public HEIC, AVIF and JPEG XL inputs listed in the [stage 26 comparison](STAGE_26.md). The inputs were verified against their SHA-256 digests.
* The 1,002-file Internet set matched the expected first-image and thumbnail results at all five sizes. There were 979 readable files, including partial and poster results, and 23 expected rejections.
* The 273-file set matched 257 readable cases and 16 known rejections.
* WebP animation set — 300 successful cases with 17,403 frames.
* YouTube certification WebP set — 13 successful cases with 337 frames.

For the 300-file WebP set, the [playback probe](../tools/webp_playback_probe.cpp) also streamed three cycles per file on Linux AMD64. The SHA-256 digest matched 1.3.3 for every stream, covering 52,209 displayed frames and 53,894,922,300 bytes per version. The output includes full composited BGRA, frame indices, the compatibility delay in milliseconds and loop state. The separate virtual refresh test covers the new nanosecond scheduling path.

The native media test verified all 28 pinned display, animation and thumbnail results. The 2,736-entry replay uses the release codec, including the final VP8 partition reader and PNG predictor.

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

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.3.3 ports tree at [da5bff2](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/da5bff2fd9ecf26b112c74f95306ec3dd1ff9dfc41afdbdfe7cadda1afbea63c). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.3.3, 1.3.4, 1.3.4, 1.3.3. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.3.4 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 10082.32 → 10315.58 (+2.3%) | 13337.92 → 13195.40 (-1.1%) | 41760.87 → 44266.22 (+6.0%) | 11951.22 → 12230.44 (+2.3%) |
| Windows ARM64 | 17992.79 → 18785.25 (+4.4%) | 22521.48 → 23326.02 (+3.6%) | 89085.99 → 98557.81 (+10.6%) | 21593.30 → 22657.07 (+4.9%) |
| macOS Apple silicon (arm64) | 17980.49 → 19573.21 (+8.9%) | 22004.84 → 23231.47 (+5.6%) | 70781.92 → 72986.77 (+3.1%) | 21040.37 → 22690.99 (+7.8%) |

## Variation between runs

CPV-2 scores are points. Each cell below is the population standard deviation divided by the mean of the two runs for that version. Two runs provide a check on variability, without establishing statistical significance. Signed changes in the throughput table include slower cases.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 1.72% → 0.14% | 0.58% → 0.62% | 0.97% → 0.71% | 1.22% → 0.02% |
| Windows ARM64 | 0.09% → 0.85% | 0.31% → 0.10% | 0.08% → 0.25% | 0.05% → 0.66% |
| macOS Apple silicon (arm64) | 1.11% → 0.51% | 0.87% → 6.92% | 2.63% → 12.06% | 0.54% → 0.93% |

## Targeted decoder timings

Times in milliseconds, 1.3.3 → 1.3.4. Lower times are better. The [targeted run](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/da5bff2fd9ecf26b112c74f95306ec3dd1ff9dfc41afdbdfe7cadda1afbea63c/tests/stage33_focus.cpp) used unchanged CPV-2 inputs in memory. PNG and 8-bit HEIC use 12 MP sources. Each animation has 12 frames at 800 × 600 for GIF and 1,920 × 1,080 for WebP and APNG. Each entry is the average of two nine-sample medians in baseline, candidate, candidate, baseline order. Each process warmed the decoder first and compared the pixel fingerprint of every measured result with its warm-up. The four fingerprints also had to match between processes for each case on each platform. Image generation, verification and display are outside the timed intervals. The animation tests time decoding and compositing. They exclude playback delays.

| Platform | PNG 256 px | HEIC 256 px | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 64.05 → 65.62 (+2.4%) | 256.13 → 251.40 (-1.8%) | 5.47 → 5.57 (+1.9%) | 67.36 → 55.97 (-16.9%) | 48.44 → 49.27 (+1.7%) |
| Windows ARM64 | 53.09 → 54.06 (+1.8%) | 217.66 → 218.92 (+0.6%) | 2.45 → 2.46 (+0.4%) | 29.87 → 23.83 (-20.2%) | 25.08 → 23.55 (-6.1%) |
| macOS arm64 | 63.60 → 61.61 (-3.1%) | 144.34 → 137.22 (-4.9%) | 3.08 → 2.80 (-9.1%) | 31.90 → 19.88 (-37.7%) | 38.24 → 34.36 (-10.1%) |

## Large streaming thumbnails

Elapsed time in milliseconds for a single native 256-pixel thumbnail of generated 24-bit BMP data, 1.3.3 → 1.3.4. The reader generated constant scanlines in memory. These tests exercise the complete reduction, check every output byte and enforce a 512 KiB limit per read. They exclude physical disk latency. The single timing pair is indicative only.

| Platform | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 62.58 → 65.38 (+4.5%) | 86.98 → 85.39 (-1.8%) | 142.46 → 175.05 (+22.9%) | 291.55 → 285.48 (-2.1%) |
| Windows ARM64 | 53.59 → 55.10 (+2.8%) | 61.38 → 61.56 (+0.3%) | 91.01 → 91.11 (+0.1%) | 182.36 → 182.74 (+0.2%) |
| macOS arm64 | 39.49 → 56.08 (+42.0%) | 50.23 → 82.64 (+64.5%) | 81.96 → 93.55 (+14.2%) | 172.27 → 185.37 (+7.6%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.3.3 → 1.3.4 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 86.46 → 70.61 | 77.72 → 76.66 | 89.77 → 81.11 |
| Windows ARM64 | 47.43 → 38.93 | 37.26 → 37.38 | 40.57 → 60.51 |
| macOS arm64 | 875.20 → 413.24 | 458.40 → 383.56 | 698.10 → 662.80 |

The native 1.3.4 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.89 | 7.90 | 1172.66 |
| Windows ARM64 | 9.38 | 9.42 | 9.42 | 479.566 |
| macOS arm64 | 6.31 | 6.31 | 6.31 | 407.17 |

## Binary sizes

KiB, 1.3.3 → 1.3.4. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6787.0 → 6798.5 | 4628.0 → 4639.5 | 12887.0 → 12910.0 | 458.5 → 458.5 |
| Windows ARM64 | 6340.0 → 6353.5 | 4196.0 → 4210.5 | 11994.0 → 12022.0 | 458.0 → 458.0 |
| macOS arm64 | 5959.6 → 5975.8 | 5360.9 → 5377.1 | 5685.9 → 5708.4 | — |

## Animation and thumbnail rendering

Times in microseconds, 1.3.3 → 1.3.4. Lower is better. Both versions ran the same [timing code](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/da5bff2fd9ecf26b112c74f95306ec3dd1ff9dfc41afdbdfe7cadda1afbea63c/tests/stage28_render.cpp) on the same host in old, new, new, old order. Each entry averages two process medians after a warm-up. Every displayed pixel contributed to the verification hash outside the timed intervals. Sequence fingerprints agreed across the four runs on each system. These tests exclude file I/O, entropy decoding, display uploads, scheduling and monitor refresh.

### Changing frames

Each process advanced 32 frames and recorded the last 31 execution times. APNG used three different 1280 × 720 full-size SOURCE frames with PREVIOUS disposal and loop resets. The Lottie solid layer changed position on a 512 × 512 canvas. SVG translated 16 quadratic paths on the same canvas size. Direct APNG presentation reuses the existing pixel buffers. Sub-microsecond results primarily reflect control flow and timer resolution. Where the measured time rounded to zero the percentage is omitted.

| Platform | APNG playback | Lottie motion | SVG motion |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.100 → 0.200 (+100.000%) | 641.300 → 650.850 (+1.49%) | 1249.500 → 1300.750 (+4.10%) |
| Windows ARM64 | 0.050 → 0.050 (+0.00%) | 194.850 → 194.800 (-0.03%) | 672.400 → 685.750 (+1.99%) |
| macOS Apple silicon (arm64) | 0.521 → 0.312 (-40.02%) | 153.105 → 146.250 (-4.48%) | 606.000 → 549.813 (-9.27%) |

### Canvas, holds and thumbnails

The six historical cases use nine measured samples per process. The APNG canvas test copies into an independent canvas, even when the source is full-size. GIF uses an opaque palette frame. WebP overlays a mixed-alpha patch on a base frame. Lottie and SVG advance the clock through fixed positions. These hold times illustrate avoided work and do not predict continuous motion. The SVG thumbnail case parses and renders a fresh 128-pixel image.

| Platform | GIF | APNG canvas | WebP | Lottie hold | SVG hold | SVG thumbnail |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 252.700 → 254.950 (+0.89%) | 236.000 → 227.950 (-3.41%) | 695.700 → 576.250 (-17.17%) | 0.100 → 0.100 (+0.00%) | 0.000 → 0.050 (timer limit) | 236.750 → 230.900 (-2.47%) |
| Windows ARM64 | 270.700 → 260.450 (-3.79%) | 109.950 → 107.650 (-2.09%) | 369.900 → 373.050 (+0.85%) | 0.050 → 0.050 (+0.00%) | 0.050 → 0.000 (timer limit) | 185.650 → 187.800 (+1.16%) |
| macOS Apple silicon (arm64) | 585.938 → 360.417 (-38.49%) | 108.146 → 98.270 (-9.13%) | 324.666 → 311.459 (-4.07%) | 0.771 → 0.230 (-70.23%) | 0.249 → 0.125 (-49.90%) | 106.917 → 112.062 (+4.81%) |

### Opaque thumbnail reduction

The 12 MP cases reduce 4,000 × 3,000 rows to 256 × 192 using the shell area filter. The timing includes accumulator setup and filtering of padded BGR and BGRX rows. It excludes decoding and IO. Lower times in microseconds are better.

| Platform | BGR | BGRX |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 6142.200 → 6330.950 (+3.07%) | 6666.950 → 6769.350 (+1.54%) |
| Windows ARM64 | 2884.750 → 2868.900 (-0.55%) | 2890.250 → 2891.050 (+0.03%) |
| macOS Apple silicon (arm64) | 4002.187 → 3461.709 (-13.50%) | 4328.646 → 4404.833 (+1.76%) |

## Apple silicon GIF display preparation

The native 12-frame, 800 × 600 GIF in CPV-2 was decoded before timing. Each process measured sixteen loops after a warm-up and retained all twelve original images for the lifetime check. The timer includes advancement and creation of the Core Graphics image for each frame. It excludes entropy decoding, drawing to a window, delays and the pixel check. The final column gives the ratio of mean loop medians. All times are milliseconds for a complete loop.

| Order | 1.3.3 | 1.3.4 | Time change |
| --- | ---: | ---: | ---: |
| 1.3.3 first | 1.6106 | 1.5898 | -1.3% |
| 1.3.4 first | 1.5123 | 1.8491 | +22.3% |
| Both orders | 1.5614 | 1.7194 | +10.1% |

## Per-case results


### Windows x64 (AMD64)

[Actions run 51945191264](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51945191264) · INTEL(R) XEON(R) PLATINUM 8573C · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 11805.0, 12228.0, 12232.8, 12097.5.
Peak working set in MiB for the entire benchmark in that order was 584.3, 584.1, 584.0, 584.0. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.3 | Median 1.3.4 | Time change | p95 1.3.3 | p95 1.3.4 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 74.95 | 75.75 | +1.1% | 80.36 | 81.48 |
| JPEG 24 MP progressive | 277.62 | 261.67 | -5.7% | 289.46 | 268.87 |
| JPEG 48 MP baseline | 221.24 | 211.51 | -4.4% | 227.94 | 220.43 |
| PNG 4 MP RGB | 16.16 | 15.96 | -1.2% | 16.55 | 16.26 |
| PNG 12 MP RGBA | 91.04 | 91.54 | +0.6% | 93.88 | 95.88 |
| WebP 4 MP lossless | 10.65 | 9.58 | -10.0% | 10.83 | 9.80 |
| WebP 12 MP lossy | 312.94 | 313.46 | +0.2% | 324.59 | 315.97 |
| HEIC 12 MP 8-bit | 238.26 | 248.34 | +4.2% | 241.81 | 252.93 |
| HEIC 48 MP 10-bit | 1102.88 | 1123.84 | +1.9% | 1133.89 | 1125.49 |
| AVIF 4 MP 8-bit | 333.14 | 293.09 | -12.0% | 335.90 | 298.90 |
| AVIF 12 MP 10-bit | 1191.33 | 1053.87 | -11.5% | 1206.64 | 1068.68 |
| JPEG XL 12 MP lossy | 268.79 | 271.17 | +0.9% | 274.21 | 274.21 |
| JPEG XL 24 MP lossless | 819.81 | 816.36 | -0.4% | 829.61 | 821.14 |
| BMP 12 MP | 18.14 | 18.23 | +0.5% | 19.39 | 18.58 |
| BMP 48 MP | 72.49 | 74.01 | +2.1% | 74.54 | 101.26 |
| JPEG 256 px | 23.33 | 23.15 | -0.8% | 23.66 | 23.41 |
| PNG 256 px | 64.38 | 72.19 | +12.1% | 64.77 | 73.23 |
| WebP 256 px | 321.33 | 322.79 | +0.5% | 329.78 | 327.84 |
| HEIC 256 px | 250.48 | 261.91 | +4.6% | 256.76 | 271.44 |
| AVIF 256 px | 294.04 | 296.40 | +0.8% | 300.37 | 297.29 |
| JPEG XL 256 px | 268.09 | 272.19 | +1.5% | 279.94 | 282.13 |
| GIF 256 px | 2.09 | 2.09 | +0.0% | 2.22 | 2.16 |
| Animated WebP 256 px | 20.08 | 18.12 | -9.7% | 22.97 | 20.99 |
| APNG 256 px | 11.78 | 11.71 | -0.6% | 12.13 | 12.49 |
| BMP 256 px | 11.93 | 12.44 | +4.3% | 12.17 | 12.82 |
| GIF 800 x 600 | 5.15 | 5.06 | -1.7% | 5.38 | 5.15 |
| Animated WebP 1080p | 66.96 | 56.53 | -15.6% | 70.95 | 58.23 |
| APNG 1080p | 48.56 | 49.14 | +1.2% | 48.99 | 49.86 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 65.3807 ms
200 MP, 600004112 bytes, peak read 480000, 256px 85.3889 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 285.475 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 175.054 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51945191264](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51945191264) · Cobalt 200 · 4 logical processors · 16373 MiB · NEON

Individual Overall scores in execution order were 21604.4, 22506.9, 22807.2, 21582.2.
Peak working set in MiB for the entire benchmark in that order was 591.1, 590.9, 590.4, 589.6. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.3 | Median 1.3.4 | Time change | p95 1.3.3 | p95 1.3.4 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 63.77 | 59.54 | -6.6% | 64.36 | 62.75 |
| JPEG 24 MP progressive | 150.08 | 142.26 | -5.2% | 163.70 | 183.12 |
| JPEG 48 MP baseline | 124.40 | 114.95 | -7.6% | 125.37 | 117.67 |
| PNG 4 MP RGB | 7.99 | 7.84 | -1.9% | 8.13 | 8.36 |
| PNG 12 MP RGBA | 54.99 | 51.81 | -5.8% | 55.26 | 52.64 |
| WebP 4 MP lossless | 5.67 | 4.70 | -17.2% | 5.89 | 4.85 |
| WebP 12 MP lossy | 176.55 | 170.06 | -3.7% | 177.49 | 172.89 |
| HEIC 12 MP 8-bit | 194.40 | 194.98 | +0.3% | 195.38 | 209.45 |
| HEIC 48 MP 10-bit | 721.42 | 712.29 | -1.3% | 723.49 | 713.50 |
| AVIF 4 MP 8-bit | 161.03 | 161.36 | +0.2% | 162.06 | 161.90 |
| AVIF 12 MP 10-bit | 532.17 | 533.53 | +0.3% | 536.19 | 563.25 |
| JPEG XL 12 MP lossy | 139.79 | 137.31 | -1.8% | 142.04 | 139.43 |
| JPEG XL 24 MP lossless | 379.02 | 375.68 | -0.9% | 385.41 | 379.53 |
| BMP 12 MP | 5.32 | 4.69 | -11.9% | 5.98 | 5.13 |
| BMP 48 MP | 19.12 | 19.63 | +2.6% | 19.88 | 20.65 |
| JPEG 256 px | 18.54 | 18.21 | -1.8% | 18.64 | 18.35 |
| PNG 256 px | 53.34 | 54.69 | +2.5% | 53.53 | 56.08 |
| WebP 256 px | 180.33 | 173.67 | -3.7% | 184.47 | 189.95 |
| HEIC 256 px | 214.64 | 212.56 | -1.0% | 216.53 | 214.95 |
| AVIF 256 px | 164.57 | 165.55 | +0.6% | 166.28 | 173.91 |
| JPEG XL 256 px | 142.82 | 141.72 | -0.8% | 144.75 | 142.49 |
| GIF 256 px | 0.80 | 0.80 | -1.1% | 0.86 | 0.85 |
| Animated WebP 256 px | 10.96 | 9.25 | -15.6% | 11.44 | 9.55 |
| APNG 256 px | 7.01 | 6.50 | -7.3% | 7.06 | 6.74 |
| BMP 256 px | 5.37 | 5.10 | -5.0% | 5.65 | 5.28 |
| GIF 800 x 600 | 2.32 | 2.32 | -0.4% | 2.54 | 2.42 |
| Animated WebP 1080p | 29.80 | 23.55 | -21.0% | 30.14 | 23.90 |
| APNG 1080p | 24.89 | 23.34 | -6.2% | 25.25 | 23.62 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 55.0959 ms
200 MP, 600004112 bytes, peak read 480000, 256px 61.5587 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 182.741 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 91.1094 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51945191264](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51945191264) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 21153.2, 22902.1, 22479.9, 20927.6.
Peak working set in MiB for the entire benchmark in that order was 1090.0, 1097.6, 1099.0, 1097.5. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.3 | Median 1.3.4 | Time change | p95 1.3.3 | p95 1.3.4 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 63.16 | 58.47 | -7.4% | 77.33 | 72.37 |
| JPEG 24 MP progressive | 151.99 | 142.44 | -6.3% | 171.17 | 169.99 |
| JPEG 48 MP baseline | 144.10 | 112.20 | -22.1% | 194.74 | 125.30 |
| PNG 4 MP RGB | 6.41 | 6.18 | -3.7% | 9.50 | 8.73 |
| PNG 12 MP RGBA | 81.54 | 73.17 | -10.3% | 88.98 | 80.07 |
| WebP 4 MP lossless | 5.16 | 2.94 | -43.0% | 5.93 | 3.97 |
| WebP 12 MP lossy | 137.92 | 131.35 | -4.8% | 147.93 | 139.17 |
| HEIC 12 MP 8-bit | 190.39 | 182.58 | -4.1% | 247.14 | 192.41 |
| HEIC 48 MP 10-bit | 707.74 | 646.86 | -8.6% | 755.76 | 717.59 |
| AVIF 4 MP 8-bit | 161.30 | 188.00 | +16.6% | 195.82 | 261.73 |
| AVIF 12 MP 10-bit | 552.90 | 586.06 | +6.0% | 599.91 | 649.35 |
| JPEG XL 12 MP lossy | 135.27 | 151.74 | +12.2% | 146.27 | 156.73 |
| JPEG XL 24 MP lossless | 512.97 | 537.18 | +4.7% | 703.27 | 630.50 |
| BMP 12 MP | 4.77 | 3.97 | -16.6% | 6.13 | 4.47 |
| BMP 48 MP | 15.36 | 14.50 | -5.7% | 19.23 | 15.68 |
| JPEG 256 px | 21.76 | 21.85 | +0.4% | 29.60 | 24.62 |
| PNG 256 px | 68.71 | 72.99 | +6.2% | 75.33 | 80.31 |
| WebP 256 px | 138.45 | 145.33 | +5.0% | 159.10 | 200.43 |
| HEIC 256 px | 155.94 | 165.54 | +6.2% | 161.89 | 207.81 |
| AVIF 256 px | 157.28 | 180.40 | +14.7% | 203.18 | 240.94 |
| JPEG XL 256 px | 124.10 | 141.66 | +14.1% | 151.23 | 204.51 |
| GIF 256 px | 1.40 | 1.21 | -13.5% | 1.77 | 1.96 |
| Animated WebP 256 px | 8.98 | 5.78 | -35.7% | 11.70 | 8.66 |
| APNG 256 px | 7.84 | 7.20 | -8.1% | 10.40 | 9.54 |
| BMP 256 px | 6.13 | 5.13 | -16.3% | 7.29 | 6.57 |
| GIF 800 x 600 | 3.46 | 3.77 | +9.0% | 4.14 | 4.90 |
| Animated WebP 1080p | 31.99 | 26.89 | -16.0% | 33.36 | 31.78 |
| APNG 1080p | 31.15 | 32.63 | +4.8% | 36.06 | 60.77 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 56.0767 ms
200 MP, 600004112 bytes, peak read 480000, 256px 82.6406 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 185.368 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 93.5538 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The [same Apple silicon runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51945191264) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.3.4, 1.3.3, 1.3.3, 1.3.4 order were 26869.9, 25513.0, 26884.0, 28728.1. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 22871.59 → 23731.13 (+3.8%) | 26296.63 → 27585.92 (+4.9%) | 77623.45 → 99334.88 (+28.0%) | 26198.49 → 27799.03 (+6.1%) |

| Case | Median 1.3.3 | Median 1.3.4 | Time change | p95 1.3.3 | p95 1.3.4 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 49.63 | 44.32 | -10.7% | 59.41 | 48.60 |
| JPEG 24 MP progressive | 127.25 | 138.42 | +8.8% | 136.88 | 155.07 |
| JPEG 48 MP baseline | 99.53 | 92.51 | -7.1% | 105.42 | 96.22 |
| PNG 4 MP RGB | 6.26 | 5.78 | -7.7% | 7.30 | 6.50 |
| PNG 12 MP RGBA | 64.94 | 62.86 | -3.2% | 66.07 | 66.02 |
| WebP 4 MP lossless | 4.14 | 2.89 | -30.1% | 4.35 | 3.32 |
| WebP 12 MP lossy | 112.62 | 103.22 | -8.3% | 117.48 | 119.59 |
| HEIC 12 MP 8-bit | 137.34 | 128.97 | -6.1% | 140.70 | 139.30 |
| HEIC 48 MP 10-bit | 506.73 | 504.33 | -0.5% | 597.15 | 562.22 |
| AVIF 4 MP 8-bit | 126.94 | 121.48 | -4.3% | 138.45 | 129.09 |
| AVIF 12 MP 10-bit | 404.13 | 433.01 | +7.1% | 433.65 | 458.32 |
| JPEG XL 12 MP lossy | 99.05 | 108.47 | +9.5% | 110.50 | 141.45 |
| JPEG XL 24 MP lossless | 499.38 | 518.94 | +3.9% | 550.51 | 536.44 |
| BMP 12 MP | 3.48 | 4.04 | +16.1% | 3.64 | 4.20 |
| BMP 48 MP | 11.84 | 13.69 | +15.7% | 12.72 | 15.25 |
| JPEG 256 px | 17.65 | 18.89 | +7.0% | 17.88 | 19.47 |
| PNG 256 px | 54.96 | 57.53 | +4.7% | 60.22 | 60.72 |
| WebP 256 px | 103.56 | 108.61 | +4.9% | 115.01 | 116.62 |
| HEIC 256 px | 120.41 | 136.61 | +13.5% | 143.20 | 149.16 |
| AVIF 256 px | 157.22 | 160.21 | +1.9% | 159.92 | 185.99 |
| JPEG XL 256 px | 120.40 | 117.32 | -2.6% | 122.68 | 124.94 |
| GIF 256 px | 1.03 | 0.83 | -19.5% | 1.21 | 0.98 |
| Animated WebP 256 px | 7.88 | 5.01 | -36.4% | 8.13 | 6.10 |
| APNG 256 px | 6.77 | 6.32 | -6.7% | 7.24 | 6.54 |
| BMP 256 px | 5.24 | 5.31 | +1.2% | 5.81 | 5.84 |
| GIF 800 x 600 | 2.67 | 2.67 | +0.2% | 2.82 | 3.14 |
| Animated WebP 1080p | 30.37 | 17.21 | -43.3% | 34.71 | 21.54 |
| APNG 1080p | 32.54 | 27.11 | -16.7% | 35.51 | 33.01 |

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51945191264) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.3, 1.3.4, 1.3.4, 1.3.3 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.3 sum (ms) | 1.3.4 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1498.88 | 1636.82 | +9.2% | +4.8% |
| 96 px | 10 | 642.60 | 658.87 | +2.5% | -9.4% |
| 128 px | 10 | 678.59 | 665.99 | -1.9% | -9.7% |
| 256 px | 10 | 643.92 | 671.72 | +4.3% | -7.1% |
| 512 px | 10 | 729.86 | 682.72 | -6.5% | -8.3% |
| 1024 px | 10 | 773.12 | 783.21 | +1.3% | -0.7% |
| All thumbnails | 50 | 3468.09 | 3462.51 | -0.2% | -7.1% |

Maximum individual process peak RSS in execution order (MiB) was 381.9, 381.8, 381.7, 383.0. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.3 → 1.3.4 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.35 → 0.41 | 19.71 → 20.57 | 20.68 → 25.59 | 19.88 → 19.13 | 31.78 → 37.27 | 58.83 → 60.05 |
| JPEG 24 MP progressive | 171.68 → 138.52 | — | — | — | — | — |
| JPEG 48 MP baseline | 103.06 → 131.11 | — | — | — | — | — |
| PNG 4 MP RGB | 0.09 → 0.10 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.67 → 0.52 | 59.33 → 53.99 | 59.20 → 54.54 | 58.44 → 55.32 | 72.35 → 64.39 | 77.01 → 85.33 |
| WebP 4 MP lossless | 0.18 → 0.18 | — | — | — | — | — |
| WebP 12 MP lossy | 0.29 → 0.31 | 127.82 → 119.30 | 126.89 → 118.58 | 118.70 → 126.40 | 118.19 → 127.54 | 140.72 → 130.58 |
| HEIC 12 MP 8-bit | 0.15 → 0.13 | 146.20 → 154.41 | 149.54 → 160.68 | 146.06 → 158.50 | 175.59 → 159.56 | 157.89 → 160.80 |
| HEIC 48 MP 10-bit | 568.91 → 608.89 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.09 → 0.17 | 153.46 → 172.66 | 166.09 → 167.41 | 156.06 → 176.19 | 182.16 → 153.10 | 156.28 → 177.05 |
| AVIF 12 MP 10-bit | 0.19 → 0.17 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.19 → 0.16 | 107.24 → 114.52 | 125.61 → 115.07 | 114.65 → 111.88 | 113.14 → 109.82 | 132.17 → 124.69 |
| JPEG XL 24 MP lossless | 578.67 → 673.76 | — | — | — | — | — |
| GIF 800 x 600 | — | 1.19 → 0.69 | 0.91 → 0.61 | 1.56 → 1.23 | 2.17 → 1.74 | 0.74 → 0.88 |
| Animated WebP 1080p | — | 10.93 → 7.15 | 11.48 → 7.33 | 11.32 → 6.19 | 13.74 → 9.60 | 15.76 → 11.62 |
| APNG 1080p | — | 8.01 → 7.81 | 8.94 → 7.98 | 8.12 → 7.77 | 10.13 → 9.55 | 11.67 → 11.90 |
| BMP 12 MP | 16.03 → 16.50 | 8.72 → 7.77 | 9.25 → 8.19 | 9.12 → 9.11 | 10.61 → 10.14 | 22.06 → 20.31 |
| BMP 48 MP | 58.34 → 65.89 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51945191264) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.4, 1.3.3, 1.3.3, 1.3.4 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.3 sum (ms) | 1.3.4 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1679.75 | 1647.99 | -1.9% | -8.4% |
| 96 px | 10 | 687.77 | 676.90 | -1.6% | -4.9% |
| 128 px | 10 | 696.06 | 670.04 | -3.7% | -5.4% |
| 256 px | 10 | 689.53 | 653.31 | -5.3% | -6.6% |
| 512 px | 10 | 719.87 | 712.00 | -1.1% | -1.6% |
| 1024 px | 10 | 796.92 | 772.54 | -3.1% | +6.2% |
| All thumbnails | 50 | 3590.15 | 3484.80 | -2.9% | -2.5% |

Maximum individual process peak RSS in execution order (MiB) was 383.1, 381.7, 381.7, 382.9. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.3 → 1.3.4 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.45 → 0.40 | 20.32 → 19.46 | 20.28 → 19.39 | 20.27 → 21.24 | 31.99 → 29.22 | 68.39 → 52.54 |
| JPEG 24 MP progressive | 163.73 → 137.93 | — | — | — | — | — |
| JPEG 48 MP baseline | 131.42 → 104.89 | — | — | — | — | — |
| PNG 4 MP RGB | 0.11 → 0.10 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.54 → 0.58 | 58.07 → 60.62 | 67.48 → 69.27 | 55.90 → 63.76 | 68.48 → 71.62 | 83.17 → 89.81 |
| WebP 4 MP lossless | 0.19 → 0.15 | — | — | — | — | — |
| WebP 12 MP lossy | 0.19 → 0.18 | 143.02 → 121.15 | 130.49 → 127.55 | 136.00 → 125.58 | 128.63 → 137.43 | 135.56 → 142.16 |
| HEIC 12 MP 8-bit | 0.10 → 0.11 | 169.44 → 165.86 | 171.78 → 159.82 | 166.33 → 161.45 | 184.23 → 170.75 | 178.34 → 169.25 |
| HEIC 48 MP 10-bit | 473.93 → 559.16 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.10 → 0.08 | 151.24 → 145.24 | 153.69 → 132.75 | 152.56 → 133.73 | 138.12 → 137.79 | 136.82 → 140.97 |
| AVIF 12 MP 10-bit | 0.20 → 0.18 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.20 → 0.15 | 123.79 → 146.08 | 128.30 → 141.26 | 134.76 → 128.34 | 141.53 → 140.32 | 156.87 → 138.94 |
| JPEG XL 24 MP lossless | 844.75 → 782.29 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.78 → 0.84 | 0.68 → 0.76 | 1.16 → 1.21 | 1.53 → 1.77 | 0.30 → 0.72 |
| Animated WebP 1080p | — | 8.64 → 6.01 | 10.42 → 6.52 | 10.00 → 6.18 | 10.14 → 7.90 | 13.33 → 10.65 |
| APNG 1080p | — | 6.52 → 6.66 | 7.06 → 6.79 | 6.59 → 6.56 | 8.42 → 7.41 | 8.91 → 9.75 |
| BMP 12 MP | 12.42 → 11.94 | 5.96 → 4.99 | 5.87 → 5.93 | 5.96 → 5.25 | 6.79 → 7.79 | 15.22 → 17.74 |
| BMP 48 MP | 51.42 → 49.86 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.3.4) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51949695209)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files matched. The Windows updater selected the corresponding setup file for each architecture from 1.3.3 and skipped the update from 1.3.4.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.3.4-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.4/ClassicPhotoViewer-1.3.4-Windows-ARM64-source.zip) | 1667514 | `1c26bcc4d7b3c9eb127b1393e32dfe98bb07cf4a987ea46121ff7064e842ec96` |
| [ClassicPhotoViewer-1.3.4-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.4/ClassicPhotoViewer-1.3.4-Windows-x64-AMD64-source.zip) | 1670100 | `c749a42c7f537b09a36f0799ad87260d7a8101182d01c1fe1aa2b18a5ebddb7d` |
| [ClassicPhotoViewer-1.3.4-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.4/ClassicPhotoViewer-1.3.4-macOS-Apple-silicon-arm64-source.zip) | 1511817 | `530a62045b19ae0ac198b181c7d21b9cf3cc60f0139924a6cceceff75bcb3ed7` |
| [ClassicPhotoViewer-1.3.4-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.4/ClassicPhotoViewer-1.3.4-macOS-Apple-silicon-arm64.pkg) | 5845353 | `81ab61ac6e3272df4bf720a86d527db86f43d28a4380b486a4b132fe6b612a2f` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.4/ClassicPhotoViewerSetup-arm64.exe) | 12310528 | `b21896ea7e0432bced98398a967669bca5249038425b58b4b464fe9caa7e6819` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.4/ClassicPhotoViewerSetup.exe) | 13219840 | `862292ac15fa67a1b3e97a24d0b620aa545ec5802b72d0146f674dbea26d56cc` |
