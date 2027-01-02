# Classic Photo Viewer UI 1.8.7

Native C++23 photo viewer by **matedwq**. [Download 1.8.7 Stable](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.8.7) · [Roadmap](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/archive/docs/ROADMAP_AFTER_1.8.0.md) · [Qualification and limitations](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/stage92-1.8.7/docs/STAGE_92.md)

**Measure performance offline.** Benchmark opens on CPV-2 for comparison with previous releases. Select CPV-3 for photo decoding, thumbnails, GIF playback, HDR, RAW, vector rendering, first image and navigation. Run generates and compresses test data in memory. The window and reports show the instruction sets enabled for the run. Throughput uses GPix/s across both suites, including output pixels for thumbnails and each displayed animation frame. Compare scores within the same suite and settings. Lower latency in ms is better. Higher throughput and Overall scores are better.

| System and architecture | Download | Integration |
| --- | --- | --- |
| Windows 10/11 x64 (AMD64), Intel or AMD | [Setup · Windows-x64-AMD64](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.7/ClassicPhotoViewerSetup.exe) | Optional Explorer thumbnails |
| Windows 11 ARM64 | [Setup · Windows-ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.7/ClassicPhotoViewerSetup-arm64.exe) | Optional Explorer thumbnails |
| macOS 15+ on Apple silicon (arm64) | [Installer · macOS arm64](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.7/ClassicPhotoViewer-1.8.7-macOS-Apple-silicon-arm64.pkg) | Bundled Quick Look extension |

Choose the installer for your OS architecture. Stable downloads include one installer and one source package for each target. Windows keeps the setup filenames expected by the built-in updater. Explorer thumbnails remain an optional setup component. Existing installations keep their component choices during updates.

The macOS installer places ClassicPhotoViewer.app and its Quick Look extension in /Applications. The package is unsigned. The app has an ad hoc signature without Apple notarization. Gatekeeper may block installation and Finder integration depends on macOS policy. The Windows setup, registry, Explorer, updater and dialog descriptions in the manual apply to Windows.

## Documents and animations

The print readers recognise explicit CP866, Windows and Mac Cyrillic and KOI8-R/U encodings. XPS supports named transforms, clips and gradient path masks. Drawing preview features include DXF transparency and mixed bitmap and vector content in EMF and WMF.

Use Page Up and Page Down for pages and the arrow buttons for neighbouring files. On supported pages the viewer keeps the current image visible during zoom while it renders detail from the page description. PDFs that allow reading with an empty user password support the Standard R3 and AES-256 R6 handlers. The reader can render indexed CalRGB and CalGray scans. PDF rendering supports shared images, alpha and luminosity soft masks, selected embedded fonts, text opacities and stitched axial and nested radial gradients. PostScript and EPS support inline shading dictionaries. XPS paths support solid and gradient brushes, nested package dictionaries and solid opacity masks. The viewer recognises explicit Windows Cyrillic text encodings in print files and metafiles. DjVu pages can reuse a shared symbol dictionary. Drawing previews support dashed DXF hatch patterns, compound WMF polygons and EMF triangle gradients. Complex scripts, some masks and advanced print features may differ from the original.

Long GIF, APNG and animated WebP files can play from compressed frames. The viewer decodes later frames on demand and preserves the last picture if a damaged frame stops playback. Individual image, file and frame-count limits still apply. On macOS a dedicated timer wakes the AppKit run loop for playback. The viewer prepares up to three upcoming frames when there is room. It suspends playback while the window is hidden. Short Lottie and TGS animations can reuse a complete loop.

The viewer plays supported scanline and interlaced FLIF files, including palettes, ColorBuckets, repeated frames and FrameLookback. It keeps source precision through reconstruction and rounds to 8-bit channels for display. The FLIF decoder limits an animation to 1,024 frames and 16,777,216 pixels across all frames.

BPG playback supports single-reference prediction with IDR and CRA refresh frames, separate alpha, wavefront decoding and per-frame timing. MNG playback handles bounded loops, stored objects, independent and shared clones, object renumbering, visibility changes, signed positions, clipping and selected 8-bit PNG block deltas. JNG supports both 8-bit and 12-bit JPEG colour streams, including dual renditions and a high-precision colour path for 12-bit data within the working memory budget. Some formats or object operations allow only a still preview.

SVG and SVGZ run offline with scripts and remote resources disabled. The renderer supports local CSS variables, attribute selectors, chained CSS colour adjustments and blur, grouped keyframes, timing curves, text spans, small capitals, local motion paths with timed key points, alpha and linear-light luminance masks, selected colour blend filters and SMIL timing with paced numeric values. Complex selectors, text shaping and filters have limits. Lottie, dotLottie and TGS support independent easing for vector components, selected shape repeaters, tint, tritone, fill, blur and shadows. SVGA (`.svga`) supports local ZIP and compressed binary movies with raster and vector layers, paths and alpha mattes. Audio and external assets are excluded. SVGA and dotLottie can read images from nested folders inside the package. dotLottie can select the active animation and follow its loop setting.

## Scientific images and textures

Open Nikon ND2 microscopy stacks directly from disk, loading only the selected plane. Browse the frames and channels with Page Up and Page Down. The viewer reads legacy JPEG 2000 stacks, uncompressed planes and lossless zlib frames with XML or binary attributes. Separate acquisition channels appear as grayscale pages. Colour camera planes use their stored BGR values. The viewer does not reproduce instrument-specific overlays or calibrated scientific displays.

Open monolithic XISF 1.0 grayscale and RGB images with inline, embedded or attached samples and page through multidimensional arrays. LZ4, LZ4HC, zlib and Zstandard blocks can use byte shuffling and multiple subblocks. Shell thumbnails can read uncompressed single-plane UInt16 grayscale attachments in strips or use a stored preview. Large files and individual planes remain subject to memory and pixel limits. Inspect complex XISF magnitudes, tiled FITS spectra, PLIO masks, selected Rice-compressed floating point images, spectral FITS planes, selected tiled FITS cubes, NIfTI RGB and RGBA vectors and complex BGR microscope subblocks. JPEG-LS includes integral component subsampling with separate or line-interleaved scans. Grayscale JPEG-LS in DICOM retains the stored sample precision for windowing. The viewer is intended for visual reference and has no diagnostic certification.

The viewer identifies DICOM objects without image pixels separately from decoding failures. It can follow a frame boundary split between two fragments and read JPEG-LS scans that declare the line count after the first scan. It supports selected lossless JPEG RGB frames, tiled FITS cubes with additional unit-tile axes and legacy XISF UInt16 attachments with matching FITS dimensions. NITF support includes selected T.4, tiled JPEG, masked JPEG and single-block M8 JPEG 2000 imagery. FITS supports integer HCOMPRESS tiles. XISF can read individual volume slices from unshuffled compressed subblocks. The viewer is intended for visual inspection only and has no medical certification.

Texture support includes signed normalized DDS and KTX2 channels, ASTC 3D slices in KTX2 and Basis images with different mip chains. The reader also handles DXT2 and DXT4 alpha, and can identify a direct ASTC level from a KTX2 data format descriptor.

Leica LIF supports uncompressed, separately addressable acquisition planes. Image Cytometry Standard files support local same-stem ICS 1.0 and IDS pairs and single-file ICS 2.0 with raw or gzip samples. Only a self-contained file can produce a thumbnail in an isolated stream. The viewer ignores paths in metadata.

NITF 2.0, NITF 2.1 and NSIF 1.0 support selected image segments. PGF supports non-ROI grayscale and RGB wavelet pyramids. WSQ supports the odd-length symmetric filter bank for grayscale display. This viewer has no biometric identification functions. JPEG AI, ECW and MrSID remain unsupported.

DICOM supports single-channel lossless predictive JPEG, selected JPEG XL frames, per-frame Deflate, RLE palette images and segmented colour lookup tables. The viewer is intended for inspection only. It is unsuitable for clinical diagnosis. DDS integer surfaces and signed or unsigned KTX RGB layouts are displayed as 8-bit colour.

## Layered artwork

The viewer can combine supported layers in Photoshop, MediBang Paint (.mdp), Krita, OpenRaster, Paint.NET, GIMP and Aseprite files. A saved merged image or a smaller preview may be the only usable representation of a document. The window title identifies these alternatives. Viewing does not modify the original artwork.

The viewer can draw selected Affinity curves with solid strokes and clipping, Sketch Bézier paths, local symbols, gradients and single-style text. It can also render selected CorelDRAW curves and outlines. Linked effects may be missing from a reconstructed page. Text uses the viewer’s built-in glyphs and may differ from the original typeface. The viewer also supports selected Photoshop exposure and global hue, saturation and lightness adjustments, CLIP group blending, monochrome Procreate masks and multi-block Pixelmator bitmap layers.

The viewer also reads X11 window dumps (.xwd) and GIMP projects compressed with gzip or bzip2. Photoshop and PSB support includes selected channel mixers, CMYK adjustments, master hue and saturation adjustments, duotone proofs, curves, masks and effects. Krita projects can use local SVG shapes with grouped clips and dense gradients, clones and solid generators. Procreate, Clip Studio Paint and original Pixelmator files support selected clipping stacks. Affinity supports selected curves with clipped children. CorelDRAW can show selected transformed paths and strokes as a partial preview. Sketch can render simple artboards and free pages with bitmaps, rounded rectangles, borders, ellipses, cubic paths and selected local symbols. Single-file .pxd can use a saved preview or selected local vector layers. PaintTool SAI 2 supports selected unprotected DPCM paint layers, a stored composite and JSSF thumbnails. Original SAI 1 projects are unsupported. The viewer cannot reconstruct every adjustment, mask, blend mode or text effect.

## Camera, image and drawing support

Small JPEG thumbnails can read several short Huffman codes at once and decode independent restart intervals in parallel. On macOS the viewer keeps a bounded list of nearby filenames and watches for changes while you navigate.

On compatible linear RGB DNGs such as Apple ProRAW, the viewer reads spatial profile gain tables, including the extended integer and floating-point tables, and the associated SDR tone curve. It uses camera calibration and the linear RIMM colour space. For compatible mobile profiles with highlight headroom and no SDR curve, the viewer estimates a display curve from the sensor samples. Supported Samsung Expert RAW captures can decode independent lossless JPEG restart intervals in parallel. The saved camera JPEG can still supply a fast thumbnail. RAW rendering is an interpretation of the sensor data and may differ from the camera processing.

The viewer can apply multiple RGB DNG gain maps in sequence, including channel-specific corrections before or after a supported geometric warp. DNG development supports row and column calibration, area-specific mapping tables and polynomials, trim bounds and selected fisheye corrections. Floating-point LinearRaw RGB can use 16-, 24- or 32-bit samples in interleaved or separate planes. Animated WebP playback prepares independent frame rectangles ahead of presentation, with a bounded memory budget.

On supported Bayer and X-Trans sensors the viewer uses measured green values to reduce false colour at edges. DNG processing can repair listed points and rectangular clusters before interpolation. On Bayer and linear RGB files it can apply channel tables, polynomials, row and column offsets and scales in the third opcode list. It honours the as-shot white point, checks camera calibration signatures and uses the profile exposure offset. For a near-neutral highlight with one clipped channel, the viewer can estimate that channel from the other two in both the full image and a sensor-derived thumbnail.

For calibrated three-channel DNGs, the viewer applies valid forward matrices in white-balanced camera space. The ICC reader selects perceptual, media-relative or saturation tables when available. Display P3, Rec. 2020 and scene-linear EXR inputs are converted for the display. Supported JPEG XT residual streams can include an independent straight or premultiplied 8-bit opacity plane.

Kodak DC25 K25 files use the sensor samples for display. A valid camera preview can guide a global colour matrix and bounded tone curves. Sigma Quattro development accounts for masked columns and attenuated sensor sites on recognised layouts. Per-channel tone correction is checked on separate patches before use. Camera colours remain approximate. HEICS and HEIFS use the same decoding rules as HEIC and HEIF sequences. The viewer reconstructs supported predicted stills from the linked HEVC image. Single-reference HEVC sequences support mixed intra and inter blocks, fractional motion, residual transforms, deblocking and sample adaptive offsets. Supported edits include reverse segments, leading holds and truncated repeats. The viewer reads QOIR tiles, the first supported Seattle FilmWorks image and monochrome SFF fax pages. HP-GL and ASCII DXF support basic 2D geometry. DXF includes simple annotations, dimension blocks, hatch boundaries, solid fills with holes and multiple inserts. CAD fonts, patterned fills, Civil 3D objects and 3D projection are limited. Check drawings in their original design software before relying on measurements.

## Photo compatibility and diagnostics

Diagnostic reports separate input reading from viewer decoding and thumbnail generation. Successful thumbnail requests include output dimensions, a source category and any reduced JPEG scale. The report can distinguish saved design composites, partial images, embedded previews and first frames. It excludes file names, paths and image contents.

The viewer reads supported predictive lossless JPEG (SOF3) images and additional TIFF layouts, including legacy ZIP, planar YCbCr, straight RGBA JPEG strips and selected old-style JPEG scans. A damaged JPEG can display its intact rows. Unsupported layouts or missing image data can still prevent a full view.

AVCI still images and AVCS sequences support progressive 8-bit 4:2:0 pictures with square pixels, default scaling matrices and one or more ordered slices. The decoder reads CAVLC and CABAC, applies the display crop and honours supported colour information. AVCS can reconstruct preceding frames before a presentation edit. It supports subpixel motion and explicit luma and chroma weights with one active reference. High Profile CAVLC also supports 8×8 prediction and transforms. CABAC with 8×8 transforms, interlacing, B pictures, custom scaling lists and multiple active references remain unsupported.

HEIF can resolve a chain of compatible single-reference HEVC pictures. Timed AVIF can retain the last displayed colour or opacity while processing hidden AV1 references. VVC in HEIF supports single-layer IDR stills with one tile and one slice. The viewer and thumbnail decoder handle selected 8-bit and 10-bit monochrome, 4:2:0 and 4:4:4 pictures. Supported tools include rectangular splits, separate chroma trees, directional and matrix prediction, multiple reference lines, joint CbCr residuals, cross-component linear prediction, explicit multiple transform selection, per-group quantization changes, selected secondary transforms, deblocking, sample adaptive offsets and adaptive loop filtering. Inter pictures, multiple tiles and slices, scaling lists and some transform modes remain unsupported.

**Large and interrupted images.** TIFF and BigTIFF support NeXT two-bit grayscale and separate YCbCr strips and tiles. The viewer can read a narrow region of an uncompressed strip without buffering its full width. If the end of a file is missing, it can show complete rows shared by the required TIFF planes, whole tile rows in JPEG 2000, complete scanlines in Apple CgBI PNG and a lower-resolution preview from indexed JPEG XR frequency bands. Recovery depends on the intact headers and available pixels. It never changes the original file.

**Rive previews.** The viewer can draw the first artboard of selected RIVE 7 files and play the first linear animation, including selected nested artboards, time remapping and solo layers. Supported elements include paths, rectangles, ellipses, polygons, fills, gradients, strokes and animated transforms. The viewer can also show local PNG, JPEG and still WebP images and selected text runs using substitute glyphs. Interactive state machines, full layout, runtime bindings, original fonts, external assets and audio are outside this preview. Files that require those features can appear incomplete or fail to open.

JPEG 2000 supports component quantization tables, including large grayscale and RGB scans within the memory budget. A damaged standalone JPEG, WebP or JPEG 2000 file may display complete rows or a lower resolution with a partial-image label. Original files remain unchanged.

For PDF scans that store text and the background as separate images, the viewer applies explicit JBIG2 image masks. It retains the coverage of fine strokes when reducing masks for thumbnails.

The viewer supports JPEG streams that define height immediately after the first scan, short OS/2 DIB headers, packed 4-bit RGB and RGBA TIFF, 8- and 16-bit ICCLab TIFF with optional unassociated alpha and default 8-bit ITULab TIFF. A complete WebP still can survive an interrupted trailing XMP or EXIF block. Diagnostics can report a mismatch between an extension and a recognised signature without printing the file name.

Large non-interlaced PNGs can open as a 4,096-pixel overview with source-resolution detail on zoom. Limits include 134,217,728 pixels, 65,536 per side, 64 MiB encoded and 513 MiB of filtered data. On detailed images, zoom may have to read the compressed rows again.

The viewer can show the first still in a chain of complete AVIF resources. Some damaged single-tile AVIF images, truncated indexed and true-colour BMPs and PNGs with interrupted data open as partial images. Recognisable indexed resource fragments with a missing palette can show a greyscale index preview. These views do not restore lost pixels or colours. Arbitrary files renamed with an image extension remain unsupported.

Capture One EIP packages can open a supported camera RAW identified by the manifest. The viewer develops the original capture without applying Capture One adjustments.

Supported sensor layouts include Canon EOS R1, Nikon ZR, Sony ZV-E1, Panasonic TZ99, Leica C-Lux, Leica M11, Leica Q2 Monochrom and Hasselblad CFV II 50C/907X. Early Sony α7 IV and α7S III files with a placeholder model name require a matching camera ID and storage layout. The viewer can correct marked defects in single-channel DNG images. For thumbnails it can read a matching DNG preview by offset or decode just the required GoPro GPR wavelet bands.

The viewer can develop square 14-bit Nikon Z7 II NEFs, Leica D-Lux 7 RWLs, Hasselblad X1D-50c FFFs, Canon EOS R50 CR3s and DJI Mavic 3 Pro DNGs with sector-padded tiles.

The viewer develops supported 14-bit, four-channel Sony Pixel Shift ARQ files directly from sensor strips. The supported layouts include the α7R III, IV and V families and selected α1 and α1 II geometries. These files must already contain the assembled sensor data. It keeps both green readings until normalization. Compatible Canon CR3 and C-RAW tracks may use 32-bit or 64-bit chunk offsets and separate media boxes. The Nikon High Efficiency reader follows the recorded slice height. Lossless Sony ARW images can use independent tiles. Linear RGB DNG supports separate component strips and tiles, including selected higher-resolution mobile images. Selected floating-point DNG files use a 32-bit processing plane for 16-, 24- and 32-bit input. Supported RAW captures can be developed from the sensor. Embedded previews can speed up thumbnail display. DNG support includes Bayer and selected X-Trans patterns, linear RGB, and independently encoded lossless modular JPEG XL tiles. The camera model, resolution and compression mode determine which sensor paths are available. Camera rendering can differ from the manufacturer’s JPEG.

Large JPEG photos can start with an overview. Zooming recovers visible detail at source resolution from indexed baseline data or retained progressive coefficients. This works with supported complete 8-bit grayscale and three-component photos within memory limits. Partial files and JPEG XT use the standard display path. HDR mode supports selected integer and floating-point JPEG XT residuals, including straight 8-bit alpha in a subset of Part 9. Unsupported enhancement streams retain the SDR base. ISO 21496-1 gain maps can use a matrix ICC profile for alternate primaries.

For interrupted downloads, the viewer can show complete rows from supported JPEG, PNG and contiguous uncompressed TIFF or BigTIFF images. A partial image is labelled in the viewer. The original file stays unchanged.

Very large HEIC images with supported flat HEVC grids also start with an overview. Zooming in reads source tiles around the visible area, including the samples needed for colour interpolation. The viewer keeps the overview visible while the detailed region is prepared. This feature displays the SDR image and respects aligned clean apertures, rotation and mirroring. It does not add HDR gain-map reconstruction, alpha or arbitrary layer support to large grids.

Open Diagnostic from the File menu. On Windows, choose files or a folder, or drop them into the window. On macOS, open a file and use Diagnostic for the current image. The default report checks the first display image and the native 256-pixel thumbnail independently. Select the all-frames and pages option for a longer pass through the document or one animation cycle. On Windows, select an individual file to identify known ECW v2/v3 and MrSID MG2/MG3 headers. Diagnostic reports these as unsupported. The viewer cannot display them or generate thumbnails.

Reports include coding details, dimensions, timing in microseconds and the process peak working set in KiB. The peak includes earlier work in the process. File names, paths, free-form metadata and file contents are excluded. Use the standalone Windows build target with `--report` or `--report-all` followed by a new output TXT path and input paths.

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
cmake --build build --config Release --parallel --target ClassicPhotoViewerSetup ClassicPhotoDiagnostic
```

The setup target builds four components from the same source tree. The additional ClassicPhotoDiagnostic target builds the standalone diagnostic utility for local use.

- `build/Release/ClassicPhotoViewer.exe` — viewer executable.
- `build/Release/ClassicPhotoThumbnail.dll` — optional native Windows thumbnail
  provider.
- `build/Release/ClassicPhotoViewerUninstall.exe` — standalone native remover.
- `build/Release/ClassicPhotoViewerSetup.exe` — native installer embedding
  the other three components.

The build renders the landscape icon from C++ geometry into 50 losslessly
compressed RGBA sizes. The viewer and Setup embed the resulting resource.
The standalone icon generator is a build tool. Windows loads the requested
sizes directly, with system scaling for custom sizes outside the set.
The x64 build targets AMD64 on Windows 10 and 11.
Building the binaries does not install or register the thumbnail provider.

The [stage 92 development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage92-1.8.7) retains the test suites, the sources of the reference data, reports and known limitations. Stable releases distribute installers and source code only. Use Windows Setup to manage the optional Explorer component and its registration.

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
