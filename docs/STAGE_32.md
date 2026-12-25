# Stage 32 · Classic Photo Viewer UI 1.2.1

This release covers 1.1.9 through 1.2.1 in one native C++23 codebase. The shipping targets are Windows x64 (AMD64), Windows ARM64 and macOS on Apple silicon (arm64). The common registry grew from 222 to 229 suffixes. The viewer selects a decoder from the file contents. The extensions also participate in folder navigation, Windows file filters and associations, Explorer thumbnail registration and the macOS bundle.

## 1.1.9 · Camera photos

| Suffix | Reading the image | Thumbnail path |
| --- | --- | --- |
| CAM | Read the big-endian Casio QV directory. Decode the image record in QV-5000SX files. Reconstruct the three separate scans and two quantizers from QV-10 series files for the built-in JPEG decoder. | Reduced IDCT for the larger JPEG record. The QV-11 file retains its 480 × 240 coded sample grid. |
| ARI | Read a single packed ALEXA frame with the ARRI byte marker, version 3 and packing 66. Unpack two 12-bit Bayer codes per three bytes. Use the camera gains and black level. | Reduce Bayer cells before creating a display bitmap. |
| STI | Decode the full big-endian, single-tile 16-bit GRBG sensor plane on Sinarback eVolution files. Keep the sensor orientation independent of that of the first RGB strip. | Seek directly to the tail directory and a sufficiently large RGB strip. Use the sensor for larger requests within the shell budget. |

The sensor renderer estimates exposure and colour. It preserves the input codes. It has no manufacturer colour profiles, ARRI production look processing or calibrated Sinar workflow. Support is scoped to the checked layouts. ARI support is for individual still frames only. Other programs also use the suffixes CAM and STI for unrelated data.

## 1.2.0 · Specialist images

* **ACR** and related DCM files. Recognize preamble-free ACR-NEMA data, including implicit headers in either byte order. Read packed little-endian 12-bit monochrome samples and LibIDO 8-bit, 16-bit, RGB24 and volume layouts. LibIDO stores the axes in the opposite order. Page Up and Page Down load the selected slice. The viewer is for visual inspection, without medical calibration.
* **PGX**. Read one signed or unsigned component, 1–32 significant bits, ML or LM byte order. The display mapping uses the declared precision. The thumbnail path reduces decoded rows directly.
* **SUN** and **IW44**. Verified aliases for Sun raster and the existing DjVu wavelet reader. The latter retains the viewer's preview status and wavelet rendering limits.

The audit still has unresolved entries. BAY, CAP, K25, OBM, PTX, PXN and RWZ remain outside this release without verified camera data and implementable profiles. A metadata-only EIP fixture could not establish support for an actual embedded sensor file. No association was added for these entries.

## 1.2.1 · Thumbnails and animation

AMD64 uses SSE2 to accumulate opaque BGR and BGRX columns for complete reduction boxes. The fractional edges keep integer weights until the final division. Partial bands and alpha keep the original streaming integrator. The comparison with the scalar path includes padded rows, bottom-up images, non-integral ratios and boundaries between input batches.

GIF reads several LZW codes per refill and expands common short dictionary strings with bounded loads and stores. A full 256-entry palette needs no second scan of byte indices. APNG passes the validated frame stream to the PNG reader without rebuilding a large IDAT. The original chunk CRCs, zlib checksum, dimensions and row filters remain checked. AMD64 tests alpha in groups for APNG and WebP. Mixed coverage keeps the original integer blend arithmetic. Frame order, delays and disposal semantics are unchanged.

VP8L uses a bounded bit reservoir. Codes up to nine bits can be resolved in one table lookup. The exact code length must fit the remaining input, even when the final lookup straddles the last byte. The tables occupy at most 320 KiB per entropy image. Longer codes and heavily partitioned images use canonical decoding. Without a colour cache, backward references can grow from non-overlapping copies of the decoded prefix. With a cache, every emitted colour still updates it in order.

## New inputs and checks

The [sample manifest](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/dbabd410f641af3e88204f849385e5aef2f26eea56b96839e3127c46dc3ccf92/docs/STAGE_32_SAMPLES.csv) records 159 public source paths and 135 distinct SHA-256 values. The generated wavelet samples below are separate. The Linux AMD64 replay decoded the images and requested 64, 128, 256, 512 and 1,024 pixel thumbnails. Test-only software used for comparison is absent from the product.

| Source | Result |
| --- | --- |
| [raw.pixls.us](https://raw.pixls.us/) 4140 and 4141 | QV-11 at 480 × 240 and QV-5000SX at 1,280 × 960. Both primary images decoded and all ten thumbnail requests succeeded. |
| raw.pixls.us 3497 | ARRI ALEXA Mini at 3,424 × 2,202 from the packed sensor. |
| raw.pixls.us 6942 | Sinarback eVolution 75 at 4,992 × 6,668 from the 16-bit tile. The 256 px request read 1,694,560 bytes including metadata out of 71,632,961. The earlier sensor-only path under development read 66,708,496 bytes. The 1,024 px request used sensor data. |
| [GDCMData](https://github.com/malaterre/GDCMData) | 16 legacy medical paths, including two volumes of 262 and 110 slices. Every slice was visited. The checks covered the original rows and columns, RGB and little- and big-endian data. |
| [OpenJPEG test data](https://github.com/uclouvain/openjpeg-data) | 138 PGX files containing 115 distinct bitstreams at 4, 8 and 12 bits. All decoded channels agreed with an independent integer mapping for every pixel. Additional generated cases cover signed and unsigned depths through 32 bits. |
| [Pillow raster fixture](https://github.com/python-pillow/Pillow/blob/main/Tests/images/hopper.ras) | The 128 × 128 Sun raster was tested under the SUN extension. |
| Generated IW44 controls | A 213 × 259 colour image and a monochrome image were encoded independently. Standalone PM44 and BM44 forms matched both display and 256 px preview hashes of the corresponding DjVu files. All five thumbnail sizes worked. |

One or two camera samples per family establish support for those profiles only. The comparison with the embedded Sinar view checked orientation and structure. These tests cannot establish calibrated RAW colour accuracy or compatibility with every camera using the same suffix.

## Release qualification

[Development revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1b440202d0dd30787b31fe65e5b49a2819d8eaf18d3a1e41db2f66f34f21cd61) · [Windows and Linux tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51803566157) · [Windows source rebuilds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51803566159)

[Apple silicon tests and installer](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51805129207) used the [same sources](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/147176cd9a44063a3b877d40ede9252680b9731a0445f7ca5c6783ee0c26d098) on macOS 26, targeting macOS 15. The original macOS 15 queue did not supply a machine in time. Only the workflow changed for the repeat.

| Runner | Registered tests | Failed | Skipped |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 182 | 0 | 0 |
| Windows ARM64 | 182 | 0 | 0 |
| macOS arm64 | 177 | 0 | 0 |
| Linux x86-64 | 176 | 0 | 0 |
| Linux ARM64 | 176 | 0 | 0 |
| **Total executions** | **893** | **0** | **0** |

All three platform-specific source trees were built independently. The Windows package checks inspect the AMD64 and ARM64 PE machine types. The 1.1.8 updater selection logic chose the correct installer for each Windows architecture and rejected an update to the same version. The macOS package check inspects application and extension versions and Mach-O targets. The Windows EXE filenames remain compatible with the updater. The architecture is shown in each release asset label.

The macOS PKG is unsigned and the app is ad hoc signed without Apple notarization. Gatekeeper or local Finder policy can prevent installation or Quick Look activation. These hosted tests do not prove installation under every desktop policy.

### Offline and public replay

These additional checks ran on Linux x86-64. The sets overlap. Some include deliberately invalid or unsupported data. A matching rejection counts toward compatibility, but does not count as an opened file.

| Suite | Result |
| --- | --- |
| General compatibility | The reference outcomes matched on all 2,736 inputs. 2,718 were readable and 18 were known failures. The animation probe visited 12,123 frames. A separate set of 1,002 inputs matched at five thumbnail sizes, with 979 readable including partial images and posters. Another public set retained 257 readable and 16 expected rejections. |
| Professional and scientific | 1,071 inputs produced 1,038 displays and 1,039 thumbnails. Image and thumbnail results for 1,962 specialist files matched 1.1.8. Five-size thumbnail checks covered another 1,797 cases. Further coverage included 1,200 specialist pixel cases, 900 scientific and medical cases, 63 JPEG XT base images with thumbnails, 40 JP2 checks and 102 X3F and SRF files. |
| Raster and HDR | 144 JPEG groups, 3,412 exact TIFF matches and 237 malformed TIFF rejections. 2,100 generated rasters checked for display and two thumbnail sizes. JPEG XR suites included 66 linear images. Other checks covered ICC and transfer ramps, EXR B44, B44A, DWAA and DWAB, multipart and deep data, ACES and exchange primaries. |
| Animation | 135 GIF and 100 APNG playback logs matched. Three suites of 100 AVIS sequences and a 72-frame streaming test passed pixel and timing checks. The WebP checks covered 300 animations with 17,403 frames and seven additional YTLR animations with 337 frames. |
| Documents and layered art | 668 inputs retained 421 displays and 422 thumbnails. The page and viewport replay across 232 PDF, DjVu and XPS inputs matched 1.1.8, including the known failures. Another 120 PDF inputs retained their image and thumbnail results. Additional replays covered 536 layered documents and 17 Procreate files. |
| Additional formats | 109 public historical files, 100 MIFF and 100 QTIF cases, and 100 CALS Type 1 round trips. The CALS comparison uses the reference palette's black and white polarity. Twelve HEIC, twelve AVIF and twelve JPEG XL pairs retained their image and thumbnail fingerprints. |
| Vectors and motion | 1,689 files. 1,573 opened with thumbnails. The player visited 76,479 frames across 368 sequences. |

## Real animated WebP inputs on AMD64

This additional Linux test used an AMD EPYC 9V74 with the process restricted to two logical CPUs. It used all 300 [public WebP inputs](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1b440202d0dd30787b31fe65e5b49a2819d8eaf18d3a1e41db2f66f34f21cd61/tests/p52_webp.csv) in manifest order. Each group of 15 ran in the order 1.1.8, 1.2.1, 1.2.1, 1.1.8. Each process read the source into memory before timing. The first measurement called the thumbnail decoder at 256 px. The second prepared playback and advanced through one complete cycle including presentation to the in-memory canvas and player teardown. It excludes UI painting and waiting for frame delays. Thumbnail fingerprints, frame counts, sampled frame bytes and delays agreed across runs. A separate untimed replay compared every frame pixel and delay to an independent decoder.

Each time is the mean of the two passes. Negative changes mean less time. These timings reflect the sample mix on a shared Linux host. For Windows see the native CPV-2 measurements below.

| Task | Total seconds, 1.1.8 | Total seconds, 1.2.1 | Change | Median per file, ms, 1.1.8 → 1.2.1 |
| --- | ---: | ---: | ---: | ---: |
| 300 thumbnails | 3.826 | 3.733 | -2.5% | 11.560 → 11.235 |
| 17,403 frames | 94.628 | 89.066 | -5.9% | 217.639 → 222.654 |

## Animation and thumbnail rendering

Times in microseconds, 1.1.8 → 1.2.1. Lower is better. Both versions ran the same [timing code](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1b440202d0dd30787b31fe65e5b49a2819d8eaf18d3a1e41db2f66f34f21cd61/tests/stage28_render.cpp) on the same host in old, new, new, old order. Each entry averages two process medians after a warm-up. Every displayed pixel contributed to the verification hash outside the timed intervals. Sequence fingerprints agreed across the four runs on each system. These tests exclude file I/O, entropy decoding, display uploads, scheduling and monitor refresh.

### Changing frames

Each process advanced 32 frames and recorded the last 31 execution times. APNG used three different 1280 × 720 full-size SOURCE frames with PREVIOUS disposal and loop resets. The Lottie solid layer changed position on a 512 × 512 canvas. SVG translated 16 quadratic paths on the same canvas size. Direct APNG presentation reuses the existing pixel buffers. Sub-microsecond results primarily reflect control flow and timer resolution. Where the measured time rounded to zero the percentage is omitted.

| Platform | APNG playback | Lottie motion | SVG motion |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.100 → 0.100 (+0.00%) | 413.700 → 405.400 (-2.01%) | 873.200 → 861.400 (-1.35%) |
| Windows ARM64 | 0.150 → 0.100 (-33.33%) | 225.450 → 228.150 (+1.20%) | 765.700 → 769.450 (+0.49%) |
| macOS Apple silicon (arm64) | 0.271 → 0.230 (-15.31%) | 146.229 → 137.688 (-5.84%) | 507.750 → 495.834 (-2.35%) |

### Canvas, holds and thumbnails

The six historical cases use nine measured samples per process. The APNG canvas test copies into an independent canvas, even when the source is full-size. GIF uses an opaque palette frame. WebP overlays a mixed-alpha patch on a base frame. Lottie and SVG advance the clock through fixed positions. These hold times illustrate avoided work and do not predict continuous motion. The SVG thumbnail case parses and renders a fresh 128-pixel image.

| Platform | GIF | APNG canvas | WebP | Lottie hold | SVG hold | SVG thumbnail |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 354.450 → 278.350 (-21.47%) | 139.250 → 137.250 (-1.44%) | 427.400 → 349.650 (-18.19%) | 0.100 → 0.100 (+0.00%) | 0.000 → 0.050 (timer limit) | 174.950 → 171.200 (-2.14%) |
| Windows ARM64 | 2165.750 → 293.800 (-86.43%) | 128.650 → 121.650 (-5.44%) | 443.400 → 500.150 (+12.80%) | 0.100 → 0.100 (+0.00%) | 0.100 → 0.050 (-50.00%) | 220.150 → 221.450 (+0.59%) |
| macOS Apple silicon (arm64) | 1281.458 → 257.541 (-79.90%) | 124.666 → 105.521 (-15.36%) | 300.062 → 307.542 (+2.49%) | 0.375 → 0.771 (+105.733%) | 0.104 → 0.042 (-59.62%) | 106.292 → 106.459 (+0.16%) |

### Opaque thumbnail reduction

The 12 MP cases reduce 4,000 × 3,000 rows to 256 × 192 using the shell area filter. The timing includes accumulator setup and filtering of padded BGR and BGRX rows. It excludes decoding and IO. Lower times in microseconds are better.

| Platform | BGR | BGRX |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 6931.500 → 5047.000 (-27.19%) | 6288.000 → 5316.450 (-15.45%) |
| Windows ARM64 | 4167.750 → 4155.650 (-0.29%) | 4201.400 → 4291.550 (+2.15%) |
| macOS Apple silicon (arm64) | 4914.583 → 3172.959 (-35.44%) | 2555.541 → 4619.062 (+80.75%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.1.8 → 1.2.1 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 73.53 → 62.28 | 61.60 → 63.54 | 69.33 → 69.22 |
| Windows ARM64 | 65.21 → 56.30 | 54.46 → 54.47 | 56.50 → 79.03 |
| macOS arm64 | 538.83 → 283.37 | 401.46 → 352.09 | 727.98 → 684.86 |

The native 1.2.1 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.88 | 7.92 | 7.92 | 942.184 |
| Windows ARM64 | 9.37 | 9.41 | 9.41 | 682.396 |
| macOS arm64 | 6.33 | 6.33 | 6.33 | 374.809 |

## Binary sizes

KiB, 1.1.8 → 1.2.1. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6612.5 → 6642.0 | 4551.0 → 4579.0 | 12634.0 → 12693.5 | 457.5 → 458.5 |
| Windows ARM64 | 6169.0 → 6193.5 | 4123.5 → 4146.0 | 11749.0 → 11797.5 | 457.0 → 458.0 |
| macOS arm64 | 5453.0 → 5798.9 | 4900.1 → 5244.7 | 5416.9 → 5581.0 | — |

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.1.8 ports tree at [a9b100e](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/a9b100e3338f63a151558ab28f2bb5ba6c405edb5fb3b6f245de5e95765f1e2c). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.1.8, 1.2.1, 1.2.1, 1.1.8. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.2.1 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 11547.95 → 12700.44 (+10.0%) | 14193.38 → 15622.99 (+10.1%) | 27832.65 → 38742.34 (+39.2%) | 12872.45 → 14496.06 (+12.6%) |
| Windows ARM64 | 13211.70 → 14377.26 (+8.8%) | 14959.21 → 16321.34 (+9.1%) | 28352.89 → 52732.54 (+86.0%) | 14438.31 → 16581.40 (+14.8%) |
| macOS Apple silicon (arm64) | 15467.69 → 16254.14 (+5.1%) | 18996.01 → 20146.99 (+6.1%) | 37428.40 → 35802.99 (-4.3%) | 17236.20 → 17895.27 (+3.8%) |

## Per-case results

### Windows x64 (AMD64)

[Actions run 51803566157](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51803566157) · AMD EPYC 9V74 80-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 12731.7, 14514.1, 14478.0, 13013.2.
Peak working set in MiB for the entire benchmark in that order was 584.4, 584.0, 584.1, 584.0. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.1.8 | Median 1.2.1 | Time change | p95 1.1.8 | p95 1.2.1 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 56.11 | 57.30 | +2.1% | 58.38 | 69.93 |
| JPEG 24 MP progressive | 209.43 | 205.03 | -2.1% | 224.78 | 212.97 |
| JPEG 48 MP baseline | 149.22 | 149.77 | +0.4% | 159.73 | 169.48 |
| PNG 4 MP RGB | 17.10 | 17.15 | +0.3% | 17.19 | 17.28 |
| PNG 12 MP RGBA | 72.12 | 71.62 | -0.7% | 72.64 | 71.78 |
| WebP 4 MP lossless | 29.16 | 7.66 | -73.7% | 32.16 | 7.74 |
| WebP 12 MP lossy | 270.17 | 269.59 | -0.2% | 274.56 | 272.92 |
| HEIC 12 MP 8-bit | 262.16 | 245.52 | -6.3% | 264.27 | 248.72 |
| HEIC 48 MP 10-bit | 998.94 | 937.40 | -6.2% | 1010.47 | 948.73 |
| AVIF 4 MP 8-bit | 286.86 | 284.16 | -0.9% | 299.36 | 287.58 |
| AVIF 12 MP 10-bit | 967.95 | 967.73 | -0.0% | 974.32 | 981.06 |
| JPEG XL 12 MP lossy | 186.12 | 186.58 | +0.2% | 186.50 | 188.65 |
| JPEG XL 24 MP lossless | 655.67 | 669.05 | +2.0% | 661.83 | 678.87 |
| BMP 12 MP | 7.89 | 8.08 | +2.4% | 7.93 | 8.84 |
| BMP 48 MP | 31.74 | 30.97 | -2.4% | 33.70 | 31.76 |
| JPEG 256 px | 19.24 | 19.20 | -0.2% | 19.35 | 19.37 |
| PNG 256 px | 62.17 | 63.03 | +1.4% | 64.22 | 70.91 |
| WebP 256 px | 280.45 | 278.75 | -0.6% | 283.18 | 312.34 |
| HEIC 256 px | 253.76 | 259.20 | +2.1% | 275.63 | 268.73 |
| AVIF 256 px | 290.21 | 286.51 | -1.3% | 294.09 | 292.94 |
| JPEG XL 256 px | 192.56 | 192.07 | -0.3% | 202.60 | 199.12 |
| GIF 256 px | 2.02 | 2.01 | -0.3% | 2.06 | 2.04 |
| Animated WebP 256 px | 28.36 | 14.08 | -50.4% | 28.53 | 14.13 |
| APNG 256 px | 10.93 | 10.59 | -3.1% | 12.77 | 11.80 |
| BMP 256 px | 10.17 | 8.03 | -21.1% | 10.27 | 8.40 |
| GIF 800 x 600 | 6.36 | 6.18 | -2.8% | 6.51 | 6.33 |
| Animated WebP 1080p | 144.38 | 57.81 | -60.0% | 149.76 | 58.11 |
| APNG 1080p | 61.53 | 58.62 | -4.7% | 62.90 | 59.59 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 69.5005 ms
200 MP, 600004112 bytes, peak read 480000, 256px 113.594 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 478.659 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 248.899 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51803566157](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51803566157) · Cobalt 100 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 14424.0, 16582.1, 16580.7, 14452.7.
Peak working set in MiB for the entire benchmark in that order was 590.2, 591.8, 587.8, 589.1. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.1.8 | Median 1.2.1 | Time change | p95 1.1.8 | p95 1.2.1 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 68.11 | 67.33 | -1.1% | 68.71 | 67.51 |
| JPEG 24 MP progressive | 165.99 | 166.15 | +0.1% | 169.38 | 170.69 |
| JPEG 48 MP baseline | 141.29 | 135.83 | -3.9% | 144.83 | 143.81 |
| PNG 4 MP RGB | 9.24 | 9.30 | +0.7% | 9.82 | 9.55 |
| PNG 12 MP RGBA | 70.23 | 70.26 | +0.0% | 71.16 | 70.86 |
| WebP 4 MP lossless | 27.75 | 7.33 | -73.6% | 27.81 | 7.35 |
| WebP 12 MP lossy | 218.02 | 217.66 | -0.2% | 221.22 | 219.58 |
| HEIC 12 MP 8-bit | 259.99 | 259.68 | -0.1% | 260.51 | 265.97 |
| HEIC 48 MP 10-bit | 977.39 | 975.01 | -0.2% | 983.43 | 984.86 |
| AVIF 4 MP 8-bit | 261.90 | 263.08 | +0.4% | 262.53 | 265.86 |
| AVIF 12 MP 10-bit | 888.06 | 889.90 | +0.2% | 897.07 | 894.01 |
| JPEG XL 12 MP lossy | 172.05 | 172.26 | +0.1% | 172.46 | 172.73 |
| JPEG XL 24 MP lossless | 443.99 | 445.34 | +0.3% | 447.99 | 448.09 |
| BMP 12 MP | 5.47 | 5.67 | +3.6% | 5.71 | 6.02 |
| BMP 48 MP | 22.39 | 23.07 | +3.0% | 23.05 | 24.09 |
| JPEG 256 px | 20.84 | 21.25 | +2.0% | 20.93 | 21.38 |
| PNG 256 px | 78.63 | 77.67 | -1.2% | 78.79 | 77.77 |
| WebP 256 px | 230.01 | 223.51 | -2.8% | 232.22 | 226.82 |
| HEIC 256 px | 284.41 | 284.40 | -0.0% | 284.96 | 285.33 |
| AVIF 256 px | 267.06 | 267.97 | +0.3% | 267.78 | 268.13 |
| JPEG XL 256 px | 177.74 | 178.55 | +0.5% | 179.43 | 179.57 |
| GIF 256 px | 1.47 | 1.41 | -3.8% | 1.51 | 1.50 |
| Animated WebP 256 px | 30.64 | 14.59 | -52.4% | 30.92 | 14.91 |
| APNG 256 px | 9.24 | 8.88 | -3.9% | 9.53 | 8.99 |
| BMP 256 px | 8.45 | 8.16 | -3.4% | 8.94 | 8.34 |
| GIF 800 x 600 | 11.85 | 4.68 | -60.5% | 12.07 | 4.95 |
| Animated WebP 1080p | 110.78 | 46.34 | -58.2% | 111.55 | 46.48 |
| APNG 1080p | 40.72 | 38.35 | -5.8% | 42.44 | 39.03 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 64.7397 ms
200 MP, 600004112 bytes, peak read 480000, 256px 79.2374 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 227.221 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 113.633 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51805129207](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51805129207) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 14202.8, 19846.0, 15944.5, 20269.6.
Peak working set in MiB for the entire benchmark in that order was 1108.1, 1113.7, 1113.2, 1112.9. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.1.8 | Median 1.2.1 | Time change | p95 1.1.8 | p95 1.2.1 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 63.51 | 74.78 | +17.7% | 73.50 | 81.91 |
| JPEG 24 MP progressive | 166.81 | 174.45 | +4.6% | 179.45 | 183.30 |
| JPEG 48 MP baseline | 111.54 | 130.96 | +17.4% | 128.75 | 138.48 |
| PNG 4 MP RGB | 8.18 | 7.05 | -13.9% | 8.62 | 9.75 |
| PNG 12 MP RGBA | 91.58 | 99.39 | +8.5% | 100.41 | 106.02 |
| WebP 4 MP lossless | 16.14 | 5.62 | -65.2% | 18.62 | 7.63 |
| WebP 12 MP lossy | 142.43 | 127.55 | -10.4% | 154.58 | 151.11 |
| HEIC 12 MP 8-bit | 228.88 | 228.57 | -0.1% | 262.91 | 437.84 |
| HEIC 48 MP 10-bit | 913.70 | 876.39 | -4.1% | 1012.72 | 968.78 |
| AVIF 4 MP 8-bit | 245.59 | 254.30 | +3.5% | 291.51 | 331.51 |
| AVIF 12 MP 10-bit | 853.73 | 829.10 | -2.9% | 922.01 | 987.59 |
| JPEG XL 12 MP lossy | 132.19 | 133.89 | +1.3% | 166.57 | 144.30 |
| JPEG XL 24 MP lossless | 536.27 | 531.90 | -0.8% | 726.61 | 630.80 |
| BMP 12 MP | 4.62 | 3.75 | -18.8% | 7.53 | 4.08 |
| BMP 48 MP | 14.36 | 13.77 | -4.1% | 17.03 | 16.59 |
| JPEG 256 px | 21.41 | 18.90 | -11.7% | 25.48 | 19.99 |
| PNG 256 px | 102.98 | 88.12 | -14.4% | 116.96 | 102.65 |
| WebP 256 px | 131.03 | 115.03 | -12.2% | 137.51 | 151.03 |
| HEIC 256 px | 198.93 | 237.07 | +19.2% | 221.97 | 318.63 |
| AVIF 256 px | 241.16 | 273.11 | +13.2% | 299.28 | 316.73 |
| JPEG XL 256 px | 121.60 | 125.05 | +2.8% | 138.82 | 165.81 |
| GIF 256 px | 1.51 | 0.90 | -40.2% | 1.96 | 1.07 |
| Animated WebP 256 px | 17.97 | 11.86 | -34.0% | 21.85 | 16.33 |
| APNG 256 px | 9.83 | 9.89 | +0.6% | 12.24 | 12.66 |
| BMP 256 px | 4.15 | 5.75 | +38.8% | 5.16 | 6.57 |
| GIF 800 x 600 | 8.56 | 6.11 | -28.6% | 10.87 | 7.99 |
| Animated WebP 1080p | 60.91 | 65.92 | +8.2% | 77.75 | 127.16 |
| APNG 1080p | 46.96 | 72.51 | +54.4% | 56.72 | 79.52 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 34.1807 ms
200 MP, 600004112 bytes, peak read 480000, 256px 43.3395 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 144.401 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 73.8486 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The [same Apple silicon runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51805129207) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.2.1, 1.1.8, 1.1.8, 1.2.1 order were 22400.8, 21164.5, 20408.0, 23767.7. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 18977.31 → 20633.33 (+8.7%) | 23174.31 → 25292.77 (+9.1%) | 38713.21 → 51891.45 (+34.0%) | 20786.27 → 23084.24 (+11.1%) |

| Case | Median 1.1.8 | Median 1.2.1 | Time change | p95 1.1.8 | p95 1.2.1 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 45.08 | 44.42 | -1.4% | 46.61 | 46.67 |
| JPEG 24 MP progressive | 116.11 | 122.02 | +5.1% | 125.70 | 125.95 |
| JPEG 48 MP baseline | 113.61 | 93.81 | -17.4% | 127.64 | 105.33 |
| PNG 4 MP RGB | 7.60 | 6.40 | -15.8% | 9.77 | 7.23 |
| PNG 12 MP RGBA | 78.44 | 76.91 | -1.9% | 85.87 | 87.47 |
| WebP 4 MP lossless | 12.32 | 5.68 | -53.8% | 14.26 | 6.81 |
| WebP 12 MP lossy | 103.83 | 105.03 | +1.2% | 107.63 | 111.74 |
| HEIC 12 MP 8-bit | 173.80 | 179.77 | +3.4% | 190.59 | 217.37 |
| HEIC 48 MP 10-bit | 637.37 | 618.10 | -3.0% | 719.72 | 650.69 |
| AVIF 4 MP 8-bit | 174.66 | 186.55 | +6.8% | 183.23 | 198.88 |
| AVIF 12 MP 10-bit | 604.41 | 624.89 | +3.4% | 738.30 | 738.08 |
| JPEG XL 12 MP lossy | 107.83 | 95.98 | -11.0% | 112.21 | 112.79 |
| JPEG XL 24 MP lossless | 432.49 | 457.40 | +5.8% | 643.80 | 501.31 |
| BMP 12 MP | 3.49 | 2.89 | -16.9% | 3.66 | 3.27 |
| BMP 48 MP | 13.50 | 12.38 | -8.3% | 15.74 | 13.95 |
| JPEG 256 px | 18.81 | 16.68 | -11.3% | 20.83 | 17.21 |
| PNG 256 px | 83.86 | 82.70 | -1.4% | 84.46 | 85.70 |
| WebP 256 px | 94.89 | 102.04 | +7.5% | 96.34 | 105.64 |
| HEIC 256 px | 164.05 | 160.34 | -2.3% | 172.32 | 181.62 |
| AVIF 256 px | 164.67 | 176.01 | +6.9% | 180.46 | 184.49 |
| JPEG XL 256 px | 102.55 | 100.32 | -2.2% | 111.77 | 104.87 |
| GIF 256 px | 0.96 | 0.77 | -20.4% | 1.01 | 0.78 |
| Animated WebP 256 px | 13.18 | 10.11 | -23.3% | 14.16 | 10.39 |
| APNG 256 px | 8.73 | 8.18 | -6.3% | 8.99 | 8.36 |
| BMP 256 px | 4.93 | 3.85 | -21.8% | 5.05 | 4.82 |
| GIF 800 x 600 | 8.10 | 4.39 | -45.8% | 8.72 | 5.26 |
| Animated WebP 1080p | 58.22 | 46.17 | -20.7% | 69.59 | 53.12 |
| APNG 1080p | 44.77 | 43.24 | -3.4% | 50.08 | 48.87 |

## Interpreting the measurements

On Windows AMD64 the 256 px animated WebP thumbnail fell from 28.36 to 14.08 ms and the BMP thumbnail from 10.17 to 8.03 ms. Animated WebP at 1080p took 144.38 → 57.81 ms, APNG 61.53 → 58.62 ms and GIF 6.36 → 6.18 ms. The PNG and HEIC thumbnail medians increased by 1.4% and 2.1%. The 300 public WebP files on Linux AMD64 took 5.9% less total playback time, while their median playback time per file increased by 2.3%. Format mix and individual files matter.

Apple silicon animation throughput changed by −4.3% and +34.0% in the two test orders. The APNG median moved from 46.96 to 72.51 ms in the first comparison and from 44.77 to 43.24 ms in the repeat. The virtual M1 host showed substantial variation even for the same binary. These measurements do not establish a consistent gain for Mac animation. Both thumbnail scores improved. The geometric mean of warm-file times on macOS changed by -5.4% for photos and -0.9% for thumbnails (summed times -0.5% and -0.1%) in the baseline-first pass and -6.0% for photos and -3.0% for thumbnails (summed times -1.1% and -1.9%) in the reverse pass. Negative changes indicate a shorter wait.

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51805129207) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.1.8, 1.2.1, 1.2.1, 1.1.8 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.1.8 sum (ms) | 1.2.1 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 2576.42 | 2564.32 | -5.4% |
| 96 px | 10 | 684.74 | 667.07 | +3.6% |
| 128 px | 10 | 670.44 | 678.75 | +0.6% |
| 256 px | 10 | 687.12 | 677.71 | +0.3% |
| 512 px | 10 | 689.52 | 706.64 | -6.4% |
| 1024 px | 10 | 741.24 | 737.70 | -2.3% |
| All thumbnails | 50 | 3473.05 | 3467.86 | -0.9% |

Maximum individual process peak RSS in execution order (MiB) was 381.7, 383.1, 381.8, 383.1. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.1.8 → 1.2.1 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 44.37 → 47.06 | 19.09 → 18.93 | 17.13 → 16.60 | 16.85 → 17.01 | 27.13 → 27.54 | 51.21 → 47.94 |
| JPEG 24 MP progressive | 138.83 → 135.53 | — | — | — | — | — |
| JPEG 48 MP baseline | 89.22 → 87.57 | — | — | — | — | — |
| PNG 4 MP RGB | 6.13 → 5.77 | — | — | — | — | — |
| PNG 12 MP RGBA | 77.53 → 77.12 | 76.68 → 81.14 | 75.51 → 84.30 | 80.28 → 82.54 | 81.64 → 91.80 | 89.77 → 99.08 |
| WebP 4 MP lossless | 12.16 → 5.86 | — | — | — | — | — |
| WebP 12 MP lossy | 119.39 → 99.70 | 111.28 → 102.14 | 109.28 → 102.07 | 114.98 → 109.97 | 107.67 → 106.42 | 113.92 → 105.32 |
| HEIC 12 MP 8-bit | 169.96 → 169.46 | 173.10 → 165.22 | 174.00 → 163.74 | 169.57 → 162.80 | 163.13 → 168.53 | 171.33 → 169.74 |
| HEIC 48 MP 10-bit | 657.40 → 620.21 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 165.62 → 175.84 | 180.69 → 175.95 | 171.19 → 178.37 | 180.57 → 177.12 | 172.89 → 178.14 | 175.35 → 173.90 |
| AVIF 12 MP 10-bit | 565.81 → 554.14 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 95.81 → 95.91 | 96.38 → 96.89 | 95.20 → 105.83 | 95.00 → 100.74 | 102.80 → 104.14 | 97.92 → 102.89 |
| JPEG XL 24 MP lossless | 390.64 → 446.81 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.78 → 1.20 | 0.81 → 0.67 | 0.86 → 0.97 | 3.26 → 1.72 | 0.52 → 0.50 |
| Animated WebP 1080p | — | 13.08 → 10.60 | 13.12 → 10.77 | 14.84 → 11.00 | 14.12 → 11.65 | 15.40 → 13.18 |
| APNG 1080p | — | 8.67 → 8.60 | 8.74 → 8.65 | 8.64 → 8.80 | 9.88 → 9.90 | 10.78 → 10.99 |
| BMP 12 MP | 8.41 → 8.66 | 4.98 → 6.39 | 5.45 → 7.75 | 5.52 → 6.77 | 7.00 → 6.79 | 15.05 → 14.14 |
| BMP 48 MP | 35.16 → 34.68 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51805129207) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.2.1, 1.1.8, 1.1.8, 1.2.1 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.1.8 sum (ms) | 1.2.1 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 2925.73 | 2894.57 | -6.0% |
| 96 px | 10 | 828.22 | 811.55 | -3.7% |
| 128 px | 10 | 792.91 | 749.84 | -11.3% |
| 256 px | 10 | 745.29 | 766.07 | +2.9% |
| 512 px | 10 | 813.58 | 801.17 | -6.8% |
| 1024 px | 10 | 859.37 | 833.91 | +4.9% |
| All thumbnails | 50 | 4039.38 | 3962.53 | -3.0% |

Maximum individual process peak RSS in execution order (MiB) was 381.8, 383.1, 383.1, 381.9. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.1.8 → 1.2.1 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 48.63 → 56.79 | 19.64 → 18.56 | 16.72 → 18.39 | 17.41 → 18.39 | 26.62 → 32.11 | 51.51 → 54.98 |
| JPEG 24 MP progressive | 151.47 → 146.11 | — | — | — | — | — |
| JPEG 48 MP baseline | 142.94 → 119.80 | — | — | — | — | — |
| PNG 4 MP RGB | 7.82 → 8.47 | — | — | — | — | — |
| PNG 12 MP RGBA | 82.05 → 92.37 | 83.54 → 97.56 | 98.31 → 81.36 | 87.33 → 91.93 | 108.24 → 96.70 | 103.57 → 101.55 |
| WebP 4 MP lossless | 12.91 → 5.83 | — | — | — | — | — |
| WebP 12 MP lossy | 100.52 → 103.11 | 109.55 → 121.28 | 111.07 → 113.56 | 108.06 → 120.83 | 108.44 → 117.75 | 109.48 → 135.71 |
| HEIC 12 MP 8-bit | 195.74 → 210.76 | 228.66 → 228.35 | 217.49 → 201.82 | 198.89 → 203.02 | 231.31 → 224.87 | 225.90 → 202.58 |
| HEIC 48 MP 10-bit | 723.00 → 684.47 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 175.42 → 197.97 | 244.99 → 194.98 | 207.87 → 197.30 | 186.83 → 193.50 | 192.09 → 184.23 | 202.10 → 186.16 |
| AVIF 12 MP 10-bit | 606.19 → 623.83 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 122.92 → 104.56 | 107.70 → 122.92 | 106.16 → 109.34 | 111.34 → 107.93 | 106.79 → 111.22 | 117.70 → 106.91 |
| JPEG XL 24 MP lossless | 508.05 → 497.68 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.63 → 0.67 | 0.84 → 0.61 | 0.91 → 1.38 | 1.76 → 1.26 | 0.47 → 0.95 |
| Animated WebP 1080p | — | 15.65 → 11.27 | 16.23 → 12.80 | 17.25 → 11.60 | 16.87 → 14.58 | 16.51 → 15.93 |
| APNG 1080p | — | 10.14 → 8.79 | 8.71 → 8.85 | 9.13 → 9.28 | 11.83 → 11.51 | 12.68 → 13.34 |
| BMP 12 MP | 11.61 → 9.48 | 7.72 → 7.17 | 9.51 → 5.82 | 8.13 → 8.21 | 9.64 → 6.95 | 19.46 → 15.80 |
| BMP 48 MP | 36.48 → 33.35 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.
