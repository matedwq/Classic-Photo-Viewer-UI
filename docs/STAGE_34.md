# Stage 34 · Classic Photo Viewer UI 1.2.7

This release covers 1.2.5–1.2.7 on Windows x64 (AMD64), Windows ARM64 and macOS on Apple silicon. The shared decoder, playback, navigation and display changes use project-owned native C++23. CPV-2 inputs, scheduling policies and weights are unchanged. The remaining work through 1.3.0 is listed in the [roadmap](ROADMAP_AFTER_1.0.0.md).

## 1.2.5 · GIF decoding and playback

* Long image-data sub-block chains are measured with a bounds-checked cursor before reserving storage. The LZW phrase copier uses a short fixed-size transfer only when both ends have room. It reads into a temporary before writing because the copied suffix can overlap. Dictionary entries reference only committed bytes.
* Full-screen opaque frames can replace the entire display independently of disposal. Playback checks every frame before using this path. Expanded frames provide their immutable BGRA bytes directly. Indexed frames share one expansion buffer allocated on first use. No extra compositing surface is required for a fully expanded opaque animation. For example, a 12-frame 320 × 240 opaque sequence with expanded frames avoids a 307,200-byte canvas.
* ARM64 handles up to 16 palette entries with four 16-lane NEON table lookups and an interleaved store. Short tables are padded locally. Larger palettes use independent colour loads. Palette indices and alpha values are validated before lookup. The scalar and SIMD paths preserve hidden RGB, frame order and delays. Partial frames, transparent pixels and background or previous-frame restoration continue to use the compositor whenever the next frame depends on earlier pixels.
* Transparent BGRA rectangles are checked for binary alpha before disposal. NEON applies 16 pixels per iteration using a byte mask for each complete pixel. For indexed images with a single transparent entry, a 16-pixel block can be skipped, expanded directly or blended with the saved background. Unaligned tails and palettes with multiple transparent entries use the scalar rules.

## 1.2.6 · Apple presentation and Windows navigation

* Core Graphics can hold a reference to the player for immutable opaque GIF frames. The provider releases that reference when it is done with the bytes. Indexed opaque frames still require a private copy because the player reuses the expansion buffer. This copy can skip premultiplication. Translucent animations keep the original conversion. The viewer still draws at the original resolution with the same interpolation and display timing.
* Windows can reuse a sorted name list for one local fixed-drive folder. It arms a change notification before scanning, checks it again after scanning and tests it before each reuse. A reported file, directory or attribute change, a different folder or a five-second expiry triggers a new scan. The cache is limited to 32,768 names and 1,048,576 UTF-16 code units. A missing watch, oversized list, remote path or unsupported anchor disables reuse. The list stores names only. New reads and file validation still apply.
* The search uses Windows ordinal ordering with a case-sensitive tiebreaker. It wraps in both directions, skips the current file and preserves a stable list while trying unreadable neighbours. Page Up and Page Down still control document pages. The ordinary next and previous buttons and keys select files.

## 1.2.7 · Interoperability and distribution

The Windows release gate checks both PE machine types, file and product versions and the exact bytes of the tested viewer, uninstaller and thumbnail DLL embedded in each setup. The previous updater checks installer selection. The macOS check compares the document-extension list with all 229 registered suffixes. Registration alone does not guarantee format coverage or Finder activation. The package test expands the installed app, compares its contents and verifies the local code signatures. Publication checks the tag, the exported source trees and all six uploaded asset digests before making the release public.

## Correctness and scope

[Stage 34 tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/a7fb3c313e12dbfdb58b974f6498331b0c11fa51929f1f25be74de2fceca932c/tests/stage34_tests.cpp) exercise short, odd and unaligned spans, palette sizes 2 through 256, alpha validation, malformed buffers, disposal and finite loops. The [Apple provider test](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/a7fb3c313e12dbfdb58b974f6498331b0c11fa51929f1f25be74de2fceca932c/tests/stage34_apple.cpp) holds all twelve Core Graphics images across sixteen further cycles, releases the caller's player handle and reads back every pixel. The previous stages' tests remain enabled.

Independent reference readers are test tools only. Native builds run on hosted CPUs. Results do not establish behaviour on every retail PC, physical display, user security policy or network drive. Windows ARM64 results are specific to the tested processor. Physical Snapdragon devices, colour-calibrated monitors and extended Finder sessions require additional hardware coverage.

The compatibility manifest retains eighteen known rejections across three GIFs, one APNG, five HEICs and nine JPEG XL files. The cases include malformed data, resource limits and unresolved decoder cases. No file in that group is being claimed as newly supported. Prior RAW colour and preview limits remain in effect.

## Release qualification

[Development revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/a7fb3c313e12dbfdb58b974f6498331b0c11fa51929f1f25be74de2fceca932c) · [Windows and Linux tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51819817172) · [Windows source rebuilds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51819817117)

[Apple silicon tests and installer](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51819817172) used the [same sources](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/a7fb3c313e12dbfdb58b974f6498331b0c11fa51929f1f25be74de2fceca932c) on macOS 15, the deployment target. The Apple job ran on retry after the first queue timed out.

| Runner | Registered tests | Failed | Skipped |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 184 | 0 | 0 |
| Windows ARM64 | 184 | 0 | 0 |
| macOS arm64 | 180 | 0 | 0 |
| Linux x86-64 | 178 | 0 | 0 |
| Linux ARM64 | 178 | 0 | 0 |
| **Total executions** | **904** | **0** | **0** |

All three platform-specific source trees were built independently. The Windows package checks inspect the AMD64 and ARM64 PE machine types. The 1.2.4 updater selection logic chose the correct installer for each Windows architecture and rejected an update to the same version. The macOS package check inspects application and extension versions and Mach-O targets. The Windows EXE filenames remain compatible with the updater. The architecture is shown in each release asset label.

The macOS PKG is unsigned and the app is ad hoc signed without Apple notarization. Gatekeeper or local Finder policy can prevent installation or Quick Look activation. These hosted tests do not prove installation under every desktop policy.

### Offline and public replay

These additional checks ran on Linux x86-64. The Linux replay used the same AMD64 playback code before and after the final ARM64 change. Recompiling the changed playback module with GCC at -O3 produced identical object files. The sets overlap. Some include deliberately invalid or unsupported data. A matching rejection counts toward compatibility, but does not count as an opened file.

| Suite | Result |
| --- | --- |
| General compatibility | All 2,736 source files were size and SHA-256 checked. The local and [hosted camera](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51818174898) replays together matched all 2,736 reference outcomes. 2,718 produced both a display and a thumbnail, including 25 partial, five base-layer and two poster results. There were 18 known failures. The animation probe visited 12,123 frames. A separate set of 1,002 inputs matched at five thumbnail sizes, with 979 readable including partial images and posters. Another public set retained 257 readable and 16 expected rejections. |
| Professional and scientific | 1,071 inputs produced 1,038 displays and 1,039 thumbnails. Image and thumbnail results for 1,962 specialist files matched 1.2.4. Five-size thumbnail checks covered another 1,797 cases. Further coverage included 1,200 specialist pixel cases, 900 scientific and medical cases, 63 JPEG XT base images with thumbnails, 40 JP2 checks and 102 X3F and SRF files. |
| Raster and HDR | 144 JPEG groups, 3,412 exact TIFF matches and 237 malformed TIFF rejections. 2,100 generated rasters checked for display and two thumbnail sizes. JPEG XR suites included 66 linear images. Other checks covered ICC and transfer ramps, EXR B44, B44A, DWAA and DWAB, multipart and deep data, ACES and exchange primaries. |
| Animation | 135 GIF and 100 APNG playback logs matched. Three suites of 100 AVIS sequences and a 72-frame streaming test passed pixel and timing checks. The WebP checks covered 300 animations with 17,403 frames and seven additional YTLR animations with 337 frames. |
| Documents and layered art | 668 inputs retained 421 displays and 422 thumbnails. The page and viewport replay across 232 PDF, DjVu and XPS inputs matched 1.2.4, including the known failures. Another 120 PDF inputs retained their image and thumbnail results. Additional replays covered 536 layered documents and 17 Procreate files. |
| Additional formats | 109 public historical files, 100 MIFF and 100 QTIF cases, and 100 CALS Type 1 round trips. The CALS comparison uses the reference palette's black and white polarity. Twelve HEIC, twelve AVIF and twelve JPEG XL pairs retained their image and thumbnail fingerprints. |
| Vectors and motion | 1,689 files. 1,573 opened with thumbnails. The player visited 76,479 frames across 368 sequences. |

## Targeted decoder timings

Times in milliseconds, 1.2.4 → 1.2.7. Lower times are better. The [targeted run](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/a7fb3c313e12dbfdb58b974f6498331b0c11fa51929f1f25be74de2fceca932c/tests/stage33_focus.cpp) used unchanged CPV-2 inputs in memory. PNG and 8-bit HEIC use 12 MP sources. Each animation has 12 frames at 800 × 600 for GIF and 1,920 × 1,080 for WebP and APNG. Each entry is the average of two nine-sample medians in baseline, candidate, candidate, baseline order. Each process warmed the decoder first and compared the pixel fingerprint of every measured result with its warm-up. The four fingerprints also had to match between processes for each case on each platform. Image generation, verification and display are outside the timed intervals. The animation tests time decoding and compositing. They exclude playback delays.

| Platform | PNG 256 px | HEIC 256 px | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 58.06 → 58.50 (+0.7%) | 301.26 → 303.39 (+0.7%) | 9.11 → 5.77 (-36.7%) | 56.97 → 56.81 (-0.3%) | 45.83 → 46.77 (+2.0%) |
| Windows ARM64 | 60.48 → 60.72 (+0.4%) | 285.14 → 285.43 (+0.1%) | 5.28 → 3.35 (-36.5%) | 34.50 → 34.53 (+0.1%) | 26.22 → 26.36 (+0.5%) |
| macOS arm64 | 52.88 → 49.78 (-5.9%) | 172.07 → 164.30 (-4.5%) | 3.90 → 2.54 (-34.8%) | 24.57 → 24.90 (+1.3%) | 25.47 → 25.73 (+1.0%) |

## Large streaming thumbnails

Elapsed time in milliseconds for a single native 256-pixel thumbnail of generated 24-bit BMP data, 1.2.4 → 1.2.7. The reader generated constant scanlines in memory. These tests exercise the complete reduction, check every output byte and enforce a 512 KiB limit per read. They exclude physical disk latency. The single timing pair is indicative only.

| Platform | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 62.26 → 53.64 (-13.8%) | 73.71 → 72.53 (-1.6%) | 119.29 → 119.47 (+0.1%) | 235.59 → 249.04 (+5.7%) |
| Windows ARM64 | 63.43 → 65.98 (+4.0%) | 78.43 → 79.06 (+0.8%) | 113.94 → 114.55 (+0.5%) | 227.91 → 228.19 (+0.1%) |
| macOS arm64 | 31.90 → 32.25 (+1.1%) | 41.04 → 46.43 (+13.2%) | 81.61 → 73.72 (-9.7%) | 149.91 → 143.30 (-4.4%) |

## Apple silicon GIF display preparation

The native 12-frame, 800 × 600 GIF in CPV-2 was decoded before timing. Each process measured sixteen loops after a warm-up and retained all twelve original images for the lifetime check. The timer includes advancement and creation of the Core Graphics image for each frame. It excludes entropy decoding, drawing to a window, delays and the pixel check. The final column gives the ratio of mean loop medians. All times are milliseconds for a complete loop.

| Order | 1.2.4 | 1.2.7 | Time change |
| --- | ---: | ---: | ---: |
| 1.2.4 first | 3.0989 | 1.3886 | -55.2% |
| 1.2.7 first | 3.9496 | 1.6552 | -58.1% |
| Both orders | 3.5243 | 1.5219 | -56.8% |

## Real GIF comparisons

The [test driver](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/a32a9fb84481e10ae992c4057cf8a355f6d3c127790b99b5f943f1ec831e6fea/tools/stage34_gif.cpp) links both revisions in separate C++ namespaces. The [Windows AMD64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51820246084/job/160205280809), [Windows ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51820246084/job/160205280426) and [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51824839000) jobs checked source sizes and SHA-256 against the public compatibility manifest. The original Mac job was queued without a runner, so the Mac rerun used the deployment target with the same C++ code. On each input the driver compares every displayed BGRA byte, canvas dimensions, partial status, frame count, index, delay, completion and the first loop boundary. The three known rejections require identical error messages. A separate local Linux run with libstdc++ assertions enabled checked the same results on all 235 files.

For each accepted file each version runs six times, alternating which one runs first. The reported times sum the per-file medians for the 135 animated fixtures only. Each timing includes parsing, LZW, setup and advancing through one complete play, with no sleep, file I/O, hashing, presentation or wall-clock frame delays. Different file sizes contribute different amounts of work.

| Platform | Files | Frames | Partial | Rejected | 135 animations, total ms | Time change | Faster files |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 235 | 7,934 | 4 | 3 | 2,803.91 → 2,437.92 | -13.05% | 122/135 |
| Windows ARM64 | 235 | 7,934 | 4 | 3 | 1,815.98 → 913.11 | -49.72% | 127/135 |
| macOS arm64 | 235 | 7,934 | 4 | 3 | 2,289.51 → 1,343.07 | -41.34% | 130/135 |

## Folder navigation

The [native comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51818174895) ran both revisions’ directory selection code in one executable. The folder held 2,048 files, including 512 supported names, plus a directory with a PNG suffix. The test checked the next and read-ahead filenames in both directions, including wraparound. Two warm-ups preceded 24 timed calls per version in each pass. Each build ran first 12 times. The timer covers directory lookup and candidate selection. It excludes reading image data, starting the prefetch thread, decoding and painting. The p95 is the 23rd ordered observation. All times are milliseconds on hosted file systems.

The first pass allows reuse on Windows. The second clears the 1.2.7 Windows index before every call, outside the timer. Both passes still benefit from operating system caches. On macOS both passes enumerate the folder. The Windows checks also create, rename and delete an image, require the next selection to reflect each change within 500 ms and verify the selected list survives invalidation.

| Platform | Pass | Median 1.2.4 → 1.2.7 | p95 1.2.4 → 1.2.7 |
| --- | --- | ---: | ---: |
| Windows x64 (AMD64) | Reuse | 0.80490 → 0.00280 (-99.65%) | 0.90070 → 0.00360 (-99.60%) |
| Windows x64 (AMD64) | Rebuild | 0.78400 → 0.77030 (-1.75%) | 0.90150 → 0.82440 (-8.55%) |
| Windows ARM64 | Reuse | 0.74385 → 0.00535 (-99.28%) | 0.78280 → 0.02000 (-97.45%) |
| Windows ARM64 | Rebuild | 0.71410 → 0.71245 (-0.23%) | 0.74700 → 0.74800 (+0.13%) |
| macOS arm64 | First | 1.85277 → 1.82746 (-1.37%) | 2.04029 → 2.43162 (+19.18%) |
| macOS arm64 | Repeat | 1.83117 → 1.84535 (+0.77%) | 1.94217 → 2.02387 (+4.21%) |

## Animation and thumbnail rendering

Times in microseconds, 1.2.4 → 1.2.7. Lower is better. Both versions ran the same [timing code](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/a7fb3c313e12dbfdb58b974f6498331b0c11fa51929f1f25be74de2fceca932c/tests/stage28_render.cpp) on the same host in old, new, new, old order. Each entry averages two process medians after a warm-up. Every displayed pixel contributed to the verification hash outside the timed intervals. Sequence fingerprints agreed across the four runs on each system. These tests exclude file I/O, entropy decoding, display uploads, scheduling and monitor refresh.

### Changing frames

Each process advanced 32 frames and recorded the last 31 execution times. APNG used three different 1280 × 720 full-size SOURCE frames with PREVIOUS disposal and loop resets. The Lottie solid layer changed position on a 512 × 512 canvas. SVG translated 16 quadratic paths on the same canvas size. Direct APNG presentation reuses the existing pixel buffers. Sub-microsecond results primarily reflect control flow and timer resolution. Where the measured time rounded to zero the percentage is omitted.

| Platform | APNG playback | Lottie motion | SVG motion |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.100 → 0.100 (+0.00%) | 629.200 → 598.250 (-4.92%) | 1116.950 → 1133.150 (+1.45%) |
| Windows ARM64 | 0.100 → 0.100 (+0.00%) | 227.400 → 225.950 (-0.64%) | 767.300 → 777.150 (+1.28%) |
| macOS Apple silicon (arm64) | 0.104 → 0.063 (-39.71%) | 118.105 → 123.625 (+4.67%) | 455.896 → 467.042 (+2.44%) |

### Canvas, holds and thumbnails

The six historical cases use nine measured samples per process. The APNG canvas test copies into an independent canvas, even when the source is full-size. GIF uses an opaque palette frame. WebP overlays a mixed-alpha patch on a base frame. Lottie and SVG advance the clock through fixed positions. These hold times illustrate avoided work and do not predict continuous motion. The SVG thumbnail case parses and renders a fresh 128-pixel image.

| Platform | GIF | APNG canvas | WebP | Lottie hold | SVG hold | SVG thumbnail |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 266.650 → 275.450 (+3.30%) | 247.300 → 250.300 (+1.21%) | 645.100 → 652.400 (+1.13%) | 0.050 → 0.100 (+100.000%) | 0.050 → 0.000 (timer limit) | 184.800 → 187.650 (+1.54%) |
| Windows ARM64 | 285.850 → 330.650 (+15.67%) | 118.200 → 120.900 (+2.28%) | 436.000 → 433.600 (-0.55%) | 0.150 → 0.100 (-33.33%) | 0.050 → 0.100 (+100.000%) | 219.550 → 223.250 (+1.69%) |
| macOS Apple silicon (arm64) | 233.771 → 286.271 (+22.46%) | 82.729 → 67.520 (-18.38%) | 260.688 → 231.312 (-11.27%) | 0.188 → 0.104 (-44.27%) | 0.084 → 0.062 (-25.15%) | 95.041 → 88.521 (-6.86%) |

### Opaque thumbnail reduction

The 12 MP cases reduce 4,000 × 3,000 rows to 256 × 192 using the shell area filter. The timing includes accumulator setup and filtering of padded BGR and BGRX rows. It excludes decoding and IO. Lower times in microseconds are better.

| Platform | BGR | BGRX |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 6734.150 → 6535.300 (-2.95%) | 7515.100 → 7109.350 (-5.40%) |
| Windows ARM64 | 4152.600 → 4180.950 (+0.68%) | 4204.400 → 4180.550 (-0.57%) |
| macOS Apple silicon (arm64) | 2089.896 → 1984.229 (-5.06%) | 2206.791 → 2196.375 (-0.47%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.2.4 → 1.2.7 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 85.59 → 71.83 | 73.70 → 75.84 | 87.82 → 77.83 |
| Windows ARM64 | 63.91 → 54.03 | 51.59 → 50.92 | 54.64 → 52.38 |
| macOS arm64 | 268.72 → 169.40 | 172.59 → 166.10 | 219.38 → 244.00 |

The native 1.2.7 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.89 | 7.90 | 1136.73 |
| Windows ARM64 | 9.38 | 9.42 | 9.42 | 679.866 |
| macOS arm64 | 9.59 | 9.59 | 9.61 | 328.016 |

## Binary sizes

KiB, 1.2.4 → 1.2.7. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6648.0 → 6648.5 | 4584.0 → 4585.0 | 12704.5 → 12706.0 | 458.5 → 458.5 |
| Windows ARM64 | 6197.0 → 6200.5 | 4148.5 → 4151.0 | 11803.5 → 11809.5 | 458.0 → 458.0 |
| macOS arm64 | 5490.0 → 5507.9 | 4937.2 → 4937.4 | 5449.6 → 5454.4 | — |

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.2.4 ports tree at [fbdac80](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/fbdac8011b9ec6344462bed205cd1dcbe405cb82944c2eca5959685bebe7231d). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.2.4, 1.2.7, 1.2.7, 1.2.4. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.2.7 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 9824.96 → 10088.51 (+2.7%) | 13354.60 → 13663.13 (+2.3%) | 36932.92 → 44521.31 (+20.5%) | 11565.25 → 12063.47 (+4.3%) |
| Windows ARM64 | 14434.13 → 14370.85 (-0.4%) | 16892.73 → 17407.05 (+3.0%) | 64760.39 → 77090.44 (+19.0%) | 17037.79 → 17328.41 (+1.7%) |
| macOS Apple silicon (arm64) | 19008.93 → 18602.22 (-2.1%) | 26070.62 → 24617.87 (-5.6%) | 69167.71 → 73516.79 (+6.3%) | 22296.09 → 21891.92 (-1.8%) |

## Per-case results

### Windows x64 (AMD64)

[Actions run 51819817172](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51819817172) · Intel(R) Xeon(R) 6973P-C · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 11330.6, 12064.4, 12062.6, 11799.9.
Peak working set in MiB for the entire benchmark in that order was 584.4, 584.3, 584.2, 584.1. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.2.4 | Median 1.2.7 | Time change | p95 1.2.4 | p95 1.2.7 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 68.90 | 69.90 | +1.5% | 72.52 | 74.17 |
| JPEG 24 MP progressive | 258.55 | 256.20 | -0.9% | 265.37 | 262.07 |
| JPEG 48 MP baseline | 203.05 | 205.96 | +1.4% | 211.77 | 220.41 |
| PNG 4 MP RGB | 20.62 | 20.44 | -0.9% | 20.97 | 20.71 |
| PNG 12 MP RGBA | 93.00 | 92.27 | -0.8% | 101.40 | 95.11 |
| WebP 4 MP lossless | 10.74 | 10.23 | -4.7% | 11.56 | 10.69 |
| WebP 12 MP lossy | 279.43 | 270.12 | -3.3% | 281.61 | 274.85 |
| HEIC 12 MP 8-bit | 297.08 | 297.50 | +0.1% | 302.71 | 314.92 |
| HEIC 48 MP 10-bit | 1228.48 | 1219.03 | -0.8% | 1236.34 | 1298.43 |
| AVIF 4 MP 8-bit | 336.14 | 292.12 | -13.1% | 343.12 | 298.52 |
| AVIF 12 MP 10-bit | 1212.43 | 1027.38 | -15.3% | 1266.73 | 1047.35 |
| JPEG XL 12 MP lossy | 267.44 | 245.68 | -8.1% | 286.29 | 252.82 |
| JPEG XL 24 MP lossless | 703.67 | 699.47 | -0.6% | 710.31 | 713.12 |
| BMP 12 MP | 18.62 | 18.40 | -1.2% | 19.09 | 18.62 |
| BMP 48 MP | 71.29 | 71.94 | +0.9% | 73.96 | 72.60 |
| JPEG 256 px | 19.88 | 19.87 | -0.1% | 20.24 | 20.14 |
| PNG 256 px | 57.62 | 58.13 | +0.9% | 59.96 | 58.55 |
| WebP 256 px | 283.12 | 278.30 | -1.7% | 288.86 | 288.56 |
| HEIC 256 px | 308.52 | 307.29 | -0.4% | 318.88 | 310.28 |
| AVIF 256 px | 309.28 | 301.12 | -2.6% | 317.33 | 307.91 |
| JPEG XL 256 px | 262.80 | 250.04 | -4.9% | 266.27 | 253.29 |
| GIF 256 px | 2.27 | 1.98 | -12.8% | 2.39 | 2.02 |
| Animated WebP 256 px | 18.63 | 18.55 | -0.4% | 18.87 | 18.93 |
| APNG 256 px | 12.50 | 12.45 | -0.4% | 12.83 | 12.63 |
| BMP 256 px | 12.95 | 13.02 | +0.5% | 13.19 | 13.49 |
| GIF 800 x 600 | 9.41 | 5.38 | -42.8% | 10.32 | 5.86 |
| Animated WebP 1080p | 56.01 | 55.93 | -0.1% | 57.78 | 58.63 |
| APNG 1080p | 45.91 | 45.86 | -0.1% | 46.40 | 46.40 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 53.6388 ms
200 MP, 600004112 bytes, peak read 480000, 256px 72.5313 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 249.039 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 119.468 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51819817172](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51819817172) · Cobalt 100 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 17095.2, 17328.3, 17328.5, 16980.4.
Peak working set in MiB for the entire benchmark in that order was 592.3, 589.3, 587.2, 586.5. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.2.4 | Median 1.2.7 | Time change | p95 1.2.4 | p95 1.2.7 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 69.45 | 69.61 | +0.2% | 70.10 | 73.27 |
| JPEG 24 MP progressive | 170.52 | 172.15 | +1.0% | 172.74 | 175.89 |
| JPEG 48 MP baseline | 144.67 | 145.56 | +0.6% | 147.78 | 147.80 |
| PNG 4 MP RGB | 9.09 | 9.16 | +0.7% | 9.17 | 9.19 |
| PNG 12 MP RGBA | 62.93 | 63.34 | +0.6% | 63.70 | 63.79 |
| WebP 4 MP lossless | 6.70 | 6.78 | +1.2% | 6.72 | 6.81 |
| WebP 12 MP lossy | 218.82 | 219.46 | +0.3% | 222.70 | 222.00 |
| HEIC 12 MP 8-bit | 258.19 | 258.12 | -0.0% | 258.78 | 259.10 |
| HEIC 48 MP 10-bit | 967.08 | 963.49 | -0.4% | 969.15 | 964.64 |
| AVIF 4 MP 8-bit | 256.98 | 257.61 | +0.2% | 257.14 | 257.86 |
| AVIF 12 MP 10-bit | 870.87 | 874.24 | +0.4% | 872.15 | 874.45 |
| JPEG XL 12 MP lossy | 174.93 | 175.77 | +0.5% | 176.07 | 176.57 |
| JPEG XL 24 MP lossless | 448.64 | 450.80 | +0.5% | 450.29 | 454.13 |
| BMP 12 MP | 6.37 | 6.48 | +1.8% | 6.59 | 6.50 |
| BMP 48 MP | 25.93 | 25.75 | -0.7% | 26.21 | 26.30 |
| JPEG 256 px | 21.01 | 21.02 | +0.0% | 21.08 | 21.07 |
| PNG 256 px | 60.79 | 61.05 | +0.4% | 60.86 | 61.15 |
| WebP 256 px | 225.52 | 225.18 | -0.2% | 225.98 | 225.94 |
| HEIC 256 px | 284.49 | 283.50 | -0.3% | 286.50 | 284.12 |
| AVIF 256 px | 262.74 | 263.56 | +0.3% | 263.03 | 264.14 |
| JPEG XL 256 px | 181.47 | 181.73 | +0.1% | 181.94 | 182.70 |
| GIF 256 px | 1.46 | 1.07 | -26.9% | 1.50 | 1.11 |
| Animated WebP 256 px | 13.66 | 13.76 | +0.7% | 13.74 | 13.90 |
| APNG 256 px | 8.22 | 8.25 | +0.4% | 8.32 | 8.69 |
| BMP 256 px | 8.27 | 8.26 | -0.2% | 8.46 | 8.41 |
| GIF 800 x 600 | 4.88 | 2.91 | -40.4% | 5.44 | 2.96 |
| Animated WebP 1080p | 34.65 | 34.53 | -0.4% | 34.76 | 34.65 |
| APNG 1080p | 26.52 | 26.46 | -0.2% | 26.75 | 26.56 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 65.9766 ms
200 MP, 600004112 bytes, peak read 480000, 256px 79.0589 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 228.194 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 114.548 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51819817172](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51819817172) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 21542.1, 21188.5, 22595.3, 23050.1.
Peak working set in MiB for the entire benchmark in that order was 956.6, 1089.1, 1130.5, 1127.7. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.2.4 | Median 1.2.7 | Time change | p95 1.2.4 | p95 1.2.7 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 46.44 | 50.55 | +8.9% | 48.34 | 64.15 |
| JPEG 24 MP progressive | 138.25 | 163.57 | +18.3% | 144.69 | 181.10 |
| JPEG 48 MP baseline | 106.43 | 106.40 | -0.0% | 128.37 | 111.74 |
| PNG 4 MP RGB | 7.05 | 7.19 | +1.9% | 7.56 | 8.77 |
| PNG 12 MP RGBA | 71.27 | 67.14 | -5.8% | 81.83 | 69.51 |
| WebP 4 MP lossless | 4.56 | 4.34 | -5.0% | 7.01 | 6.20 |
| WebP 12 MP lossy | 110.20 | 117.14 | +6.3% | 114.05 | 122.49 |
| HEIC 12 MP 8-bit | 183.89 | 176.06 | -4.3% | 196.06 | 181.33 |
| HEIC 48 MP 10-bit | 718.09 | 682.99 | -4.9% | 766.95 | 710.73 |
| AVIF 4 MP 8-bit | 194.08 | 197.89 | +2.0% | 205.10 | 207.96 |
| AVIF 12 MP 10-bit | 660.23 | 745.41 | +12.9% | 717.91 | 757.52 |
| JPEG XL 12 MP lossy | 127.81 | 114.87 | -10.1% | 145.95 | 126.45 |
| JPEG XL 24 MP lossless | 399.09 | 425.16 | +6.5% | 443.26 | 497.51 |
| BMP 12 MP | 5.29 | 5.57 | +5.4% | 5.97 | 6.15 |
| BMP 48 MP | 21.83 | 24.27 | +11.2% | 35.37 | 39.41 |
| JPEG 256 px | 17.11 | 18.10 | +5.8% | 19.38 | 19.10 |
| PNG 256 px | 52.11 | 54.87 | +5.3% | 56.87 | 59.65 |
| WebP 256 px | 110.24 | 116.86 | +6.0% | 116.11 | 124.24 |
| HEIC 256 px | 180.97 | 182.40 | +0.8% | 190.81 | 199.43 |
| AVIF 256 px | 188.73 | 203.66 | +7.9% | 196.59 | 262.33 |
| JPEG XL 256 px | 119.64 | 129.21 | +8.0% | 130.42 | 142.82 |
| GIF 256 px | 0.84 | 1.03 | +22.3% | 1.10 | 1.38 |
| Animated WebP 256 px | 8.16 | 9.58 | +17.4% | 10.14 | 10.45 |
| APNG 256 px | 7.12 | 7.50 | +5.3% | 8.87 | 9.74 |
| BMP 256 px | 3.63 | 3.29 | -9.1% | 5.10 | 3.55 |
| GIF 800 x 600 | 6.12 | 4.63 | -24.4% | 15.22 | 9.46 |
| Animated WebP 1080p | 25.13 | 29.19 | +16.1% | 29.82 | 30.60 |
| APNG 1080p | 27.37 | 28.79 | +5.2% | 34.83 | 35.62 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 32.249 ms
200 MP, 600004112 bytes, peak read 480000, 256px 46.4338 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 143.297 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 73.7174 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The [same Apple silicon runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51819817172) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.2.7, 1.2.4, 1.2.4, 1.2.7 order were 24977.7, 24115.6, 23404.1, 24408.4. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 20390.73 → 20802.42 (+2.0%) | 26575.18 → 27151.73 (+2.2%) | 72545.23 → 88519.71 (+22.0%) | 23759.85 → 24693.04 (+3.9%) |

| Case | Median 1.2.4 | Median 1.2.7 | Time change | p95 1.2.4 | p95 1.2.7 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 45.70 | 43.03 | -5.9% | 50.08 | 43.22 |
| JPEG 24 MP progressive | 128.88 | 134.17 | +4.1% | 139.36 | 137.66 |
| JPEG 48 MP baseline | 94.67 | 97.81 | +3.3% | 108.98 | 105.52 |
| PNG 4 MP RGB | 7.83 | 6.85 | -12.6% | 9.54 | 7.20 |
| PNG 12 MP RGBA | 71.32 | 63.12 | -11.5% | 73.47 | 63.95 |
| WebP 4 MP lossless | 4.20 | 4.10 | -2.4% | 4.68 | 4.37 |
| WebP 12 MP lossy | 100.43 | 101.23 | +0.8% | 105.73 | 105.46 |
| HEIC 12 MP 8-bit | 159.26 | 165.47 | +3.9% | 162.64 | 175.08 |
| HEIC 48 MP 10-bit | 610.48 | 626.89 | +2.7% | 615.73 | 658.23 |
| AVIF 4 MP 8-bit | 168.25 | 172.79 | +2.7% | 171.96 | 177.18 |
| AVIF 12 MP 10-bit | 588.06 | 581.92 | -1.0% | 628.31 | 587.99 |
| JPEG XL 12 MP lossy | 111.28 | 105.26 | -5.4% | 116.28 | 113.62 |
| JPEG XL 24 MP lossless | 406.10 | 427.81 | +5.3% | 438.28 | 475.61 |
| BMP 12 MP | 5.03 | 4.77 | -5.2% | 5.79 | 5.41 |
| BMP 48 MP | 22.06 | 19.65 | -10.9% | 36.37 | 23.51 |
| JPEG 256 px | 15.98 | 15.95 | -0.2% | 16.66 | 16.84 |
| PNG 256 px | 50.33 | 49.13 | -2.4% | 51.41 | 49.95 |
| WebP 256 px | 105.15 | 102.74 | -2.3% | 109.91 | 107.78 |
| HEIC 256 px | 166.48 | 165.64 | -0.5% | 173.05 | 172.02 |
| AVIF 256 px | 175.73 | 177.74 | +1.1% | 192.80 | 183.99 |
| JPEG XL 256 px | 111.66 | 107.48 | -3.7% | 120.68 | 117.01 |
| GIF 256 px | 1.09 | 1.08 | -0.6% | 1.28 | 1.50 |
| Animated WebP 256 px | 8.04 | 7.87 | -2.2% | 10.07 | 8.29 |
| APNG 256 px | 7.29 | 6.90 | -5.3% | 7.90 | 8.87 |
| BMP 256 px | 3.28 | 3.10 | -5.6% | 4.82 | 3.49 |
| GIF 800 x 600 | 4.05 | 2.62 | -35.3% | 4.65 | 2.84 |
| Animated WebP 1080p | 28.89 | 26.08 | -9.8% | 30.77 | 28.83 |
| APNG 1080p | 28.20 | 25.68 | -8.9% | 31.12 | 29.00 |

## Interpreting the measurements

On Windows x64 the median time to select a neighbour and the next read-ahead name in a 2,048-file directory fell from 0.80490 to 0.00280 ms with index reuse. Forcing a new directory scan gave 0.78400 to 0.77030 ms. These figures isolate the part of navigation that changed. Opening a large file can still dominate the wait.

On Apple silicon the targeted 12-frame GIF decoder test fell from 3.90 to 2.54 ms. The separate test of playback advancement and Core Graphics image preparation fell from 3.52 to 1.52 ms per loop. Both include advancement and should be considered separately. Across 135 real animations the sum of per-file median times fell from 2,289.51 to 1,343.07 ms (−41.34%). 130 animations were faster. All 7,934 GIF frames checked across the full set matched 1.2.4. For the synthetic GIF, time to read the warm file and generate a 256 px Quick Look thumbnail dropped from 1.11 to 0.75 ms in the first order and from 1.20 to 0.85 ms in reverse.

The Mac CPV-2 Overall score changed by −1.8% in the first order and +3.9% in reverse. Across four runs per version the averages changed by +1.1% Overall, +14.3% for animation, less than 0.1% for photos and −1.7% for thumbnails. The thumbnail score changed direction between orders. On Windows ARM64 the photo score fell 0.4% while animation improved 19.0%. These tests support a GIF playback gain. They do not establish a general speedup for all formats. The geometric mean of warm-file times on macOS changed by +0.4% for photos and +0.7% for thumbnails (summed times +1.1% and +3.2%) in the baseline-first pass and +0.6% for photos and -1.7% for thumbnails (summed times +0.9% and +0.9%) in the reverse pass. Negative changes indicate a shorter wait.

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51819817172) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.2.4, 1.2.7, 1.2.7, 1.2.4 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.2.4 sum (ms) | 1.2.7 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 2879.09 | 2909.37 | +0.4% |
| 96 px | 10 | 711.11 | 722.19 | +3.7% |
| 128 px | 10 | 711.71 | 727.60 | -0.2% |
| 256 px | 10 | 702.54 | 751.26 | -0.3% |
| 512 px | 10 | 736.42 | 770.02 | +1.9% |
| 1024 px | 10 | 816.84 | 823.84 | -1.7% |
| All thumbnails | 50 | 3678.62 | 3794.91 | +0.7% |

Maximum individual process peak RSS in execution order (MiB) was 383.1, 383.6, 383.5, 384.2. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.2.4 → 1.2.7 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 73.19 → 61.41 | 23.80 → 33.11 | 20.55 → 23.42 | 20.59 → 18.08 | 36.76 → 38.94 | 62.99 → 68.92 |
| JPEG 24 MP progressive | 140.35 → 133.97 | — | — | — | — | — |
| JPEG 48 MP baseline | 87.23 → 86.64 | — | — | — | — | — |
| PNG 4 MP RGB | 5.30 → 5.59 | — | — | — | — | — |
| PNG 12 MP RGBA | 51.93 → 52.02 | 51.02 → 50.83 | 50.60 → 50.91 | 53.01 → 53.66 | 54.31 → 54.65 | 63.80 → 69.68 |
| WebP 4 MP lossless | 4.91 → 4.93 | — | — | — | — | — |
| WebP 12 MP lossy | 116.83 → 139.07 | 127.84 → 130.74 | 121.43 → 130.67 | 120.05 → 134.41 | 136.49 → 142.28 | 132.62 → 136.66 |
| HEIC 12 MP 8-bit | 200.59 → 196.44 | 174.74 → 177.08 | 181.63 → 189.40 | 176.22 → 181.31 | 177.07 → 181.70 | 201.97 → 186.00 |
| HEIC 48 MP 10-bit | 725.79 → 778.22 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 198.75 → 195.15 | 193.13 → 190.37 | 192.62 → 188.57 | 197.05 → 205.46 | 194.94 → 195.40 | 195.34 → 192.66 |
| AVIF 12 MP 10-bit | 649.12 → 654.28 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 110.35 → 115.59 | 118.40 → 116.60 | 122.14 → 121.74 | 111.65 → 134.12 | 110.05 → 130.32 | 123.24 → 133.12 |
| JPEG XL 24 MP lossless | 447.67 → 416.80 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.78 → 0.62 | 0.83 → 0.60 | 1.11 → 0.75 | 1.16 → 0.99 | 0.58 → 0.41 |
| Animated WebP 1080p | — | 8.89 → 8.91 | 8.93 → 9.13 | 9.30 → 9.07 | 10.75 → 10.33 | 12.12 → 11.46 |
| APNG 1080p | — | 7.44 → 7.32 | 8.00 → 7.49 | 7.84 → 7.66 | 8.66 → 8.46 | 10.55 → 10.31 |
| BMP 12 MP | 13.21 → 13.33 | 5.07 → 6.62 | 4.98 → 5.66 | 5.72 → 6.73 | 6.24 → 6.95 | 13.65 → 14.62 |
| BMP 48 MP | 53.86 → 55.92 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51819817172) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.2.7, 1.2.4, 1.2.4, 1.2.7 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.2.4 sum (ms) | 1.2.7 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 2591.09 | 2614.58 | +0.6% |
| 96 px | 10 | 649.14 | 666.90 | -3.6% |
| 128 px | 10 | 653.45 | 660.22 | -2.4% |
| 256 px | 10 | 676.45 | 677.73 | -3.6% |
| 512 px | 10 | 673.68 | 673.53 | +4.7% |
| 1024 px | 10 | 731.34 | 737.69 | -3.6% |
| All thumbnails | 50 | 3384.06 | 3416.06 | -1.7% |

Maximum individual process peak RSS in execution order (MiB) was 383.4, 383.9, 384.6, 383.4. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.2.4 → 1.2.7 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 44.10 → 46.20 | 16.75 → 16.35 | 16.57 → 16.18 | 16.69 → 16.93 | 26.27 → 26.65 | 46.01 → 46.10 |
| JPEG 24 MP progressive | 132.80 → 145.31 | — | — | — | — | — |
| JPEG 48 MP baseline | 100.37 → 103.85 | — | — | — | — | — |
| PNG 4 MP RGB | 5.17 → 5.10 | — | — | — | — | — |
| PNG 12 MP RGBA | 55.26 → 52.66 | 53.53 → 53.59 | 60.36 → 55.00 | 59.68 → 54.19 | 58.03 → 58.77 | 67.60 → 67.00 |
| WebP 4 MP lossless | 4.27 → 4.46 | — | — | — | — | — |
| WebP 12 MP lossy | 107.03 → 109.66 | 100.45 → 109.12 | 101.54 → 105.23 | 107.55 → 113.46 | 101.87 → 103.50 | 108.91 → 109.12 |
| HEIC 12 MP 8-bit | 166.27 → 170.52 | 165.25 → 176.48 | 158.89 → 171.20 | 173.49 → 172.44 | 167.02 → 169.25 | 176.33 → 169.36 |
| HEIC 48 MP 10-bit | 627.95 → 640.63 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 177.77 → 177.90 | 180.31 → 184.59 | 180.61 → 183.99 | 185.36 → 185.69 | 185.06 → 181.65 | 185.41 → 190.26 |
| AVIF 12 MP 10-bit | 567.96 → 590.89 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 113.76 → 103.71 | 111.80 → 106.65 | 114.42 → 107.47 | 111.13 → 112.81 | 111.02 → 107.90 | 111.13 → 120.02 |
| JPEG XL 24 MP lossless | 425.50 → 400.61 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.74 → 0.53 | 0.74 → 0.58 | 1.20 → 0.85 | 1.25 → 1.75 | 0.58 → 0.38 |
| Animated WebP 1080p | — | 8.25 → 7.83 | 8.07 → 8.03 | 8.37 → 8.46 | 8.90 → 9.16 | 10.78 → 10.94 |
| APNG 1080p | — | 6.35 → 6.92 | 6.58 → 6.58 | 6.81 → 6.86 | 7.39 → 7.99 | 9.14 → 9.06 |
| BMP 12 MP | 13.03 → 12.66 | 5.71 → 4.83 | 5.68 → 5.96 | 6.19 → 6.03 | 6.87 → 6.92 | 15.46 → 15.45 |
| BMP 48 MP | 49.84 → 50.44 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.
