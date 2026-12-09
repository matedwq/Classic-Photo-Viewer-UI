# Classic Photo Viewer UI

Independent native recreation of the classic Windows Photo Viewer interface. No Microsoft binaries or extracted artwork are redistributed.

## Requirements
- C++23, Windows x64, single statically linked executable, native Win32 UI.
- Target Windows 7 SP1, 10, 11; Windows Server 2008 R2 SP1, 2012, 2012 R2, 2016, 2019, 2022 with GUI.
- Own C++ image decoders compiled into the executable. No WIC, GDI+ decoding, system codec packs, third-party codec libraries, Qt, .NET, Python or external runtime. GDI is permitted for pixel display.
- No networking or telemetry. No JPEGsnoop integration or recovery features.
- Classic layout, keyboard navigation, zoom, fit, rotation, slideshow, file opening and folder navigation; own UI artwork.
- Full system integration is mandatory, not merely an additional viewer: machine-wide installation, native Explorer open verbs, default associations for every implemented format, all user profiles including RDS, and managed deployment. Retain portable mode.
- P7 must investigate legacy PhotoViewer retirement/disablement on each target OS, including whether a supported component-removal mechanism exists. Functional replacement must be independent of PhotoViewer.dll and Microsoft Photos. Do not overwrite/delete protected OS resources or forge UserChoice hashes; use supported registration/default APIs, user consent or managed association XML as required by the OS. Physical retirement remains a research question, not an implemented guarantee. Uninstall must be safe and reversible.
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
| P3 | Native WebP, HEIF/HEIC, AVIF, JPEG XL |
| P4 | Native RAW, PSD, EXR, JPEG 2000 and additional formats |
| P5 | SIMD, asynchronous decode, bounded cache and large images |
| P6 | ICC, EXIF, HDR, animation and multipage |
| P7 | Full System Integration & Legacy Viewer Replacement: installer, all supported associations, GPO/RDS, supported legacy retirement research, safe uninstall |
| P8 | Windows compatibility matrix, hardening, stable release |

Status: P0 initialized. No stable release or verified OS compatibility yet.
