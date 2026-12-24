# Stage 24 · Classic Photo Viewer UI 0.9.8

Windows AMD64, Windows ARM64 and macOS Apple silicon arm64 use the same native C++23 readers. Each distribution contains the architecture-specific implementation for that build. The registry now lists 222 suffixes. A suffix can cover multiple codecs or container variants, so this count does not imply universal decoding support.

## 0.9.6 · Documents and scans

* PDF and PDF-compatible AI keep inherited MediaBox and CropBox separately, intersect the resolved rectangles, honour page UserUnit and resolve indirect Rotate values. Composite TrueType glyphs take scaled component offsets and grid rounding into account.
* PDF and XPS use a bounded overview when the normal page would exceed 65,535 pixels on either axis or 32 Mi pixels. The overview's longest side is then limited to 4,096 pixels. Zoom uses retained drawing commands for the requested region. For scanned images the original sampling density still limits detail.
* Large DjVu image planes can be transferred in parallel. Page Up and Page Down change pages. The previous and next file buttons continue browsing the folder.
* The readers still support subsets of fonts, image compression, transparency, page commands and document containers. Private Illustrator editing data is outside the PDF path.

## 0.9.7 · Textures and scientific imagery

* Both components survive in supported uncompressed RG16, RG16F and RG32F texture layouts in DDS DX10 and KTX. Existing orientation and swizzle rules still apply. This fixes a case where a second channel could be lost or consumed as the next pixel.
* DICOM monochrome display supports LINEAR_EXACT and SIGMOID window functions in addition to standard linear windowing. This feature is for visual inspection only. It is unsuitable for medical diagnosis or calibrated measurement.
* **Investigation only.** The documented [ECW](https://gdal.org/en/stable/drivers/raster/ecw.html) and [MrSID](https://gdal.org/en/stable/drivers/raster/mrsid.html) integrations require vendor SDKs. No SDK, external tool or proxy thumbnail has been added. [WSQ](https://www.nist.gov/programs-projects/wsq-certification-procedure) requires a separate wavelet fingerprint decoder and conformance testing. ECW, MrSID and WSQ remain unsupported.

## 0.9.8 · Historical images and photography

| Input | Implemented behaviour and boundaries |
| --- | --- |
| MIFF | First raster. DirectClass and supported indexed images, integer depths 8, 16 and 32, grey, RGB, sRGB and supported YCbCr. Raw, run-length and zlib payloads, including legacy headers and profile lengths. No floating point or arbitrary extra channels. |
| CAL, CALS | CALS Type 1 bilevel Group 4 raster with orthogonal rotation. Unrelated files using the same suffix are outside this reader. |
| QTI, QTIF | Self-contained QuickTime still image description and data atoms. Packed 24/32-bit raw, JPEG and PNG payloads. No movie playback or remote media references. |
| Photo CD, FlashPix | Reuse shared chroma samples on the existing Photo CD path. FlashPix accepts clipped JPEG boundary tiles. Resolution and compression limits of the other paths still apply. |
| MPO | Read the MP index and expose additional JPEG pictures as pages, excluding designated preview entries. A bad optional index leaves the primary still available. |
| JPS, PNS | For a side-by-side pair of equal widths, page one is the complete image. The next two pages show the individual halves. |
| 360° | A 2:1 JPEG marked equirectangular in GPano XMP has a second view with the seam shifted by 180° using an exact pixel rotation. Ordinary panoramas open flat. No interactive spherical projection. |
| Motion Photo and Live Photo | Recognise selected embedded identifiers and show the still. Detection is best effort. No linked movie is opened or played. |

## Speed and image integrity

* JPEG uses a wider AC lookup on large images for both display and reduced decoding. The fallback still handles longer codes. Large BMP rows, WebP VP8 colour conversion and selected DjVu paths use the existing bounded decoder workers.
* On ARM64 the PNG Sub filter computes local prefix sums independently before combining the preceding pixel with a byte-table lookup. The scalar path remains available. Apple silicon also uses the IEEE CRC instructions where available.
* The macOS thumbnail stream uses positional file reads with a logical cursor. This avoids repositioning a buffered stream for independent ranges. Full images and thumbnails are checked separately.
* No benchmark input, quality setting, output resolution of ordinary photos, or frame timing was changed to raise the scores.

## Verification

The [release code](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/b33f9f006d6026cc7c6ab8cc6e72421903fe5d95438e84f3816534d65b80d4f5) is shared across the runs below. Later workflow changes schedule the same code on separate hosts. The first macOS 15 job timed out waiting for a runner. Qualification completed on Apple silicon with the macos-latest image. All five selected JUnit reports were checked for failures and skipped tests.

| Platform | Tests | Job |
| --- | ---: | --- |
| Windows x64 (AMD64) | 174 | [Clean-host qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51604790770) |
| Windows ARM64 | 174 | [Native suite](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51602620434/job/159494860759) |
| macOS Apple silicon arm64 | 169 | [Native suite and 100 MP viewer test](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51604284377) |
| Linux x86-64 and arm64 | 168 each | [Portable suites](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51602620434) |

The [first AMD64 run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51602620434/job/159494860705) failed one installer check. The staged installer and marker were gone, but the temporary directory was still present after 15 seconds. The full repeat on a fresh runner used the same installer code, timeout and tests. A passing repeat cannot rule out intermittent retention of the staging directory.

The [Windows source packages](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51602620420) and the Apple silicon source package were built in isolation. The [macOS package](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51606371080) uses the verified arm64 application and Quick Look extension. Both have ad hoc signatures. The package is unsigned and lacks Apple notarization. Gatekeeper can block installation. The 0.9.5 updater selection logic was checked against both Windows installer names and architectures.

### Additional cases

* On the [109 public inputs](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/b33f9f006d6026cc7c6ab8cc6e72421903fe5d95438e84f3816534d65b80d4f5/tests/stage24_corpus.jsonl) the first still and thumbnail were available for all 102 MIFFs, six MPOs and one JPS. Four MP indexes pointed to valid second pictures. The other two contained bad offsets and only the first picture was used. Returning to the first view preserved its pixels, including on a colour-managed sample. The JPS yielded the pair and both halves.
* For generated fixtures, 100 MIFFs and 100 QTIFs matched their source or the same native decoder on the extracted payload. In a separate set, 100 Type 1 CALS files matched both the source and an independent GDAL raster. Another CALS writer produced inverted bilevel data relative to its inputs. The viewer agreed with the independent reader on the inspected sample. No global inversion was applied.
* In the 668-file document comparison, 417 displays and 418 thumbnails succeeded in each version. No display or thumbnail fingerprint changed. The display counts were PDF 92/100, AI 69/73, XPS 96/100, DjVu 30/32, EPS 68/100, PS 40/230, CBZ 19/27 and CBR 3/6. Dedicated fixtures cover geometry, large-page zoom and the added formats. The counts include unsupported and invalid files.
* Independent test tools were used to generate or inspect reference files only. The installed readers, viewer, thumbnail handlers and benchmark use the project's C++ implementations.

The following suites ran on Linux x86-64 during the stage. The compatibility corpus was replayed after the performance changes. The last source change affected colour management on page changes only. The photographic view cases and platform suites were run again with that change. Sets overlap and include intentionally invalid files, generated cases and known failures. A matched expectation does not always mean that a file opened.

| Suite | Result |
| --- | --- |
| General compatibility | 2,736 results matched the reference, with 2,718 readable files, 18 known failures and 12,123 frames exercised. A separate set of 1,002 inputs matched at five thumbnail sizes, with 979 readable including partial images and posters. Another public set retained 257 readable and 16 expected rejections. |
| Layers and painting | All 536 files matched the previous display and thumbnail outcomes and reported pixel fingerprints, including the same three failures. |
| Professional and scientific | 1,071 cases, 1,038 displays and 1,039 thumbnails. Across 1,962 specialist comparisons and 1,797 five-size thumbnail comparisons, only two KTX images changed. Direct inspection verified every pixel of both 16×16 textures. The RG16F and RG32F source pairs are (0, 1) and the new BGRA bytes are (0, 255, 0, 255). 1,200 specialist pixel cases, 900 scientific and medical cases, 63 JPEG XT base images with thumbnails, 40 JP2 checks and 102 X3F and SRF files. |
| Raster and HDR | 144 JPEG groups, 3,412 exact TIFF matches and 237 malformed TIFF rejections. 2,100 generated raster tests for display and two thumbnail sizes. JPEG XR suites including 66 linear images. ICC and transfer ramps, EXR B44, B44A, DWAA and DWAB, multipart and deep data, ACES and exchange primaries. |
| Animation | 135 GIF and 100 APNG playback comparison logs unchanged. Three suites of 100 AVIS sequences and a 72-frame streaming test passed pixel and timing checks. Frame checks covered 300 animated WebP files with 17,403 frames and seven additional YTLR animations with 337 frames. |
| Vectors and motion | 1,689 inputs, 1,546 matching readable files and the same 143 known failures. The playback probe visited 76,479 frames. Frame counts, durations and reported image and thumbnail fingerprints matched 0.9.5. |

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 0.9.5 ports tree at [fe21b3c](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/fe21b3c94088f1a96829840f2ed06b859938d9219a69e3b8f73410bee3cf4a5c). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 0.9.5, 0.9.8, 0.9.8, 0.9.5. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 0.9.8 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 8675.09 → 8821.57 (+1.7%) | 9811.70 → 10065.21 (+2.6%) | 17728.11 → 17837.41 (+0.6%) | 9432.93 → 9590.73 (+1.7%) |
| Windows ARM64 | 13296.36 → 14467.68 (+8.8%) | 14207.17 → 15238.94 (+7.3%) | 23613.52 → 24972.49 (+5.8%) | 14175.96 → 15358.54 (+8.3%) |
| macOS Apple silicon (arm64) | 12109.19 → 13221.45 (+9.2%) | 13059.71 → 14306.65 (+9.5%) | 23305.20 → 24743.67 (+6.2%) | 13023.68 → 14178.12 (+8.9%) |

## Per-case results

### Windows x64 (AMD64)

[Actions run 51604790770](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51604790770) · AMD EPYC 7763 64-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2

Individual Overall scores in execution order were 9307.7, 9564.5, 9617.0, 9558.2.
Peak working set in MiB for the entire benchmark in that order was 584.3, 583.9, 583.9, 584.0. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.9.5 | Median 0.9.8 | Time change | p95 0.9.5 | p95 0.9.8 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 81.15 | 81.57 | +0.5% | 88.58 | 92.18 |
| JPEG 24 MP progressive | 248.41 | 252.29 | +1.6% | 258.30 | 258.66 |
| JPEG 48 MP baseline | 203.88 | 232.34 | +14.0% | 216.75 | 243.01 |
| PNG 4 MP RGB | 21.23 | 21.11 | -0.5% | 21.35 | 22.35 |
| PNG 12 MP RGBA | 82.11 | 81.99 | -0.1% | 84.95 | 84.51 |
| WebP 4 MP lossless | 36.41 | 35.87 | -1.5% | 36.74 | 36.19 |
| WebP 12 MP lossy | 435.33 | 359.76 | -17.4% | 439.51 | 372.29 |
| HEIC 12 MP 8-bit | 386.76 | 368.58 | -4.7% | 393.02 | 372.79 |
| HEIC 48 MP 10-bit | 1493.47 | 1421.85 | -4.8% | 1510.69 | 1432.59 |
| AVIF 4 MP 8-bit | 369.21 | 371.82 | +0.7% | 375.96 | 381.32 |
| AVIF 12 MP 10-bit | 1272.63 | 1287.10 | +1.1% | 1277.03 | 1301.57 |
| JPEG XL 12 MP lossy | 240.88 | 241.55 | +0.3% | 243.69 | 248.03 |
| JPEG XL 24 MP lossless | 842.17 | 814.50 | -3.3% | 853.15 | 831.46 |
| BMP 12 MP | 10.21 | 9.25 | -9.4% | 10.27 | 9.51 |
| BMP 48 MP | 40.86 | 35.44 | -13.3% | 41.44 | 36.80 |
| JPEG 256 px | 26.64 | 23.88 | -10.4% | 26.72 | 25.82 |
| PNG 256 px | 115.41 | 117.42 | +1.7% | 118.46 | 119.37 |
| WebP 256 px | 448.19 | 364.26 | -18.7% | 453.78 | 387.44 |
| HEIC 256 px | 390.33 | 404.55 | +3.6% | 400.81 | 414.14 |
| AVIF 256 px | 375.50 | 378.12 | +0.7% | 383.46 | 385.91 |
| JPEG XL 256 px | 248.36 | 249.90 | +0.6% | 254.87 | 257.41 |
| GIF 256 px | 3.81 | 3.73 | -1.9% | 3.92 | 3.91 |
| Animated WebP 256 px | 34.13 | 34.06 | -0.2% | 37.59 | 35.04 |
| APNG 256 px | 14.85 | 14.61 | -1.7% | 15.08 | 14.71 |
| BMP 256 px | 12.53 | 12.96 | +3.5% | 12.66 | 13.32 |
| GIF 800 x 600 | 16.88 | 16.87 | -0.1% | 17.18 | 17.15 |
| Animated WebP 1080p | 179.87 | 175.94 | -2.2% | 186.72 | 192.32 |
| APNG 1080p | 72.03 | 72.34 | +0.4% | 72.45 | 73.31 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures one input transfer. It excludes process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 86.78 ms
200 MP, 600004112 bytes, peak read 480000, 256px 134.218 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 595.657 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 296.393 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51602620434](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51602620434) · Cobalt 200 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 13978.3, 15102.8, 15614.3, 14373.6.
Peak working set in MiB for the entire benchmark in that order was 590.0, 591.2, 589.6, 591.0. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.9.5 | Median 0.9.8 | Time change | p95 0.9.5 | p95 0.9.8 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 69.49 | 70.36 | +1.2% | 73.19 | 71.63 |
| JPEG 24 MP progressive | 160.23 | 163.98 | +2.3% | 193.28 | 167.00 |
| JPEG 48 MP baseline | 135.14 | 138.83 | +2.7% | 138.15 | 139.63 |
| PNG 4 MP RGB | 11.31 | 8.56 | -24.3% | 11.58 | 8.64 |
| PNG 12 MP RGBA | 69.86 | 62.99 | -9.8% | 70.70 | 63.50 |
| WebP 4 MP lossless | 26.78 | 26.61 | -0.6% | 26.95 | 27.38 |
| WebP 12 MP lossy | 261.54 | 188.42 | -28.0% | 262.20 | 194.16 |
| HEIC 12 MP 8-bit | 240.33 | 243.54 | +1.3% | 241.80 | 253.06 |
| HEIC 48 MP 10-bit | 916.62 | 921.21 | +0.5% | 926.70 | 926.95 |
| AVIF 4 MP 8-bit | 209.07 | 208.75 | -0.1% | 211.40 | 209.35 |
| AVIF 12 MP 10-bit | 714.88 | 724.57 | +1.4% | 718.36 | 726.26 |
| JPEG XL 12 MP lossy | 137.70 | 137.36 | -0.2% | 139.57 | 140.43 |
| JPEG XL 24 MP lossless | 392.91 | 374.04 | -4.8% | 397.66 | 380.54 |
| BMP 12 MP | 7.57 | 4.67 | -38.4% | 8.38 | 5.07 |
| BMP 48 MP | 34.06 | 19.07 | -44.0% | 34.64 | 19.57 |
| JPEG 256 px | 20.46 | 18.64 | -8.9% | 20.71 | 18.79 |
| PNG 256 px | 89.91 | 80.95 | -10.0% | 90.41 | 81.83 |
| WebP 256 px | 268.17 | 192.85 | -28.1% | 278.66 | 201.09 |
| HEIC 256 px | 287.23 | 289.53 | +0.8% | 288.69 | 290.27 |
| AVIF 256 px | 216.26 | 216.51 | +0.1% | 217.18 | 217.62 |
| JPEG XL 256 px | 146.38 | 142.14 | -2.9% | 148.14 | 144.15 |
| GIF 256 px | 3.16 | 3.63 | +14.8% | 3.20 | 3.72 |
| Animated WebP 256 px | 27.43 | 26.37 | -3.9% | 27.50 | 27.11 |
| APNG 256 px | 11.03 | 8.75 | -20.6% | 11.48 | 9.52 |
| BMP 256 px | 6.99 | 6.85 | -2.1% | 7.05 | 6.91 |
| GIF 800 x 600 | 19.41 | 19.36 | -0.2% | 20.49 | 19.49 |
| Animated WebP 1080p | 96.19 | 94.71 | -1.5% | 97.57 | 95.15 |
| APNG 1080p | 49.61 | 42.67 | -14.0% | 50.77 | 43.32 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures one input transfer. It excludes process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 53.9057 ms
200 MP, 600004112 bytes, peak read 480000, 256px 62.3247 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 180.503 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 90.481 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51604284377](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51604284377) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 12832.9, 14118.1, 14238.1, 13214.5.
Peak working set in MiB for the entire benchmark in that order was 1098.1, 1112.8, 1112.9, 1112.9. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.9.5 | Median 0.9.8 | Time change | p95 0.9.5 | p95 0.9.8 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 76.38 | 60.63 | -20.6% | 95.32 | 67.46 |
| JPEG 24 MP progressive | 171.10 | 172.30 | +0.7% | 191.58 | 194.58 |
| JPEG 48 MP baseline | 177.71 | 187.50 | +5.5% | 198.60 | 199.90 |
| PNG 4 MP RGB | 9.88 | 7.89 | -20.1% | 14.27 | 10.58 |
| PNG 12 MP RGBA | 119.04 | 105.09 | -11.7% | 160.39 | 116.77 |
| WebP 4 MP lossless | 15.90 | 17.41 | +9.5% | 20.49 | 20.12 |
| WebP 12 MP lossy | 245.17 | 184.05 | -24.9% | 265.97 | 249.26 |
| HEIC 12 MP 8-bit | 281.63 | 258.43 | -8.2% | 307.97 | 301.69 |
| HEIC 48 MP 10-bit | 1084.22 | 1063.89 | -1.9% | 1209.67 | 1186.02 |
| AVIF 4 MP 8-bit | 271.75 | 254.51 | -6.3% | 331.11 | 324.45 |
| AVIF 12 MP 10-bit | 971.32 | 938.73 | -3.4% | 1104.23 | 1002.95 |
| JPEG XL 12 MP lossy | 146.87 | 152.70 | +4.0% | 152.14 | 202.06 |
| JPEG XL 24 MP lossless | 608.09 | 638.45 | +5.0% | 659.52 | 677.81 |
| BMP 12 MP | 5.41 | 5.37 | -0.7% | 7.53 | 5.91 |
| BMP 48 MP | 22.35 | 14.69 | -34.3% | 26.11 | 18.41 |
| JPEG 256 px | 31.31 | 25.99 | -17.0% | 36.65 | 29.99 |
| PNG 256 px | 141.30 | 120.56 | -14.7% | 148.55 | 139.75 |
| WebP 256 px | 233.21 | 170.60 | -26.8% | 245.60 | 246.08 |
| HEIC 256 px | 300.18 | 294.92 | -1.8% | 320.70 | 330.44 |
| AVIF 256 px | 263.31 | 253.65 | -3.7% | 295.65 | 304.10 |
| JPEG XL 256 px | 145.74 | 136.29 | -6.5% | 169.53 | 158.99 |
| GIF 256 px | 2.72 | 2.27 | -16.5% | 3.91 | 3.10 |
| Animated WebP 256 px | 20.24 | 20.28 | +0.2% | 22.79 | 23.11 |
| APNG 256 px | 13.26 | 13.26 | +0.0% | 18.10 | 17.11 |
| BMP 256 px | 8.24 | 9.68 | +17.4% | 9.22 | 12.16 |
| GIF 800 x 600 | 17.70 | 17.60 | -0.5% | 22.77 | 19.67 |
| Animated WebP 1080p | 79.03 | 83.61 | +5.8% | 86.56 | 100.41 |
| APNG 1080p | 69.41 | 55.28 | -20.3% | 73.98 | 86.49 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures one input transfer. It excludes process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 46.6076 ms
200 MP, 600004112 bytes, peak read 480000, 256px 87.9747 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 209.945 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 109.069 ms
Large raster tests passed
```

## macOS file reads and Quick Look

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51601731306) on a separate Apple silicon machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 0.9.5, 0.9.8, 0.9.8, 0.9.5 order. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 0.9.5 sum (ms) | 0.9.8 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 4148.17 | 4132.62 | -7.6% |
| 96 px | 10 | 1130.47 | 1120.43 | -17.8% |
| 128 px | 10 | 1095.72 | 1137.08 | -12.9% |
| 256 px | 10 | 1179.81 | 1100.41 | -17.4% |
| 512 px | 10 | 1196.77 | 1245.94 | -4.8% |
| 1024 px | 10 | 1320.46 | 1289.78 | -7.5% |
| All thumbnails | 50 | 5923.23 | 5893.63 | -12.2% |

Process peak RSS in execution order (MiB) was 915.5, 910.2, 893.9, 883.2. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 0.9.5 → 0.9.8 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 76.80 → 80.78 | 25.17 → 20.89 | 24.79 → 18.88 | 25.91 → 23.73 | 36.40 → 41.97 | 67.54 → 74.45 |
| JPEG 24 MP progressive | 185.45 → 175.35 | — | — | — | — | — |
| JPEG 48 MP baseline | 180.16 → 187.23 | — | — | — | — | — |
| PNG 4 MP RGB | 11.16 → 9.21 | — | — | — | — | — |
| PNG 12 MP RGBA | 122.02 → 118.24 | 121.85 → 114.10 | 121.31 → 117.54 | 128.65 → 117.24 | 139.60 → 147.81 | 159.62 → 147.63 |
| WebP 4 MP lossless | 14.97 → 16.41 | — | — | — | — | — |
| WebP 12 MP lossy | 216.98 → 189.87 | 212.26 → 180.61 | 207.24 → 183.49 | 217.28 → 189.33 | 229.51 → 184.90 | 230.69 → 203.29 |
| HEIC 12 MP 8-bit | 270.01 → 286.55 | 312.37 → 303.25 | 277.43 → 309.56 | 306.20 → 293.29 | 311.23 → 341.56 | 317.37 → 351.67 |
| HEIC 48 MP 10-bit | 1029.80 → 1085.32 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 234.60 → 259.91 | 254.32 → 293.53 | 260.94 → 294.81 | 279.61 → 270.62 | 266.84 → 309.18 | 267.53 → 277.87 |
| AVIF 12 MP 10-bit | 838.26 → 862.10 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 169.45 → 173.61 | 146.73 → 168.07 | 147.36 → 169.00 | 154.22 → 163.56 | 148.02 → 168.22 | 202.07 → 171.11 |
| JPEG XL 24 MP lossless | 622.54 → 594.87 | — | — | — | — | — |
| GIF 800 x 600 | — | 5.54 → 3.30 | 4.22 → 2.50 | 3.77 → 3.68 | 4.89 → 4.21 | 2.25 → 1.84 |
| Animated WebP 1080p | — | 21.65 → 18.87 | 22.17 → 19.30 | 29.34 → 18.80 | 25.52 → 20.88 | 32.25 → 21.98 |
| APNG 1080p | — | 16.24 → 11.19 | 15.39 → 12.87 | 15.34 → 11.68 | 16.97 → 13.35 | 19.94 → 19.09 |
| BMP 12 MP | 25.96 → 15.46 | 14.35 → 6.63 | 14.87 → 9.13 | 19.50 → 8.48 | 17.79 → 13.86 | 21.21 → 20.86 |
| BMP 48 MP | 150.02 → 77.72 | — | — | — | — | — |

Across this set the ratio of total time changed by −0.4% for photos and −0.5% for thumbnails. The largest cases account for most of the wall time. The geometric mean above weights each case equally. Neither metric guarantees a gain for every image or machine.

The comparison used the performance build [019c79b](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/019c79be30a23cf45e97a457c8100afa648f34d9fa30e46bc5cb01f38f67ec55). The remaining code change applies colour management when revisiting a stereo or panorama page. These inputs have no such pages. CPV-2 and the native regression jobs use the release code.
