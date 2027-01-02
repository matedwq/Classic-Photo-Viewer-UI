# Classic Photo Viewer UI

A native C++23 photo viewer for Windows and Apple silicon Macs. Browse a folder of photos, play animated images, inspect camera files and read scanned documents in the same window. The viewer includes its own image decoders and can generate thumbnails for File Explorer and Finder.

## Download

| System | Installer | Thumbnails |
| --- | --- | --- |
| Windows 10 or 11 · x64 (AMD64, Intel or AMD) | [Windows x64 setup](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.7/ClassicPhotoViewerSetup.exe) | Optional File Explorer component |
| Windows 11 · ARM64 | [Windows ARM64 setup](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.7/ClassicPhotoViewerSetup-arm64.exe) | Optional File Explorer component |
| macOS 15 or later · Apple silicon (arm64) | [macOS installer](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.7/ClassicPhotoViewer-1.8.7-macOS-Apple-silicon-arm64.pkg) | Bundled Quick Look extension |

[Latest stable release and source packages](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/latest)

Choose the installer for your operating system and processor. On Windows, use Default Apps to choose which files open in the viewer. On macOS, the package installs the app in `/Applications`. The installers lack verified publisher signatures. The Mac app is ad hoc signed and has no Apple notarization, so Gatekeeper may block installation.

## What you can do

- **Browse photos.** Move through supported files in either direction, wrap around at the ends of a folder, zoom, pan, rotate the view and switch to full screen. On Windows, start a slideshow with **F5**.
- **Zoom into large photos.** For supported baseline and progressive JPEGs and large HEIC grids, the viewer reads source detail for the visible area while keeping the overview on screen.
- **Play animations.** Open GIF, APNG, animated WebP, animated JPEG XL and supported AVIF and HEIF sequences. SVGA playback supports embedded images, vector paths, clipping and alpha mattes in ZIP and compressed binary movies. Long GIF, APNG and WebP animations can play from compressed frames. Animated WebP can prepare up to three upcoming frame rectangles within a 12 MiB queue. On macOS the viewer prepares upcoming frames and suspends playback while the window is hidden. AVIF can animate transparency independently of the colour frames and keep the last visible mask while decoding hidden reference frames. The viewer also handles supported BPG, scanline and interlaced FLIF, SVG, SVGZ, Lottie, dotLottie, TGS, MNG, cursor and sprite animations. MNG supports stored objects, independent and shared clones, visibility changes and selected 8-bit PNG block deltas. JNG supports 8-bit and 12-bit JPEG colour streams, alpha and dual renditions. SVG supports local CSS keyframes, attribute selectors, text spans, chained colour filters, blur, alpha and luminance masks and local motion paths. Lottie supports tritone, tint, fill, blur and shadows. SVGA and dotLottie can load images inside nested package folders. SVG rendering works offline with scripts and external resource loading disabled.
- **Inspect camera images.** View supported sensor data, HEIC photos with depth or portrait masks, embedded previews, exposure settings and other available metadata. The viewer applies orientation and supported colour profiles and maps selected HDR images to SDR.
- **Read documents.** Turn pages independently of folder navigation. For supported PDF and XPS content, zooming redraws visible detail from the page description. A scan retains the resolution of its source pixels. Supported PDF features include embedded Cyrillic text, simple Type 3 vector glyphs, CalGray and CalRGB colours, indexed palettes and AES-256 revision 6 files that permit opening with an empty user password.
- **Check a file.** Open Properties or Checksums from the context menu. Calculate CRC32, MD5, SHA-1, SHA-256 and SHA-512 on demand. Viewing, rotating the view and inspecting a file leave the original unchanged.
- **Diagnose compatibility.** Use **File → Diagnostic** to test opening and thumbnail generation separately. Classic Photo Diagnostic 2 can also check the pages of supported documents or a full animation cycle. Its text report includes format details, thumbnail dimensions and source category, reduced JPEG scale when applicable, separate input and decoding timings, and process peak memory. It excludes file paths, names, embedded metadata and image contents. On Windows, select an individual file to identify known ECW v2/v3 and MrSID MG2/MG3 headers. Diagnostic reports these as unsupported. The viewer cannot display them or generate thumbnails.
- **Measure performance offline.** Benchmark opens on CPV-2 for comparison with previous releases. Select CPV-3 for photo decoding, thumbnails, GIF playback, HDR, RAW, vector rendering, first image and navigation. Run generates and compresses test data in memory. The window and reports show the instruction sets enabled for the run. Throughput uses GPix/s across both suites, including output pixels for thumbnails and each displayed animation frame. Compare scores within the same suite and settings. Lower latency in ms is better. Higher throughput and Overall scores are better.

## Controls

| Action | Windows | macOS |
| --- | --- | --- |
| Open a file | Ctrl+O | ⌘O |
| Previous or next file in the folder | ← / → or Shift+wheel | ← / → |
| Previous or next page or slice | Page Up / Page Down | Page Up / Page Down or Fn+↑ / Fn+↓ |
| Zoom in or out | Mouse wheel or keypad + / − | Pinch or ⌘+ / ⌘− |
| Fit in window / actual size | 0 / 1 | ⌘0 / ⌘1 |
| Full screen | F11 | ⌘F |
| Benchmark | F9 | ⌘B |

## Supported files

The [format registry](src/format_registry.hpp) lists **260 extensions** for opening files, including companion data files. Several extensions can refer to the same format. The tables list every registered extension once. The Windows file picker also accepts Lottie animation data in `.json`, compressed NIfTI volumes in `.nii.gz` and GIMP projects in `.xcf.gz` or `.xcf.bz2`.

### What to expect

- **Photos and animations.** Coverage depends on the codec profile, bit depth, frame dependencies and file integrity. The viewer can show complete rows from some damaged JPEG, PNG, TIFF and BigTIFF files. Some sequences yield only a poster or key frame. AV1 and camera frame support is for image inspection. The viewer does not provide general video playback.
- **RAW and layered artwork.** Camera model and compression determine whether the viewer can develop the sensor image or use an embedded preview. RAW colours are approximate. Design files may display a saved composite or preview. Layer effects, fonts, masks and vector filters can differ from the authoring application.
- **Documents and scientific data.** Page, slice and zoom support depends on the file layout. Comic books open as image pages. Medical images are for visual inspection only. Leica LIF planes use the original channel order. Keep ICS 1.0 headers and uncompressed IDS data in the same local folder with the same base name. Shell thumbnails require a self-contained file. Calendar files are outside the image format support.
- **Thumbnails.** The shell can use an embedded preview, a reduced decode, the first frame or the first page. It has stricter memory and work limits than the viewer, so some large files open without a shell thumbnail.

### Photos and web images

| Format or family | Extensions |
| --- | --- |
| JPEG, stereo pairs, camera thumbnails and Insta360 | `.jpg` `.jpeg` `.jpe` `.jfif` `.jif` `.jfi` `.mpo` `.jps` `.thm` `.insp` |
| PNG, animated PNG and stereo PNG | `.png` `.apng` `.pns` |
| GIF and WebP | `.gif` `.webp` |
| HEIF and HEIC | `.heif` `.heic` `.hif` `.heics` `.heifs` |
| AVC images and image sequences | `.avci` `.avcs` |
| AVIF stills and sequences | `.avif` `.avis` `.avifs` |
| JPEG XL and JPEG XR | `.jxl` `.jxr` `.wdp` `.hdp` |
| TIFF and BigTIFF | `.tif` `.tiff` `.btf` `.tf8` `.bigtiff` |
| Windows bitmaps | `.bmp` `.dib` |
| JPEG 2000, HTJ2K and Motion JPEG 2000 | `.jp2` `.j2k` `.j2c` `.jpc` `.jpx` `.jpf` `.jpm` `.jph` `.jhc` `.mj2` `.mjp2` |
| JPEG-LS and JPEG XS | `.jls` `.jxs` |
| BPG and FLIF | `.bpg` `.flif` |
| AV1 key frames in supported streams | `.av1` `.obu` `.ivf` |

JPEG support includes predictive lossless JPEG (SOF3). The viewer can show intact rows from damaged files. Apple CgBI PNG support covers non-interlaced 8-bit BGR and premultiplied BGRA images.

TIFF support includes strips and tiles, legacy ZIP, planar YCbCr, selected SGILog LogLuv and ThunderScan images, straight RGBA JPEG strips and selected old-style JPEG scans. Large, mostly empty single-strip LZW images can open as an overview with native-resolution detail on zoom. A broken fax scan may show gaps where lines could not be recovered.

AVCI still images and AVCS sequences support progressive 8-bit 4:2:0 pictures with square pixels, default scaling matrices and one or more ordered slices. The decoder reads CAVLC and CABAC, applies the display crop and honours supported colour information. AVCS can reconstruct preceding frames before a presentation edit. It supports subpixel motion and explicit luma and chroma weights with one active reference. High Profile CAVLC also supports 8×8 prediction and transforms. CABAC with 8×8 transforms, interlacing, B pictures, custom scaling lists and multiple active references remain unsupported.

HEIF can resolve a chain of compatible single-reference HEVC pictures. Timed AVIF can retain the last displayed colour or opacity while processing hidden AV1 references. VVC in HEIF supports single-layer IDR stills with one tile and one slice. The viewer and thumbnail decoder handle selected 8-bit and 10-bit monochrome, 4:2:0 and 4:4:4 pictures. Supported tools include rectangular splits, separate chroma trees, directional and matrix prediction, multiple reference lines, joint CbCr residuals, cross-component linear prediction, explicit multiple transform selection, per-group quantization changes, selected secondary transforms, deblocking, sample adaptive offsets and adaptive loop filtering. Inter pictures, multiple tiles and slices, scaling lists and some transform modes remain unsupported.

**Large and interrupted images.** TIFF and BigTIFF support NeXT two-bit grayscale and separate YCbCr strips and tiles. The viewer can read a narrow region of an uncompressed strip without buffering its full width. If the end of a file is missing, it can show complete rows shared by the required TIFF planes, whole tile rows in JPEG 2000, complete scanlines in Apple CgBI PNG and a lower-resolution preview from indexed JPEG XR frequency bands. Recovery depends on the intact headers and available pixels. It never changes the original file.

**Rive previews.** The viewer can draw the first artboard of selected RIVE 7 files and play the first linear animation, including selected nested artboards, time remapping and solo layers. Supported elements include paths, rectangles, ellipses, polygons, fills, gradients, strokes and animated transforms. The viewer can also show local PNG, JPEG and still WebP images and selected text runs using substitute glyphs. Interactive state machines, full layout, runtime bindings, original fonts, external assets and audio are outside this preview. Files that require those features can appear incomplete or fail to open.

HEIC and AVIF grids can reuse a tile in several positions. Supported HEIC images with associated alpha are converted to straight colour. Layered AVIF with a crop or mismatched colour and alpha previews requires both channels at the final resolution. Eligible progressive JPEG XL images can show an early pass while the viewer renders the full-quality result.

### Camera RAW and specialist cameras

The viewer develops supported camera files from the sensor data. It can show an embedded thumbnail while the full image loads. Support depends on the camera model, resolution and compression mode.

| Format or family | Extensions |
| --- | --- |
| Adobe Digital Negative and GoPro | `.dng` `.gpr` |
| Canon | `.crw` `.cr2` `.cr3` |
| Nikon | `.nef` `.nrw` |
| Sony | `.arw` `.arq` `.sr2` `.srf` |
| Fujifilm | `.raf` |
| Olympus and OM System | `.orf` `.ori` |
| Panasonic and Leica | `.rw2` `.raw` `.rwl` |
| Pentax and Samsung | `.pef` `.srw` |
| Sigma and Foveon | `.x3f` |
| Kodak | `.kdc` `.k25` `.dcr` `.dcs` `.drf` |
| Minolta and Epson | `.mrw` `.mdc` `.erf` |
| Hasselblad and Mamiya | `.3fr` `.fff` `.mef` |
| Phase One, Leaf and Sinar | `.iiq` `.mos` `.sti` |
| Capture One Enhanced Image Package | `.eip` |
| ARRI still frames and Casio QV | `.ari` `.cam` |

Supported sensor layouts include the Canon EOS R1, Nikon ZR, Sony ZV-E1, Panasonic TZ99, Leica C-Lux, M11 and Q2 Monochrom, and Hasselblad 907X with the CFV II 50C back. The viewer can develop square 14-bit Nikon Z7 II NEFs, Leica D-Lux 7 RWLs, Hasselblad X1D-50c FFFs, Canon EOS R50 CR3s and DJI Mavic 3 Pro DNGs with sector-padded tiles. Early Sony α7 IV and α7S III files with a placeholder model name require a matching internal camera ID, colour filter array and storage layout.

Small JPEG thumbnails can read several short Huffman codes at once and decode independent restart intervals in parallel. On macOS the viewer keeps a bounded list of nearby filenames and watches for changes while you navigate.

On compatible linear RGB DNGs such as Apple ProRAW, the viewer reads spatial profile gain tables, including the extended integer and floating-point tables, and the associated SDR tone curve. It uses camera calibration and the linear RIMM colour space. For compatible mobile profiles with highlight headroom and no SDR curve, the viewer estimates a display curve from the sensor samples. Supported Samsung Expert RAW captures can decode independent lossless JPEG restart intervals in parallel. The saved camera JPEG can still supply a fast thumbnail. RAW rendering is an interpretation of the sensor data and may differ from the camera processing.

The viewer can apply multiple RGB DNG gain maps in sequence, including channel-specific corrections before or after a supported geometric warp. DNG development supports row and column calibration, area-specific mapping tables and polynomials, trim bounds and selected fisheye corrections. Floating-point LinearRaw RGB can use 16-, 24- or 32-bit samples in interleaved or separate planes.

Canon CR3 and C-RAW support includes 32-bit and 64-bit chunk offsets and tracks in separate media boxes. The Nikon High Efficiency reader uses the slice height recorded by the camera. Sony lossless ARW can use independently indexed tiles. For selected 14-bit, four-channel Sony Pixel Shift ARQ files, the viewer reads the sensor in bands and keeps both green readings through normalisation. Compatible layouts include selected α1 and α1 II geometries. These require an assembled ARQ file.

DNG support includes Bayer and selected X-Trans mosaics, linear RGB stored in interleaved or separate planes, and lossless modular JPEG XL tiles. The viewer also handles selected 16-, 24- and 32-bit floating-point Bayer images, paired-row CinemaDNG and Sigma fp and fp L captures. Monochrome DNG processing can repair marked defective pixels from nearby measurements. The thumbnail reader can seek directly to a camera preview, including files whose directory is stored at the end. For large uncompressed DNGs without a preview it can sample aligned bands. For GoPro GPR thumbnails it reads the wavelet bands needed at the requested size.

On supported Bayer and X-Trans sensors the viewer uses measured green values to reduce false colour at edges. DNG processing can repair listed points and rectangular clusters before interpolation. On Bayer and linear RGB files it can apply channel tables, polynomials, row and column offsets and scales in the third opcode list. It honours the as-shot white point, checks camera calibration signatures and uses the profile exposure offset. For a near-neutral highlight with one clipped channel, the viewer can estimate that channel from the other two in both the full image and a sensor-derived thumbnail.

A Capture One EIP can display the original camera RAW named by its manifest. Capture One adjustments are not applied. Supported modes include packed Nikon NEFs, high-resolution Panasonic and Olympus captures and selected mobile DNG files from Apple and Samsung.

### Design, animation and icons

The viewer can combine supported layers and masks at document resolution, including tiled MediBang Paint drawings. A saved composite is the flattened image stored by the authoring application. A document preview may be smaller than the original. The window title distinguishes these sources when the viewer uses them. Support varies by blend mode, effect and file version.

| Format or family | Extensions |
| --- | --- |
| SVG and TinyVG | `.svg` `.svgz` `.tvg` |
| HP-GL plots and 2D DXF drawings | `.hpgl` `.plt` `.dxf` |
| Windows metafiles and CGM | `.wmf` `.emf` `.wmz` `.emz` `.cgm` |
| Vector animations and stickers | `.lottie` `.tgs` `.svga` `.riv` |
| MNG, JNG, Autodesk Animator and Amiga ANIM | `.mng` `.jng` `.fli` `.flc` `.anim` |
| Icons and cursors | `.ico` `.icns` `.cur` `.ani` |
| Adobe Photoshop | `.psd` `.psb` |
| GIMP, Krita and OpenRaster | `.xcf` `.xcfgz` `.xcfbz2` `.kra` `.ora` |
| X11 window dumps | `.xwd` |
| Sketch and Pixelmator | `.sketch` `.pxm` `.pxd` |
| Procreate, Clip Studio Paint and PaintTool SAI 2 | `.procreate` `.clip` `.sai2` |
| Affinity Photo, Designer and Publisher | `.afphoto` `.afdesign` `.afpub` |
| CorelDRAW, PHOTO-PAINT and PaintShop Pro | `.cdr` `.cpt` `.psp` `.pspimage` |
| MediBang Paint, Paint.NET and Aseprite | `.mdp` `.pdn` `.ase` `.aseprite` |
| GIMP brushes and patterns, Photoshop brushes | `.gbr` `.gih` `.pat` `.abr` |

Sketch supports selected artboards, free pages, rounded corners, solid borders, compound paths and local symbols. Original Pixelmator, Procreate and Clip Studio projects support selected bitmap stacks with clipping. Pixelmator Pro can use selected local vector layers if a saved preview is missing. Affinity supports selected gradients and clipped curves. CorelDRAW can preview selected transformed paths, fills and strokes. Complex designs may need a saved page image. PaintTool SAI 2 supports unprotected DPCM paint layers, stored composites and JSSF previews. SAI 1 files are unsupported.

The viewer can draw selected Affinity curves with solid strokes and clipping, Sketch Bézier paths, local symbols, gradients and single-style text. It can also render selected CorelDRAW curves and outlines. Linked effects may be missing from a reconstructed page. Text uses the viewer’s built-in glyphs and may differ from the original typeface. The viewer also supports selected Photoshop exposure and global hue, saturation and lightness adjustments, CLIP group blending, monochrome Procreate masks and multi-block Pixelmator bitmap layers.

Photoshop layer rendering includes CMYK and Lab channels at 8 or 16 bits and grayscale or RGB at 32 bits. It can render selected channel mixers, CMYK corrections and grayscale duotone proofs. Krita support includes paint and vector clones, solid generators and local SVG shapes with grouped clips and dense gradients, alongside high-precision Krita and GIMP layers. Fonts, colour profiles, adjustments and effects can differ from the authoring application.

### Colour and HDR

The viewer reads embedded RGB and grayscale profiles and supports CMYK printer profiles with compatible lookup tables in JPEG, TIFF, JPEG XR and boxed JPEG 2000 images. Without a usable ink profile, colours are approximate. Supported Ultra HDR JPEG gain maps and PQ or HLG images can use a linear HDR surface when the display and operating system allow it. ISO 21496-1 gain maps can apply separate channel gains in the alternate image’s colour space when it carries a compatible ICC matrix. HDR mode supports selected JPEG XT residual streams and straight 8-bit alpha. Unsupported enhancements use the SDR base where available. SDR output and thumbnails are available on standard displays. OpenEXR can use the saved chromaticities and white point.

### HDR, film and textures

| Format or family | Extensions |
| --- | --- |
| OpenEXR and ACES | `.exr` `.aces` |
| Radiance and Softimage PIC | `.hdr` `.rgbe` `.xyze` `.pic` |
| DPX, Cineon, Wavefront and RPF | `.dpx` `.cin` `.rla` `.rpf` |
| Targa | `.tga` `.vda` `.icb` `.vst` |
| DirectDraw, Khronos and Basis Universal | `.dds` `.ktx` `.ktx2` `.basis` |
| ASTC, PowerVR and Ericsson textures | `.astc` `.pvr` `.pkm` |
| Game textures and asset containers | `.vtf` `.blp` `.wal` `.wad` |

### Documents, comics and scans

| Format or family | Extensions |
| --- | --- |
| PDF, DjVu and IW44 | `.pdf` `.djvu` `.djv` `.iw44` |
| XPS and OpenXPS | `.xps` `.oxps` |
| PostScript, EPS and Illustrator | `.ps` `.eps` `.epsf` `.ai` |
| Comic books and FictionBook | `.cbz` `.cbr` `.fb2` |
| CALS, fax, JBIG and JBIG2 | `.cal` `.cals` `.fax` `.g3` `.jbg` `.jbig` `.jb2` `.jbig2` |

Use **Page Up** and **Page Down** to turn pages. The arrow keys and navigation buttons open the previous or next supported file. During zoom, a page can stay visible while the viewer redraws the visible region from its drawing commands. The resolution of a scan depends on the original pixels.

PDF pages can mix inline raster images, vector graphics and text. PostScript files can use explicit page records or top-level showpage commands. The viewer can also display standalone XPS FixedPage XML with local drawing resources.

For PDF text that requests Helvetica without embedding it, the viewer can draw a built-in proportional vector substitute for supported letters, digits and symbols. Its shapes and weights may differ from the original typeface.

The document renderer supports selected embedded fonts, Windows and Mac Cyrillic, CP866, ISO-8859-5, KOI8-R and KOI8-U, axial and nested radial gradients, PostScript shading and multi-part dash patterns. PDF pages can reuse image objects and apply alpha and luminosity masks. XPS can resolve nested resource dictionaries, named transforms and clips, and solid or gradient path opacity masks. DjVu pages can share decoded symbol dictionaries. Drawing previews include EMF triangle gradients and alpha-blended bitmaps, WMF polygons and bitmap placement, DXF transparency, Unicode escapes and dashed hatches. Complex typography, colour management, transparency groups and some CAD patterns may look different from the source application.

### Scientific and medical images

| Format or family | Extensions |
| --- | --- |
| DICOM and ACR-NEMA | `.dcm` `.dicom` `.ima` `.acr` |
| NIfTI, Analyze, PDS and NRRD | `.nii` `.img` `.nrrd` |
| MRC volumes and stacks | `.mrc` `.mrcs` `.map` |
| Progressive Graphics File and WSQ grayscale | `.pgf` `.wsq` |
| Image Cytometry Standard and Leica microscopy | `.ics` `.ids` `.lif` |
| NITF raster segments | `.ntf` `.nitf` |
| Nikon and Zeiss microscopy, Aperio slides | `.nd2` `.czi` `.lsm` `.svs` |
| FITS, XISF and GeoTIFF | `.fits` `.fit` `.fts` `.xisf` `.geotiff` `.geotif` |
| Netpbm, portable float maps and PGX | `.pbm` `.pgm` `.ppm` `.pnm` `.pam` `.pfm` `.pgx` |

The viewer identifies DICOM objects without image pixels separately from decoding failures. It can follow a frame boundary split between two fragments and read JPEG-LS scans that declare the line count after the first scan. It supports selected lossless JPEG RGB frames, tiled FITS cubes with additional unit-tile axes and legacy XISF UInt16 attachments with matching FITS dimensions. NITF support includes selected T.4, tiled JPEG, masked JPEG and single-block M8 JPEG 2000 imagery. FITS supports integer HCOMPRESS tiles. XISF can read individual volume slices from unshuffled compressed subblocks. The viewer is intended for visual inspection only and has no medical certification.

Use **Page Up** and **Page Down** to browse slices in supported volumes, including spectral FITS cubes and XISF arrays. The viewer reads large Nikon ND2 stacks one plane at a time from disk. Nikon ND2 supports legacy JPEG 2000 stacks, XML and binary attributes, and selected uncompressed or lossless zlib planes. Colour camera images and separate grayscale acquisition channels are shown as pages. Instrument overlays and acquisition settings remain outside the image.

FITS support includes selected tiled Rice spectra, PLIO masks and quantized floating-point data. XISF supports monolithic grayscale and RGB images, complex sample magnitudes, and inline, embedded or attached pixels. Selected DICOM transfer syntaxes include JPEG-LS with windowing, JPEG XL, per-frame Deflate and RLE. Medical images are for visual reference only.

### Other raster and legacy formats

| Format or family | Extensions |
| --- | --- |
| Seattle FilmWorks and Structured Fax File | `.sfw` `.sff` |
| QOI, QOIR, farbfeld and MIFF | `.qoi` `.qoir` `.ff` `.miff` |
| Paintbrush and multipage Paintbrush | `.pcx` `.dcx` |
| Sun raster and SGI | `.ras` `.sun` `.sgi` `.rgb` `.rgba` `.bw` |
| X bitmap, X pixmap and SIXEL | `.xbm` `.xpm` `.six` `.sixel` |
| Kodak Photo CD and FlashPix | `.pcd` `.fpx` |
| QuickDraw, MacPaint and QuickTime stills | `.pict` `.pct` `.mac` `.macp` `.qtif` `.qti` |
| Amiga and IFF bitmaps | `.iff` `.ilbm` `.lbm` |
| Wireless and Nokia bitmaps | `.wbmp` `.wbm` `.otb` |
| WordPerfect, Dr. Halo, Khoros and XV thumbnails | `.wpg` `.cut` `.viff` `.xv` |

For DNG files with compatible three-channel calibration, the viewer uses the camera’s forward matrices to map white-balanced sensor data to display colour. It supports ICC matrix profiles and selected RGB and CMYK lookup tables. OpenEXR colour conversion recognises ACES AP0, ACEScg, linear P3 and Rec. 2020. Selected JPEG XT streams can combine residual data with a straight or premultiplied opacity plane.

Kodak DC25 K25 files use sensor data for display and for thumbnails larger than the camera preview. A valid camera preview can guide the colour matrix and per-channel response of Kodak DC25 and Sigma Quattro images. The viewer checks the correction on separate image regions and preserves sensor detail. Supported Sigma Quattro layouts use sensor margins to estimate black levels and local gradients to reconstruct masked sites. Camera colour remains approximate. HEICS and HEIFS use the same decoding rules as HEIC and HEIF sequences. The viewer reconstructs supported predicted stills and single-reference bursts, including mixed intra and inter blocks. It respects clean apertures, rotations and reflections when zooming in on supported tiled images. Supported edits include reverse segments, leading holds and truncated repeats. The viewer reads QOIR tiles, the first supported Seattle FilmWorks image and monochrome SFF fax pages. HP-GL and ASCII DXF support basic 2D geometry. DXF includes simple annotations, dimension blocks, hatch boundaries, solid fills with holes and multiple inserts. CAD fonts, patterned fills, Civil 3D objects and 3D projection are limited. Check drawings in their original design software before relying on measurements.

JPEG can define image height after its first scan. Supported TIFF variants include packed RGB and RGBA, CIELab and ICCLab with unassociated alpha, and default 8-bit ITULab. The viewer recognises short OS/2 DIB headers and can read complete WebP images with interrupted trailing metadata.

Large non-interlaced PNG images can open with a 4,096-pixel overview. Zoom reads the original pixels for the visible area. Limits include 134,217,728 pixels and 65,536 per side. Images with complex detail can take longer to refine.

Some incomplete JPEG, JPEG 2000, WebP, PNG, BMP and AVIF files can display the surviving pixels and a thumbnail. JPEG 2000 recovery may show a reduced image or approximate colours when a palette is missing. Partial recovery leaves the original file untouched. Missing colour palettes can limit recovered bitmap fragments to a greyscale view. When independent AVIF files are joined together, the viewer opens the first image.

## Resources

[Build instructions](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/archive/docs/RELEASE_1.8.7_README.md#build-the-self-contained-source) · [Test results and format limitations](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/stage92-1.8.7/docs/STAGE_92.md) · [License](LICENSE)
