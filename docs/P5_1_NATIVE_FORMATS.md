# 0.1.1 development — performance, AV1 and format coverage

Branch [P5.1_native_formats](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P5.1_native_formats).
The current stable release is [0.1.0](P5_OPTIMIZATION.md).
The executable and Explorer provider share the project's native C++23 readers.
The viewer runs without the provider. No runtime codec DLL, WIC fallback, Python
or FFmpeg is required. The offline tests use independent development tools.

## What opens

The [shared registry](../src/format_registry.hpp) grew from 36 to 64 extensions.
Several extensions select the same reader. The 28 additions are listed below.

| Extensions | Scope |
|---|---|
| PCX, DCX | Packed, planar, palette and RLE data. First DCX page. |
| ICO, CUR, ICNS | Largest directory entry. ICO and CUR use PNG or uncompressed DIB with a mask or alpha. ICNS uses embedded PNG or JPEG 2000. Cursor hotspots have no effect on display. |
| DDS | First surface and highest resolution. Selected uncompressed, luminance, DX10, BC1–BC5 and all eight BC7 modes. No BC6H. |
| PBM, PGM, PPM, PNM, PAM, PFM | Netpbm P1–P7, up to 16 bits per integer sample. PFM grayscale and RGB, both byte orders, linear values mapped to the SDR display range. |
| QOI, FF, RAS | QOI, 16-bit farbfeld and Sun raster including byte runs. |
| SGI, RGB, RGBA, BW | SGI with an image header, planar or RLE, 8/16 bits per channel. Headerless buffers lack dimensions. |
| DIB | Standalone Windows bitmap information header and pixel data. |
| JPE, JFIF, J2C, JPC | JPEG and JPEG 2000 aliases. |
| AVIS | Same container decoder as AVIF with timed playback where available. |
| AV1, OBU, IVF | First displayed keyframe in a sized low-overhead AV1 stream or an AV01 IVF frame. |

These are read-only display paths. Each can supply a shell thumbnail subject
to the [resource limits](../tests/thumbnail_contract.md). A new registration
does not guarantee every codec profile or variant. With 64 registrations, the
installer's ownership record can exceed 64 KiB. Only the application's exact
InstallState value uses a 512 KiB limit. Prior versions retain their original
extension sets during ownership checks and rollback.

## AVIF and AV1

The display path handles additional legacy configuration headers, nclx range
overrides, limited alpha, cropping, tiled alpha, a restricted compact mif3 layout
and SDR rendering of PQ, HLG and linear material. Matrix/TRC ICC profiles are
handled within the supported scope. Complex LUT profiles and rendering gain-map
enhancements remain open work. A base representation can differ from the
enhanced image. Strict inspection APIs retain their narrower acceptance rules.

- **Still images.** Of 100 public files, 88 ordinary stills returned a raster,
  two returned a base layer, nine had a sequence and one exceeded the budget.
  The title identifies a base layer. Samples 06 and 17 yield 33×11 and
  1024×768 respectively. The enhancement layers remain undecoded.
- **Animation.** Independent AV1 samples in a nonfragmented AVIS track can be
  played with per-sample timing, separate synchronized alpha, multiple chunks,
  32/64-bit offsets and simple finite or indefinite loops. The player rounds
  absolute timestamps. There are limits of 1024 samples and 24 Mi pixels across
  all frames. Inter prediction, reordered samples, complex edits and audio are
  outside this implementation.
- **Real sequences.** Sample 16 plays at 100 and 200 ms with a loop. The eight
  others (26, 48, 53, 54, 59, 64, 85 and 95) show a labeled AVIF poster. A
  poster counts as a first image and never as successful playback.
- **Budget.** Sample 86 advertises 17000×17000 pixels in 1340 bytes. The
  1,156,000,000-byte BGRA raster alone exceeds the viewer's 256 MiB limit.
  Both entry points reject this image before allocation.
- **Thumbnails.** For suitable large opaque 8-bit 4:2:0 grids, the reduced
  path integrates colors without a full BGRA intermediate. For sample 74
  (6400×2880) the 256×115 result matched area integration of the full raster
  byte for byte.

[Input manifest and outcomes](../tests/p51_public_replay.csv) ·
[Historical corpus results](../tests/compatibility_corpus.jsonl)

| Set | First image | Thumbnail at edge 256 |
|---|---:|---:|
| AVIF, historical recorded results | 56/100 | 55/100 |
| AVIF, this branch | 99/100 | 99/100 |
| Additional public raster cases | 157/173 | 157/173 |

The 173 cases have 168 distinct SHA-256 digests. Of these, 152 unique inputs decoded successfully. Sources include Pillow,
ImageSharp, ImageMagick, OpenCV, DirectXTex, KTX and Aseprite. The 16 rejections
are 14 malformed, incomplete or inconsistent inputs (including a missing QOI
trailer and PCX data with contradictory geometry) and two unframed RGB buffers.
The manifest preserves negative cases. This set is a compatibility sample,
not a statistical estimate of real-world success.

A separate Pillow comparison could read 148 of the 157 accepted rasters.
134 matched all BGRA bytes. Differences were in integer scaling of 16-bit PGM,
linear PFM exposure, 16-bit SGI and DDS quantization, icon/cursor transparency,
and one QOI edge case. Two PFM samples with values near 255 can look washed
out when clipped at linear 1.0. These comparisons do not establish visual
parity across new formats. A separate 512×512 DDS with 16,384 deterministic
BC7 blocks spanning modes 0–7 matched all 1,048,576 decoded bytes.
See the [BC7 specification](https://registry.khronos.org/OpenGL/extensions/ARB/ARB_texture_compression_bptc.txt),
tables M, P2, P3 and A2/A3.

## Format comparison

[Complete comparison of 733 tokens](FORMATS_0.1.1.csv), surveyed 2026-12-18.
This is a selection of Windows viewers, including a legacy product for context.
There is no market-share ranking. Each linked source is the publisher's own
list of readable formats or advertised image support.

| Reference | Published tokens | Shared with 0.1.0 | Shared with this branch | Scope |
|---|---:|---:|---:|---|
| [IrfanView](https://www.irfanview.com/main_formats.htm) | 119 | 29 | 43 | Graphic read rows including plug-ins |
| [XnView](https://www.xnview.com/en/image_formats/) | 697 | 33 | 55 | Read column, including thumbnail-only entries |
| [FastStone Image Viewer](https://www.faststone.org/FSViewerDetail.htm) | 34 | 21 | 24 | Published image and camera list |
| [ImageGlass](https://imageglass.org/docs/supported-formats) | 90 | 30 | 41 | Open and RAW lists including optional codecs |
| [BandiView](https://www.bandisoft.com/bandiview/) | 40 | 26 | 33 | Trial and Pro including HDR list |
| [Honeyview](https://www.bandisoft.com/honeyview/) | 28 | 19 | 24 | Discontinued, archive containers excluded |

Counts compare literal lower-case alphanumeric extensions. Animated PNG is
normalized to APNG. JPG and JPEG remain separate when the source lists only
one. A blank means the token was absent from the selected list. Some listings
describe only previews, a subset of variants or an optional component. The
matrix flags explicit plug-in, thumbnail, edition and Ghostscript requirements
where identified. Counts cannot establish equivalent decoding quality.

Most widely listed gaps after this change are CRW (six lists), SR2, JXR and
SVG (five), then MRW, RWL, SRF and WMF (four). More candidates include
FITS, XBM, XPM, X3F, EMF, BPG, PDF and EPS. A camera reader needs real sensor
decoding, and vector and document formats require bounded rendering. No
unsupported aliases or external handlers are registered for these gaps.

## Algorithms and measurements

CPUID and OSXSAVE/XGETBV select scalar, SSSE3, AVX2 or AVX-512F+BW for
byte swizzles, premultiplication and compositing. JPEG IDCT gains an eight-lane
double-precision kernel with the same operation order. The binaries retain
baseline x64 execution. No global fast-math setting or forced CPU target is
used. Animated WebP decodes independent rectangles with up to three workers,
then preserves original composition order. AV1 changes include binary-symbol
range decoding, integer color conversion and bounded row parallelism.

A Linux AMD EPYC 9V74 run exercised all four pixel paths, including unaligned
and in-place operations, short tails and 65,536 value/alpha combinations.
Medians of three runs of 1,000 passes over 65,536 pixels are in ms.

| Kernel | Scalar | SSSE3 | AVX2 | AVX-512 |
|---|---:|---:|---:|---:|
| Swap red and blue | 18.19 | 8.10 | 6.28 | 7.40 |
| Premultiply | 324.00 | 40.83 | 17.93 | 14.77 |
| Light background | 316.47 | 52.55 | 20.83 | 18.91 |
| Black background | 170.20 | 44.92 | 17.98 | 16.10 |

These small, cache-resident measurements describe individual kernels.
The fastest instruction width varies by operation and CPU.

### End-to-end native decode

[Raw paired measurements](../tests/p51_measurements.csv) ·
[Benchmark source](../tests/p5_benchmark.cpp)

The 0.1.0 and development Release libraries were measured on the same Linux
AMD64 host. Inputs were already in memory, with two distinct files per group.
The probe measures first display with alpha scan or memory-stream thumbnail
decoding at edge 256. Each call in a new process was followed by three more
calls, using their median as the repeated result. Four paired passes alternate
binary order by file, reversing file order for the last two passes. Passes 1–2
used 3398733 and 3–4 used 1e8c5d0 after the additional BC7 and AVIS work.
Neither feature is in the timed sample. Windows painting, file I/O, frame
advancement and Explorer cache hits are excluded. All 496 pairs matched on
output byte count, alpha flag and 64-bit pixel hash.

| Path | First call, ms | Repeated, ms | First-call process peak RSS, MiB |
|---|---:|---:|---:|
| Display | 231.22 → 218.80 | 204.13 → 187.83 | 49.30 → 49.20 |
| Thumbnail | 114.35 → 117.72 | 106.96 → 102.63 | 25.74 → 25.62 |

Display mean repeated time changed by -7.99%, with a median paired change of +0.71%. Thumbnail mean repeated time changed by -4.05%, with a median paired change of -1.38%.
The largest gain is animated WebP. Several groups have slower measurements.
With two files per group and a shared host, single-format results are noisy.
The results do not show uniform acceleration or a large overall reduction in memory.

| Group | Repeated display, ms | Repeated thumbnail, ms |
|---|---:|---:|
| animated-gif | 142.12 → 143.96 | 6.26 → 8.12 |
| animated-webp | 781.04 → 313.67 | 11.55 → 11.09 |
| apng | 56.86 → 60.30 | 59.74 → 56.76 |
| arw | 196.90 → 197.36 | 32.47 → 33.76 |
| avif | 632.57 → 603.17 | 673.32 → 583.95 |
| bigtiff | 0.13 → 0.16 | 0.16 → 0.13 |
| bmp | 2.44 → 3.10 | 6.33 → 6.99 |
| cin | 6.04 → 7.37 | 5.06 → 5.30 |
| cr2 | 166.76 → 172.05 | 24.67 → 25.10 |
| cr3 | 497.72 → 531.59 | 51.72 → 52.22 |
| dng | 42.19 → 46.01 | 52.02 → 52.49 |
| dpx | 3.67 → 5.30 | 3.23 → 3.11 |
| exr | 78.67 → 87.35 | 47.75 → 51.41 |
| gif | 163.20 → 177.74 | 3.78 → 5.32 |
| hdr | 36.86 → 36.37 | 6.36 → 7.13 |
| heic | 662.65 → 653.02 | 652.84 → 634.38 |
| jpg | 575.09 → 569.84 | 188.00 → 192.86 |
| jxl | 552.36 → 510.07 | 543.76 → 533.95 |
| nef | 203.90 → 208.39 | 8.75 → 7.36 |
| nrw | 85.65 → 90.18 | 96.95 → 96.82 |
| orf | 38.15 → 38.02 | 50.38 → 46.75 |
| pef | 376.92 → 356.85 | 85.27 → 78.62 |
| png | 148.92 → 144.93 | 147.21 → 154.03 |
| psb | 5.80 → 5.96 | 4.38 → 4.08 |
| psd | 8.24 → 8.02 | 1.02 → 0.84 |
| raf | 245.61 → 245.54 | 25.59 → 26.83 |
| rw2 | 84.68 → 81.90 | 41.85 → 37.67 |
| srw | 225.02 → 232.03 | 123.32 → 116.45 |
| tga | 2.40 → 2.94 | 2.28 → 2.12 |
| tiff | 10.84 → 11.55 | 13.96 → 18.32 |
| webp | 294.77 → 277.98 | 345.75 → 327.50 |

## Validation on the development build

- 155/155 portable CTest cases passed. The raster, AVIF thumbnail/playback
  and SIMD parity suites also ran with AddressSanitizer and UBSan applied
  to the new raster reader, playback, pixel operations, AV1 color, range and
  AVIF raster translation units.
- 1,900 generated cases passed, 100 each for PBM, PGM, PPM, PNM, PAM, PFM,
  farbfeld, QOI, RAS, SGI, PCX, DCX, DIB, DDS, ICO, CUR, ICNS, IVF and OBU.
  The probe checks known full BGRA values and compares 13 and 256 pixel
  thumbnails with the standard resizer applied to the known source pixels.
  This supplements the public cases. The generated cases are synthetic.
- 100/100 generated independent-frame AVIS sequences passed.
- 273 public cases replayed from a digest-indexed cache. Both entry points
  succeeded on 256, with 17 expected rejections and no changes on replay.
- 26/26 focused Windows tests passed. The Windows workflow also exercised
  existing JPEG and camera COM paths, including the Nikon D3/D700 images.
  The 273-file public corpus was checked on Linux using the shared thumbnail
  code. These files have not all been replayed through Explorer.
- Windows all-users installation, migration from 0.1.0 and earlier releases,
  Unicode paths, thumbnail selections, update and compact uninstall passed.
- [Windows x64 test package](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50306676134/artifacts/17232665663)
  for revision 1e8c5d0 includes the viewer, thumbnail DLL and setup.
  GitHub reports ZIP SHA-256
  `461b6570e848d1a47dbec465e352fc81a8557117775c900805cd9b984fcc28ea`.
  The artifact requires GitHub access and has limited retention.

## Reproduction

Use an out-of-tree Linux Release build. The viewer and COM integration need
Windows. Optional test fixtures require Python 3 and FFmpeg with the libaom
encoder. The generated data contains deterministic pixel patterns so every
frame has a known result. No external decoder participates in these checks.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
build/pixel_ops_tests measure
c++ -std=c++23 -O2 -Isrc tests/p51_raster_probe.cpp build/libcpv_thumbnail_core.a build/libcpv_codec.a -pthread -o build/p51_raster
python3 tests/p51_rasters.py build/p51_raster --av1
c++ -std=c++23 -O2 -Isrc tests/p51_animation_probe.cpp build/libcpv_codec.a -pthread -o build/p51_animation
python3 tests/p51_animation.py build/p51_animation
python3 tests/p51_replay.py build/compatibility_probe build/p51-cache --fetch
```

The final command downloads the public fixtures to a SHA-256 cache after
checking their lengths and digests. Omit `--fetch` for an offline rerun.
It checks first image dimensions and the shell decode path or the expected
rejection. The presentation column reports separate animation and layer checks.
The animation probe compares every frame and the loop duration for 100
independent lossless grayscale tracks at 6, 10, 24, 30 and 60 fps. These
generated files do not measure coverage of inter-coded internet sequences.

[Windows viewer and thumbnail checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50306676134) ·
[Windows installer and upgrade checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50306676184)

This development build has focused Windows integration coverage. The separate
full stable-release qualification and publication workflows have not run for
this branch.
