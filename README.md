# Classic Photo Viewer UI — 0.0.4 — Windows x64 (AMD64)

A native portable image viewer recreating the familiar classic Windows Photo Viewer interface. Designed for fast, read-only examination of local photographs and mixed-format image folders. Written in C++23 by matedwq, built as a single AMD64 executable with static CRT and native Win32/GDI display. No external runtime codec libraries, installer, telemetry, networking, or automatic registry/file-association changes.

## Features

- Open or drag and drop images, navigate mixed-format folders with keyboard and toolbar, fit/actual size, memory-only rotation, fullscreen and slideshow.
- Cursor-anchored wheel zoom up to 16x, current visible-centre fallback outside the photograph, precise panning and buffered rendering.
- Right-click the photo viewport for **Checksums** and **Properties**. Five native file digests (CRC32, MD5, SHA1, SHA256, SHA512) calculated only on request; progress, cancellation, individual digest copy and Copy All. The fixed-size Checksums dialog uses equal-height rows, neutral filename heading and blue verification icons; Properties provides Copy Value and Copy All.
- On-demand file, image and camera properties: actual format and codec, dimensions, bit depth, available compression/colour/alpha information, embedded EXIF and GPS, available lens/capture data, separate filesystem and embedded timestamps, and a bounded subset of Canon MakerNote. Absent or invalid fields are omitted. Metadata support is not exhaustive and other vendor MakerNotes are not decoded.
- Read-only source access: no save, rename, delete, source modification, metadata editing, sidecars or persistence of transformations. Reopening restores original display orientation; checksum/inspection rejects a changed source snapshot. Checksums are not precomputed during viewing.
- Native animation playback for supported APNG, GIF and WebP. Alpha compositing for qualified formats.

## Supported formats

| Format | Implemented scope |
| --- | --- |
| BMP | Uncompressed 24/32-bit |
| JPEG | Qualified 8-bit sequential/progressive, including CMYK/YCCK |
| PNG / APNG | Qualified static and animated profiles |
| GIF | Static and animated GIF |
| WebP | VP8/VP8L, ALPH, static and animated |
| TIFF / BigTIFF | First IFD, qualified strip/tile, colour and compression profiles below |
| HEIC / HEIF | Still HEVC Main/Main Still Picture/Main10 and narrow qualified Main10 Intra RExt, 8/10-bit 4:2:0 or monochrome, direct/grid and qualified auxiliary alpha/orientation layouts |

AVIF, HEVC sequences/video, arbitrary HEVC profiles, complete ICC colour management and HDR display transformations, multi-page navigation and unqualified vendor metadata remain outside the current scope. Native decoders enforce bounded input, raster, animation and work limits; not every file using a listed extension is supported. Typical input/canvas limit is 256 MiB; BigTIFF syntax does not imply support for >4 GiB viewing. Streaming file checksum core has independent large-file tests.

## Platform and build

Target Windows AMD64 (x86-64), not x86 or ARM64. Development and automated GUI qualification use Windows 10; Windows 7 SP1/Windows 11 and supported Windows Server GUI compatibility are targets, not individually certified OS builds. Linux is used for portable codec qualification, not a supported viewer GUI platform.

CMake 3.24+, Visual Studio 2022 C++ build tools. Build this self-contained source tree:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target ClassicPhotoViewer
```

The artwork is frozen in src/packed_graphics.hpp and src/packed_app_icon.hpp. A native C++ build helper restores the ICO only in the build directory. No source DLL, external image files, Python, or runner storage is required for subsequent builds. The captured Windows artwork is not claimed to be covered by the project's MIT license. The repository owner authorized publication of the graphics-containing snapshot; the graphics retain their recorded Windows reference provenance. No independent determination of third-party rights is represented. HEVC patent/licensing considerations are separate.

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

## License

Original project code: MIT, author matedwq. See [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt) for applicable WebP BSD terms. Development and qualification materials remain on [P1_native_ui_bmp](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P1_native_ui_bmp). This source tree contains compressed graphics arrays and excludes test fixtures. See the development branch for qualification records.
