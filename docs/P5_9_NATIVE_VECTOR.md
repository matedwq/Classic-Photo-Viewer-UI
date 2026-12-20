# Classic Photo Viewer UI 0.1.9 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.9) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/a303d45a4e569330056721a5d48bf38efea203c951c528afdfb5eeeea667596f)

[Full regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50587841926) · [Windows installation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50587841913) · [RAW and professional formats](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50587841959) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50595332407) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50595484675)

## Native vectors, cursors and animation

Windows x64. The application and the optional Explorer provider render in project C++23.
The [release README](RELEASE_0.1.9_README.md) describes supported subsets and known limits.
Use **File → Open → Animation and stickers** or drop a Lottie JSON document onto the viewer.
Windows registration covers seven new extensions. General JSON files keep their existing associations.

SVG uses an active edge list for long paths and keeps the original subpixel intersections.
The renderer adds local pattern tiles, markers, gradient inheritance, CSS parent selectors,
SMIL key times and color changes, basic text paths and spans, Cyrillic glyphs, component
transfer and additional blend modes. External links, scripts and downloaded fonts are disabled.
WMF and EMF drawing records are interpreted directly. Selected EMF+ records provide an
alternative to the classic drawing stream. ANI indexes cursor images and rate/sequence tables.
MNG and JNG reuse native PNG and JPEG decoding. Lottie, TGS and dotLottie share keyframe
sampling, a bounded document tree and a per-player cache of embedded raster layers.
The viewer does not extract archives to disk. Explorer seeks to independent samples if the
initial Lottie frame is transparent.

## Public corpus

[Input manifest](../tests/p59_vector_corpus.jsonl) · [Native replay driver](../tests/p59_vector_probe.cpp) · [Generated tests](../tests/scene_tests.cpp)

The 1,689 distinct public inputs are grouped by content where known. The Lottie row
includes 15 plain JSON files distributed with a .lottie suffix. The dotLottie row
counts ZIP containers. JSON documents unrelated to animation were excluded.
The search yielded fewer than 100 distinct JNG, MNG and dotLottie containers in this run.
Generated tests are separate. The repository contains links and hashes, no sample images.

| Format | Files | First image and 256 px thumbnail | Nonempty alpha in thumbnail | Thumbnail median / p95 (ms) |
|---|---:|---:|---:|---:|
| SVG | 1,000 | 929 | 925 | 0.050 / 0.567 |
| SVGZ | 100 | 64 | 64 | 3.357 / 24.626 |
| WMF | 100 | 89 | 85 | 0.180 / 5.322 |
| EMF including EMF+ | 100 | 78 | 73 | 0.267 / 3.204 |
| ANI | 100 | 99 | 99 | 0.063 / 0.182 |
| MNG | 9 | 7 | 7 | 0.118 / 0.279 |
| JNG | 12 | 12 | 12 | 0.154 / 0.282 |
| Lottie | 113 | 112 | 112 | 1.275 / 12.929 |
| dotLottie | 55 | 55 | 55 | 3.422 / 38.077 |
| TGS | 100 | 99 | 99 | 2.945 / 15.109 |
| **Total** | **1,689** | **1,544** | **1,531** | |

A display result means the native decoder returned a first raster. The thumbnail column
also requires the shell decoding entry point to produce a valid surface. Thirteen surfaces
were fully transparent. A nonzero alpha channel cannot guarantee visual fidelity.
Among the 145 rejected files are an invalid ANI, a truncated MNG, an MNG requiring
object and delta composition, a layerless TGS and an externally linked Lottie.
Complex metafiles and SVG/SVGZ documents still have the most gaps. A file can contain
unsupported commands even when part of it is rendered. Text uses built-in approximations.
Script-bearing documents, external resources and unsupported filter graphs are outside
the supported subset. SVGZ, dotLottie and some TGS thumbnails exceeded the 15 ms goal.

### Repeated thumbnail requests

The [size probe](../tests/p59_thumbnail_sizes.cpp) decoded each of the 1,544
accepted inputs twice at four sizes. All 6,176 pairs agreed byte for byte.
The probe checked dimensions, buffer lengths and premultiplied BGRA bounds.
Its peak resident memory was 35.4 MiB on Linux, including both returned surfaces.
This is a sequential probe and does not measure the complete Explorer process.

| Maximum edge | Visible alpha | Median (ms) | p95 (ms) |
|---|---:|---:|---:|
| 32 | 1,530 | 0.062 | 4.546 |
| 96 | 1,530 | 0.038 | 5.130 |
| 256 | 1,531 | 0.038 | 6.426 |
| 512 | 1,532 | 0.038 | 8.144 |

These aggregate timings include the first decode of each pair from memory.
Sizes were tested in ascending order. The distribution across formats is
uneven and small paths can disappear at reduced sizes.

### Playback

The indexed animation pass visited all 76,479 frames in 368 multi-frame inputs with
a requested edge of 128 pixels. This excludes the open-ended SVG timeline. There
were 350 sequences with at least one pixel change at that size. One long JSON
composition contributes 32,400 identical frames to this count.
A second pass used ScenePlayback at native size on the same 368 sequences and
all 76,479 frames. It checked the first frame against the ordinary decoder, delay
and index progression, frame buffer sizes, end of play, and return to the first
frame for looping inputs. The 350 changing sequences also showed changes at
full size. The remaining 18 may be intentionally static or use unsupported features.
These tests exercise frame delivery and timing. They do not establish visual
equivalence to a browser or to a design application for every frame.

To repeat the measurements, build the Release configuration and compile the
standalone probe against libcpv_thumbnail_core.a and libcpv_codec.a with the
project include directory, C++23 and pthreads. Verify the SHA-256 of each local
file against the manifest before replay. Pipe one local path per line into the
probe. Pass --native to exercise the full viewer playback clock and loop boundary.
The default run requests animation samples at 128 px. Both runs time the first
native image and a 256 px thumbnail. Output fields after the path give the
detected format, thumbnail microseconds, thumbnail fingerprint and alpha sum,
open microseconds, image fingerprint, optional frame count, changed frame count,
duration in milliseconds and status. The small rolling fingerprints are intended
only for comparing test runs.

## Speed and quality

Six alternating pairs per file on the same shared Linux x64 machine, GCC 14.2 Release.
The previous build opened 864 of the 1,000 SVG documents. All 864 still opened.
The native first image and thumbnail pixel fingerprints both agreed on 825 inputs.
All 39 changed rasters contain text. The new text implementation handles additional
glyphs, text positioning, font styles and spans. Fingerprint agreement is a regression
indicator. The 39 changed images were not independently certified pixel-perfect.

| Operation on 864 shared SVG files | 0.1.8 mean | 0.1.9 mean | Median before / after | p95 before / after |
|---|---:|---:|---:|---:|
| Open | 118.47 µs | 97.95 µs | 26 / 26.5 µs | 421.5 / 373.5 µs |
| Render at 256 px | 102.77 µs | 85.92 µs | 37 / 39.5 µs | 363.5 / 317.5 µs |

The paired comparison times decode_extra on bytes already in memory. Each statistic
uses per-file medians. Means fell by 17.3% for opening and 16.4% for thumbnail
rendering, while the median rose slightly. For the 825 inputs with matching fingerprints,
mean opening time went from 86.98 to 72.14 µs and mean thumbnail rendering time from
80.06 to 67.14 µs. The public corpus table measures one decode_thumbnail call per file,
including native output conversion. All timings exclude disk I/O, Windows startup and
Explorer caching. Other tests ran concurrently. Individual timings vary.

## Regression

- All 158 CTest cases passed. The new generated fixtures check exact colors, timing,
  alpha, loop completion, patterns, gradient inheritance, corrupt data and archive CRCs.
  The affected readers also passed the new tests with AddressSanitizer and UBSan.
- All 2,736 previous compatibility outcomes matched, including negative cases.
  There were 2,687 first images and 2,686 thumbnails. The additional professional
  corpus returned 963 displays and 975 thumbnails from 1,071 inputs.
- TIFF direct and dispatched results matched on 3,412 generated inputs and 237
  malformed cases were rejected. All 220 TIFF and BigTIFF survey files still opened
  with thumbnails. JPEG checks covered 400 header gaps and 144 groups of four coding
  variants. HEIF stream checks covered 19 sources, 57 thumbnails and 53 sequence frames.
- Independent animated WebP comparisons covered 17,403 frames plus 337 YTLR frames.
  The sensor replay opened and thumbnailed 100 X3F and two SRF files.
- The first Windows installation run passed migration from 0.1.8 but used the
  earlier 88-position selection for a clean installation. Updating the fixture
  to use 95 positions enabled an exact check of all seven new associations.
  The production source tree was unchanged by this test correction.
- [Release record](../tests/native_release_stage.json) lists the qualified revision,
  Windows upgrade run, independent audit, publication and verified downloads.
