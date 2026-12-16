# Classic Photo Viewer UI 0.0.5.1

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

## Native installation and updates

`ClassicPhotoViewerSetup.exe` is the native, self-contained per-user installer.
It includes the exact viewer executable and installs into
`%LOCALAPPDATA%\Programs\ClassicPhotoViewer`. It supports installation,
repair, upgrade and uninstall, with a checked ownership manifest and a
rollback journal. Uninstall removes owned files and registration; it preserves
photos and unrelated or externally changed files and registry values.
If Windows refuses to unlink the running temporary uninstaller, its verified
worker EXE can remain in its private `CPV-Uninstall-<nonce>` directory under
`%LOCALAPPDATA%\Temp` after the worker exits. No background cleanup service is
installed; this temporary copy may be removed during normal Temp cleanup.

Setup can register the supported extensions in Open with and Windows Default
apps. Windows asks the user to choose the default application through its
system UI. The installer does not overwrite protected default-app choices.
Installation does not require administrator elevation. The portable viewer
still works alone and does not register associations when launched.

The new **Update** button appears between **View** and **About**. Its native
dialog shows the running version and AMD64 architecture. The repository URL
is bold navy text on the dialog background: select and copy it, or use Copy;
it does not navigate to a browser. Network access begins only after **Check
for updates**. The program checks published stable releases in this repository.

When a newer compatible release is available, **Download&Install** downloads
its native Setup package. The disabled gray caption and a small spinner mark
the transfer. After its SHA-256 and executable identity are verified, a green
check appears and the same button becomes **Reload**. The running application
is not replaced before Reload. After the installer confirms readiness, Reload
closes the viewer, applies the update, and reopens the same photo, or an empty
viewer if no photo was open. Failure before readiness leaves the viewer open;
a failed replacement or launch restores the previous owned files.

This release does not include the Explorer thumbnail provider; that belongs
to 0.0.5.2. DPI scaling, high-resolution artwork and vector icon work are
reserved for 0.0.5.3. The viewer does not require an external codec DLL,
Python, PhotoViewer.dll or a build-machine asset store.

## Build the self-contained source

Use CMake 3.24 or later and Visual Studio 2022 C++ tools with Windows SDK:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel --target ClassicPhotoViewerSetup
```

The application is `build/Release/ClassicPhotoViewer.exe`; the self-contained
installer is `build/Release/ClassicPhotoViewerSetup.exe`. The build creates
its icon from permanent C++ source arrays. AMD64 is the qualified target;
ARM64 and legacy Windows compatibility are not claimed by this release.

The development branch retains the test suites, independent-oracle
provenance, reports and detailed scope documentation. Release assets include
the portable EXE, native Setup, this clean source tree and SHA-256 checksums. See the
[0.0.5.1 release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.5.1).

Original project code is distributed under the included MIT license.
