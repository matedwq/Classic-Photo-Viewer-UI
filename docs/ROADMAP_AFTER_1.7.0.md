# Classic Photo Viewer UI · Plan after 1.7.0

The cycle starts at [1.7.0](STAGE_75.md). Each stage has one version and its own branch from the development archive, starting with `stage76-1.7.1`. Ship the same features on Windows x64 (AMD64), Windows ARM64 and Apple silicon (arm64, macOS 15 and 26). Use only the project's original native C++23 for the product, codecs, rendering, thumbnail providers and benchmarks. Keep the scalar reference. No third-party or operating-system codecs. General video playback and broader archive browsing remain out of scope.

## Priorities and acceptance

| Stage | Release | Scope and evidence |
| --- | --- | --- |
| 76 | 1.7.1 | Improve latency and memory in the shared engine. Prioritise Apple HEIC and JPEG XL thumbnails, APNG and animated WebP, with GIF as a control. Reduce allocations and copies, reuse bounded workspaces, schedule independent jobs according to image size, cancel obsolete work and protect foreground opens. Profile Quick Look, cold starts, animation queues, memory and long delays. Check visible regions, nearby file preloading and cache limits. Extend SIMD only for measured wins with identical pixels. |
| 77 | 1.7.2 | Reclassify the outstanding JPEG, TIFF, BMP and damaged raster cases from [Stage 66](STAGE_66.md). Prioritise large strip and tiled TIFF, LZW, fax, SGILog and unusual planar layouts. Check PNG including Apple CgBI, GIF, WebP and APNG. Verify intact regions, damaged tails, oversized inputs, transparency and five thumbnail sizes. Start the outcome ledger below. |
| 78 | 1.7.3 | HEIC, HEIF, AVIF, AV1, AVCI, AVCS and JPEG XL. Revisit the [449 inputs](stage67-comparison.csv). Test alpha, colour, cropping and large grids, predictive frames and references, progressive refinement and native-resolution zoom. Extend AVC image slices, CABAC and dependencies with verified samples. Investigate VVC stills in HEIF separately. |
| 79 | 1.7.4 | Develop original sensor pixels from Canon CR3 and C-RAW, Nikon HE and HE*, Sony lossless and multi-exposure Pixel Shift, Fujifilm X-Trans and GFX, Panasonic, Leica, Hasselblad, Phase One, Sigma and OM System. Extend Apple ProRAW, Samsung Expert RAW, DJI DNG and GoPro GPR. Check new bodies and modes against independent references. A fast initial preview is distinct from final sensor output. |
| 80 | 1.7.5 | Improve Bayer and X-Trans interpolation, defective pixel correction, white balance, highlight recovery and camera matrices. Check 10–16 bit intermediates, ICC v2/v4, CMYK, P3, Adobe RGB, Rec. 2020, PQ, HLG, Ultra HDR and ISO 21496-1 gain maps. Cover JPEG XT enhancements, JPEG XR, JPEG 2000 and HTJ2K rounding, OpenEXR and high-quality SDR thumbnails. Use calibrated panels when available. |
| 81 | 1.7.6 | SVG filters, masks, CSS, typography and path animation, Lottie effects, SVGA and local resources. Extend MNG object and delta operations, FLIF memory handling, higher precision JNG and BPG prediction. Assess Rive objects and timelines with independently usable documentation. Keep remote resources and scripts disabled. |
| 82 | 1.7.7 | Improve native rendering of Photoshop, Affinity, CorelDRAW, Sketch, Pixelmator, SAI, CLIP, Krita and Procreate artwork. Compare layers, masks, adjustments, blend modes, gradients, text and effects with saved previews and merged images disabled. Report the actual image source. |
| 83 | 1.7.8 | PDF, DjVu, EPS, PS, XPS, DXF, EMF and WMF. Verify Cyrillic fonts, transparency, every navigable page and shared resources. Keep the previous image visible during fast region redraw at zoom. Page Up and Page Down turn pages. Arrows and transport buttons change files. |
| 84 | 1.7.9 | DICOM, JPEG-LS, FITS HCOMPRESS, XISF, ND2, NITF, GeoTIFF, Basis Universal, KTX2 and ASTC. Verify samples, planes and thumbnails separately. Research JPEG AI, VVC, ECW, MrSID, Rive, SAI 1, Casio BAY, Phase One CAP, OBM, Pentax PTX, PXN and Rawzor RWZ. Require original inputs, sufficient technical and distribution documentation and verified native display and thumbnails before registration. |
| 85 | 1.8.0 | Compare the entire cycle with 1.7.0. Optimise memory and executable size, stress long sessions and folder navigation, audit every registered extension, run the full regression and qualify all three packages. Sign and notarise when identities are available. |

## Evidence and targets

Keep the original identifiers and input hashes for reproducible tests. Record the full image, its source, animation and each thumbnail separately. Use FULL for a complete render, SENSOR for sensor development, ANIMATED for complete playback, COMPOSITE for saved merged pixels, PREVIEW for a smaller representation, POSTER for a single animation frame and PARTIAL for recovered content. Record UNSUPPORTED, confirmed CORRUPTED and UNAVAILABLE inputs separately. A matching expected failure is a regression check and contributes no successful display.

The baseline inventory has 259 registered extensions, 22,359 retained public file hashes including camera sensor records and 1,814 camera and mode pairs. Aim for 50,000 distinct real files, 2,500 tested camera and mode pairs, 5,000 animations and 500,000 verified frames. Seek at least 100 originals per available format and 1,000 for popular formats. Preserve privately supplied files outside public repositories and packages.

Relative to 1.7.0, target 15–25% higher photo throughput, 20–35% higher thumbnail throughput, 20–30% higher animation and RAW throughput, 20–30% lower peak memory and 5–10% smaller executables. These are cycle objectives. Publish actual results, including slowdowns and test gaps.

## Platform and release rules

* AMD64 builds use checked SSE4.1, AVX2, FMA, BMI2, AVX-512 and VNNI paths according to the operation and processor. Measure Intel and AMD separately where hardware permits.
* Windows ARM64 work includes NEON and dot product, memory traffic, heterogeneous scheduling and physical Snapdragon measurements when available.
* Apple silicon work includes M-series scheduling, Quick Look, the first visible image, frame publication and energy. Separate virtual runners from physical Macs and physical panel measurements.
* Compare the preceding release on each host with alternating launch order. Preserve CPV-2 as default, CPV-3 as optional and both suites' workloads, instructions reporting, GPix/s units and scoring. Measure real files as well as generated inputs. Report cold and warm latency, median, p95, process memory and frame deadlines.
* Test 96, 128, 256, 512 and 1,024 px thumbnails. Compare pixels, colour, full resolution, transparency, order, timing, disposal and loops. Run native regression, compatibility replays, independent source builds and install, upgrade and removal checks before every stable release.
* Keep development and evidence in the stage branch and `archive`. Tag the clean production tree on `main`. Publish only the three architecture-labelled installers and three matching C++ source kits.
