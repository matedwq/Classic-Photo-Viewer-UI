# Stage 36 · Classic Photo Viewer UI 1.3.1

[Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.3.1) · [Roadmap](ROADMAP_AFTER_1.3.0.md) · [Build instructions](RELEASE_1.3.1_README.md) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage36-1.3.1)

## Everyday photos

* JPEG display and thumbnails accept the standalone TEM marker in the header. They recognise the Galaxy S23 Ultra's zero spectral end in a baseline 4:2:0 scan with restart interval four. The decoder still reads the AC coefficients and checks restart order. Strict embedded streams retain their checks.
* PNG can skip damaged optional metadata without discarding valid image data. The streaming thumbnail path keeps eligible RGB and RGBA scanlines in source order through reduction, avoiding a full-width BGRA conversion. Palette, colour management and transparency handling remain subject to the decoder's validation.
* TIFF accepts a zero RowsPerStrip value for an unambiguous single chunky strip. WebP can read a final odd-length still VP8 or VP8L payload that reaches the end of the file without the alignment byte. The payload itself must be present.
* HEIF isolates a missing payload for recognised optional camera depth and mask items after checking the dependency graph. An unknown or required auxiliary, especially alpha, cannot be dropped by this rule. A final mdat box extending to EOF can supply a bounded linked thumbnail. AVIF recognises additional mobile gain and depth identifiers.

## Zoom and image quality

An overview lets the viewer avoid allocating an entire 800 MB BGRA frame at 200 MP. Complete sequential JPEGs with one baseline scan use at most 65,536 entropy checkpoints. The compressed snapshot, bit reservoir, DC predictors and restart position let the viewer resume near the requested rectangle. One extra MCU on each side supplies interpolation samples. Progressive, damaged, extended, CMYK and JPEG XT files retain their existing paths.

A large, aligned HEVC grid can restore visible source resolution from the original tiles. The decoder maps the requested rectangle through rotation and mirror operations, adds a chroma border and converts the selected tiles together. The overview remains available while a background worker prepares the result. The grid view uses the validated SDR base. Large grids with alpha, a clean aperture, unsupported prediction or a different layer structure do not gain arbitrary full-resolution compositing. The detail request has a 16-megapixel limit including neighbouring tiles. These paths apply to supported still images.

## Classic Photo Diagnostic 2

Use **File → Diagnostic**. Windows also provides the standalone ClassicPhotoDiagnostic build target. Its command line accepts `--report` or `--report-all`, a new report path and one or more inputs. The installed viewer can run diagnostics without a separate installation. On macOS, run the diagnostic on the open file.

The default report checks the first display image and a 256-pixel thumbnail independently. Report 3 adds structural codec information, known profiles and compression, fixed failure categories, elapsed microseconds and peak process memory in KiB. Unsupported fields remain unknown. The peak includes previous work in that process. Output excludes names, paths, arbitrary embedded strings, metadata values and image bytes.

The optional extended pass visits pages exposed by supported document readers and TIFF, or one playback cycle for supported animations. It reports partial results, cancellation or a limit separately. Checks stop at 10,000 units or a cumulative pixel budget of 2³⁴ pixels. A first-frame success alone cannot demonstrate a complete animation.

## Camera checks

The [public mobile sample list](STAGE_36_PHONES.json) gives 27 distinct SHA-256 fingerprints, URLs, byte counts and first-image and thumbnail results. It includes iPhone 13 Pro Max and 15 Pro, Galaxy S23 Ultra, Samsung One UI, Xiaomi, Pixel 6 Pro and 8a, and Ultra HDR examples. All 27 produced images and 256-pixel thumbnails. Twenty-four opened directly. Two 16,320 × 12,240 JPEGs and a rotated 200 MP HEIC opened with 50 MP overviews. These are selected examples. They do not cover every camera mode or prove that every manufacturer supplies each container. The public AVIF corpus is separate.

* Photography Blog Galaxy S23 Ultra samples 34 and 61 failed with a scan-parameter error before the restart fix. For each, six 1,027 × 513 rectangles matched the corresponding bytes of a full decode with a test-only higher allocation allowance. The application retains its original memory limits.
* For the 200 MP HEIC, the display coordinates are 12,240 × 16,320. The overlap between two independent region sizes matched at all four positions tested, including a tile boundary and the bottom-right corner. To repeat, verify the 200MP.heic hash in the sample list and pass the file to `stage36_tests`. On two smaller camera HEICs, eight additional regions matched full decoded pixels.
* Across 626 distinct .jpg and .jpeg samples, 530 complete eligible JPEGs yielded 3,180 byte-identical detail rectangles against full-image decoding. Ninety used other paths. The signature dispatcher opened five PNGs with a JPEG suffix and generated thumbnails. The final file, a header-only Ultra HDR test input, ended at the start of the main scan and was rejected.
* Four private HEICs matched a primary-grid reference and all 20 thumbnail checks at 96, 128, 256, 512 and 1,024 pixels. Two in-memory variants had the last mdat size changed to zero. At 96, 128 and 256 pixels, bytes read fell from 1,965,538 to 58,776 and from 1,577,101 to 61,957. The six results matched 1.3.0 byte for byte. These are stream byte counts, not elapsed time. No private sample, path or metadata was published.

## Performance summary

CPV-2 Standard with automatic scheduling and SIMD, in points. Higher is better. Each pair compares 1.3.0 with 1.3.1 on the same host. The table uses the arithmetic mean of every completed automatic run per version in this qualification. For Apple silicon it includes both test orders. The tables below show the two orders separately. Hosted CPUs are shared. Treat small changes and differences between test orders with caution.

| Platform | Runs per version | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2 | 10,761.6 → 10,909.5 (+1.4%) | 14,519.0 → 14,604.5 (+0.6%) | 47,359.8 → 46,626.1 (-1.5%) | 12,859.3 → 12,988.0 (+1.0%) |
| Windows ARM64 | 2 | 14,765.7 → 14,796.0 (+0.2%) | 17,900.2 → 17,920.1 (+0.1%) | 77,317.3 → 78,851.0 (+2.0%) | 17,762.5 → 17,829.1 (+0.4%) |
| macOS Apple silicon (arm64) | 4 | 17,308.6 → 17,394.6 (+0.5%) | 23,312.9 → 22,606.2 (-3.0%) | 72,210.8 → 77,137.8 (+6.8%) | 20,559.6 → 20,667.2 (+0.5%) |

### Reading the results

* Windows x64 showed a 1.0% increase in Overall and 0.6% in thumbnails. Its animation score decreased by 1.5%. On Windows ARM64 the corresponding changes were +0.4%, +0.1% and +2.0%. In the separate PNG thumbnail test Windows ARM64 went from 61.21 to 57.49 ms. The Windows x64 PNG result moved from 59.76 to 59.94 ms.
* The Apple M1 virtual runner gave opposite results when the order was reversed. Overall changed by +12.8% and −8.2%. Across both orders the mean rose by 0.5%. The CPV-2 thumbnail score decreased by 3.0%. These results do not demonstrate a general speedup.
* On the same Mac, 50 warm-file thumbnail cases took 1.9% less time on the geometric mean of the case ratios across both orders. The 256 px subset took 0.3% more time. The 15 warm-file photo cases took 5.5% more time. Larger increases included 4 MP AVIF (187.5 → 243.4 ms) and 24 MP lossless JPEG XL (504.1 → 582.6 ms). Individual runs varied. Each case uses the mean of four process medians per version before computing the ratios.
* All 50 macOS thumbnail combinations matched byte for byte in both orders. Automatic and scalar CPV-2 runs checked the same fixed fingerprints. Quick Look and Explorer cache behaviour on end-user systems can differ from direct decoder calls.
* An additional Linux AMD64 run of the five targeted cases recorded 63.46 → 56.50 ms for PNG thumbnails and 214.11 → 199.20 ms for HEIC thumbnails. GIF, animated WebP and APNG were 6.58 → 3.10, 41.86 → 47.52 and 36.57 → 38.85 ms respectively. Fingerprints matched in all four processes. These supplementary timings do not enter the three platform scores.

## Release qualification

[Development revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/d33765bd61a7f9b3beffdd2ed9da589559a5089ec0133ba4593eaa8fc2052e5f) · [Native tests and comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51904248604) · [Independent Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51904248585)

The installer targets are Windows x64, Windows ARM64 and Apple silicon. Linux runs the portable regression suite on both CPU architectures. The last two columns show one synthetic 16,000 × 12,500 grayscale JPEG and a 1,027 × 513 corner region, timed separately in milliseconds. They measure a generated fixture in a test process, without disk I/O or window presentation.

| Platform | CTest passed | Failed | Skipped | Overview ms | Region ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 186 | 0 | 0 | 868.16 | 3.08 |
| Windows ARM64 | 186 | 0 | 0 | 1280.36 | 2.01 |
| macOS Apple silicon (arm64) | 182 | 0 | 0 | 609.93 | 1.84 |
| Linux AMD64 | 180 | 0 | 0 | 699.17 | 1.88 |
| Linux ARM64 | 180 | 0 | 0 | 850.40 | 1.75 |

The Windows checks exercise install and cleanup, update selection, viewer and diagnostic windows, report export, Explorer components and the benchmark UI. The Apple run checks the AppKit bundle, Quick Look extension, native architecture and package contents. The three platform source builds exclude development fixtures. The release gate checks the tag's production files, the architecture and embedded Windows payloads, and the six uploaded digests. The macOS app carries an ad hoc signature. The package is unsigned and has no Apple notarisation. The Windows installers are unsigned. Hosted checks cannot cover every physical monitor, local policy or shell cache.

### Compatibility replay

The [compatibility corpus](../tests/compatibility_corpus.jsonl) covered 2,736 entries (2,736 distinct SHA-256 digests, 35.71 GB). All expected classifications matched. Both display and thumbnail succeeded for 2,718 entries. These include 25 partial images, 5 base results and 2 posters. The animation pass checked 12,123 frame records. These are compatibility outcomes. Pixel equivalence was tested separately.

The 18 remaining rejections are unchanged from 1.3.0. Five HEICs hit a container range, box size, item information, location or HEVC coefficient check. Nine JPEG XL files hit directory, prefix, split, brand, reference or size limits. Three GIFs and one APNG were rejected by their stream parsers. Some are negative fixtures. This is not an estimate of the share of valid photos that fail in everyday use.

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

A separate thumbnail test passed 49,868 checks. The portable media test verified all 28 pinned display, animation and thumbnail outputs. Eight automatic versus scalar JPEG comparisons were byte-exact.

The local compatibility probes used the decoder revision at [eac7c7a](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/eac7c7aba7327bb9212f4d00553399c6fddf559cdc01043e95aa3c592bc5ddb6). The subsequent HEIF zoom change adds visible-area handling in the viewer, with an interface rename for the JPEG backing. The release revision was used for native CTest, camera-grid zoom, the three application builds and performance comparisons.

## CPV-2 first order on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.3.0 ports tree at [7b917e1](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/7b917e1dac2407507aa457e3355ac002b951bf0db004e3090925c442ec580efa). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.3.0, 1.3.1, 1.3.1, 1.3.0. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.3.1 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 10761.61 → 10909.49 (+1.4%) | 14518.98 → 14604.52 (+0.6%) | 47359.76 → 46626.07 (-1.5%) | 12859.28 → 12987.96 (+1.0%) |
| Windows ARM64 | 14765.67 → 14796.04 (+0.2%) | 17900.19 → 17920.10 (+0.1%) | 77317.32 → 78850.95 (+2.0%) | 17762.52 → 17829.15 (+0.4%) |
| macOS Apple silicon (arm64) | 14193.86 → 15725.01 (+10.8%) | 19588.44 → 22704.75 (+15.9%) | 64286.42 → 82842.86 (+28.9%) | 17045.36 → 19224.65 (+12.8%) |

## Variation within the first order

CPV-2 scores are points. Each cell below is the population standard deviation divided by the mean of the two runs for that version. Two runs provide a check on variability, without establishing statistical significance. Signed changes in the throughput table include slower cases.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 1.59% → 0.51% | 0.38% → 0.13% | 1.48% → 2.16% | 1.16% → 0.18% |
| Windows ARM64 | 0.36% → 0.12% | 0.98% → 0.06% | 1.80% → 0.56% | 0.01% → 0.16% |
| macOS Apple silicon (arm64) | 4.62% → 4.24% | 2.07% → 9.41% | 1.81% → 13.06% | 3.72% → 1.13% |

## Targeted decoder timings

Times in milliseconds, 1.3.0 → 1.3.1. Lower times are better. The [targeted run](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/d33765bd61a7f9b3beffdd2ed9da589559a5089ec0133ba4593eaa8fc2052e5f/tests/stage33_focus.cpp) used unchanged CPV-2 inputs in memory. PNG and 8-bit HEIC use 12 MP sources. Each animation has 12 frames at 800 × 600 for GIF and 1,920 × 1,080 for WebP and APNG. Each entry is the average of two nine-sample medians in baseline, candidate, candidate, baseline order. Each process warmed the decoder first and compared the pixel fingerprint of every measured result with its warm-up. The four fingerprints also had to match between processes for each case on each platform. Image generation, verification and display are outside the timed intervals. The animation tests time decoding and compositing. They exclude playback delays.

| Platform | PNG 256 px | HEIC 256 px | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 59.76 → 59.94 (+0.3%) | 258.82 → 259.69 (+0.3%) | 5.10 → 5.04 (-1.2%) | 60.74 → 60.36 (-0.6%) | 45.55 → 45.50 (-0.1%) |
| Windows ARM64 | 61.21 → 57.49 (-6.1%) | 280.54 → 280.79 (+0.1%) | 3.20 → 3.18 (-0.5%) | 34.23 → 34.02 (-0.6%) | 25.94 → 25.81 (-0.5%) |
| macOS arm64 | 51.52 → 51.55 (+0.0%) | 177.01 → 176.17 (-0.5%) | 2.38 → 2.68 (+12.5%) | 28.95 → 28.90 (-0.2%) | 39.59 → 28.29 (-28.5%) |

## Large streaming thumbnails

Elapsed time in milliseconds for a single native 256-pixel thumbnail of generated 24-bit BMP data, 1.3.0 → 1.3.1. The reader generated constant scanlines in memory. These tests exercise the complete reduction, check every output byte and enforce a 512 KiB limit per read. They exclude physical disk latency. The single timing pair is indicative only.

| Platform | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 56.15 → 58.16 (+3.6%) | 78.03 → 76.46 (-2.0%) | 130.71 → 135.40 (+3.6%) | 258.08 → 266.96 (+3.4%) |
| Windows ARM64 | 63.92 → 65.73 (+2.8%) | 79.09 → 80.68 (+2.0%) | 114.43 → 114.16 (-0.2%) | 228.05 → 227.93 (-0.0%) |
| macOS arm64 | 34.28 → 31.21 (-8.9%) | 43.31 → 39.30 (-9.3%) | 91.91 → 69.98 (-23.9%) | 160.45 → 132.33 (-17.5%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.3.0 → 1.3.1 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 77.44 → 69.53 | 68.52 → 68.93 | 76.50 → 76.64 |
| Windows ARM64 | 68.05 → 59.09 | 55.57 → 54.92 | 73.17 → 58.32 |
| macOS arm64 | 732.70 → 464.32 | 363.46 → 258.96 | 415.93 → 318.17 |

The native 1.3.1 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.91 | 7.91 | 1059.58 |
| Windows ARM64 | 9.38 | 9.42 | 9.42 | 617.814 |
| macOS arm64 | 9.95 | 10.03 | 10.61 | 540.474 |

## Binary sizes

KiB, 1.3.0 → 1.3.1. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6658.5 → 6740.5 | 4595.0 → 4599.5 | 12726.0 → 12812.5 | 458.5 → 458.5 |
| Windows ARM64 | 6215.0 → 6295.5 | 4165.0 → 4169.0 | 11838.0 → 11922.5 | 458.0 → 458.0 |
| macOS arm64 | 5540.0 → 5561.8 | 4969.7 → 4987.9 | 5473.2 → 5493.8 | — |

## Animation and thumbnail rendering

Times in microseconds, 1.3.0 → 1.3.1. Lower is better. Both versions ran the same [timing code](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/d33765bd61a7f9b3beffdd2ed9da589559a5089ec0133ba4593eaa8fc2052e5f/tests/stage28_render.cpp) on the same host in old, new, new, old order. Each entry averages two process medians after a warm-up. Every displayed pixel contributed to the verification hash outside the timed intervals. Sequence fingerprints agreed across the four runs on each system. These tests exclude file I/O, entropy decoding, display uploads, scheduling and monitor refresh.

### Changing frames

Each process advanced 32 frames and recorded the last 31 execution times. APNG used three different 1280 × 720 full-size SOURCE frames with PREVIOUS disposal and loop resets. The Lottie solid layer changed position on a 512 × 512 canvas. SVG translated 16 quadratic paths on the same canvas size. Direct APNG presentation reuses the existing pixel buffers. Sub-microsecond results primarily reflect control flow and timer resolution. Where the measured time rounded to zero the percentage is omitted.

| Platform | APNG playback | Lottie motion | SVG motion |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.100 → 0.100 (+0.00%) | 605.050 → 595.750 (-1.54%) | 1148.300 → 1135.650 (-1.10%) |
| Windows ARM64 | 0.100 → 0.100 (+0.00%) | 225.400 → 224.350 (-0.47%) | 775.550 → 771.050 (-0.58%) |
| macOS Apple silicon (arm64) | 0.187 → 0.104 (-44.12%) | 125.333 → 118.084 (-5.78%) | 470.541 → 453.062 (-3.71%) |

### Canvas, holds and thumbnails

The six historical cases use nine measured samples per process. The APNG canvas test copies into an independent canvas, even when the source is full-size. GIF uses an opaque palette frame. WebP overlays a mixed-alpha patch on a base frame. Lottie and SVG advance the clock through fixed positions. These hold times illustrate avoided work and do not predict continuous motion. The SVG thumbnail case parses and renders a fresh 128-pixel image.

| Platform | GIF | APNG canvas | WebP | Lottie hold | SVG hold | SVG thumbnail |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 221.450 → 224.600 (+1.42%) | 227.200 → 218.000 (-4.05%) | 512.100 → 539.950 (+5.44%) | 0.100 → 0.150 (+50.00%) | 0.100 → 0.050 (-50.00%) | 193.950 → 196.900 (+1.52%) |
| Windows ARM64 | 333.450 → 333.300 (-0.04%) | 125.850 → 114.350 (-9.14%) | 447.800 → 429.300 (-4.13%) | 0.100 → 0.150 (+50.00%) | 0.000 → 0.100 (timer limit) | 222.600 → 222.450 (-0.07%) |
| macOS Apple silicon (arm64) | 309.375 → 321.021 (+3.76%) | 81.166 → 79.312 (-2.28%) | 258.541 → 261.875 (+1.29%) | 0.104 → 0.083 (-20.19%) | 0.062 → 0.042 (-33.60%) | 93.084 → 92.041 (-1.12%) |

### Opaque thumbnail reduction

The 12 MP cases reduce 4,000 × 3,000 rows to 256 × 192 using the shell area filter. The timing includes accumulator setup and filtering of padded BGR and BGRX rows. It excludes decoding and IO. Lower times in microseconds are better.

| Platform | BGR | BGRX |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 5970.150 → 5593.400 (-6.31%) | 5982.250 → 5953.650 (-0.48%) |
| Windows ARM64 | 4228.100 → 4228.050 (-0.00%) | 4210.950 → 4295.000 (+2.00%) |
| macOS Apple silicon (arm64) | 2529.333 → 1971.188 (-22.07%) | 2429.291 → 2087.229 (-14.08%) |

## Apple silicon GIF display preparation

The native 12-frame, 800 × 600 GIF in CPV-2 was decoded before timing. Each process measured sixteen loops after a warm-up and retained all twelve original images for the lifetime check. The timer includes advancement and creation of the Core Graphics image for each frame. It excludes entropy decoding, drawing to a window, delays and the pixel check. The final column gives the ratio of mean loop medians. All times are milliseconds for a complete loop.

| Order | 1.3.0 | 1.3.1 | Time change |
| --- | ---: | ---: | ---: |
| 1.3.0 first | 1.4025 | 1.4307 | +2.0% |
| 1.3.1 first | 1.4361 | 1.4171 | -1.3% |
| Both orders | 1.4193 | 1.4239 | +0.3% |

## Per-case results


### Windows x64 (AMD64)

[Actions run 51904248604](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51904248604) · INTEL(R) XEON(R) PLATINUM 8573C · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 12709.8, 13010.9, 12965.0, 13008.7.
Peak working set in MiB for the entire benchmark in that order was 584.4, 584.0, 583.5, 584.1. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.0 | Median 1.3.1 | Time change | p95 1.3.0 | p95 1.3.1 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 67.47 | 67.69 | +0.3% | 76.66 | 70.30 |
| JPEG 24 MP progressive | 249.68 | 251.91 | +0.9% | 253.59 | 258.79 |
| JPEG 48 MP baseline | 192.15 | 197.02 | +2.5% | 202.02 | 209.95 |
| PNG 4 MP RGB | 15.76 | 14.53 | -7.8% | 19.15 | 15.36 |
| PNG 12 MP RGBA | 80.57 | 80.61 | +0.1% | 83.67 | 83.77 |
| WebP 4 MP lossless | 9.61 | 9.65 | +0.4% | 10.15 | 10.23 |
| WebP 12 MP lossy | 275.36 | 276.97 | +0.6% | 287.24 | 285.21 |
| HEIC 12 MP 8-bit | 248.44 | 247.78 | -0.3% | 257.87 | 252.00 |
| HEIC 48 MP 10-bit | 1088.16 | 1109.89 | +2.0% | 1092.71 | 1120.19 |
| AVIF 4 MP 8-bit | 334.34 | 297.96 | -10.9% | 342.70 | 316.64 |
| AVIF 12 MP 10-bit | 1230.62 | 1114.65 | -9.4% | 1240.41 | 1148.77 |
| JPEG XL 12 MP lossy | 237.50 | 239.55 | +0.9% | 242.93 | 246.44 |
| JPEG XL 24 MP lossless | 721.31 | 722.51 | +0.2% | 723.82 | 727.18 |
| BMP 12 MP | 16.85 | 17.15 | +1.8% | 17.42 | 17.87 |
| BMP 48 MP | 66.91 | 67.19 | +0.4% | 69.91 | 69.40 |
| JPEG 256 px | 20.24 | 19.95 | -1.5% | 21.24 | 20.50 |
| PNG 256 px | 58.75 | 56.39 | -4.0% | 59.41 | 57.99 |
| WebP 256 px | 284.95 | 284.60 | -0.1% | 305.53 | 293.39 |
| HEIC 256 px | 250.55 | 261.82 | +4.5% | 258.61 | 268.03 |
| AVIF 256 px | 297.06 | 304.03 | +2.3% | 305.43 | 311.33 |
| JPEG XL 256 px | 239.01 | 238.05 | -0.4% | 245.08 | 244.76 |
| GIF 256 px | 1.86 | 1.86 | -0.2% | 1.89 | 1.92 |
| Animated WebP 256 px | 17.63 | 17.76 | +0.7% | 18.19 | 17.96 |
| APNG 256 px | 10.98 | 10.45 | -4.9% | 11.85 | 10.88 |
| BMP 256 px | 11.08 | 10.85 | -2.1% | 11.54 | 11.15 |
| GIF 800 x 600 | 4.54 | 4.65 | +2.6% | 4.97 | 4.95 |
| Animated WebP 1080p | 57.73 | 59.96 | +3.9% | 61.17 | 63.12 |
| APNG 1080p | 43.87 | 43.21 | -1.5% | 45.41 | 44.44 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 58.1603 ms
200 MP, 600004112 bytes, peak read 480000, 256px 76.4559 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 266.957 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 135.396 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51904248604](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51904248604) · Cobalt 100 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 17760.5, 17800.4, 17857.9, 17764.5.
Peak working set in MiB for the entire benchmark in that order was 592.7, 591.2, 589.3, 588.0. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.0 | Median 1.3.1 | Time change | p95 1.3.0 | p95 1.3.1 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 67.12 | 67.56 | +0.7% | 67.91 | 68.04 |
| JPEG 24 MP progressive | 165.53 | 165.32 | -0.1% | 168.44 | 166.37 |
| JPEG 48 MP baseline | 134.29 | 135.07 | +0.6% | 136.31 | 135.95 |
| PNG 4 MP RGB | 9.01 | 9.11 | +1.1% | 9.10 | 9.29 |
| PNG 12 MP RGBA | 61.30 | 60.42 | -1.4% | 62.43 | 61.05 |
| WebP 4 MP lossless | 6.62 | 6.47 | -2.3% | 6.69 | 6.73 |
| WebP 12 MP lossy | 217.44 | 217.07 | -0.2% | 223.29 | 217.66 |
| HEIC 12 MP 8-bit | 256.98 | 258.25 | +0.5% | 258.14 | 260.11 |
| HEIC 48 MP 10-bit | 959.10 | 966.19 | +0.7% | 961.88 | 971.05 |
| AVIF 4 MP 8-bit | 257.80 | 257.97 | +0.1% | 258.46 | 259.47 |
| AVIF 12 MP 10-bit | 874.18 | 873.32 | -0.1% | 887.09 | 874.89 |
| JPEG XL 12 MP lossy | 172.17 | 172.11 | -0.0% | 172.96 | 172.63 |
| JPEG XL 24 MP lossless | 445.18 | 445.81 | +0.1% | 454.44 | 446.92 |
| BMP 12 MP | 6.26 | 5.62 | -10.2% | 6.87 | 6.57 |
| BMP 48 MP | 22.38 | 23.07 | +3.1% | 24.01 | 23.52 |
| JPEG 256 px | 20.94 | 21.31 | +1.8% | 21.06 | 21.45 |
| PNG 256 px | 60.32 | 56.97 | -5.5% | 60.48 | 57.24 |
| WebP 256 px | 221.97 | 221.32 | -0.3% | 222.78 | 223.08 |
| HEIC 256 px | 280.55 | 280.83 | +0.1% | 281.40 | 282.01 |
| AVIF 256 px | 262.33 | 262.49 | +0.1% | 262.89 | 262.95 |
| JPEG XL 256 px | 175.99 | 176.33 | +0.2% | 176.92 | 179.67 |
| GIF 256 px | 1.07 | 1.06 | -0.4% | 1.12 | 1.11 |
| Animated WebP 256 px | 12.59 | 12.64 | +0.4% | 12.69 | 13.09 |
| APNG 256 px | 7.30 | 7.25 | -0.7% | 7.51 | 7.36 |
| BMP 256 px | 8.36 | 8.62 | +3.1% | 8.50 | 8.73 |
| GIF 800 x 600 | 3.00 | 2.84 | -5.3% | 3.10 | 2.94 |
| Animated WebP 1080p | 34.11 | 34.23 | +0.3% | 34.31 | 34.48 |
| APNG 1080p | 25.82 | 25.57 | -0.9% | 26.12 | 25.81 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 65.7289 ms
200 MP, 600004112 bytes, peak read 480000, 256px 80.6764 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 227.932 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 114.161 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51904248604](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51904248604) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 17679.5, 19442.5, 19006.8, 16411.2.
Peak working set in MiB for the entire benchmark in that order was 1015.8, 1108.9, 1137.0, 1126.3. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.0 | Median 1.3.1 | Time change | p95 1.3.0 | p95 1.3.1 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 81.63 | 60.09 | -26.4% | 100.40 | 68.94 |
| JPEG 24 MP progressive | 218.19 | 165.76 | -24.0% | 282.90 | 177.40 |
| JPEG 48 MP baseline | 148.87 | 132.68 | -10.9% | 173.20 | 147.47 |
| PNG 4 MP RGB | 7.84 | 7.59 | -3.1% | 9.78 | 13.23 |
| PNG 12 MP RGBA | 83.21 | 78.86 | -5.2% | 95.31 | 88.99 |
| WebP 4 MP lossless | 6.17 | 6.20 | +0.4% | 7.14 | 7.07 |
| WebP 12 MP lossy | 141.12 | 122.60 | -13.1% | 155.09 | 154.94 |
| HEIC 12 MP 8-bit | 229.92 | 223.78 | -2.7% | 259.49 | 277.48 |
| HEIC 48 MP 10-bit | 905.71 | 836.94 | -7.6% | 1009.34 | 910.17 |
| AVIF 4 MP 8-bit | 264.73 | 253.42 | -4.3% | 287.55 | 290.74 |
| AVIF 12 MP 10-bit | 914.59 | 832.28 | -9.0% | 969.07 | 910.95 |
| JPEG XL 12 MP lossy | 167.44 | 144.15 | -13.9% | 185.35 | 166.99 |
| JPEG XL 24 MP lossless | 588.64 | 531.64 | -9.7% | 640.36 | 577.81 |
| BMP 12 MP | 7.79 | 7.53 | -3.3% | 9.00 | 8.30 |
| BMP 48 MP | 29.18 | 30.75 | +5.4% | 68.14 | 64.67 |
| JPEG 256 px | 24.88 | 19.79 | -20.5% | 28.77 | 29.37 |
| PNG 256 px | 72.89 | 59.22 | -18.7% | 77.34 | 68.84 |
| WebP 256 px | 152.40 | 131.31 | -13.8% | 175.04 | 142.59 |
| HEIC 256 px | 239.99 | 195.19 | -18.7% | 266.94 | 203.07 |
| AVIF 256 px | 253.15 | 210.78 | -16.7% | 282.53 | 235.48 |
| JPEG XL 256 px | 158.84 | 140.07 | -11.8% | 169.65 | 165.45 |
| GIF 256 px | 1.11 | 1.49 | +33.7% | 1.31 | 1.70 |
| Animated WebP 256 px | 10.91 | 8.89 | -18.5% | 13.03 | 10.04 |
| APNG 256 px | 8.69 | 7.00 | -19.4% | 9.52 | 8.50 |
| BMP 256 px | 4.52 | 3.76 | -16.8% | 7.30 | 5.11 |
| GIF 800 x 600 | 3.74 | 2.85 | -23.9% | 4.40 | 3.68 |
| Animated WebP 1080p | 33.12 | 27.58 | -16.7% | 37.13 | 33.42 |
| APNG 1080p | 38.12 | 28.82 | -24.4% | 40.13 | 30.98 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 31.2113 ms
200 MP, 600004112 bytes, peak read 480000, 256px 39.297 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 132.333 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 69.9823 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The [same Apple silicon runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51904248604) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.3.1, 1.3.0, 1.3.0, 1.3.1 order were 22945.0, 24508.7, 23638.8, 21274.6. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 20423.39 → 19064.17 (-6.7%) | 27037.33 → 22507.67 (-16.8%) | 80135.18 → 71432.82 (-10.9%) | 24073.77 → 22109.80 (-8.2%) |

| Case | Median 1.3.0 | Median 1.3.1 | Time change | p95 1.3.0 | p95 1.3.1 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 43.47 | 49.35 | +13.5% | 48.19 | 58.61 |
| JPEG 24 MP progressive | 134.82 | 146.25 | +8.5% | 145.64 | 171.34 |
| JPEG 48 MP baseline | 102.49 | 109.13 | +6.5% | 136.70 | 135.69 |
| PNG 4 MP RGB | 6.28 | 7.28 | +16.0% | 6.75 | 8.12 |
| PNG 12 MP RGBA | 60.34 | 66.18 | +9.7% | 64.19 | 73.52 |
| WebP 4 MP lossless | 3.91 | 4.13 | +5.7% | 4.05 | 4.46 |
| WebP 12 MP lossy | 101.16 | 103.89 | +2.7% | 104.15 | 110.79 |
| HEIC 12 MP 8-bit | 171.21 | 197.04 | +15.1% | 183.84 | 228.06 |
| HEIC 48 MP 10-bit | 645.63 | 695.38 | +7.7% | 669.88 | 727.43 |
| AVIF 4 MP 8-bit | 175.21 | 175.29 | +0.0% | 186.34 | 182.10 |
| AVIF 12 MP 10-bit | 611.68 | 646.54 | +5.7% | 672.04 | 705.21 |
| JPEG XL 12 MP lossy | 121.17 | 113.58 | -6.3% | 149.92 | 132.78 |
| JPEG XL 24 MP lossless | 459.25 | 474.63 | +3.3% | 493.01 | 608.69 |
| BMP 12 MP | 5.93 | 5.41 | -8.8% | 7.68 | 6.63 |
| BMP 48 MP | 24.77 | 23.49 | -5.2% | 43.68 | 36.02 |
| JPEG 256 px | 16.58 | 17.88 | +7.8% | 16.96 | 19.25 |
| PNG 256 px | 50.08 | 53.38 | +6.6% | 51.03 | 55.43 |
| WebP 256 px | 104.26 | 108.36 | +3.9% | 106.46 | 120.14 |
| HEIC 256 px | 175.73 | 164.68 | -6.3% | 210.55 | 205.03 |
| AVIF 256 px | 179.56 | 186.43 | +3.8% | 187.01 | 210.90 |
| JPEG XL 256 px | 115.18 | 142.12 | +23.4% | 121.99 | 204.33 |
| GIF 256 px | 0.74 | 1.85 | +151.8% | 1.18 | 2.04 |
| Animated WebP 256 px | 7.49 | 8.96 | +19.5% | 8.77 | 10.31 |
| APNG 256 px | 7.33 | 9.22 | +25.9% | 8.95 | 10.35 |
| BMP 256 px | 4.01 | 5.65 | +41.1% | 5.54 | 7.34 |
| GIF 800 x 600 | 2.76 | 3.14 | +13.8% | 2.96 | 3.46 |
| Animated WebP 1080p | 28.15 | 32.66 | +16.0% | 32.82 | 38.43 |
| APNG 1080p | 30.67 | 33.42 | +9.0% | 34.06 | 37.74 |

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51904248604) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.0, 1.3.1, 1.3.1, 1.3.0 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.0 sum (ms) | 1.3.1 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 2624.21 | 2775.34 | +3.7% |
| 96 px | 10 | 668.06 | 656.27 | -3.8% |
| 128 px | 10 | 663.17 | 668.03 | -6.0% |
| 256 px | 10 | 667.60 | 684.81 | -0.6% |
| 512 px | 10 | 698.65 | 709.86 | -3.6% |
| 1024 px | 10 | 740.92 | 757.03 | -1.0% |
| All thumbnails | 50 | 3438.41 | 3475.99 | -3.0% |

Maximum individual process peak RSS in execution order (MiB) was 384.6, 384.8, 384.2, 383.5. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.0 → 1.3.1 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 51.17 → 46.87 | 19.10 → 18.31 | 18.72 → 17.08 | 18.89 → 16.63 | 33.93 → 27.57 | 52.85 → 48.82 |
| JPEG 24 MP progressive | 173.08 → 175.85 | — | — | — | — | — |
| JPEG 48 MP baseline | 102.44 → 115.49 | — | — | — | — | — |
| PNG 4 MP RGB | 5.20 → 5.40 | — | — | — | — | — |
| PNG 12 MP RGBA | 50.38 → 52.09 | 53.87 → 47.03 | 52.97 → 49.08 | 52.33 → 49.55 | 59.10 → 54.00 | 64.57 → 65.52 |
| WebP 4 MP lossless | 4.62 → 4.58 | — | — | — | — | — |
| WebP 12 MP lossy | 105.97 → 108.27 | 110.64 → 113.20 | 107.38 → 108.89 | 110.20 → 125.90 | 110.69 → 117.55 | 115.15 → 114.53 |
| HEIC 12 MP 8-bit | 159.60 → 179.35 | 174.16 → 171.38 | 173.93 → 177.20 | 174.96 → 186.24 | 178.97 → 178.93 | 177.19 → 185.76 |
| HEIC 48 MP 10-bit | 631.99 → 616.56 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 175.69 → 172.85 | 181.57 → 180.64 | 180.88 → 185.78 | 183.36 → 176.85 | 181.58 → 196.65 | 178.95 → 184.37 |
| AVIF 12 MP 10-bit | 583.37 → 581.36 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 103.76 → 109.62 | 104.68 → 104.30 | 106.49 → 109.45 | 104.43 → 107.79 | 107.97 → 108.61 | 110.28 → 117.84 |
| JPEG XL 24 MP lossless | 411.61 → 540.46 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.53 → 0.70 | 0.74 → 0.60 | 0.81 → 0.97 | 1.46 → 1.11 | 0.37 → 0.38 |
| Animated WebP 1080p | — | 8.18 → 9.08 | 9.06 → 8.39 | 8.92 → 8.33 | 9.85 → 10.06 | 12.76 → 12.16 |
| APNG 1080p | — | 7.88 → 6.93 | 7.13 → 6.70 | 6.78 → 6.60 | 9.11 → 9.21 | 11.87 → 9.26 |
| BMP 12 MP | 13.94 → 13.76 | 7.44 → 4.70 | 5.89 → 4.85 | 6.92 → 5.94 | 5.99 → 6.18 | 16.93 → 18.39 |
| BMP 48 MP | 51.40 → 52.84 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51904248604) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.1, 1.3.0, 1.3.0, 1.3.1 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.0 sum (ms) | 1.3.1 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 3023.44 | 3233.00 | +6.7% |
| 96 px | 10 | 705.81 | 722.49 | +1.7% |
| 128 px | 10 | 699.83 | 721.81 | +1.5% |
| 256 px | 10 | 713.11 | 723.11 | +1.2% |
| 512 px | 10 | 728.90 | 766.04 | +2.4% |
| 1024 px | 10 | 932.05 | 788.94 | -8.4% |
| All thumbnails | 50 | 3779.71 | 3722.38 | -0.4% |

Maximum individual process peak RSS in execution order (MiB) was 386.4, 384.5, 383.6, 384.1. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.0 → 1.3.1 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 58.43 → 61.51 | 19.58 → 19.06 | 20.67 → 16.76 | 20.47 → 18.80 | 32.47 → 31.70 | 55.42 → 50.95 |
| JPEG 24 MP progressive | 159.59 → 174.04 | — | — | — | — | — |
| JPEG 48 MP baseline | 95.49 → 102.22 | — | — | — | — | — |
| PNG 4 MP RGB | 5.59 → 6.67 | — | — | — | — | — |
| PNG 12 MP RGBA | 50.09 → 52.35 | 48.38 → 47.61 | 48.46 → 47.49 | 50.65 → 50.14 | 52.78 → 52.10 | 61.42 → 65.15 |
| WebP 4 MP lossless | 4.05 → 4.11 | — | — | — | — | — |
| WebP 12 MP lossy | 109.15 → 104.48 | 105.02 → 110.66 | 105.58 → 111.74 | 108.27 → 118.19 | 110.77 → 110.97 | 122.10 → 114.16 |
| HEIC 12 MP 8-bit | 168.52 → 167.29 | 170.71 → 184.49 | 168.59 → 185.30 | 178.19 → 174.60 | 170.36 → 203.32 | 174.01 → 195.47 |
| HEIC 48 MP 10-bit | 718.12 → 797.75 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 199.21 → 313.90 | 220.17 → 213.12 | 213.27 → 217.31 | 215.70 → 215.31 | 216.37 → 218.46 | 344.79 → 207.12 |
| AVIF 12 MP 10-bit | 684.32 → 641.58 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 111.10 → 119.68 | 119.72 → 125.49 | 121.12 → 120.56 | 116.55 → 123.21 | 119.33 → 122.33 | 138.19 → 118.05 |
| JPEG XL 24 MP lossless | 596.67 → 624.67 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.88 → 0.93 | 0.73 → 0.83 | 1.18 → 1.38 | 1.74 → 1.72 | 0.63 → 0.43 |
| Animated WebP 1080p | — | 9.34 → 8.64 | 9.24 → 9.30 | 9.31 → 8.81 | 10.06 → 10.01 | 13.33 → 13.75 |
| APNG 1080p | — | 6.80 → 6.44 | 7.02 → 6.31 | 7.21 → 6.58 | 9.16 → 8.95 | 9.67 → 9.31 |
| BMP 12 MP | 13.04 → 12.66 | 5.22 → 6.06 | 5.16 → 6.20 | 5.59 → 6.08 | 5.86 → 6.48 | 12.49 → 14.55 |
| BMP 48 MP | 50.05 → 50.07 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.3.1) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51906772093)

The 1.3.0 update parser selected the correct installer URL, SHA-256 and byte count from the public release JSON for both Windows architectures. With 1.3.1 as its current version it offered no further update. The archived [qualification](../history/workflows/stage36-131.yml), [source build](../history/workflows/stage36-source.yml) and [publication](../history/workflows/publish-131.yml) workflows document the process.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.3.1-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.1/ClassicPhotoViewer-1.3.1-macOS-Apple-silicon-arm64-source.zip) | 1,493,653 | `e76274ed9cec71e12a135e909ea3a826f1966fb821b03de0ef64bfdf28b5318c` |
| [ClassicPhotoViewer-1.3.1-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.1/ClassicPhotoViewer-1.3.1-macOS-Apple-silicon-arm64.pkg) | 5,625,686 | `355873eaa4092ce4093db9da4025e48d8377dd6908d1f7da27e4bed2011c778f` |
| [ClassicPhotoViewer-1.3.1-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.1/ClassicPhotoViewer-1.3.1-Windows-ARM64-source.zip) | 1,650,556 | `b03d7e098ddc9ff73bd90d18f4fb3f77f9147fb5e2bafc71d982561091b594db` |
| [ClassicPhotoViewer-1.3.1-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.1/ClassicPhotoViewer-1.3.1-Windows-x64-AMD64-source.zip) | 1,655,341 | `ea6eb348fb69286d5a3ee5a2952227ea7d273506bf09de88cf63f388588c693c` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.1/ClassicPhotoViewerSetup-arm64.exe) | 12,208,640 | `675d8551c15032cd438b08a313e01732ec09e25b2d1ff45bed22c66fbb0fbccc` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.1/ClassicPhotoViewerSetup.exe) | 13,120,000 | `6194f2dd68a3a79837848f04bb60b6f119180226dfcb83dab86c1a9c661cf681` |
