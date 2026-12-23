# Photography and animation after 0.5.0

[Baseline and known limits](P5_24_NATIVE_COVERAGE.md) · [Previous roadmap](ROADMAP_AFTER_0.3.5.md) · [Qualification record](../tests/native_release_stage.json)

Keep the classic Windows x64 UI, one portable executable, the optional Explorer DLL and compact uninstaller. Use project-written C++23 for all production codecs, rendering and scaling. No WIC decoding, linked third-party codecs or external runtime helpers. Reference decoders are for offline comparisons only. Preserve originals. Keep video playback and additional archive handlers out of scope. Three packages share one regression and stable release. Each package includes thumbnail work and performance measurements.

## Stage 9 · Internet images · 0.5.3

[0.5.3 Stable results, measurements and remaining limits](P5_25_NATIVE_INTERNET.md)

- **0.5.1** — JPEG, PNG, BMP and TIFF. Recognize content even with a misleading extension, handle unusual headers and partial input within limits and reduce work for large photos. For scanned documents and books only Page Up and Page Down change pages. Previous, Next and the corresponding arrow keys switch supported files in the folder, including at an unreadable page. Do not wrap pages into files.
- **0.5.2** — HEIC and HEIF dependencies, grids, rotation and auxiliary data. AVIF and AV1 references, alpha and layers. JPEG XL channels, filters and composition. JPEG XR color and quantization. JPEG 2000 and HTJ2K profiles. Test 48, 100 and 200 MP sources and record resource limits separately from invalid syntax.
- **0.5.3** — GIF disposal and transparency, APNG recovery and blending, WebP animation, animated AVIF, JPEG XL and HEIF sequences. Verify each frame, duration and loop, including malformed tails. Distinguish a full image, full animation, partial reconstruction, base layer, embedded preview, poster and rejection.

## Stage 10 · Camera RAW · 0.5.6

- **0.5.4** — Canon CRW, CR2, CR3, C-RAW, sRAW and mRAW, Nikon HE and HE★, Sony lossless compressed modes, Fujifilm X-Trans and GFX, Panasonic, Olympus and Pentax.
- **0.5.5** — Phase One IIQ up to 150 MP, Hasselblad, Leica, Sigma Foveon, Kodak K25, Casio BAY, CAP, Leaf, rare and mobile RAW. Verify layouts on identified samples. Investigate INSP, stereo JPS/PNS and THM.
- **0.5.6** — High-precision demosaicing, white balance, black levels, camera matrices, highlights, Pixel Shift, high-resolution shots, Apple ProRAW and Samsung Expert RAW. Report sensor words and rendered colors separately. An embedded JPEG can supply a thumbnail but cannot silently stand in for full development.

[0.5.6 Stable results, measurements and remaining limits](P5_26_NATIVE_CAMERA.md)

Follow up on Kodak K25, Casio BAY and legacy CAP when verified originals are available. Sony compression 32766 remains preview-only. Track camera-specific color, multi-shot support and the last two DC-S5 rows separately from file recognition.

## Stage 11 · Vector graphics and animation · 0.5.9

[0.5.9 Stable results, measurements and remaining limits](P5_27_NATIVE_VECTOR.md)

- **0.5.7** — SVG/SVGZ filters, masks, gradients, fonts and SMIL.
- **0.5.8** — Lottie, dotLottie, TGS, MNG, BPG, FLIF and ANI.
- **0.5.9** — WMF, EMF, TinyVG, EPS, AI, FLI/FLC and IFF ANIM. Cache geometry and fonts. Redraw visible regions without flashing. Never run scripts or fetch external assets.

## Stage 12 · HDR and professional graphics · 0.6.2

[0.6.2 Stable results, measurements and remaining limits](P5_28_NATIVE_HDR.md)

- **0.6.0** — Retain 16-bit, FP16 or FP32 precision until output, ICC v2/v4, Display P3, Adobe RGB, ProPhoto RGB, Rec.2020, HDR10, PQ, HLG, Ultra HDR and phone gain maps. Compare SDR mapping and physical HDR displays.
- **0.6.1** — PSD/PSB, XCF, KRA, ORA, CLIP, Affinity, PSPIMAGE and Corel CPT/CDR. Reconstruct layers, masks, groups and effects where verified.
- **0.6.2** — EXR, ACES, DPX, Cineon, JPEG XT, XS and HTJ2K. Evaluate JPEG AI only with adequate specifications, model rights and independent examples.

## Stage 13 · Books and scans · 0.6.5

[0.6.5 Stable results, measurements and remaining limits](P5_29_NATIVE_BOOKS.md)

- **0.6.3** — PDF embedded fonts, CID, CMap, Unicode, complex images and transparency.
- **0.6.4** — Embedded JBIG2 and JPEG 2000, DjVu, XPS and large scanned books.
- **0.6.5** — Smooth zoom, paging, cache reuse and page recovery. Retain the stage 9 key assignments. Test both directions and compare regions with the full page.

## Stage 14 · Specialist formats · 0.6.8

[0.6.8 Stable results, measurements and remaining limits](P5_30_NATIVE_SPECIALIST.md)

- **0.6.6** — Photo CD, FlashPix, PICT, WPG, Rawzor, SIXEL, RLA/RPF, PIC and Targa aliases VDA, ICB and VST.
- **0.6.7** — DDS, KTX2, Basis, ASTC, PVR, PVRTC2 and proprietary textures.
- **0.6.8** — DICOM, FITS, CZI, NIfTI, NRRD, MRC, OME-TIFF, SVS and GeoTIFF. Medical viewing remains for visual inspection only. Require real samples and trustworthy format information for obscure profiles.

## Stage 15 · Performance and stability · 0.7.1

[0.7.1 Stable results, measurements and remaining limits](P5_31_NATIVE_PERFORMANCE.md)

- **0.6.9** — Profile codecs and memory. Gate SSE2, SSSE3, SSE4.1, AVX2, FMA3, BMI2 and AVX-512 by CPU and OS capabilities. Compare optimized results against scalar output.
- **0.7.0** — Row, tile and region decoding, bounded concurrency, buffer reuse, reduced copying and reads, adjacent-file prefetch and prompt cancellation. Measure first paint, full resolution, navigation and zoom.
- **0.7.1** — Cross-format regression, correction of new failures, Windows qualification and stable release audit.

## Measurement and release policy

Warm targets on a fixed machine in ms. Measure cold calls, median, p95, bytes read and peak working set separately for each path. Alternate previous and candidate builds. Include actual Windows COM requests at 96, 128, 256, 512 and 1024 px. Targets with * assume a suitable preview. Report files without one separately.

| Input | Open | 256 px |
| --- | ---: | ---: |
| JPEG 12 / 48 MP | 30 / 100 | 3 / 8 |
| PNG 12 MP | 100 | 20 |
| WebP 12 MP | 100 | 15 |
| HEIC 12 / 48 MP | 150 / 500 | 15* / 30* |
| AVIF 12 MP | 250 | 30* |
| RAW 24 / 60 MP | 250 / 600 | 10* / 20* |
| Ordinary PDF page | 100 | 25 |
| Medium SVG | 30 | 10 |

Grow toward at least 50,000 unique real inputs across these stages. Aim for 10,000 JPEG, 5,000 PNG, 3,000 each WebP, HEIC/HEIF and AVIF, 1,000 JXL, 2,000 TIFF, 2,000 each animated GIF and WebP, 1,000 APNG, 500 each animated AVIF and JXL, 5,000 SVG/SVGZ, 500 per common RAW extension, 300 per professional format, 100 per rare format where available and 2,000 PDFs. Count overlaps only once. Report the actual coverage, known negatives, missing sources and synthetic tests.

Verify dimensions, orientation, alpha, color, frame order and timings, recovery, resource limits, cancellation, read-only behavior and unchanged source hashes. Run Linux and Windows regression, GUI and Explorer tests, upgrade and uninstall. Audit the source tree and binary hashes before publishing. Verify downloads, main and tag.

## Stage 16 · Classic Photo Benchmark · 0.7.4

[Shipped in 0.7.4 · protocol, measurements and regression](P5_32_NATIVE_BENCHMARK.md)

Keep all three work packages together for a single stable release. The benchmark lives in the viewer. It uses the same native project C++23 codecs and thumbnail engine as the released viewer and Explorer provider. No telemetry or external decoding tools.

- **0.7.2** — Create eight deterministic scenes (landscape, city, portrait, night, graphics, transparency, high entropy and motion). Prepare a versioned, separately downloadable data set. Measure full stills from resident encoded data, excluding preparation, file access, warm-up and pixel verification. Report MPix/s or GPix/s in every performance value, median ms, p95 and peak memory. Include CPU, core count, logical processors, RAM, SIMD capabilities, viewer and data versions.
- **0.7.3** — Use actual thumbnail decoding and animation playback. Measure thumbnails per second and composited frames per second without playback delays. Offer native automatic execution, single-thread and concurrent-image throughput, plus automatic, scalar, AVX2 and AVX-512 dispatch where available. Include timed stress testing, progress and cancellation. Check results against fixed pixels and invalidate incomplete or failing scores.
- **0.7.4** — Add Benchmark after View and F9. Provide Standard, Extended, Stress Test and Custom modes, a selectable format list, photo, thumbnail, animation and overall ratings, local comparison and TXT, CSV and JSON export. Run regression, Windows GUI and upgrade tests, audit and verify the published release.

| Family | Test images | Overall weight |
|---|---|---:|
| JPEG | 12, 24 and 48 MP, sequential and progressive | 20% |
| PNG | 4 and 12 MP, RGB and RGBA | 15% |
| WebP | 4 and 12 MP, lossless and lossy | 10% |
| HEIC | 12 and 48 MP, 8 and 10 bit | 15% |
| AVIF | 4 and 12 MP, 8 and 10 bit | 10% |
| JPEG XL | 12 and 24 MP, lossy and lossless | 5% |
| BMP | 12 and 48 MP | 5% |
| Thumbnails | 256 px across the selected families | 10% |
| Animations | GIF at 800 × 600, animated WebP and APNG at 1920 × 1080 | 10% |

Use a fixed 10,000-point reference and weighted geometric means. Keep incomplete selections out of the overall ranking. Separate test data preparation from timed work. Keep photographs, documents, RAW, ordinary video and online score publication out of this suite.


## Stage 17 · Autonomous Classic Photo Benchmark · 0.7.5–0.7.7

[Shipped in 0.7.7 · measurements and regression](P5_33_AUTONOMOUS_BENCHMARK.md)

Deliver the following work as one stable 0.7.7 release. Keep the project C++23 implementation independent of installed codecs, libraries and online services.

- **0.7.5** · CPV-2 generates deterministic master scenes and encodes its entire selection in RAM. Use specialized project encoders for baseline and progressive JPEG, PNG, APNG, GIF, lossy and lossless WebP, animated WebP, HEIC, AVIF and JPEG XL. Build both BMP sizes locally. Preserve the 15 still jobs, 10 thumbnail jobs and 3 animation jobs. Avoid fixture downloads, embedded compressed test pictures, disk caches and temporary image files.
- **0.7.6** · Separate input generation, encoding, verification and warm-up from measured native decoding. Verify compressed streams and output pixels across machines. Offer Auto (Viewer), Single Thread and Multi Thread (Batch) with Auto, 2, 4, 8, 16, 32 or 64 jobs subject to CPU and available memory. Record requested and effective concurrency. Keep single and batch ratings separate. Run stress tests without a score.
- **0.7.7** · Give Overall a separate bold value. Keep F9, local reports, matching-run comparison and the four modes. Remove pack controls and network access from the benchmark. Calibrate a fixed CPV-2 reference worth 10,000 points and reject CPV-1 comparisons. Check validity with independent readers outside the product, run full regression, verify offline Windows operation and upgrades, audit the source and binaries and publish stable.

