# Classic Photo Viewer UI development roadmap

Approved direction after [0.1.4 Stable](P5_4_NATIVE_FORMATS.md). Versions below are milestones. The release README and measured qualification record define actual support. The objective is to open web photographs, illustrations and animations and produce fast, accurate Explorer thumbnails, then expand camera and specialized support.

## Engineering rules

Keep all production decoding in our own native C++23 on Windows AMD64. Ship one portable EXE with static CRT, an optional first-party COM thumbnail DLL, compact setup and uninstall tools. No third-party production decoders, system codec fallback, scripting engines, network fetches for image content or external converters. Keep graphics embedded, the classic interface and read-only source access. Test tools may use independent oracles offline. See the [project contract](PROJECT_PLAN.md).

Detect content by signature. Distinguish full detail, embedded preview, poster, partial output, invalid input and unsupported coding. Never invent missing pixels. Bound allocations, dimensions, recursion and cumulative work, including on malformed files. Use a shared reader across display, properties, diagnostic and shell paths. Preserve accurate color, orientation, transparency, loop counts, timing and frame disposal. Explorer needs a representative still without playing the whole animation.

## Milestones

| Version | Work |
| --- | --- |
| 0.1.5 | Internet compatibility. Extend JPEG headers, 12-bit and arithmetic coding, MPO, Ultra HDR and Motion Photo base images. Check PNG, APNG, GIF, WebP, BMP, DIB, AVIF and safe damaged-file recovery. Test misleading suffixes, JIF, JFI, MPO, HIF and AVIFS. Close display and thumbnail gaps, including large DNGs. |
| 0.1.6 | HEIC and HEIF. Multi-slice and tiled HEVC, 8/10/12-bit sampling, composition, sequences, phone photos, gain maps, Display P3, BT.2020, PQ and HLG. Reduce reads and decoding for thumbnails. |
| 0.1.7 | JPEG XL ICC, extra channels, floats, progressive LF, noise, splines, blending, crop and previews. JPEG XR CMYK, quantization, transparency and transform performance. |
| 0.1.8 | TIFF and BigTIFF pages, compression, planar and floating samples, CMYK, pyramids, scans and GeoTIFF. Stream strips, tiles and visible regions of very large images. |
| 0.1.9 | SVG and SVGZ text, fonts, CSS, SMIL, gradients, filters, masks, patterns and markers. WMF, EMF/EMF+, ANI, MNG, JNG, Lottie, dotLottie and Telegram TGS. No JavaScript or external loads. |
| 0.2.0 | Camera RAW second generation. Expand Canon CRW/CR2/CR3 including reduced modes, Nikon NEF/NRW high efficiency, Sony ARW/SRF/SR2, RAF X-Trans and GFX, RW2, ORF high resolution, PEF Pixel Shift, SRW, X3F, Leica, Hasselblad, Apple ProRAW and DJI DNG. Investigate IIQ, FFF, MOS, DCR, KDC, K25, BAY, CAP, EIP, GPR, MDC, identified RAW layouts and RED R3D. Prioritize demonstrable sensor decoding. |
| 0.2.1 | PSD and PSB layer composition, XCF, KRA, ORA, CLIP, PSPIMAGE, Aseprite, Affinity Photo research and PDN. |
| 0.2.2 | EXR B44/B44A, DWA, multipart, layers and deep data, DPX, Cineon, RGBE, ACES, HDR display and SDR mapping. |
| 0.2.3 | DDS BC6H, KTX/KTX2, ASTC, PVR, PKM, VTF, BLP, WAL, WAD and Basis textures. |
| 0.2.4 | BPG, FLIF, JPEG-LS, JPX, JPM, MJ2, JPEG XS, JPEG AI, WBMP, PICT, IFF/ILBM/LBM, PCD, FPX, MacPaint and legacy mobile images. |
| 0.2.5 | PDF, DjVu, EPS, PS, AI, XPS/OXPS and comic archives including CBZ and CBR. Treat document rendering as a separate bounded subsystem. |
| 0.2.6 | DICOM, NIfTI, Analyze, NRRD, MRC, FITS extensions, OME-TIFF, SVS, microscopy and satellite data for visual inspection only. |
| 0.2.7–0.2.9 | Stage 1 with one 0.2.9 release. Smooth document zoom, scan detail and rendering fidelity. See the [follow-up plan](ROADMAP_AFTER_0.2.6.md). |
| 0.3.0–0.3.2 | Stage 2 with one 0.3.2 release. Close photo, animation and color gaps. Standalone video stays with MPC. |
| 0.3.3–0.3.5 | Stage 3 with one 0.3.5 release. Improve RAW, layers and specialist images. |

Closed or undocumented encodings require feasibility tests. For RAW, compare sensor arrays separately from rendered color. Improve Bayer and X-Trans demosaicing, dual illuminants, white balance, highlights, black levels, Foveon calibration, DNG opcodes, JPEG XL tiles and lens correction. Embedded previews are appropriate for thumbnails. Full-resolution claims require sensor detail.

## Performance and qualification

Use a portable scalar reference and runtime AMD64 dispatch. Measure SSE2, SSSE3, SSE4.1, AVX, AVX2, FMA3, BMI1/2 and AVX-512 where applicable on AMD and Intel. Require the reference quality for every path. Evaluate bounded parallelism, mapped and streaming reads, buffer reuse, cancellation on navigation, nearby image caching and visible-region decoding.

For typical files on a recorded reference machine, target a 256-pixel thumbnail within 5 ms for JPEG, 10 ms for PNG and WebP, 20 ms for HEIC and AVIF and 15 ms for RAW or PSD with previews and for animated images. Report tails, cold I/O, peak memory and Explorer separately. Compare against the previous stable on identical inputs with alternating runs.

Build a deduplicated real-file corpus from multiple independent sites, including phone cameras, social and messaging exports, shops and wallpapers. Target 2,000 JPEGs, 1,000 each of PNG, WebP, HEIC/HEIF, AVIF and SVG, 500 animated examples each of GIF, WebP, APNG and AVIF, 300 per common camera extension and 100 per new format where available. Count generated fixtures separately. Publish coverage gaps without counting malformed cases as successful opens. Do not commit private photographs or personal metadata.

For each change test affected readers, thumbnail sizes, timing, orientation, alpha, colors and memory. For animations compare all frames, disposal and delay. Classify invalid and unsupported files separately. Before stable publication run full Linux and Windows regression, UI and upgrade checks, compare the exact clean source and binaries and verify public downloads against SHA-256.
