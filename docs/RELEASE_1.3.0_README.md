# Classic Photo Viewer UI 1.3.0

Native C++23 photo viewer by **matedwq**. [Download 1.3.0 Stable](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.3.0) · [Roadmap](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/main/docs/ROADMAP_AFTER_1.0.0.md) · [Qualification and limitations](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1.3.0/docs/STAGE_35.md)

| System and architecture | Download | Integration |
| --- | --- | --- |
| Windows 10/11 x64 (AMD64), Intel or AMD | [Setup · Windows-x64-AMD64](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.0/ClassicPhotoViewerSetup.exe) | Optional Explorer thumbnails |
| Windows 11 ARM64 | [Setup · Windows-ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.0/ClassicPhotoViewerSetup-arm64.exe) | Optional Explorer thumbnails |
| macOS 15+ on Apple silicon (arm64) | [Installer · macOS arm64](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.0/ClassicPhotoViewer-1.3.0-macOS-Apple-silicon-arm64.pkg) | Bundled Quick Look extension |

Choose the installer for your OS architecture. Stable downloads include one installer and one source package for each target. Windows keeps the setup filenames expected by the built-in updater. Explorer thumbnails remain an optional setup component. Existing installations keep their component choices during updates.

The macOS installer places ClassicPhotoViewer.app and its Quick Look extension in /Applications. The package is unsigned. The app has an ad hoc signature without Apple notarization. Gatekeeper may block installation and Finder integration depends on macOS policy. The Windows setup, registry, Explorer, updater and dialog descriptions in the manual apply to Windows.

## Changes in 1.3.0

* Open HEIC photos that share camera depth and portrait mattes between a primary image and its HDR tone map. The viewer preserves colour management, image orientation and the original full resolution.
* Use the linked HEIC thumbnail even with a larger front index. Render oversized images with odd edges or ICC profiles through bounded strips when no suitable preview exists.
* On Apple silicon and Windows ARM64, combine opacity detection with area reduction for opaque BGRA thumbnails and keep the alpha-weighted path for transparency.

[Stage 35 measurements, test results and format limits](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1.3.0/docs/STAGE_35.md)

## Changes in 1.2.7

* Full-screen opaque GIF frames can play without a second compositing canvas. Small palettes use a NEON lookup on ARM64. On Apple silicon, Core Graphics can retain immutable opaque frames directly. Partial and transparent frames keep the disposal and compositing path.
* On local fixed Windows drives the viewer can reuse a watched list of neighbours for up to five seconds. A directory change invalidates the list. Forward and backward navigation wrap, and Page Up and Page Down still turn document pages.
* Release checks include independent builds from platform source archives, pixel comparisons, post-advance lifetime checks on Apple silicon and live folder changes on Windows.

[Stage 34 measurements, test results and format limits](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1.2.7/docs/STAGE_34.md)

## Changes in 1.2.4

* Faster PNG scanline decoding, alpha-weighted thumbnails and large raster previews. AMD64 uses a guarded AVX2 kernel for 8-bit SDR HEIC and AVIF with exact rounding at colour boundaries.
* Independent full-frame WebP animations can present retained pixels directly. Large APNG frames decompress in rows and the first animation frame can share a decode batch. On macOS the viewer leaves the window title and size labels alone during ordinary frame advances.
* Windows requests directory entries in batches. macOS checks file types only for potential neighbours. Folder navigation still wraps and Page Up and Page Down keep their document behaviour.

[Stage 33 measurements, test results and format limits](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1.2.4/docs/STAGE_33.md)

## Changes in 1.2.1

* Open Casio QV CAM photos, packed ARRI frames and Sinarback eVolution STI images. RAW rendering uses sensor data. Sinar thumbnails can seek to a checked RGB preview. Colour and exposure are estimates.
* Read PGX component images, preamble-free ACR-NEMA files and LibIDO volumes. Use Page Up and Page Down to change slices. This is a display viewer without diagnostic calibration.
* Added SUN and IW44 associations for Sun raster and standalone DjVu wavelet files. The shared registry now covers 229 suffixes.
* On AMD64, the thumbnail filter sums opaque BGR and BGRX rows with SSE2 before final rounding. Optimized GIF expansion and alpha composition, and removed redundant copies and checksum passes when unpacking APNG frames.

[Stage 32 measurements, test results and format limits](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1.2.1/docs/STAGE_32.md)

## Changes in 1.1.8

* PDF follows the active catalog and supports more LZW and Group 3 scans, isolated transparency groups, image masks and Cyrillic glyph names.
* XPS and OpenXPS recognise more font collections, glyph clusters, colour spaces, paths and gradient resources. Bundled DjVu uses the directory page order and can draw monochrome MMR pages directly from packed bits.
* PDF and XPS retain embedded glyph outlines for zoom. The visible-region renderer skips offscreen text runs. ARM64 thumbnail reduction uses exact integer weights. Quick Look reads common large inputs directly into a single owned buffer.

[Stage 31 measurements, test results and format limits](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1.1.8/docs/STAGE_31.md)

## Changes in 1.1.5

* Procreate reads saved full-size RGBA tiles in LZO and LZ4 archives. Quick Look and Explorer can still request the small embedded picture separately.
* Photoshop can rebuild damaged merged images from readable layers and handle layer mask density, closed vector contours and legacy colour overlays. Corel PHOTO-PAINT can recover normal RGB objects with coverage planes. OpenRaster adds destination masks. Affinity recognises a limited group of solid rectangle shapes in single-document files.
* Full SOURCE sequences in APNG use their decoded pixels directly. Lottie and SVG advance through unchanged intervals without redrawing them. Timing, transparency and frame disposal remain part of the regression suite.

[Stage 30 measurements, test results and format limits](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1.1.5/docs/STAGE_30.md)

## Changes in 1.1.2

* Fixed-point, half and float JPEG XR use the linear HDR surface for exposure and extended display. Grayscale ICC curves and additional ISO and Adobe gain maps are supported.
* The native JPEG XT reader can add full-sampling sequential 8/12-bit residuals for a subset of integer and profile C images. Other profiles retain the JPEG base. Thumbnails keep the inexpensive SDR path.
* JPEG 2000 and HTJ2K accept signed samples and lower precision. Animation and thumbnail work includes shorter GIF phrase expansion, exact area reduction and Apple silicon frame delivery.

[Results and limitations](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1.1.2/docs/STAGE_29.md)

## Changes in 1.0.9

* Improved SVG paints and filters, Lottie motion and compositing.
* Keep verified frames from damaged animations. Optimised GIF, APNG and WebP canvas operations.
* Improved frame scheduling across Windows and macOS.

[Results and limitations](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1.0.9/docs/STAGE_28.md)

## Changes in 1.0.6

* More full sensor modes for Canon, Sony, Panasonic, OM System, Nikon and Fujifilm. Legacy Raspberry Pi camera files use the appended sensor raster for viewing and the leading JPEG for fast thumbnails.
* Phase-specific interpolation for Bayer and X-Trans images and edge-aware reconstruction of sparse Quattro layers.
* Camera-specific levels, white balance and colour transforms. Coverage depends on the exact camera and mode. A preview is still possible for unsupported sensor data.

[Results and limitations](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1.0.6/docs/STAGE_27.md)

## Changes in 1.0.3

* Windows Setup now finishes with **Done** (Готово). Checking the remaining default apps is optional. The extension list stays collapsed until requested.
* HEIF playback now handles more zero-motion HEVC sequences, including weighted fades and reordered B pictures whose prediction candidates yield identical samples. Motion vectors with displacement, coded residuals and unsupported filtering still require a poster fallback.
* AVIF playback avoids copying unchanged prediction planes. Selected 4:2:0 and monochrome AV1 pictures can reach 16 Mi pixels under the existing aggregate budget. Layered images can retain rotations and reflections when switching resolution.
* JPEG XL supports additional modular sRGB upsampling and selected full-frame converted XYB references. Straight 8-bit RGBA can be packed directly.
* HEVC and AV1 share exact two-pixel chroma interpolation and SDR conversion for common subsampled streams.

[Results and limitations](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1.0.3/docs/STAGE_26.md) · [Roadmap after 1.0.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1.0.3/docs/ROADMAP_AFTER_1.0.0.md)

## Changes in 1.0.0

* JPEG and lossy WebP use a shared SSE2 or NEON path for centred chroma reconstruction. The scalar path uses the same integer rounding. The streaming PNG inflater reuses completed rows for its sliding history.
* Large rotated or mirrored thumbnails can now be reduced in storage order before applying EXIF orientation. Colour and alpha integration, cancellation and output dimensions are checked independently.
* The JPEG, HEIF and AVIF filters in the Windows Open dialog now include JIF, JFI, MPO, HIF and AVIFS. A regression test checks the individual groups against all 222 registered suffixes.
* Added a 1,000-cycle native test, actual viewer launch measurements, executable size comparisons and an audit of six other viewers.

Support varies by profile. Some raw and layered files have a preview only. ECW, MrSID and WSQ remain unsupported. The format audit distinguishes advertised suffixes from verified results.

[Format audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1.0.0/docs/FORMAT_AUDIT_1.0.0.md) · [Performance, memory and qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1.0.0/docs/STAGE_25.md)

## Changes in 0.9.8

* More accurate PDF and PDF-compatible AI page geometry and composite glyphs. Bounded overviews for oversized PDF and XPS pages with region rendering on zoom. Parallel transfers for large DjVu scans.
* Two-channel high-precision textures in DDS and KTX, plus exact linear and sigmoid DICOM window functions for visual inspection.
* New MIFF, CALS Type 1 and QuickTime still image readers and thumbnails. Improvements to Photo CD and FlashPix.
* Page Up and Page Down switch between indexed MPO pictures, side-by-side JPS/PNS views and two seam positions on tagged 2:1 equirectangular JPEG panoramas. Live Photos and Motion Photos display the still only.
* Faster paths for JPEG, BMP and WebP, optimised PNG filtering on ARM64 and positional thumbnail reads on macOS. See the [paired measurements and format limits](docs/STAGE_24.md).

## Changes in 0.9.5

* Higher precision in common layer blends and 16-bit Photoshop reconstruction.
* Saved composite and preview labels. Preview support for selected Affinity Designer, Affinity Publisher, Procreate and SAI2 documents.
* OpenEXR colour and deep sample processing, DPX and Cineon updates.
* Bounded parallel decoding of independent animation rectangles, including HD on Apple silicon.

## Changes in 0.9.2

* Animation timing, reduced copying and suspended playback in minimized windows.
* Vector text, masks and effects. Support for selected binary CGM commands, WMZ and EMZ files.
* Additional FLIC high-color frames and retro image processing.

## Changes in 0.8.9

* Wider ICC profile support and improved high-precision color processing.
* Display-aware gain maps, signed Windows scRGB and Apple silicon EDR improvements.
* Accelerated AVIF and JPEG XL processing with unchanged benchmark fingerprints.

## Changes in 0.8.6

* Added full sensor decoding for the tested Sony ILCE-7M5 wavelet ARWs and five Kodak DCS layouts. Added camera modes for Nikon Z6III, Fujifilm GFX, Panasonic, OM System and Hasselblad. See the qualification report for exact coverage and preview-only limitations.
* Improved Bayer interpolation, per-site black levels and neutral highlight handling. Linear DNG gain correction can run without a second full floating-point frame.
* Quick Look and Explorer use the same thumbnail engine. Large rasters can integrate several output bands in parallel. Animated files can reuse a suitable first frame. The macOS file-path checks compare all output bytes with 0.8.3.

## Changes in 0.8.3

* Three-channel Huffman lossless JPEG, faster reduced progressive JPEG and Adam7 PNG, and recovery of additional damaged indexed BMPs. GIF and animated WebP reduce copying and per-pixel checks.
* Large supported monochrome AVIF tiles can provide a bounded overview, native zoom and thumbnails. AV1 sequences share the budget across distinct reference pictures. Added associated AVIF alpha handling and a narrow HEIF predictive repeat path.
* Expanded modular JPEG XL geometry and sampled extra channels, standalone JPEG XR streams, JPEG 2000 final tile parts without a declared length and JPEG XS long packet headers. Unsupported profiles remain limited as described in the qualification report.

## Changes in 0.8.0

* One maintained decoder tree with platform-specific front ends and separate AMD64 and ARM64 kernels. Each target builds its own architecture only.
* JPEG skips exact zero-frequency terms in eligible blocks. Thumbnail integration uses SSE2 on AMD64 and NEON on ARM64 with scalar tails and unchanged integer rounding.
* Validated plain BMP and byte PGM/PPM images over 16 Mi pixels stream into a full-size buffer through 64 Mi pixels. Larger images use an overview and file-backed detail. Contiguous grayscale and RGB TIFF strips can stream through the same bounded reader. Existing TIFF pyramids keep their reduced levels. Full detail is requested for the visible area as you zoom.
* On macOS the viewer also reads large TIFF directories from disk, keeps the overview visible during refinement and selects adjacent files in one directory walk. A cancellable local read hint is limited to 4 MiB.
* Left and Right cycle files. Page Up and Page Down select document pages. F9 opens the offline CPV-2 benchmark.

## Native image support

BMP, JPEG (including qualified progressive and CMYK/YCCK variants), PNG,
APNG, GIF, WebP, TIFF/BigTIFF, supported HEIC/HEIF, AVIF, JPEG XL, DNG and the camera formats below.
Format detection checks file signatures or validated sensor layouts independently of the filename.

### Changes in 0.7.7

Press **F9** or choose **Benchmark** after **View**. **Run benchmark** starts the offline CPV-2 suite. Opening a photo or the benchmark dialog does not prepare inputs. The suite reads no personal images and never downloads, caches or uploads test data.

- The viewer generates eight deterministic scenes and encodes 18 inputs in RAM using its own native C++ code. The complete set takes about 211 MiB of encoded storage while running. Decoder workspaces and output images use additional memory. All benchmark inputs are released on completion, cancellation or error.
- Standard covers 15 still images, 10 native thumbnails at 256 pixels and 3 twelve-frame animations. Each test warms up once, then collects five samples. Extended collects 21. Custom selects specific tests. Stress Test repeats the suite for the selected time without scoring.
- **Auto (Viewer)** measures one input at a time with the normal decoder policy. **Single Thread** limits project decoding to one thread. **Multi Thread (Batch)** decodes independent copies concurrently with one decoder thread per job. Choose Auto or 2, 4, 8, 16, 32 or 64 jobs. CPU and memory limits can reduce the actual number. Reports show the effective count per row.
- Input generation, encoding, verification and warm-up are excluded from decode time. Performance shows MPix/s or GPix/s. Thumbnail rate uses output pixels. Animation rate counts displayed frames. Batch throughput spans overlapping jobs. Median and P95 show per-job latency. Peak memory includes the whole process.
- **Overall** uses a fixed 10,000-point CPV-2 reference and a weighted geometric mean. Photos contribute 80%, thumbnails and animations 10% each. Incomplete selections have no Overall score. Compare results within one execution policy. CPV-1 scores use different inputs and are incompatible.
- Save TXT, CSV or JSON reports locally. **Compare** accepts matching completed CPV-2 JSON runs with the same test selection, mode, SIMD, thread policy and worker counts. Obsolete CPV-1 data from earlier releases can be removed manually.
- Synthetic workloads use fixed profiles, including intra-coded HEIC and AVIF and a restricted set of transform and prediction choices. Their scores describe this suite. Real photographs, storage, display and video workloads can have different performance.

### Changes in 0.7.4

Introduced the integrated Classic Photo Benchmark and local reports. CPV-2 supersedes the original downloadable suite.


### Changes in 0.7.1

- Large sequential JPEGs can share the first full-resolution component with the output buffer. This keeps more originals at full resolution within the existing limit. Short entropy codes, centered chroma interpolation and independent rows have faster paths. Unsupported layouts and oversized images retain their existing limits.
- Explorer can read ordinary uncompressed 24/32-bit BMP files in strips and reduce non-interlaced PNG rows without retaining a full frame. Alpha is included before the final rounding step. Interlaced PNG, color-managed sources and recovery keep dedicated paths.
- Filter reconstruction, DEFLATE checksums, 24-bit conversion and extension matching take less repeated work. Optional SIMD instructions are selected at runtime. Image decoders share a bounded helper budget.
- Navigation selects the next two candidates before sorting further entries. Short bursts of navigation coalesce speculative reads on fixed disks. Scan zoom reuses interpolation rows and abandons obsolete tiles.

### Changes in 0.6.8

- Added DEC SIXEL, Softimage PIC, Wavefront RLA color and matte channels, and compatible RPF color records. VDA, ICB and VST use the Targa header checks. Browse Photo CD overview entries separately. Added more QuickDraw operations, basic WPG 1 geometry and support for more FlashPix JPEG tiles.
- Browse volume slices in DDS, KTX, KTX2, PVR, VTF and 3D ASTC. Select a suitable mip directly for supported standalone Basis textures. Read a single surface for uncompressed KTX2 levels. PVRTC2 reuses neighboring samples.
- DICOM supports extended offsets, split JPEG frames and encapsulated uncompressed planes. Added single-axis FITS, more CZI pixel types, CIFTI-2 matrix display, 64-bit integer and complex NRRD, MRC axis and IMOD flags, OME-TIFF SubIFDs and additional GeoTIFF and SVS pyramid handling. Medical images are for visual inspection only.
- Rawzor RWZ remains unsupported. RPF support is limited to RLA-compatible data and lacks independent RPF sample validation. Photo CD high-resolution residuals, exact QuickDraw patterns, complex WPG vectors, proprietary channels, some FlashPix tiles, Basis XUASTC and other supercompression, PVRTC2 local palettes and vendor-specific texture layouts remain limited. Headerless texture blocks require container information. Scientific previews do not reconstruct anatomy, stitch every mosaic, interpret all tables or support every transfer syntax.

### Changes in 0.6.5

- PDF previews support more embedded OpenType and CID fonts, explicit character maps, UTF-16 ToUnicode sequences, packed 1/2/4/16-bit samples, color keys, soft masks and optional matte removal. Embedded glyphs take precedence over approximate fallback lettering.
- Render supported JBIG2 Huffman symbol dictionaries and text, single-symbol arithmetic refinements, JBIG2 stencils and JPEG 2000 RESET coding. Embedded images can follow an ASCII wrapper. XPS supports multipart pages, document sequences and more brush resources. Bundled DjVu can resolve shared dictionaries by name.
- Page Up and Page Down turn pages. Previous, Next and the arrow keys change files. Return visits reuse up to three unrotated pages with a 64 MiB history budget. Finished zoom tiles survive same-book navigation. An unreadable cover can use the next readable page among the first four. The title keeps its physical page number.
- These are passive previews. Some fonts, CMaps, blend modes, scripts, complex refinements, custom Huffman tables, JPEG 2000 profiles, external resources and malformed pages remain limited. Large documents are subject to work and memory limits. No external renderer or codec is used.

### Changes in 0.6.2

- Decode 16-bit PNG directly to the optional linear scRGB surface with exposure controls. Read RGB ICC v2/v4 matrix and supported LUT profiles, or full-range cICP with sRGB, Display P3 and Rec.2020 primaries. PQ uses the ST 2084 curve. HLG assumes a 1000 nit reference display. SDR output uses a highlight shoulder for PQ and HLG.
- Read supported scalar and RGB Adobe gain parameters in JPEG, plus Apple and Samsung HEIC gain maps on demand. Use ISO tone-map metadata where present. Older Apple maps without explicit headroom use an approximate three-stop expansion. The SDR base remains available independently of the enhancement. Oversized aligned HEIC grids can use a labelled half-width, half-height overview, with a separately bounded thumbnail.
- Open RGB24 Corel PHOTO-PAINT CPT9 composites and CorelDRAW saved page images (RIFF DISP or supported ZIP previews). Explorer can request native thumbnails for both extensions. CDR, CLIP and Affinity Photo rely on stored previews. Missing previews and proprietary edits cannot be reconstructed in general.
- Composite more Photoshop, Krita, OpenRaster, XCF and Paint Shop Pro blend modes. Unsupported effects can still require a saved composite. At that release the layer renderer used 8-bit intermediates.
- Recognize linear P3 and Rec.2020 EXR chromaticities in addition to ACES AP0 and AP1. Extend Cineon to 12-bit, expose grayscale and planar RGB DPX under supported transfer functions, and support subsampled RPCL precinct traversal for single-tile JPEG 2000 and HT streams.
- Read JPEG XT base opacity alongside the SDR base. Associated colors and matte removal are approximations in SDR. HDR residuals, refinement streams and JPEG AI remain unsupported. JPEG XS supports a subset of single-component and full-resolution RGB codestreams with 8–16 bit inputs. Profile restrictions on coding modes, transforms and layouts still apply.
- HDR presentation needs compatible Windows hardware. Reference computations are tested separately from physical display calibration. The viewer and thumbnail provider use only project-native decoders.

### Changes in 0.5.9

- Open TinyVG 1 (.tvg), 8-bit Autodesk Animator (.fli and .flc) and Amiga IFF ANIM (.anim). Explorer thumbnails use the first picture. Playback applies changes to the previous frame buffers as needed. IFF support covers ILBM images with up to eight planes, ByteRun1 and vertical delta methods 5, 7 and 8.
- SVG and SVGZ support morphology, additional composite operators, CSS mask type, focal radius in radial gradients, discrete and spline timing, skew and motion rotation. Latin and Cyrillic fallback lettering remains approximate. No scripts, remote images or external fonts are loaded.
- WMF, EMF and TinyVG reuse the viewer’s background vector redraw for zoom. A bounded page cache keeps paths and document glyphs at the current scale. EPS and PostScript-based Illustrator previews can use high-resolution and trailer bounding boxes.
- Lottie, dotLottie and TGS support multiline text keyframes. ANI reuses repeated cursors. MNG retains the canvas for offset layers and distinguishes one-frame and default delays. Opaque FLIF thumbnails use a row filter. BPG sequences of independent supported IDR pictures use the animation time base.
- Format coverage depends on the profile. Predictive BPG sequences retain the first supported picture. Interlaced and animated FLIF, general MNG object programs, high-color FLIC, other ANIM deltas and some vector effects remain outside this release. Complex typography, variable pens and unsupported print operators may render differently.

### Changes in 0.5.6

- Develop more camera files at sensor resolution. Tested additions include EOS 5D Mark IV sRAW and mRAW, Sony tiled Bayer and reduced 4:2:0 and 4:2:2 lossless JPEG, GFX 100 compressed 16-bit RAF, OM-1 high-resolution modes, Lumix DC-S5 high-resolution RW2 and Hasselblad X2D 100C 3FR.
- Read additional Phase One and Leaf IIQ rows, including Sv2 and 16-bit compression, up to the tested IQ4 150MP. Use camera white balance, model-specific active areas and bounded parallel row decoding. A preview can supply an Explorer thumbnail without allocating the full sensor.
- Recognize selected headerless Canon CHDK, Kodak C330 and C603/C643, Pentax and action camera rasters by layout and sampled structure. Detection is heuristic. Flat scenes, unknown geometries and other files of the same length may be ambiguous. Packed thumbnails accumulate in linear light without a full-resolution RGB surface.
- Improve edge interpolation on the new bare Bayer, IIQ and tiled Sony paths. Reuse exact calibration tables for large uniform-level sensors, linear DNG and merged Pentax frames. Spatial gain maps, distortion and per-site black offsets retain their dedicated processing.
- Recognize JPEG-based INSP, THM and JPS and PNG-based PNS. Display stereo pairs as stored. For tested 2:1 baseline INSP from the Insta360 X3, accept the final camera restart marker, use up to 512 MiB for full-size JPEG planes and output and read small or multipart previews for Explorer. This does not stitch lenses, project panoramas or generate a stereoscopic view. The new extensions can be selected in Setup. Existing selections are preserved.
- Support is mode-specific. Sony compression 32766 still uses a labeled embedded preview where available. Kodak K25, Casio BAY and legacy CAP remain unverified. RAW color is an estimate, especially when camera metadata is absent. Multi-frame merging is limited to supported Pentax layouts. Neither a thumbnail nor a successful sensor comparison proves a match to a manufacturer's rendering.


### Changes in 0.5.3

- Use **Page Up** and **Page Down** to turn pages in books and scanned documents. At the first and last pages these keys stay in the current file. The **Previous** and **Next** buttons and **Left** and **Right** arrows cycle through supported files in the folder, even from a page that failed to render.
- Open additional standalone grayscale lossless JPEGs, JPEGs with empty comments, short OS/2 BMPs, embedded BMP JPEG and PNG streams, TIFF WebP strips, palette alpha and additional grayscale TIFF layouts. Recover specific PNG transparency header errors.
- Keep full JPEG detail whenever the combined plane and output budget allows. For larger eligible baseline files up to 256 Mi pixels, reduced IDCT produces a labeled **JPEG overview**. No original is changed. The overview cannot supply original detail at high zoom.
- Read additional AVIF alpha layouts, layer metadata and shared grid dependencies. Support extended unsigned pixel information in HEIF and AVIF, compact sample sizes, multiple media boxes and selected fragmented tracks with contiguous timing.
- Recognize more JPEG XR dimension and orientation encodings. Decode additional JPEG 2000 packet orders and SOP/EPH markers in supported profiles. Avoid a codestream copy for single-fragment JPEG XL and accumulate fractional frame delays.
- Reduce redundant canvas work in GIF, APNG and WebP. Reuse HEIF sequence input storage and keep poster fallback available on unsupported tracks. Predictive HEVC playback, some AV1 references, color profiles, JPEG XL features, JPEG XR and HTJ2K variants remain limited. A poster or a single readable frame does not certify complete playback.

### Changes in 0.5.0

- PDF and PDF-based AI use embedded horizontal CID CFF outlines, font dictionary selection, CID widths and TrueType glyph maps. Embedded sequential JBIG2 scans can use shared dictionaries, arithmetic pattern dictionaries and regular halftone grids. Repeated one-bit stencils share a single raster. Additional indexed LZW images, row predictors, gray soft masks, dashed strokes, clipped RGB axial gradients and compressed streams work in the viewer and Explorer thumbnails.
- Compact rectangular clips preserve subpixel edges on dense pages. During zoom, the viewer reuses the cached scale covering the largest part of the requested region. SVG groups composite opacity once. XPS supports solid opacity masks and XML character references in embedded text. EPS supports rectangular clipping and constant opacity. Monochrome DjVu thumbnails accumulate text coverage in scan order.
- ClassicPhotoDiagnostic reports the scene indexing or drawing stage and indexed page count without copying file names or page contents. This remains a first-image and thumbnail check.
- Documents are passive previews. Custom character maps, missing fonts, some blends, overprint, filters and executable PostScript procedures can still differ from the authoring application. The renderer retains limits on work, nesting and memory.

### Changes in 0.4.7

- Open WPG bitmap records, Dr. Halo CUT, VIFF, XV 332, one-dimensional
  Group 3 fax streams and selected standalone JBIG and JBIG2 images.
  Browse GIMP GBR, PAT and GIH assets and sampled Photoshop ABR brushes.
  Brush dynamics and Photoshop presets are not simulated.
- Render additional QuickDraw geometry, Maya IFF tiles, RGB8 runs,
  Photo CD overview images and FlashPix JPEG tiles.
- Browse supported texture surfaces and mip levels with the page controls.
  Ctrl+1, 2, 3 and 4 with Ctrl held show red, green, blue and alpha.
  Ctrl+0 restores the composite. Some containers only expose the main
  image. PVRTC2 rendering is experimental, especially local palettes.
- Extend DICOM palettes, CZI compressed subblocks, tiled FITS, NRRD
  and packed volume samples. For visual inspection only. Large slides
  and microscopy datasets remain subject to size and codec limits.
- Format support is profile-specific. QuickDraw vectors and legacy
  palettes are approximate. Photo CD is limited to Base or a smaller
  available image. FLIF retains limited non-interlaced support.
  Rawzor is unsupported. JBIG2 does not cover every dictionary,
  halftone, arithmetic and Huffman combination.

### Changes in 0.4.4

- Open the SDR base of JPEG XT images with zero-based YCbCr channels.
- Continue past a page that cannot be rendered. Its page number stays
  visible with a message, and the next page can still be selected.
- Add RGB input LUTs for selected ICC v2/v4 profiles (mft1, mft2, mAB),
  including high-precision conversion of modular JPEG XL samples.
- Use View > HDR and layers for selected MPF JPEG gain maps with
  ISO 21496-1 or Apple XMP, DPX and Cineon. JPEG thumbnails and default
  viewing retain the SDR primary. Apple version 1 headroom is estimated.
  Physical HDR display output depends on Windows and the monitor.
- Read linear float32 DPX and apply exposure before quantization. Apply
  group masks to PSD/PSB composites reconstructed from layers, and
  composite isolated OpenRaster groups with their own opacity and mode.
- Stream opaque JPEG XS and single-scan JPEG-LS thumbnail rows. Retain
  exact area filtering. XS still needs its wavelet coefficient planes.
- Decode selected single-layer HTJ2K (.jph and .jhc) streams, with
  cleanup, propagation and refinement passes and reduced wavelet previews.
  Support LRCP, RLCP and co-sited RPCL. Other progression orders,
  multiple HT sets and mixed entropy coding are unsupported.
- Render PDF scans with an encoded line ending after the final sample
  and dense pages with hundreds of thousands of outline coordinates.
- Limits include Corel PHOTO-PAINT CPT, JPEG XT
  residuals, JPEG AI, proprietary CLIP and Affinity layers, unsupported
  gain metadata and other uncommon profiles. Phone HEIF gain maps
  continue to use the SDR base.

### Changes in 0.4.1

- Add native GoPro GPR (selected VC-5 Bayer profiles) and Minolta
  RD 175 MDC, with independent Explorer thumbnail paths. Camera support
  depends on the actual sensor layout. Color remains approximate.
- Extend full sensor decoding for Canon, Nikon, Panasonic, Leica,
  Phase One, OM System and Leaf, including selected high-resolution backs.
  Decode Kodak C603 RAW files with an identified Hebe header and tone table.
- Merge four matched in-file Pentax Pixel Shift exposures for selected
  PEF and DNG models. Movement can still affect detail. There is no
  general multi-file fusion. Support single-strip modular linear RGB16
  JPEG XL in DNG and additional Galaxy camera previews.
- Read more PDF pages with counted stream line endings, sampled tint
  tables, WinAnsi CFF subsets and word-aligned Group 4 scans. Support
  read-only viewing of selected Standard V2/R3 PDFs that authorize
  opening with an empty user password. Other protected PDFs can still fail.
- In books use PgUp/PgDn for pages. The toolbar, Left/Right,
  Ctrl+Left/Right and Shift+wheel switch files. PDF rendering remains
  a preview. Complex fonts, transparency and unsupported objects may differ.

### Changes in 0.3.8

- Speed up selected JPEG, PNG, RAW and rotated thumbnail paths.
  Manual navigation warms the local file cache in the background.
- Open more HEIF images including chained crops and rotations.
  Selected multilayer files show the independently decoded base layer.
  Support additional BMP pixel layouts and OS/2 bitmap arrays.
- Recover more APNG frames without modifying files. Reuse disposal
  buffers and avoid copying large streaming WebP inputs. Damaged
  animations can still show only a partial sequence or a poster.

### Changes in 0.3.5

- Extend camera sensor support for selected Canon, Nikon, Hasselblad,
  Panasonic, Leica, Fujifilm and Phase One models. Add more DNG
  calibration, high-depth CinemaDNG and reduced thumbnail paths.
  Unsupported modes can still show an embedded preview or fail.
- Render additional Krita groups and masks and repeated OpenRaster
  backgrounds. Multichannel color is a screen approximation. Duotone
  proofs use the gray plate. Unsupported effects may require a preview.
- Support more high-depth and chunky IFF rasters, DDS alpha-only maps
  and selected 16-bit FITS image tables with Rice or gzip compression.
  Use scientific and medical images only for visual inspection.

### Changes in 0.3.2

- Add reduced thumbnails for selected large opaque 4:2:0 HEIC images
  without an embedded preview. Full decoding of the coded planes can
  still take time. Handle HEIF album metadata and empty optional ICC.
- Recover later JPEG intervals after local damage and play additional
  APNG sequences with damaged counters or a smaller initial rectangle.
  Unsafe or incomplete data may still produce only a poster or an error.
- Handle more unsigned high precision and alpha JPEG 2000 files, RGB
  matrix profiles in JP2 and JPEG XR and reuse integer transfer values
  in JPEG XL. The display surface remains SDR BGRA8.
- Preview UTF-8 FictionBook (.fb2) with a local cover, paginated text and
  illustrations. Layout, fonts, punctuation and styles are approximate.
  No scripts, network requests, archive handlers or video registrations.
- Improve PDF previews with embedded CFF outlines, Cyrillic font mapping,
  indexed images, separation tints and Flate-wrapped JPEG streams.
  Unsupported encodings, compression and graphics can still be omitted.

### Changes in 0.2.9

- Combined 0.2.7–0.2.9 update. Zoom with the wheel as before. The viewer keeps
  the page visible while a worker renders visible detail around the cursor.
  Panning reuses cached regions, with a 96 MiB cap for completed tiles.
- Supported PDF, XPS/OXPS, static SVG/SVGZ and AI/EPS/PS previews replay
  supported paths and text at display resolution. PDF and FixedPage gain
  embedded TrueType outlines for selected encodings, clipping and opacity.
- Mixed PDF pages support selected bilevel scans, stencils and image soft
  masks. Large DjVu scans retain native samples behind the overview. TIFF
  and BigTIFF can load finer regions from the file in the background.
- Document previews can omit or approximate unsupported content, including
  font encodings, effects, compression and arbitrary PostScript. When
  resource limits prevent refinement the overview can remain visible.
  Scans cannot gain detail beyond the original. No new file associations,
  video player, external renderer or background document downloads.

### Changes in 0.2.6

**For visual inspection only. Do not use for diagnosis, measurements or navigation.**
Use **PgUp** and **PgDn** to move through available planes. Pixel intensities
are mapped to an 8-bit display. Orientation, color and contrast may differ
from specialist software. The viewer does not reconstruct oblique volumes,
project coordinates or assemble a series from multiple files.

- DICOM supports native pixels, selected RLE, deflated and encapsulated
  JPEG-family images. Non-image records, some photometric interpretations
  and compressed transfer syntaxes have no display.
- Open NIfTI 1 and 2, including supported .nii.gz files. For paired
  Analyze or NIfTI keep the local .hdr and .img together with matching
  names. The Explorer stream alone cannot provide the other half.
- Attached NRRD supports raw, ASCII and gzip data. MRC supports selected
  integer, real and complex modes. FITS reads primary images and IMAGE
  extensions. Tables and compressed tiles are outside this release.
- Uncompressed CZI subblocks appear individually. OME-TIFF, LSM, GeoTIFF
  and Aperio SVS use supported TIFF encodings and available pyramid levels.
  Satellite images include selected attached PDS3 rasters.
- Seekable thumbnails can read a single plane from large raw volumes.
  Compressed data may need full expansion. Size and work limits still apply.
  Metadata cannot redirect the viewer to other files.
- The installer offers 171 extensions and retains previous selections.
  Generic .gz files are not registered. Enable .img and .map only if you
  want integration for those shared extensions.

### Changes in 0.2.5

- Added native **page previews** for PDF, DjVu/DJV, EPS/EPSF, PS, Illustrator AI
  (including compatible PDF content), XPS and OXPS. Use **PgUp** and **PgDn**
  for pages. Use Left/Right to navigate between files.
- Added CBZ and CBR with natural page order and first-page thumbnails.
  Explorer can seek to the archive directory and cover without loading
  the whole book. JPEG and eligible PNG covers use reduced decoding.
  The viewer decodes the selected comic image at its own resolution.
- The installer now lists 157 extensions. A custom selection from an older
  install retains its existing choices.
- Document display is for visual reference. Supported artwork includes
  simple paths, embedded rasters and approximate text. Some fonts, masks,
  colors, transparency, complex layouts and procedural PostScript artwork
  can be missing or differ. The viewer does not execute document code,
  follow external references or install fonts.
- The readers handle selected PDF streams, fixed pages, bundled DjVu
  (including supported IW44, JB2 and fax layers), stored/Deflate ZIP
  and selected RAR 4/5 data. Encrypted files, split archives, other
  compression profiles and pages beyond resource limits may fail.
  A thumbnail or first page does not guarantee all later pages render.

### Changes in 0.2.4

There are now 146 selectable extensions. The **Additional image formats**
group, Explorer thumbnails, Properties and the viewer use the same native
readers. Upgrading preserves the existing choices. Check the new extensions
in Setup to enable their associations.

- JPEG-LS supports regular and run coding, lossless and near-lossless
  samples and selected HP color transforms. JPEG XS accepts selected
  single-column, full-sampling, short-packet 5/3 streams.
- The first supported JPEG 2000 codestream can be shown in JPX/JPF.
  JPM shows a main color image and can use a matching overview for
  thumbnails. These readers do not composite multiple layers, page
  objects or text. Embedded RGB profile tags do not apply a color transform.
  MJ2/MJP2 can play supported independently coded JPEG 2000 video tracks.
  The shell decodes only the poster frame.
- BPG supports selected HEVC stills, including alpha, and independent
  IDR animations. Predictive animations can show their first picture. FLIF is experimental and limited to
  selected non-interlaced 8-bit grayscale and RGB stills. Interlaced FLIF
  and FLIF animation are unsupported. JPEG AI is deferred.
- Photo CD reads the rotated 768 by 512 Base image. Smaller thumbnails
  seek directly to Base/4 or Base/16. Higher residual layers are not
  reconstructed. FlashPix reads supported tiled resolutions and JPEG
  tables without running an external OLE handler.
- QuickDraw PICT/PCT shows the first supported raster record. It cannot
  reproduce arbitrary vector, text or mixed drawings. IFF supports bitmap
  forms including ILBM, PBM, ByteRun1, HAM and Extra Half-Brite. Other IFF
  media types are outside this reader. MacPaint, type 0 WBMP and
  monochrome Nokia OTA bitmaps are also supported.

### Changes in 0.2.3

The viewer, installer and optional Explorer provider now recognise 125
extensions. Open the **Textures** group to select a GPU or game texture.
The viewer displays the first surface of a cubemap, array or volume and
the first supported texture in a WAD archive. It does not run game code,
read neighbouring files or play texture sequences.

| Input | Supported examples |
| --- | --- |
| DDS | BC1 through BC7 including all 14 signed and unsigned BC6H layouts, selected packed, float, ASTC, ATC, ETC and PVRTC1 surfaces |
| KTX, KTX2 | Selected GL and Vulkan formats, KTX orientation, ETC1S with BasisLZ, UASTC LDR, 2D ASTC, zlib and single-frame dictionary-free Zstandard |
| ASTC, PKM | 2D ASTC LDR and HDR blocks from 4×4 through 12×12, ETC1, ETC2, punch-through alpha, ETC2/EAC and selected R11/RG11 profiles |
| PVR | v2 and v3, PVRTC1 2 and 4 bpp, selected raw, planar, BC, ETC and ASTC layouts |
| VTF | Selected v7.x PC textures, including resource directories, BC blocks and uncompressed pixels |
| BLP | BLP1 JPEG with separate BGRA planes, indexed BLP and BLP2 BC and BGRA data |
| WAL, WAD | Quake II indexed WAL, selected Daikatana WAL and uncompressed WAD2/WAD3 textures |
| Basis | ETC1S, UASTC LDR, native ASTC LDR and selected 4×4 and 6×6 ASTC HDR slices |

Full display reads the base level. Explorer prefers the smallest stored
mip level that covers the requested edge. A game artist may supply a
different image at that level. Seekable DDS, KTX, KTX2, PVR, VTF and BLP
layouts can avoid reading the base level. Other inputs use the bounded
snapshot path. Large independent block rows share work across up to
four threads for display and two for thumbnails.

Texture output is SDR. HDR RGB is mapped from linear values to clipped
sRGB. There is no interactive selection of faces, channels or mip levels.
PVRTC2, XUASTC, intermediate HDR 6×6 coding, some legacy/vendor pixel
formats, custom game palettes, arbitrary swizzles and external codebooks
are outside the supported profiles. Compression or data size limits can
prevent opening a specific texture even with a recognised extension.

### Changes in 0.2.2

- OpenEXR supports B44, B44A, DWAA and DWAB with supported layouts. The
  reader can select multipart images, named RGB or Y layers and individual
  auxiliary channels in data-only parts. It prefers a colour part for the
  viewer and Explorer. A scalar pass is displayed as grayscale.
- Deep scanline and tiled parts support uncompressed, RLE and ZIPS data.
  Samples are composited front to back in depth order when Z is present.
  This is a flat view. Intersecting volumes and ZBack interval splitting
  are outside the current implementation. Selected 2×2 subsampled RY/BY
  files use interpolated chroma. HTJ2K, Zstandard and JPEG XL chunks,
  arbitrary sampling grids and some mixed compression profiles remain
  unsupported. Unrecognized colour primaries may display differently.
- EXR chromaticities for ACES AP0 and ACEScg AP1 select linear sRGB
  conversion with white adaptation. This is a viewing transform, without
  a film production look or a complete ACES output transform.
- For EXR and Radiance, open **View > HDR and layers** to select the
  part or layer, adjust exposure by up to eight stops, compress SDR
  highlights or open an HDR view. SDR defaults to the existing clipped
  sRGB mapping. The optional shoulder starts at 75% linear peak. In
  full-screen HDR mode the viewer sends a separate linear FP16 scRGB
  surface to Windows with 80 cd/m² reference white. Enable HDR on the
  current monitor first. Use Escape or click to close. This mode needs
  compatible Direct3D 11 and DXGI 1.6 hardware, up to 16 Mi source pixels
  and up to 36 Mi display pixels. The normal viewer and thumbnails use SDR.
- DPX adds selected separate RGB(A) planes, studio-range YCbCr 4:2:2 and
  4:4:4 with optional alpha. Cineon adds line and channel interleaving
  and packed ten-bit scans. Custom printing LUTs are outside this viewer.
- Parallel EXR strips, mipmap selection and sampled DWA blocks reduce
  thumbnail work. RGBE and film readers reuse transfer tables. The new
  .rgbe, .xyze and .aces aliases join Open, navigation and optional
  Explorer registration. Upgrades retain existing association selections.

### Changes in 0.2.1

- Layered images and sprites now appear in Open, navigation, Setup and
  Explorer. Existing installations keep their association choices.
- Photoshop prefers the saved composite. RGB and grayscale PSD and PSB
  with no usable composite flag can be assembled from 8 or 16 bit
  raster layers, including supported masks, clipping, groups and RGB
  solid fills. Row buffers and scaled column indices are reused.
- XCF supports selected indexed, grayscale and RGB tile layouts, including
  RLE, zlib and layer masks. PDN3 reads raster layers without executing
  serialized objects. PSPIMAGE supports selected raster and composite
  channels. Some older PSP files supply a labelled JPEG preview.
- KRA and ORA read the merged PNG first, with support for simple Krita
  paint tiles and OpenRaster PNG stacks when the composite is absent.
  Explorer can seek straight to the ZIP directory and embedded thumbnail.
- Aseprite and ASE support RGB, gray and indexed cels, linked frames,
  embedded tilesets and timed playback. Tags, external resources and
  editor-specific playback settings are outside this viewer.
- CLIP and Affinity Photo require a supported embedded PNG preview.
  The title shows **Document preview** when a preview is used, including
  supported fallback paths for other project files.
- Rendering is a subset of editor behavior. Colour management, isolated
  groups, blend spaces and dissolve patterns may differ. Smart objects,
  vector masks, effects, adjustments, exotic blending, duotone inks and
  multichannel separations are not generally reconstructed. Documents
  without supported pixels or outside the decoding budget may fail.
  A thumbnail can be available even when the full document cannot open.

### Changes in 0.2.0

- New camera types in Open, Explorer and Setup include Phase One IIQ,
  Leaf MOS, Hasselblad FFF, Kodak DCR and KDC, Olympus ORI and identified
  Panasonic and Leica RAW files. The decoder checks the camera, sensor
  dimensions and packing. A .raw filename alone never selects a sensor.
- Expanded coverage includes Canon CR2 reduced modes, Nikon NEF and selected
  HE crops, Sony ARW, Olympus high resolution, Fujifilm X-Trans and GFX,
  Hasselblad 3FR and Panasonic RW2. DNG gains selected defect, lens and
  three-channel gain corrections and compatibility with additional DJI,
  Leica and phone camera layouts.
- The viewer develops sensor data on supported layouts. An explicitly
  labelled embedded preview can still be available when development fails.
  Camera colour, white balance and tone are approximations. In particular,
  the GFX100RF and additional Nikon HE profiles use family calibration.
  Matching raw samples does not reproduce a camera manufacturer's rendering.
- Seekable Explorer streams can read the header and selected preview
  directly. The full viewer keeps the original sensor resolution. X-Trans
  reuses interpolation weights and line offsets. Defect correction uses
  three rows of working memory. Selected RAF, ORF and FFF sensor geometries
  can exceed the usual 64 Mi pixel camera limit, up to 112 Mi pixels.
- Setup preserves existing file type choices on upgrade. New associations
  remain selectable. The optional Explorer provider has its own resource
  limits. An image without a suitable preview can exceed those limits.

These are model and mode subsets. The 0.2.0 limitations included reduced,
lossy and high-efficiency encodings, untagged CHDK dumps, other Phase One
and Leaf layouts, GoPro GPR with VC-5, MDC, K25, BAY, CAP, EIP and RED R3D.
There is no general multi-exposure Pixel Shift merge. Proprietary camera
profiles and lens corrections can differ from the manufacturer's software.

### Changes in 0.1.9

- SVG/SVGZ gains local gradient inheritance, repeat patterns, simple markers,
  symbols, more CSS selectors, text runs, text paths, Cyrillic, weight and slant.
  SMIL colors and key times use the same native renderer as previews.
  Local filters and masks support component transfer and additional blend
  modes. Large paths use an active edge list.
- Open WMF, EMF and selected EMF+ records through the native vector renderer.
  The application never hands an untrusted metafile to Windows playback.
- View ANI cursor sequences with per-step timing and ordering, MNG sequences
  and JNG stills with separate alpha. The native photo decoders handle their
  embedded PNG and JPEG data.
- Lottie shape layers use keyframes, easing, paths, gradients, parenting and
  nested compositions. The viewer recognizes JSON by content, Telegram TGS
  by its compressed payload and dotLottie by its manifest. Use **File → Open
  → Animation and stickers** for JSON. Setup leaves ordinary JSON documents
  unassociated.
- Explorer renders at the requested vector size. For a transparent first
  Lottie frame, it tries up to three independent samples. Playback reuses
  the parsed document and a bounded cache of embedded image assets.
  Archive entries stay in memory. The viewer runs no scripts or expressions
  and fetches no external fonts, images or web resources.

These readers implement subsets. SVG uses built-in Latin and Cyrillic glyphs.
Arbitrary fonts, complex shaping, full CSS, nested patterns, some filter
primitives and advanced SMIL timing are outside this release. Metafile support
covers common drawing, text and object records, selected EMF+ fills and paths
and a single DIB fallback. Complex clipping, printer operations, effects and
platform-dependent text metrics can differ. Unsupported records can leave
elements missing. MNG covers independent PNG/JNG layers. Delta-PNG and general
layer composition are unsupported. JNG uses 8-bit JPEG. Lottie supports common
2D shapes and embedded PNG/JPEG/WebP. Advanced mattes, effects, 3D, animated
text, complex path operations, interactive states and archive switching are
incomplete. A first frame does not guarantee complete playback or fidelity.

### Changes in 0.1.8

- Use **Page Up** and **Page Down** inside a multipage TIFF or BigTIFF.
  The title shows the current page. Left and Right still switch files.
  Reduced-resolution directories serve as zoom and Explorer previews.
- Large TIFF files can open through a read-only seekable reader. The
  initial view of images above 16 MiPixels uses a compatible overview or
  area reduction. Zooming reads intersecting source tiles or strips.
  Independent blocks can decode on up to four CPU threads.
- New layouts include signed integers, packed samples, 16/32/64-bit
  floating point, floating prediction, CIELab, CMYK with straight alpha,
  legacy LZW, SGILog grayscale and additional JPEG and subsampled YCbCr scans.
- GeoTIFF display shows a recognized EPSG identifier. For single-channel
  maps with a small overview the viewer estimates the display range from
  that level. Unspecified extra bands are ignored. GDAL no-data values
  can be transparent. Output is for visual inspection in BGRA8.
- Resource limits still apply. The reader accepts up to 1,024 directories,
  1,048,576 blocks and a 4 TiB logical source. A requested region needs
  to fit the work and raster budgets. Without a usable pyramid, decoding
  a very large source can exceed these limits. Some old JPEG layouts,
  LogLuv, arbitrary ink sets and damaged strips are unsupported. A legacy Deflate stream ending in
  a sync flush can display if it produces the exact raster size, even
  when no final checksum is available.
  CMYK uses an unprofiled conversion. There is no GIS reprojection.

### Changes in 0.1.7

- JPEG XL opens more photographic, floating-point and animated files.
  Independent coding groups, filter rows and spline rasterization can
  share work across CPU cores. Explorer can use a preview or a progressive
  level when it meets the requested resolution and aspect ratio.
- JPEG XR includes a CMYK display approximation, more quantizer layouts
  and associated alpha. Constant transform blocks skip the AC arithmetic.
- All decoding still runs in the native C++23 application and thumbnail
  provider. See the format notes below for remaining restrictions.

### Changes in 0.1.6

- The native HEVC decoder covers additional 8, 10 and 12-bit monochrome,
  4:2:0, 4:2:2 and 4:4:4 intra images, transform skip, transquant bypass,
  independent slices, tiles and wavefront rows. Support depends on the
  signalled tools. Dependent slices, multilayer HEVC, PCM, separate colour
  planes and combinations of tiles and wavefront rows remain unsupported.
- HEIF supports flat overlays of direct images, additional opacity and grid
  layouts, matching ICC profiles and selected phone gain-map containers.
  PQ and HLG are tone mapped for an 8-bit sRGB surface. The viewer converts
  supported Display P3 and BT.2020 primaries. Apple and Samsung gain maps
  retain their SDR base. Native HDR monitor output and reconstruction of
  gain-map highlights are outside this release.
- Selected nonfragmented HEVC tracks of independent intra pictures play
  with their sample timing. Inter prediction, auxiliary animated alpha and
  complex edit lists are unsupported. A supported primary image or first
  independent frame can still appear as a labelled HEIF poster.
- On seekable streams with a complete front index and a suitable direct
  thumbnail, Explorer reads the index and the selected item. Unsupported
  layouts use the existing bounded reader. A large master without a suitable
  preview can still exceed the shell budget.

### Changes in 0.1.5

- Native JPEG adds 8-bit and 12-bit arithmetic sequential and progressive
  coding and 12-bit Huffman DCT. Display output remains 8-bit per channel.
  Progressive reconstruction releases coefficients component by component.
  MPO, Ultra HDR JPEG and JPEG Motion Photo files show the primary still.
  Additional views, gain-map rendering and video playback are outside this scope.
- Abbreviated baseline AVI1 frames can use standard JPEG Huffman tables.
  Thumbnails read odd Exif directory offsets and signed orientation values
  in the valid range of 1 through 8.
- Explorer reads the APNG default image without decoding later frames.
  If playback fails, the viewer can show a labelled poster from intact IDAT.
  GIF can recover a first image after stray zero padding. Truncated animated
  WebP can play a prefix of complete frame chunks once as a partial image.
- Added selected OS/2 and RLE BMP and DIB layouts, AVIF YCgCo variants
  and SDR primary images in selected gain-map containers.
- Large DNGs without a usable JPEG preview can produce a reduced thumbnail
  directly from calibrated sensor samples, subject to a 32 Mi sample limit.
- Setup and the viewer recognize JIF, JFI, MPO, HIF and AVIFS. HIF and
  AVIFS use the existing HEIF and AVIF decoders with their profile limits.

### Changes in 0.1.4

- Standalone JPEG display and thumbnail extraction tolerate up to 64 KiB of
  padding between header segments before the first scan. Embedded JPEG
  streams remain strict. Reduced IDCT uses fixed-size kernels.
- AV1 accepts additional timing headers and operating points. Predictive AVIS
  handles temporal IDs and positive media edit rates from 1/16 through 16.
- JPEG XR adds fixed-point, half and single precision grayscale and RGB
  samples, selected alpha layouts and shifted chroma interpolation. The
  viewer displays linear values through an 8-bit sRGB transfer curve.
- SVG and SVGZ add local luminance and alpha masks, Gaussian blur approximation,
  drop shadows, offsets, color matrices, flood, merge and selected compositing.
  Effects use the requested raster size. Filter regions, color interpolation
  and object bounds are approximate. External resources and scripts remain disabled.
- Sony SRF and Sigma X3F can fit a monotone tone curve on top of the camera
  matrix. Held-out samples must show a meaningful improvement. Full resolution
  still comes from the sensor. Preview reads and allocations have been reduced.

### Changes in 0.1.3

- Large AVIS timelines retain the compressed source, reference pictures and a single
  pending frame. Added frame IDs, error-resilient prediction, forced segments,
  scaled references, nested spatial layers and normal-rate media edits.
- The JPEG XR reader supports unsigned 16-bit monochrome, RGB and alpha input
  converted to 8-bit display, selected subsampled streams and soft tile boundaries.
- SVG/SVGZ adds local use instances, shape clipping in user space, class and ID
  rules, focal radial gradients, repeating or reflecting gradients and alignment.
  At this stage scripts, remote resources, general text shaping, masks and filters were unavailable.
- On supported SRF and X3F cameras, small previews can calibrate a global color
  matrix. Full-resolution details come from the sensor. Color and exposure remain
  approximate. A separate reduced decoding path accelerates Explorer thumbnails.

### Changes in 0.1.2

- Large animated WebP files can keep compressed frames and decode them on demand.
  Explorer only needs the first frame.
- Added predictive AVIF variants with multiple tiles, segment maps, reference
  filter deltas, global motion and film grain. Some prediction modes and
  segment features remain unsupported. A poster can still be shown in that case.
- Sony DSC-F828 SRF and selected Sigma X3F sensor layouts use native decoding.
  Quattro lower-resolution color planes are interpolated. Color and exposure
  are approximate. Explorer can read bounded camera previews separately.
- SVG and gzip-compressed SVGZ support selected embedded PNG and JPEG images,
  simple Latin lettering, linear and centered radial gradients, motion paths,
  numeric animations and selected transforms.
  No script execution, external resources or general browser layout.
- JPEG XR adds separate and interleaved 8-bit alpha, selected tile layouts, orientation
  and window cropping.

### Native format reference

The viewer now plays supported AVIF sequences and reconstructs additional
enhancement layers. Automatic SIMD selection on AMD64 retains scalar paths
for older processors. Explorer uses reduced AVIF grids, selected camera
previews, size-specific SVG rasterization and indexed JPEG XR bands.

| Extensions | Scope |
|---|---|
| PCX, DCX | Packed, planar, palette and RLE data. First DCX page. |
| ICO, CUR, ICNS | Largest directory entry. ICO and CUR use PNG or uncompressed DIB with a mask or alpha. ICNS uses embedded PNG or JPEG 2000. Cursor hotspots have no effect on display. |
| DDS | First surface and highest resolution. Selected uncompressed, luminance, DX10 and BC1–BC7. |
| PBM, PGM, PPM, PNM, PAM, PFM | Netpbm P1–P7, up to 16 bits per integer sample. PFM grayscale and RGB, both byte orders, linear values mapped to the SDR display range. |
| QOI, FF, RAS | QOI, 16-bit farbfeld and Sun raster including byte runs. |
| SGI, RGB, RGBA, BW | SGI with an image header, planar or RLE, 8/16 bits per channel. Headerless buffers lack dimensions. |
| DIB | Standalone Windows bitmap information header and pixel data. |
| JPE, JFIF, J2C, JPC | JPEG and JPEG 2000 aliases. |
| AVIS | Same container decoder as AVIF with timed playback where available. |
| AV1, OBU, IVF | First displayed keyframe in a sized low-overhead AV1 stream or an AV01 IVF frame. |
| CRW | Selected Canon CIFF camera files. The three codebooks cover symbols observed in the test images. No headerless CHDK dumps. |
| MRW, SR2, RWL, ERF, MEF, 3FR | Selected Minolta, Sony, Leica, Epson, Mamiya and Hasselblad sensors. See the [camera profiles](../src/camera_profiles.inc). |
| SVG, SVGZ | Shapes, paths, transforms, flat paint and the subset described above. Stroke caps, joins and group opacity are approximate. |
| FITS, FIT, FTS | Uncompressed primary arrays, grayscale or three planes. 8/16/32/64-bit integer and 32/64-bit float. Min/max display stretch. |
| XBM, XPM | X bitmap and XPM2/3 pixmaps with hexadecimal colors, transparency and selected names. |
| JXR, WDP, HDP | JPEG XR, 8/16-bit grayscale or RGB. DC, LP, HP and flexbits. Spatial and indexed frequency ordering, all three overlap modes and selected tile and macroblock quantizers. 4:4:4, shifted or co-sited 4:2:0 and 4:2:2, including selected soft tiles. Additional linear fixed-point and float profiles are supported within coefficient bounds. Selected CMYK and CMYKDirect streams, including alpha, use an approximate ink conversion. Associated alpha is converted to straight alpha. For indexed streams large enough for the requested thumbnail, read only DC or DC plus LP at 1/16 or 1/4 size. |

These additions cover selected variants. No system image codec or external
converter is needed. HEIF and AVIF editing and re-encoding are out of scope.

### Changes in 0.1.0

- Exact area resampling for opaque thumbnails, shared x64 alpha detection,
  buffer reuse, smaller progressive JPEG coefficient storage, streamed
  PNG scanlines, faster DEFLATE copies and cache-friendly HEIF rotation.
- Native JPEG 2000 Part 1 for common 8-bit .jp2 and .j2k files. Supports
  unsigned grayscale, mapped RGB palettes and full-resolution RGB,
  reversible 5/3 and irreversible 9/7, LRCP and RLCP, aligned tiles,
  default precincts and standard MQ blocks up to 64 by 64. Other profiles,
  subsampling, nonzero origins and nondefault coding styles are outside
  this release. Thumbnails can omit high-frequency resolution levels.
- Progressive JPEG now accepts 16-bit quantization tables. Explorer
  handles large GIF application blocks. Complete scanlines from truncated
  interlaced GIF and Adam7 PNG are displayed progressively.
- Partial images can contain damaged pixels or missing areas. A fragmented
  resource strip can show a separately validated, matching-aspect embedded
  PNG labelled **[Embedded PNG - original damaged]**. This preview may
  differ from the original. No source bytes are changed.

### Changes in 0.0.9.1

- Open, drag and drop, Previous and Next now display standalone JPEGs
  that use zero fill before valid restart markers. The reader still
  verifies the restart interval and marker sequence.
- Manual navigation can show the complete rows of an interrupted image
  or a progressive image with a complete DC pass even when a later AC
  scan is damaged. **[Partial JPEG]** warns that some detail may be
  missing or corrupt. Timed slides keep strict JPEG validation.
- Explorer can produce thumbnails from the same surviving pixels using
  the reduced IDCT. The original orientation and work limits still apply.
  Embedded JPEG previews and TIFF segments retain strict validation.

### Changes in 0.0.9

Seven new file types work with Open, manual navigation, Properties,
checksums, optional associations and Explorer thumbnails.

| Type | Supported display path |
|---|---|
| PSD, PSB | Saved Photoshop composite. Bitmap, grayscale, indexed, RGB, CMYK or Lab. Raw, PackBits, ZIP and ZIP prediction within decoder budgets. A resource JPEG can supply a thumbnail independently of the composite. |
| EXR | Single-part scanline and tiled images. RGB, Y or one channel, optional alpha, unit sampling, half, float and unsigned samples. None, RLE, ZIPS, ZIP, PIZ and PXR24. Mipmap thumbnails can use lower levels. |
| HDR | Radiance RGBE and XYZE, flat, old-style runs and scanline RLE, both axis orders. |
| TGA | Truecolor, grayscale and color-mapped Targa, uncompressed or RLE, all four origins. |
| DPX | First image element, unsigned uncompressed RGB, RGBA, ABGR or luminance, 8/10/12/16-bit. |
| CIN | Interleaved Cineon film scans including 10-bit filled words. |

The table above records the original 0.0.9 support. See 0.2.1 and 0.2.2
for layer composition, additional codecs and optional HDR output.
Linear RGB uses the sRGB transfer curve clipped to display range. The
log film approximation uses reference black 95 and white 685 at ten bits.
Custom ICC printing remains outside the scope of this viewer. The decoded professional raster is limited to 64 Mi
pixels. Encoded viewer input is limited to 256 MiB. Additional per-codec
work limits apply, including 64 MiB per inflated ZIP block.

Large non-interlaced static PNGs can be viewed up to 64 Mi pixels
(65,536 per axis, 257 MiB of filtered data, 64 MiB encoded). Rows are
inflated with a sliding window. Shell reduction accumulates alpha-weighted
pixels without retaining the full raster. Existing controls, APNG,
interlaced PNG and damaged PNG recovery retain their separate limits.

The native HEIC reader also recognizes a secondary ISO tone map linked
to the SDR primary and its Apple HDR gain map. The viewer displays the
full SDR primary. For a primary over the shell pixel limit, a matching
HEIC preview at least 75% of the requested edge can be returned at its
own size when a full-sized preview is unavailable.

### Changes in 0.0.8.2

- Native development replaces embedded JPEGs for 28 additional tested RAW
  files. This includes Canon sRAW/mRAW, Nikon HE/HE* and compressed Fujifilm
  RAF. Resolution follows the camera recording mode and the active crop.
- Explorer can use reduced CRX tracks on supported EOS R8 and R5 Mark II
  images without a usable JPEG. Long GIFs use less memory for stored frames.
- The viewer can show intact GIF frames or complete rows from damaged
  non-interlaced 8-bit RGB/RGBA PNGs and still lossless WebP files. A
  **Partial** label warns that surviving pixels may also be corrupted.
  Recovery never writes to the original. A directly opened GIF with a
  readable header but no usable pixels offers Properties and Checksums.
  No thumbnail is generated when there is no readable image.

### Changes in 0.0.8.1

- COOLPIX JPEGs with nonstandard final fill bits, empty Exif directories
  and damaged optional JPEG thumbnails.
- Canon EOS 5DS and 5DS R full-resolution 14-bit CR2. For large
  CR2, NEF, NRW, ARW and PEF
  streams with known size up to 256 MiB, Explorer can read just the
  prefix containing the primary JPEG within the existing 64 MiB budget.
- Nikon D3 support for 12- and 14-bit NEF. Explorer can use a smaller
  embedded Nikon JPEG for suitable thumbnail sizes. The optional provider
  also registers on Classic Photo Viewer’s file class. Setup keeps existing
  third-party extension handlers. The portable viewer alone cannot install
  a thumbnail provider.
- Pentax K-3 Mark III multi-exposure PEF keeps the primary frame
  when additional exposures have the same dimensions.
- Additional camera profiles and packed Sony 12-bit and Fujifilm 14-bit
  layouts. If sensor decoding fails and a suitable camera JPEG exists,
  the title shows **[Camera JPEG preview]**. This can differ in resolution,
  framing and color from a developed sensor image. Small icons alone are
  insufficient. The file is always read-only.
- Added support for more DNG files from Pentax, Ricoh, YI and iPhone,
  including complete lossless JPEG code trees, single-plane CFA gain maps
  and post-demosaic radial vignette correction in supported layouts.
- Fixed the GIF end code at a dictionary width transition. GIF and WebP
  thumbnails can index up to 4,096 frames while decoding only the first.
- Indexed BMP, RLE4/RLE8, 16-bit RGB, bitfields and OS/2 core headers.
  Improved compatibility with HEIC parameter arrays and split AVIF property
  tables. Existing pixel, memory and coding-tool limits still apply.

### Camera RAW in 0.0.8

Open a supported file with the viewer, drag it onto the window or use the
normal folder navigation. Properties shows the sensor dimensions, bit depth,
camera model and color layout. The original file is opened read-only.

| Camera family | Extensions | Examples of supported data |
| --- | --- | --- |
| Canon | CR2, CR3 | Full-size Bayer, lossless JPEG slices, CRX lossless and three-level C-RAW |
| Nikon | NEF, NRW | Packed, uncompressed and supported differential encodings |
| Sony | ARW | Differential, block-compressed and tiled lossless JPEG, RX1RM3 4:2:2 |
| Fujifilm | RAF | Supported Bayer, X-Trans and Super CCD layouts |
| Olympus and OM System | ORF | Packed, interlaced and predictive encodings |
| Panasonic | RW2 | Supported version 4, 6 and 8 layouts |
| Pentax and compatible cameras | PEF | Packed or differential samples with fixed or camera tables |
| Samsung | SRW | Packed samples and supported predictive encodings including SRW3 |

The viewer develops sensor samples with native C++23 code. It uses nominal
camera levels and color matrices, white balance from supported metadata
or a daylight reference, linear interpolation and sRGB conversion. The
result can differ in brightness and color from the manufacturer's JPEG.
Independent tiles, components and rows can use up to four workers.

Support depends on the exact model, dimensions and encoding. See
[src/camera_profiles.inc](src/camera_profiles.inc), [src/cr2_profiles.inc](src/cr2_profiles.inc)
and [src/cr2.cpp](src/cr2.cpp) for the profile list. Other modes of those
cameras can be unsupported. Examples outside this scope include Nikon
TicoRAW and generic .raw files. The viewer never
silently substitutes a preview for an unsupported sensor image.

The regression corpus includes 100 distinct public samples per new extension.
Development-only reference tools and photographs are excluded from the
production source and binaries. Select the new extensions in Setup to add
file associations after an upgrade.

### Changes in 0.0.7.4

- Previous and Next cycle through the folder in both directions. Use the
  toolbar, Left and Right arrows, or Shift + mouse wheel. The wheel alone
  still zooms. Unreadable images are skipped. If no other photo can be
  opened, the current photo keeps its zoom and rotation.
- Opening an interrupted JPEG directly can show complete rows or an
  available progressive preview. The window title marks it as
  **[Partial JPEG]**. Missing data cannot be reconstructed.
  The viewer never changes the source.
- The Properties table scrolls in fixed-height rows, uses the Windows wheel
  setting and keeps the selected value when scrolling. Partial wheel movements
  accumulate until a full step is reached.
- Setup installs a small native removal tool. It no longer keeps a full copy
  of Setup or a separate ownership file in the installation folder.
- Windows can release an old, mapped thumbnail provider after the last host
  unloads it. Update and removal check the contents of legacy temporary files
  before cleaning up known provider copies.

### Changes in 0.0.7.3

- HEIC decoding reuses the eight HEVC coefficient scan orders. On larger
  images the viewer can use up to six threads for independent tiles and
  color conversion. The Explorer provider can borrow a free second slot
  without exceeding two active threads per host. An eligible embedded
  thumbnail still takes priority.
- Progressive JPEG files can contain an empty Huffman table segment
  immediately before DC refinement. The decoder accepts that sequence
  only where the scan uses raw bits. The same fix applies to thumbnails.
- The viewer repaints the maximized window and toolbar before opening
  the first photo, clearing stale button outlines during a slow load.

Run Setup to update the optional Explorer thumbnail provider. Existing
format selections and the installation folder are preserved on upgrade.

### HEIC compatibility in 0.0.7.2

Version 0.0.7.2 fixed iPhone photos that failed to open when the Apple HDR
gain map was stored as a separate grid of monochrome HEVC tiles. The
viewer, image properties and Explorer thumbnails validate the grid
descriptor, tile geometry, dependencies and channel layout before using
the SDR photograph. No additional HDR pixel buffer is allocated.

The viewer supports HEIC grids with a shared Display P3 profile. The HEVC decoder handles single-slice
IDR pictures with one wavefront (WPP) entropy stream per coding tree row.
It restores the row contexts, resets quantization prediction at row
boundaries and applies default or explicit intra scaling matrices from
the sequence or picture parameter set.

The viewer converts supported RGB matrix/TRC ICC profiles with D50 XYZ
connection space to sRGB. This includes the Apple Display P3 profile tested
with this release. The same transform runs on Explorer thumbnails. For
recognized Apple HDR gain maps with a direct or tiled monochrome HEVC image, the
viewer displays the base SDR photograph. It keeps straight transparency
separate from the HDR enhancement. Image orientation, the original HEIC
file and its embedded metadata are preserved.

This is SDR display. The viewer does not reconstruct HDR highlights from
the gain map. ICC LUT profiles and unrecognized auxiliary dependencies remain outside this release. A supported HEIF grid may contain many separate HEVC images.

### Digital Negative (DNG) in 0.0.7

The viewer decodes the sensor image in the primary TIFF directory or a
SubIFD. It does not substitute an embedded JPEG for the photograph.
The C++23 RAW pipeline runs inside the viewer and optional thumbnail DLL.
There is no runtime dependency on camera software or an external codec.

- Classic TIFF DNG 1.x, either byte order, unsigned 8–16 bit samples, strips
  or tiles, chunky layout. A 2 × 2 RGB Bayer mosaic, monochrome LinearRaw
  or three-channel LinearRaw is required.
- Uncompressed and packed samples, Deflate, TIFF LZW and PackBits. Horizontal
  prediction is available on 8- and 16-bit Deflate and LZW data. Supported
  SOF3 lossless JPEG uses one interleaved scan, equal sampling and predictors
  1–7. Selected 8-bit lossy JPEG LinearRaw tiles use baseline 4:4:4 YCbCr.
- Linearization tables, repeating black levels with row and column deltas,
  white levels, full-frame stage-two polynomial maps, ActiveArea, default
  crop rounded to pixels, and all eight TIFF orientations.
- Bilinear interpolation in linear light, AsShotNeutral white balance,
  calibration and color matrices with dual-illuminant interpolation where
  available, Bradford adaptation and baseline exposure. Output is 8-bit
  sRGB for viewing. Without a camera matrix the viewer uses linear RGB
  with available neutral gains. In-camera creative profiles, maker-specific
  tone curves and lens corrections can produce a different appearance.

Limits include 64 Mi sensor pixels, 96 Mi raw samples, 65,536 pixels per axis,
32 directories and 4,096 entries in total. Compressed blocks have separate
memory limits. Unsupported profiles include floating-point, planar layouts,
other CFA patterns, multiple primary sensor images, tiled JPEG XL, and
unhandled mandatory opcodes. Camera RAW profiles are handled separately.

Setup keeps prior association choices on upgrade. To add **.dng**, open
File associations in Setup, select the extension and apply the change.

### JPEG XL

Open raw codestreams, single jxlc boxes and ordered jxlp fragments.
The decoder supports Modular and VarDCT, progressive AC and selected LF
frames, common JPEG recompressions, noise synthesis, spline rendering,
resampling, orientation and selected extra channels including alpha and
spot color. Selected 8-bit CMYK layers are composited in ink space before
ICC v2 Lab conversion. Floating-point patch blending supports separate
alpha channels. Timed playback handles cropped frames, saved canvases and
common blend modes. The viewer does not export JPEG reconstruction data.

Display is 8-bit SDR. Supported floating-point samples include half and
single precision. Grayscale and RGB matrix/TRC profiles, custom gamma,
D65 sRGB, P3 and BT.2100 include conversion for supported inputs.
PQ and HLG use SDR tone mapping. Some high-precision blends and restoration
filters can differ from other decoders. Other complex ICC LUT profiles, arbitrary
quantization matrices, some patch blends, subsampled channels and certain
combinations of frame tools remain outside the supported subset.
Frame area is bounded to 32 Mi pixels, with an aggregate 64 Mi pixel
frame budget and up to 512 frames including references. Explorer uses
additional work limits. Properties report encoding, original bit depth,
dimensions, frame count and alpha.

Upgrading preserves existing associations. To add JPEG XL after upgrading,
open Setup, select **.jxl** in File associations and apply the change.

### AVIF

AVIF support includes the qualified AV1 still-image profiles at 8, 10 and
12 bits, monochrome and valid 4:2:0, 4:2:2 and 4:4:4 layouts, native
reconstruction and in-loop filters, super-resolution and film grain.
The container decoder handles direct images, flat grids with cropped edge
tiles, independent direct/grid straight-alpha layers, integral top-left
clean apertures, rotations and mirrors in the supported AVIF order.
Grid tiles are composed before chroma conversion; transparency is applied
before presentation transforms.

### AVIF scope and limits

The viewer plays supported nonfragmented AVIS tracks with synchronized
alpha, reference frames, compound prediction, overlapped motion compensation
and local warp. It ignores audio and depth tracks. Limits include 1,024
samples, 512 Mi pixels of playback work and 4 Mi pixels per predictive
frame. Unsupported cases include layered decoder models, reverse media edits,
fragmented tracks and arbitrary layer graphs. If only a poster or the base layer can be decoded, the viewer
labels that representation in the title.

Supported presentation modes include additional layered grids, matrix/TRC
ICC profiles and SDR conversion for selected PQ, HLG and linear material.
Complex LUT profiles and gain-map enhancement are outside this scope.

The parser and decoder apply checked arithmetic and bounded input, raster,
item-graph and cumulative tile-work limits. The 256 MiB input/BGRA limits
are admission limits, not a promise that total process memory stays below
256 MiB. Malformed or unsupported data produces an error, never a fabricated
image or an external-codec fallback.

## Viewing and inspection

The existing compact interface supports navigation, zoom, pan, in-memory
rotation, fullscreen and slideshow. Properties show available image and
camera metadata. CRC32, MD5, SHA-1, SHA-256 and SHA-512 are computed on
demand. Viewing and inspection do not rewrite the source image, its NTFS
streams or permissions.

## Installation for all users

Run **ClassicPhotoViewerSetup.exe**. It contains the viewer and the matching
native thumbnail provider and removal tool. Installation, updates and removal require administrator
approval. Setup has two pages.

1. **Installation folder** starts at `C:\Program Files\ClassicPhotoViewer` on a
   standard Windows system. Edit the path or use **Browse...** to select a
   dedicated local directory. Use a protected location where standard users
   cannot replace installed files. The folder is fixed for an existing install.
   Select **Windows thumbnails** independently of file associations.
2. **File associations** lists supported extensions one per row. All are
   checked on a new installation. Choose **Select all**, **Clear all**, or
   select individual extensions. **Back** retains your choices. **Install**
   registers the selected extensions for all users. **Cancel** leaves the
   installation unchanged. Clearing all file types still installs the viewer.

Windows decides which app opens each file type per user. Setup checks effective
defaults in the initiating account and opens Windows Settings for outstanding
choices. Use **Retry** to recheck the choices or **Cancel** to finish. Setup
does not edit protected default-app choices or deploy group policies.

An installed 0.0.5.1 viewer can migrate to the machine installation. The old
per-user copy is retired after a successful migration. Automatic migration
preserves the earlier association choice and leaves the new thumbnail component
off. Use Setup to enable it. Existing machine installations keep their folder
and selected extensions on update. The update also restores missing
components. There is no separate repair command.

Setup stores the installation inventory, including component hashes, under
`HKLM\Software\matedwq\ClassicPhotoViewer` in the `InstallState` value.
Upgrading an older installation migrates its validated `install-state.cpv`
and retires the old Setup copy if its identity still matches. Removing the
application removes the inventory. Use **Installed apps** in Windows Settings
or run `ClassicPhotoViewerUninstall.exe` from the installation folder.

Setup registers the optional thumbnail provider in the 64-bit machine registry
and preserves occupied handler slots. Existing user registrations can take
precedence over machine defaults. Explorer uses its standard thumbnail cache
and isolated COM hosting. No background service is installed.

For unattended deployment, run Setup in an elevated terminal with
`--install --quiet`. Optional parameters include `--directory "D:\Apps\ClassicPhotoViewer"`,
`--no-associations` and `--no-thumbnails`. For unattended removal, run
`ClassicPhotoViewerUninstall.exe --uninstall --quiet` as administrator. Quiet setup does not open Windows Settings.

Uninstall or component removal changes only owned files and registry values
whose identity still matches the installation record. Photos, unrelated data,
and files or values changed externally are preserved. If a host still has
the old provider mapped, Setup can move the verified old DLL to a private
folder and retry deletion after notifying the shell. Windows is asked to
remove a still-busy copy at restart. An exclusive lock that also blocks
renaming causes rollback. Close the application holding the lock and retry.
Setup does not terminate Explorer or a shared Windows surrogate.

The portable viewer still works alone. Launching it does not register file
associations or thumbnails, and a portable update replaces only its EXE.
Neither the thumbnail DLL nor Setup is a viewer runtime dependency.

## Native Explorer thumbnails

The thumbnail provider is first-party native C++23 code, statically linked to
the same maintained native codec implementation as the viewer. It reads the
stream supplied by Windows and returns a thumbnail bitmap. It does not use
WIC, an external production decoder, a custom thumbnail service or an
additional persistent background process.

Windows retains its normal isolated thumbnail-handler hosting, normally in
`dllhost.exe`, and its system thumbnail cache. The provider does not opt out of
isolation or create a second persistent cache. Windows controls when cached
thumbnails are reused and how they are displayed.

The provider preserves aspect ratio, supported orientation and transparency.
It applies native HEIF/AVIF presentation transforms and returns premultiplied
BGRA with the correct alpha declaration. It never enlarges the selected image;
the shorter dimension is rounded to an integer and no padding is added.
Thumbnail color follows the native decoder, including the supported HEIC
RGB matrix profiles and SDR base-image presentation.

### Thumbnail paths

| Image family | Extraction path |
| --- | --- |
| JPEG | Smallest suitable validated Exif JPEG preview, or the shared native JPEG decoder with IDCT reduction by 1, 2, 4 or 8. Progressive entropy scans and coefficients remain subject to the decoder's memory budget. |
| TIFF / BigTIFF | A suitable reduced-resolution image directory when present; otherwise the first native image within the raster budget. Orientation is applied once. |
| Still HEIC / HEIF | A suitable direct HEVC thumbnail item linked to the real primary image, with its own properties; otherwise bounded native primary decoding. |
| Camera RAW | Bounded in-camera JPEG, reduced EOS R8 CRX track or full sensor within the shell budget. Camera framing may differ from the developed image. |
| DNG | Validated JPEG preview in a reduced image directory with matching aspect and adequate dimensions, or the sensor image within the thumbnail budget. |
| JPEG XL | Suitable embedded preview or progressive LF level, otherwise the first displayed frame with orientation and alpha. |
| Still AVIF | A suitable direct AV1 thumbnail item through the maintained native item-graph decoder, including its supported alpha and transforms; otherwise bounded native primary decoding. |
| GIF / animated WebP | The first display frame, including the native canvas and transparency. No animation is played by the thumbnail provider. |
| APNG | Decode the standalone IDAT image without requiring later animation frames. |
| BMP / PNG / still WebP | Bounded native decoding followed by thumbnail resampling. |

Seekable TIFF streams can skip unselected data, with a 64 MiB read
budget. A selected source up to 64 MiPixels can be reduced directly
into an area-weighted thumbnail without allocating a full BGRA canvas.

A selected preview must meet the size rules above, fit the
limits and preserve displayed aspect within integral rounding. TIFF and
HEIF/AVIF thumbnail selection also require a valid alpha description compatible
with the primary image's alpha presence. Associated and unassociated TIFF
previews are interpreted through the native decoder. A preview's own supported
color and transforms are used; the primary item's properties are not silently
substituted. Unsupported preview structures leave a bounded primary path where
one is available.

Thumbnail associations cover the supported families and aliases: `.bmp`,
`.jpg`, `.jpeg`, `.jif`, `.jfi`, `.mpo`, `.png`, `.apng`, `.gif`, `.webp`, `.tif`, `.tiff`, `.btf`,
`.tf8`, `.bigtiff`, `.heic`, `.heif`, `.hif`, `.avif`, `.avifs`, `.jxl`, `.dng`, `.cr2`, `.cr3`, `.nef`, `.nrw`, `.arw`,
`.raf`, `.orf`, `.rw2`, `.pef`, `.srw`, `.srf`, `.x3f`, `.svg`, `.svgz`, `.wmf`, `.emf`, `.wmz`, `.emz`, `.cgm`, `.ani`, `.mng`, `.jng`, `.lottie`, `.tgs`, `.psd`, `.psb`, `.afdesign`, `.afpub`, `.procreate`, `.sai2`, `.miff`, `.cal`, `.cals`, `.qti`, `.qtif`, `.jps`, `.pns`, `.exr`, `.aces`, `.hdr`, `.rgbe`, `.xyze`, `.tga`, `.dpx`, `.cin`, `.dds`, `.ktx`, `.ktx2`, `.astc`, `.pvr`, `.pkm`, `.vtf`, `.blp`, `.wal`, `.wad` and `.basis`. An extension association does
not widen the decoder's supported profiles or permit malformed files.

### Thumbnail admission limits

Explorer and Quick Look can opt into sequential reads of validated plain rasters with up to 2³⁰ pixels and a maximum axis of 65,536. These requests read at most 512 KiB of raster data per batch. They can still exceed the host deadline on slow storage. The general limits below apply to ordinary decoding.

| Control | Limit |
| --- | --- |
| Encoded bytes read | 64 MiB (including RAW and Photoshop resource prefixes) |
| Selected decoded image or canvas | 16 Mi pixels, with either axis at most 65,536 |
| Coded JPEG, reduced professional or streamed PNG source, or an unselected primary described by metadata | 64 Mi pixels by default. Eligible single-scan baseline JPEGs can use the larger work budget. The selected raster must still fit after reduction or preview selection. |
| Cumulative decode work | 256 Mi pixel work units, including progressive scans and selected item dependencies |
| Output | Nonzero requested edge capped at 1,024 pixels; no source enlargement |
| APNG default image | At most 16 Mi pixels. |
| Per-host requests | Two active decoding threads, eight queued waiters and a five-second queue timeout |
| Cancellation/deadline | Cooperative checks, with a 15-second deadline from the COM request's entry |

A synchronous COM stream callback may reuse its suspended caller's slot
on the same thread. Nested callbacks are limited to 4 MiB each and four
stack frames including the original request.

The deadline is checked around native decoding and at stream, metadata and
resampling boundaries. It does not interrupt a codec in the middle of its
work, so it is not a hard 15-second wall-clock guarantee. Windows also controls
its extraction timeout and surrogate lifecycle.

These are admission and work limits, not an RSS ceiling. Decoder intermediates,
compressed input, animation storage and concurrent requests consume additional
memory. JPEG retains full-resolution progressive coefficients under its
existing 256 MiB combined allocation budget: a 48 MP progressive 4:2:0 image
can exceed that budget even when the output is reduced. A usable embedded
preview can avoid that path. Likewise, a large HEIF or AVIF image without
a suitable preview can exceed the 16 Mi-pixel selected-raster limit. Such a
file can open in the viewer while producing no thumbnail from this provider.

Malformed, unsupported or over-budget requests return an extraction failure
for Windows to handle. The provider does not fabricate a replacement image.
Source access is read-only: it does not rewrite the image, permissions or NTFS
alternate data streams, and it does not calculate the Properties checksums
during thumbnail extraction. These limits do not imply a measured latency or
memory result for a particular photo collection.

## Native updates

On Windows the **Update** button appears between **Benchmark** and **About**. Its native
dialog shows the running version and target architecture. The repository URL
uses the dialog background. Select the text or use the copy icon.
It does not navigate to a browser. Network access begins only after **Check
for updates**. The program checks published stable releases in this repository.

When no update is available, the result appears below **Check for updates**.
When a newer compatible release is available, **Download&Install** downloads
its native Setup package. The disabled gray caption and a small spinner mark
the transfer. After its SHA-256 and executable identity are verified, a green
check appears and the same button becomes **Reload**. The running application
is not replaced before Reload. After the installer confirms readiness, Reload
closes the viewer, applies the update with the stored installation choices,
and reopens the same photo, or an empty viewer if no photo was open. Failure
before readiness leaves the viewer open; a failed replacement or launch
restores the previous owned files.

## Display scaling and dialog layout

Update, About and both Setup pages use Segoe UI 9 pt, a single thin rule
under the heading and equal text buttons. The setup list shows how many of
the 17 extensions are selected. The application icon is in the title bar.

On supported Windows 10 and 11 systems the viewer and Setup request
per-monitor v2 DPI awareness. Controls and title icons adapt to monitor
changes. The toolbar and dialog symbols use 21 profiles prepared at build
time from C++ vector artwork. The viewer caches button states for the
current profile. Viewer, Update, About and Setup share a 50-size landscape
icon. Checksums and Properties retain their own symbols. At actual size
one image pixel still maps to one display pixel.

When a file cannot be opened, the viewer shows the message in the photo
area. Open or drop another photo to continue. Folder navigation skips
unreadable images quietly.

The JPEG decoder now uses sample replication for very narrow 4:2:0 chroma
rows (one or two samples) at full resolution. This matches the reference
decoder on narrow images while preserving interpolation for wider rows.

The viewer does
not require an external codec DLL, Python, PhotoViewer.dll or a build-machine
asset store.

## Build the self-contained source

Use CMake 3.24 or later. Build from the repository root or the matching platform source archive using a fresh build directory.

### Windows on ARM64

Use Windows 11 ARM64, the Visual Studio v143 C++ ARM64 tools and Windows SDK. The icon, controls and payload generators run during the build.

```powershell
cmake -S . -B build -T v143 -A ARM64
cmake --build build --config Release --parallel 2 --target ClassicPhotoViewerSetup ClassicPhotoDiagnostic
```

The binaries are in `build/Release`. The installer and updater select the ARM64-specific setup asset. The viewer and thumbnail provider retain their standard installed filenames.

### Apple silicon

Use Xcode with C++23 support and the macOS SDK. Build a single-architecture release and sign the nested extension before the outer bundle.

```sh
cmake -S . -B build -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4 --target ClassicPhotoViewer
app=build/ClassicPhotoViewer.app
ext="$app/Contents/PlugIns/ClassicPhotoThumbnail.appex"
codesign --force --sign - --entitlements ports/macos-arm64/thumbnail.entitlements "$ext"
codesign --force --sign - "$app"
codesign --verify --deep --strict "$app"
```

### Windows x64 (AMD64)

Use Visual Studio 2022 C++ tools with Windows SDK.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -T v143 -A x64
cmake --build build --config Release --parallel --target ClassicPhotoViewerSetup
```

The target builds these four components from the same clean source tree.

- `build/Release/ClassicPhotoViewer.exe` — standalone portable viewer.
- `build/Release/ClassicPhotoThumbnail.dll` — optional native Windows thumbnail
  provider.
- `build/Release/ClassicPhotoViewerUninstall.exe` — standalone native remover.
- `build/Release/ClassicPhotoViewerSetup.exe` — native installer embedding
  the other three components.

The build renders the landscape icon from C++ geometry into 50 losslessly
compressed RGBA sizes. The viewer and Setup embed the resulting resource.
The standalone icon generator is a build tool. Windows loads the requested
sizes directly, with system scaling for custom sizes outside the set.
This build targets AMD64 on Windows 10 and 11.
Building the binaries does not install or register the thumbnail provider.

The [stage 35 development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage35/1.3.0) retains the test suites, independent-oracle provenance,
reports and detailed scope documentation. Stable releases distribute installers and source code only. Use Windows Setup to manage the optional Explorer component and its registration.

Original project code is distributed under the included MIT license.

### JPEG XL numerical tables

The native C++ decoder implements JPEG XL in this project. The fixed AFV
basis and delta palette numbers specified by the format were transcribed
and reordered with reference to [jxl-oxide](
https://github.com/tirr-c/jxl-oxide/tree/672a9466247b5591097215ac64ecbe72c7ebc9a6/crates).
The reference decoder is not built or linked. The following MIT notice
accompanies those numeric tables.

> Permission is hereby granted, free of charge, to any
> person obtaining a copy of this software and associated
> documentation files (the "Software"), to deal in the
> Software without restriction, including without
> limitation the rights to use, copy, modify, merge,
> publish, distribute, sublicense, and/or sell copies of
> the Software, and to permit persons to whom the Software
> is furnished to do so, subject to the following
> conditions:
>
> The above copyright notice and this permission notice
> shall be included in all copies or substantial portions
> of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF
> ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED
> TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A
> PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT
> SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
> CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
> OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR
> IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
> DEALINGS IN THE SOFTWARE.

JPEG XL default resampling coefficients
--------------------------------------

The fixed default upsampling weights in src/jxl_display.cpp follow
ISO/IEC 18181-1, with numerical values from the JPEG XL Project
(image_metadata.cc, v0.11.2). The decoding implementation is native to
this project.

Copyright (c) the JPEG XL Project Authors.
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

3. Neither the name of the copyright holder nor the names of its
   contributors may be used to endorse or promote products derived from
   this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
