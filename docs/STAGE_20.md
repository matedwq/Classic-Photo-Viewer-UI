# Stage 20 · Classic Photo Viewer UI 0.8.6

[Stable installers and platform sources](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.8.6) · [Camera test manifest](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/stage20/0.8.6/tools/stage20_raw.jsonl) · [Roadmap](ROADMAP_AFTER_0.7.7.md)

All three targets use the project's native C++23 decoders. The operating system provides the windowing and shell interfaces. Each installer includes the thumbnail integration for its platform. This release keeps the CPV-2 inputs and score definitions unchanged.

## 0.8.4 · Sensor decoding

* **Sony**. Compression 32766 has its own wavelet decoder. It checks tile placement, bounds and subband lengths, reconstructs the planes and applies the measured response curve. Four ILCE-7M5 originals cover Compressed and Compressed HQ in 7040×4688 and 4640×3088 modes. The complete sensor word streams agree with the independent reference. These are single-tile samples. The four-tile code has no equivalent camera qualification. Other camera models and compression variants require separate validation. Existing lossless JPEG ARW profiles keep their own packing rules.
* **Nikon**. HE and HE★ use parallel vertical reconstruction on independent strips. The Z6III profiles include 4048×4040, 6064×3416 and 6064×4040. The raw sample comparison includes Z8 and Z9 files.
* **Canon**. A CR3 reduced plane is eligible when its geometry, Bayer order and matching camera profile pass the layout checks. Camera preview, reduced sensor image and main exposure are distinct paths. The full viewer keeps the main exposure when supported.
* **Fujifilm**. Corrected long escapes in the compressed 16-bit data and the white point for 16-bit GFX. The tests include 100 MP GFX and existing X-Trans modes.
* **Panasonic**. Added RW2 profiles for DC-S1H, S1R, S1RM2, GH6, G9M2, G110, G100D, TZ95 and TZ95D. Coverage depends on the recorded mode and geometry.
* **Olympus and OM System**. Added high-resolution OM-1 Mark II, OM-3, OM-5 and OM-5 Mark II profiles. The 14-bit mode has a distinct compressed header and sample alignment.

## 0.8.5 · Additional camera families

* **Kodak**. DCS460D, EOSDCS1B and EOSDCS3C use the coded sensor plane and the camera's 256-entry curve. DCS520C and DCS560C use lossless JPEG, a camera-specific padding rule and the 4096-entry curve from the private IFD. All 22,052,160 input values across these five originals matched the reference after unpacking. All five gained a viewer result and a thumbnail.
* **Medium format**. Added the Hasselblad CFV 100C electronic shutter profile. Replayed Phase One IIQ, Hasselblad 3FR and FFF, Leica, Pentax and Sigma files. The separate SRF/X3F suite includes preview paths. An embedded Sigma preview does not establish full Foveon color accuracy.
* **File discovery**. Added .dcs and .drf to the file lists on each platform. The decoder still requires a recognized signature and a supported sensor layout. The five verified Kodak originals have TIFF containers. There is no verified standalone DRF decoder claim. K25, BAY, CAP and Rawzor RWZ still lack the original files and layout evidence required by the plan.

## 0.8.6 · Development and thumbnails

* Edge-aware interpolation now covers more Bayer profiles. The black-level lookup handles repeating 2×2 patterns. Separate white points and color matrices are selected by camera mode. A conservative highlight estimate uses the surviving channels only when they agree after white balance. Fully clipped or strongly colored highlights cannot be reconstructed reliably.
* For linear DNG with lens gain and no geometric warp, apply the gain during output. This saves a full three-float intermediate per pixel. Warped images retain the resampling path. Tests compare the direct path with an identity warp and cover orientation and black-level correction. Existing Pentax Pixel Shift support is specific to the supported multi-exposure layouts.
* The mobile checks include iPhone 12 Pro and Galaxy S22 and S23 family linear DNGs. They exercise the image data used by ProRAW and Expert RAW. Some originals lack an unambiguous capture-app tag. This release makes no claim to reproduce proprietary phone processing, every gain map or every multi-frame combination.
* Embedded thumbnails can be used immediately without developing the full sensor. Where possible, large rasters split area integration into at most four bands on complete output rows. Adjacent bands use complementary weights at fractional boundaries. Streamed bitmaps use bounded input batches. GIF and WebP can reuse the first frame when the canvas and alpha rules allow it. These paths keep the requested resolution, alpha and integer rounding.

## Reproducing the camera checks

Build the release-mode static libraries in the [qualification branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage20/0.8.6). On Linux AMD64 run the following from the checkout root. The driver accepts a local SHA-256 cache or individually downloads and verifies originals from [raw.pixls.us](https://raw.pixls.us/). Add an ID filter such as --id 8846 for one original.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --target cpv_thumbnail_core --parallel 4
    c++ -std=c++23 -O3 -Isrc tests/p60_raw_probe.cpp build/libcpv_thumbnail_core.a build/libcpv_codec.a -pthread -o build/raw-probe
    python3 tools/stage20_replay.py build/raw-probe --fetch

The public [ARW6 bitstream description](https://github.com/abbradar/arw6_decode#the-bitstream) and [wavelet format notes](https://github.com/A2Sumie/NijiN.WaveletRawDec/blob/main/docs/SPECIFICATION.md) describe the recorded format. A synthetic 12-bit low-frequency ramp measured the 4096-value response in the decoder. The qualification process used independent offline measurements with LibRaw 0.22.2 and nijinWVDC 0.4.0. These programs, their source and the original photographs are absent from the product. Sensor hashes cover little-endian unpacked words before color rendering. A matching sensor hash does not imply a particular manufacturer's rendered look.

## Camera results

The combined comparison contains **586 distinct public originals**, deduplicated across the 454-file camera corpus, 74 targeted camera controls and 72 DNGs. All 586 opened and produced a 256 px thumbnail. The viewer developed 578 from sensor data. Eight files have JPEG signatures. One is a JPEG named .dng (#3839) and seven Raspberry Pi files show the JPEG image without unpacking the appended BRCM data. None of these eight count as a sensor decode. On 0.8.3, 541 already produced a sensor image, 32 supplied a camera preview and five failed to open. The 37 additional sensor images come from Panasonic (14), Nikon (6), Kodak (5), Sony (4), OM System (4), Fujifilm (3) and Hasselblad (1).

* The unpacked words and rendered dimensions matched for all 541 existing sensor decodes. The final rendered pixels changed on 241 of these files after the color and interpolation changes. This comparison tracks differences and cannot certify subjective color accuracy.
* Of 581 previously available thumbnails, 561 were byte-identical by the pixel digest. The 20 changed results used the native DNG rendering path. All 69 previously available thumbnails in the targeted 74-file set matched. The five new thumbnails are Kodak originals.
* Independent unpacking checks on 74 files matched all words on 73 files. On Panasonic DC-S1R #3652 the 8392×5620 active region matched exactly. In the unused margins, 1,576 values differed because the camera stores out-of-range codes there.
* The DNG and PEF checks include the six K-1, K-1 Mark II and K-3 Mark III Pixel Shift originals #2471, #2474, #3348, #3353, #5833 and #5834. The 50 MP Samsung controls include #6697 and #7104 at 8160×6120. The iPhone 12 Pro example #4264 displayed at 3024×4032.

## Regression evidence

| Suite | Result |
| --- | --- |
| [Native builds and CTest](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51502936933) | Windows x64 (AMD64) and Windows ARM64 passed 170/170 each, macOS 26 on a virtual Apple M1 passed 165/165, Linux x64 and ARM64 passed 164/164 each. AppKit opened a generated 100 MP image. Quick Look returned a reply inside the sandbox. |
| Packaging | Built the [Windows source kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51502936932) and the Apple silicon kit independently. Verified machine types and the update choice for both Windows clients. The [PKG job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51504597885) expanded the installer and compared the app and extension with the tested bundle. The PKG is unsigned and the app is ad hoc signed without notarization. Gatekeeper and Finder activation depend on local policy. |
| Public compatibility | All 2,736 outcomes matched. 2,718 files displayed and produced thumbnails, including 25 partial results, five base images or overviews and two posters. 18 expected rejections remain. |
| Additional inputs | All 1,002 outcomes matched at 96, 128, 256, 512 and 1024 px. 979 were readable including partial results and posters. |
| Professional formats | 1,071 inputs. 1,038 displayed and 1,039 produced thumbnails. |
| Specialist formats | 1,962 outcomes including 1,717 full results, one preview and 244 rejections. 8,985 thumbnail digests on 1,797 inputs matched 0.8.3. Passed 1,200 independent specialist pixel checks. |
| Vectors and animation | 1,689 matched. Verified 17,403 WebP frames across 300 animations and 337 additional YTLR frames. Three sets of 100 AVIF sequences passed independent pixel and timing checks. |
| TIFF | 3,412 exact comparisons and 237 malformed inputs rejected, with unchanged source hashes. |
| Additional controls | 102 SRF/X3F files, 1,600 RAW layout cases, 63 JPEG XT SDR bases and thumbnails, 400 JPEG header gaps, 2,100 generated raster controls, JPEG XR and animation checks. |

The corpora ran on the Linux AMD64 development host. They can overlap and should not be added together. Native tests, application checks and CPV-2 ran on the indicated hosted machines. Source and build settings match the [qualified revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/bcdfabd5ccc0f36e15986b0666cf2b111280e524310e0d6622e5e0895665248e).

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 0.8.3 ports tree at [12bf367](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/12bf36794bc0ba9984b5c0e4d9c205e640c5ad9710154affc0559cc026c243b7). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 0.8.3, 0.8.6, 0.8.6, 0.8.3. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 0.8.6 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 8356.04 → 8435.79 (+1.0%) | 8398.22 → 9005.06 (+7.2%) | 8603.88 → 8655.38 (+0.6%) | 8384.60 → 8512.87 (+1.5%) |
| Windows ARM64 | 11681.24 → 11671.63 (-0.1%) | 10436.81 → 11412.74 (+9.4%) | 9124.27 → 9064.09 (-0.7%) | 11268.53 → 11354.72 (+0.8%) |
| macOS Apple silicon (arm64) | 12915.99 → 15494.33 (+20.0%) | 13026.66 → 15213.93 (+16.8%) | 11592.68 → 11700.48 (+0.9%) | 12771.22 → 15037.43 (+17.7%) |

## Repeated Apple silicon measurements

A [second native job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51503113572) reversed the order on another virtual Apple M1. The two jobs varied in absolute speed, so the summary uses the geometric mean of the two within-host throughput ratios. All four values in each row below are CPV-2 scores.

| Job order | Version | Photo | Thumbnail | Animation | Overall |
| --- | --- | ---: | ---: | ---: | ---: |
| Old first | 0.8.3 | 12915.99 | 13026.66 | 11592.68 | 12771.22 |
| Old first | 0.8.6 | 15494.33 | 15213.93 | 11700.48 | 15037.43 |
| New first | 0.8.3 | 11950.14 | 11056.27 | 11426.21 | 11802.62 |
| New first | 0.8.6 | 12223.20 | 14019.85 | 10926.23 | 12249.41 |
| Combined | Change | +10.8% | +21.7% | -1.8% | +10.5% |

Thumbnails improved on both hosts (+16.8% and +26.8%). Animation varied between +0.9% and -4.4%. The results do not establish an improvement for every workload.

## File thumbnails on Apple silicon

The [macOS 15 comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51505189674) passed the same ten encoded files through cpv::mac::thumbnail, including file open, reading, admission and decoding. The harness prepares the files once. Each program warms each case once and times nine calls to produce a 256 px thumbnail. Each column averages two medians in the same balanced order as the primary job. The tests compare dimensions, alpha flags and every output byte. They exclude Finder scheduling, the system cache of finished thumbnails and extension launch time.

| File | 0.8.3 ms | 0.8.6 ms | Time change |
| --- | ---: | ---: | ---: |
| JPEG 12 MP baseline | 20.90 | 19.98 | -4.4% |
| PNG 12 MP RGBA | 103.86 | 96.99 | -6.6% |
| WebP 12 MP lossy | 190.54 | 164.65 | -13.6% |
| HEIC 12 MP 8-bit | 230.00 | 218.02 | -5.2% |
| AVIF 4 MP 8-bit | 209.37 | 218.10 | +4.2% |
| JPEG XL 12 MP lossy | 202.77 | 239.54 | +18.1% |
| GIF 800 x 600 | 3.69 | 2.52 | -31.5% |
| Animated WebP 1080p | 20.93 | 17.23 | -17.6% |
| APNG 1080p | 13.03 | 12.03 | -7.7% |
| BMP 12 MP | 14.45 | 12.40 | -14.2% |
| **Sum of case medians** | **1009.53** | **1001.47** | **-0.8%** |

The [reversed-order job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51505840508) used the same files and a second virtual M1. All 50 file and size combinations were checked byte for byte. At 256 px the repeated-call median and nearest-rank p95 use 21 observations per case. At other sizes we used five calls and report the median. The first request for each size includes opening the file. OS page caches were not flushed.

| Edge | First calls 0.8.3 ms | First calls 0.8.6 ms | Warm 0.8.3 ms | Warm 0.8.6 ms | Warm change |
| --- | ---: | ---: | ---: | ---: | ---: |
| 96 | 894.37 | 885.07 | 893.64 | 908.70 | +1.7% |
| 128 | 927.11 | 894.54 | 904.94 | 900.26 | -0.5% |
| 256 | 1052.77 | 1039.30 | 926.98 | 929.68 | +0.3% |
| 512 | 999.55 | 938.75 | 970.60 | 947.07 | -2.4% |
| 1024 | 1016.26 | 978.43 | 1016.62 | 985.63 | -3.0% |

Each total is the sum of ten per-case times averaged across two processes for that version. Peak resident memory over the whole sequence was new1 386.7 MiB, old1 381.7 MiB, old2 380.8 MiB, new2 377.3 MiB. This includes retained output for pixel comparison.

| File at 256 px, second host | Median 0.8.3 ms | Median 0.8.6 ms | Change | p95 0.8.3 ms | p95 0.8.6 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 19.27 | 19.20 | -0.4% | 19.78 | 19.89 |
| PNG 12 MP RGBA | 91.45 | 95.18 | +4.1% | 96.22 | 97.34 |
| WebP 12 MP lossy | 164.59 | 162.42 | -1.3% | 189.54 | 166.25 |
| HEIC 12 MP 8-bit | 207.25 | 211.31 | +2.0% | 227.59 | 215.91 |
| AVIF 4 MP 8-bit | 201.38 | 206.70 | +2.6% | 219.46 | 229.52 |
| JPEG XL 12 MP lossy | 192.44 | 192.86 | +0.2% | 209.96 | 202.90 |
| GIF 800 x 600 | 3.61 | 1.91 | -47.2% | 4.23 | 2.29 |
| Animated WebP 1080p | 20.01 | 16.95 | -15.3% | 21.58 | 21.62 |
| APNG 1080p | 12.42 | 11.05 | -11.0% | 14.30 | 13.45 |
| BMP 12 MP | 14.54 | 12.10 | -16.8% | 17.63 | 14.22 |

The warm 256 px totals changed by −0.8% on the first host and +0.3% on the second. GIF, animated WebP, APNG and BMP were consistently faster. AVIF was slower on both file runs (+4.2% and +2.6%). JPEG XL varied from +18.1% to +0.2%. CPV-2 scores and total file-processing times weight the formats differently. Neither measures end-to-end Finder latency.

## Local RAW comparison

One original per row, 0.8.3 versus 0.8.6, Linux AMD64. The probe times thumbnail stream processing and full image decode separately after input is in memory. Four runs per build, balanced order, median in milliseconds. Decoding the newly supported sensor data can cost more than displaying the much smaller embedded preview. The two outputs are labeled separately.

| Original | Thumbnail 0.8.3 | Thumbnail 0.8.6 | Viewer 0.8.3 | Viewer 0.8.6 |
| --- | ---: | ---: | ---: | ---: |
| Nikon Z9 (#5147) | 4.62 | 4.15 | 1430.99 | 798.92 |
| Canon EOS R5 Mark II CRAW (#7882) | 40.82 | 36.39 | 2918.24 | 2775.93 |
| Fujifilm X-E5 (#8508) | 72.28 | 81.70 | 1199.06 | 1109.05 |
| Apple iPhone 12 Pro (#4264) | 83.08 | 89.94 | 236.91 | 273.31 |
| Samsung S22 family (#6261) | 626.82 | 728.24 | 519.33 | 526.41 |
| Sony ILCE-7M5 (#8846) | 11.37 | 10.45 | 273.93 preview | 516.78 |
| Kodak DCS560C (#581) | failed | 76.01 | failed | 105.31 |

## Per-case results

### Windows x64 (AMD64)

[Actions run 51502936933](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51502936933) · AMD EPYC 7763 64-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2

Individual Overall scores in execution order were 8282.6, 8558.7, 8467.0, 8486.6.
Peak working set in MiB for the entire benchmark in that order was 584.4, 584.0, 583.9, 584.3. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.8.3 | Median 0.8.6 | Time change | p95 0.8.3 | p95 0.8.6 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 83.40 | 82.79 | -0.7% | 89.59 | 96.45 |
| JPEG 24 MP progressive | 256.95 | 258.47 | +0.6% | 269.40 | 270.80 |
| JPEG 48 MP baseline | 219.87 | 211.40 | -3.9% | 240.84 | 217.92 |
| PNG 4 MP RGB | 21.16 | 21.43 | +1.3% | 23.02 | 21.73 |
| PNG 12 MP RGBA | 84.45 | 84.37 | -0.1% | 85.96 | 86.44 |
| WebP 4 MP lossless | 36.32 | 36.37 | +0.1% | 37.98 | 37.27 |
| WebP 12 MP lossy | 439.71 | 441.16 | +0.3% | 442.01 | 444.65 |
| HEIC 12 MP 8-bit | 399.29 | 376.99 | -5.6% | 410.81 | 393.13 |
| HEIC 48 MP 10-bit | 1517.34 | 1451.97 | -4.3% | 1548.79 | 1466.59 |
| AVIF 4 MP 8-bit | 386.54 | 379.68 | -1.8% | 395.27 | 382.77 |
| AVIF 12 MP 10-bit | 1304.41 | 1276.14 | -2.2% | 1310.26 | 1288.12 |
| JPEG XL 12 MP lossy | 368.08 | 363.23 | -1.3% | 378.55 | 372.35 |
| JPEG XL 24 MP lossless | 834.22 | 828.43 | -0.7% | 886.40 | 838.50 |
| BMP 12 MP | 10.61 | 10.99 | +3.6% | 10.87 | 11.98 |
| BMP 48 MP | 41.22 | 46.27 | +12.2% | 44.23 | 48.36 |
| JPEG 256 px | 26.93 | 26.94 | +0.0% | 27.27 | 27.30 |
| PNG 256 px | 116.06 | 115.90 | -0.1% | 122.23 | 118.75 |
| WebP 256 px | 452.59 | 450.47 | -0.5% | 459.12 | 454.80 |
| HEIC 256 px | 408.73 | 406.37 | -0.6% | 416.09 | 419.33 |
| AVIF 256 px | 397.48 | 387.41 | -2.5% | 409.39 | 394.71 |
| JPEG XL 256 px | 384.44 | 371.22 | -3.4% | 393.12 | 379.54 |
| GIF 256 px | 6.88 | 4.85 | -29.5% | 7.13 | 5.02 |
| Animated WebP 256 px | 43.10 | 35.13 | -18.5% | 44.55 | 36.54 |
| APNG 256 px | 18.01 | 15.54 | -13.7% | 18.41 | 16.11 |
| BMP 256 px | 12.19 | 13.14 | +7.9% | 12.46 | 13.33 |
| GIF 800 x 600 | 39.25 | 39.21 | -0.1% | 39.45 | 39.78 |
| Animated WebP 1080p | 354.50 | 354.73 | +0.1% | 360.86 | 363.37 |
| APNG 1080p | 137.55 | 135.11 | -1.8% | 143.32 | 140.67 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read is one input transfer, not process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 95.5703 ms
200 MP, 600004112 bytes, peak read 480000, 256px 133.897 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 598.327 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 297.904 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51502936933](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51502936933) · Cobalt 100 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 11216.6, 11345.3, 11364.1, 11320.5.
Peak working set in MiB for the entire benchmark in that order was 585.5, 588.0, 584.0, 584.2. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.8.3 | Median 0.8.6 | Time change | p95 0.8.3 | p95 0.8.6 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 73.12 | 72.75 | -0.5% | 74.10 | 73.57 |
| JPEG 24 MP progressive | 165.46 | 166.41 | +0.6% | 166.15 | 169.27 |
| JPEG 48 MP baseline | 149.29 | 149.70 | +0.3% | 151.84 | 152.24 |
| PNG 4 MP RGB | 11.60 | 11.71 | +1.0% | 12.17 | 11.90 |
| PNG 12 MP RGBA | 75.55 | 75.94 | +0.5% | 76.46 | 76.73 |
| WebP 4 MP lossless | 27.69 | 27.69 | +0.0% | 27.77 | 27.83 |
| WebP 12 MP lossy | 321.82 | 323.51 | +0.5% | 322.90 | 330.91 |
| HEIC 12 MP 8-bit | 279.48 | 279.16 | -0.1% | 280.48 | 282.61 |
| HEIC 48 MP 10-bit | 1050.85 | 1051.39 | +0.1% | 1052.67 | 1055.10 |
| AVIF 4 MP 8-bit | 267.67 | 268.06 | +0.1% | 268.78 | 268.36 |
| AVIF 12 MP 10-bit | 897.69 | 897.38 | -0.0% | 901.05 | 898.44 |
| JPEG XL 12 MP lossy | 243.77 | 237.59 | -2.5% | 244.41 | 238.65 |
| JPEG XL 24 MP lossless | 444.68 | 442.27 | -0.5% | 447.18 | 446.43 |
| BMP 12 MP | 9.29 | 8.74 | -5.9% | 9.96 | 9.10 |
| BMP 48 MP | 39.32 | 41.32 | +5.1% | 40.46 | 42.24 |
| JPEG 256 px | 23.14 | 22.86 | -1.2% | 23.17 | 22.90 |
| PNG 256 px | 104.84 | 104.63 | -0.2% | 105.17 | 104.91 |
| WebP 256 px | 335.99 | 330.29 | -1.7% | 336.59 | 330.98 |
| HEIC 256 px | 330.90 | 325.60 | -1.6% | 333.31 | 326.32 |
| AVIF 256 px | 281.66 | 277.73 | -1.4% | 282.13 | 278.18 |
| JPEG XL 256 px | 257.65 | 245.81 | -4.6% | 259.93 | 246.64 |
| GIF 256 px | 5.87 | 4.57 | -22.2% | 5.88 | 4.92 |
| Animated WebP 256 px | 36.57 | 30.90 | -15.5% | 36.89 | 31.51 |
| APNG 256 px | 14.54 | 11.97 | -17.7% | 14.80 | 12.40 |
| BMP 256 px | 10.70 | 9.02 | -15.7% | 10.74 | 9.31 |
| GIF 800 x 600 | 49.54 | 50.58 | +2.1% | 50.03 | 50.67 |
| Animated WebP 1080p | 316.07 | 316.16 | +0.0% | 316.61 | 316.72 |
| APNG 1080p | 102.49 | 102.34 | -0.2% | 102.79 | 104.24 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read is one input transfer, not process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 62.7227 ms
200 MP, 600004112 bytes, peak read 480000, 256px 78.2622 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 219.935 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 111.016 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51502936933](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51502936933) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 11997.6, 15417.1, 14657.8, 13544.9.
Peak working set in MiB for the entire benchmark in that order was 1101.2, 1104.8, 1104.8, 1104.7. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.8.3 | Median 0.8.6 | Time change | p95 0.8.3 | p95 0.8.6 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 89.12 | 56.24 | -36.9% | 103.03 | 61.20 |
| JPEG 24 MP progressive | 164.18 | 124.47 | -24.2% | 195.96 | 147.72 |
| JPEG 48 MP baseline | 146.93 | 129.73 | -11.7% | 171.36 | 143.40 |
| PNG 4 MP RGB | 9.73 | 9.00 | -7.5% | 22.51 | 10.32 |
| PNG 12 MP RGBA | 107.23 | 89.43 | -16.6% | 129.99 | 98.59 |
| WebP 4 MP lossless | 15.26 | 13.83 | -9.4% | 16.84 | 16.53 |
| WebP 12 MP lossy | 219.59 | 189.17 | -13.9% | 231.68 | 219.08 |
| HEIC 12 MP 8-bit | 268.68 | 210.13 | -21.8% | 286.61 | 220.34 |
| HEIC 48 MP 10-bit | 951.92 | 827.11 | -13.1% | 1097.43 | 889.96 |
| AVIF 4 MP 8-bit | 256.16 | 197.78 | -22.8% | 283.00 | 221.62 |
| AVIF 12 MP 10-bit | 896.03 | 721.41 | -19.5% | 968.76 | 910.33 |
| JPEG XL 12 MP lossy | 215.09 | 199.99 | -7.0% | 225.45 | 212.97 |
| JPEG XL 24 MP lossless | 547.23 | 429.01 | -21.6% | 840.32 | 449.64 |
| BMP 12 MP | 5.09 | 4.49 | -11.7% | 6.93 | 4.98 |
| BMP 48 MP | 15.89 | 16.07 | +1.1% | 18.47 | 20.47 |
| JPEG 256 px | 25.28 | 21.84 | -13.6% | 25.96 | 27.74 |
| PNG 256 px | 124.72 | 116.98 | -6.2% | 143.03 | 121.21 |
| WebP 256 px | 196.84 | 177.57 | -9.8% | 243.86 | 192.60 |
| HEIC 256 px | 274.75 | 238.37 | -13.2% | 288.75 | 336.35 |
| AVIF 256 px | 243.96 | 220.50 | -9.6% | 264.01 | 233.80 |
| JPEG XL 256 px | 189.97 | 178.07 | -6.3% | 212.98 | 204.50 |
| GIF 256 px | 3.08 | 2.54 | -17.4% | 3.23 | 2.97 |
| Animated WebP 256 px | 20.93 | 16.12 | -23.0% | 23.01 | 19.52 |
| APNG 256 px | 15.46 | 11.18 | -27.7% | 16.74 | 12.49 |
| BMP 256 px | 9.50 | 8.07 | -15.0% | 12.56 | 9.05 |
| GIF 800 x 600 | 28.04 | 26.98 | -3.8% | 35.49 | 29.02 |
| Animated WebP 1080p | 194.80 | 187.73 | -3.6% | 234.57 | 230.56 |
| APNG 1080p | 143.97 | 151.53 | +5.3% | 160.66 | 181.74 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read is one input transfer, not process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 34.8985 ms
200 MP, 600004112 bytes, peak read 480000, 256px 53.0207 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 179.611 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 92.7073 ms
Large raster tests passed
```
