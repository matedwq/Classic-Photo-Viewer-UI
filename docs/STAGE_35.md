# Stage 35 · Classic Photo Viewer UI 1.3.0

This [stage](ROADMAP_AFTER_1.0.0.md) covers 1.2.8–1.3.0 on Windows x64 (AMD64), Windows ARM64 and macOS on Apple silicon. The viewer and both shell integrations use project-owned C++23. The CPV-2 streams, scoring weights, scheduling policies and pixel checks are unchanged.

## 1.2.8 · HEIC camera auxiliaries

Some cameras attach a single depth or portrait mask to both the primary photo and its tone-mapped rendition. 1.2.7 rejected the entire photo on seeing the second target. The reader now checks the exact role, codec, geometry and references of each mask. It accepts depth and the recognised portrait, skin, hair, teeth, glasses and sky mattes. A second target must be the tone map derived from the same primary and gain map. Unknown roles, duplicate masks of a given type, unrelated targets and cyclic dependencies remain outside this path.

The viewer decodes the full primary photo for SDR display. It does not apply editing masks as transparency. The alpha, premultiplication, gain map and tile constraints still apply. This change does not add portrait editing or imply HDR monitor output.

## 1.2.9 · Thumbnails and memory

* A seekable HEIC stream can extend its initial 16 KiB read to cover a front index of up to 256 KiB. The index, grid descriptors and selected preview share a 512 KiB buffer limit. If there is no suitable linked thumbnail the decoder falls back to the primary.
* For eligible opaque HEIC images larger than 16,777,216 and up to 50,331,648 pixels, odd sizes and ICC profiles now use strips. Chroma interpolation uses the original image coordinates across strip boundaries. Colour conversion precedes area filtering, then rotation and reflection operate on the small result. BGRA strip storage is bounded to 8 MiB. Compressed bytes, decoded HEVC planes and working buffers are additional. The previous aligned box reduction remains available.
* ARM64 NEON sums four adjacent BGRA columns at once. On eligible full rasters it checks opacity while reading pixels. Each band switches to weighted RGB and alpha at its first non-opaque row. The general integrator handles oversized sums. The two area passes retain the integer numerator until final rounding.
* Grayscale and RGB PNGs without transparency avoid alpha weighting. For seekable APNGs with an early animation control chunk a bounded prefix can supply the default image. The decoder validates that image before returning it. It falls back to the regular reader for unsuitable inputs.

## 1.3.0 · Qualification

The installer checks cover Windows PE architecture, version resources, embedded components, previous updater selection and the macOS application, Quick Look extension and installer. The source comparison verifies the exported production tree and the contents of all three platform archives. Publication checks the release tag and six asset digests.

## Correctness and scope

Four additional private HEIC files failed to open in 1.2.7. All four opened at full resolution in 1.3.0 on the local x86-64 test host. Full BGRA data matched a separate pass that decoded only the primary grid and its tiles. The stream tests checked the dimensions, alpha flag and every byte of 20 thumbnails at 96, 128, 256, 512 and 1024 px. Fourteen used the primary and matched scalar area reduction. Six used linked previews and matched the same preview decoded from a full input buffer. In the two files with linked previews the 256 px requests read 58,776 and 61,957 bytes. The counts measure stream traffic. Both preview requests failed in 1.2.7, so a latency ratio would be misleading. The private inputs are excluded from the repository, public replay totals and downloads.

The [graph tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/6c56bf3dd248904d9246ee425d68720b38e85ff3622683501f92a6683d4dd40b/tests/heif_alpha_tests.cpp) exercise shared masks, duplicate roles and invalid relationships. The [thumbnail tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/6c56bf3dd248904d9246ee425d68720b38e85ff3622683501f92a6683d4dd40b/tests/stage35_tests.cpp) check odd widths, transparent tails, fractional boundaries, strip colour conversion, APNG poster reads and scalar equivalence. Independent reference tools are used only during testing.

Hosted runners do not cover all physical Snapdragon and Apple silicon devices, display profiles, Finder caches or installation policies. No verified publisher identity was available for this release. Prior RAW colour approximations and preview limitations remain. The public compatibility manifest includes eighteen known rejections across three GIFs, one APNG, five HEICs and nine JPEG XL files. They include malformed inputs, resource limits and unresolved decoder cases.

## Release qualification

[Development revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/6c56bf3dd248904d9246ee425d68720b38e85ff3622683501f92a6683d4dd40b) · [Windows and Linux tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51828285889) · [Windows source rebuilds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51828285893)

[Apple silicon tests and installer](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51828285889) used the [same sources](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/6c56bf3dd248904d9246ee425d68720b38e85ff3622683501f92a6683d4dd40b) on macOS 15, the deployment target.

| Runner | Registered tests | Failed | Skipped |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 185 | 0 | 0 |
| Windows ARM64 | 185 | 0 | 0 |
| macOS arm64 | 181 | 0 | 0 |
| Linux x86-64 | 179 | 0 | 0 |
| Linux ARM64 | 179 | 0 | 0 |
| **Total executions** | **909** | **0** | **0** |

All three platform-specific source trees were built independently. The Windows package checks inspect the AMD64 and ARM64 PE machine types. The 1.2.7 updater selection logic chose the correct installer for each Windows architecture and rejected an update to the same version. The macOS package check inspects application and extension versions and Mach-O targets. The Windows EXE filenames remain compatible with the updater. Each release asset label includes the architecture. The GIF and directory checks used the same playback and navigation sources as the final build. Both macOS comparison jobs were resubmitted after waiting for runners.

The macOS PKG is unsigned and the app is ad hoc signed without Apple notarization. Gatekeeper or local Finder policy can prevent installation or Quick Look activation. Local policy can also require a trusted Windows publisher.

### Offline and public replay

These additional checks ran on Linux x86-64. The last optimisation affects ARM64. Rebuilding the local x86-64 thumbnail library after that change produced a byte-identical archive. The sets overlap. Some include deliberately invalid or unsupported data. Matching rejections count only toward compatibility.

| Suite | Result |
| --- | --- |
| General compatibility | All 2,736 source files were size and SHA-256 checked. The local and [hosted camera](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51827123636) replays together matched all 2,736 reference outcomes. 2,718 produced both a display and a thumbnail, including 25 partial, five base-layer and two poster results. There were 18 known failures. The animation probe visited 12,123 frames. A separate set of 1,002 inputs matched at five thumbnail sizes, with 979 readable including partial images and posters. Another public set retained 257 readable and 16 expected rejections. |
| Professional and scientific | 1,071 inputs produced 1,038 displays and 1,039 thumbnails. Image and thumbnail results for 1,962 specialist files matched 1.2.7. Five-size thumbnail checks covered another 1,797 cases. Further coverage included 1,200 specialist pixel cases, 900 scientific and medical cases, 63 JPEG XT base images with thumbnails, 40 JP2 checks and 102 X3F and SRF files. |
| Raster and HDR | 144 JPEG groups, 3,412 exact TIFF matches and 237 malformed TIFF rejections. 2,100 generated rasters checked for display and two thumbnail sizes. JPEG XR suites included 66 linear images. Other checks covered ICC and transfer ramps, EXR B44, B44A, DWAA and DWAB, multipart and deep data, ACES and exchange primaries. |
| Animation | 135 GIF and 100 APNG playback logs matched. Three suites of 100 AVIS sequences and a 72-frame streaming test passed pixel and timing checks. The WebP checks covered 300 animations with 17,403 frames and seven additional YTLR animations with 337 frames. |
| Documents and layered art | 668 inputs retained 421 displays and 422 thumbnails. The page and viewport replay across 232 PDF, DjVu and XPS inputs matched 1.2.7, including the known failures. Another 120 PDF inputs retained their image and thumbnail results. Additional replays covered 536 layered documents and 17 Procreate files. |
| Additional formats | 109 public historical files, 100 MIFF and 100 QTIF cases, and 100 CALS Type 1 round trips. The CALS comparison uses the reference palette's black and white polarity. Twelve HEIC, twelve AVIF and twelve JPEG XL pairs retained their image and thumbnail fingerprints. |
| Vectors and motion | 1,689 files. 1,573 opened with thumbnails. The player visited 76,479 frames across 368 sequences. |

## Thumbnail area filter on native hosts

The [C++ test](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/6c56bf3dd248904d9246ee425d68720b38e85ff3622683501f92a6683d4dd40b/tools/stage35_area.cpp) was built against both revisions in the [same job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51828285913) for each platform. The [first AMD64 run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51828285913/attempts/1) and [independent repeat](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51828285913/attempts/2) used the same code. It reduces an already decoded BGRA raster to a 256-pixel long edge. Each process warms the filter once and checks each subsequent output byte against the warm-up. The eight processes alternate in ABBA and BAAB order with A as 1.2.7 and B as 1.3.0. The values below are the medians of four nine-run medians, in milliseconds. Dimensions, transparency and output fingerprints must match across revisions and hosts. Lower times are better. The timing excludes file I/O, decoding and fingerprinting.

| Platform | Opaque 4096 × 3072 | Opaque 4031 × 3023 rotated 90° | Translucent 2049 × 1537 |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 3.814 → 4.770 (+25.1%) | 3.166 → 4.159 (+31.3%) | 3.245 → 3.399 (+4.7%) |
| Windows AMD64 repeat | 5.484 → 5.431 (-1.0%) | 4.870 → 4.843 (-0.6%) | 4.258 → 4.129 (-3.0%) |
| Windows ARM64 | 4.237 → 3.231 (-23.8%) | 3.039 → 1.389 (-54.3%) | 1.456 → 0.951 (-34.7%) |
| macOS arm64 | 2.463 → 1.672 (-32.1%) | 2.678 → 1.765 (-34.1%) | 1.186 → 0.669 (-43.6%) |

## Targeted decoder timings

Times in milliseconds, 1.2.7 → 1.3.0. Lower times are better. The [targeted run](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/6c56bf3dd248904d9246ee425d68720b38e85ff3622683501f92a6683d4dd40b/tests/stage33_focus.cpp) used unchanged CPV-2 inputs in memory. PNG and 8-bit HEIC use 12 MP sources. Each animation has 12 frames at 800 × 600 for GIF and 1,920 × 1,080 for WebP and APNG. Each entry is the average of two nine-sample medians in baseline, candidate, candidate, baseline order. Each process warmed the decoder first and compared the pixel fingerprint of every measured result with its warm-up. The four fingerprints also had to match between processes for each case on each platform. Image generation, verification and display are outside the timed intervals. The animation tests time decoding and compositing. They exclude playback delays.

| Platform | PNG 256 px | HEIC 256 px | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 41.90 → 43.13 (+2.9%) | 194.73 → 199.65 (+2.5%) | 2.80 → 2.78 (-0.6%) | 37.15 → 36.91 (-0.7%) | 26.47 → 26.25 (-0.8%) |
| Windows ARM64 | 60.74 → 61.45 (+1.2%) | 285.87 → 282.33 (-1.2%) | 3.28 → 3.23 (-1.5%) | 34.23 → 34.28 (+0.1%) | 25.97 → 26.13 (+0.6%) |
| macOS arm64 | 61.43 → 61.58 (+0.2%) | 199.42 → 212.43 (+6.5%) | 3.37 → 3.28 (-2.7%) | 33.82 → 33.17 (-1.9%) | 37.52 → 36.67 (-2.3%) |

## Large streaming thumbnails

Elapsed time in milliseconds for a single native 256-pixel thumbnail of generated 24-bit BMP data, 1.2.7 → 1.3.0. The reader generated constant scanlines in memory. These tests exercise the complete reduction, check every output byte and enforce a 512 KiB limit per read. They exclude physical disk latency. The single timing pair is indicative only.

| Platform | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 33.99 → 36.11 (+6.2%) | 43.15 → 42.92 (-0.5%) | 81.86 → 70.09 (-14.4%) | 140.70 → 139.58 (-0.8%) |
| Windows ARM64 | 63.53 → 67.78 (+6.7%) | 78.24 → 80.06 (+2.3%) | 114.41 → 114.86 (+0.4%) | 228.52 → 232.57 (+1.8%) |
| macOS arm64 | 33.39 → 36.07 (+8.0%) | 45.10 → 42.68 (-5.4%) | 73.49 → 73.19 (-0.4%) | 145.65 → 157.33 (+8.0%) |

## Apple silicon GIF display preparation

The native 12-frame, 800 × 600 GIF in CPV-2 was decoded before timing. Each process measured sixteen loops after a warm-up and retained all twelve original images for the lifetime check. The timer includes advancement and creation of the Core Graphics image for each frame. It excludes entropy decoding, drawing to a window, delays and the pixel check. The final column gives the ratio of mean loop medians. All times are milliseconds for a complete loop.

| Order | 1.2.7 | 1.3.0 | Time change |
| --- | ---: | ---: | ---: |
| 1.2.7 first | 1.3592 | 1.3780 | +1.4% |
| 1.3.0 first | 1.6488 | 1.7501 | +6.1% |
| Both orders | 1.5040 | 1.5640 | +4.0% |

## Real GIF comparisons

The [test driver](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/79ccb5619c7576472f6379ad02d236113221583bd32400fb50a2e6562af561b5/tools/stage34_gif.cpp) links both revisions in separate C++ namespaces. The [Windows AMD64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51827123677), [Windows ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51827123677) and [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51827123677) jobs checked source sizes and SHA-256 against the public compatibility manifest. On each input the driver compares every displayed BGRA byte, canvas dimensions, partial status, frame count, index, delay, completion and the first loop boundary. The three known rejections require identical error messages. A separate local Linux run with libstdc++ assertions enabled checked the same results on all 235 files.

For each accepted file each version runs six times, alternating which one runs first. The reported times sum the per-file medians for the 135 animated fixtures only. Each timing includes parsing, LZW, setup and advancing through one complete play, with no sleep, file I/O, hashing, presentation or wall-clock frame delays. Different file sizes contribute different amounts of work.

| Platform | Files | Frames | Partial | Rejected | 135 animations, total ms | Time change | Faster files |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 235 | 7,934 | 4 | 3 | 2,395.81 → 2,400.55 | +0.20% | 48/135 |
| Windows ARM64 | 235 | 7,934 | 4 | 3 | 1,221.17 → 1,219.09 | -0.17% | 62/135 |
| macOS arm64 | 235 | 7,934 | 4 | 3 | 1,212.42 → 1,231.07 | +1.54% | 54/135 |

## Folder navigation

The [native comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51827123676) ran both revisions’ directory selection code in one executable. The folder held 2,048 files, including 512 supported names, plus a directory with a PNG suffix. The test checked the next and read-ahead filenames in both directions, including wraparound. Two warm-ups preceded 24 timed calls per version in each pass. Each build ran first 12 times. The timer covers directory lookup and candidate selection. It excludes reading image data, starting the prefetch thread, decoding and painting. The p95 is the 23rd ordered observation. All times are milliseconds on hosted file systems.

The first pass allows reuse on Windows. The second clears both Windows indexes before every call, outside the timer. Both passes still benefit from operating system caches. On macOS both passes enumerate the folder. The Windows checks also create, rename and delete an image, require the next selection to reflect each change within 500 ms and verify the selected list survives invalidation.

| Platform | Pass | Median 1.2.7 → 1.3.0 | p95 1.2.7 → 1.3.0 |
| --- | --- | ---: | ---: |
| Windows x64 (AMD64) | Reuse | 0.00180 → 0.00180 (+0.00%) | 0.00210 → 0.00310 (+47.62%) |
| Windows x64 (AMD64) | Rebuild | 0.98880 → 0.97815 (-1.08%) | 1.04750 → 1.04120 (-0.60%) |
| Windows ARM64 | Reuse | 0.00175 → 0.00180 (+2.86%) | 0.00190 → 0.00250 (+31.58%) |
| Windows ARM64 | Rebuild | 0.70445 → 0.70425 (-0.03%) | 0.74040 → 0.73670 (-0.50%) |
| macOS arm64 | First | 2.04208 → 2.10777 (+3.22%) | 2.59088 → 2.76633 (+6.77%) |
| macOS arm64 | Repeat | 2.42692 → 2.24098 (-7.66%) | 4.35758 → 3.74337 (-14.10%) |

## Animation and thumbnail rendering

Times in microseconds, 1.2.7 → 1.3.0. Lower is better. Both versions ran the same [timing code](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/6c56bf3dd248904d9246ee425d68720b38e85ff3622683501f92a6683d4dd40b/tests/stage28_render.cpp) on the same host in old, new, new, old order. Each entry averages two process medians after a warm-up. Every displayed pixel contributed to the verification hash outside the timed intervals. Sequence fingerprints agreed across the four runs on each system. These tests exclude file I/O, entropy decoding, display uploads, scheduling and monitor refresh.

### Changing frames

Each process advanced 32 frames and recorded the last 31 execution times. APNG used three different 1280 × 720 full-size SOURCE frames with PREVIOUS disposal and loop resets. The Lottie solid layer changed position on a 512 × 512 canvas. SVG translated 16 quadratic paths on the same canvas size. Direct APNG presentation reuses the existing pixel buffers. Sub-microsecond results primarily reflect control flow and timer resolution. Where the measured time rounded to zero the percentage is omitted.

| Platform | APNG playback | Lottie motion | SVG motion |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.000 → 0.050 (timer limit) | 315.650 → 316.650 (+0.32%) | 686.200 → 665.000 (-3.09%) |
| Windows ARM64 | 0.100 → 0.100 (+0.00%) | 225.850 → 224.100 (-0.77%) | 782.300 → 778.050 (-0.54%) |
| macOS Apple silicon (arm64) | 0.521 → 0.459 (-12.00%) | 187.750 → 214.000 (+13.98%) | 713.917 → 623.855 (-12.62%) |

### Canvas, holds and thumbnails

The six historical cases use nine measured samples per process. The APNG canvas test copies into an independent canvas, even when the source is full-size. GIF uses an opaque palette frame. WebP overlays a mixed-alpha patch on a base frame. Lottie and SVG advance the clock through fixed positions. These hold times illustrate avoided work and do not predict continuous motion. The SVG thumbnail case parses and renders a fresh 128-pixel image.

| Platform | GIF | APNG canvas | WebP | Lottie hold | SVG hold | SVG thumbnail |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 187.650 → 196.400 (+4.66%) | 105.750 → 127.300 (+20.38%) | 301.350 → 317.300 (+5.29%) | 0.050 → 0.000 (timer limit) | 0.000 → 0.000 (timer limit) | 130.600 → 132.350 (+1.34%) |
| Windows ARM64 | 333.000 → 331.400 (-0.48%) | 126.650 → 139.750 (+10.34%) | 448.050 → 437.150 (-2.43%) | 0.150 → 0.050 (-66.67%) | 0.100 → 0.000 (timer limit) | 224.200 → 222.150 (-0.91%) |
| macOS Apple silicon (arm64) | 375.813 → 468.896 (+24.77%) | 127.917 → 118.355 (-7.48%) | 343.354 → 414.396 (+20.69%) | 0.271 → 0.271 (+0.00%) | 0.292 → 0.104 (-64.38%) | 94.084 → 99.729 (+6.00%) |

### Opaque thumbnail reduction

The 12 MP cases reduce 4,000 × 3,000 rows to 256 × 192 using the shell area filter. The timing includes accumulator setup and filtering of padded BGR and BGRX rows. It excludes decoding and IO. Lower times in microseconds are better.

| Platform | BGR | BGRX |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 4595.950 → 4325.000 (-5.90%) | 4644.250 → 4571.150 (-1.57%) |
| Windows ARM64 | 4373.250 → 4335.150 (-0.87%) | 4430.200 → 4378.450 (-1.17%) |
| macOS Apple silicon (arm64) | 4530.709 → 6088.146 (+34.38%) | 4359.666 → 4699.292 (+7.79%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.2.7 → 1.3.0 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 60.15 → 52.99 | 55.06 → 50.58 | 66.49 → 59.49 |
| Windows ARM64 | 64.96 → 54.41 | 53.42 → 55.17 | 57.64 → 58.29 |
| macOS arm64 | 697.87 → 295.26 | 263.13 → 212.98 | 351.13 → 270.04 |

The native 1.3.0 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.89 | 7.90 | 658.253 |
| Windows ARM64 | 9.39 | 9.43 | 9.43 | 622.219 |
| macOS arm64 | 7.50 | 10.11 | 10.12 | 531.334 |

## Binary sizes

KiB, 1.2.7 → 1.3.0. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6648.5 → 6658.5 | 4585.0 → 4595.0 | 12706.0 → 12726.0 | 458.5 → 458.5 |
| Windows ARM64 | 6200.5 → 6215.0 | 4151.0 → 4165.0 | 11809.5 → 11838.0 | 458.0 → 458.0 |
| macOS arm64 | 5507.9 → 5540.0 | 4937.4 → 4969.7 | 5454.4 → 5473.2 | — |

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.2.7 ports tree at [04c95cc](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/04c95cc32c06cfb2d855fa0e00690ae35c5cf45c9381d9941b93d40873f0ecd4). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.2.7, 1.3.0, 1.3.0, 1.2.7. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.3.0 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 16317.47 → 17103.03 (+4.8%) | 22132.83 → 21796.09 (-1.5%) | 78246.55 → 79743.94 (+1.9%) | 19675.25 → 20438.78 (+3.9%) |
| Windows ARM64 | 14588.39 → 14707.79 (+0.8%) | 17454.34 → 18016.84 (+3.2%) | 78493.63 → 78881.45 (+0.5%) | 17574.26 → 17754.21 (+1.0%) |
| macOS Apple silicon (arm64) | 12774.78 → 12943.89 (+1.3%) | 16147.85 → 17345.83 (+7.4%) | 67258.53 → 58018.49 (-13.7%) | 15430.15 → 15481.56 (+0.3%) |

## Per-case results

### Windows x64 (AMD64)

[Actions run 51828285889](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51828285889) · AMD EPYC 9V45 96-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 19284.2, 20660.6, 20217.0, 20066.3.
Peak working set in MiB for the entire benchmark in that order was 584.4, 583.9, 584.2, 584.4. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.2.7 | Median 1.3.0 | Time change | p95 1.2.7 | p95 1.3.0 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 47.22 | 44.01 | -6.8% | 51.31 | 46.13 |
| JPEG 24 MP progressive | 157.49 | 157.47 | -0.0% | 164.61 | 162.54 |
| JPEG 48 MP baseline | 126.10 | 123.07 | -2.4% | 131.68 | 125.49 |
| PNG 4 MP RGB | 9.63 | 9.46 | -1.8% | 9.68 | 9.59 |
| PNG 12 MP RGBA | 52.36 | 51.64 | -1.4% | 53.36 | 54.44 |
| WebP 4 MP lossless | 6.82 | 6.32 | -7.3% | 6.91 | 6.41 |
| WebP 12 MP lossy | 211.24 | 208.84 | -1.1% | 213.90 | 214.36 |
| HEIC 12 MP 8-bit | 189.04 | 161.47 | -14.6% | 199.57 | 165.77 |
| HEIC 48 MP 10-bit | 816.09 | 731.51 | -10.4% | 830.60 | 750.27 |
| AVIF 4 MP 8-bit | 217.32 | 213.19 | -1.9% | 220.59 | 218.57 |
| AVIF 12 MP 10-bit | 762.52 | 761.19 | -0.2% | 850.08 | 765.63 |
| JPEG XL 12 MP lossy | 173.18 | 145.95 | -15.7% | 190.83 | 150.64 |
| JPEG XL 24 MP lossless | 491.40 | 483.34 | -1.6% | 565.42 | 486.41 |
| BMP 12 MP | 7.03 | 6.93 | -1.4% | 7.09 | 7.07 |
| BMP 48 MP | 26.87 | 26.80 | -0.3% | 27.56 | 27.15 |
| JPEG 256 px | 15.06 | 15.04 | -0.2% | 15.31 | 15.39 |
| PNG 256 px | 41.46 | 42.29 | +2.0% | 44.06 | 42.61 |
| WebP 256 px | 213.41 | 217.49 | +1.9% | 220.44 | 220.49 |
| HEIC 256 px | 166.67 | 184.68 | +10.8% | 173.94 | 210.92 |
| AVIF 256 px | 216.45 | 225.95 | +4.4% | 226.87 | 254.23 |
| JPEG XL 256 px | 152.11 | 148.33 | -2.5% | 165.88 | 150.33 |
| GIF 256 px | 1.09 | 1.09 | +0.1% | 1.11 | 1.14 |
| Animated WebP 256 px | 10.16 | 10.34 | +1.8% | 12.40 | 10.75 |
| APNG 256 px | 6.87 | 6.55 | -4.6% | 7.02 | 6.67 |
| BMP 256 px | 6.42 | 6.62 | +3.1% | 6.84 | 6.98 |
| GIF 800 x 600 | 2.49 | 2.49 | +0.0% | 2.66 | 2.58 |
| Animated WebP 1080p | 39.74 | 37.29 | -6.1% | 54.31 | 39.73 |
| APNG 1080p | 25.75 | 25.89 | +0.5% | 27.01 | 26.38 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 36.1092 ms
200 MP, 600004112 bytes, peak read 480000, 256px 42.9217 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 139.58 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 70.0929 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51828285889](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51828285889) · Cobalt 100 · 4 logical processors · 16373 MiB · NEON

Individual Overall scores in execution order were 17578.1, 17773.5, 17735.0, 17570.4.
Peak working set in MiB for the entire benchmark in that order was 588.6, 590.0, 586.3, 585.7. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.2.7 | Median 1.3.0 | Time change | p95 1.2.7 | p95 1.3.0 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 69.30 | 67.22 | -3.0% | 69.66 | 69.01 |
| JPEG 24 MP progressive | 170.52 | 166.91 | -2.1% | 179.28 | 167.69 |
| JPEG 48 MP baseline | 141.98 | 135.23 | -4.7% | 150.75 | 136.20 |
| PNG 4 MP RGB | 9.07 | 9.11 | +0.4% | 9.27 | 9.19 |
| PNG 12 MP RGBA | 62.18 | 62.12 | -0.1% | 62.75 | 62.61 |
| WebP 4 MP lossless | 6.58 | 6.58 | +0.0% | 6.65 | 6.80 |
| WebP 12 MP lossy | 218.21 | 218.64 | +0.2% | 219.66 | 221.31 |
| HEIC 12 MP 8-bit | 257.66 | 258.64 | +0.4% | 259.58 | 259.36 |
| HEIC 48 MP 10-bit | 964.31 | 968.51 | +0.4% | 965.77 | 970.64 |
| AVIF 4 MP 8-bit | 258.14 | 259.65 | +0.6% | 259.96 | 261.27 |
| AVIF 12 MP 10-bit | 876.61 | 876.68 | +0.0% | 878.96 | 877.95 |
| JPEG XL 12 MP lossy | 172.99 | 173.02 | +0.0% | 174.06 | 173.58 |
| JPEG XL 24 MP lossless | 447.29 | 448.25 | +0.2% | 448.40 | 449.38 |
| BMP 12 MP | 6.08 | 5.66 | -6.8% | 6.44 | 6.08 |
| BMP 48 MP | 22.49 | 22.98 | +2.2% | 23.08 | 24.59 |
| JPEG 256 px | 21.11 | 21.08 | -0.1% | 21.31 | 21.10 |
| PNG 256 px | 60.75 | 60.41 | -0.6% | 61.02 | 62.43 |
| WebP 256 px | 224.00 | 222.05 | -0.9% | 225.01 | 224.71 |
| HEIC 256 px | 282.38 | 280.89 | -0.5% | 283.85 | 282.27 |
| AVIF 256 px | 263.71 | 263.83 | +0.0% | 265.14 | 265.09 |
| JPEG XL 256 px | 179.00 | 177.10 | -1.1% | 183.33 | 178.05 |
| GIF 256 px | 1.13 | 0.97 | -14.5% | 1.16 | 1.00 |
| Animated WebP 256 px | 13.06 | 12.72 | -2.6% | 13.26 | 12.89 |
| APNG 256 px | 8.00 | 7.44 | -7.0% | 8.75 | 7.56 |
| BMP 256 px | 8.54 | 8.21 | -3.9% | 8.68 | 8.42 |
| GIF 800 x 600 | 2.81 | 2.78 | -1.1% | 3.03 | 2.99 |
| Animated WebP 1080p | 34.41 | 34.37 | -0.1% | 34.63 | 35.33 |
| APNG 1080p | 26.04 | 25.97 | -0.3% | 26.43 | 26.71 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 67.7829 ms
200 MP, 600004112 bytes, peak read 480000, 256px 80.0563 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 232.573 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 114.856 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51828285889](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51828285889) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 15127.9, 14883.9, 16079.2, 15732.4.
Peak working set in MiB for the entire benchmark in that order was 978.1, 1097.7, 1117.7, 1140.6. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.2.7 | Median 1.3.0 | Time change | p95 1.2.7 | p95 1.3.0 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 75.99 | 67.51 | -11.2% | 92.13 | 76.94 |
| JPEG 24 MP progressive | 224.85 | 224.22 | -0.3% | 263.02 | 277.35 |
| JPEG 48 MP baseline | 174.88 | 181.75 | +3.9% | 287.47 | 231.02 |
| PNG 4 MP RGB | 10.56 | 11.47 | +8.7% | 13.43 | 16.94 |
| PNG 12 MP RGBA | 95.60 | 91.17 | -4.6% | 134.64 | 98.64 |
| WebP 4 MP lossless | 5.73 | 5.47 | -4.6% | 8.29 | 8.40 |
| WebP 12 MP lossy | 170.04 | 159.16 | -6.4% | 205.96 | 179.91 |
| HEIC 12 MP 8-bit | 274.73 | 263.21 | -4.2% | 315.05 | 285.19 |
| HEIC 48 MP 10-bit | 1116.42 | 1023.79 | -8.3% | 1178.83 | 1092.77 |
| AVIF 4 MP 8-bit | 261.78 | 279.99 | +7.0% | 312.86 | 303.41 |
| AVIF 12 MP 10-bit | 921.15 | 966.90 | +5.0% | 1062.69 | 1080.48 |
| JPEG XL 12 MP lossy | 193.04 | 168.82 | -12.5% | 226.89 | 192.77 |
| JPEG XL 24 MP lossless | 638.36 | 635.89 | -0.4% | 665.49 | 689.40 |
| BMP 12 MP | 8.02 | 8.12 | +1.2% | 10.21 | 10.71 |
| BMP 48 MP | 33.77 | 39.47 | +16.9% | 82.29 | 79.01 |
| JPEG 256 px | 26.09 | 24.33 | -6.7% | 30.48 | 27.59 |
| PNG 256 px | 70.98 | 74.34 | +4.7% | 81.30 | 79.06 |
| WebP 256 px | 179.71 | 162.89 | -9.4% | 198.59 | 176.89 |
| HEIC 256 px | 265.96 | 263.88 | -0.8% | 277.18 | 292.47 |
| AVIF 256 px | 292.89 | 286.30 | -2.3% | 332.92 | 329.36 |
| JPEG XL 256 px | 212.83 | 184.99 | -13.1% | 274.46 | 209.22 |
| GIF 256 px | 1.97 | 1.55 | -21.3% | 2.09 | 2.24 |
| Animated WebP 256 px | 13.34 | 11.66 | -12.6% | 17.44 | 13.92 |
| APNG 256 px | 11.44 | 9.25 | -19.2% | 14.99 | 11.55 |
| BMP 256 px | 5.78 | 6.20 | +7.2% | 6.82 | 8.22 |
| GIF 800 x 600 | 3.34 | 4.21 | +26.1% | 4.31 | 5.53 |
| Animated WebP 1080p | 35.70 | 38.34 | +7.4% | 45.93 | 40.89 |
| APNG 1080p | 34.58 | 39.79 | +15.1% | 36.32 | 42.72 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 36.0706 ms
200 MP, 600004112 bytes, peak read 480000, 256px 42.6757 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 157.329 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 73.185 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The [same Apple silicon runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51828285889) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.3.0, 1.2.7, 1.2.7, 1.3.0 order were 19143.3, 21633.3, 21028.2, 22821.9. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 18342.26 → 17557.09 (-4.3%) | 22098.78 → 24946.27 (+12.9%) | 68898.77 → 73539.50 (+6.7%) | 21330.78 → 20982.62 (-1.6%) |

| Case | Median 1.2.7 | Median 1.3.0 | Time change | p95 1.2.7 | p95 1.3.0 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 54.23 | 54.17 | -0.1% | 61.31 | 57.92 |
| JPEG 24 MP progressive | 150.32 | 177.26 | +17.9% | 153.64 | 195.96 |
| JPEG 48 MP baseline | 122.00 | 139.97 | +14.7% | 132.94 | 165.64 |
| PNG 4 MP RGB | 8.03 | 7.86 | -2.2% | 8.76 | 9.66 |
| PNG 12 MP RGBA | 65.70 | 70.45 | +7.2% | 71.54 | 78.30 |
| WebP 4 MP lossless | 4.26 | 4.72 | +10.8% | 4.66 | 5.46 |
| WebP 12 MP lossy | 106.05 | 110.74 | +4.4% | 128.43 | 124.26 |
| HEIC 12 MP 8-bit | 187.01 | 188.41 | +0.8% | 210.68 | 222.39 |
| HEIC 48 MP 10-bit | 666.15 | 777.26 | +16.7% | 699.09 | 874.08 |
| AVIF 4 MP 8-bit | 180.33 | 212.50 | +17.8% | 184.35 | 225.61 |
| AVIF 12 MP 10-bit | 627.21 | 667.77 | +6.5% | 756.93 | 696.48 |
| JPEG XL 12 MP lossy | 128.55 | 119.71 | -6.9% | 151.45 | 126.46 |
| JPEG XL 24 MP lossless | 537.42 | 472.51 | -12.1% | 553.94 | 483.60 |
| BMP 12 MP | 6.47 | 5.18 | -20.0% | 7.10 | 5.66 |
| BMP 48 MP | 26.74 | 23.87 | -10.7% | 36.53 | 46.36 |
| JPEG 256 px | 16.58 | 16.35 | -1.4% | 18.18 | 16.93 |
| PNG 256 px | 60.98 | 50.08 | -17.9% | 70.52 | 50.36 |
| WebP 256 px | 130.09 | 113.78 | -12.5% | 138.64 | 119.04 |
| HEIC 256 px | 180.57 | 179.25 | -0.7% | 186.53 | 182.85 |
| AVIF 256 px | 184.83 | 183.03 | -1.0% | 200.08 | 188.31 |
| JPEG XL 256 px | 130.53 | 117.96 | -9.6% | 157.20 | 120.38 |
| GIF 256 px | 1.15 | 1.10 | -4.4% | 1.66 | 1.32 |
| Animated WebP 256 px | 10.59 | 8.36 | -21.1% | 13.55 | 8.95 |
| APNG 256 px | 8.41 | 7.33 | -12.8% | 10.24 | 7.67 |
| BMP 256 px | 6.45 | 4.72 | -26.8% | 7.16 | 4.87 |
| GIF 800 x 600 | 3.22 | 2.91 | -9.6% | 3.34 | 2.99 |
| Animated WebP 1080p | 32.51 | 29.10 | -10.5% | 40.66 | 32.74 |
| APNG 1080p | 35.64 | 36.73 | +3.1% | 41.34 | 38.98 |

### Mac scores across both orders

All four CPV-2 Standard runs per build receive equal weight. Changes use the unrounded scores. Higher is better.

| Category | 1.2.7 | 1.3.0 | Change |
| --- | ---: | ---: | ---: |
| Photo | 15558.52 | 15250.49 | -1.98% |
| Thumbnail | 19123.32 | 21146.05 | +10.58% |
| Animation | 68078.65 | 65779.00 | -3.38% |
| Overall | 18380.46 | 18232.09 | -0.81% |

## Interpreting the measurements

On Apple silicon, reducing an already decoded opaque photo took 2.463 → 1.672 ms. A rotated image with odd dimensions took 2.678 → 1.765 ms. An [initial implementation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51827545704) repeated work on translucent content and took 24.1% longer than 1.2.7 in that test. Switching individual bands to weighted NEON arithmetic brought the final test to 1.186 → 0.669 ms. Each comparison has a separate same-host baseline. File reads, decoding and Finder latency can dominate the total.

On Windows ARM64 the three area timings fell by 23.8%, 54.3% and 34.7%. The Windows AMD64 CPV-2 thumbnail score fell by 1.5%. On that architecture the isolated area timings rose by 4.7–31.3% on one runner and fell by 0.6–3.0% on the repeat. The change of direction prevents a conclusion about consistent AMD64 filter speed.

On the virtual Apple M1, CPV-2 thumbnail throughput increased 7.4% in one order and 12.9% in the other. The four-run averages changed by +10.58% for thumbnails, −1.98% for photos, −3.38% for animation and −0.81% overall. The photo and animation changes reversed sign between orders. HEIC thumbnail time fell by less than 1% in both CPV-2 passes and rose 6.5% in the separate focused test. The largest gains in this release depend on the image and the part of the thumbnail pipeline being measured. The geometric mean of warm-file times on macOS changed by +1.5% for photos and -1.4% for thumbnails (summed times +1.1% and +0.3%) in the baseline-first pass and -4.5% for photos and -8.0% for thumbnails (summed times -4.5% and -5.1%) in the reverse pass. Negative changes indicate a shorter wait.

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51828285889) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.2.7, 1.3.0, 1.3.0, 1.2.7 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.2.7 sum (ms) | 1.3.0 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 2524.82 | 2552.15 | +1.5% |
| 96 px | 10 | 677.53 | 666.04 | -2.3% |
| 128 px | 10 | 669.20 | 658.71 | -1.9% |
| 256 px | 10 | 666.18 | 684.38 | +0.7% |
| 512 px | 10 | 675.53 | 685.94 | -1.9% |
| 1024 px | 10 | 732.01 | 734.60 | -1.6% |
| All thumbnails | 50 | 3420.46 | 3429.68 | -1.4% |

Maximum individual process peak RSS in execution order (MiB) was 383.9, 383.9, 383.1, 383.3. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.2.7 → 1.3.0 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 43.46 → 48.55 | 16.67 → 17.40 | 16.10 → 17.64 | 16.82 → 16.34 | 28.72 → 26.16 | 47.17 → 45.80 |
| JPEG 24 MP progressive | 120.56 → 131.50 | — | — | — | — | — |
| JPEG 48 MP baseline | 87.71 → 87.83 | — | — | — | — | — |
| PNG 4 MP RGB | 5.00 → 4.82 | — | — | — | — | — |
| PNG 12 MP RGBA | 47.95 → 50.69 | 49.05 → 47.19 | 47.43 → 47.29 | 49.02 → 51.52 | 52.49 → 54.90 | 61.68 → 64.02 |
| WebP 4 MP lossless | 4.74 → 4.36 | — | — | — | — | — |
| WebP 12 MP lossy | 124.15 → 141.17 | 128.72 → 133.72 | 121.51 → 119.15 | 122.22 → 140.03 | 107.47 → 108.74 | 126.41 → 118.02 |
| HEIC 12 MP 8-bit | 165.16 → 164.99 | 169.03 → 163.31 | 177.42 → 162.98 | 174.41 → 166.16 | 176.93 → 173.53 | 168.41 → 174.45 |
| HEIC 48 MP 10-bit | 608.35 → 614.62 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 165.84 → 174.99 | 188.18 → 179.98 | 177.04 → 184.85 | 176.78 → 184.38 | 178.93 → 189.02 | 180.91 → 184.01 |
| AVIF 12 MP 10-bit | 570.12 → 574.43 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 105.37 → 101.31 | 105.26 → 104.36 | 108.88 → 105.96 | 105.16 → 104.11 | 106.09 → 108.15 | 113.27 → 114.18 |
| JPEG XL 24 MP lossless | 414.29 → 389.89 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.60 → 0.52 | 0.68 → 0.55 | 0.77 → 0.69 | 1.33 → 0.95 | 0.42 → 0.37 |
| Animated WebP 1080p | — | 8.28 → 8.05 | 8.15 → 8.50 | 8.40 → 8.29 | 9.12 → 9.48 | 10.68 → 10.66 |
| APNG 1080p | — | 6.91 → 5.96 | 6.61 → 6.03 | 6.95 → 6.10 | 8.01 → 7.30 | 9.53 → 8.55 |
| BMP 12 MP | 13.64 → 13.11 | 4.83 → 5.56 | 5.39 → 5.75 | 5.65 → 6.76 | 6.44 → 7.70 | 13.52 → 14.55 |
| BMP 48 MP | 48.49 → 49.89 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51828285889) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.0, 1.2.7, 1.2.7, 1.3.0 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.2.7 sum (ms) | 1.3.0 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 3051.21 | 2914.76 | -4.5% |
| 96 px | 10 | 766.35 | 722.70 | -11.0% |
| 128 px | 10 | 797.20 | 738.01 | -9.0% |
| 256 px | 10 | 773.03 | 715.23 | -10.8% |
| 512 px | 10 | 778.38 | 735.88 | -6.4% |
| 1024 px | 10 | 866.88 | 865.03 | -2.3% |
| All thumbnails | 50 | 3981.83 | 3776.84 | -8.0% |

Maximum individual process peak RSS in execution order (MiB) was 383.9, 383.6, 385.0, 383.9. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.2.7 → 1.3.0 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 70.65 → 63.12 | 21.49 → 20.66 | 22.43 → 21.53 | 22.62 → 21.23 | 32.22 → 38.46 | 63.23 → 64.76 |
| JPEG 24 MP progressive | 199.72 → 194.36 | — | — | — | — | — |
| JPEG 48 MP baseline | 159.87 → 142.77 | — | — | — | — | — |
| PNG 4 MP RGB | 5.38 → 5.49 | — | — | — | — | — |
| PNG 12 MP RGBA | 69.07 → 58.20 | 54.34 → 52.40 | 63.14 → 53.24 | 58.15 → 54.45 | 69.69 → 57.65 | 74.71 → 71.46 |
| WebP 4 MP lossless | 4.78 → 4.65 | — | — | — | — | — |
| WebP 12 MP lossy | 143.09 → 118.47 | 147.47 → 115.86 | 164.24 → 111.37 | 153.89 → 112.63 | 148.23 → 115.89 | 164.75 → 152.35 |
| HEIC 12 MP 8-bit | 178.50 → 180.23 | 177.69 → 171.28 | 180.40 → 179.60 | 176.24 → 172.62 | 174.04 → 176.49 | 184.70 → 184.16 |
| HEIC 48 MP 10-bit | 693.95 → 641.70 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 182.91 → 192.30 | 202.87 → 201.15 | 208.06 → 213.25 | 191.67 → 204.27 | 196.29 → 194.17 | 201.55 → 213.72 |
| AVIF 12 MP 10-bit | 622.85 → 619.23 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 118.54 → 120.07 | 134.56 → 137.21 | 131.08 → 132.38 | 140.71 → 125.25 | 123.09 → 122.83 | 129.84 → 132.85 |
| JPEG XL 24 MP lossless | 532.41 → 507.14 | — | — | — | — | — |
| GIF 800 x 600 | — | 1.11 → 0.71 | 0.93 → 0.75 | 1.43 → 1.22 | 1.85 → 1.86 | 0.45 → 0.43 |
| Animated WebP 1080p | — | 12.42 → 10.23 | 12.57 → 12.79 | 13.17 → 9.28 | 14.29 → 12.20 | 17.48 → 15.75 |
| APNG 1080p | — | 7.59 → 6.83 | 7.72 → 6.83 | 7.95 → 6.91 | 10.46 → 8.41 | 11.94 → 10.80 |
| BMP 12 MP | 13.85 → 14.64 | 6.79 → 6.37 | 6.64 → 6.26 | 7.20 → 7.36 | 8.22 → 7.93 | 18.22 → 18.74 |
| BMP 48 MP | 55.66 → 52.39 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.
