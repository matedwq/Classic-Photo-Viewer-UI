# Stage 19 · Classic Photo Viewer UI 0.8.3

This release targets Windows x64 (AMD64), Windows ARM64 and macOS 15+ on Apple silicon (arm64). The three targets use the same project-owned native C++23 decoding code. The Windows setup offers Explorer integration. The macOS PKG installs the app and Quick Look in /Applications. The installer is unsigned and the app has an ad hoc signature without Apple notarization. Stable downloads include one installer and one source archive per architecture.

## 0.8.1 · Common images

* JPEG display accepts interleaved three-component Huffman lossless scans, including high precision, in the supported RGB and YCbCr layouts. The predictor runs before reduction. A progressive 8-bit decode at 1/8 scale now uses the DC term directly with the same rounding. Sequential JPEG and the strict embedded readers keep their own paths.
* Adam7 PNG uses a specialized scatter step. GIF can reuse decoded indices for large sequential indexed frames. WebP composites a row in spans around the disposed frame, retaining the original hidden color of transparent pixels. APNG, GIF and TIFF recovery was checked against the existing suites.
* Display and shell decoding can recover additional indexed BMPs. Header repair requires a unique layout matching the actual storage. RLE runs are clipped and palette reads remain bounded. Recovered images are marked partial. The strict reader used for embedded assets still rejects these inputs.

## 0.8.2 · Mobile photos and sequences

* AV1 allows up to 12 Mi pixels per picture when distinct live reference pictures plus the new picture fit 36 Mi pixels. The cumulative work cap remains 512 Mi pixels. Two 3840×2160 AVIF frames at 500 ms each played on the new path. The previous build stopped at the single-frame limit.
* Associated AVIF alpha is unassociated for display when the property graph links the correct image pair. Unsupported layer combinations may use a base image. Reconstruction of every spatial layer and every AV1 operating point remains outside this subset.
* Large AVIF support covers a bounded, independently decodable full-range monochrome profile with no cross-tile filters, transforms or grain. Byte-identical tile payloads of the same geometry can share samples. On the 17000×17000 file the application keeps a 4096×4096 overview and reads source pixels at zoom. A separate native test visited all 289,000,000 pixels in horizontal strips and checked the constant value and opaque alpha. The test file is unusually compressible.
* HEIF sequence playback validates a narrow predictive case. The coding tree must establish a zero-motion repeat of the immediate reference, with no residual, temporal or weighted prediction. Four fixed-color test sequences from 64×64 to 320×192, including a cropped 172×98 case, kept four 250 ms samples. A moving control fell back to its poster. Motion compensation, B frames and arbitrary composition reordering remain unsupported here. C044.heic displays its independently decodable 1280×720 reference image, so its result counts as a preview.
* AVCI and AVCS use AVC-coded pictures. An HEVC or AV1 decoder cannot reconstruct their slices. Diagnostics identify the two major brands. There is no AVC image decoder or new video association.

## 0.8.3 · JPEG family

* Simple modular JPEG XL pictures can reach 64 Mi pixels with an aggregate sample limit. For eligible grayscale sRGB images the shell integrates rows from the integer plane, avoiding a full BGRA copy. A generated 8192×4200 file passed display and thumbnail checks. Sampled integer extra channels support 2×, 4× and 8× phase expansion within the supported subset. Patches, converted references, floating-point sampled channels and complex frame combinations still have restrictions.
* JPEG XR accepts bare WMPHOTO codestreams with the normal image-header checks. JPEG 2000 accepts final tile parts extending to EOC and bounded PLT and COM markers. A single part can borrow its compressed input. HTJ2K allows multiple layers only if each block has a supported individual contribution. JPEG XS accepts long as well as short packet headers on the supported full-sampling 5/3 path. Paired viewer and thumbnail checks gave identical hashes for wrapped and bare JPEG XR, explicit and implicit last-tile length JPEG 2000, and equivalent short and long JPEG XS headers.
* JPEG XT testing covers the backwards-compatible SDR base and thumbnails. The ISO/IEC 18477-4 streams include tone maps, merging specifications, residuals and refinement scans. Full HDR reconstruction requires those operations together and separate reference checks. This release does not apply the HDR residuals.
* [JPEG AI](https://jpeg.org/jpegai/) specifies a learning-based decoder in ISO/IEC 6048-1:2025 / ITU-T T.840.1. Standardization and the stated royalty-free baseline do not establish redistribution rights for a particular set of model weights. A project-owned implementation needs separately verified model provenance, terms and conformance vectors. No runtime model or external decoder is bundled.

## Reproduction

The [development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage19/0.8.3) contains the tests and workflows. Build in Release mode, then run CTest with output on failure. The Windows and Apple jobs also exercise the native front ends and shell components. Offline encoders and independent references used during development are excluded from all shipped targets. Generated controls and repeated thumbnail sizes do not increase the count of distinct public files.

## Local decoder controls

The same GCC Release libraries used in portable testing decoded generated inputs in memory on Linux AMD64. The process was pinned to one logical CPU. Each build had 40 measured iterations per case in alternating batches, with a warmup per batch. The table reports median process CPU milliseconds. The 64-bit decoded-pixel checksums matched for each pair.

| Input | Output | 0.8.0 | 0.8.3 | Change in time |
| --- | --- | ---: | ---: | ---: |
| Progressive JPEG 2048×1536 | 256×192 | 43.60 | 41.87 | −4.0% |
| RGB Adam7 PNG 2048×1536 | 2048×1536 | 90.52 | 79.97 | −11.7% |
| JPEG 2000 512×384 | 512×384 | 81.49 | 81.08 | −0.5% |

The shared machine also ran background checks. A preliminary unpinned pass showed +13.9%, −18.9% and +1.5% respectively, so the small JPEG and JPEG 2000 differences are inconclusive. The PNG direction repeated. These controls exclude application startup, file I/O and shell scheduling. On a separate 8192×4352 grayscale JPEG XL pattern all 34,816 thumbnail pixels agreed with direct 32×32 block averages including rounding and alpha.

## Regression evidence

Suites overlap. An expected rejection counts as a reproduced outcome and does not count as a decoded picture.

| Suite | Results |
| --- | --- |
| [Native builds and CTest](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51488805495) | Windows x64 (AMD64) 169/169, Windows ARM64 169/169, macOS on a virtual Apple M1 164/164, Linux x64 and ARM64 163/163 each. The macOS checks included an AppKit self-test with a 100 MP file and a Quick Look reply inside the sandbox. |
| Standalone source builds | [Both Windows kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51488805484) and the Apple silicon kit built independently. The [additional cross-build](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51489793738) on an Intel Mac verified the arm64 package with the SDK. |
| Installer checks | [macOS PKG](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51491851893) built from the hash-pinned Apple silicon artifact. Expanding its payload gave a byte-identical app and Quick Look extension with valid ad hoc signatures. Windows PE machine types and installer selection by both 0.8.0 update clients were checked. These checks do not guarantee Gatekeeper approval or extension activation on an end user's machine. |
| Main public compatibility corpus | 2,736 distinct files totaling 35,712,662,275 bytes. Matched all expected outcomes including 18 rejections. 2,718 displayed and produced thumbnails, up from 2,711 in 0.8.0. These include 25 partial recoveries, 5 base images or overviews and 2 posters. |
| Additional public inputs | All 1,002 matched at 96, 128, 256, 512 and 1024 px. 979 readable including partial and poster results, up from 977. |
| Professional survey | 1,071 inputs. 1,038 displayed and 1,039 produced thumbnails. |
| Specialist inputs | 1,962 outcomes with 1,717 full, 1 preview and 244 rejections. 8,985 thumbnail hashes on 1,797 inputs matched the previous release. 1,200 independent specialist pixel checks passed. |
| Vector and animation | 1,689 matched. The 300 animated WebP cases covered 17,403 frames and the YTLR corpus added 337 frames. The independent pixel and timing checks passed. Three sets of 100 generated AVIF sequences passed with predicted monochrome, predicted 4:2:0 and independent frames. |
| TIFF | 3,412 exact comparisons, 237 malformed inputs rejected and all source hashes unchanged. |
| Other checks | 102 SRF and X3F cases, 63 JPEG XT SDR bases and thumbnails, 400 JPEG header-gap variants, 2,100 generated raster controls, JPEG XR profile checks, APNG and GIF sequences. |

The file corpora ran on the Linux AMD64 development machine. The portable and operating-system suites ran on the respective hosted runners. The final shell build also repeated all 300 JPEG XL, AVIF and BMP entries, including expected rejections. The final binaries passed all registered tests. Native source and build configuration match the [qualified revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/12bf36794bc0ba9984b5c0e4d9c205e640c5ad9710154affc0559cc026c243b7).

### Review of the 25 previous rejections

Five malformed BMPs now display partially. The large AVIF and the C044 HEIC reference add two more usable results. The remaining 18 consist of one APNG with no image payload, three GIFs without a usable pixel stream on this path, five HEIC inputs with invalid boxes, metadata or coding data, and nine JPEG XL inputs with incomplete data, unsupported combinations or malformed structures. For the JPEG XL patches and sampled-channel fixture the decoder now reaches the converted-reference restriction. Its rejection remains counted. Original corpus entries and the updated expectations are kept in the development tree.

## Measurement summary

CPV-2 Overall compared with 0.8.0 changed **−0.2% on Windows x64 (AMD64)** and **+2.1% on Windows ARM64**. On macOS Apple silicon the two comparisons gave **+1.9%** and **+5.7%**. The macOS thumbnail scores changed by -15.5% and -7.9% respectively. These are results from hosted machines. Individual workloads can be slower.

## Additional Apple silicon comparison

The first Apple M1 run showed a drop in thumbnail and animation scores across several paths, including ones with unchanged code. A [second job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51494398397) rebuilt the two pinned revisions on another Apple silicon runner using macOS 26 and reversed the execution order. The individual scores below are shown in execution order. Each row includes all 28 CPV-2 cases.

| Host | Version | Photo | Thumbnail | Animation | Overall |
| --- | --- | ---: | ---: | ---: | ---: |
| 1 · Apple M1 (Virtual) | 0.8.0 | 10764.96 | 12242.56 | 11722.86 | 10997.67 |
| 1 · Apple M1 (Virtual) | 0.8.3 | 13468.87 | 10429.32 | 10318.65 | 12783.59 |
| 1 · Apple M1 (Virtual) | 0.8.3 | 10938.37 | 10433.54 | 10407.65 | 10832.79 |
| 1 · Apple M1 (Virtual) | 0.8.0 | 12222.67 | 12445.75 | 11654.69 | 12186.67 |
| 2 · Apple M1 (Virtual) | 0.8.3 | 15897.71 | 12076.23 | 13049.75 | 15164.26 |
| 2 · Apple M1 (Virtual) | 0.8.0 | 15067.28 | 14643.98 | 12718.31 | 14771.92 |
| 2 · Apple M1 (Virtual) | 0.8.0 | 13442.90 | 13023.77 | 11983.62 | 13247.28 |
| 2 · Apple M1 (Virtual) | 0.8.3 | 14814.41 | 13413.16 | 12793.28 | 14454.36 |

| New vs old | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| First comparison | +6.2% | -15.5% | -11.3% | +1.9% |
| Reversed comparison | +7.7% | -7.9% | +4.6% | +5.7% |
| Geometric mean of ratios | +6.9% | -11.8% | -3.7% | +3.8% |

Each job compares the two arithmetic means for its own host. The last row gives both jobs equal weight. Changes that vary substantially across jobs should be treated as inconclusive. The primary three-platform table and the per-case data below retain the first job in full.

The lower thumbnail score on Apple silicon repeated. The largest changes varied by workload and run. GIF, animated WebP and BMP thumbnails were slower on both hosts. The underlying cause is unresolved. The two animation comparisons moved in opposite directions. CPV-2 measures decoder work on generated inputs and does not measure Finder or Explorer latency.

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 0.8.0 ports tree at [90d43ef](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/90d43efdd602af82c94d75d0391cb764cdc61f0d1e7a81a7f98dd6aa64f59099). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 0.8.0, 0.8.3, 0.8.3, 0.8.0. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 0.8.3 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 9863.23 → 9680.10 (-1.9%) | 10159.51 → 10334.33 (+1.7%) | 9365.46 → 10498.99 (+12.1%) | 9841.24 → 9821.98 (-0.2%) |
| Windows ARM64 | 11250.34 → 11475.80 (+2.0%) | 10330.78 → 10384.00 (+0.5%) | 8641.15 → 9072.71 (+5.0%) | 10864.31 → 11097.78 (+2.1%) |
| macOS Apple silicon (arm64) | 11493.82 → 12203.62 (+6.2%) | 12344.15 → 10431.43 (-15.5%) | 11688.78 → 10363.15 (-11.3%) | 11592.17 → 11808.19 (+1.9%) |

## Per-case results

### Windows x64 (AMD64)

[Actions run 51488805495](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51488805495) · AMD EPYC 9V74 80-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 9697.2, 9594.6, 10049.3, 9985.3.
Peak working set in MiB for the entire benchmark in that order was 584.2, 584.0, 583.8, 583.8. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.8.0 | Median 0.8.3 | Time change | p95 0.8.0 | p95 0.8.3 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 65.30 | 67.32 | +3.1% | 73.39 | 75.26 |
| JPEG 24 MP progressive | 219.50 | 228.28 | +4.0% | 237.11 | 240.63 |
| JPEG 48 MP baseline | 178.85 | 188.42 | +5.4% | 193.83 | 206.40 |
| PNG 4 MP RGB | 19.66 | 19.29 | -1.9% | 19.98 | 19.41 |
| PNG 12 MP RGBA | 76.01 | 80.19 | +5.5% | 77.89 | 83.62 |
| WebP 4 MP lossless | 30.40 | 32.16 | +5.8% | 30.99 | 32.56 |
| WebP 12 MP lossy | 381.23 | 414.66 | +8.8% | 385.17 | 418.45 |
| HEIC 12 MP 8-bit | 334.09 | 330.53 | -1.1% | 337.36 | 334.81 |
| HEIC 48 MP 10-bit | 1257.43 | 1244.99 | -1.0% | 1284.72 | 1254.90 |
| AVIF 4 MP 8-bit | 310.10 | 319.67 | +3.1% | 315.07 | 323.18 |
| AVIF 12 MP 10-bit | 1022.68 | 1061.64 | +3.8% | 1045.66 | 1067.92 |
| JPEG XL 12 MP lossy | 279.72 | 293.67 | +5.0% | 284.87 | 302.51 |
| JPEG XL 24 MP lossless | 828.93 | 670.70 | -19.1% | 834.75 | 684.27 |
| BMP 12 MP | 10.01 | 9.94 | -0.6% | 10.47 | 10.07 |
| BMP 48 MP | 35.55 | 35.83 | +0.8% | 35.88 | 36.19 |
| JPEG 256 px | 21.92 | 21.76 | -0.7% | 21.99 | 22.19 |
| PNG 256 px | 95.37 | 95.56 | +0.2% | 97.51 | 96.52 |
| WebP 256 px | 377.46 | 376.72 | -0.2% | 382.56 | 385.90 |
| HEIC 256 px | 330.02 | 322.04 | -2.4% | 339.39 | 337.76 |
| AVIF 256 px | 323.14 | 311.21 | -3.7% | 331.18 | 324.18 |
| JPEG XL 256 px | 297.35 | 294.08 | -1.1% | 308.04 | 302.97 |
| GIF 256 px | 5.58 | 5.40 | -3.2% | 5.69 | 5.47 |
| Animated WebP 256 px | 35.38 | 34.62 | -2.2% | 35.67 | 35.00 |
| APNG 256 px | 16.14 | 16.15 | +0.1% | 16.32 | 18.22 |
| BMP 256 px | 10.78 | 10.36 | -3.9% | 11.01 | 10.44 |
| GIF 800 x 600 | 38.62 | 29.24 | -24.3% | 41.25 | 31.58 |
| Animated WebP 1080p | 302.19 | 290.25 | -4.0% | 310.01 | 293.00 |
| APNG 1080p | 127.45 | 124.13 | -2.6% | 129.33 | 128.44 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read is one input transfer, not process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 74.322 ms
200 MP, 600004112 bytes, peak read 480000, 256px 133.79 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 513.75 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 257.465 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51488805495](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51488805495) · Cobalt 100 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 10832.9, 11124.0, 11071.5, 10895.7.
Peak working set in MiB for the entire benchmark in that order was 585.9, 590.2, 589.6, 589.8. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.8.0 | Median 0.8.3 | Time change | p95 0.8.0 | p95 0.8.3 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 74.08 | 74.72 | +0.9% | 75.89 | 76.77 |
| JPEG 24 MP progressive | 171.55 | 171.21 | -0.2% | 180.17 | 174.07 |
| JPEG 48 MP baseline | 158.20 | 152.81 | -3.4% | 159.71 | 156.82 |
| PNG 4 MP RGB | 11.83 | 11.85 | +0.2% | 11.95 | 11.96 |
| PNG 12 MP RGBA | 78.45 | 77.86 | -0.7% | 79.91 | 79.93 |
| WebP 4 MP lossless | 28.27 | 28.42 | +0.5% | 28.79 | 28.65 |
| WebP 12 MP lossy | 360.54 | 324.57 | -10.0% | 360.99 | 325.92 |
| HEIC 12 MP 8-bit | 280.05 | 281.46 | +0.5% | 280.78 | 289.65 |
| HEIC 48 MP 10-bit | 1053.22 | 1054.58 | +0.1% | 1054.58 | 1073.61 |
| AVIF 4 MP 8-bit | 265.59 | 267.07 | +0.6% | 267.76 | 267.35 |
| AVIF 12 MP 10-bit | 893.51 | 895.39 | +0.2% | 898.33 | 907.86 |
| JPEG XL 12 MP lossy | 245.97 | 253.73 | +3.2% | 250.84 | 258.45 |
| JPEG XL 24 MP lossless | 636.82 | 457.07 | -28.2% | 647.57 | 473.86 |
| BMP 12 MP | 9.40 | 9.20 | -2.1% | 9.48 | 9.24 |
| BMP 48 MP | 43.67 | 41.33 | -5.4% | 44.60 | 41.99 |
| JPEG 256 px | 23.23 | 23.08 | -0.6% | 23.30 | 23.13 |
| PNG 256 px | 104.34 | 104.66 | +0.3% | 104.53 | 106.48 |
| WebP 256 px | 374.92 | 336.99 | -10.1% | 375.56 | 337.65 |
| HEIC 256 px | 332.58 | 331.42 | -0.4% | 333.55 | 332.35 |
| AVIF 256 px | 279.54 | 281.95 | +0.9% | 279.93 | 283.02 |
| JPEG XL 256 px | 254.56 | 261.71 | +2.8% | 255.08 | 274.85 |
| GIF 256 px | 5.85 | 5.86 | +0.2% | 5.90 | 5.89 |
| Animated WebP 256 px | 37.84 | 37.69 | -0.4% | 37.90 | 37.94 |
| APNG 256 px | 14.29 | 14.78 | +3.4% | 14.45 | 15.00 |
| BMP 256 px | 10.65 | 10.58 | -0.6% | 10.69 | 10.66 |
| GIF 800 x 600 | 56.80 | 49.74 | -12.4% | 57.46 | 50.27 |
| Animated WebP 1080p | 318.31 | 317.29 | -0.3% | 319.08 | 317.63 |
| APNG 1080p | 104.48 | 103.41 | -1.0% | 105.93 | 111.22 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read is one input transfer, not process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 62.6246 ms
200 MP, 600004112 bytes, peak read 480000, 256px 78.2724 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 220.912 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 110.84 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51488805495](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51488805495) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 10997.7, 12783.6, 10832.8, 12186.7.
Peak working set in MiB for the entire benchmark in that order was 988.0, 1104.8, 1130.5, 1121.7. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 0.8.0 | Median 0.8.3 | Time change | p95 0.8.0 | p95 0.8.3 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 76.74 | 66.56 | -13.3% | 87.68 | 72.51 |
| JPEG 24 MP progressive | 177.05 | 161.68 | -8.7% | 197.39 | 169.72 |
| JPEG 48 MP baseline | 178.38 | 140.33 | -21.3% | 222.73 | 163.45 |
| PNG 4 MP RGB | 12.34 | 11.17 | -9.5% | 15.74 | 13.88 |
| PNG 12 MP RGBA | 107.86 | 104.42 | -3.2% | 119.86 | 110.17 |
| WebP 4 MP lossless | 14.84 | 16.98 | +14.4% | 20.93 | 23.65 |
| WebP 12 MP lossy | 234.53 | 207.20 | -11.7% | 269.77 | 254.44 |
| HEIC 12 MP 8-bit | 295.46 | 267.96 | -9.3% | 383.52 | 314.61 |
| HEIC 48 MP 10-bit | 1069.35 | 1050.51 | -1.8% | 1240.60 | 1207.26 |
| AVIF 4 MP 8-bit | 293.45 | 243.62 | -17.0% | 330.76 | 268.91 |
| AVIF 12 MP 10-bit | 922.09 | 837.73 | -9.1% | 944.50 | 914.93 |
| JPEG XL 12 MP lossy | 244.34 | 297.60 | +21.8% | 311.17 | 327.85 |
| JPEG XL 24 MP lossless | 636.79 | 638.56 | +0.3% | 709.82 | 717.19 |
| BMP 12 MP | 8.30 | 9.97 | +20.2% | 10.19 | 11.00 |
| BMP 48 MP | 32.90 | 52.43 | +59.4% | 50.65 | 99.32 |
| JPEG 256 px | 22.92 | 26.79 | +16.9% | 24.91 | 35.02 |
| PNG 256 px | 121.84 | 139.98 | +14.9% | 138.10 | 166.53 |
| WebP 256 px | 199.95 | 247.92 | +24.0% | 223.08 | 291.16 |
| HEIC 256 px | 302.88 | 306.07 | +1.1% | 314.03 | 341.60 |
| AVIF 256 px | 255.59 | 277.87 | +8.7% | 297.57 | 303.05 |
| JPEG XL 256 px | 262.72 | 322.13 | +22.6% | 285.51 | 341.40 |
| GIF 256 px | 4.38 | 4.88 | +11.3% | 6.86 | 7.49 |
| Animated WebP 256 px | 24.05 | 29.50 | +22.6% | 26.20 | 35.44 |
| APNG 256 px | 14.61 | 17.36 | +18.8% | 20.39 | 22.52 |
| BMP 256 px | 7.15 | 11.11 | +55.4% | 10.58 | 16.22 |
| GIF 800 x 600 | 29.58 | 34.75 | +17.5% | 36.17 | 39.80 |
| Animated WebP 1080p | 172.26 | 195.98 | +13.8% | 186.38 | 213.17 |
| APNG 1080p | 150.59 | 161.38 | +7.2% | 159.95 | 177.04 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read is one input transfer, not process memory.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 51.2411 ms
200 MP, 600004112 bytes, peak read 480000, 256px 60.7415 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 204.657 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 101.419 ms
Large raster tests passed
```
