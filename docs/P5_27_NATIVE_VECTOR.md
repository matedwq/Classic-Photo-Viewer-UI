# Classic Photo Viewer UI 0.5.9 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.5.9) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/aff4c2c45c7f362c3e9f55849537613c7c6e8ad112e81d101f9475ee2d811926)

[Full regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51088395945) · [Focused Windows checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51088395988) · [Installer upgrades](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51088395963) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51108247925) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51108832099)

## Stage 11

Open TinyVG, Autodesk FLI/FLC and Amiga IFF ANIM. Zoom into WMF, EMF and TinyVG using background redraw. SVG and sticker rendering, MNG timing and ANI frame reuse have also changed. Setup lists 198 extensions and preserves existing choices on upgrade.

Production code uses project C++23. Independent reference programs ran only in the test environment. The viewer never launches PostScript programs, runs SVG scripts or fetches remote resources.

### 0.5.7 · SVG and SVGZ

- Added rectangular dilation and erosion with separable sliding windows, premultiplied color products and bounded intermediate storage. Added atop, xor and arithmetic compositing, CSS mask type and SVG radial gradient focal radius.
- Cached fallback glyph runs, expanded punctuation and interpreted literal XML text escapes. Added SMIL discrete intervals, cubic key splines, skew and rotation along a motion path. Synthetic checks cover discrete boundaries, nonlinear interpolation and morphology followed by xor.
- Text is still a fallback. Complex shaping, arbitrary typefaces, full browser CSS, scripting and the complete SVG filter and animation specifications are outside this renderer.

### 0.5.8 · Animation and thumbnails

- Lottie, dotLottie and TGS share text keyframe selection, alignment, line breaks and literal text handling. ANI keeps up to 4 MiB of repeated cursor images. MNG handles overlaid offsets, transient versus persistent delays and accumulated fractional milliseconds. A 14-frame test loop now takes 1,000 ms instead of 994 ms.
- BPG supports independent IDR sequences with an animation time base. A two-frame test assembled from a real first picture with alpha played for 100 ms. The separate 24 public BPGs all produced first images and thumbnails, including one predictive animation with first-picture support only. No claim of predictive HEVC playback.
- Opaque FLIF thumbnails pass decoded rows into the rational box filter. The checksum reuses predictor storage. One of 15 public samples opened, as in 0.5.6. The other inputs include interlaced and animated encodings and a truncated file. FLIF remains restricted to selected non-interlaced 8-bit stills. Arbitrary MNG object programs and some sticker effects remain unsupported.

### 0.5.9 · Prepared pages and legacy animation

- The visible-region renderer reuses the last image during background refinement. Metafiles and TinyVG now supply prepared vector pages. A page-local cache with a 4 MiB accounting limit reuses paths and document font outlines across translations, with scale-dependent subdivision and the original vertex limits. The cache is optional. Interactive flicker depends on the display and host.
- EPS and PostScript Illustrator previews recognize high-resolution and trailer bounding boxes. Complex print procedures, embedded fonts and some vector operations can still differ. TinyVG 1 handles RGB565, RGBA8888 and floating point colors, compound paths, width changes, gradients, fills and strokes. Variable pens and small strokes can differ from other renderers.
- The new animation readers apply palette changes and delta packets to retained buffers. Explorer uses the first image. Coverage is 8-bit FLI/FLC, ILBM with ByteRun1 and vertical delta methods 5, 7 and 8, up to eight planes. Other ANIM modes and high-color FLIC remain unsupported.

## Real file checks

Counts require the first image and 256 px thumbnail plus the playback checks applicable to that format. The 1,689-file comparison kept all 1,545 prior passes and added one SVG using morphology. The old exact-output comparison flagged 43 existing passes with changed results. These include 26 SVG/SVGZ drawings with text, ten EMFs, six text stickers and one MNG timing correction. This is a regression comparison. It does not establish exact visual parity with the originating applications.

| Extension | Files | 0.5.6 pass | 0.5.9 pass | Changed previous passes |
|---|---:|---:|---:|---:|
| .ani | 100 | 99 | 99 | 0 |
| .emf | 100 | 78 | 78 | 10 |
| .jng | 12 | 12 | 12 | 0 |
| .json | 98 | 97 | 97 | 5 |
| .lottie | 70 | 70 | 70 | 1 |
| .mng | 9 | 7 | 7 | 1 |
| .svg | 1000 | 929 | 930 | 22 |
| .svgz | 100 | 64 | 64 | 4 |
| .tgs | 100 | 99 | 99 | 0 |
| .wmf | 100 | 90 | 90 | 0 |

All six [TinyVG examples](https://tinyvg.tech/) opened and produced thumbnails. The four [Autodesk samples](https://samples.ffmpeg.org/fli-flc/) and four [Amiga samples](https://samples.ffmpeg.org/anim/) opened, played and rewound. An offline FFmpeg comparison covered all 751 declared FLI/FLC frames exactly, excluding four extra loop transition pictures emitted by the reference. ANIM had 477 of 492 exact frames. On anim8s_8bpp.anim, 15 frames differed with mean absolute error 0.000382 across the full BGRA sequence and a peak component error of 216. Our three encodings of that same 8-plane scene yielded identical sequences. The independent discrepancy remains unresolved.

## Performance

Median milliseconds from five runs per file after warmup and then across files. Alternating Linux x64 binaries on the same shared host, compressed bytes already in memory. Only identical first-image and thumbnail fingerprints were used for comparisons. The EPS and AI inputs are generated. The others are public. New formats lack a timing baseline. Small differences can reflect machine load. These measurements include both improvements and slowdowns.

| Type | Files | 256 px before | 256 px now | Open before | Open now |
|---|---:|---:|---:|---:|---:|
| svg | 7 | 0.057 | 0.057 | 0.041 | 0.040 |
| svgz | 7 | 4.873 | 5.156 | 4.799 | 5.714 |
| json | 7 | 2.685 | 2.678 | 3.798 | 4.732 |
| lottie | 7 | 2.375 | 2.403 | 3.833 | 3.648 |
| tgs | 7 | 4.395 | 4.040 | 5.136 | 5.064 |
| ani | 7 | 0.096 | 0.080 | 0.082 | 0.085 |
| mng | 7 | 0.065 | 0.067 | 0.059 | 0.055 |
| wmf | 7 | 0.317 | 0.248 | 3.373 | 2.441 |
| emf | 7 | 0.241 | 0.214 | 0.304 | 0.300 |
| eps | 5 | 0.013 | 0.012 | 0.010 | 0.011 |
| ai | 5 | 0.020 | 0.022 | 0.019 | 0.019 |
| bpg | 24 | 24.353 | 25.157 | 23.735 | 22.500 |
| flif | 1 | 0.022 | 0.026 | 0.013 | 0.010 |
| flc | 2 | — | 0.573 | — | 0.127 |
| fli | 2 | — | 1.008 | — | 0.194 |
| anim | 4 | — | 0.322 | — | 0.284 |
| tvg | 6 | — | 1.550 | — | 2.369 |

### Windows x64 Explorer provider

The independent audit requested five DIBs at each edge from the qualified DLL via COM. All 75 requests succeeded and repeated outputs matched. Times are medians in milliseconds, excluding Explorer scheduling and its disk cache.

| File | 96 px | 128 px | 256 px | 512 px | 1024 px |
|---|---:|---:|---:|---:|---:|
| chart.tvg | 1.609 | 1.771 | 2.377 | 4.144 | 4.757 |
| comic.tvg | 3.438 | 3.717 | 4.670 | 7.541 | 7.486 |
| tiger.tvg | 7.009 | 7.867 | 10.252 | 15.446 | 17.702 |

## Regression and release

- All 158 local CTest cases passed. The compatibility corpus matched 2,736 expected outcomes, with 2,710 opens and 2,710 thumbnails, including partial results and posters. The professional corpus covered 1,071 files, 1,038 displays and 1,039 thumbnails. Counts across suites overlap.
- The Internet replay matched 1,002 cases at five edges, 977 readable. All 3,412 TIFF dispatch checks matched, 237 malformed cases were rejected and 400 JPEG header variants passed. Tests also covered 144 JPEG groups, 63 JPEG XT bases, 40 JPEG 2000 cases, 2,048 orientation checks and 900 generated scientific images.
- Exact WebP checks covered 17,403 frames in 300 files and 337 frames in seven animated YTLR examples. The 135-file GIF comparison matched all delays and 6,106 of 6,125 visible frames, unchanged from the previous release. APNG covered 905 frames across 97 sequences. The maximum channel error was one. Additional tests included 300 generated AVIF sequences and 124 public AVIF frames.
- Windows installation, upgrade, thumbnail and removal tests passed. The release audit tied the executable, installer, DLL and 444 source files to the qualified revision. The public downloads were verified against their SHA-256 values and the source archive against the clean source tree.

[Machine-readable results, input hashes and release asset checksums](../tests/native_release_stage.json)
