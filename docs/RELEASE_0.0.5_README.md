# Classic Photo Viewer UI 0.0.5

Native C++23 photo viewer for Windows x64 (AMD64), by **matedwq**.
The portable application is one `ClassicPhotoViewer.exe`, with a static C++
runtime, embedded compressed graphics and native image decoders.

## Native image support

BMP, JPEG (including qualified progressive and CMYK/YCCK variants), PNG,
APNG, GIF, WebP, TIFF/BigTIFF, supported still HEIC/HEIF, and **still AVIF**.
Format detection uses the input signature, independently of the filename.

AVIF support includes the qualified AV1 still-image profiles at 8, 10 and
12 bits, monochrome and valid 4:2:0, 4:2:2 and 4:4:4 layouts, native
reconstruction and in-loop filters, super-resolution and film grain.
The container decoder handles direct images, flat grids with cropped edge
tiles, independent direct/grid straight-alpha layers, integral top-left
clean apertures, rotations and mirrors in the supported AVIF order.
Grid tiles are composed before chroma conversion; transparency is applied
before presentation transforms.

### AVIF scope and limits

This release opens one selected still image. Animated AVIF/AVIS, inter-frame
sequences, progressive or multilayer selection, nested grids, alternate
presentation groups, premultiplied alpha, auxiliary-local transforms and
other unqualified derived-image types are explicitly rejected.
Supported grids follow the documented MIAF size/alignment constraints.
Fractional clean apertures and the non-top-left secondary-image exception
are outside the qualified scope.

Color output uses the supported nonlinear SDR matrix/range conversion.
Unspecified color identifiers follow the documented compatibility defaults;
conflicting explicit declarations are rejected. Full ICC color management,
HDR transfer/tone mapping and unqualified presentation metadata are not
implemented. The output is not advertised as color-managed sRGB.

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

No installer, shell extension or automatic association changes are included
in 0.0.5. Native installation and Windows thumbnails are separate later
milestones. The viewer does not require an external codec DLL, Python,
PhotoViewer.dll or a build-machine asset store.

## Build the self-contained source

Use CMake 3.24 or later and Visual Studio 2022 C++ tools with Windows SDK:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel --target ClassicPhotoViewer
```

The application is `build/Release/ClassicPhotoViewer.exe`. The build creates
its icon from permanent C++ source arrays. AMD64 is the qualified target;
ARM64 and legacy Windows compatibility are not claimed by this release.

The development branch retains the test suites, independent-oracle
provenance, reports and detailed scope documentation. Release assets include
the EXE, this clean source tree and SHA-256 checksums. See the
[0.0.5 release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.5).

Original project code is distributed under the included MIT license.
