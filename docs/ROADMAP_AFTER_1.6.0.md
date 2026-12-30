# Classic Photo Viewer UI · Plan after 1.6.0

Use one version and one development branch per stage, starting with `stage66-1.6.1` from `archive`. Every stage covers Windows x64 (AMD64), Windows ARM64 and macOS on Apple silicon (arm64). Compare with the previous stable build and keep [1.6.0](STAGE_65.md) as the cycle baseline. The items below are objectives. Record only measured support in the product description.

## Release sequence

| Stage | Version | Work and acceptance evidence |
| --- | --- | --- |
| 66 | 1.6.1 | Recheck the [2,653 raster files](stage58-outcomes.tsv), especially the 59 TIFF, 16 JPEG and one BMP rejection. Recover usable pixels and make JPEG thumbnails consistent when optional EXIF is malformed. Verify PNG, BMP, GIF, APNG and WebP, partial recovery and all five thumbnail sizes. Improve macOS 26 animation and thumbnail latency without changing pixels or timing. |
| 67 | 1.6.2 | HEIC, HEIF, AVIF, AV1 and JPEG XL. Extend layer, reference, alpha, grid, progressive and large-image support. Start native AVCI and AVCS image work. Test frame order and full-resolution zoom separately from flat output. |
| 68 | 1.6.3 | Camera modes and sensor data. Extend Canon CR3 and C-RAW, Nikon HE and HE*, Sony lossless and multi-exposure ARQ, Fujifilm X-Trans and GFX, Panasonic and Leica, medium format, Sigma, ProRAW and Expert RAW. Check original sensor samples independently of embedded previews. |
| 69 | 1.6.4 | RAW demosaicing, matrices, ICC and CMYK, P3, Rec. 2020, HDR and Ultra HDR gain maps, JPEG XT, JPEG XR, JPEG 2000 and HTJ2K rounding, OpenEXR and ACES. Validate against colour targets and physical HDR and EDR displays where available. |
| 70 | 1.6.5 | SVG and SVGZ masks, filters, local CSS and SMIL, Lottie, dotLottie, TGS, SVGA, FLIF, MNG objects and deltas, 12-bit JNG and predicted BPG. Assess Rive artboards and animation from verifiable specifications. Keep scripts and remote resources disabled. |
| 71 | 1.6.6 | Render layers in PSD, PSB, Affinity, CorelDRAW, Sketch, Pixelmator, Clip Studio, SAI, Krita and Procreate. Compare with the [saved representations disabled](stage62-artwork.csv). Distinguish a rendered stack, a saved composite and a smaller preview. |
| 72 | 1.6.7 | PDF, DjVu, PostScript, EPS, XPS, DXF, EMF and WMF. Improve Cyrillic fonts, transparency, shared resources and visible-region redraw. Keep the previous surface visible during zoom. Page Up and Page Down turn pages. Arrows and transport buttons change files. |
| 73 | 1.6.8 | DICOM, FITS, XISF, JPEG-LS, microscopy, geospatial imagery and textures, including Basis, KTX2 and ASTC. Separate medical objects without image pixels from pixel decoding failures. Test every available plane and thumbnail. |
| 74 | 1.6.9 | Investigate JPEG AI, ECW, MrSID, SAI 1 and legacy formats including genuine Casio BAY, Phase One CAP, OBM, PTX, PXN and Rawzor RWZ. Check original files, independently usable specifications and distribution rights. Require verified native output before registration. |
| 75 | 1.7.0 | Measure the entire cycle against 1.6.0. Tune SIMD dispatch, work scheduling, memory and executable size. Rebuild all three kits, check installation, upgrades and removal, and qualify the release. Sign and notarise when identities are available. |

## Implementation and measurement

Use only original native C++23 in the product, decoders, thumbnail providers and benchmarks. Preserve the scalar reference, the default CPV-2 and the optional CPV-3 inputs, scoring and units. General video playback and archive browsing remain outside this plan.

* Windows x64 uses checked SSE4.1, AVX2, FMA, BMI2, AVX-512 and VNNI paths. Profile Intel and AMD separately where hardware permits.
* Windows ARM64 uses NEON and available extensions including dot product. Measure core scheduling, memory traffic and energy on Snapdragon when available.
* Apple silicon work covers core balance, Quick Look, first display, copying, frame preparation and visible lateness on macOS 15 and 26. Distinguish hosted devices from physical Macs.

Target 20–30% higher opening throughput, 25–40% higher thumbnail throughput, 20–35% higher animation throughput, 20% lower peak memory and 5–10% smaller executables over the cycle. Aim for 265–275 verified extensions, 2,500 tested camera/mode combinations and 100,000 distinct real files. The 99.99% full-display target requires a fresh blind set of independently validated mainstream images. Keep partial images, damaged inputs, base layers, posters and previews separate.

## Delivery

Seek at least 100 originals per available format and 1,000 per popular format. Keep verified digests and lengths, separate synthetic controls and record missing inputs. Compare 96, 128, 256, 512 and 1,024 px thumbnails, image pixels and colour, complete animation loops, frame order, delay and disposal. Compare cold and warm measurements on the same machine in alternating order. Include slowdowns and tail latency.

Each release needs the native regression suite, retained file comparisons, installation checks and independently built source packages. Keep development evidence and the branch in addition to the production tree on `main`. Tag the production commit. Publish only the three architecture-labelled installers and three matching C++ source packages.
