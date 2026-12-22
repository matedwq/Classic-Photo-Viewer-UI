# Photo and animation roadmap after 0.3.5

[Baseline and limits](P5_19_NATIVE_SPECIALIST.md) · [Previous stages](ROADMAP_AFTER_0.2.6.md) · [Qualification data](../tests/native_release_stage.json)

Keep the classic Windows x64 UI, portable viewer, optional Explorer DLL and compact uninstaller. Use only project-written C++23 for production, including codecs. Independent programs and libraries may supply offline references. No runtime WIC or third-party fallback, general video player, new archive handlers or network loading of document assets. Preserve originals. Group three work packages into one stable release after regression.

## Stage 4 · Speed and internet images · 0.3.8

Shipped in [0.3.8 Stable](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.3.8). [Results and remaining limits](P5_20_NATIVE_INTERNET.md).

| Work | Scope |
| --- | --- |
| 0.3.6 | Profile opening, navigation, cancellation, adjacent-image prefetch, memory and thumbnails across families. Prefer measured improvements in common paths. Avoid full reads and full-size intermediate surfaces where possible. Reuse buffers, decode by row, region or tile, bound worker count. Evaluate SSE2, SSSE3, SSE4.1, AVX, AVX2, FMA3, BMI2 and AVX-512 by operation with runtime CPU and OS checks and a portable reference. |
| 0.3.7 | Triage the photo survey by failure and reference result. Prioritize HEIC/HEIF containers, HEVC grids, multilayer and auxiliary data, AVIF/AV1, JPEG XL channels, filters and layers, JPEG XR and JPEG 2000 high depth and color, and uncommon BMP layouts. Separate valid profiles, damage and resource budgets. |
| 0.3.8 | Check every frame, canvas disposal, timing and recovery for GIF, APNG, WebP, animated AVIF and JXL. Replay animated SVG, Lottie, dotLottie and TGS. Improve supported rendering and recovery without executing scripts. Keep complete playback, recovered frames and posters distinct. |

Provisional warm goals on consistent hardware, in milliseconds for 256 px thumbnails: Nikon D3/D700 5, Leica M8 15, Canon 5DS 20, 48 MP HEIC without a preview 300. For heavy DNG target median opening below 500 ms and p95 below 2 seconds. Report missed targets, source dimensions, thumbnail path and working set. A preview must never silently replace a developed photo.

## Stage 5 · Camera RAW · 0.4.1

Shipped in [0.4.1 Stable](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.4.1). [Coverage and unresolved items](P5_21_NATIVE_CAMERA.md). K25, BAY, CAP, additional Phase One layouts and other unverified modes remain open.

| Work | Scope |
| --- | --- |
| 0.3.9 | Canon CRW, CR2, CR3 including C-RAW, sRAW and mRAW, Nikon HE and HE★, Sony compressed modes, Fujifilm X-Trans, GFX and lossy RAF, Panasonic and Olympus high resolution. |
| 0.4.0 | Phase One IIQ, Hasselblad, Sigma Foveon, Leica, Pentax, Leaf MOS, GoPro GPR, Kodak K25, Minolta MDC, Casio BAY, CAP and other rare layouts. Require identified models, reproducible signatures and real samples. |
| 0.4.1 | Sensor geometry, black and white levels, white balance, camera matrices, demosaicing, highlight handling, Pixel Shift, Apple ProRAW, Samsung Expert RAW and other mobile DNG. Check unpacked words and rendered color separately. |

## Stage 6 · Graphics and HDR · 0.4.4

Released [0.4.4 Stable](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.4.4). [Results and remaining limits](P5_22_NATIVE_GRAPHICS.md). The full scope remains open for HDR display verification, additional gain-map and ICC profiles, JPEG XT residuals, proprietary layers, CPT and further HTJ2K profiles. JPEG AI remains conditional.

| Work | Scope |
| --- | --- |
| 0.4.2 | Preserve high precision through 16-bit and FP16/FP32 processing. Extend ICC v2/v4 LUTs, Adobe RGB, Display P3, ProPhoto RGB, Rec.2020, PQ, HLG and HDR10. Test JPEG XT, Ultra HDR and Apple/Samsung gain maps on SDR and HDR displays. |
| 0.4.3 | PSD, PSB, XCF, KRA, ORA, CLIP, Affinity Photo, Paint.NET, PSPIMAGE and CPT. Investigate native layer reconstruction where only a preview is available. Verify groups, masks, blending and large canvases. |
| 0.4.4 | EXR, ACES, DPX, Cineon, HTJ2K (JPH/JHC), JPEG XS and JPEG-LS. Assess JPEG AI only with sufficient specifications, model rights and independent streams. |

## Stage 7 · Specialist files · 0.4.7

Released [0.4.7 Stable](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.4.7). [Coverage, measurements and open items](P5_23_NATIVE_SPECIALIST.md). Remaining work includes Rawzor, interlaced FLIF, additional legacy and JBIG2 profiles, vendor texture modes, clinical and scientific data variants and broader independent samples. Carry these items into the coverage survey.

| Work | Scope |
| --- | --- |
| 0.4.5 | WPG, CUT, VIFF, FAX, XV, PICT, IFF, FlashPix, Photo CD, FLIF and Rawzor. Evaluate GBR, PAT and ABR as image collections. |
| 0.4.6 | DDS, KTX, KTX2, Basis, ASTC, PVR, PVRTC2, vendor textures, compression, levels, faces and channels. |
| 0.4.7 | DICOM, FITS, CZI, NIfTI, NRRD, MRC, OME-TIFF, SVS, GeoTIFF and standalone JBIG/JBIG2. Scientific and medical viewing remains for visual inspection only. |

## Stage 8 · Coverage and performance · 0.5.0

Released [0.5.0 Stable](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.5.0). [Coverage, performance, failures and next work](P5_24_NATIVE_COVERAGE.md). Further work includes missing font maps, advanced transparency, JPX and JBIG2 combinations, fast dense-page rendering and more independent inputs for the corpus goals below.

| Work | Scope |
| --- | --- |
| 0.4.8 | Improve PDF, DjVu, SVG, XPS, AI and EPS fonts, transparency, masks and seamless visible-region rendering during zoom. |
| 0.4.9 | Refresh format and failure surveys, seek new real-world reproducers, extend privacy-preserving diagnostics and bounded recovery. |
| 0.5.0 | Final cross-format performance, quality, stability, memory and Windows compatibility pass. |

## Evidence required at each release

- Grow the deduplicated public corpus toward 5,000 JPEG, 3,000 PNG, 2,000 each of WebP, HEIC/HEIF and AVIF, 1,000 each of animated GIF, WebP and APNG, 500 each of animated AVIF and JXL, 500 per common RAW extension, 300 per professional format and 100 per rare format where available. Report actual counts and missing coverage. Separate synthetic data, known negatives, duplicates and unavailable sources.
- Verify dimensions, orientation, color, alpha, full-resolution output, frame order, loops, delays and thumbnails at 96, 128, 256, 512 and 1024 px. Test partial input, read-only operation, source hashes, cancellation and bounded work. Preserve data and image quality when optimizing. Check optimized paths against scalar output.
- Alternate stable and candidate on the same inputs. Measure cold and warm times, median and p95, peak memory and bytes read. Include actual Explorer COM requests separately. Count preview, poster, partial, budget and unsupported results explicitly.
- Run Linux and Windows regression, GUI, Explorer, migration and uninstall tests. Audit clean sources and binary hashes, publish the verified build only, then verify downloads, main and tag.
