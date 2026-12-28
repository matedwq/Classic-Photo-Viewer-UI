# Classic Photo Viewer UI after 1.4.0

[Stage 54 results](STAGE_54.md) · [Stage 53 results](STAGE_53.md) · [Stage 52 results](STAGE_52.md) · [Stage 51 results](STAGE_51.md) · [Stage 50 results](STAGE_50.md) · [Stage 49 results](STAGE_49.md) · [Stage 48 results](STAGE_48.md) · [Stage 47 results](STAGE_47.md) · [Stage 46 results](STAGE_46.md) · [1.4.0 measurements](STAGE_45.md) · [Previous roadmap](ROADMAP_AFTER_1.3.0.md) · [Format registry](../src/format_registry.hpp)

One stage produces one stable release for Windows x64 (AMD64), Windows ARM64 and macOS on Apple silicon (arm64). Create a separate branch from the qualified archive for each stage, starting with `stage46-1.4.1`. Preserve each branch and its evidence. Advance `archive` after qualification. Export only the production tree and the English product overview to `main`. Stable releases include three installers and their three matching source packages with explicit architecture labels.

All production code stays in project-owned native C++23, with shared codecs and separate CPU, display and UI integration. No third-party or system decoders. Independent references may be used in test environments. Keep CPV-2 as the default and preserve the inputs, methodology, reference scores and report compatibility of both CPV-2 and CPV-3. Keep benchmarking offline and prepare the inputs only on Run. The scope is still and animated images, including the existing document viewers. Video playback and a general archive browser remain outside the scope.

## Starting evidence

The 1.4.0 registry contains 240 extensions. The broad replay produced 2,718 images and thumbnails out of 2,736, including 25 partial images, five base images and two posters. Classify the 18 rejections individually. Invalid inputs should remain safe rejections when no trustworthy pixels exist. The [HEIF sequence set](stage44-heif.jsonl) has 21 images with five successful thumbnail requests each, but only 11 complete playbacks. [Camera verification](STAGE_38.md#camera-development) recorded four Sigma Quattro discrepancies. [Layered artwork](STAGE_41.md), [rare formats](STAGE_42.md), [specialist formats](STAGE_43.md) and [document results](STAGE_44.md) have separate coverage reports.

The source-linked test manifests counted 12,875 unique digests and 451 non-empty camera and capture-mode label pairs. Normalise manufacturer and camera aliases before combining the CSV and JSONL inventories. The 1.3.0 to 1.4.0 photo times fell by about 30%, thumbnail times by 22.58–30.90% and peak memory stayed flat or rose slightly. The 1.4.0 Apple silicon file tests found slower 256 px PNG thumbnails on macOS 15 and 26. Check actual file-backed requests independently from benchmark scores.

## Stages

| Stage | Stable | Work and verification |
| ---: | :--- | --- |
| 46 | 1.4.1 | HEIC and HEIF stills, grids, auxiliaries and full sequence playback. Address the ten failed streams, including SAO, transform partitioning, mixed prediction and reference selection. Compare every frame, timing and five thumbnail sizes. Recover PNG thumbnail performance on Mac without pixel changes. |
| 47 | 1.4.2 | AVIF and JPEG XL. Cover scalable AV1, complex references and moving alpha, VarDCT and modular channels, patch blending, animations and progressive display. Compare the last refinement with a full decode. |
| 48 | 1.4.3 | JPEG, PNG, TIFF, BigTIFF, WebP, GIF and APNG. Recover trustworthy partial rows, improve first display, progressive panoramas and 48–200+ MP photos. Check large-image zoom, animation disposal, transparency and timings. |
| 49 | 1.4.4 | Sensor decoding by camera and mode. Prioritise CR3 and C-RAW, NEF HE and HE*, ARW, X-Trans and GFX, RW2, RWL, high resolution ORF and ORI, PEF Pixel Shift, 3FR, FFF, IIQ, X3F and phone DNG including ProRAW and Expert RAW. Compare sensor words separately. Locate and validate a genuine RAW payload inside EIP. |
| 50 | 1.4.5 | RAW colours including K25 and Quattro, black and white levels, demosaicing, white balance and matrices. Validate ICC, P3, CMYK, PQ, HLG, Ultra HDR, XR, XT, JPEG 2000, HTJ2K and OpenEXR. Measure SDR and physical HDR or EDR output separately when available. |
| 51 | 1.4.6 | SVG and SVGZ styling, text, filters, masks and timelines with external loads and scripts disabled. Lottie, dotLottie, TGS, interlaced FLIF, FrameLookback, palettes, ColorBuckets, higher precision, animated BPG and MNG. Test full loops and deadlines. |
| 52 | 1.4.7 | PSD and PSB effects and masks, Affinity, Procreate, Clip Studio Paint and CorelDRAW layers. Investigate SAI 1, Pixelmator PXM and PXD, Sketch, compressed XCF and XWD. Distinguish original-size rendering, saved composites and previews. |
| 53 | 1.4.8 | PDF, DjVu, EPS, PS, XPS, JBIG2, EMF, WMF and DXF. Improve font mapping, gradients, transparency, hatches and visible-region redraw. Keep the previous view until detail arrives. Page Up and Page Down change pages. Arrows and navigation buttons change files. |
| 54 | 1.4.9 | FITS, XISF, ND2, DICOM, microscopy, textures and rare cameras. Seek verified BAY, CAP, OBM, PTX, PXN and Rawzor RWZ data. Assess JPEG AI, ECW, MrSID and WSQ specifications, rights, sample access and native feasibility. Keep unverified cases explicitly open. |
| 55 | 1.5.0 | Reduce allocations, full-frame copying, peak memory and executable size. Limit caching and prefetch, cancel obsolete work and use bounded parallelism. Recheck the complete cycle across all three platforms against 1.4.0. |

## Qualification at every stage

* Record image outcome separately from thumbnail outcome. FULL means a full decode, SENSOR a developed capture, COMPOSITE a stored flattened image, PREVIEW a reduced embedded image, PARTIAL recovered pixels, BASE the base layer, POSTER a still from a sequence, ANIMATION a complete cycle, and FAILED a rejected input. Count valid, malformed, generated and held-out inputs separately. Verify pixel values, dimensions, orientation, transparency, delays, loops, pages and error handling as applicable.
* Collect real samples from multiple public sources with provenance and SHA-256. Aim for 100 per available format, 1,000 per popular format and 500 per popular animation family. Report shortfalls. Test 96, 128, 256, 512 and 1,024 px thumbnails with both seekable and in-memory paths. Exercise Explorer and Quick Look.
* Compare the previous release on the same host using balanced run order. Report median, p95, throughput, memory, variance, regressions and hardware gaps. Separate startup, first display, navigation, file I/O and decoding. Check large folders, long sessions and changes in launch latency. Preserve output quality.
* Compare optimised kernels with scalar code. Evaluate SSE4.1, AVX2, BMI2, FMA, AVX-512 and AVX-VNNI where available on AMD64. Test NEON and Dot Product on Windows ARM64 including Snapdragon. Measure cache behaviour, core scheduling and shared memory on Apple silicon. Dispatch only on supported hardware.
* Run the complete regression matrix, verify package contents and matching sources, installation, upgrade, removal, shell integration and updater selection. Sign and notarise with verified identities where available. Document any unavailable physical-device tests or signing credentials.

## Cycle targets relative to 1.4.0

Aim for 260+ verified extensions, 1,000+ camera and capture-mode combinations and 100,000 distinct real files. Target 99.99% full decoding on an independent valid mainstream set. Seek 15–25% lower open time, 20–35% lower thumbnail time, 20–30% less peak memory and 5–10% smaller Windows executables where performance is preserved. Publish the achieved figures and gaps.

## Cycle review

[Stage 55 qualification](STAGE_55.md) records the 1.5.0 results, including the same-host comparisons with 1.4.9 and 1.4.0, the remaining coverage gaps and the limits of the hosted hardware tests.
