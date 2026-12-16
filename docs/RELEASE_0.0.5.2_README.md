# Classic Photo Viewer UI 0.0.5.2

Native C++23 photo viewer for Windows x64 (AMD64), by **matedwq**.
The portable application is one `ClassicPhotoViewer.exe`, with a static C++
runtime, embedded compressed graphics and native image decoders. Optional
Windows Explorer thumbnails use a separate native `ClassicPhotoThumbnail.dll`
installed by `ClassicPhotoViewerSetup.exe`.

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

## Native installation and optional components

`ClassicPhotoViewerSetup.exe` is the native, self-contained per-user installer.
It embeds the exact viewer executable and native thumbnail DLL from the same
build and installs into `%LOCALAPPDATA%\Programs\ClassicPhotoViewer`. It supports
installation, repair, upgrade and uninstall, with a checked ownership manifest
and a rollback journal. Installation does not require administrator elevation.

Setup presents two choices:

- **Register supported image formats in Open with** adds the viewer to the
  supported extensions and Windows Default apps. Windows asks the user to
  choose the default application through its system UI; Setup does not
  overwrite protected default-app choices.
- **Windows thumbnails** installs `ClassicPhotoThumbnail.dll` beside the
  viewer and registers it for the supported thumbnail extensions. This
  component is optional and independent of the Open with choice.

Both choices are selected on a fresh 0.0.5.2 installation. Review them before
pressing **Install**. Opening Setup for an existing installation displays the
stored choices; repair and automatic updates preserve them. An existing
0.0.5.1 installation migrates as viewer-only and does not acquire thumbnails
automatically. Run Setup and select **Windows thumbnails** to enable them.

Existing thumbnail-handler values in the current user's `HKCU` extension
registrations are preserved. Setup skips extensions owned by another handler
and lists them after installation. It does not take over a conflicting COM
class registration. The Windows default-app choice and the thumbnail-handler
choice remain separate.

Uninstall or component removal changes only owned files and registry values
whose identity still matches the installation record. Photos, unrelated data,
and files or values changed externally are preserved. If Windows still has
the DLL loaded and blocks replacement or removal, the transaction restores
the prior installation and reports the failure; retry after the application
using the provider has released it. Setup does not terminate Explorer or a
shared Windows surrogate to replace the DLL.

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
Thumbnail color support follows the native decoder's supported scope; this
does not add ICC color management or HDR tone mapping.

### Thumbnail paths

| Image family | Extraction path |
| --- | --- |
| JPEG | Smallest suitable validated Exif JPEG preview, or the shared native JPEG decoder with IDCT reduction by 1, 2, 4 or 8. Progressive entropy scans and coefficients remain subject to the decoder's memory budget. |
| TIFF / BigTIFF | A suitable reduced-resolution image directory when present; otherwise the first native image within the raster budget. Orientation is applied once. |
| Still HEIC / HEIF | A suitable direct HEVC thumbnail item linked to the real primary image, with its own properties; otherwise bounded native primary decoding. |
| Still AVIF | A suitable direct AV1 thumbnail item through the maintained native item-graph decoder, including its supported alpha and transforms; otherwise bounded native primary decoding. |
| GIF / animated WebP | The first display frame, including the native canvas and transparency. No animation is played by the thumbnail provider. |
| APNG | The default image, using the maintained animation parser under a cap on the total retained frame/poster pixels. This path does not claim partial animation decoding. |
| BMP / PNG / still WebP | Bounded native decoding followed by thumbnail resampling. |

A selected preview must be large enough for the requested thumbnail, fit the
limits and preserve displayed aspect within integral rounding. TIFF and
HEIF/AVIF thumbnail selection also require a valid alpha description compatible
with the primary image's alpha presence. Associated and unassociated TIFF
previews are interpreted through the native decoder. A preview's own supported
color and transforms are used; the primary item's properties are not silently
substituted. Unsupported preview structures leave a bounded primary path where
one is available.

Thumbnail associations cover the supported families and aliases: `.bmp`,
`.jpg`, `.jpeg`, `.png`, `.apng`, `.gif`, `.webp`, `.tif`, `.tiff`, `.btf`,
`.tf8`, `.bigtiff`, `.heic`, `.heif` and `.avif`. An extension association does
not widen the decoder's supported profiles or permit malformed files.

### Thumbnail admission limits

Thumbnail extraction uses tighter admission limits than full viewing:

| Control | Limit |
| --- | --- |
| Encoded input stream | 64 MiB |
| Selected decoded image or canvas | 16 Mi pixels, with either axis at most 65,536 |
| Coded JPEG or an unselected primary described by metadata | 64 Mi pixels; reduction or a suitable preview must still satisfy the selected-raster limit |
| Cumulative decode work | 256 Mi pixel work units, including progressive scans and selected item dependencies |
| Output | Nonzero requested edge capped at 1,024 pixels; no source enlargement |
| APNG retained images | At most 16 Mi pixels across retained frames and any separate poster; at most 64 frames |
| Per-host requests | Two active requests and up to eight queued waiters; five-second admission wait |
| Cancellation/deadline | Cooperative checks, with a 15-second deadline from the COM request's entry |

The deadline is checked around native decoding and at stream, metadata and
resampling boundaries. It does not interrupt a codec in the middle of its
work, so it is not a hard 15-second wall-clock guarantee. Windows also controls
its extraction timeout and surrogate lifecycle.

These are admission and work limits, not an RSS ceiling. Decoder intermediates,
compressed input, animation storage and concurrent requests consume additional
memory. JPEG retains full-resolution progressive coefficients under its
existing 256 MiB combined allocation budget: a 48 MP progressive 4:2:0 image
can exceed that budget even when the output is reduced. A usable embedded
preview can avoid that path. Likewise, a large HEIF, AVIF or TIFF image without
a suitable preview can exceed the 16 Mi-pixel selected-raster limit. Such a
file can open in the viewer while producing no thumbnail from this provider.

Malformed, unsupported or over-budget requests return an extraction failure
for Windows to handle. The provider does not fabricate a replacement image.
Source access is read-only: it does not rewrite the image, permissions or NTFS
alternate data streams, and it does not calculate the Properties checksums
during thumbnail extraction. These limits do not imply a measured latency or
memory result for a particular photo collection.

## Native updates

The **Update** button appears between **View** and **About**. Its native
dialog shows the running version and AMD64 architecture. The repository URL
is bold navy text on the dialog background: select and copy it, or use Copy;
it does not navigate to a browser. Network access begins only after **Check
for updates**. The program checks published stable releases in this repository.

When a newer compatible release is available, **Download&Install** downloads
its native Setup package. The disabled gray caption and a small spinner mark
the transfer. After its SHA-256 and executable identity are verified, a green
check appears and the same button becomes **Reload**. The running application
is not replaced before Reload. After the installer confirms readiness, Reload
closes the viewer, applies the update with the stored installation choices,
and reopens the same photo, or an empty viewer if no photo was open. Failure
before readiness leaves the viewer open; a failed replacement or launch
restores the previous owned files.

DPI scaling, high-resolution artwork and vector icon work remain future
**0.0.5.3** work. This release does not claim those changes. The viewer does
not require an external codec DLL, Python, PhotoViewer.dll or a build-machine
asset store.

## Build the self-contained source

Use CMake 3.24 or later and Visual Studio 2022 C++ tools with Windows SDK:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel --target ClassicPhotoViewerSetup
```

This target builds all three components from the same clean source tree and
four-component version:

- `build/Release/ClassicPhotoViewer.exe` — standalone portable viewer.
- `build/Release/ClassicPhotoThumbnail.dll` — optional native Windows thumbnail
  provider.
- `build/Release/ClassicPhotoViewerSetup.exe` — native installer embedding those
  exact viewer and DLL builds.

The build creates its icon from permanent C++ source arrays. AMD64 is the
target; ARM64 and legacy Windows compatibility are not claimed by this release.
Building the binaries does not install or register the thumbnail provider.

The development branch retains the test suites, independent-oracle provenance,
reports and detailed scope documentation. Distribution includes the portable
EXE, native Setup, thumbnail DLL, clean source tree and SHA-256 checksums. Use
Setup to manage the optional shell component and its registration.

Original project code is distributed under the included MIT license.
