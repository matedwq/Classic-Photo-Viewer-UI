# Classic Photo Viewer UI — 0.0.1.0

Portable native Windows x64 image viewer, C++23, Win32/GDI, static CRT. This first milestone release supports uncompressed 24/32-bit BMP and 8-bit single-scan baseline JPEG (SOF0). Native decoding; no external codecs, installer, registry changes, or source-image writes. File/View, seven toolbar controls, English tooltips, zoom, rotate in memory, mixed folder navigation, fullscreen and slideshow.

Qualification: [Windows/Linux 8/8, WIC JPEG 12/12, read-only and ACL/ADS tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48293809085). Qualified development revision: a778b4882d1a268773872f85d36989e3ffa88a71ce7068fc51ffabfbc702e4fa. The release executable is the exact tested binary, not a newly rebuilt binary from this cleaned tree. The main tree retains equivalent production source with inactive test-only preprocessor blocks removed, and a production-only CMake configuration. Compiled-in read-only graphics preview/self-check modes are retained to match the qualified executable.

Limitations: Progressive JPEG, multiple scans, CMYK/YCCK, user PNG/APNG, other formats and old Windows launch compatibility are not yet qualified. Windows 10 runner validated; original interactive visual comparison SKIP in Session 0. Pillow oracle SKIP (not installed). No claim of full stable product feature coverage.

## Build

CMake 3.24+, Visual Studio 2022 C++ build tools. A baseline source build without artwork is possible:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target ClassicPhotoViewer
```

For the original toolbar/icon build, use locally generated candidate.ico and selected dynamic packed_graphics.hpp from the qualified development branch. Set CPV_ORIGINAL_ICON to the ICO file and CPV_EMBEDDED_GRAPHICS to the directory containing the header. Original artwork is not committed; obtain it only from your lawful local Windows installation. Redistribution rights remain unresolved for public distribution; keep this repository/release private.

## Development

The [working branch P1_native_ui_bmp](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P1_native_ui_bmp) retains the full tests, build tooling, CI, research and project documentation. See its [STATUS](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/P1_native_ui_bmp/docs/STATUS.md) and [HANDOFF](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/P1_native_ui_bmp/docs/HANDOFF.md). Main contains only production source, build definition, license and README. MIT applies to the project's original source, not Microsoft artwork.
