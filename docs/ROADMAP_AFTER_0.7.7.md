# Roadmap after Classic Photo Viewer UI 0.7.7

Every stable milestone ships the same version for **Windows x64 (AMD64)**, **Windows ARM64** and **macOS Apple silicon (arm64)**. Intermediate versions are development checkpoints. Keep earlier tags and downloads intact.

## Qualification reports

* [Stage 18 · 0.8.0](STAGE_18.md) covers platform integration, large rasters and performance.
* [Stage 19 · 0.8.3](STAGE_19.md) records web and mobile image coverage, measured performance and remaining profile limits. Open items include HEVC motion, complex JPEG XL combinations and JPEG XT HDR residuals.
* [Stage 20 · 0.8.6](STAGE_20.md) records camera profiles, sensor and thumbnail comparisons, and native benchmarks.
* [Stage 21 · 0.8.9](STAGE_21.md) covers color, gain maps, HDR output and thumbnail processing.
* [Stage 22 · 0.9.2](STAGE_22.md) covers motion, vector graphics and legacy image formats.
* [Stage 23 · 0.9.5](STAGE_23.md) covers professional graphics and animation performance.
* [Stage 24 · 0.9.8](STAGE_24.md) covers specialist formats and photo performance.
* [Stage 25 · 1.0.0](STAGE_25.md) covers startup, long sessions, performance and the [format audit](FORMAT_AUDIT_1.0.0.md).


## Architecture and release rules

* From 0.8.3 onward, publish one installer and one source archive for each supported platform. Label each download with its architecture. Keep both Windows Setup filenames compatible with the updater. Standalone viewers, shell extensions, diagnostics, manifests and benchmark files stay out of stable release attachments. Verify hashes during qualification.

* One project-owned C++23 implementation of codecs, animation, color, geometry, thumbnail generation and CPV-2. Keep the classic UI. Separate OS services and UI bindings, with only the selected CPU's translation units in each binary. No linked third-party decoders, OS image decoders, external rendering engines or runtime codec downloads.
* Test the two Windows front ends, Explorer, the AppKit application and Quick Look. Preserve opt-in associations, setup, compact uninstall and architecture-specific update routing. Keep previous/next and arrow keys for cycling files and Page Up/Down for document pages.
* Compare against the last stable build on each machine. Separate startup, first preview, full detail, navigation, zoom, frame deadlines, file I/O and peak memory. Measure cold and warm runs, median and p95, each thumbnail size and cancellation. Keep CPV-2 inputs, fingerprints and scoring compatible. Report variability and regressions.
* Match pixels including alpha, high precision, orientation, frame order, timing and loop behavior. Track full development, overview, preview, poster, partial recovery and rejection separately. Pass all registered tests and verify packaged executables, installer upgrades and hashes before publication.
* Grow toward 100,000 unique real files, at least 100 per new format when available, thousands per common format. Record hash, profile and provenance. Count generated tests and repeated sizes separately. Use independent references outside production. Never invent successful support for an undocumented variant.

## Stage 18 · 0.7.8–0.8.0

1. **0.7.8** Unify the maintained decoder tree, platform builds and cross-architecture pixel tests. Share the same high-resolution region geometry and cancellation rules.
2. **0.7.9** Optimize current AMD64 dispatch (SSE2, SSSE3, SSE4, AVX2, AVX-512, BMI2, FMA where exact) and ARM64 NEON. Account for core classes and memory on Windows ARM64 and Apple M. Reduce copies, bound adjacent-file prefetch and cancel obsolete work. Optimize Explorer and Quick Look separately.
3. **0.8.0** Stream large rasters with bounded scratch space. Use pyramid levels, tiles and visible rectangles. Keep source detail at native scale. Exercise 100, 200, 500 MP and gigapixel layouts on suitable formats. Replace the whole-file size barrier only where validated random access is possible.

## Stage 19 · 0.8.1–0.8.3 · Web and phone images

* **0.8.1** JPEG including progressive and lossless profiles, interlaced PNG, BMP, TIFF, GIF, APNG, WebP recovery and real thumbnail failures. Triage the known negatives from 0.7.7 by validity and resource requirements.
* **0.8.2** HEIC, HEIF, HEICS, HEIFS, predictive HEVC sequences, AV1 references and AVIF layers and alpha. Investigate AVCI and AVCS as image sequences. Keep general video playback out of scope.
* **0.8.3** JPEG XL large frames, extra channels and subsampling, JPEG XR, JPEG 2000, HTJ2K, JPEG XT HDR residuals and JPEG XS profiles. Assess JPEG AI specification and model rights independently.

## Stage 20 · 0.8.4–0.8.6 · Camera RAW

* **0.8.4** Canon CR3 and reduced modes, Nikon HE and HE★, Sony ARW 32766 and lossless, Fujifilm X-Trans and GFX, Panasonic high resolution, Olympus and OM System.
* **0.8.5** Phase One, Hasselblad, Leica, Pentax, Sigma Foveon, mobile RAW, DCS and DRF. Qualify K25, BAY, CAP and Rawzor RWZ only with verifiable layouts and originals.
* **0.8.6** High-precision demosaicing, black levels, camera matrices, highlight recovery, lens correction, Pixel Shift, Apple ProRAW and Samsung Expert RAW. Separate camera thumbnails from sensor development.

## Stage 21 · 0.8.7–0.8.9 · Color

* **0.8.7** 16-bit, FP16 and FP32 processing and ICC v2/v4.
* **0.8.8** Display P3, Adobe RGB, ProPhoto RGB, Rec.2020, PQ, HLG and Ultra HDR.
* **0.8.9** Phone gain maps, Windows HDR and Apple EDR. Check calibrated physical displays independently of numeric tests.

## Stage 22 · 0.9.0–0.9.2 · Motion and vectors

* **0.9.0** GIF, APNG, WebP, AVIF, HEIF and JXL frame accuracy, timing, bounded buffering and power consumption.
* **0.9.1** SVG/SVGZ, Lottie, dotLottie and TGS typography, masks and effects. No script execution or external requests.
* **0.9.2** FLIF, BPG, MNG, FLIC, ANIM, WMF, EMF, EMZ, WMZ, TinyVG and CGM.

## Stage 23 · 0.9.3–0.9.5 · Professional graphics

* **0.9.3** PSD, PSB, XCF, KRA, ORA and PSPIMAGE with high-precision compositing.
* **0.9.4** Investigate CLIP, Affinity Photo, Designer and Publisher, Corel, Procreate and SAI. Label saved composites and previews.
* **0.9.5** OpenEXR, Deep EXR, ACES, DPX, Cineon and professional exchange profiles.

## Stage 24 · 0.9.6–0.9.8 · Specialist formats

* **0.9.6** PDF, DjVu, XPS, AI, scanned pages, fonts and large-document zoom.
* **0.9.7** Textures, scientific and medical imagery for visual inspection. Investigate ECW, MrSID and WSQ.
* **0.9.8** Photo CD, FlashPix, MIFF, CALS, QTIF and other historical images. Panoramas, 360°, stereo, Live Photos and Motion Photo.

## Stage 25 · 0.9.9–1.0.0

Audit all formats, memory and long sessions, startup, executable sizes and competitor coverage. Test physical machines, signing and notarization when credentials are available. Update documentation and publish 1.0.0 for the three targets.

## Warm performance goals

Milliseconds on a fixed reference machine. A fast embedded preview is assumed for the heaviest formats. These are targets only.

| Image | Open | 256 px thumbnail |
|---|---:|---:|
| JPEG 12 / 48 MP | 30 / 100 | 3 / 8 |
| PNG 12 MP | 100 | 20 |
| WebP 12 MP | 100 | 15 |
| HEIC 12 / 48 MP | 150 / 500 | 15 / 30 |
| AVIF 12 MP | 250 | 30 |
| RAW 24 / 60 MP | 250 / 600 | 10 / 20 |
| Typical PDF page | 100 | 25 |
| Medium SVG | 30 | 10 |
