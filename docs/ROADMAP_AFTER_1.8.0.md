# Classic Photo Viewer UI · Plan after 1.8.0

The baseline is [1.8.0](STAGE_85.md). Each stage has one version and its own branch from the development archive, starting with `stage86-1.8.1`. Ship the same features on Windows x64 (AMD64), Windows ARM64 and Apple silicon (arm64, macOS 15 and 26). Use only original C++23 for the viewer, codecs, rendering, thumbnail providers, diagnostics and benchmarks. Preserve the scalar reference. Exclude third-party and OS codecs including static libraries. General video playback and broader archive browsing remain outside this cycle.

## Releases

| Stage | Version | Work and acceptance |
| --- | --- | --- |
| 86 | 1.8.1 | Reduce first photo and thumbnail latency, navigation delays and working memory. Start with the ordinary JPEG slowdown on macOS 26. Retain the large thumbnail gains. Expand privacy-preserving diagnostic coverage and verify pixel identity against the reference. [Report and timings](STAGE_86.md) · [First display](stage86-open.csv) · [Camera JPEGs](stage86-apple-jpeg.csv). |
| 87 | 1.8.2 | HEIC, HEIF, AVIF, AV1 and JPEG XL sequences, dependencies, layers, alpha and progressive images. Expand AVCI and AVCS prediction and transforms. Start an independent VVC still-picture reader for HEIF with verified bitstreams. [Report and timings](STAGE_87.md) · [JPEG XL](stage87-transforms.csv) · [Thumbnails](stage87-area.csv). |
| 88 | 1.8.3 | Prioritise real sensor development across camera modes. Cover Canon CR3 and C-RAW, Nikon NEF HE and HE★, Sony ARW and Pixel Shift, Fujifilm X-Trans and GFX, Panasonic, Olympus, Leica, Hasselblad, DJI and GoPro. Separate sensor output from saved previews. [Report and timings](STAGE_88.md) · [Camera results](stage88-capture-replay.csv) · [VVC tests](../tests/stage88_tests.cpp). |
| 89 | 1.8.4 | RAW colour, mobile DNG including Apple ProRAW and Samsung Expert RAW, Sigma Foveon and Kodak. Verify ICC and HDR, PQ and HLG, ISO gain maps, Ultra HDR and JPEG XT with independent colour references and SDR fallback checks. |
| 90 | 1.8.5 | GIF, APNG, WebP, FLIF, SVG, Lottie and SVGA. Verify effects, masks, fonts, frame dependencies, timing and loops. Start Rive with documented objects, properties and interpolation. |
| 91 | 1.8.6 | JPEG, PNG, TIFF, BigTIFF, JPEG 2000 and JPEG XR. Cover unusual compression and plane layouts, large regions, partial strips and truncated inputs. Validate surviving pixels and bounded recovery. |
| 92 | 1.8.7 | PSD, PSB, Affinity, Sketch, CorelDRAW, Pixelmator Pro, Krita and SAI 1 and 2. Compare layer reconstruction with saved composites and test copies without previews. |
| 93 | 1.8.8 | PDF, DjVu, XPS, EPS, AI and DXF. Focus on Cyrillic, font mapping, transparency and accurate visible-region rendering without flicker. Preserve Page Up/Down for pages and file navigation for previous/next. |
| 94 | 1.8.9 | DICOM, FITS, XISF, scientific, map and texture images. Evaluate NDPI, SCN and MRXS microscopy. Research JPEG AI, ECW and MrSID with independent sources and documented usage rights. |
| 95 | 1.9.0 | Profile the entire engine, long sessions, memory, launch time, package size, compatibility and recovery. Publish repeatable comparisons with 1.8.0 and identify remaining limits. |

## Evidence and scope

* Begin with 259 registered extensions, 258 eligible for thumbnails, 22,359 distinct public hashes and 1,814 camera and mode pairs. The cycle targets 50,000 real files, 2,500 camera and mode pairs, 5,000 animations and 500,000 verified frames. Seek 100 independent real inputs per common format. Keep unavailable inputs and expected refusals separate from accepted files.
* Track unsupported VVC, Rive, SAI 1, ECW and MrSID samples from the [research ledger](stage85-research.csv). Keep BAY, CAP, OBM, PTX, PXN and RWZ open pending original camera files, reliable format descriptions and reference output. Require credible bitstreams, independently usable model parameters and distribution terms for JPEG AI. Register new formats only after real pixel and thumbnail verification.
* Record source dimensions, exact pixel checks, transparency, correct colour, timing, disposal and loops. Report posters, partial recovery, built-in camera previews, saved composites and full decoding separately. Keep diagnostic reports free of paths, filenames, embedded metadata and image contents.
* Optimise AMD64 dispatch (SSE4.1, AVX2, FMA, AVX-512, VNNI where beneficial), ARM64 NEON, dot product and scheduling on Snapdragon and Apple M processors. Verify memory use, energy where measurable, foreground latency, Explorer and Quick Look. Report virtual runners separately from physical systems.
* Keep CPV-2 unchanged as the default and CPV-3 optional. Preserve GPix/s, workload definitions, scoring and instruction reporting. Alternate versions on identical hosts. Compare first and repeated opens, median, p95, peak memory, frame deadlines and 96, 128, 256, 512 and 1,024 px thumbnails. Require pixel identity for performance changes.
* Run full regression, compatibility replays, standalone source builds and install, upgrade and removal checks before every stable release. Keep evidence and development in each stage branch and archive. Tag a clean main tree and ship only three architecture-labelled installers and three matching source kits.
