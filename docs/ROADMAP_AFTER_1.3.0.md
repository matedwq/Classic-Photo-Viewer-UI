# Classic Photo Viewer UI after 1.3.0

[1.3.0 qualification](STAGE_35.md) · [Previous roadmap](ROADMAP_AFTER_1.0.0.md) · [Development archive](../README.md)

**One stage equals one version.** Starting with stage 36, each stage has a single stable release shared by Windows x64 (AMD64), Windows ARM64 and macOS on Apple silicon (arm64). Development, optimisation and regression testing all use that stage's version. Use a separate branch for every stage, named `stage<number>-<version>` (for example `stage36-1.3.1`). Start it from the latest qualified development tree on `archive`. Keep its tests, qualification and release report together. After qualification, preserve the stage branch, advance `archive` to the completed work and export the verified production sources to `main`. The numbering of earlier releases stays intact.

## Release plan

| Stage | Version | Planned work |
| ---: | :--- | --- |
| 36 | [1.3.1](STAGE_36.md) | Everyday photos, phone cameras, thumbnails and Classic Photo Diagnostic 2 |
| 37 | [1.3.2](STAGE_37.md) | HEIC, HEIF, AVIF and JPEG XL layers, references and sequences |
| 38 | [1.3.3](STAGE_38.md) | Professional camera RAW, sensor decoding and colour calibration |
| 39 | [1.3.4](STAGE_39.md) | SVG, vector animation and animated image playback |
| 40 | [1.3.5](STAGE_40.md) | Colour management, HDR and high-precision images |
| 41 | [1.3.6](STAGE_41.md) | Layered artwork and full-resolution compositing |
| 42 | [1.3.7](STAGE_42.md) | Rare camera, still image and 2D drawing formats |
| 43 | [1.3.8](STAGE_43.md) | Scientific images, medical images and textures |
| 44 | [1.3.9](STAGE_44.md) | Documents, scanned pages and sharp zoom |
| 45 | [1.4.0](STAGE_45.md) | CPU and memory optimisation, navigation and [optional CPV-3](#benchmark-suite-selection) |

## Starting point

In the [1.3.0 compatibility run](STAGE_35.md), 2,718 of 2,736 files produced both a display image and a thumbnail. These included 25 partial images, five base layers and two posters. The 18 rejections covered five HEIC, nine JPEG XL, three GIF and one APNG file. Reproduce these cases and distinguish invalid data, resource limits and decoder gaps. Record full images, previews, recovered pixels, base layers, posters and rejections separately.

## Stage scope

### 36 · Everyday photos and diagnostics

[Implementation, tests, performance and limits](STAGE_36.md) · [Stage branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage36-1.3.1)

Improve JPEG, PNG, TIFF and WebP header handling, colour variants, safe partial recovery and large panoramas. Test HEIC, HEIF and AVIF from recent iPhone, Samsung, Xiaomi and Google Pixel cameras, including 48–200 MP photos. Handle additional container layouts and isolate damaged optional auxiliaries while validating essential references and alpha. Keep thumbnails fast and full detail available at zoom.

Classic Photo Diagnostic 2 should report the codec, profile, compression, rejection reason, elapsed time and peak memory. Check opening and thumbnail generation independently. Offer an opt-in pass over every frame or page. Exclude paths, filenames, embedded metadata and file contents from reports.

### 37 · Modern codecs

[Implementation, tests, performance and limits](STAGE_37.md) · [Stage branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage37-1.3.2)

Extend HEVC motion compensation and residual decoding for HEIF P and B pictures. Handle AV1 spatial and temporal layers, transparency and animated AVIF reference frames within bounded memory. Extend JPEG XL VarDCT and modular decoding, extra channels, patches, references and progressive display. Present the first available frame promptly and prepare later frames in the background.

### 38 · Professional cameras

[Implementation, tests, performance and limits](STAGE_38.md) · [Camera audit](stage38-cameras.csv) · [Stage branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage38-1.3.3)

Expand Canon CR2 and CR3, Nikon NEF and NRW, Sony ARW, Fujifilm X-Trans, Panasonic, Leica, OM System, Pentax, Hasselblad, Phase One and Sigma Foveon coverage. Include DNG, Apple ProRAW, Samsung Expert RAW and JPEG XL tiles in DNG. Verify black levels, white balance, demosaicing and colour matrices by camera and capture mode. Track sensor output separately from embedded JPEG previews.

### 39 · Vector graphics and animation

[Implementation, tests, performance and limits](STAGE_39.md) · [Stage branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage39-1.3.4)

Improve SVG and SVGZ styling, filters, masks, text, gradients and transforms. Cover animated SVG, Lottie, dotLottie, TGS, MNG and ANI. Check GIF, APNG and WebP compositing, disposal, timing, looping and recovery. Test presentation on 60–240 Hz displays while respecting source frame durations. Keep rendering offline with scripts and external resource loads disabled.

### 40 · Colour and HDR

[Implementation, tests, performance and limits](STAGE_40.md) · [Stage branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage40-1.3.5)

Validate ICC transforms for Display P3, Adobe RGB, ProPhoto RGB, Rec. 2020 and CMYK. Test Ultra HDR JPEG, gain maps, PQ and HLG on Windows HDR and Apple EDR displays with a consistent SDR rendering path. Extend JPEG XR, JPEG XT, JPEG 2000, HTJ2K and OpenEXR coverage.

### 41 · Layered artwork

[Implementation, tests, performance and limits](STAGE_41.md) · [Stage branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage41-1.3.6)

Improve PSD and PSB masks, groups, blend modes, effects and adjustment layers. Extend coverage for Affinity, Procreate, Clip Studio Paint, CorelDRAW, PHOTO-PAINT, Krita, GIMP, Paint.NET, Aseprite and MediBang MDP. Render supported layers at full resolution and identify any saved composite or preview used for display.

### 42 · Less common formats

[Implementation, tests, performance and limits](STAGE_42.md) · [Stage branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage42-1.3.7)

Investigate EIP, K25, BAY, CAP, OBM, PTX, PXN and RWZ using verified camera samples and format specifications. Check HEICS, HEIFS, FLIF, BPG, SFW, SFF and QOIR, plus EMF, WMF, HPGL and basic 2D DXF. Assess JPEG AI feasibility under the native implementation constraints. Document unresolved formats and missing samples explicitly.

### 43 · Specialist images

[Implementation, tests, performance and limits](STAGE_43.md) · [Stage branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage43-1.3.8)

Extend FITS and XISF for astrophotography, DICOM, NIfTI, microscopy and JPEG-LS for multidimensional images, and DDS, ASTC, KTX2 and Basis Universal for textures. Investigate ECW, MrSID and WSQ specifications, sample availability and implementation rights before committing to support.

### 44 · Documents and scans

[Implementation, tests, performance and limits](STAGE_44.md) · [Stage branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage44-1.3.9)

Improve PDF fonts, encodings, transparency and gradients. Check DjVu, XPS, EPS, PS and JBIG2 with bounded parsing and rendering. Cache pages and redraw the visible region at the requested scale in the background, retaining the current image until the replacement is ready. Page Up and Page Down turn pages. Left and Right arrows and the Previous and Next buttons navigate files.

### 45 · Performance and benchmarking

Reduce allocations and copies, reuse buffers, cancel obsolete work and bound parallel decoding, caching and prefetch. Measure startup, first paint, large-folder navigation, thumbnail throughput and sustained memory use. Evaluate SSE4, AVX2, FMA and AVX-512 on AMD64, NEON and Dot Product on Windows ARM64 including Snapdragon, and NEON, core scheduling and cache use on Apple M-series chips. Dispatch only to supported instructions and verify accelerated output against the scalar implementation.

## Benchmark suite selection

Stage 45 introduces a **Benchmark suite** dropdown in the existing Benchmark window on all three platforms. Every newly opened window defaults to **CPV-2**, including after a previous CPV-3 run. Users can select **CPV-3** explicitly and switch back while idle. Keep the suite choice separate from the existing test mode, thread and SIMD controls. Lock the selector during a run.

* **CPV-2 stays unchanged.** Preserve its [generated inputs and benchmark rules](P5_33_AUTONOMOUS_BENCHMARK.md), encoded fingerprints, pixel checks, modes, scheduling, timing, weights, reference score, export formats and historical comparisons.
* **CPV-3 is a separate suite.** Give it its own workload definitions, checks, scoring baseline and report identifier. Display the suite alongside its results. Keep scores, comparisons and rankings separate across suites. Switching suites must never relabel a previous result.
* **Run starts preparation.** Opening the viewer, browsing photos, generating shell thumbnails, opening Benchmark or changing the dropdown must do no benchmark preparation. Generate and compress deterministic fixtures in memory using project-owned C++ only. Exclude preparation from timed workloads. Use no downloads or bundled photo collection. Release buffers on completion, cancellation and error.

### CPV-3 measurements

| Workload or result | Unit |
| --- | --- |
| Photo decoding, animation and HDR processing, reported separately | Gpix/s |
| Thumbnail generation, RAW development and vector rendering, reported separately | Mpix/s |
| First image and folder navigation using in-memory fixtures, reported separately | ms |
| Peak memory | MiB |
| **Overall** | **points** |

Keep units visible in the Performance column and show the Overall score in bold. Report real file and process startup measurements separately from the in-memory benchmark.

Before release, replay CPV-2 against the previous stable version with matching settings. Check encoded and decoded fingerprints, scoring on fixed timing inputs and compatibility with existing reports. Test the default selection, switching both ways, cancellation, reopening, export and isolation of CPV-3 results on all three platforms.

## Release checks for every stage

* Use only project-owned native C++23 in production. Share the codec and rendering core across platforms. Keep CPU and UI integration platform-specific. Exclude third-party and system codecs, including statically linked decoders. Independent reference tools belong in tests. Video playback and general archive extraction remain outside scope.
* Run full regression on all three platforms. Check image quality, orientation, colour, alpha, animation frames and timing, page traversal, cancellation, malformed inputs and memory limits. Verify thumbnails at 96, 128, 256, 512 and 1024 pixels. Aim for 100 distinct real samples per new format where available and report shortfalls.
* Compare the previous stable and the candidate on the same hardware with identical inputs and settings. Report median and p95 latency, throughput, peak memory, variance, regressions and hardware gaps. Verify image quality independently of speed.
* Verify install, update, uninstall, shell integration, architecture selection and source exports. Sign Windows packages and notarise macOS packages when verified identities are available. Publish only three installers and three matching source archives with explicit architecture labels. Keep development reports on the archive branch.

## Targets for 1.4.0

These are goals for the cycle. Report measured results and gaps against 1.3.0 on equivalent hardware.

* Verify at least 250 extensions and 1,000 camera model or capture mode combinations. Grow the corpus to 100,000 distinct real files with documented origin. Count generated and negative cases separately.
* Aim for at least 99.99% full decoding on a held-out set of valid mainstream images. Report sample counts and keep preview-only and partial results separate.
* Target 20–40% faster opening, 30–50% faster thumbnails and 20–30% lower peak memory while preserving image quality.
