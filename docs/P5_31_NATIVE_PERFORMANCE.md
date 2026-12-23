# Stage 15 · Performance and stability · 0.7.1 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.7.1) · [Qualified development source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/11589a202f94860f2b7f00fb038ba70565db84f3421a3b1faaa3f8b2596d6141) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/9bf1b7b37281920ef97c07b464c26cd34e49f0739b614aa2a9e2edd6239dc966)

[Full qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51284382633) · [Windows viewer](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51284382680) · [Windows upgrades](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51284382658) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51302608488) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51303116670)

## Changes from 0.6.8

**0.6.9** · The native C++23 core checks CPU features once. It checks XSAVE, OSXSAVE and XCR0 before entering the wider vector paths. AMD64 guarantees SSE2. SSSE3 expands 24-bit pixels, and SSE4.1 with BMI2 expands packed monochrome pixels. AVX2 and AVX-512F/BW are selected only when the required state and instructions are available. FMA3 detection is tested. Floating-point contraction stays off to preserve rounding. [Parity tests](../tests/performance_tests.cpp) cover feature masks, all 256 low-byte XCR0 values, unaligned rows, scalar references, alpha, short reads and cancellation. Mask tests simulate feature availability. They do not execute a missing instruction on older hardware.

**0.7.0** · Eligible sequential JPEGs reuse the first component's storage for the BGRA result. Expanding a row backwards avoids overwriting unread samples. Short entropy codes, chroma interpolation and independent rows cost less work. PNG reconstruction and the DEFLATE checksum use integer vector operations. Ordinary 24/32-bit BMP files support strip reads. Eligible PNGs feed rows straight to the same alpha-aware area reducer. This saves the full BGRA intermediate but can still require compressed and inflated buffers. Specialized interlaced, color and recovery paths remain in place.

Decoders using the shared helper limit can borrow at most five extra threads per module. Nested work falls back to the caller when all slots are taken. Folder navigation selects two candidates first and defers the rest of the sort. Speculative adjacent reads on fixed disks wait 25 ms to coalesce rapid changes. Zooming a scan reuses two horizontal interpolation rows and cancels obsolete tiles.

**0.7.1** · A comparison with the previous release caught repeated SIXEL geometry work. The final decoder batches growth and avoids a second scan for metadata. The updater retries transient sharing failures when removing its verified staging directory. Identity and path checks remain in place and unrelated files are preserved.

## Windows x64

[The window test](../tests/p531_window.cpp) starts each real viewer six times, alternating order. Each time it opens the same [Nikon A1000 JPEG](https://img.photographyblog.com/reviews/nikon_coolpix_a1000/sample_images/nikon_coolpix_a1000_04.jpg), zooms in, visits a BMP and PNG, wraps to the JPEG and moves back. Both [generated images](../tests/p531_fixtures.cpp) are 4000 × 3000. Times are medians in milliseconds. Paint includes startup and runs through completion of a synchronous WM_PAINT after the decoded file title appears. Display scan-out and a cold disk cache are outside the measurement.

| Action | 0.6.8 | 0.7.1 |
|---|---:|---:|
| Startup through decoded JPEG title | 762.77 | 261.54 |
| Startup through paint | 805.11 | 303.02 |
| Zoom in | 40.57 | 40.56 |
| Next to BMP | 92.19 | 90.67 |
| Next to PNG | 427.65 | 363.93 |
| Wrap to JPEG | 749.98 | 256.83 |
| Previous to PNG | 425.88 | 366.56 |
| Median peak working set, MiB | 205.96 | 190.85 |

The [COM probe](../tools/thumbnail_com_probe.cpp) uses the actual Explorer DLL through IThumbnailProvider in a fresh process per request. Each cell shows median milliseconds for 0.6.8 → 0.7.1. All 180 requests succeeded. Each image and size had an identical DIB SHA-256 across both builds and all repeats. Explorer's persistent cache and folder drawing are outside this test.

| Source | 96 px | 128 px | 256 px | 512 px | 1024 px |
|---|---:|---:|---:|---:|---:|
| 01.jpg | 5.73 → 5.05 | 6.06 → 5.44 | 134.19 → 91.14 | 135.95 → 92.29 | 248.34 → 143.97 |
| 02.bmp | 64.08 → 21.08 | 66.85 → 21.77 | 68.55 → 23.47 | 72.59 → 27.88 | 87.46 → 38.46 |
| 03.png | 424.23 → 296.28 | 430.75 → 302.03 | 428.31 → 301.89 | 439.33 → 319.39 | 471.55 → 351.77 |

For the Nikon JPEG, time through paint fell by 62% and the return trip from PNG to JPEG took 66% less time. The single zoom-in command stayed close to 41 ms. The maximum measured working set of the COM process across six 256 px requests fell from 85.99 to 6.03 MiB on BMP and from 51.78 to 6.29 MiB on PNG. The JPEG 256 px peak stayed at 12.75 MiB.

## Native core

[The Linux Release harness](../tests/p531_bench.cpp) used GCC 14.2 on an AMD EPYC 9V74 with affinity set to four logical CPUs. Each build ran four fresh processes per input and operation in alternating order. Each process made one first call and five warm calls. The table shows medians of 20 warm calls in ms for 0.6.8 → 0.7.1. Opening includes the transparency check. The thumbnail path uses a seekable memory stream. Both exclude loading the encoded input and hashing the result. The last column shows maximum process RSS for the thumbnail path in MiB including the encoded input.

| Input | Display size in 0.7.1 | Open, ms | 256 px, ms | Thumbnail peak, MiB |
|---|---:|---:|---:|---:|
| Nikon A1000 | 4608 × 3456 | 499.05 → 193.63 | 99.66 → 80.40 | 15.64 → 15.70 |
| S23 JPEG | 8160 × 6120 | 638.04 → 443.29 | 185.37 → 135.16 | 21.99 → 22.02 |
| Gradient BMP | 4000 × 3000 | 29.47 → 21.41 | 62.67 → 13.87 | 117.55 → 37.11 |
| Gradient PNG | 4000 × 3000 | 202.97 → 137.08 | 286.47 → 148.61 | 49.19 → 3.64 |
| PNG RGB | 2048 × 2048 | 70.59 → 55.83 | 69.43 → 58.10 | 26.19 → 8.21 |
| PNG corpus | 2048 × 1641 | 105.27 → 98.69 | 109.23 → 95.41 | 40.99 → 28.46 |
| BMP 1914 | 1914 × 903 | 3.30 → 1.67 | 6.34 → 2.92 | 19.73 → 7.66 |
| WebP | 1686 × 1242 | 137.56 → 136.26 | 152.04 → 140.70 | 15.60 → 15.63 |
| HEIF | 1280 × 720 | 67.11 → 61.71 | 64.88 → 74.16 | 13.32 → 13.36 |
| AVIF | 2048 × 858 | 710.92 → 724.11 | 747.15 → 739.97 | 43.07 → 42.94 |
| JXL | 2268 × 1512 | 127.01 → 132.52 | 129.89 → 132.25 | 63.63 → 63.62 |
| CR2 | 4480 × 6720 | 647.39 → 625.47 | 131.64 → 108.10 | 84.16 → 84.20 |
| SVGZ | 128 × 128 | 20.86 → 20.66 | 20.39 → 21.43 | 6.21 → 6.23 |
| PDF | 1684 × 1191 | 36.09 → 30.94 | 26.13 → 22.31 | 6.38 → 6.46 |
| SIXEL | 600 × 450 | 6.21 → 3.25 | 7.76 → 4.84 | 5.29 → 4.54 |
| RLA | 512 × 512 | 2.46 → 2.48 | 3.86 → 3.82 | 3.89 → 3.95 |
| JPEG 12MP | 4032 × 3024 | 389.65 → 159.89 | 99.24 → 81.18 | 17.37 → 17.45 |
| WebP 10MP | 3648 × 2736 | 380.84 → 396.49 | 382.94 → 396.01 | 87.10 → 87.19 |
| HEIC 12MP preview | 3024 × 4032 | 420.02 → 417.59 | 9.35 → 9.18 | 6.64 → 6.57 |
| HEIC 16MP primary | 3456 × 4608 | 489.27 → 477.33 | 787.95 → 760.29 | 179.74 → 179.77 |
| AVIF 6MP | 3082 × 2048 | 259.96 → 263.13 | 274.75 → 276.82 | 52.91 → 53.02 |
| CR2 24MP | 6000 × 4000 | 389.07 → 388.77 | 50.19 → 46.75 | 32.50 → 32.53 |
| ARW 61MP | 9568 × 6376 | 464.02 → 445.83 | 18.07 → 11.57 | 63.64 → 63.77 |
| WebP 12MP test pattern | 4000 × 3000 | 299.62 → 299.76 | 326.36 → 317.48 | 67.89 → 67.91 |
| AVIF 12MP test pattern | 4000 × 3000 | 1228.72 → 1264.54 | 1436.25 → 1366.29 | 123.45 → 123.41 |

Rendering a 512 × 512 tile of the already decoded 12 MP gradient at a scale of 13001 × 9751 took **2.88 → 1.57 ms**. This isolates raster interpolation and excludes page parsing.

The S23 sample is a quality change. 0.6.8 returned a 4080 × 3060 overview. 0.7.1 returns all 8160 × 6120 pixels under the original 256 MiB decoder limit. Process peak RSS was 75.39 → 224.13 MiB. These two timings represent different output sizes. A separate 0.6.8 reference build with only the JPEG budget increased to 320 MiB produced identical full-resolution bytes. The released 0.6.8 limit was used for timing. The optimization does not remove all size or profile limits.

The 12 MP JPEG opened in 159.89 ms compared with 389.65 ms. The 61 MP Sony ARW thumbnail used 637,685 bytes and took 11.57 ms compared with 18.07 ms. The 12 MP HEIC with a thumbnail item needed only 37,215 bytes and 9.18 ms. The separate 16 MP HEIC without a suitable thumbnail required the primary image and 760.29 ms. The two files have different content and dimensions.

Among the 24 inputs that returned the same display size, 17 had a lower warm median for opening. The thumbnail median fell on 20 of 25 inputs. The largest gains were on JPEG, BMP, PNG and SIXEL. Some samples ran slower. The 1280 × 720 HEIF thumbnail went from 64.88 to 74.16 ms, although that difference did not recur on one CPU. JXL thumbnail medians rose in both runs. The 10 MP WebP was about 4% slower to open and the 12 MP AVIF pattern about 3% slower. The two 12 MP test patterns use FFmpeg testsrc2 as offline test input, encoded as lossy WebP at quality 88 and 8-bit AVIF at CRF 32 with 2 × 2 tiles. They have no embedded previews. The two viewer versions decoded them using only native project code. Decoded pixel hashes, dimensions and alpha flags agreed on every like-for-like measurement.

The 12 MP HEIC preview, 61 MP ARW thumbnail and PDF sample met their respective warm thumbnail goals. The 12 MP JPEG and PNG, 24 MP CR2, and 12 MP WebP and AVIF patterns missed at least one goal. The series does not establish performance for 48 MP HEIC or every encoder and camera.

A separate check restricted both versions to one logical CPU for ten alternating pairs and 50 warm calls per operation. Times in ms follow the same order.

| Input | Open | 256 px |
|---|---:|---:|
| Nikon A1000 | 494.78 → 245.67 | 99.73 → 79.65 |
| HEIF | 71.60 → 70.90 | 74.93 → 73.51 |
| JXL | 330.67 → 324.34 | 328.49 → 342.57 |
| SVGZ | 21.28 → 21.91 | 21.89 → 21.44 |
| SIXEL | 6.99 → 3.35 | 8.06 → 4.85 |
| RLA | 2.73 → 2.79 | 3.63 → 3.84 |

[Machine-readable results](../tests/native_release_stage.json) include input digests, first-call medians, warm medians and p95, bytes read, peak RSS and pixel hashes. Windows results include each window trial and per-size COM medians, maxima, peaks and pixel digests. Differences on individual inputs can reflect noise, caching, image structure and CPU scheduling. The roadmap targets remain goals.

## Regression and scope

- Local Release CTest passed 159 of 159. Linux and Windows qualification, native Windows viewer checks and upgrade tests passed on the same revision. The release audit checked the binaries, embedded artwork and 449 source files. All five published assets were downloaded and verified against the independent plan. The clean tree, main and tag were checked.
- The public compatibility replay matched all 2,736 expected outcomes. 2,711 displayed and 2,711 produced thumbnails. Results include 20 partial decodes, three base layers and two posters. The 25 known negatives comprise nine JXL, six HEIC, five BMP, three GIF, one APNG and one AVIF. The separate professional survey produced 1,038 displays and 1,039 thumbnails across 1,071 inputs.
- Another 1,002 internet cases matched their baseline with 977 readable at five sizes. All 1,689 vector and animation outcomes matched. The specialist comparison matched 1,962 outcomes including one preview and 244 rejections. All 57 pinned specialist samples matched, including 51 successes. All 8,985 thumbnail hashes from 1,797 rows including repeats matched at 96, 128, 256, 512 and 1024 px. Seven displays and seven 256 px thumbnails were also compared byte for byte.
- The WebP checks matched 17,403 frames across 300 animations plus 337 frames from seven certification animations. All 6,125 GIF delays matched. The same 19 visible frames as in 0.6.8 differed from the external reference. APNG covered 905 frames across 97 sequences including 18 recoveries, with a maximum channel difference of one. Nine public AVIF tracks covered 124 frames. Three generated groups covered 300 additional AVIF sequences.
- JPEG tests included 144 coding groups, 400 header-gap variants and 63 JPEG XT SDR bases. TIFF dispatch matched 3,412 cases and rejected 237 malformed cases. 40 JPEG 2000 checks were exact. Another 900 scientific and 1,200 analytic test images matched expected pixels.
- Collections overlap. Synthetic images, repeated paths, sizes and frames do not count as unique real files. The long-term 50,000-file target remains unverified. Existing [specialist format limitations](P5_30_NATIVE_SPECIALIST.md#known-limits) still apply. The product uses the project's own native C++ decoders. External tools used as test references are excluded from the distribution.
