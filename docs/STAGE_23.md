# Stage 23 · Classic Photo Viewer UI 0.9.5

This release targets Windows x64 (AMD64), Windows ARM64 and Apple silicon (arm64). The installed viewer and thumbnail components use the project's own C++23 decoders. Independent colour calculations, reference imagery and test programs remain outside the product.

## 0.9.3 · Layer rendering

PSD, PSB, XCF, Krita, OpenRaster and Paint Shop Pro now share a higher-precision accumulator when reconstructing supported layer stacks. In addition to the BGRA display bytes, a signed residual plane retains eight fractional bits per channel. It is allocated lazily. A copied opaque background needs no residuals. The extra plane costs four bytes per output pixel when active. The thumbnail grid uses the requested dimensions.

Normal, multiply, screen, overlay, darken, lighten, difference, add and subtract keep intermediate fractions, including across supported isolated groups. Photoshop 16-bit raster planes and selected nonlinear 16-bit XCF inputs can now supply finer colour values to the compositor. Other source paths, some mask and clipping calculations, and specialised blend modes still use byte samples. The displayed surface remains BGRA8 for these formats. This is not a complete 16-bit editing pipeline. Saved full-size projections retain priority when available.

## 0.9.4 · Stored artwork and previews

The format registry has 217 entries. Windows Setup keeps the old extension indices when upgrading. Both interfaces label stored previews and saved composites. A preview may be much smaller than the original. Its dimensions and pixels cannot establish the content of unrendered layers.

| Format | Data used |
| --- | --- |
| Photoshop PSD and PSB | Saved composite when available, otherwise supported layer reconstruction. |
| Krita KRA and OpenRaster ORA | Valid merged projection or supported layers. The interface follows the actual decoded representation, including a thumbnail fallback for selected files. |
| Corel | CPT9 RGB composites, supported CDR page previews and PSPIMAGE saved composites, raster layers or previews. Other Corel formats are outside this scope. |
| Clip Studio Paint | The existing reader extracts a supported saved CanvasPreview from the document database. No SQL or document code runs. |
| Affinity Photo, Designer and Publisher | The shared container reader checks a bounded number of stored thumbnail records and prefers the largest suitable PNG candidate. All are identified as Affinity. |
| Procreate | Document.archive with QuickLook/Thumbnail.png. The thumbnail provider uses the archive directory and reads the member without extracting the layer package. |
| PaintTool SAI 2 | A supported JSSF thumbnail in the thum chunk. The reader reconstructs baseline JPEG framing in RAM and decodes the independent rows with the project's JPEG code. |

The [SAI2 format description](https://github.com/photopea/SAI2-specification) describes the chunk directory. The JSSF row layout was checked against two public documents. The original SAI format, SAI2 DPCM layer tiles, proprietary Affinity editing operations and complete Procreate layer reconstruction remain unsupported. A file with no usable stored image may still fail.

### Public document checks

Two documents each for Affinity Designer, Publisher, Procreate and SAI2 produced both a labelled preview and a thumbnail. The table gives bytes read by the seekable 256 px thumbnail probe, including repeated header reads. No artwork is bundled.

| Collection | Preview dimensions | Bytes read |
| --- | --- | ---: |
| Affinity Designer | 512 × 512 and 512 × 227 | 74,606 and 54,932 |
| Affinity Publisher | 363 × 512 each | 144,961 and 150,784 |
| Procreate | 1024 × 888 each | 519,733 and 540,857 |
| PaintTool SAI 2 | 319 × 413 and 375 × 375 | 50,144 and 46,312 |

## 0.9.5 · Exchange and HDR

* OpenEXR adds linear Adobe RGB and ProPhoto primaries. An explicit recognised gamut takes precedence over the ACES container hint regardless of attribute order. The ACES AP0 and AP1 paths retain D60 to D65 adaptation.
* Deep EXR checks sample order first. Sorted samples can flow directly into front-to-back compositing. Out-of-order samples still receive a stable depth sort. Overlapping volumetric intervals are not a full volume reconstruction.
* Linear 32-bit planar DPX now addresses each channel separately. Integer planar DPX also uses the correct horizontal index during HDR export. Cineon and logarithmic DPX share immutable per-depth curves on repeated HDR reads. Linear integer data avoids that table.
* The new colour checks compare RGB output to a separate primary-matrix and Bradford calculation. Maximum absolute errors on the tested patches were 0.00000037 for linear Adobe RGB and 0.000144 for linear ProPhoto. These are numerical checks without a calibrated physical HDR monitor.

## Animation performance

GIF expands independent LZW data in bounded batches with up to four workers. On malformed data the display path retries in order to recover only completed frames. APNG charges the retained raster budget before dispatching ordinary independent rectangles to at most three workers. Poster-only reads, unusual rectangles and recovery remain available on the serial path. WebP now allows up to three independent HD rectangles to decode concurrently within its existing retained-image budget. The shared lane limiter honours serial mode and available CPU capacity. Frame disposal, transparency, order and timing remain sequential.

CPV-2 times decoding and frame advancement. It excludes monitor refresh and AppKit presentation. The comparison below uses 0.9.2 as the reference. Absolute scores from different hosts should not be compared.

## Regression and release checks

The [native qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51584958363) used [fe21b3c](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/fe21b3c94088f1a96829840f2ed06b859938d9219a69e3b8f73410bee3cf4a5c). Both Windows targets passed 173 tests each. macOS 15 on Apple silicon passed 168. Linux x86-64 and arm64 passed 167 each. All five XML reports had zero failures and zero skips. The Apple job completed on a retry after a capacity timeout. The viewer and Quick Look extension were tested on arm64, including a separate viewer check with a 100 megapixel PGM.

[Windows source kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51584572433) and the macOS arm64 source kit were compiled independently. A [companion job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51588719871) cross-built the Apple silicon bundle and ran separate host tests on Intel macOS. Only the natively tested Apple silicon app went into the [macOS installer](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51591443066). The package is unsigned. The app and extension are ad hoc signed without Apple notarization. Windows updater selection used the 0.9.2 client logic for both architectures.

The following additional suites ran on Linux x86-64. Sets overlap and include intentionally invalid files, generated cases and known failures. A matched expectation does not always mean that a file opened.

| Suite | Result |
| --- | --- |
| General compatibility | 2,736 results matched the reference, with 2,718 readable files, 18 known failures and 12,123 frames exercised. A separate set of 1,002 inputs matched at five thumbnail sizes, with 979 readable including partial images and posters. Another public set retained 257 readable and 16 expected rejections. |
| Layers and painting | 536 documents including 22 Corel cases. Both versions produced 533 displays and 533 thumbnails, with 32 previews. All three previous failures persisted. Display or thumbnail fingerprints changed on 29 XCF, three ORA, three PDN and one KRA. A per-pixel comparison of the 36 rendered images found a maximum difference of two byte levels per channel after premultiplication. Two PDN files had large straight-colour differences only in fully transparent pixels. This measures the change relative to 0.9.2. The fractional compositing tests check accuracy separately. |
| Professional and scientific | 1,071 cases, 1,038 displays and 1,039 thumbnails. 1,962 specialist comparisons and 1,797 five-size thumbnail comparisons unchanged. 1,200 specialist pixel cases, 900 scientific and medical cases, 63 JPEG XT base images with thumbnails, 40 JP2 checks and 102 X3F and SRF files. |
| Raster and HDR | 144 JPEG groups, 3,412 exact TIFF matches and 237 malformed TIFF rejections. 2,100 generated raster tests for display and two thumbnail sizes. JPEG XR suites including 66 linear images. ICC and transfer ramps, EXR B44, B44A, DWAA and DWAB, multipart and deep data, ACES and exchange primaries. |
| Animation | 135 GIF and 100 APNG playback comparison logs unchanged. Three suites of 100 AVIS sequences and a 72-frame streaming test passed pixel and timing checks. Frame checks covered 300 animated WebP files with 17,403 frames and seven additional YTLR animations with 337 frames. |
| Vectors and motion | 1,689 inputs, 1,546 matching readable files and the same 143 known failures. The playback probe visited 76,479 frames. Frame counts, durations and reported image and thumbnail fingerprints matched 0.9.2. |

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 0.9.2 ports tree at [d2cd3d8](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/d2cd3d8e7a02a200924b8f982516b26f9e815b01649cac80bc0d61224e0b70df). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 0.9.2, 0.9.5, 0.9.5, 0.9.2. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 0.9.5 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 10624.04 → 10704.84 (+0.8%) | 11911.30 → 12089.93 (+1.5%) | 11046.51 → 21138.92 (+91.4%) | 10788.13 → 11598.82 (+7.5%) |
| Windows ARM64 | 11624.06 → 11726.52 (+0.9%) | 11769.73 → 12182.05 (+3.5%) | 9195.46 → 21792.98 (+137.0%) | 11368.94 → 12523.87 (+10.2%) |
| macOS Apple silicon (arm64) | 14011.43 → 13096.44 (-6.5%) | 14109.04 → 13750.19 (-2.5%) | 12353.38 → 25147.28 (+103.6%) | 13835.03 → 14040.02 (+1.5%) |

### Apple silicon repeat

A second hosted Apple silicon machine ran the same qualification. The primary result above is from the macOS 15 job that produced the app in the installer. The independent run is shown separately.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Apple M1 (Virtual) (repeat) | 12767.99 → 13142.47 (+2.9%) | 13030.04 → 13019.45 (-0.1%) | 11159.22 → 24501.37 (+119.6%) | 12618.47 → 13973.84 (+10.7%) |

| Run in execution order | Version | Photo | Thumbnail | Animation | Overall |
| --- | --- | ---: | ---: | ---: | ---: |
| [stage23-macos-15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51584958363) | 0.9.2 | 13381.4 | 11838.6 | 10898.0 | 12949.9 |
| [stage23-macos-15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51584958363) | 0.9.5 | 13498.7 | 14490.0 | 23291.2 | 14356.9 |
| [stage23-macos-15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51584958363) | 0.9.5 | 12694.1 | 13010.4 | 27003.4 | 13723.1 |
| [stage23-macos-15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51584958363) | 0.9.2 | 14641.5 | 16379.5 | 13808.7 | 14720.2 |
| [stage23-macos-latest](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51588515023) | 0.9.2 | 11936.0 | 12568.1 | 11386.6 | 11941.4 |
| [stage23-macos-latest](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51588515023) | 0.9.5 | 13111.5 | 13065.3 | 24139.4 | 13931.8 |
| [stage23-macos-latest](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51588515023) | 0.9.5 | 13173.4 | 12973.6 | 24863.3 | 14015.9 |
| [stage23-macos-latest](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51588515023) | 0.9.2 | 13600.0 | 13492.0 | 10931.9 | 13295.6 |

Both Apple jobs passed 168 tests without skips and both more than doubled the CPV-2 Animation score. Photo fell 6.5% in the primary run and rose 2.9% in the repeat. Thumbnail fell 2.5% and 0.1% respectively. The variation between the two 0.9.2 measurements on each host is larger than these differences. These results support an animation speedup, but do not establish a speedup for still images or thumbnails on macOS. The per-case tables below use the primary run.

## Per-case results

### Windows x64 (AMD64)

[Actions run 51584958363](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51584958363) · AMD EPYC 9V74 80-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 10686.0, 11689.7, 11508.0, 10890.3.
Peak working set in MiB for the entire benchmark in that order was 584.5, 583.9, 583.9, 584.0. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.9.2 | Median 0.9.5 | Time change | p95 0.9.2 | p95 0.9.5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 61.92 | 62.09 | +0.3% | 62.98 | 67.57 |
| JPEG 24 MP progressive | 203.54 | 199.50 | -2.0% | 211.37 | 210.64 |
| JPEG 48 MP baseline | 165.63 | 166.51 | +0.5% | 174.00 | 171.12 |
| PNG 4 MP RGB | 18.47 | 20.40 | +10.5% | 19.13 | 22.46 |
| PNG 12 MP RGBA | 70.53 | 70.83 | +0.4% | 72.79 | 71.46 |
| WebP 4 MP lossless | 28.40 | 28.19 | -0.7% | 28.90 | 31.25 |
| WebP 12 MP lossy | 361.68 | 361.06 | -0.2% | 363.46 | 374.89 |
| HEIC 12 MP 8-bit | 309.94 | 288.97 | -6.8% | 316.01 | 296.11 |
| HEIC 48 MP 10-bit | 1198.83 | 1101.32 | -8.1% | 1206.23 | 1110.13 |
| AVIF 4 MP 8-bit | 296.01 | 292.09 | -1.3% | 301.75 | 301.05 |
| AVIF 12 MP 10-bit | 1022.62 | 1010.60 | -1.2% | 1044.49 | 1018.19 |
| JPEG XL 12 MP lossy | 185.27 | 185.34 | +0.0% | 193.35 | 188.13 |
| JPEG XL 24 MP lossless | 661.30 | 657.70 | -0.5% | 675.28 | 659.96 |
| BMP 12 MP | 9.46 | 9.55 | +1.0% | 9.53 | 9.63 |
| BMP 48 MP | 34.83 | 34.97 | +0.4% | 39.30 | 35.53 |
| JPEG 256 px | 21.32 | 21.37 | +0.2% | 21.57 | 23.26 |
| PNG 256 px | 93.18 | 94.79 | +1.7% | 93.52 | 97.62 |
| WebP 256 px | 368.35 | 369.26 | +0.2% | 372.98 | 380.28 |
| HEIC 256 px | 311.40 | 315.33 | +1.3% | 321.40 | 324.48 |
| AVIF 256 px | 299.78 | 298.72 | -0.4% | 307.95 | 305.51 |
| JPEG XL 256 px | 193.24 | 191.14 | -1.1% | 215.57 | 194.14 |
| GIF 256 px | 3.55 | 2.95 | -17.1% | 3.66 | 3.00 |
| Animated WebP 256 px | 28.06 | 28.19 | +0.5% | 28.54 | 28.26 |
| APNG 256 px | 12.68 | 13.10 | +3.3% | 12.74 | 13.21 |
| BMP 256 px | 10.46 | 10.26 | -1.8% | 10.82 | 10.60 |
| GIF 800 x 600 | 27.20 | 13.51 | -50.3% | 27.41 | 14.41 |
| Animated WebP 1080p | 281.60 | 145.18 | -48.4% | 287.21 | 151.17 |
| APNG 1080p | 118.03 | 65.77 | -44.3% | 118.52 | 67.63 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read is one input transfer, not process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 68.0318 ms
200 MP, 600004112 bytes, peak read 480000, 256px 106.922 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 476.149 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 240.735 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51584958363](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51584958363) · Cobalt 100 · 4 logical processors · 16373 MiB · NEON

Individual Overall scores in execution order were 11339.5, 12510.4, 12537.3, 11398.4.
Peak working set in MiB for the entire benchmark in that order was 592.3, 587.9, 589.9, 588.9. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.9.2 | Median 0.9.5 | Time change | p95 0.9.2 | p95 0.9.5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 74.42 | 74.22 | -0.3% | 76.56 | 77.62 |
| JPEG 24 MP progressive | 170.31 | 169.34 | -0.6% | 179.31 | 170.94 |
| JPEG 48 MP baseline | 157.16 | 157.18 | +0.0% | 159.25 | 158.95 |
| PNG 4 MP RGB | 11.77 | 11.80 | +0.2% | 11.86 | 11.88 |
| PNG 12 MP RGBA | 77.21 | 77.34 | +0.2% | 78.03 | 77.59 |
| WebP 4 MP lossless | 27.95 | 28.07 | +0.4% | 27.98 | 28.22 |
| WebP 12 MP lossy | 360.60 | 324.14 | -10.1% | 363.50 | 324.60 |
| HEIC 12 MP 8-bit | 277.11 | 277.03 | -0.0% | 277.98 | 277.94 |
| HEIC 48 MP 10-bit | 1050.76 | 1047.60 | -0.3% | 1052.86 | 1051.53 |
| AVIF 4 MP 8-bit | 262.11 | 261.21 | -0.3% | 262.74 | 261.57 |
| AVIF 12 MP 10-bit | 894.06 | 895.52 | +0.2% | 895.74 | 903.62 |
| JPEG XL 12 MP lossy | 174.70 | 174.54 | -0.1% | 175.91 | 175.35 |
| JPEG XL 24 MP lossless | 446.66 | 446.20 | -0.1% | 449.97 | 450.35 |
| BMP 12 MP | 8.91 | 8.85 | -0.7% | 8.99 | 8.96 |
| BMP 48 MP | 38.72 | 37.01 | -4.4% | 39.64 | 37.38 |
| JPEG 256 px | 23.07 | 22.92 | -0.6% | 23.13 | 23.02 |
| PNG 256 px | 105.26 | 104.93 | -0.3% | 105.31 | 104.99 |
| WebP 256 px | 368.95 | 331.30 | -10.2% | 369.95 | 332.91 |
| HEIC 256 px | 322.50 | 323.22 | +0.2% | 325.16 | 324.03 |
| AVIF 256 px | 270.97 | 270.78 | -0.1% | 281.36 | 271.05 |
| JPEG XL 256 px | 182.04 | 181.62 | -0.2% | 182.39 | 182.35 |
| GIF 256 px | 4.47 | 3.77 | -15.6% | 4.51 | 3.80 |
| Animated WebP 256 px | 31.43 | 30.73 | -2.2% | 31.75 | 31.53 |
| APNG 256 px | 12.27 | 11.63 | -5.2% | 12.51 | 12.10 |
| BMP 256 px | 8.00 | 8.17 | +2.1% | 8.40 | 8.68 |
| GIF 800 x 600 | 48.22 | 20.74 | -57.0% | 48.69 | 21.51 |
| Animated WebP 1080p | 317.16 | 110.17 | -65.3% | 317.62 | 110.62 |
| APNG 1080p | 102.51 | 51.53 | -49.7% | 102.72 | 51.91 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read is one input transfer, not process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 63.4795 ms
200 MP, 600004112 bytes, peak read 480000, 256px 78.4326 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 227.188 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 114.357 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51584958363](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51584958363) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 12949.9, 14356.9, 13723.1, 14720.2.
Peak working set in MiB for the entire benchmark in that order was 1025.3, 1110.0, 1129.7, 1127.0. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.9.2 | Median 0.9.5 | Time change | p95 0.9.2 | p95 0.9.5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 55.66 | 59.93 | +7.7% | 61.90 | 74.09 |
| JPEG 24 MP progressive | 143.39 | 146.57 | +2.2% | 165.54 | 174.76 |
| JPEG 48 MP baseline | 134.75 | 153.34 | +13.8% | 156.95 | 166.91 |
| PNG 4 MP RGB | 10.82 | 12.31 | +13.7% | 11.94 | 16.41 |
| PNG 12 MP RGBA | 90.79 | 107.27 | +18.2% | 93.67 | 117.75 |
| WebP 4 MP lossless | 13.55 | 18.06 | +33.3% | 14.10 | 21.91 |
| WebP 12 MP lossy | 173.83 | 182.31 | +4.9% | 183.35 | 204.41 |
| HEIC 12 MP 8-bit | 209.50 | 225.89 | +7.8% | 257.26 | 242.65 |
| HEIC 48 MP 10-bit | 911.06 | 1015.56 | +11.5% | 985.00 | 1068.66 |
| AVIF 4 MP 8-bit | 238.79 | 253.30 | +6.1% | 248.72 | 303.62 |
| AVIF 12 MP 10-bit | 803.45 | 747.52 | -7.0% | 933.30 | 839.89 |
| JPEG XL 12 MP lossy | 163.43 | 142.79 | -12.6% | 174.23 | 176.41 |
| JPEG XL 24 MP lossless | 561.71 | 447.42 | -20.3% | 700.51 | 500.73 |
| BMP 12 MP | 7.94 | 7.48 | -5.8% | 10.11 | 9.28 |
| BMP 48 MP | 43.85 | 37.49 | -14.5% | 71.09 | 66.15 |
| JPEG 256 px | 23.64 | 22.10 | -6.5% | 28.16 | 30.70 |
| PNG 256 px | 128.53 | 110.08 | -14.3% | 227.83 | 125.98 |
| WebP 256 px | 210.15 | 185.05 | -11.9% | 247.17 | 214.25 |
| HEIC 256 px | 270.94 | 233.19 | -13.9% | 287.23 | 249.41 |
| AVIF 256 px | 267.90 | 242.18 | -9.6% | 288.39 | 299.79 |
| JPEG XL 256 px | 171.48 | 160.89 | -6.2% | 191.76 | 198.48 |
| GIF 256 px | 2.54 | 3.71 | +46.1% | 2.84 | 4.55 |
| Animated WebP 256 px | 20.44 | 18.32 | -10.4% | 21.86 | 22.20 |
| APNG 256 px | 14.77 | 18.08 | +22.4% | 18.90 | 19.71 |
| BMP 256 px | 6.99 | 8.88 | +27.0% | 8.27 | 11.64 |
| GIF 800 x 600 | 23.99 | 14.72 | -38.7% | 28.56 | 16.06 |
| Animated WebP 1080p | 177.30 | 78.87 | -55.5% | 204.41 | 117.32 |
| APNG 1080p | 159.13 | 69.81 | -56.1% | 169.07 | 85.10 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read is one input transfer, not process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 46.1486 ms
200 MP, 600004112 bytes, peak read 480000, 256px 49.3447 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 163.574 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 85.5763 ms
Large raster tests passed
```
