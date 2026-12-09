# Classic Photo Viewer UI

Independent native recreation of the classic Windows Photo Viewer interface. No Microsoft binaries or extracted artwork are redistributed.

## Requirements
- C++23, Windows x64, single statically linked executable, native Win32 UI.
- Target Windows 7 SP1, 10, 11; Windows Server 2008 R2 SP1, 2012, 2012 R2, 2016, 2019, 2022 with GUI.
- Own C++ image decoders compiled into the executable. No WIC, GDI+ decoding, system codec packs, third-party codec libraries, Qt, .NET, Python or external runtime. GDI is permitted for pixel display.
- No networking or telemetry. No JPEGsnoop integration or recovery features.
- Classic layout, keyboard navigation, zoom, fit, rotation, slideshow, file opening and folder navigation; own UI artwork.
- Install/portable modes. Register own ProgIDs and supported formats; explicit user consent for defaults on newer Windows or managed association XML. Never replace PhotoViewer.dll, modify protected registry keys, or forge UserChoice hashes. Uninstall removes own registration safely.
- Baseline NT 6.1, SSE2, optional runtime-dispatched SIMD. VS 2022 toolset pinned and static CRT; actual legacy OS launch and imports must be qualified before claiming compatibility.
- All decoders require bounded arithmetic, allocation limits, malformed-input tests, fuzzing and reference-image comparisons. No unsupported format registered as working.

## Roadmap
| Stage | Deliverable |
|---|---|
| P0 | Requirements, build and baseline |
| P1 | Native classic UI, BMP/DIB, tests |
| P2 | Native JPEG, PNG/DEFLATE, GIF, TIFF |
| P3 | Native WebP, HEIF/HEIC, AVIF, JPEG XL |
| P4 | Native RAW, PSD, EXR, JPEG 2000 and additional formats |
| P5 | SIMD, asynchronous decode, bounded cache and large images |
| P6 | ICC, EXIF, HDR, animation and multipage |
| P7 | Installer, association registration, GPO, safe uninstall |
| P8 | Windows compatibility matrix, hardening, stable release |

Status: P0 initialized. No stable release or verified OS compatibility yet.
