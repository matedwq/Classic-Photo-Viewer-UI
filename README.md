# Classic Photo Viewer UI — 0.0.2.0 — Windows x64 (AMD64)

Portable native C++23 Windows image viewer. One EXE, static CRT, Win32/GDI, no external runtime codecs, no installer or automatic registry/file association changes. File/View/About, seven toolbar controls, English tooltips, zoom, memory-only rotation, mixed-folder navigation, fullscreen and slideshow. Author: matedwq. MIT covers original source, not Microsoft artwork.

Supported: uncompressed 24/32-bit BMP; 8-bit sequential/progressive JPEG (including CMYK/YCCK); PNG/APNG; GIF/animated GIF; Classic TIFF/BigTIFF in the qualified profiles below. Strict read-only: source files are not saved, renamed, deleted or modified; no sidecars. Reopening restores original pixels.

Qualification: [run 48470178512](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512), qualified revision 48b7bf121eea3786fcb49057a7c65dc0dd3ca05f2f1dff7edbe92ef1ce6fb107. Windows/Linux 29/29; TIFF3412/3412 core/dispatcher exact,237 malformed rejected; production TIFF launches4/4, ACL6/6 allowed+6/6 denied, ADS3/3, source snapshots exact. PE32+ AMD64 GUI, version0.0.2.0, 817152 bytes, six system DLL imports only. Exact qualified private binary, not a newly rebuilt binary from cleaned tree. Optional Pillow JPEG oracle SKIP; Windows WIC mandatory reference PASS. Session0 automated GUI qualification, not a claim of physical interactive parity or legacy Windows launch.

## Build

CMake 3.24+, Visual Studio 2022 C++ build tools. Baseline source build without original artwork:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target ClassicPhotoViewer
```

Original toolbar/icon build requires locally generated candidate.ico and packed_graphics.hpp from the working branch; set CPV_ORIGINAL_ICON and CPV_EMBEDDED_GRAPHICS. No artwork committed. Original Windows artwork rights unresolved: keep original-artwork release private, do not redistribute publicly. Baseline build uses fallback interface; exact original-artwork styling is not claimed for that build.

## TIFF profile and limitations

| Area | Qualified core scope |
| --- | --- |
| Container | Classic TIFF and BigTIFF, II/MM, first IFD, checked offsets |
| Storage | Strips/tiles, chunky/planar within listed codec/color combinations |
| Compression | 1,2,3,4,5,7,8,32773,32946 |
| Lossless colors | Unsigned gray1/2/4/8/16, indexed1/2/4/8, RGB/CMYK8/16 |
| Alpha | Explicit associated/unassociated gray/RGB8/16; WhiteIsZero unassociated only |
| JPEG7 | Baseline8-bit gray, RGB/CMYK chunky/planar, chunky YCbCr 1x1/2x1/2x2 with centered positioning, default coefficients and explicit full-range ReferenceBlackWhite |
| CCITT | MH, Group3 1D/mixed2D, Group4, no uncompressed extension |
| Orientation / FillOrder | 1–8, 1/2 with per-codec normalization |
| Predictor | 1 and 2 (LZW/DEFLATE8/16) |

Explicitly unsupported/deferred:
- Old JPEG6/OJPEG, legacy reversed LZW, JPEG nonbaseline/alpha/planar YCbCr, non-JPEG YCbCr, nondefault JPEG YCbCr ranges/position, unspecified/packed/indexed alpha, associated WhiteIsZero, spot inks, arbitrary signed/float sample types, Predictor3, other compression codes including private extensions.
- ICC color management and HDR/advanced sample representations, multipage UI: P6 (first IFD only now); CMYK uses conventional unprofiled conversion. More uncommon legacy profiles may be revisited after release, based on concrete incompatible files.
- >256MiB input and >256MiB BGRA canvas not supported; BigTIFF syntax does not imply >4GiB file support. P5 random access/memory budget. Existing per-block/group, expanded-work, fax and JPEG limits remain.
- Physical desktop visual parity, legacy OS launch, per-monitor DPI and artwork rights remain separate qualification/distribution gates.

## Development

[Working branch P1_native_ui_bmp](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P1_native_ui_bmp) retains all tests, CI, research and [STATUS](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/P1_native_ui_bmp/docs/STATUS.md). Main contains production source, build definition, MIT license and README only. Next development stage: P3.1 Native WebP.
