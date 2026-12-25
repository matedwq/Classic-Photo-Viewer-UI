# Stage 30 · Classic Photo Viewer UI 1.1.5

This release covers 1.1.3 through 1.1.5 on Windows x64 (AMD64), Windows ARM64 and macOS Apple silicon (arm64). [Development tree and tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/d009b341cf08bd8ed313effbc696af0567679c00200a162d3552e8f8ec672c7f) · [Roadmap](ROADMAP_AFTER_1.0.0.md)

## Changes in playback

- **APNG**. For sequences made entirely of full-size SOURCE frames, the viewer presents the owned BGRA buffers. Every next frame replaces the full canvas, including RGB under transparent pixels. This removes the extra presentation canvas and its reset and copy operations. A 1280 × 720 sequence saves 3,686,400 bytes of canvas storage. Mixed sequences retain the composition rules. Full-width SOURCE patches with PREVIOUS disposal can copy contiguous rows in bulk and reuse the saved background.
- **Lottie**. For compositions without animated properties or nested clocks, the renderer indexes the layer visibility intervals. It can advance through the same interval without rebuilding the SVG string. Animated properties still use exact command comparison and the native renderer. The clock continues to advance during a hold.
- **SVG**. Unchanged SMIL intervals share the last committed surface. Delayed starts, key boundaries, repeating and frozen transforms constrain reuse. Continuous motion and CSS animations take the rendering path. For moving geometry, filled scanlines only visit the occupied horizontal range. The solid colour shortcut applies at full coverage, preserving the existing 4 × 4 sampling, gradient, clipping and mask rules.

All shipping image, document and animation code uses the project's native C++ implementation. Independent encoders and reference tools are confined to tests. No external codec, test corpus or media download is required at runtime.

## Artwork and scope

**Photoshop and OpenRaster, 1.1.3.** Valid PSD and PSB compatibility images still take precedence. A broken merged raster can fall back to a readable layer stack. The compositor now handles raster mask density, closed vector mask contours in document coordinates, inversion and a legacy RGB solid colour overlay. Tagged Photoshop path records can carry two zero padding bytes. Destination-in and destination-out masks work on OpenRaster layers with offsets and group isolation. Open paths, arbitrary path boolean operations, feathering and the full Photoshop layer-style engine remain outside this implementation.

**Procreate and Affinity, 1.1.4.** The Procreate reader uses a bounded binary property list and the keyed archive's composite UUID to locate RGBA tiles. The decoder handles LZO1X and LZ4 including Apple block framing. It accounts for sparse tiles, alpha, canvas rotation and flips. Small thumbnails can read the Quick Look PNG directly. If that PNG is absent the reader can sample a valid tiled composite. If only the PNG is usable, playback reports a preview. This is a saved flattened image. Editing history, Procreate animation and arbitrary individual layer reconstruction are outside this reader.

Affinity support is limited to a single spread with a group of solid RGB rectangles, translation, visibility, fill references and opacity in a recognised document stream. Stored previews remain the fast thumbnail source. Where a stored view is available, the reader compares it with the reduced rendering before choosing the full render. Other Affinity editing operations still depend on the embedded preview.

**Corel and integration, 1.1.5.** PHOTO-PAINT uses its saved projection first. On failure the reader can combine normal RGB objects and their 8-bit coverage planes. This is best-effort recovery. Complex object attributes, unsupported compression and missing layer data can change the recovered result or prevent it. CorelDRAW pages still rely on stored page images. Generic editable vector reconstruction is outside the supported subset.

## Regression coverage

[Native builds and tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51782344724) · [Standalone Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51782344706) · [Apple file and thumbnail checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51784278632)

The final matrix ran 883 tests with zero failures and zero skips. Windows x64 (AMD64) and Windows ARM64 each ran 180 tests, macOS arm64 ran 175, and Linux AMD64 and ARM64 each ran 174. The shipping sources were also compiled separately from the development tree. The Apple job checks the architecture, bundle, Quick Look extension, AppKit and package. These jobs do not certify Gatekeeper or all desktop configurations.

The first professional replay caught two differences. A PSB ellipse had two trailing zeros after its vector path records and stopped opening. An empty PSD reported a different error after the fallback attempt. The corrected reader accepts aligned mask blocks and preserves the first error if no usable layer data exists. The full 1,071-file replay and the layered corpus were repeated after the fix. The development tests exercise the new path, opacity, clipping and overlay calculations. The offline suites below ran throughout qualification.

| Artwork replay | 1.1.2 | 1.1.5 |
| --- | --- | --- |
| Layered artwork, 536 inputs | 501 full results, 32 previews, 3 rejected | 502 full results, 31 previews, 3 rejected |
| Layered thumbnails | 533 | 533, all fingerprints preserved |
| Additional Procreate documents | 17 previews | 17 saved composites, all 17 thumbnail fingerprints preserved |
| Affinity grid document | 204 × 512 preview | 1440 × 3600 from the document shapes |
| Two Procreate blend documents | 1024 × 888 each | 2118 × 1836 each |
| Procreate Neon | 376 × 282 | 2732 × 2048 |

The 17 Procreate files came from [flowerhd](https://github.com/k4yt3x/flowerhd/tree/master/Procreate), [Procreate-Exporter examples](https://github.com/alcor6502/Procreate-Exporter/tree/main/Examples/Exported) and [Silicate demo files](https://github.com/axaril/silicate/tree/master/demo_files). Only artwork files were used. Rotation and channel order were checked against the embedded renditions. The three negative layered fixtures contain an empty Photoshop group without a usable merged raster, a PSD without image rows and a zero-frame Aseprite header. No earlier full image or readable preview was lost in this replay.

All 11 original PHOTO-PAINT images retained their display and thumbnail fingerprints. With the first composite tile deliberately invalidated in memory, 9 of the 11 produced an image and thumbnail from the remaining objects. Three reconstructions exactly matched the original projection. Six differed, and two inputs lacked a usable alternative. The original projection remains the preferred path.

The time-based checks include all-pixel comparisons of 300 sequential SVG frames from three animations against direct sampling at the same timestamps. Synthetic cases cover negative and delayed starts, non-integral repeat counts, key times, discrete interpolation and movement after holds. The APNG test includes transparent colour bytes, loop limits and reconstruction after successive PREVIOUS patches.

The compatibility replay verified lengths and SHA-256 for 2,736 distinct files totaling 35,712,662,275 bytes. The known negative set contains nine JPEG XL and five HEIC profile cases, one APNG without IDAT and three GIFs without a usable image description or data. These remain unsupported.

These additional checks ran on Linux x86-64. The sets overlap. Some include deliberately invalid or unsupported data. A matching rejection counts toward compatibility, but does not count as an opened file.

| Suite | Result |
| --- | --- |
| General compatibility | The reference outcomes matched on all 2,736 inputs. 2,718 were readable and 18 were known failures. The animation probe visited 12,123 frames. A separate set of 1,002 inputs matched at five thumbnail sizes, with 979 readable including partial images and posters. Another public set retained 257 readable and 16 expected rejections. |
| Professional and scientific | 1,071 inputs produced 1,038 displays and 1,039 thumbnails. Image and thumbnail results for 1,962 specialist files matched 1.1.2. Five-size thumbnail checks covered another 1,797 cases. Further coverage included 1,200 specialist pixel cases, 900 scientific and medical cases, 63 JPEG XT base images with thumbnails, 40 JP2 checks and 102 X3F and SRF files. |
| Raster and HDR | 144 JPEG groups, 3,412 exact TIFF matches and 237 malformed TIFF rejections. 2,100 generated rasters checked for display and two thumbnail sizes. JPEG XR suites included 66 linear images. Other checks covered ICC and transfer ramps, EXR B44, B44A, DWAA and DWAB, multipart and deep data, ACES and exchange primaries. |
| Animation | 135 GIF and 100 APNG playback logs matched. Three suites of 100 AVIS sequences and a 72-frame streaming test passed pixel and timing checks. The WebP checks covered 300 animations with 17,403 frames and seven additional YTLR animations with 337 frames. |
| Documents and layered art | 668 documents retained 417 displays and 418 thumbnails. In the layered set the new Affinity rendering accounts for the sole change in full image fingerprints. |
| Additional formats | 109 public historical files, 100 MIFF and 100 QTIF cases, and 100 CALS Type 1 round trips. The CALS comparison uses the reference palette's black and white polarity. Twelve HEIC, twelve AVIF and twelve JPEG XL pairs retained their image and thumbnail fingerprints. |
| Vectors and motion | 1,689 files. 1,573 opened with thumbnails. The player visited 76,479 frames across 368 sequences. |

## Animation and thumbnail rendering

Times in microseconds, 1.1.2 → 1.1.5. Lower is better. Both versions ran the same [timing code](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/FINAL/tests/stage28_render.cpp) on the same host in old, new, new, old order. Each entry averages two process medians after a warm-up. Every displayed pixel contributed to the verification hash outside the timed intervals. Sequence fingerprints agreed across the four runs on each system. These tests exclude file I/O, entropy decoding, display uploads, scheduling and monitor refresh.

### Changing frames

Each process advanced 32 frames and recorded the last 31 execution times. APNG used three different 1280 × 720 full-size SOURCE frames with PREVIOUS disposal and loop resets. The Lottie solid layer changed position on a 512 × 512 canvas. SVG translated 16 quadratic paths on the same canvas size. Direct APNG presentation reuses the existing pixel buffers. Sub-microsecond results primarily reflect control flow and timer resolution.

| Platform | APNG playback | Lottie motion | SVG motion |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 146.800 → 0.100 (-99.93%) | 604.950 → 474.500 (-21.56%) | 1264.150 → 1101.550 (-12.86%) |
| Windows ARM64 | 201.650 → 0.100 (-99.95%) | 278.250 → 225.950 (-18.80%) | 805.600 → 772.950 (-4.05%) |
| macOS Apple silicon (arm64) | 131.542 → 0.291 (-99.78%) | 160.854 → 149.771 (-6.89%) | 619.730 → 591.688 (-4.52%) |

### Canvas, holds and thumbnails

The six historical cases use nine measured samples per process. The APNG canvas test copies into an independent canvas, even when the source is full-size. GIF uses an opaque palette frame. WebP overlays a mixed-alpha patch on a base frame. Lottie and SVG advance the clock through fixed positions. These hold times illustrate avoided work and do not predict continuous motion. The SVG thumbnail case parses and renders a fresh 128-pixel image.

| Platform | GIF | APNG canvas | WebP | Lottie hold | SVG hold | SVG thumbnail |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 627.150 → 418.350 (-33.29%) | 149.950 → 158.950 (+6.00%) | 507.250 → 570.450 (+12.46%) | 5.600 → 0.100 (-98.21%) | 1288.300 → 0.050 (-99.996%) | 231.400 → 232.850 (+0.63%) |
| Windows ARM64 | 2164.800 → 2163.500 (-0.06%) | 119.850 → 118.250 (-1.34%) | 465.750 → 462.350 (-0.73%) | 5.700 → 0.100 (-98.25%) | 795.750 → 0.050 (-99.99%) | 208.700 → 220.900 (+5.85%) |
| macOS Apple silicon (arm64) | 1386.917 → 1340.208 (-3.37%) | 147.917 → 130.854 (-11.54%) | 322.750 → 319.272 (-1.08%) | 4.688 → 0.229 (-95.12%) | 609.855 → 0.104 (-99.98%) | 101.625 → 105.145 (+3.46%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.1.2 → 1.1.5 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 84.65 → 77.77 | 81.92 → 82.02 | 87.95 → 98.84 |
| Windows ARM64 | 68.52 → 59.36 | 56.98 → 56.63 | 80.70 → 58.40 |
| macOS arm64 | 556.15 → 317.70 | 225.82 → 190.42 | 283.04 → 218.33 |

The native 1.1.5 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.89 | 7.90 | 1060.54 |
| Windows ARM64 | 9.38 | 9.43 | 9.43 | 702.194 |
| macOS arm64 | 6.61 | 8.20 | 9.91 | 506.309 |

## Binary sizes

KiB, 1.1.2 → 1.1.5. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6527.0 → 6576.5 | 4463.5 → 4515.0 | 12461.0 → 12562.0 | 457.5 → 457.5 |
| Windows ARM64 | 6084.5 → 6130.0 | 4037.0 → 4084.0 | 11578.0 → 11670.5 | 457.0 → 457.0 |
| macOS arm64 | 5356.2 → 5417.4 | 4787.0 → 4864.4 | 5308.8 → 5368.2 | — |

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.1.2 ports tree at [43f957f](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/43f957f4d16d361152aa67043bd97d47a0a82666441de2040557a2aad086da61). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.1.2, 1.1.5, 1.1.5, 1.1.2. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.1.5 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 9323.73 → 9400.54 (+0.8%) | 11665.54 → 11790.02 (+1.1%) | 22835.81 → 23581.91 (+3.3%) | 10428.53 → 10542.20 (+1.1%) |
| Windows ARM64 | 12968.23 → 12992.80 (+0.2%) | 14877.94 → 14537.85 (-2.3%) | 26907.75 → 28068.62 (+4.3%) | 14143.16 → 14191.62 (+0.3%) |
| macOS Apple silicon (arm64) | 13171.54 → 13211.35 (+0.3%) | 16774.60 → 15278.92 (-8.9%) | 30602.57 → 31871.53 (+4.1%) | 14674.47 → 14638.79 (-0.2%) |

## Per-case results

### Windows x64 (AMD64)

[Actions run 51782344724](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51782344724) · AMD EPYC 7763 64-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2

Individual Overall scores in execution order were 10307.9, 10532.2, 10552.2, 10549.2.
Peak working set in MiB for the entire benchmark in that order was 584.2, 584.0, 584.1, 584.3. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.1.2 | Median 1.1.5 | Time change | p95 1.1.2 | p95 1.1.5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 74.24 | 76.21 | +2.7% | 83.87 | 77.46 |
| JPEG 24 MP progressive | 242.06 | 246.12 | +1.7% | 255.07 | 254.67 |
| JPEG 48 MP baseline | 188.76 | 209.75 | +11.1% | 198.82 | 217.91 |
| PNG 4 MP RGB | 21.14 | 20.96 | -0.8% | 21.44 | 21.02 |
| PNG 12 MP RGBA | 82.33 | 83.32 | +1.2% | 87.89 | 88.15 |
| WebP 4 MP lossless | 36.00 | 36.14 | +0.4% | 43.64 | 39.02 |
| WebP 12 MP lossy | 327.78 | 323.78 | -1.2% | 334.18 | 328.74 |
| HEIC 12 MP 8-bit | 341.24 | 308.91 | -9.5% | 346.64 | 311.38 |
| HEIC 48 MP 10-bit | 1290.92 | 1180.22 | -8.6% | 1304.03 | 1183.80 |
| AVIF 4 MP 8-bit | 358.18 | 353.28 | -1.4% | 364.66 | 360.85 |
| AVIF 12 MP 10-bit | 1218.48 | 1205.52 | -1.1% | 1232.11 | 1210.09 |
| JPEG XL 12 MP lossy | 245.22 | 241.54 | -1.5% | 254.01 | 248.80 |
| JPEG XL 24 MP lossless | 840.03 | 821.10 | -2.3% | 852.23 | 833.15 |
| BMP 12 MP | 9.04 | 8.95 | -1.0% | 9.17 | 8.98 |
| BMP 48 MP | 35.71 | 35.46 | -0.7% | 36.02 | 36.72 |
| JPEG 256 px | 24.01 | 24.12 | +0.5% | 24.12 | 24.19 |
| PNG 256 px | 73.84 | 73.72 | -0.2% | 80.43 | 80.33 |
| WebP 256 px | 336.37 | 334.35 | -0.6% | 339.47 | 341.69 |
| HEIC 256 px | 320.42 | 321.21 | +0.2% | 335.12 | 325.11 |
| AVIF 256 px | 362.89 | 356.24 | -1.8% | 369.21 | 369.44 |
| JPEG XL 256 px | 253.91 | 251.51 | -0.9% | 266.35 | 258.91 |
| GIF 256 px | 2.33 | 2.24 | -3.8% | 2.43 | 2.82 |
| Animated WebP 256 px | 34.76 | 34.74 | -0.1% | 37.08 | 35.05 |
| APNG 256 px | 11.91 | 11.30 | -5.1% | 12.75 | 11.47 |
| BMP 256 px | 12.64 | 12.82 | +1.4% | 13.11 | 12.93 |
| GIF 800 x 600 | 7.81 | 7.82 | +0.0% | 8.02 | 9.68 |
| Animated WebP 1080p | 179.33 | 177.83 | -0.8% | 187.51 | 184.05 |
| APNG 1080p | 73.07 | 66.86 | -8.5% | 74.68 | 67.95 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 86.0551 ms
200 MP, 600004112 bytes, peak read 480000, 256px 133.856 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 603.189 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 298.164 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51782344724](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51782344724) · Cobalt 100 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 14141.7, 14164.5, 14218.7, 14144.6.
Peak working set in MiB for the entire benchmark in that order was 589.3, 588.4, 587.8, 588.6. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.1.2 | Median 1.1.5 | Time change | p95 1.1.2 | p95 1.1.5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 68.16 | 68.21 | +0.1% | 68.78 | 68.48 |
| JPEG 24 MP progressive | 171.35 | 171.21 | -0.1% | 172.14 | 173.14 |
| JPEG 48 MP baseline | 139.36 | 139.23 | -0.1% | 142.73 | 140.98 |
| PNG 4 MP RGB | 9.70 | 9.61 | -1.0% | 9.71 | 9.66 |
| PNG 12 MP RGBA | 72.74 | 72.72 | -0.0% | 73.06 | 73.04 |
| WebP 4 MP lossless | 27.98 | 27.91 | -0.2% | 28.15 | 27.97 |
| WebP 12 MP lossy | 219.22 | 219.43 | +0.1% | 223.50 | 219.99 |
| HEIC 12 MP 8-bit | 258.11 | 258.56 | +0.2% | 259.89 | 260.27 |
| HEIC 48 MP 10-bit | 968.76 | 969.28 | +0.1% | 970.17 | 976.91 |
| AVIF 4 MP 8-bit | 259.89 | 256.87 | -1.2% | 260.59 | 257.13 |
| AVIF 12 MP 10-bit | 881.55 | 871.68 | -1.1% | 895.02 | 872.22 |
| JPEG XL 12 MP lossy | 175.21 | 175.56 | +0.2% | 175.40 | 176.65 |
| JPEG XL 24 MP lossless | 452.24 | 450.81 | -0.3% | 455.17 | 453.92 |
| BMP 12 MP | 6.48 | 6.53 | +0.7% | 6.73 | 6.68 |
| BMP 48 MP | 25.73 | 25.95 | +0.9% | 26.39 | 26.49 |
| JPEG 256 px | 20.95 | 21.07 | +0.6% | 21.03 | 21.14 |
| PNG 256 px | 80.45 | 80.37 | -0.1% | 80.56 | 80.49 |
| WebP 256 px | 226.91 | 227.33 | +0.2% | 228.91 | 227.89 |
| HEIC 256 px | 284.78 | 284.93 | +0.1% | 285.65 | 285.70 |
| AVIF 256 px | 266.71 | 263.66 | -1.1% | 267.39 | 264.39 |
| JPEG XL 256 px | 182.30 | 183.06 | +0.4% | 183.68 | 184.19 |
| GIF 256 px | 1.36 | 1.60 | +17.8% | 1.40 | 1.65 |
| Animated WebP 256 px | 30.66 | 31.48 | +2.7% | 31.36 | 31.59 |
| APNG 256 px | 9.22 | 9.70 | +5.2% | 9.54 | 9.72 |
| BMP 256 px | 9.30 | 9.25 | -0.5% | 9.63 | 9.36 |
| GIF 800 x 600 | 11.96 | 11.85 | -0.9% | 12.55 | 11.90 |
| Animated WebP 1080p | 111.00 | 110.93 | -0.1% | 111.23 | 111.12 |
| APNG 1080p | 47.15 | 41.93 | -11.1% | 48.53 | 42.83 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 64.4686 ms
200 MP, 600004112 bytes, peak read 480000, 256px 79.7732 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 227.259 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 114.195 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51782344724](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51782344724) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 14467.6, 14669.2, 14608.3, 14881.3.
Peak working set in MiB for the entire benchmark in that order was 1021.0, 1126.6, 1136.4, 962.8. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.1.2 | Median 1.1.5 | Time change | p95 1.1.2 | p95 1.1.5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 72.67 | 63.23 | -13.0% | 95.50 | 69.58 |
| JPEG 24 MP progressive | 201.55 | 177.34 | -12.0% | 291.42 | 187.62 |
| JPEG 48 MP baseline | 166.80 | 138.09 | -17.2% | 186.22 | 143.10 |
| PNG 4 MP RGB | 9.44 | 10.89 | +15.4% | 14.24 | 11.62 |
| PNG 12 MP RGBA | 105.29 | 101.56 | -3.5% | 124.85 | 113.67 |
| WebP 4 MP lossless | 14.50 | 16.82 | +16.0% | 18.36 | 20.87 |
| WebP 12 MP lossy | 145.19 | 148.67 | +2.4% | 165.03 | 157.27 |
| HEIC 12 MP 8-bit | 216.30 | 233.61 | +8.0% | 265.25 | 251.29 |
| HEIC 48 MP 10-bit | 940.70 | 940.03 | -0.1% | 1020.65 | 1005.08 |
| AVIF 4 MP 8-bit | 254.08 | 271.91 | +7.0% | 272.40 | 286.62 |
| AVIF 12 MP 10-bit | 821.14 | 821.09 | -0.0% | 832.47 | 870.38 |
| JPEG XL 12 MP lossy | 150.83 | 163.83 | +8.6% | 199.15 | 180.63 |
| JPEG XL 24 MP lossless | 563.83 | 561.47 | -0.4% | 649.76 | 618.08 |
| BMP 12 MP | 7.12 | 7.06 | -0.8% | 7.67 | 8.32 |
| BMP 48 MP | 32.14 | 31.70 | -1.4% | 50.32 | 54.23 |
| JPEG 256 px | 21.61 | 22.79 | +5.5% | 24.67 | 25.59 |
| PNG 256 px | 97.45 | 109.35 | +12.2% | 117.35 | 118.88 |
| WebP 256 px | 149.51 | 141.55 | -5.3% | 175.00 | 160.74 |
| HEIC 256 px | 245.59 | 271.03 | +10.4% | 273.14 | 277.27 |
| AVIF 256 px | 243.28 | 253.69 | +4.3% | 271.05 | 269.67 |
| JPEG XL 256 px | 146.79 | 170.74 | +16.3% | 189.62 | 185.92 |
| GIF 256 px | 1.48 | 1.86 | +25.3% | 1.79 | 1.98 |
| Animated WebP 256 px | 16.60 | 19.02 | +14.6% | 20.29 | 22.56 |
| APNG 256 px | 11.06 | 11.90 | +7.6% | 18.17 | 14.60 |
| BMP 256 px | 8.20 | 8.47 | +3.3% | 9.68 | 9.65 |
| GIF 800 x 600 | 9.49 | 9.01 | -5.1% | 11.16 | 10.07 |
| Animated WebP 1080p | 77.26 | 71.58 | -7.4% | 102.11 | 76.55 |
| APNG 1080p | 59.34 | 58.61 | -1.2% | 70.74 | 65.59 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 36.3935 ms
200 MP, 600004112 bytes, peak read 480000, 256px 47.9528 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 157.547 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 82.3873 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The [same Apple silicon runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51782344724) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.1.5, 1.1.2, 1.1.2, 1.1.5 order were 18125.2, 17438.3, 17179.1, 18218.9. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 16071.11 → 16741.56 (+4.2%) | 17540.37 → 19113.17 (+9.0%) | 31613.12 → 33505.35 (+6.0%) | 17308.71 → 18172.05 (+5.0%) |

| Case | Median 1.1.2 | Median 1.1.5 | Time change | p95 1.1.2 | p95 1.1.5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 48.22 | 47.42 | -1.7% | 52.97 | 52.09 |
| JPEG 24 MP progressive | 140.30 | 137.94 | -1.7% | 155.71 | 147.80 |
| JPEG 48 MP baseline | 114.65 | 106.63 | -7.0% | 141.07 | 114.95 |
| PNG 4 MP RGB | 8.31 | 7.58 | -8.8% | 11.44 | 8.14 |
| PNG 12 MP RGBA | 84.50 | 85.05 | +0.7% | 96.59 | 90.95 |
| WebP 4 MP lossless | 15.71 | 13.79 | -12.2% | 19.27 | 14.04 |
| WebP 12 MP lossy | 112.10 | 115.71 | +3.2% | 115.62 | 125.77 |
| HEIC 12 MP 8-bit | 211.39 | 186.16 | -11.9% | 227.70 | 191.31 |
| HEIC 48 MP 10-bit | 767.43 | 762.40 | -0.7% | 826.42 | 821.08 |
| AVIF 4 MP 8-bit | 203.38 | 202.75 | -0.3% | 213.46 | 248.58 |
| AVIF 12 MP 10-bit | 684.63 | 668.86 | -2.3% | 740.23 | 705.81 |
| JPEG XL 12 MP lossy | 148.68 | 154.39 | +3.8% | 175.06 | 167.50 |
| JPEG XL 24 MP lossless | 562.78 | 516.66 | -8.2% | 592.16 | 572.80 |
| BMP 12 MP | 6.52 | 5.86 | -10.0% | 9.31 | 6.75 |
| BMP 48 MP | 25.31 | 25.14 | -0.7% | 47.55 | 39.52 |
| JPEG 256 px | 18.15 | 19.08 | +5.1% | 19.64 | 20.43 |
| PNG 256 px | 88.52 | 95.71 | +8.1% | 93.87 | 101.88 |
| WebP 256 px | 122.15 | 119.46 | -2.2% | 125.40 | 137.95 |
| HEIC 256 px | 202.32 | 202.58 | +0.1% | 224.69 | 209.90 |
| AVIF 256 px | 205.78 | 205.64 | -0.1% | 240.13 | 212.81 |
| JPEG XL 256 px | 142.87 | 126.22 | -11.7% | 153.69 | 134.95 |
| GIF 256 px | 1.82 | 1.21 | -33.4% | 2.36 | 1.58 |
| Animated WebP 256 px | 20.64 | 15.26 | -26.1% | 27.27 | 16.01 |
| APNG 256 px | 13.37 | 10.12 | -24.3% | 14.82 | 10.77 |
| BMP 256 px | 9.01 | 7.78 | -13.7% | 13.22 | 8.27 |
| GIF 800 x 600 | 8.44 | 9.33 | +10.5% | 8.79 | 9.87 |
| Animated WebP 1080p | 71.67 | 65.80 | -8.2% | 76.71 | 71.35 |
| APNG 1080p | 65.09 | 53.29 | -18.1% | 67.03 | 56.06 |

## Interpreting the measurements

On the virtual Apple M1, the time to present an already decoded, full-size APNG frame fell from 131.542 to 0.291 µs. The independent APNG canvas copy took 11.54% less time. CPV-2, which includes decoding, measured 1.2% and 18.1% shorter times on the 1080p APNG sequence in the two orders. The moving Lottie and SVG cases took 6.89% and 4.52% less time, respectively. Fixed-position tests measure the cost of advancing the clock when the image can be retained. They do not describe continuous motion.

The Apple animation score rose by 4.1% and 6.0%. Thumbnail throughput varied from −8.9% to +9.0%, and the separate 128 px SVG thumbnail took 3.46% longer. These results do not establish a consistent thumbnail speedup. Windows x64 (AMD64) and Windows ARM64 gained 3.3% and 4.3% in animation throughput. On AMD64, the separate APNG and WebP canvas tests took 6.00% and 12.46% longer, respectively. Warm-file time on macOS changed by +0.5% for photos and +2.7% for thumbnails (summed times +3.0% and +4.2%) in the first pass and +1.4% for photos and +0.7% for thumbnails (summed times +2.6% and +0.6%) in the reverse pass. Negative changes indicate a shorter wait.

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51784278632) on a separate Apple silicon machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.1.2, 1.1.5, 1.1.5, 1.1.2 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.1.2 sum (ms) | 1.1.5 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 2752.10 | 2834.88 | +0.5% |
| 96 px | 10 | 752.66 | 767.15 | +2.0% |
| 128 px | 10 | 825.20 | 805.86 | +0.1% |
| 256 px | 10 | 745.61 | 810.00 | +5.2% |
| 512 px | 10 | 816.40 | 860.85 | +2.0% |
| 1024 px | 10 | 813.86 | 876.85 | +4.2% |
| All thumbnails | 50 | 3953.74 | 4120.70 | +2.7% |

Maximum individual process peak RSS in execution order (MiB) was 383.6, 384.7, 383.7, 384.4. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.1.2 → 1.1.5 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 45.51 → 45.48 | 15.67 → 17.48 | 15.73 → 17.06 | 16.33 → 17.18 | 25.20 → 26.88 | 43.37 → 48.38 |
| JPEG 24 MP progressive | 128.51 → 127.75 | — | — | — | — | — |
| JPEG 48 MP baseline | 99.70 → 100.05 | — | — | — | — | — |
| PNG 4 MP RGB | 5.91 → 5.88 | — | — | — | — | — |
| PNG 12 MP RGBA | 75.72 → 76.26 | 73.64 → 75.93 | 76.96 → 78.72 | 81.55 → 83.55 | 81.15 → 84.61 | 86.05 → 90.61 |
| WebP 4 MP lossless | 11.82 → 11.71 | — | — | — | — | — |
| WebP 12 MP lossy | 107.75 → 104.00 | 107.37 → 107.18 | 107.23 → 115.77 | 109.11 → 115.15 | 109.85 → 107.73 | 110.83 → 115.04 |
| HEIC 12 MP 8-bit | 183.08 → 174.32 | 182.29 → 185.20 | 189.34 → 185.64 | 188.31 → 188.80 | 193.80 → 208.37 | 184.75 → 198.22 |
| HEIC 48 MP 10-bit | 656.60 → 627.36 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 210.48 → 263.90 | 235.51 → 240.98 | 268.11 → 265.38 | 202.09 → 251.84 | 250.27 → 280.98 | 232.26 → 260.51 |
| AVIF 12 MP 10-bit | 652.99 → 705.80 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 120.98 → 110.92 | 111.96 → 113.78 | 139.98 → 114.80 | 118.51 → 123.47 | 123.10 → 118.86 | 117.62 → 124.77 |
| JPEG XL 24 MP lossless | 386.92 → 418.41 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.79 → 0.76 | 0.82 → 0.83 | 0.88 → 0.96 | 1.18 → 1.09 | 0.59 → 0.56 |
| Animated WebP 1080p | — | 13.27 → 13.51 | 13.60 → 14.22 | 14.27 → 14.26 | 14.29 → 14.66 | 15.79 → 16.15 |
| APNG 1080p | — | 7.96 → 8.08 | 8.38 → 8.35 | 8.59 → 8.80 | 8.85 → 8.93 | 10.53 → 10.39 |
| BMP 12 MP | 12.49 → 12.07 | 4.19 → 4.25 | 5.05 → 5.09 | 5.96 → 5.99 | 8.71 → 8.73 | 12.08 → 12.19 |
| BMP 48 MP | 53.64 → 50.96 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51782344724) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.1.5, 1.1.2, 1.1.2, 1.1.5 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.1.2 sum (ms) | 1.1.5 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 3002.41 | 3079.55 | +1.4% |
| 96 px | 10 | 765.40 | 809.00 | +5.9% |
| 128 px | 10 | 762.53 | 782.76 | +2.0% |
| 256 px | 10 | 788.61 | 809.21 | -1.4% |
| 512 px | 10 | 819.33 | 821.13 | +2.3% |
| 1024 px | 10 | 910.04 | 849.85 | -4.8% |
| All thumbnails | 50 | 4045.91 | 4071.95 | +0.7% |

Maximum individual process peak RSS in execution order (MiB) was 383.8, 384.1, 384.1, 384.2. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.1.2 → 1.1.5 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 58.91 → 63.51 | 20.62 → 19.77 | 18.99 → 19.66 | 22.80 → 22.00 | 37.46 → 37.36 | 59.03 → 66.23 |
| JPEG 24 MP progressive | 174.74 → 176.58 | — | — | — | — | — |
| JPEG 48 MP baseline | 140.83 → 163.07 | — | — | — | — | — |
| PNG 4 MP RGB | 10.15 → 8.67 | — | — | — | — | — |
| PNG 12 MP RGBA | 96.05 → 90.12 | 92.52 → 84.93 | 94.40 → 90.08 | 100.54 → 93.56 | 101.65 → 96.01 | 119.31 → 103.14 |
| WebP 4 MP lossless | 14.46 → 13.85 | — | — | — | — | — |
| WebP 12 MP lossy | 116.55 → 112.56 | 116.04 → 117.93 | 112.73 → 119.69 | 121.68 → 121.91 | 116.44 → 116.88 | 123.43 → 121.64 |
| HEIC 12 MP 8-bit | 170.71 → 204.14 | 180.96 → 216.99 | 181.05 → 186.90 | 186.75 → 216.99 | 205.39 → 201.16 | 243.21 → 189.39 |
| HEIC 48 MP 10-bit | 646.59 → 679.87 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 188.62 → 178.90 | 205.57 → 201.35 | 192.46 → 196.05 | 198.28 → 187.73 | 191.57 → 190.95 | 191.39 → 189.50 |
| AVIF 12 MP 10-bit | 578.41 → 591.32 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 104.64 → 119.47 | 111.55 → 124.78 | 120.52 → 128.92 | 114.51 → 124.83 | 119.65 → 128.26 | 117.94 → 123.68 |
| JPEG XL 24 MP lossless | 621.17 → 597.10 | — | — | — | — | — |
| GIF 800 x 600 | — | 1.23 → 1.45 | 1.38 → 1.45 | 1.69 → 1.49 | 1.98 → 2.04 | 0.99 → 0.73 |
| Animated WebP 1080p | — | 18.94 → 23.65 | 20.23 → 19.33 | 18.74 → 17.52 | 19.64 → 20.40 | 22.11 → 19.91 |
| APNG 1080p | — | 10.75 → 10.69 | 12.61 → 11.26 | 10.60 → 11.52 | 11.92 → 11.97 | 13.96 → 15.28 |
| BMP 12 MP | 15.38 → 15.01 | 7.23 → 7.45 | 8.16 → 9.43 | 13.02 → 11.65 | 13.63 → 16.11 | 18.68 → 20.36 |
| BMP 48 MP | 65.20 → 65.39 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.
