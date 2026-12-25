# Classic Photo Viewer UI 1.1.2

Stage 29 covers 1.1.0 through 1.1.2 on Windows x64 (AMD64), Windows ARM64 and macOS arm64. The three ports share native C++23 decoders and use their own architecture and window-system code. There is no new runtime library, codec service or network requirement.

## 1.1.0 · HDR, gain maps and ICC

ISO 21496-1 metadata can specify two nonzero headroom values. The viewer derives the interpolation interval from those values and applies the inverse gain for an HDR base. Adobe XMP accepts a declared namespace alias, padding around numeric fields and an HDR base with separate HDR and SDR offsets. A scalar gain shared across the channels needs only one interpolation and exponential per pixel. At zero applied gain the JPEG reader skips the auxiliary image decode. A grayscale ICC profile can supply its black tone curve for both the ordinary display conversion and the linear output.

## 1.1.1 · JPEG XR and JPEG XT

The floating display path for supported fixed-point, half and floating-point JPEG XR reads values before SDR encoding. It applies unassociation and orientation before presenting the image. Exposure works on linear RGB, including negative values and highlights above 1. The existing finite display surface has a range of −125 to 125 and a budget of 50 Mi pixels. SDR and thumbnail clients retain the lower-memory path.

For JPEG XT, an ordered APP11 reader assembles residual segments and checks the brand, mapping table and processing instructions. It can combine a 256-entry integer lookup table and a sequential, full-sampling 8- or 12-bit residual with the JPEG base. This covers a subset of Part 6 and Part 7 profile C. The HDR path retains the residual codes until the inverse transform. The ordinary JPEG view and shell thumbnail still use the base. Refinement layers, custom matrices, nonlinear residuals, other profiles and unsupported or incomplete enhancement data remain outside this reconstruction path.

## 1.1.2 · JPEG 2000, HTJ2K and performance

JPEG 2000 and HTJ2K support uniform precision from 1 through 16 bits with signed or unsigned color samples in supported layouts. The inverse wavelet and color transform operate on centered samples. Display conversion maps the signed interval to the full output range. The reader also handles a one-bit HT cleanup pass with a zero magnitude exponent in the single-resolution case. Mixed component precision, signed palette indices and explicitly signed opacity are outside this path.

The area resampler keeps exact integer coverage. A bounded fixed-point reciprocal replaces divisions in the final byte conversion. ARM64 uses NEON for short BGRA spans and alpha testing. GIF dictionary entries refer to already expanded spans, including the special case where the pending phrase ends in its own first literal. APNG has an exact opaque-destination path. ARM64 APNG and WebP skip fully transparent groups and copy opaque groups in blocks of sixteen.

macOS writes the premultiplied animation frame directly into memory owned by the display provider. The previous frame remains valid until Core Graphics releases it. The player keeps a separate straight-alpha canvas for disposal and the next frame. Timings below distinguish decoder throughput from the cost of displaying a frame. The built-in benchmark excludes window drawing and does not time the Core Graphics handoff.

## Focused precision checks

The stage test builds gain-map JPEGs in memory and checks forward and inverse headroom interpolation, including nonzero minimum capacity, XMP offsets and a non-default namespace prefix. It also checks incomplete and split residuals, an exact additive gray result with an unchanged SDR base, gray ICC, JPEG XR above white, signed wavelets and the thumbnail bytes against a direct two-dimensional area integral.

- All 66 independently encoded JPEG XR test images reproduced the expected linear RGBA values exactly, including negative values and values over 1. The inputs are dyadic test patterns. This does not establish precision for every camera or profile.
- Matched display pixels and generated native thumbnails for 96 JPEG 2000 and 112 HTJ2K reversible cases with signed 8/16-bit or low-precision unsigned components. These include single-resolution HT streams. The low-precision JPEG 2000 generator could not produce a complete 1-bit batch. A real 1-bit JPEG 2000 DICOM image and a signed 16-bit one that failed in 1.0.9 now both open with thumbnails.
- The separate HT fixture suite exercised 240 codestreams with and without a container. All 384 lossless comparisons were exact. For each wrapping of the 48 lossy inputs, 675 of 2,026,734 channel samples differed by more than one output level from the independent decoder.
- All 63 JPEG XT files in the ISO package retained a readable base and a thumbnail. Four matched the supported additive configurations. The following values are the measured root-mean-square differences from the accompanying PPM or PFM data. Part 6 uses unit-normalized values. Part 7 uses the linear display scale capped at 125. Do not compare the magnitudes across those two scales.

| JPEG XT file | With residual | With tone table alone |
| --- | ---: | ---: |
| Part 6 hz-01 | 0.01756 | 0.02207 |
| Part 7c bg-01 | 11.785 | 11.004 |
| Part 7c ld-02 | 2.524 | 14.056 |
| Part 7c bg-05 | 13.021 | 11.486 |

The residual lowers this error on two files and raises it on the other two. The table-only calculation is a diagnostic control using the same base and mapping table. Version 1.0.9 displayed the SDR base. These comparisons establish partial coverage. They do not establish JPEG XT reconstruction conformance.

## Regression coverage

[Windows and Linux jobs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51770002997) · [Standalone Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51770003008) · [Apple silicon tests and installer](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51771936952)

The final matrix comprises 878 test executions with zero failures and zero skips. Windows AMD64 and ARM64 each ran 179, macOS arm64 ran 174, and Linux AMD64 and ARM64 each ran 173. The first combined workflow shows the Apple runner capacity timeout. The separate Apple job used identical product code and CMake configuration. The macOS minimum remains 15.0.

Earlier qualification runs detected a duplicate symbol in the scalar JPEG test build and a thumbnail rounding mismatch for high-area alpha images. The test codec has its own residual symbol. The optimized divider checks the estimated quotient against the original denominator before storing a byte. The final tests include a large fractional-area alpha case, rotated thumbnails and the 28 pinned photo, animation and thumbnail results. The development branch keeps the [test sources](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/FINAL/tests) and build procedures. Independent encoders and readers are used only for offline tests.

The separate compatibility replay checked lengths and SHA-256 for 2,736 distinct files totaling 35,712,662,275 bytes. It matched the expected results for every file. Of the 2,718 readable results, 25 were partial images, five were base layers and two were posters. The replay includes 18 known failures.

- Nine JPEG XL and five HEIC images are outside the supported profiles.
- One APNG lacks IDAT. Three GIF files lack a usable image description or data. Those cases remain negative tests.

The offline suites ran throughout the stage. The final revision repeated the relevant HDR, wavelet, thumbnail and specialist checks. Rolling tests and targeted reruns overlap. The table below counts files once within each set.

These additional checks ran on Linux x86-64. The sets overlap. Some include deliberately invalid or unsupported data. A matching rejection counts toward compatibility, but does not count as an opened file.

| Suite | Result |
| --- | --- |
| General compatibility | The reference outcomes matched on all 2,736 inputs. 2,718 were readable and 18 were known failures. The animation probe visited 12,123 frames. A separate set of 1,002 inputs matched at five thumbnail sizes, with 979 readable including partial images and posters. Another public set retained 257 readable and 16 expected rejections. |
| Professional and scientific | 1,071 inputs produced 1,038 displays and 1,039 thumbnails. Among 1,962 specialist files, two DICOM files became readable and the other comparisons matched 1.0.9. Five-size thumbnail checks covered another 1,797 cases. Further coverage included 1,200 specialist pixel cases, 900 scientific and medical cases, 63 JPEG XT base images with thumbnails, 40 JP2 checks and 102 X3F and SRF files. |
| Raster and HDR | 144 JPEG groups, 3,412 exact TIFF matches and 237 malformed TIFF rejections. 2,100 generated rasters checked for display and two thumbnail sizes. JPEG XR suites included 66 linear images. Other checks covered ICC and transfer ramps, EXR B44, B44A, DWAA and DWAB, multipart and deep data, ACES and exchange primaries. |
| Animation | 135 GIF and 100 APNG playback logs matched. Three suites of 100 AVIS sequences and a 72-frame streaming test passed pixel and timing checks. The WebP checks covered 300 animations with 17,403 frames and seven additional YTLR animations with 337 frames. |
| Documents and layered art | 668 documents retained 417 displays and 418 thumbnails. 536 layered files retained 501 full results and 32 previews. Recorded pixels and outcomes matched the reference. |
| Additional formats | 109 public historical files, 100 MIFF and 100 QTIF cases, and 100 CALS Type 1 round trips. The CALS comparison uses the reference palette's black and white polarity. Twelve HEIC, twelve AVIF and twelve JPEG XL pairs retained their image and thumbnail fingerprints. |
| Vectors and motion | 1,689 files. 1,573 opened with thumbnails. The player visited 76,479 frames across 368 sequences. |

## Animation surface preparation on Apple silicon

The [native macOS 26 test](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51772110869) compiled the 1.0.9 and 1.1.2 frame paths against their respective pixel routines and Core Graphics providers. It created a new display image while retaining the prior one. The check read back provider bytes and compared every channel against the integer formula for premultiplied alpha. No differences were observed.

Times in microseconds include allocation and provider creation. They exclude decoding, actual drawing and vsync. Each process discarded three frames and timed 29. Old and new ran four times each in ABBA then BAAB order. The table gives both the median and the arithmetic mean of the four process medians. Negative changes are shorter times. For sparse alpha, one of every 32 pixels has variable opacity.

| Canvas | Alpha | Median 1.0.9 → 1.1.2 | Mean 1.0.9 → 1.1.2 |
| --- | --- | ---: | ---: |
| 800 × 600 | Opaque | 76.2 → 72.4 (-4.9%) | 88.1 → 90.4 (+2.7%) |
| 800 × 600 | Sparse | 140.5 → 81.1 (-42.3%) | 152.9 → 92.6 (-39.4%) |
| 800 × 600 | Variable | 149.3 → 154.5 (+3.5%) | 149.5 → 199.9 (+33.7%) |
| 1920 × 1080 | Opaque | 543.3 → 304.8 (-43.9%) | 632.1 → 316.8 (-49.9%) |
| 1920 × 1080 | Sparse | 853.9 → 387.9 (-54.6%) | 869.1 → 452.2 (-48.0%) |
| 1920 × 1080 | Variable | 902.0 → 499.3 (-44.7%) | 875.9 → 507.3 (-42.1%) |
| 3840 × 2160 | Opaque | 2774.2 → 2447.9 (-11.8%) | 2815.7 → 2386.7 (-15.2%) |
| 3840 × 2160 | Sparse | 3723.1 → 1795.4 (-51.8%) | 3879.2 → 1825.7 (-52.9%) |
| 3840 × 2160 | Variable | 4032.2 → 2112.8 (-47.6%) | 4101.1 → 2190.3 (-46.6%) |

The 800 × 600 opaque and variable-alpha means increased. The first new process reported 163.8 and 379.8 µs respectively. Its other three variable-alpha measurements ranged from 110.6 to 196.2 µs. Larger surfaces benefited across all three opacity patterns.

## Animation and thumbnail rendering

Mean of two medians in microseconds for 1.0.9 → 1.1.2. Lower times are better. Each process discarded a warm-up, then recorded nine samples. The same C++ benchmark was compiled against both versions and run in old, new, new, old order. Every case checked its pixel fingerprint outside the timer. All four runs on each platform agreed for every case.

The GIF case draws a 1280 × 720 opaque palette frame. APNG repeatedly draws a full-size SOURCE patch with PREVIOUS disposal. WebP draws a base and a patch with runs of transparent, opaque and intermediate alpha. These three cases exercise the canvas with data already in memory. The Lottie hold case advances a 512 × 512 timeline with identical layer commands. It represents a pause within a sequence and gives an upper bound on savings from avoiding a redraw. The SVG case advances a 512 × 512 animation with 16 translated curves and a fixed position to keep the pixels repeatable. The last column parses and renders a 128 px thumbnail of the same SVG. Disk I/O and entropy decoding are outside this test.

| Platform | GIF | APNG | WebP | Lottie hold | SVG | SVG thumbnail |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 751.2 → 743.4 (-1.0%) | 137.9 → 138.9 (+0.7%) | 558.9 → 520.9 (-6.8%) | 5.3 → 5.3 (-0.9%) | 1264.7 → 1264.7 (+0.0%) | 233.3 → 232.3 (-0.4%) |
| Windows ARM64 | 2163.0 → 2160.8 (-0.1%) | 110.3 → 107.5 (-2.5%) | 472.2 → 411.1 (-12.9%) | 4.7 → 4.3 (-7.5%) | 810.6 → 800.4 (-1.3%) | 210.8 → 210.6 (-0.1%) |
| macOS Apple silicon (arm64) | 1217.4 → 1241.9 (+2.0%) | 70.3 → 85.1 (+21.0%) | 351.8 → 332.0 (-5.6%) | 3.0 → 3.9 (+26.7%) | 595.7 → 711.0 (+19.4%) | 98.7 → 92.2 (-6.6%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.0.9 → 1.1.2 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 88.49 → 80.02 | 81.34 → 79.45 | 84.79 → 86.26 |
| Windows ARM64 | 61.34 → 50.46 | 50.94 → 51.73 | 52.55 → 66.49 |
| macOS arm64 | 492.97 → 253.04 | 210.71 → 178.96 | 312.94 → 199.75 |

The native 1.1.2 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.89 | 7.89 | 1029.6 |
| Windows ARM64 | 9.37 | 9.41 | 9.41 | 688.194 |
| macOS arm64 | 8.22 | 10.09 | 10.11 | 415.028 |

## Binary sizes

KiB, 1.0.9 → 1.1.2. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6512.0 → 6527.0 | 4459.5 → 4463.5 | 12442.0 → 12461.0 | 457.5 → 457.5 |
| Windows ARM64 | 6070.0 → 6084.5 | 4034.5 → 4037.0 | 11561.0 → 11578.0 | 457.0 → 457.0 |
| macOS arm64 | 5621.2 → 5356.2 | 5068.6 → 4787.0 | 5411.4 → 5308.8 | — |

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.0.9 ports tree at [2c4a5ef](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/2c4a5ef1d8b8ce2f61f614f9a4a638f654f17737605b17f8c961c99fc9c83331). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.0.9, 1.1.2, 1.1.2, 1.0.9. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.1.2 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 9648.85 → 9796.22 (+1.5%) | 11326.01 → 11717.64 (+3.5%) | 18657.93 → 23579.11 (+26.4%) | 10472.83 → 10888.85 (+4.0%) |
| Windows ARM64 | 12974.75 → 13045.19 (+0.5%) | 13519.25 → 14813.32 (+9.6%) | 23403.15 → 26492.14 (+13.2%) | 13819.79 → 14181.94 (+2.6%) |
| macOS Apple silicon (arm64) | 16278.03 → 17672.99 (+8.6%) | 17846.88 → 21609.57 (+21.1%) | 31838.78 → 37853.84 (+18.9%) | 17566.76 → 19455.31 (+10.8%) |

## Per-case results

### Windows x64 (AMD64)

[Actions run 51770002997](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51770002997) · AMD EPYC 7763 64-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2

Individual Overall scores in execution order were 10277.0, 10855.5, 10922.2, 10668.6.
Peak working set in MiB for the entire benchmark in that order was 584.3, 583.9, 583.8, 584.2. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.0.9 | Median 1.1.2 | Time change | p95 1.0.9 | p95 1.1.2 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 70.97 | 72.12 | +1.6% | 79.05 | 74.53 |
| JPEG 24 MP progressive | 233.41 | 236.27 | +1.2% | 247.26 | 241.52 |
| JPEG 48 MP baseline | 186.04 | 181.97 | -2.2% | 201.44 | 201.93 |
| PNG 4 MP RGB | 20.37 | 20.20 | -0.9% | 20.54 | 20.65 |
| PNG 12 MP RGBA | 80.45 | 79.42 | -1.3% | 84.16 | 82.95 |
| WebP 4 MP lossless | 35.93 | 35.92 | -0.0% | 36.86 | 36.30 |
| WebP 12 MP lossy | 324.10 | 322.72 | -0.4% | 329.79 | 326.18 |
| HEIC 12 MP 8-bit | 328.77 | 306.44 | -6.8% | 334.21 | 308.77 |
| HEIC 48 MP 10-bit | 1259.99 | 1162.53 | -7.7% | 1263.71 | 1171.85 |
| AVIF 4 MP 8-bit | 353.32 | 356.32 | +0.9% | 357.21 | 364.30 |
| AVIF 12 MP 10-bit | 1202.10 | 1201.37 | -0.1% | 1207.67 | 1211.02 |
| JPEG XL 12 MP lossy | 240.33 | 239.46 | -0.4% | 252.58 | 249.50 |
| JPEG XL 24 MP lossless | 830.79 | 831.13 | +0.0% | 840.40 | 845.09 |
| BMP 12 MP | 7.55 | 7.52 | -0.4% | 8.33 | 8.22 |
| BMP 48 MP | 30.03 | 29.64 | -1.3% | 32.51 | 32.85 |
| JPEG 256 px | 23.62 | 24.14 | +2.2% | 26.53 | 24.35 |
| PNG 256 px | 74.29 | 79.23 | +6.6% | 75.92 | 81.49 |
| WebP 256 px | 332.08 | 330.44 | -0.5% | 337.94 | 339.18 |
| HEIC 256 px | 314.40 | 321.05 | +2.1% | 328.00 | 332.70 |
| AVIF 256 px | 356.33 | 359.23 | +0.8% | 362.97 | 363.89 |
| JPEG XL 256 px | 246.10 | 246.20 | +0.0% | 258.02 | 256.17 |
| GIF 256 px | 3.85 | 2.25 | -41.6% | 3.91 | 2.47 |
| Animated WebP 256 px | 33.74 | 34.01 | +0.8% | 34.50 | 35.06 |
| APNG 256 px | 11.14 | 11.93 | +7.1% | 11.28 | 12.02 |
| BMP 256 px | 12.42 | 12.56 | +1.1% | 12.67 | 13.32 |
| GIF 800 x 600 | 14.55 | 7.47 | -48.6% | 15.41 | 7.77 |
| Animated WebP 1080p | 183.00 | 179.14 | -2.1% | 189.10 | 184.95 |
| APNG 1080p | 70.53 | 69.43 | -1.6% | 71.14 | 72.61 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 90.4167 ms
200 MP, 600004112 bytes, peak read 480000, 256px 134.009 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 612.811 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 302.046 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51770002997](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51770002997) · Cobalt 100 · 4 logical processors · 16373 MiB · NEON

Individual Overall scores in execution order were 13818.6, 14183.7, 14180.1, 13821.0.
Peak working set in MiB for the entire benchmark in that order was 589.8, 590.9, 588.2, 589.2. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.0.9 | Median 1.1.2 | Time change | p95 1.0.9 | p95 1.1.2 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 69.00 | 68.46 | -0.8% | 69.83 | 68.67 |
| JPEG 24 MP progressive | 170.24 | 171.35 | +0.6% | 170.87 | 172.12 |
| JPEG 48 MP baseline | 143.76 | 139.24 | -3.1% | 145.11 | 148.46 |
| PNG 4 MP RGB | 9.56 | 9.45 | -1.1% | 9.58 | 9.60 |
| PNG 12 MP RGBA | 71.49 | 71.50 | +0.0% | 72.10 | 72.30 |
| WebP 4 MP lossless | 28.11 | 28.05 | -0.2% | 28.20 | 28.14 |
| WebP 12 MP lossy | 219.41 | 219.73 | +0.1% | 220.04 | 221.10 |
| HEIC 12 MP 8-bit | 261.40 | 257.48 | -1.5% | 262.04 | 259.57 |
| HEIC 48 MP 10-bit | 970.69 | 967.20 | -0.4% | 972.17 | 968.42 |
| AVIF 4 MP 8-bit | 257.59 | 258.62 | +0.4% | 258.43 | 259.83 |
| AVIF 12 MP 10-bit | 873.76 | 876.97 | +0.4% | 890.47 | 877.53 |
| JPEG XL 12 MP lossy | 176.22 | 176.38 | +0.1% | 176.98 | 178.09 |
| JPEG XL 24 MP lossless | 454.33 | 453.00 | -0.3% | 465.98 | 456.93 |
| BMP 12 MP | 6.21 | 6.24 | +0.5% | 6.28 | 6.53 |
| BMP 48 MP | 25.65 | 25.38 | -1.0% | 26.01 | 25.79 |
| JPEG 256 px | 21.05 | 21.33 | +1.3% | 21.19 | 21.37 |
| PNG 256 px | 80.46 | 80.29 | -0.2% | 80.61 | 80.47 |
| WebP 256 px | 227.16 | 226.40 | -0.3% | 227.49 | 226.96 |
| HEIC 256 px | 283.01 | 282.26 | -0.3% | 284.58 | 283.04 |
| AVIF 256 px | 264.37 | 265.19 | +0.3% | 264.87 | 265.92 |
| JPEG XL 256 px | 183.48 | 182.71 | -0.4% | 183.81 | 183.74 |
| GIF 256 px | 3.77 | 1.40 | -62.8% | 3.80 | 1.42 |
| Animated WebP 256 px | 31.47 | 31.53 | +0.2% | 31.68 | 32.06 |
| APNG 256 px | 9.68 | 9.58 | -1.0% | 10.07 | 9.93 |
| BMP 256 px | 8.11 | 8.79 | +8.4% | 8.63 | 9.21 |
| GIF 800 x 600 | 19.01 | 12.79 | -32.7% | 19.33 | 13.20 |
| Animated WebP 1080p | 110.15 | 110.96 | +0.7% | 110.59 | 111.94 |
| APNG 1080p | 45.41 | 46.19 | +1.7% | 46.58 | 47.60 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 63.6596 ms
200 MP, 600004112 bytes, peak read 480000, 256px 80.4325 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 227.339 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 113.936 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51771936952](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51771936952) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 18676.6, 18961.4, 19949.3, 16456.9.
Peak working set in MiB for the entire benchmark in that order was 976.4, 1062.4, 1145.9, 1100.3. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.0.9 | Median 1.1.2 | Time change | p95 1.0.9 | p95 1.1.2 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 49.54 | 45.34 | -8.5% | 69.02 | 71.34 |
| JPEG 24 MP progressive | 130.74 | 136.75 | +4.6% | 174.45 | 143.00 |
| JPEG 48 MP baseline | 130.94 | 104.06 | -20.5% | 160.20 | 127.11 |
| PNG 4 MP RGB | 9.46 | 8.00 | -15.4% | 10.44 | 8.55 |
| PNG 12 MP RGBA | 83.27 | 77.60 | -6.8% | 91.07 | 84.43 |
| WebP 4 MP lossless | 12.77 | 12.47 | -2.3% | 16.39 | 13.02 |
| WebP 12 MP lossy | 119.61 | 104.78 | -12.4% | 175.89 | 113.30 |
| HEIC 12 MP 8-bit | 186.61 | 178.58 | -4.3% | 255.05 | 227.34 |
| HEIC 48 MP 10-bit | 694.22 | 694.57 | +0.1% | 789.26 | 711.13 |
| AVIF 4 MP 8-bit | 218.08 | 196.29 | -10.0% | 233.03 | 222.99 |
| AVIF 12 MP 10-bit | 668.44 | 670.47 | +0.3% | 720.09 | 740.36 |
| JPEG XL 12 MP lossy | 130.29 | 123.11 | -5.5% | 158.31 | 132.49 |
| JPEG XL 24 MP lossless | 433.47 | 434.24 | +0.2% | 533.90 | 540.33 |
| BMP 12 MP | 6.91 | 5.33 | -22.9% | 7.65 | 6.09 |
| BMP 48 MP | 35.67 | 22.86 | -35.9% | 45.40 | 52.44 |
| JPEG 256 px | 21.85 | 16.84 | -22.9% | 25.15 | 19.21 |
| PNG 256 px | 90.23 | 78.40 | -13.1% | 105.09 | 89.72 |
| WebP 256 px | 115.57 | 108.18 | -6.4% | 134.87 | 114.67 |
| HEIC 256 px | 191.38 | 186.39 | -2.6% | 203.89 | 200.05 |
| AVIF 256 px | 204.39 | 192.45 | -5.8% | 211.89 | 206.65 |
| JPEG XL 256 px | 128.71 | 121.73 | -5.4% | 161.44 | 127.32 |
| GIF 256 px | 2.28 | 1.08 | -52.5% | 2.42 | 1.32 |
| Animated WebP 256 px | 15.46 | 14.71 | -4.8% | 16.17 | 18.43 |
| APNG 256 px | 10.17 | 9.78 | -3.8% | 10.46 | 10.68 |
| BMP 256 px | 7.93 | 4.83 | -39.1% | 12.67 | 6.77 |
| GIF 800 x 600 | 12.68 | 8.63 | -31.9% | 13.67 | 8.88 |
| Animated WebP 1080p | 56.81 | 53.30 | -6.2% | 61.85 | 61.71 |
| APNG 1080p | 54.17 | 49.83 | -8.0% | 54.54 | 53.11 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 31.0749 ms
200 MP, 600004112 bytes, peak read 480000, 256px 40.5178 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 147.259 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 66.5176 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The [same Apple silicon runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51771936952) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.1.2, 1.0.9, 1.0.9, 1.1.2 order were 19796.0, 18716.0, 17506.0, 19164.5. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 17469.65 → 17857.74 (+2.2%) | 17088.78 → 21193.38 (+24.0%) | 25707.43 → 36022.90 (+40.1%) | 18111.02 → 19480.25 (+7.6%) |

| Case | Median 1.0.9 | Median 1.1.2 | Time change | p95 1.0.9 | p95 1.1.2 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 44.37 | 48.07 | +8.3% | 46.63 | 51.50 |
| JPEG 24 MP progressive | 144.08 | 148.64 | +3.2% | 150.93 | 156.63 |
| JPEG 48 MP baseline | 123.57 | 105.90 | -14.3% | 147.10 | 157.23 |
| PNG 4 MP RGB | 7.26 | 7.49 | +3.2% | 7.44 | 8.09 |
| PNG 12 MP RGBA | 79.24 | 78.76 | -0.6% | 85.87 | 84.64 |
| WebP 4 MP lossless | 12.46 | 12.49 | +0.3% | 12.83 | 12.78 |
| WebP 12 MP lossy | 109.54 | 108.84 | -0.6% | 121.27 | 110.29 |
| HEIC 12 MP 8-bit | 171.78 | 168.42 | -2.0% | 192.83 | 172.98 |
| HEIC 48 MP 10-bit | 688.76 | 653.64 | -5.1% | 824.40 | 734.13 |
| AVIF 4 MP 8-bit | 180.08 | 179.04 | -0.6% | 197.92 | 195.33 |
| AVIF 12 MP 10-bit | 593.75 | 603.03 | +1.6% | 680.07 | 646.22 |
| JPEG XL 12 MP lossy | 145.34 | 110.83 | -23.7% | 194.69 | 113.29 |
| JPEG XL 24 MP lossless | 525.82 | 464.52 | -11.7% | 553.61 | 483.93 |
| BMP 12 MP | 6.35 | 5.56 | -12.5% | 7.34 | 6.09 |
| BMP 48 MP | 25.12 | 23.93 | -4.7% | 44.27 | 38.75 |
| JPEG 256 px | 16.98 | 16.33 | -3.8% | 17.25 | 16.59 |
| PNG 256 px | 92.64 | 78.97 | -14.8% | 95.45 | 83.31 |
| WebP 256 px | 113.22 | 114.00 | +0.7% | 130.52 | 133.92 |
| HEIC 256 px | 183.70 | 175.87 | -4.3% | 199.66 | 211.50 |
| AVIF 256 px | 191.70 | 182.16 | -5.0% | 196.26 | 187.31 |
| JPEG XL 256 px | 136.71 | 116.71 | -14.6% | 153.94 | 118.99 |
| GIF 256 px | 3.64 | 1.27 | -65.2% | 4.26 | 1.62 |
| Animated WebP 256 px | 17.50 | 14.64 | -16.4% | 22.50 | 15.34 |
| APNG 256 px | 12.53 | 9.10 | -27.4% | 13.17 | 9.79 |
| BMP 256 px | 7.50 | 6.33 | -15.5% | 7.62 | 8.15 |
| GIF 800 x 600 | 13.81 | 8.22 | -40.5% | 14.46 | 9.92 |
| Animated WebP 1080p | 70.32 | 61.32 | -12.8% | 97.11 | 66.56 |
| APNG 1080p | 73.87 | 52.86 | -28.4% | 81.59 | 57.06 |

## Interpreting the measurements

On Apple silicon both orders improved CPV-2 thumbnail and animation scores. GIF decoding benefited most. The range of the two runs reflects timing variability on the virtual M1. The separate canvas timings still show increases on macOS for the APNG SOURCE/PREVIOUS case, Lottie holds and the animated SVG fixture. In the native display handoff test the 1080p means fell by 42–50%, while two small-frame means increased. No single percentage applies to every file. Warm-file time on macOS changed by -3.9% for photos and -9.6% for thumbnails (summed times -7.4% and -1.1%) in the first pass and +0.9% for photos and -10.7% for thumbnails (summed times +2.0% and -5.7%) in the reverse pass. Negative changes indicate a shorter wait.

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51774003448) on a separate Apple silicon machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.0.9, 1.1.2, 1.1.2, 1.0.9 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.0.9 sum (ms) | 1.1.2 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 3853.95 | 3570.66 | -3.9% |
| 96 px | 10 | 974.23 | 973.32 | -9.3% |
| 128 px | 10 | 980.54 | 961.42 | -8.7% |
| 256 px | 10 | 1003.92 | 1003.61 | -10.1% |
| 512 px | 10 | 1029.85 | 1040.01 | -6.8% |
| 1024 px | 10 | 1144.65 | 1096.66 | -12.9% |
| All thumbnails | 50 | 5133.20 | 5075.02 | -9.6% |

Maximum individual process peak RSS in execution order (MiB) was 384.9, 385.1, 384.7, 383.5. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.0.9 → 1.1.2 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 65.17 → 58.01 | 20.07 → 20.69 | 19.74 → 18.44 | 20.50 → 18.49 | 38.38 → 29.39 | 64.54 → 62.42 |
| JPEG 24 MP progressive | 190.97 → 181.33 | — | — | — | — | — |
| JPEG 48 MP baseline | 174.27 → 171.54 | — | — | — | — | — |
| PNG 4 MP RGB | 6.34 → 6.55 | — | — | — | — | — |
| PNG 12 MP RGBA | 94.52 → 97.54 | 91.33 → 97.68 | 96.53 → 99.22 | 106.38 → 105.53 | 107.78 → 104.36 | 135.65 → 121.00 |
| WebP 4 MP lossless | 15.83 → 18.73 | — | — | — | — | — |
| WebP 12 MP lossy | 144.81 → 136.91 | 142.55 → 152.41 | 146.28 → 147.96 | 160.33 → 143.21 | 153.39 → 141.99 | 161.33 → 156.23 |
| HEIC 12 MP 8-bit | 250.18 → 225.71 | 264.39 → 240.96 | 254.53 → 219.78 | 253.32 → 250.95 | 255.38 → 247.08 | 268.91 → 242.46 |
| HEIC 48 MP 10-bit | 961.22 → 896.25 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 253.34 → 253.44 | 250.53 → 265.20 | 262.14 → 261.72 | 251.94 → 275.01 | 244.45 → 283.18 | 264.13 → 263.15 |
| AVIF 12 MP 10-bit | 865.57 → 718.30 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 174.39 → 167.67 | 170.35 → 164.37 | 165.08 → 179.81 | 168.93 → 173.01 | 184.81 → 192.66 | 195.36 → 199.04 |
| JPEG XL 24 MP lossless | 586.68 → 573.89 | — | — | — | — | — |
| GIF 800 x 600 | — | 2.14 → 1.10 | 2.22 → 1.09 | 2.66 → 1.43 | 3.23 → 2.66 | 2.01 → 0.67 |
| Animated WebP 1080p | — | 16.19 → 16.57 | 16.48 → 16.21 | 17.98 → 16.25 | 17.00 → 16.75 | 22.06 → 20.96 |
| APNG 1080p | — | 9.18 → 9.69 | 9.12 → 10.47 | 11.11 → 11.09 | 10.90 → 11.60 | 12.36 → 16.18 |
| BMP 12 MP | 15.04 → 13.75 | 7.51 → 4.65 | 8.42 → 6.73 | 10.76 → 8.63 | 14.53 → 10.33 | 18.31 → 14.56 |
| BMP 48 MP | 55.62 → 51.07 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51771936952) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.1.2, 1.0.9, 1.0.9, 1.1.2 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.0.9 sum (ms) | 1.1.2 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 2944.76 | 3003.05 | +0.9% |
| 96 px | 10 | 813.25 | 743.44 | -10.9% |
| 128 px | 10 | 779.84 | 739.44 | -9.6% |
| 256 px | 10 | 820.19 | 781.60 | -12.5% |
| 512 px | 10 | 850.22 | 786.84 | -11.4% |
| 1024 px | 10 | 906.52 | 880.18 | -8.8% |
| All thumbnails | 50 | 4170.03 | 3931.49 | -10.7% |

Maximum individual process peak RSS in execution order (MiB) was 385.0, 383.8, 383.9, 383.2. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.0.9 → 1.1.2 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 54.80 → 53.01 | 20.80 → 16.90 | 20.46 → 16.78 | 19.66 → 19.64 | 43.07 → 32.09 | 71.40 → 61.88 |
| JPEG 24 MP progressive | 174.07 → 211.43 | — | — | — | — | — |
| JPEG 48 MP baseline | 109.45 → 122.64 | — | — | — | — | — |
| PNG 4 MP RGB | 7.00 → 6.83 | — | — | — | — | — |
| PNG 12 MP RGBA | 86.29 → 78.47 | 81.12 → 78.09 | 77.06 → 79.68 | 87.58 → 85.35 | 97.89 → 83.87 | 116.63 → 101.98 |
| WebP 4 MP lossless | 12.54 → 12.23 | — | — | — | — | — |
| WebP 12 MP lossy | 126.08 → 111.94 | 129.34 → 117.32 | 124.95 → 110.97 | 137.16 → 117.39 | 121.29 → 115.74 | 134.28 → 135.67 |
| HEIC 12 MP 8-bit | 199.62 → 203.50 | 211.54 → 186.40 | 185.39 → 183.89 | 213.08 → 191.17 | 209.41 → 183.17 | 192.37 → 197.05 |
| HEIC 48 MP 10-bit | 686.12 → 675.02 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 190.75 → 210.96 | 198.93 → 188.30 | 207.74 → 197.34 | 193.21 → 204.31 | 196.85 → 205.67 | 202.25 → 202.84 |
| AVIF 12 MP 10-bit | 576.26 → 625.78 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 124.01 → 120.30 | 139.56 → 124.05 | 131.31 → 117.59 | 130.87 → 129.35 | 139.74 → 127.52 | 142.21 → 131.74 |
| JPEG XL 24 MP lossless | 525.66 → 497.26 | — | — | — | — | — |
| GIF 800 x 600 | — | 2.46 → 1.11 | 1.88 → 1.02 | 2.67 → 1.16 | 2.20 → 1.64 | 1.50 → 0.71 |
| Animated WebP 1080p | — | 15.16 → 15.35 | 14.52 → 15.96 | 16.26 → 15.23 | 15.29 → 16.00 | 18.66 → 18.78 |
| APNG 1080p | — | 9.18 → 9.08 | 9.64 → 9.48 | 10.50 → 9.96 | 11.18 → 10.45 | 12.31 → 11.78 |
| BMP 12 MP | 13.45 → 13.30 | 5.15 → 6.84 | 6.89 → 6.75 | 9.20 → 8.04 | 13.30 → 10.69 | 14.93 → 17.74 |
| BMP 48 MP | 58.67 → 60.38 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.
