# 0.1.1 Stable — performance, AV1 and format coverage

Branch [P5.1_native_formats](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P5.1_native_formats).
[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.1) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/568ae33f72cfa499228f26d563cde97250624c36d69c289e9119cb642447abd2)

The executable and Explorer provider share the project's native C++23 readers.
The viewer runs without the provider. No runtime codec DLL, WIC fallback, Python
or FFmpeg is required. The offline tests use independent development tools.

## What opens

The [shared registry](../src/format_registry.hpp) grew from 36 to 80 extensions.
Several extensions select the same reader. The 44 additions are listed below.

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
| CRW | Selected Canon CIFF camera files. The three codebooks cover symbols observed in the test images. No headerless CHDK dumps. |
| MRW, SR2, RWL, ERF, MEF, 3FR | Selected Minolta, Sony, Leica, Epson, Mamiya and Hasselblad sensors. See the [camera profiles](../src/camera_profiles.inc). |
| SVG | Static shapes, paths, transforms and flat paint. No text layout, external resources, scripts, filters, gradients or animation. Stroke caps, joins and group opacity are approximate. |
| FITS, FIT, FTS | Uncompressed primary arrays, grayscale or three planes. 8/16/32/64-bit integer and 32/64-bit float. Min/max display stretch. |
| XBM, XPM | X bitmap and XPM2/3 pixmaps with hexadecimal colors, transparency and selected names. |
| JXR, WDP, HDP | JPEG XR, single tile, 8-bit grayscale or 4:4:4 RGB. DC, LP, HP and flexbits. Spatial and indexed frequency ordering, all three overlap modes and uniform quantizers. No alpha, chroma subsampling or windowing. For indexed streams large enough for the requested thumbnail, read only DC or DC plus LP at 1/16 or 1/4 size. |

These are read-only display paths. Each can supply a shell thumbnail subject
to the [resource limits](../tests/thumbnail_contract.md). A new registration
does not guarantee every codec profile or variant. With 80 registrations, the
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

- **Layers.** Both layered cases now reconstruct the enhancement layer.
  Sample 06 is 33×11 with alpha. Sample 17 is a 2×2 grid, now 2048×1536.
  All four enhanced tiles matched an independent planar decode. The thumbnail
  path can use the 1024×768 base for this grid. When only a base is available,
  the viewer identifies it in the title.
- **Animation.** Nine of nine public animations (124 displayed frames) play
  through the native decoder. See [loop durations and pixel digests](../tests/p51_tracks.csv).
  These regression digests record the viewer's own BGRA output. Separate
  comparisons used FFmpeg as an offline reference for AV1 planes.
- **Prediction.** The implementation follows the [AV1 specification](https://aomediacodec.github.io/av1-spec/),
  including reference slots, hidden frames, show-existing frames, probability
  inheritance, projected motion, compound prediction, OBMC and local warp.
  The player handles nonfragmented AVIS with synchronized alpha and rounds
  absolute timestamps. It ignores audio and depth tracks. Limits include
  1024 samples, 24 Mi pixels across displayed frames and 4 Mi pixels per
  predictive frame. Multiple tiles in a predictive frame, nonidentity global
  motion, segmentation, film grain, complex edits and arbitrary layer graphs
  remain unsupported. Unsupported playback can still produce a labeled poster.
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
| [IrfanView](https://www.irfanview.com/main_formats.htm) | 119 | 29 | 54 | Graphic read rows including plug-ins |
| [XnView](https://www.xnview.com/en/image_formats/) | 697 | 33 | 71 | Read column, including thumbnail-only entries |
| [FastStone Image Viewer](https://www.faststone.org/FSViewerDetail.htm) | 34 | 21 | 29 | Published image and camera list |
| [ImageGlass](https://imageglass.org/docs/supported-formats) | 90 | 30 | 55 | Open and RAW lists including optional codecs |
| [BandiView](https://www.bandisoft.com/bandiview/) | 40 | 26 | 37 | Trial and Pro including HDR list |
| [Honeyview](https://www.bandisoft.com/honeyview/) | 28 | 19 | 27 | Discontinued, archive containers excluded |

Counts compare literal lower-case alphanumeric extensions. Animated PNG is
normalized to APNG. JPG and JPEG remain separate when the source lists only
one. A blank means the token was absent from the selected list. Some listings
describe only previews, a subset of variants or an optional component. The
matrix flags explicit plug-in, thumbnail, edition and Ghostscript requirements
where identified. Counts cannot establish equivalent decoding quality.

The new readers cover subsets of their respective formats. Remaining gaps
include SRF, WMF, X3F, EMF, BPG, PDF and EPS. A wider range of SVG features and
additional JPEG XR profiles are also open work.

## Additional camera and thumbnail checks

The [sensor replay](../tests/p51_sensors.csv) contains 43 public files from
raw.pixls.us across seven extensions. The test checks each file digest,
compares the complete unpacked sensor against an offline reference digest
and runs the renderer, Properties and thumbnail paths. The 19 CRWs cover
16 Canon models. The CIFF prefix data was inferred from the paired compressed
and unpacked samples. Unknown prefix entries are rejected. The remaining
samples are 14 MRW, three ERF, three RWL, two 3FR, one MEF and one SR2.
A matching sensor digest does not validate color calibration.

The following Linux x64 medians in milliseconds include decoding a 256-pixel
thumbnail from memory. Each uses seven alternating trials after warm-up on
the same input. The baseline is the initial reader at d8fc649.

| Input | Initial | Updated | Source for the thumbnail |
|---|---:|---:|---|
| 00.3fr | 241.0 | 96.0 | Sensor, since the embedded image is only 218 pixels wide |
| 01.3fr | 350.2 | 2.2 | Validated camera RGB |
| 00.mef | 44.1 | 11.8 | Validated camera RGB |

[ITU-T T.832](https://www.itu.int/rec/T-REC-T.832) defines JPEG XR. A separate
offline check generated 700 synthetic RGB cases with JxrEncApp and compared
every pixel with JxrDecApp. The seven groups of 100 cover DC, DC plus LP,
full bands with overlap 0, 1 and 2, wider high-frequency patterns and files
without flexbits. This does not quantify coverage of camera files.
The XPM run used 486 installed theme files, including repeated icons. The SVG
run used 1,402 Font Awesome 6.7.2 solid icons. The latter two checks exercised
opening and thumbnail generation without independent pixel comparisons.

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

## Earlier development checks through revision 1e8c5d0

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
frame has a known result. The predictive tests use offline FFmpeg decoding for comparison. The JPEG XR test needs JxrEncApp and JxrDecApp only on the test machine.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
build/pixel_ops_tests measure
c++ -std=c++23 -O2 -Isrc tests/p51_raster_probe.cpp build/libcpv_thumbnail_core.a build/libcpv_codec.a -pthread -o build/p51_raster
python3 tests/p51_rasters.py build/p51_raster --av1
python3 tests/p51_jxr.py build/p51_raster
c++ -std=c++23 -O2 -Isrc tests/p51_animation_probe.cpp build/libcpv_codec.a -pthread -o build/p51_animation
python3 tests/p51_animation.py build/p51_animation
python3 tests/p51_animation.py build/p51_animation --predictive
python3 tests/p51_color_animation.py build/p51_animation
python3 tests/p51_replay.py build/compatibility_probe build/p51-cache --fetch
python3 tests/p51_tracks.py build/p51_animation build/p51-cache
python3 tests/p51_sensors.py build/camera_raw_tests build/p51-cache --fetch
```

The commands with `--fetch` download the public fixtures to a SHA-256 cache after
checking their lengths and digests. Omit `--fetch` for an offline rerun.
It checks first image dimensions and the shell decode path or the expected
rejection. The tracks probe additionally checks the displayed BGRA stream and loop duration.
The animation probe compares every frame and the loop duration for 100
independent lossless grayscale tracks at 6, 10, 24, 30 and 60 fps. A second
100-case run with predictive frames checked all BGRA bytes and durations.
Public animations are counted separately.

[Windows viewer and thumbnail checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50306676134) ·
[Windows installer and upgrade checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50306676184)

## Stable qualification

[Full qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50340005525) ·
[Windows camera checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50340005533) ·
[Windows setup checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50340005445) ·
[Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50355487175) ·
[Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50355731560)

Revision 013be90 passed the Linux and Windows qualification suites.
The audit verified the 372 source files and all five release assets.
The [release record](../tests/native_release_stage.json) includes SHA-256
digests and per-format results.

The compatibility replay matched all 2,736 expected outcomes, including
known rejections. The viewer decoded 2,302 images and produced 2,294
thumbnails. The professional replay yielded 963 displays and 975
thumbnails from 1,071 cases, matching the 0.1.0 counts. These replays
preceded the final AV1 chroma mask correction. The affected AVIF checks
were repeated after the fix, including 100 additional predictive color
animations. All 600 displayed frames in that set matched the reference
BGRA bytes and timings.

Focused AddressSanitizer and UBSan checks covered selected new raster
and AVIF code, the nine public animations and the 43 camera fixtures.
