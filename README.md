# Classic Photo Viewer UI — development

[Development plan after 0.5.0](docs/ROADMAP_AFTER_0.5.0.md) · [Roadmap from 0.3.6 through 0.5.0](docs/ROADMAP_AFTER_0.3.5.md)
[Platform phases for 0.7.7](docs/PORTS_0.7.7.md)

## 0.7.7 Stable — 2026-12-23

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.7.7) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/bd74e52c1aa0d4562ffd8a5a9aa43052b7863264683c3f904056ced4b66a6ee3)

**F9** opens Classic Photo Benchmark. Choose **Run benchmark** to generate, encode and check CPV-2 inputs in memory. Everything runs offline. Compare normal viewing, single-thread latency and concurrent batch throughput separately. The verified overall score appears in bold.

[Benchmark, viewer latency and regression](docs/P5_33_AUTONOMOUS_BENCHMARK.md) · [Roadmap](docs/ROADMAP_AFTER_0.5.0.md)

## 0.7.4 Stable — 2026-12-23

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.7.4) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/0c9b204277c19219b2fff9549471d00194c4800cbfc6a585b106389431c8a50d)

The original benchmark used an archived [CPV-1 pack](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/fe3d1b1086f07593ff58ec1febaeaeaa1e5ce5e9df45e0c8a3c076202befa3d9/benchmarks/CPV-1.cpvbench). Starting with 0.7.7 the viewer generates the full suite in memory.

[Benchmark, measurements and regression](docs/P5_32_NATIVE_BENCHMARK.md) · [Roadmap](docs/ROADMAP_AFTER_0.5.0.md)

## 0.7.1 Stable — 2026-12-23

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.7.1) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/9bf1b7b37281920ef97c07b464c26cd34e49f0739b614aa2a9e2edd6239dc966)

Open more large JPEGs at full resolution, use less thumbnail memory for common BMP and PNG files, and reuse work during navigation and scan zoom. Actual gains depend on the input. The performance report includes slower cases, peak memory and known limits.

[Tests, timings and limits](docs/P5_31_NATIVE_PERFORMANCE.md) · [Roadmap](docs/ROADMAP_AFTER_0.5.0.md)

## 0.6.8 Stable — 2026-12-23

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.6.8) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/6b1d33301ab100c6b900b7fc7c99f0b81450fcff21e9d1a91232d129b22c9828)

View SIXEL, Softimage PIC, Wavefront RLA and more scientific images. Browse 3D ASTC slices and texture levels. Targa detection includes VDA, ICB and VST. Rawzor remains unsupported. Medical previews are for visual inspection only.

[Tests, timings and limits](docs/P5_30_NATIVE_SPECIALIST.md) · [Roadmap](docs/ROADMAP_AFTER_0.5.0.md)

## 0.6.5 Stable — 2026-12-22

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.6.5) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/de544e494df4bf6e8b8bacaeb13a38ecea9968f3a81a1e1ec19b3ac63afa7f66)

Read more PDF fonts and embedded scans, navigate multipart XPS and bundled DjVu books, and reuse recently visited pages and zoom tiles. Page Up and Page Down turn pages. Previous, Next and arrow keys change files.

[Tests, timings and limits](docs/P5_29_NATIVE_BOOKS.md) · [Roadmap](docs/ROADMAP_AFTER_0.5.0.md)

## 0.6.2 Stable — 2026-12-22

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.6.2) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/27c50ab2d127cf74a0c9672b8757b62f53e0f99e25cb00ebe9ee9599fccb4fac)

Display high-precision PNG and supported phone gain maps. Open Corel PHOTO-PAINT CPT9 composites and CorelDRAW previews, with native Explorer thumbnails. Expand layer blending, EXR color, Cineon, DPX, JPEG XT transparency, XS and HTJ2K profiles.

[Tests, timings and limits](docs/P5_28_NATIVE_HDR.md) · [Roadmap](docs/ROADMAP_AFTER_0.5.0.md)

## 0.5.9 Stable — 2026-12-22

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.5.9) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/aff4c2c45c7f362c3e9f55849537613c7c6e8ad112e81d101f9475ee2d811926)

Open TinyVG, Autodesk FLI/FLC and Amiga IFF ANIM. Zoom into WMF, EMF and TinyVG using background redraw. SVG and sticker rendering, MNG timing and ANI frame reuse have also changed. Setup lists 198 extensions and preserves existing choices on upgrade.

[Tests, timings and limitations](docs/P5_27_NATIVE_VECTOR.md) · [Roadmap](docs/ROADMAP_AFTER_0.5.0.md)

## 0.5.6 Stable — 2026-12-22

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.5.6) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/52dfdc5137d05397a3cfad1f1a873d00d8f6db540da384beb26456257f65d35b)

Open more Canon, Sony, Fujifilm, Olympus, Panasonic, Hasselblad, Leaf and Phase One files. View supported Insta360 X3 panoramas at full resolution. Explorer can use a matching camera preview or create a reduced image directly from supported packed pixels. Setup adds JPS, PNS, INSP and THM while preserving existing selections.

[Tests, timings and limitations](docs/P5_26_NATIVE_CAMERA.md) · [Roadmap](docs/ROADMAP_AFTER_0.5.0.md)

## 0.5.3 Stable — 2026-12-22

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.5.3) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/6a6c4de85e7d5beb12c21844fa6f317e85fc94b6184407820c6b339bcc6cbf03)

Use **Page Up** and **Page Down** for pages in books and scans. The toolbar arrows and **Left** and **Right** switch supported files in the folder, even from an unreadable page. Open additional Internet images, create more Explorer thumbnails and play more AVIF and HEIF sequences. Large baseline JPEGs beyond the full memory limit may show a labeled overview.

[Tests, timings and limitations](docs/P5_25_NATIVE_INTERNET.md) · [Roadmap](docs/ROADMAP_AFTER_0.5.0.md)

## 0.5.0 Stable — 2026-12-22

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.5.0) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/3eef08cfffc0ae2b3bec4f8e6ab3ddd483d6f16f6c7fcb80db3d941f6058bc74)

Read more embedded fonts, text masks and scans in PDF files. Keep the visible region during zoom and render group opacity in SVG. The diagnostic tool distinguishes indexing failures from drawing failures.

[Tests, performance and limitations](docs/P5_24_NATIVE_COVERAGE.md) · [Roadmap](docs/ROADMAP_AFTER_0.3.5.md)

## 0.4.7 Stable — 2026-12-22

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.4.7) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/cfd169dc79b3ac7060f0927524ed724cce0963ff95db1bbef224a86c73bdd16e)

Browse sampled brushes, texture surfaces and mip levels. Use Ctrl+1 through Ctrl+4 for individual texture channels and Ctrl+0 to restore color. Open more legacy bitmaps, bilevel scans and scientific image planes.

[Tests, performance and limitations](docs/P5_23_NATIVE_SPECIALIST.md) · [Roadmap](docs/ROADMAP_AFTER_0.3.5.md)

## 0.4.4 Stable — 2026-12-21

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.4.4) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/4c099e460d0dfce4a5db73876adcb9414f1187849a973a38456d0865facbb491)

Open more PDF pages and keep navigating after a page error. Read selected HTJ2K streams, render supported JPEG gain maps in the HDR window and apply additional layer masks and ICC profiles. Stream JPEG-LS and JPEG XS thumbnails.

[Tests, performance and limitations](docs/P5_22_NATIVE_GRAPHICS.md) · [Roadmap](docs/ROADMAP_AFTER_0.3.5.md)

## 0.4.1 Stable — 2026-12-21

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.4.1) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/e2bb0767118724148455baef22927a225e4365887c1c3146b75780c9dee07cac)

Develop additional camera sensors including selected GoPro GPR and Minolta MDC files. Combine four in-file Pentax Pixel Shift exposures, read more Galaxy DNGs, and use the arrow keys and toolbar to turn pages in books.

[Tests, performance and limitations](docs/P5_21_NATIVE_CAMERA.md) · [Roadmap](docs/ROADMAP_AFTER_0.3.5.md)

## 0.3.8 Stable — 2026-12-21

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.3.8) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/6b814be9458d85b8ac766015a67a0ae9b14b386e5b8e380370914f45ec0a4397)

Manual navigation reads ahead on local disks. Open more HEIF and BMP variants, recover more damaged APNG frames and reduce memory use for streaming WebP and AVIF. Multilayer HEIC can show a labeled base image.

[Tests, performance and limitations](docs/P5_20_NATIVE_INTERNET.md) · [Roadmap](docs/ROADMAP_AFTER_0.3.5.md)

## 0.3.5 Stable — 2026-12-21

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.3.5) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/7e7b0f18290446377c67e5b60f04a1f4918a404ea2271d84c8cb85af707ab287)

Open more RAW sensor images and Photoshop composites. Render additional Krita groups, OpenRaster backgrounds, compressed FITS tiles, high-depth IFF images and DDS opacity maps. Scientific and medical files are for visual inspection only.

[Tests, performance and limitations](docs/P5_19_NATIVE_SPECIALIST.md) · [Three-stage plan](docs/ROADMAP_AFTER_0.2.6.md)

## 0.3.2 Stable — 2026-12-21

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.3.2) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/df9e8972689d87c81117b88400ead7304603374d916cd8eb20fa397b103097f1)

Open more phone photos and damaged APNG sequences, preview UTF-8 FB2 books, and render more embedded PDF fonts and illustrations. This release also improves JPEG 2000 samples, JPEG XR and JP2 color profiles and JPEG XL transfer conversion.

[Tests, performance and limitations](docs/P5_18_NATIVE_PHOTO.md) · [Three-stage plan](docs/ROADMAP_AFTER_0.2.6.md)

## 0.2.9 Stable — 2026-12-21

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.2.9) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/c9665f888373091e7bfabc89491edfdc849d448b07165d94c6db511993650dfb)

Use the wheel to zoom supported PDF, XPS, SVG and vector previews. The viewer keeps an overview visible and refines the visible region in the background. Large DjVu scans retain native detail and TIFF pyramids load regions off the UI thread. Documents remain previews with limited fonts, effects and compression support.

[Tests, performance and limitations](docs/P5_17_NATIVE_ZOOM.md) · [Three-stage plan](docs/ROADMAP_AFTER_0.2.6.md)

## 0.2.6 Stable — 2026-12-20

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.2.6) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/fb1e70df1e2bd10133d24f145810655c70ba080760e09a07818ceb551f183a5c)

Use PgUp and PgDn to inspect planes in supported DICOM, NIfTI, Analyze, NRRD, MRC, FITS and CZI images. Selected PDS3 rasters and scientific TIFF variants are supported. Seekable raw volumes can supply a thumbnail without reading later slices. Visual inspection only. Unsuitable for diagnosis or measurements.
[Tests, performance and limitations](docs/P5_16_NATIVE_SCIENTIFIC.md) · [Development roadmap](docs/ROADMAP_0.1.5-0.3.0.md)

## 0.2.5 Stable — 2026-12-20

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.2.5) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/f971c7113b1e36ea9a7a2f212b39cf43397bc3ac8c8f2da292424ba560d7df4b)

Use PgUp and PgDn to turn pages in supported PDF, DjVu, EPS, PS, AI, XPS and OXPS previews, CBZ and CBR comics. Explorer reads the cover of a supported archive without decoding later pages. The document renderer is partial. Text, colors and complex artwork may differ.
[Tests, performance and limitations](docs/P5_15_NATIVE_DOCUMENTS.md) · [Development roadmap](docs/ROADMAP_0.1.5-0.3.0.md)

## 0.2.4 Stable — 2026-12-20

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.2.4) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/4ba4a83488308315a463f4d065ba0aaca444bc2cc6a9966222e2787be43c7bd7)

Open selected BPG, FLIF, JPEG-LS, JPEG XS, JPX, JPM and MJ2 images, as well as QuickDraw, IFF bitmaps, Photo CD, FlashPix, MacPaint, WBMP and Nokia OTA files.
Explorer can read smaller Photo CD levels directly. FLIF support is experimental. JPEG AI is deferred.
[Tests, performance and limitations](docs/P5_14_NATIVE_LEGACY.md) · [Development roadmap](docs/ROADMAP_0.1.5-0.3.0.md)

## 0.2.3 Stable — 2026-12-20

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.2.3) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/dd233b78e68988ec2ed8df68ad5e7f0d487c4100739960f2081a59ef3dbbf492)

Open GPU and game textures including DDS BC6H, KTX, KTX2, ASTC, PKM, PVR, VTF, BLP, WAL, WAD and Basis.
Explorer can read a smaller stored mip level for faster previews.
[Tests, performance and limitations](docs/P5_13_NATIVE_TEXTURES.md) · [Development roadmap](docs/ROADMAP_0.1.5-0.3.0.md)

## 0.2.2 Stable — 2026-12-20

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.2.2) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/fb10cffcc756ece80f1477575f5ca1a434e7946a44536e9c1b71a6d485231813)

OpenEXR layers, multipart and deep images, ACES colour conversion, HDR presentation and faster film thumbnails.
For EXR and Radiance, select **View > HDR and layers**. The default display remains SDR.
[Tests, performance and limitations](docs/P5_12_NATIVE_HDR.md) · [Development roadmap](docs/ROADMAP_0.1.5-0.3.0.md)

## 0.2.1 Stable — 2026-12-20

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.2.1) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/d3bf74126a5b468071174f2cbad9bb656477f3c9b0fc2a132f77311d59daf077)

Native layered images and timed Aseprite playback. Faster Photoshop display and Explorer thumbnails.
CLIP and Affinity Photo require an embedded preview. The viewer marks document previews.
[Tests, performance and limitations](docs/P5_11_NATIVE_LAYERS.md) · [Development roadmap](docs/ROADMAP_0.1.5-0.3.0.md)

## 0.2.0 Stable — 2026-12-20

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.2.0) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/56596bc5c12b4ce3c6e99d87be0e47b57ee445d9bc25aec14706abaeec4ccfa2)

Camera RAW support expands to selected IIQ, FFF, MOS, DCR, KDC, ORI and Panasonic or Leica RAW layouts.
Native C++23 sensor development, extended DNG processing, X-Trans rendering and seekable thumbnails.
[Tests, performance and limitations](docs/P5_10_NATIVE_RAW.md) · [Development roadmap](docs/ROADMAP_0.1.5-0.3.0.md)

## 0.1.9 Stable — 2026-12-20

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.9) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/a303d45a4e569330056721a5d48bf38efea203c951c528afdfb5eeeea667596f)

Native SVG/SVGZ improvements, WMF, EMF/EMF+, ANI, MNG, JNG, Lottie, dotLottie and TGS subsets.
The viewer and Explorer share native C++23 rendering and image decoders.
[Tests, performance and limitations](docs/P5_9_NATIVE_VECTOR.md) · [Development roadmap](docs/ROADMAP_0.1.5-0.3.0.md)

## 0.1.8 Stable — 2026-12-19

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.8) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/9951bc3ba143d8deba4273532ba945195c108dd9424b610883c61ad5c5dfc6c6)

TIFF and BigTIFF page navigation, pyramid previews and zoom on large scans.
More sample types, compression variants and native Explorer thumbnails.
[Tests, performance and limitations](docs/P5_8_NATIVE_TIFF.md) · [Development roadmap](docs/ROADMAP_0.1.5-0.3.0.md)

## 0.1.7 Stable — 2026-12-19

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.7) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/a40e78159749ea114203d0da0a94798b9188b63b7eaa6313057c8ea02528dcc9)

JPEG XL profiles, animation, progressive resolution and faster decoding.
JPEG XR ink conversion, quantization, transparency and sparse transforms.
[Tests, performance and limitations](docs/P5_7_NATIVE_JXL_JXR.md) · [Development roadmap](docs/ROADMAP_0.1.5-0.3.0.md)

## 0.1.6 Stable — 2026-12-19

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.6) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/c400310de79b823f846c746a224734f58fc74fc0cc7dbfb5393679d1aee633e0)

HEIC and HEIF camera photos, 8–12 bit intra decoding, PQ and HLG on SDR displays,
selected HEVC image sequences and faster linked Explorer thumbnails.
[Tests, performance and limitations](docs/P5_6_NATIVE_HEIF.md) · [Development roadmap](docs/ROADMAP_0.1.5-0.3.0.md)

## 0.1.5 Stable — 2026-12-19

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.5) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/16c48a75850707e36eea8464743852b9e9d520edb198a68bac5592bd684bb925)

Native 12-bit and arithmetic JPEG, faster APNG thumbnails, large DNG thumbnail support,
additional AVIF and bitmap variants, damaged animation recovery and
five new file associations.
[Tests, performance and limitations](docs/P5_5_INTERNET_IMAGES.md) · [Development roadmap](docs/ROADMAP_0.1.5-0.3.0.md)

## 0.1.4 Stable — 2026-12-19

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.4) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/4074c6042618632092a03e86c266ecab9973ac92078ba46bc87b5452a42457a7)

JPEG header compatibility for viewing and Explorer thumbnails, AV1 timing
and temporal layers, linear JPEG XR, SVG masks and filters, and faster
Sony SRF and Sigma X3F thumbnails.
[Coverage, benchmarks and limitations](docs/P5_4_NATIVE_FORMATS.md)

## 0.1.3 Stable — 2026-12-19

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.3) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/672e155e00863664dcf55fdf69dc0b551dc2b01463e585a155bf1622566d70d6)

On-demand decoding for long AVIF animations, additional AV1 prediction modes,
16-bit and subsampled JPEG XR, local SVG instances and clipping, and improved
color rendering for Sony SRF and Sigma X3F.
[Coverage, benchmarks and remaining limitations](docs/P5_3_NATIVE_FORMATS.md)

## 0.1.2 Stable — 2026-12-18

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.2) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/2cefc37e75a12d08ddfc37c179cfa35c78db14805a3718a14dd8adb6c0b7b609)

Large animated WebP playback, Sony DSC-F828 SRF, selected Sigma X3F cameras,
faster Quattro thumbnails, SVGZ, limited SVG animation and additional JPEG XR and AVIF support.
[Coverage, benchmarks and remaining limitations](docs/P5_2_NATIVE_FORMATS.md)

## 0.1.1 Stable — 2026-12-18

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.1) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/568ae33f72cfa499228f26d563cde97250624c36d69c289e9119cb642447abd2)

Native AMD64 pixel and JPEG acceleration, inter-frame AVIF playback,
layered AVIF, selected additional camera RAW files, static SVG, FITS, XBM,
XPM and limited JPEG XR support.
[Coverage, open issues and benchmarks](docs/P5_1_NATIVE_FORMATS.md) ·
[Viewer comparison](docs/FORMATS_0.1.1.csv)

## 0.1.0 Stable — 2026-12-18

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.0) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/3339cf9c3ad3fb11e53a39b2206b591c94a592a00abd5cb33d969847488939d2)

Native performance and memory improvements, JPEG 2000 support,
progressive JPEG and improved PNG and GIF recovery.
[Supported variants, limitations and verification](docs/P5_OPTIMIZATION.md)

## 0.0.9.1 Stable — 2026-12-18

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.9.1) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/5e9a67014e5d474ec559cea0034dc463859a3cc41379a52197fc8621b3b62f94)

JPEG restart padding, damaged progressive scans, partial Explorer thumbnails
and manual navigation through recoverable pictures.
[Supported variants, limitations and verification](docs/P4_3_1_JPEG_RECOVERY.md)

## 0.0.9 Stable — 2026-12-18

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.9) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/2af54595d102abfa8d3148a14d4d6960bc572b090a677f9324a5d54d122111e9)

Native PSD, PSB, OpenEXR, Radiance HDR, Targa, DPX and Cineon viewing
and thumbnails. Large static PNG diagrams are decoded row by row.
HEICs with paired Apple and ISO gain map references open in SDR.
[Supported variants, limitations and verification](docs/P4_3_PROFESSIONAL.md)

## 0.0.8.2 Stable — 2026-12-18

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.8.2) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1a705c28ca3494588079d1b013d3dc02aca42b03888594993269de2e43edc1b7)

Native RAW development replaces the previous JPEG preview for 28 camera
files. Explorer now reads the reduced CRX track in three additional cases.
The viewer can display readable portions of damaged GIF, lossless WebP and
static PNG files. [Results and limitations](docs/P4_2_2_NATIVE_RAW.md)

## 0.0.8.1 Stable — 2026-12-18

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.8.1) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/9cffd63024367335b22f75a72d91baba7e139c5557669200deb52dbce52f5906)

Full-resolution Nikon D3 and Canon EOS 5DS / 5DS R support, faster Nikon
thumbnails, bounded preview reads for large RAW files and fixes for
JPEG, DNG, BMP, GIF, WebP, HEIC and AVIF. If development fails, the
viewer can display a camera JPEG and identifies it in the window title.
[Results, known limits and reproduction steps](docs/P4_2_1_COMPATIBILITY.md)

## 0.0.8 Stable — 2026-12-17

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.8) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/b04cea1eefbe4e9cbb7532eb737557403521e3e147fe5a7dd7b1bb82631d0d96)

Native CR2, CR3, NEF, NRW, ARW, RAF, ORF, RW2, PEF and SRW support now
covers 334 profiles. The viewer develops the sensor image. The Explorer
provider can use an embedded preview. All 1,000 public originals passed
the sensor, display and Properties checks. One 64 MiB shell limit rejection
was expected. [Test results and camera list](docs/P4_2_CAMERA_RAW.md)

## 0.0.7.4 Stable — 2026-12-17

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.7.4) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/0f478285bab89d3e5a6eb5116e3ca08cc487ca652de3268c2811b0552120bccf)

The Previous and Next buttons, arrow keys and Shift + wheel cycle through
the folder in both directions. Properties scrolls in fixed rows. Setup
migrates older installation records and installs a compact uninstaller.
Opening an interrupted JPEG directly can show a labeled partial preview.
[Verification record](docs/P4_1_9_UNINSTALL_SCROLL.md)

## 0.0.7.3 Stable — 2026-12-17

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.7.3) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/063c6744697f543a6de47573b74fbfac414fbeed059bd04efa01a7724809ffe5)

HEIC viewing and thumbnails reuse HEVC scan orders and share work across
independent tiles. The native JPEG decoder now accepts empty Huffman
table segments before progressive DC refinement. A maximized viewer
repaints the toolbar before the first slow image read.
[Measurements and checks](docs/P4_1_8_HEIC_JPEG.md) cover all three changes.

## 0.0.7.2 Stable — 2026-12-17

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.7.2) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/b228e9570fccd03c9249303af35839e7caf29359efcbfc5be60412f48338c528) · [Full checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50006109745) · [Windows upgrade](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50006109851) · [Audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50023212578) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50026016797)

The viewer and Explorer thumbnails now open supported iPhone HEIC images
whose Apple HDR gain maps use a separate grid of monochrome HEVC tiles.
Image properties use the same validation. The viewer displays the SDR base.
All eight original files and 24 thumbnails passed local checks.
[Verification and limits](docs/P4_1_7_HEIC_GAIN_GRID.md) cover the compatibility fix.
P4.2 camera RAW remains next.

## 0.0.7.1 Stable — 2026-12-17

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.7.1) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/94e52c8cb4aca09a75bf3a881bc7a90aae8402775200d1387555eb6091e4c6e5) · [Full checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49989448279) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50001875237)

This compatibility update opens more iPhone HEIC images and thumbnails.
It displays the SDR base of supported Apple gain-map photographs,
converts supported Display P3 profiles to sRGB and decodes HEVC wavefront
rows with default or explicit scaling lists. [Verification and limits](docs/P4_1_1_HEIC.md)
cover the native decoding and installer changes. P4.2 remains next.

## 0.0.7 Stable — 2026-12-17

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.7) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/7171f92059e5a08780ec14289a8cc4990eaf1434c2eb94f78ea84ce00cb775b6) · [Full checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49975579510) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49986007688)

P4.1 adds Digital Negative (.dng) to the viewer and optional Explorer
thumbnail provider. The viewer opens Bayer and linear sensor data from
supported DNGs. Setup retains existing associations during updates. Select
.dng in File associations to add it. The [profile limits and checks](docs/P4_1_DNG.md)
cover compression, color and display accuracy. P4.2 will extend the RAW
pipeline to individual camera formats.

## 0.0.6 Stable — 2026-12-17

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.6) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/9ee844a4caf9aace3cb3d236475511a3abc036a6c349d4572ca3210cb5ba0fc7) · [Full checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49959022208) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49969101772)

P3.4 adds native JPEG XL decoding to the portable viewer and optional
thumbnail provider. Setup lists 16 extensions. Upgrades retain the selected
formats. Use Setup to add .jxl if it was absent from your previous choices.

[Scope and test results](docs/P3_4_JPEG_XL.md) include Modular, VarDCT, alpha,
orientation, full-canvas animation and SDR presentation. Embedded ICC,
cropped or blended animations and separate progressive LF frames remain
outside this release. P4.1 followed in 0.0.7.

## 0.0.5.4 Stable — 2026-12-16

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.5.4) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/33d240aca3377e65bb3f400b546ed11f48fe5deda46744084a4b25cdc4e972c4) · [Full checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49857626834) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49874117062)

P9 is complete. The viewer and Setup carry 50 sizes of landscape icon 3.
Build tools render the toolbar and dialog symbols for 21 DPI profiles from
C++ artwork. Only the finished resources ship in the viewer. Windows uses
the requested window icons and the viewer reuses prepared button states.
Opening an unsupported or damaged image displays two sentences inside the
photo area. Setup remains available for repair and removal.

[Windows checks and measurements](docs/P9_VECTOR_UI.md) cover simulated scale
changes and window captures. Physical mixed-monitor tests on Windows 10 and
11 remain unverified. P3.4 added native JPEG XL in 0.0.6.

## 0.0.5.3 Stable — 2026-12-16

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.5.3) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/cf36f5484b46c465601ccc0d5700c45ec8ee34e2fd27e3daaef82d10a76ef22f) · [Full checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49814543135) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49831796994)

P8 is complete. Update, About and both Setup pages share the approved
layout. The viewer adapts to per-monitor scaling and filters enlarged
toolbar artwork. The native JPEG path also corrects color reconstruction
in very narrow 4:2:0 images.

## 0.0.5.2 Stable — 2026-12-16

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.5.2) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/c691da04f1f27e3a930d0a6c0b276fb14d7b81538f58ba40fc52f07963bc348b) · [Full checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49763252515) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49778339114)

P7 is complete. The release tag preserves the verified set of
303 production files. Setup requires administrator approval, installs for all
users and offers a folder choice followed by one scrollable list of 15 file
extensions. Windows Settings handles each user's final choice. Explorer
thumbnails are optional. The standalone viewer remains one executable.
**No updates available.** appears under **Check for updates**.

## Current release roadmap (owner-approved 2026-12-15)

0.0.5 Stable (AVIF) → 0.0.5.1 Stable (native installer, P6) → 0.0.5.2 Stable (all-users setup and native Windows thumbnails, P7) → 0.0.5.3 Stable (P8) → 0.0.5.4 (P9) → 0.0.6 (JPEG XL, P3.4) → 0.0.7 (DNG/RAW, P4.1) → 0.0.8 (Camera RAW, P4.2) → 0.0.9 (professional formats, P4.3) → 0.1.0 (global optimization, P5).

The former 0.1.1 and 0.1.2 milestones have moved forward. Portable viewer remains a single EXE. The installer and optional independent thumbnail DLL share the native core and qualified format registry. Older development-log entries below are historical; [PROJECT_PLAN.md](docs/PROJECT_PLAN.md) is authoritative.


Historical AVIF release: [0.0.5](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.5), published 2026-12-16. **P3.3 is closed for the qualified native still-AVIF scope.** The portable viewer includes AVIF opening, flat grids, straight alpha, supported integral crop/rotation/mirroring, Properties, on-demand Checksums and strict read-only GUI integration. Exact support and exclusions are in the unchanged [release scope](docs/RELEASE_0.0.5_README.md).

Qualification joins the successful Linux job and successful Windows prefix from [original FULL run 49601673456](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49601673456) with [successful Windows continuation 49632224344](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49632224344). The original run remains failed: its PowerShell timing validator rejected Decimal JSON values before the large AVIF benchmark ran. The explicit continuation corrected that validator, retained the original production source and EXE, repeated all 136 native tests and completed every remaining Windows gate. See [current status](docs/STATUS.md) for exact evidence and [publication run 49635630072](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49635630072).

P6 shipped the optional native installer and Windows registration. The viewer remains an independent single EXE with self-contained C++ graphics and no runtime codec dependency. Use focused checks for isolated work; run full regression at completed major stages, shared integration boundaries and RC/release qualification. See the [project plan](docs/PROJECT_PLAN.md) and [current state](docs/CURRENT_STATE.md).

## Requirements
- C++23, Windows x64, single statically linked executable, native Win32 UI.
- Target Windows 7 SP1, 10, 11; Windows Server 2008 R2 SP1, 2012, 2012 R2, 2016, 2019, 2022 with GUI.
- Own C++ image decoders compiled into the executable. No WIC, GDI+ decoding, system codec packs, third-party codec libraries, Qt, .NET, Python or external runtime. GDI is permitted for pixel display.
- Only explicit update checks and downloads use the network. No telemetry. No JPEGsnoop integration or recovery features.
- Classic layout, keyboard navigation, zoom, fit, rotation, slideshow, file opening and folder navigation; Windows 10 classic Photo Viewer visual reference, original graphics preserved losslessly.
- Top menu contains **File**, **View**, **Update** and **About** (user-approved); Open remains under File. No Print, E-mail, Burn or Delete commands or controls. All tooltips must be English only, independently of system language. The bottom toolbar has seven read-only controls: Zoom, Actual size/Fit, Previous, Slide show, Next, Rotate left, Rotate right.
- The 0.0.5.1 viewer is an independent portable EXE. P6 / 0.0.5.1 adds an optional native installer and documented Windows registration/default-app selection. Preserve user choices and the original viewer. Installation/configuration writes remain separate from strict read-only source image access.
- Original graphics: preserve source icon frames, alpha and image bytes; generate C++ byte arrays and standard PE icon resources from local captures. No historical Windows reference module at application runtime. Compare lossless sizes and verify exact decoded pixels before adopting a native compression scheme.
- Strict read-only invariant: source image handles are opened with read access only; no source image writes, replacement, deletion, rename, EXIF orientation updates, sidecars, save/export or automatic persistence of transformations. Rotate, mirror, zoom, ICC and HDR transforms operate only on memory/display state. Reopening restores original orientation. No delete or save controls.
- Read-only acceptance: verify before/after SHA-256, file size, last-write timestamp, embedded metadata and folder contents across viewing, rotation, zoom, navigation, slideshow and exit; test read-only/ACL-denied-write sources. OS-managed last-access timestamps may change independently of the app. Installation/configuration writes are separate from source image access.
- Baseline NT 6.1, SSE2, optional runtime-dispatched SIMD. VS 2022 toolset pinned and static CRT; actual legacy OS launch and imports must be qualified before claiming compatibility.
- All decoders require bounded arithmetic, allocation limits, malformed-input tests, fuzzing and reference-image comparisons. No unsupported format registered as working.

## Roadmap
| Stage | Deliverable |
|---|---|
| P0 | Requirements, build and baseline |
| P1 | Native classic UI, BMP/DIB, tests |
| P2 | Native JPEG, PNG/DEFLATE, GIF, TIFF |
| P3.1–P3.3 | Native WebP, HEIF/HEIC and qualified still AVIF — released through 0.0.5 |
| P6 | Released 0.0.5.1 native installer, registration, repair/upgrade/uninstall |
| P7 | 0.0.5.2 [all-users setup and file associations](docs/P6_P7_IMPLEMENTATION.md#two-page-setup-for-all-users) and native Windows Thumbnail Provider |
| P8 | 0.0.5.3 [UI and scaling](docs/P8_UI.md) |
| P9 | 0.0.5.4 [vector graphics and DPI](docs/P9_VECTOR_UI.md) |
| P3.4 | 0.0.6 native JPEG XL |
| P4.1–P4.3 | 0.0.7 DNG/RAW, 0.0.8 Camera RAW, 0.0.9 professional formats |
| P5 | 0.1.0 whole-project optimization and stabilization |

### Historical P1 checkpoint

The following checkpoint is retained as a historical record. The current release and next milestone are stated above.

Status: P1.2 automatic UI qualification passed (run 48286440692). P1 automatic UI and strict read-only qualification PASS (run 48290102171); P2.1a.1 native JPEG SOF0 synthetic PASS (run 48291868241); P2.1b.1 WIC 12/12 PASS; P2.1b.2 JPEG/BMP GUI integration PASS (run 48293809085); first limited milestone release 0.0.1.0 publication requested; next P2.1c.1; no stable release or verified legacy OS compatibility yet.


## Project documentation / Документация проекта

- [Current status / Текущее состояние](docs/STATUS.md)
- [Project plan / План проекта](docs/PROJECT_PLAN.md)
- [Development stages / Этапы разработки](docs/DEVELOPMENT_STAGES.md)
- [Architecture / Архитектура](docs/ARCHITECTURE.md)
- [CI and testing / Тестирование](docs/TESTING.md)
- [Decoder research / Аудит JPEGSnoop](docs/DECODER_REUSE_AUDIT.md)
- [Development history / История](docs/HISTORY.md)
- [New chat handoff / Продолжение в новом чате](docs/HANDOFF.md)

## Historical development log

Entries below describe the branch, versions and decisions at their original checkpoints. They do not override the current release and roadmap above.

The current STATUS and roadmap take precedence over older historical proposals. The active development branch is P1_native_ui_bmp. No automatic merge to main or stable release.

Development update: 0.0.1.0 published; P2.1c.1 progressive JPEG core in qualification. Native x64 (AMD64) compiler target enforced; 32-bit and ARM64 targets rejected.

P2.1c.1a progressive core passed Windows/Linux 9/9 (run 48299528024), PE AMD64 verified. P2.1c.1b extended progressive qualification in CI. Published release remains 0.0.1.0 baseline.

P2.1c.1b mandatory progressive qualification PASS (run 48300578446); P2.1c.2a native sequential multiscan SOF0 in CI. x64 only.

P2.1c.2a native multiscan PASS (run 48301777438); P2.1c.2b SOF1 8-bit sample precision with 16-bit DQT and GUI qualification in CI.

P2.1c.2b SOF1 PASS run 48303223082; P2.1c.3a CMYK/YCCK core in qualification.

P2.1c.3a PASS 48305093327; P2.1c.3b independent CMYK/YCCK qualification in CI.

P2.1c.3b PASS; P2.1d.1a optional runtime AVX2 IDCT in qualification, native x64 scalar fallback.

P2.1d.1a AVX2 IDCT PASS; P2.1d.2a AVX2 YCbCr conversion in qualification, scalar fallback preserved.

P2.1d.2a exhaustive AVX2 color PASS; P2.1d.3a final whole-image auto/scalar and independent large WIC qualification in CI.

P2.1 JPEG main qualification PASS; P2.2a.1 native PNG noninterlaced color/depth extension in CI (not yet enabled for user photos).

P2.2a.1 noninterlaced all colors/depths PASS; P2.2a.2 Adam7 static PNG in qualification (user dispatch still pending).

P2.2a.2 Adam7 and static independent PNG qualification PASS. P2.2b.1 user static PNG opening, mixed navigation and alpha painting in CI; APNG pending.

P2.2b.1 static PNG GUI/read-only PASS. P2.2c.1 APNG frame decoder in qualification; playback not enabled.

P2.2c.1 APNG frame decoder PASS. P2.2c.2 APNG canvas composition in qualification; playback not enabled.

P2.2c.2 composition PASS; P2.2c.3a user APNG playback and About (version, matedwq, MIT) in qualification.

P2.2c.3a APNG GUI and About PASS. P2.2d.1 final independent large PNG/APNG and real-timer qualification in CI.

P2.2 PNG/APNG final qualification PASS; P2.3a.1 native GIF LZW/frame decoder in qualification, not yet enabled for user files.

P2.3a.1 GIF core PASS. P2.3a.2 automatic GIF cycle model and canvas qualification in CI; GUI playback next.

P2.3a.2 independent canvas test found opaque-screen disposal mismatch; P2.3a.2b corrects global background and qualifies exact independent canvas hashes. GUI pending.


P2.3a.2b GIF composition qualification PASS (24/24 exact). P2.3b.1 GIF GUI playback, navigation and read-only/ACL qualification in CI.


P2.3b.1a GIF GUI/read-only/ACL PASS; P2.3c.1 final GIF qualification in CI.


P2.3c.1 GIF final qualification PASS. P2.4a.1 native classic TIFF uncompressed core in qualification; not enabled for user files.


P2.4a.1 TIFF baseline PASS; P2.4a.2a extended TIFF color and baseline WIC in qualification. No TIFF GUI yet.


P2.4a.2a extended TIFF color/WIC PASS; P2.4a.2b alpha and planar core in qualification. No TIFF GUI yet.


P2.4a.2b TIFF alpha/planar/libtiff oracle PASS; P2.4b.1 native PackBits in qualification. No TIFF GUI yet.


P2.4b.1 TIFF PackBits PASS; P2.4b.2 native LZW in qualification. No TIFF GUI yet.


P2.4b.2 TIFF LZW PASS; P2.4b.3 native DEFLATE and horizontal Predictor2 in qualification. No TIFF GUI yet.


P2.4b.3 native TIFF DEFLATE/Predictor2 PASS; P2.4c.1 native classic TIFF tiles in qualification. No TIFF GUI yet.


P2.4c.1 classic TIFF Tiles PASS; P2.4d.1 native BigTIFF container in qualification, within256MiB input cap. No TIFF GUI yet.


P2.4d.1 run 48449186950 FAILED at empty-input diagnostic probe; positive BigTIFF513/513 and CTest28/28 both passed. P2.4d.1a corrects probe to exercise decoder on zero bytes; all32 malformed assertions remain mandatory. Full regression CI pending; P2.4e only after PASS. Main unchanged.


P2.4d.1a BigTIFF PASS; P2.4e.1 JPEG Compression7 in qualification. No TIFF GUI yet.


P2.4e.1 TIFF JPEG Compression7 PASS; P2.4e.2 orientation1–8 and conventional CMYK8/16-bit in qualification. No TIFF GUI yet.


P2.4e.2 TIFF orientation and CMYK PASS; P2.4e.3 native CCITT 2/3/4 in qualification. No TIFF GUI yet.


P2.4e.3 native TIFF CCITT PASS; P2.4e.4a JPEG CMYK and planar RGB/CMYK in qualification. No TIFF GUI yet.


P2.4e.4a JPEG CMYK and planar RGB/CMYK PASS; P2.4e.4b FillOrder2 interoperability in qualification. No TIFF GUI yet.


P2.4e.4b FillOrder2 PASS; P2.4e.4c scope review in [TIFF_SCOPE.md](docs/TIFF_SCOPE.md). P2.4f.1 native TIFF/BigTIFF GUI dispatch and strict read-only in qualification. Stable release still 0.0.1.0.


P2.4f.1 PASS 48459633511: TIFF/BigTIFF GUI, alpha, navigation and strict read-only. P2.4g.1 0.0.2.0 Windows x64 candidate final qualification: 3412 direct/dispatch parity, malformed corpus, actual EXE normal/ACL launch, PE version/import audit and full regression CI pending. Public artwork rights gate remains; main and stable0.0.1.0 unchanged.


## P2.4g.1a — Final qualification harness correction

Run [48468766945](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48468766945), source 99756ffd24459caa1689db6f2a57c945bf69616b6d9359e4f7648d8fa40ad4f5, Windows/Linux FAILURE, CTest29/29 both and all previous TIFF reference gates PASS. Linux final dispatch processed3404/3404 valid and237/237 malformed without pixel/source-hash failure; expected3412 assertion failed because final replay omitted existing tiff-zip-libtiff-5-2 (8 independent LZW Predictor2 fixtures). Correct list, require exact3412 and237, write JSON before count assertions. Windows visual probe passed TIFF operations, but real EXE launch could not obtain exact expected title via Process.MainWindowHandle/MainWindowTitle within15s. Root cause of timeout not yet proven. Replace discovery with test-only Win32 EnumWindows filtered by PID, class CPVNativeWindow and exact title, request normal launch, log class/title/visibility/handle/session transitions, graceful PID-checked WM_CLOSE and exit0 mandatory. Normal and denied ACL launches retained; no skip or weaker decode/exit criteria. No production source change, no new command-line switch. PE/import gate not reached previously; candidate817152 bytes (798KiB). Full regression mandatory before release; main untouched. Artwork rights remain a distinct release blocker.


# Текущее состояние проекта

**2026-12-10 — P2.4 COMPLETE; 0.0.2.0 private stable release preparation.**

Рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md) · [TIFF scope](TIFF_SCOPE.md).

## Последний успешный checkpoint

[P2.4g.1a run 48470178512](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512) SUCCESS, source 48b7bf121eea3786fcb49057a7c65dc0dd3ca05f2f1dff7edbe92ef1ce6fb107. Windows/Linux29/29; TIFF3412/3412 direct/dispatcher exact,237 malformed rejected, source hashes unchanged; production EXE launches4/4 and graceful close, read-only snapshots9/9 normal/ACL, ACL6+6 and ADS3/3. Runner Session0 windows invisible, explains prior .NET lookup failure. PE version0.0.2.0 AMD64 PE32+ GUI,817152 bytes, imports COMCTL32,USER32,GDI32,SHELL32,COMDLG32,KERNEL32 only. All mandatory gates PASS, optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512/artifacts/16365771262) · [final TIFF](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512/artifacts/16364938684) · [PE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512/artifacts/16366540033).

## Release checkpoint

User decision: stable0.0.2.0 after P2.4. Main promoted to clean production commit 6a5dcf11c22fb1dc8e994b77b4cdd652cfbb71e12a8feda9598d9778b5482328, 56 files, no tests/tools/workflows/diagnostics/artwork; inactive visual/pack probe branches removed, production-only CMake and README. All codec sources retained from qualified revision. Repository private verified. Release workflow release-0.0.2.0.yml gates publication on clean-main fallback build, actual qualified run/artifact SHA256 archives, matching PE report and final TIFF report, private repo and exact main ref; publishes the original fully tested artwork-bearing EXE, NOT rebuilt fallback. Draft upload checked before publish; no overwrite of existing tag/release. GitHub source archive points to clean main. Pending workflow results, not yet published. Original artwork public distribution unresolved; no public publishing. Physical desktop parity, legacy OS launch and DPI open. TIFF limits in TIFF_SCOPE.md.

## Next

After confirmed publication, P3.1 Native WebP. Retain working branch history and full regression gates; no production external codec. 0.0.1.0 preserved.


# Текущее состояние проекта

**2026-12-10 — UI.1 About focus and flicker hotfix / 0.0.2.1 candidate, CI pending.**

P2.4 complete (run48470178512, Windows/Linux29/29; TIFF3412/3412,237 malformed). Clean main 6a5dcf11c22fb1dc8e994b77b4cdd652cfbb71e12a8feda9598d9778b5482328 and private stable0.0.2.0 publication run [48471541833](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48471541833) SUCCESS. User reports About license text initially selected and visible flicker during zoom and mouse drag of enlarged image. WebP paused pending UI fixes.

## Current work

UI.1: explicit initial About OK focus and EM_SETSEL(0,0), return FALSE from WM_INITDIALOG; manual license selection/copy and read-only retained. Main paint uses persistent client-sized 32-bit top-down DIB memory DC, render dirty rectangle offscreen then one BitBlt, no separate WM_ERASEBKGND/class brush, all main invalidations no erase, wheel/trackbar/drag/animation view-only invalidation; unchanged drag skips invalidation. Toolbar state refreshed only on fit-state transition for continuous zoom. Alpha compositing cache reused across zoom/pan, invalidated on every source/frame/rotation replacement and recomputed for fullscreen background. Source pixels unchanged. Buffer bounded256MiB, released on destruction; direct paint fallback on allocation/GDI failure. No codec change. Automated About focus/selection and 30 buffered frame comparisons including wheel, drag, background erase, DIB reuse and view-only presentation preserving toolbar; full previous regression mandatory. Session0 cannot prove physical desktop flicker or smoothness; manual interactive verification required before promotion. Version0.0.2.1 candidate proposed to preserve published0.0.2.0. Main and existing releases unchanged; no WebP until user verifies. Original artwork private-only, licensing gate retained.

[Last fully qualified EXE 0.0.2.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512/artifacts/16365771262) (contains user-reported UI defects). [Private release 0.0.2.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.2.0). [TIFF scope](TIFF_SCOPE.md).


# Текущее состояние проекта

**2026-12-10 — UI.1 accepted by owner; 0.0.2.1 promoted to main, release CI pending.**

[Qualified run 48473012214](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48473012214), source be78c160c9df04f7373a2b250465db32e56e39c02848d1743af3cf77c9d97670; Windows/Linux29/29, About focus/empty selection PASS,30/30 buffered frames exact, TIFF3412/3412 and237 malformed, strict read-only, PE AMD64 version0.0.2.1,819200 bytes, six direct OS DLL imports. Owner confirms both UI defects resolved on actual desktop. Main 36559a24d57ed481b7f2aa92d7a0ec2491e306debb33c4c47377e6aa670da865, production-only56 files; only main.cpp/about_dialog.hpp, CMake version and README changed relative to0.0.2.0. Private release workflow verifies clean source build and exact qualified EXE/PE/TIFF artifact hashes before publishing. No new codecs in hotfix; existing releases preserved. [Qualified EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48473012214/artifacts/16366519355). Publication not yet confirmed.

## Next development

P3.1 Native WebP after release confirmation. Owner requests installed suite, default associations, fast Explorer thumbnails and removal of third-party image codec dependency. Recommended architecture documented in [WINDOWS_INTEGRATION.md](WINDOWS_INTEGRATION.md), [PROJECT_PLAN.md](PROJECT_PLAN.md), and stage plan: keep native system APIs, no reimplementation/replacement of Windows DLLs; single portable EXE + optional own isolated x64 COM Thumbnail Provider DLL sharing static C++23 decoder core; size-aware decode and benchmark optimization P5, installer/associations/Explorer qualification P7. No WIC/GDI+ decoding or external codecs; no silent UserChoice bypass; source strict read-only remains. Windows inbox components not removed; other apps may require their own codecs. Proposed installer choice and measurable performance thresholds after baseline. Public original-artwork redistribution rights unresolved, private releases only. Old OS/per-monitor DPI/other physical desktop matrix remain unqualified.

[Handoff](HANDOFF.md) · [Stages](DEVELOPMENT_STAGES.md) · [Architecture](ARCHITECTURE.md) · [Testing](TESTING.md) · [History](HISTORY.md).


# P3.1a — Native RIFF/WebP container

P3.1a implementation pending CI: native C++23 structural parser, offsets into immutable bytes, simple VP8/VP8L, VP8X, ICC/EXIF/XMP ranges, ALPH, ANIM/ANMF geometry, durations, loop count, blend/dispose. 256MiB input/canvas, 4096 frames, 65536 chunks. Checked sizes, little-endian arithmetic, zero padding, known reconstruction ordering, no duplicate images, dimensions/canvas checks. Conservative strict policy rejects trailing bytes and nonzero reserved fields; VP8L alpha hint advisory. No entropy/pixel validation, no WebP dispatch/UI extensions yet. Test-only libwebp encoder 24 static files, native synthetic structural/truncation/limit tests; 30 CTest expected and prior regression mandatory. Reference libraries not linked in production. Independent animation writer qualification later. Specs: https://developers.google.com/speed/webp/docs/riff_container and https://developers.google.com/speed/webp/docs/webp_lossless_bitstream_specification . Next P3.1b VP8L native lossless decode, then VP8 lossy, alpha, animation, GUI/read-only and final. Main stable0.0.2.1 untouched.

Historical owner agreement 2026-12-10 (superseded by 2026-12-15 roadmap): ALL planned codecs in portable EXE first, then thumbnail module and installed suite. No system DLL reimplementation, no early COM/installer work. P5 performance foundations may support portable codecs; P7 integration only after codec scope complete.


## 0.0.3 release candidate

Native WebP (VP8/VP8L, ALPH, animation, blend/disposal, finite/infinite playback) passed P3.1g.1. Version 0.0.3 RC1 under final full regression and metadata/notice qualification. AMD64 portable, MIT original code and [BSD third-party notices](THIRD_PARTY_NOTICES.txt). Original Windows artwork redistribution rights remain unresolved; existing private-only checkpoint policy, no public redistribution. No installer or shell extensions yet.


Development baseline: the released compressed C++ graphics are now permanent source inputs. No external artwork extraction, reference viewer invocation, or runner-local asset store is needed. Historical provenance and release notices remain unchanged.
