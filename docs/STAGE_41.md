# Stage 41 · Classic Photo Viewer UI 1.3.6

[Stage branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage41-1.3.6) · [Roadmap](ROADMAP_AFTER_1.3.0.md#41--layered-artwork) · [Installation and build instructions](RELEASE_1.3.6_README.md)

Windows x64 (AMD64), Windows ARM64 and macOS on Apple silicon (arm64) share the project’s C++23 decoders. This release adds MediBang Paint, expands layered artwork rendering and improves large PNG and WebP paths. The registry has 230 extensions. The Windows installer appends MDP after the existing associations to preserve the indices in older installation records. macOS registers it with the app and Quick Look.

## Performance changes

* PNG thumbnails on ARM64 integrate complete vertical footprints from the native scanlines. Adjacent footprints can share one boundary row. The strip is bounded at 2 MiB, with separate column sums. The vector path retains the exact area weights, including alpha, through both passes. The scalar integrator handles other sizes and geometries. ARM64 alpha sums apply the common interior weight once per column.
* Lossy WebP uses whole-row predictors and short paths for zero and DC-only transforms. Larger frames can reconstruct and filter luma alongside chroma. Each plane retains its original neighbour order. The shared decoder lane budget and the serial setting still apply.
* Lossless WebP can read a short green prefix and three fixed-width literals from one bit window. The Apple silicon path reverses bit order with a native instruction. Other codebooks, short tails and longer codes retain checked decoding. CPV-2 inputs, scoring and defaults are unchanged.

## Layered artwork

| Family | Display path and scope |
| --- | --- |
| MediBang Paint and compatible FireAlpaca MDP | The mdipack directory resolves named PAC packets. The reader composites sparse BGRA tiles, single-colour ink, stored glyph rasters at their text origins, offsets, visibility, opacity, pass-through and isolated folders, clipped paint stacks and supported blend modes. Small requests can read just the header, XML and leading thumbnail. A missing expanded-size hint is acceptable only with validated lengths and exact decompression. |
| Adobe Photoshop PSD and PSB | Prefer a valid compatibility image. If it is absent or damaged, the raster stack can handle unrestricted pass-through folders, darker/lighter colour selection, invert, threshold, posterize, composite levels and hard-edged local-angle legacy RGB drop shadows. Adjustment strength uses the existing raster or vector coverage, clipping and opacity. Adjustments preserve backdrop alpha. The title uses the actual decoder result even if the saved raster failed. |
| Affinity Photo, Designer and Publisher | Supported rectangle documents now accept six-component affine transforms. The stored view comparison remains in place. More complex spreads can still use a labelled thumbnail. |
| Procreate | The saved composite accepts compact or padded edge tiles in supported LZO and LZ4 streams. A usable Quick Look thumbnail remains a preview if the composite cannot be read. |
| Clip Studio Paint | Read only the bounded SQLite table data for canvas previews. The reader looks for a matching dimensions and PNG tuple across column positions and retains the largest matching preview it finds. |
| CorelDRAW and PHOTO-PAINT | CorelDRAW recognises top-down display bitmaps and additional indexed DIB depths supported by the BMP reader. An available saved page takes priority over an unrelated thumbnail. PHOTO-PAINT handles 8-bit grayscale projections as well as RGB. The RGB object and mask recovery path remains available. |
| Krita and OpenRaster | Additional blend spellings include grain extract and merge. Unsupported Krita stacks can fall back to a stored preview even after a failed merged raster. A valid merged image retains its saved-composite status. |
| GIMP XCF | Grain extract and grain merge are available for legacy and current mode IDs. |
| Paint.NET | The thumbnail provider can read the bounded PDN3 XML prefix. Unsupported paint data can use the stored PNG preview even when document indexing succeeded. |
| Aseprite | For files that enable group blending, isolate nested groups and apply their blend and opacity to the combined child pixels. This preserves overlap between siblings. Files without the group flag keep the previous path. |

### Artwork verification and limits

The [MDP manifest](stage41-mdp.jsonl) pins 158 distinct public files by URL and SHA-256. The native reader obtained 158 distinct full-canvas pixel fingerprints from layers and produced thumbnails at 96, 128, 256, 512 and 1024 pixels for all of them. The largest canvas was 5,261 × 7,440. Eight documents exceeded 16,777,216 source pixels. The bounded tile renderer uses the larger coded-canvas limit while retaining the separate limit on allocated thumbnail surfaces. Fingerprints use the same unsigned BGRA byte recurrence as [the layered replay tool](../tests/p61_layers_probe.cpp), starting at zero and multiplying by 131 before adding each byte, modulo 2⁶⁴. The manifest contains measurements and source links. No drawings are shipped.

An independent replay of 551 existing artwork fixtures compared 1.3.5 with 1.3.6 on Linux AMD64. Dimensions, first-frame and 256-pixel thumbnail fingerprints, frame counts and preview outcomes were unchanged. Of these, 548 produced both images, including 31 preview results. Three existing fixtures still yielded no display or thumbnail. The Photoshop group-divider sample lacks a readable compatibility raster and contains no visible paint layers. A second Photoshop input ends before its layer data. The Aseprite header declares zero frames. The [existing manifest](../tests/p61_layers_corpus.jsonl) identifies these cases by digest prefixes 272d1f6e, 88d297e6 and c925e91b.

The [native checks](../tests/stage41_tests.cpp) use known pixel values for PSD and PSB pass-through adjustments, projection reporting, packet bounds, clipping and overlapping sprite groups. They compare RGB, opaque four-channel and alpha-weighted thumbnail integration with scalar filtering at five output sizes. The [earlier artwork checks](../tests/stage30_tests.cpp) now also verify padded Procreate tiles.

These are viewing paths. The tests do not establish visual parity with every authoring application. Clip Studio Paint and CorelDRAW still depend on stored previews. Procreate uses a saved composite or preview. Arbitrary Affinity geometry, Photoshop per-channel adjustment curves, feathering, blurred shadows, general layer styles and all blend colour spaces are outside the supported subset. MDP halftones, arbitrary masks, editable text shaping, rotated text and animation timelines are not reconstructed. Unsupported artwork may require an embedded view or fail if none is usable.

### Reproducing the MDP checks

On Linux AMD64 the median over the 158 files was 31.28 ms to read the layer stack and render its first frame, and 0.34 ms to request the 256 px thumbnail separately. For the 71 canvases of at least one million pixels the medians were 116.88 ms and 0.49 ms. These single-pass values came from a separate serial replay with the offline probe, after the compatibility load ended. All 948 pixel fingerprints matched the earlier concurrent run. They exclude reading the file into memory and computing the fingerprints. A small stored thumbnail can serve a 256 px request. Larger requests can require compositing the drawing. MDP was unavailable in 1.3.5.

Build the [offline probe](../tools/stage41_mdp.cpp) in the stage branch. For each manifest entry, verify the local file against its SHA-256 and pass that file to the probe.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target cpv_thumbnail_core
g++ -std=c++23 -O2 -Isrc -Ibuild/generated tools/stage41_mdp.cpp build/libcpv_thumbnail_core.a build/libcpv_codec.a -pthread -o mdpcheck
./mdpcheck drawing.mdp
```

Each result starts with `LAYERS`, width and height. The six pairs that follow give the BGRA fingerprint and time in microseconds for the image and the five thumbnail sizes in ascending order.

## Performance summary

CPV-2 Standard with automatic scheduling and SIMD, in points. Higher is better. Each pair compares 1.3.5 with 1.3.6 on the same host. The table uses the arithmetic mean of every completed automatic run per version in this qualification. For Apple silicon it includes both test orders. The tables below show the two orders separately. Hosted CPUs are shared. Treat small changes and differences between test orders with caution.

| Platform | Runs per version | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2 | 17,672.5 → 18,520.6 (+4.80%) | 22,293.5 → 23,995.0 (+7.63%) | 86,360.0 → 89,474.6 (+3.61%) | 21,197.3 → 22,247.9 (+4.96%) |
| Windows ARM64 | 2 | 16,489.6 → 17,024.9 (+3.25%) | 19,291.0 → 20,376.8 (+5.63%) | 85,851.0 → 87,264.2 (+1.65%) | 19,755.1 → 20,410.9 (+3.32%) |
| macOS Apple silicon (arm64) | 4 | 18,258.6 → 20,262.1 (+10.97%) | 25,696.6 → 23,981.2 (-6.68%) | 84,240.3 → 82,653.3 (-1.88%) | 21,963.5 → 23,699.3 (+7.90%) |

### Reading the results

* On the hosted Apple M1 the CPV-2 PNG 256 px case took 3.4% less time across the four runs. It improved by 12.0% in the first order and slowed by 6.9% in the other order. The end-to-end 12 MP PNG file test below includes the reader used by Quick Look. Its first 256 px request took 32.4% less time, and the repeat median fell by 8.6%. The first 1024 px request took 4.1% longer. The file test bypasses the Finder thumbnail cache.
* CPV-2 WebP decoding took 6.4% less time for 4 MP lossless and 20.4% less for 12 MP lossy on the Mac. First opens from disk varied more. The generated lossy file improved by just 0.9%, and the 3648 × 2736 public WebP by 28.5% in the separate 18-file run. In that run the two PNG full opens together took 3.0% longer and the highest measured process RSS rose from 174.0 to 184.5 MiB.
* On Mac the CPV-2 thumbnail and animation scores fell 6.68% and 1.88%. Averaging the four per-run medians, HEIC, AVIF and JPEG XL thumbnails took 19.6%, 15.5% and 9.4% longer respectively. HEIC and JPEG XL changed direction with run order. The independent file test spent 6.5% and 4.1% less time across its 50 thumbnail requests in the two orders. These are separate workloads and hosted timings vary.
* Windows showed a shorter 12 MP lossy WebP decode on both architectures. The mean CPV-2 median changed from 210.11 to 140.35 ms on AMD64 and from 202.48 to 121.19 ms on ARM64. A 256 px PNG thumbnail took 44.72 → 44.24 ms and 59.66 → 56.20 ms respectively.

### Selected CPV-2 timings on Apple silicon

The table uses the mean of the reported per-run medians and p95 values for each CPV-2 case on Apple M1 (Virtual). Each version has 4 runs. A negative time change means less time. The two run orders and all other cases appear below.

| Input | 1.3.5 ms | 1.3.6 ms | Time change | p95 ms, 1.3.5 → 1.3.6 |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 51.15 | 47.82 | -6.5% | 55.96 → 51.86 |
| JPEG 24 MP progressive | 149.55 | 145.70 | -2.6% | 165.39 → 164.53 |
| JPEG 48 MP baseline | 156.41 | 113.08 | -27.7% | 193.24 → 180.92 |
| PNG 4 MP RGB | 8.71 | 8.53 | -2.1% | 10.15 → 9.75 |
| PNG 12 MP RGBA | 79.79 | 70.85 | -11.2% | 113.56 → 79.80 |
| WebP 4 MP lossless | 3.52 | 3.29 | -6.4% | 4.96 → 4.25 |
| WebP 12 MP lossy | 126.08 | 100.30 | -20.4% | 135.30 → 110.34 |
| JPEG 256 px | 19.69 | 19.22 | -2.4% | 23.37 → 25.18 |
| PNG 256 px | 58.82 | 56.81 | -3.4% | 69.28 → 68.87 |
| WebP 256 px | 111.35 | 107.73 | -3.3% | 125.28 → 119.68 |
| GIF 800 x 600 | 2.89 | 3.49 | +20.6% | 3.09 → 4.51 |
| Animated WebP 1080p | 22.01 | 19.59 | -11.0% | 32.17 → 23.53 |
| APNG 1080p | 32.75 | 32.56 | -0.6% | 43.69 → 34.99 |

### PNG from a file on Apple silicon

The 12 MP RGBA file went through the thumbnail function used by Quick Look. The table combines both run orders. Each cell shows milliseconds for 1.3.5 → 1.3.6 and the relative time change. The first request at each size runs in a process that has already opened the photo. The two right columns average the per-run medians and p95 values from nine additional requests at 256 px and five at each other size. All fifty thumbnail outputs from the ten-file test set matched byte for byte across versions in both orders.

| Edge | First request | Repeat median | Repeat p95 |
| --- | ---: | ---: | ---: |
| 96 px | 78.30 → 67.25 (-14.1%) | 68.00 → 68.03 (+0.0%) | 79.73 → 82.22 (+3.1%) |
| 128 px | 66.21 → 59.88 (-9.6%) | 71.75 → 65.65 (-8.5%) | 80.37 → 70.91 (-11.8%) |
| 256 px | 91.69 → 61.99 (-32.4%) | 68.40 → 62.51 (-8.6%) | 92.01 → 78.45 (-14.7%) |
| 512 px | 71.18 → 62.75 (-11.8%) | 76.59 → 70.81 (-7.5%) | 89.33 → 79.16 (-11.4%) |
| 1024 px | 79.45 → 82.69 (+4.1%) | 90.82 → 84.32 (-7.2%) | 105.74 → 102.19 (-3.4%) |

### Public PNG and WebP files on Apple silicon

[Apple silicon comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51980800608) · [Native probe](../tools/stage41_mac.cpp) · [Source files and digests](../tests/compatibility_corpus.jsonl)

Each file ran in eight fresh processes with the file cache enabled, in the orders ABBA and BAAB. A is 1.3.5 and B is 1.3.6. The native timer covers the first 256 px thumbnail request for a PNG or opening a WebP through the viewer up to the first frame. Launch, verification and on-screen presentation are excluded. All dimensions and output pixel SHA-256 values matched across versions. The table sums the four-run median for each file. The 0.4% change across all PNG files is too small to establish a general speedup. The larger-file rows are subsets. There are many small files, including 84 PNGs of 512 × 512. These do not exercise the ARM64 path for reductions of at least four times on both axes.

| Request | Source size | Files | 1.3.5 ms | 1.3.6 ms | Time change | Faster files |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| PNG 256 px | All | 100 | 813.43 | 809.87 | -0.4% | 46 |
| PNG 256 px | ≥ 1 MP | 5 | 262.97 | 258.29 | -1.8% | 4 |
| PNG 256 px | < 1 MP | 95 | 550.46 | 551.58 | +0.2% | 42 |
| WebP first image | All | 100 | 505.07 | 449.90 | -10.9% | 68 |
| WebP first image | ≥ 1 MP | 3 | 351.21 | 301.72 | -14.1% | 1 |
| WebP first image | < 1 MP | 97 | 153.86 | 148.19 | -3.7% | 67 |

## Opening files on Apple silicon

The 15 files contain the generated CPV-2 photo streams written to disk under extensionless names. The two orders each contribute two runs per version. Each run starts a separate process per input. The first open includes the file read and production Media constructor with an empty viewer cache. The filesystem cache stays enabled. Repeated opens can use the viewer cache. A repeat is the median of the next five opens. The test excludes executable launch, display conversion to Core Graphics and drawing. Full image dimensions and CRC32 agree on every open. Quick Look checks all output bytes independently.

Each input below shows the mean of four first opens and the mean of four repeat medians in milliseconds. The total is a sum across the 15 inputs. The total percentage compares the sums. Negative percentages mean less time.

| Input | First 1.3.5 | First 1.3.6 | Change | Repeat 1.3.5 | Repeat 1.3.6 | Change |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 62.803 | 71.033 | +13.104% | 0.535 | 0.532 | -0.530% |
| JPEG 24 MP progressive | 271.569 | 284.256 | +4.672% | 159.282 | 164.702 | +3.403% |
| JPEG 48 MP baseline | 135.733 | 115.934 | -14.587% | 110.565 | 116.530 | +5.395% |
| PNG 4 MP RGB | 18.990 | 14.472 | -23.792% | 0.126 | 0.102 | -19.224% |
| PNG 12 MP RGBA | 85.674 | 89.091 | +3.988% | 1.192 | 1.093 | -8.300% |
| WebP 4 MP lossless | 13.953 | 8.179 | -41.382% | 0.188 | 0.165 | -12.404% |
| WebP 12 MP lossy | 127.686 | 126.529 | -0.906% | 0.227 | 0.196 | -13.748% |
| HEIC 12 MP 8-bit | 174.447 | 172.257 | -1.255% | 0.091 | 0.078 | -14.806% |
| HEIC 48 MP 10-bit | 491.453 | 493.399 | +0.396% | 469.459 | 483.155 | +2.917% |
| AVIF 4 MP 8-bit | 163.608 | 150.031 | -8.299% | 0.087 | 0.079 | -9.061% |
| AVIF 12 MP 10-bit | 445.697 | 462.130 | +3.687% | 0.152 | 0.157 | +2.891% |
| JPEG XL 12 MP lossy | 122.204 | 132.426 | +8.365% | 0.164 | 0.142 | -13.482% |
| JPEG XL 24 MP lossless | 632.801 | 546.009 | -13.715% | 544.327 | 523.467 | -3.832% |
| BMP 12 MP | 24.493 | 29.139 | +18.970% | 16.253 | 15.041 | -7.458% |
| BMP 48 MP | 98.453 | 87.277 | -11.352% | 59.371 | 57.403 | -3.316% |
| **Total** | 2869.563 | 2782.162 | -3.046% | 1362.020 | 1362.842 | +0.060% |

The following table keeps the four runs separate. Runs 1 and 2 put the new version first in the four-process comparison for each file. Runs 3 and 4 put the old version first. Each cell is a sum over the 15 inputs in milliseconds. The median gives the middle of the four run totals. Relative variation is the population standard deviation divided by the mean.

| Operation | Version | Run 1 | Run 2 | Run 3 | Run 4 | Median | Relative variation |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| First | 1.3.5 | 2815.67 | 2834.49 | 3142.89 | 2685.21 | 2825.08 | 5.85% |
| First | 1.3.6 | 2931.60 | 2615.01 | 2906.93 | 2675.11 | 2791.02 | 5.00% |
| Repeat | 1.3.5 | 1367.57 | 1432.54 | 1334.69 | 1313.27 | 1351.13 | 3.31% |
| Repeat | 1.3.6 | 1458.85 | 1330.84 | 1352.85 | 1308.83 | 1341.84 | 4.22% |

## First opens on public files

[Separate Apple silicon run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51979435391) · [Measurement tool](../tools/stage38_first.cpp) · [Input manifest](../tests/compatibility_corpus.jsonl)

Each input is identified by its one-based manifest line and verified against its SHA-256 before opening. Four separate processes per input and version use the two orders ABBA and BAAB. A is 1.3.5 and B is 1.3.6. The timer includes reading the local file and constructing the macOS viewer’s Media object up to the first image. It excludes launching the executable, drawing to the screen and verifying the entire BGRA surface. The operating system file cache remains enabled. All eight results for each file had the same dimensions and pixel SHA-256. RSS measures the peak for each separate process just after opening, including process overhead.

The rows show medians in milliseconds and peak RSS in MiB across four runs. The total time adds the per-file medians. The last row uses the largest measured RSS in each version.

| Line | File | Dimensions | 1.3.5 ms | 1.3.6 ms | Change | Peak RSS 1.3.5 → 1.3.6 |
| ---: | --- | --- | ---: | ---: | ---: | ---: |
| 1190 | JPG | 4032 × 3024 | 138.04 | 137.15 | -0.6% | 61.2 → 61.2 |
| 1187 | JPG | 4608 × 3456 | 131.06 | 135.41 | +3.3% | 75.2 → 75.2 |
| 1220 | JPG | 4080 × 3072 | 99.56 | 96.88 | -2.7% | 60.5 → 60.5 |
| 1235 | JPG | 4032 × 3024 | 93.12 | 87.83 | -5.7% | 56.6 → 56.6 |
| 1280 | JPG | 3264 × 2448 | 48.28 | 47.83 | -0.9% | 38.1 → 38.2 |
| 1915 | HEIC | 3024 × 4032 | 468.48 | 465.47 | -0.6% | 97.0 → 97.1 |
| 1887 | HEIC | 4032 × 3024 | 484.52 | 460.23 | -5.0% | 96.4 → 95.9 |
| 1888 | HEIC | 3024 × 4032 | 488.84 | 488.97 | +0.0% | 143.9 → 142.9 |
| 1899 | HEIC | 3024 × 4032 | 861.74 | 879.24 | +2.0% | 95.2 → 95.2 |
| 1909 | HEIC | 3000 × 4000 | 121.01 | 125.55 | +3.7% | 137.8 → 138.1 |
| 1986 | AVIF | 2048 × 858 | 483.26 | 485.24 | +0.4% | 58.3 → 53.4 |
| 2048 | AVIF | 6400 × 2880 | 698.04 | 686.53 | -1.6% | 172.7 → 172.9 |
| 1977 | AVIF | 3078 × 2048 | 209.32 | 213.28 | +1.9% | 77.7 → 77.8 |
| 2041 | AVIF | 2048 × 858 | 156.06 | 162.61 | +4.2% | 32.5 → 33.3 |
| 1479 | PNG | 2048 × 1641 | 56.57 | 56.51 | -0.1% | 34.0 → 34.1 |
| 1485 | PNG | 2048 × 858 | 26.53 | 29.09 | +9.7% | 14.2 → 14.2 |
| 1708 | WEBP | 3648 × 2736 | 197.74 | 141.38 | -28.5% | 85.5 → 85.6 |
| 2158 | JXL | 2268 × 1512 | 96.38 | 95.89 | -0.5% | 62.3 → 62.3 |
| | **Total** | | **4858.56** | **4795.10** | **-1.3%** | 174.0 → 184.5 |

Across all 72 opens per version, the median was 150.98 → 143.55 ms and nearest-rank p95 was 851.32 → 858.74 ms. The sample emphasises HEIC, AVIF and phone JPEGs. These timings depend on the chosen files and the host.

## Release qualification

[Qualified revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/c27b04b5fe67c54034e27d710ec88e4812458970abbc8e5930dec00dfb8399ec) · [Native platforms and portable regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51979435358) · [Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51979435309)

The installer targets are Windows x64, Windows ARM64 and Apple silicon. Linux runs the portable regression suite on both CPU architectures. The last two columns show one synthetic 16,000 × 12,500 grayscale JPEG and a 1,027 × 513 corner region, timed separately in milliseconds. They measure a generated fixture in a test process, without disk I/O or window presentation.

| Platform | CTest passed | Failed | Skipped | Overview ms | Region ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 192 | 0 | 0 | 573.01 | 1.59 |
| Windows ARM64 | 192 | 0 | 0 | 1287.39 | 1.99 |
| macOS Apple silicon (arm64) | 188 | 0 | 0 | 560.33 | 1.74 |
| Linux AMD64 | 186 | 0 | 0 | 1013.60 | 2.63 |
| Linux ARM64 | 186 | 0 | 0 | 852.66 | 1.82 |

The Windows checks exercise install and cleanup, update selection, viewer and diagnostic windows, report export, Explorer components and the benchmark UI. The Apple run checks the AppKit bundle, Quick Look extension, native architecture and package contents. The three platform source builds exclude development fixtures. The release gate checks the tag's production files, the architecture and embedded Windows payloads, and the six uploaded digests. The macOS app carries an ad hoc signature. The package is unsigned and has no Apple notarisation. The Windows installers are unsigned. Hosted checks cannot cover every physical monitor, local policy or shell cache.

### Compatibility replay

The [compatibility corpus](../tests/compatibility_corpus.jsonl) covered 2,736 entries (2,736 distinct SHA-256 digests, 35.71 GB). All expected classifications matched. Both display and thumbnail succeeded for 2,718 entries. These include 25 partial images, 5 base results and 2 posters. The animation pass checked 12,123 frame records. These are compatibility outcomes. Pixel equivalence was tested separately.

The 18 remaining rejections are unchanged from 1.3.5. Five HEICs hit a container range, box size, item information, location or HEVC coefficient check. Nine JPEG XL files hit directory, prefix, split, brand, reference or size limits. Three GIFs and one APNG were rejected by their stream parsers. Some are negative fixtures. This is not an estimate of the share of valid photos that fail in everyday use.

| Group | Files | Image | Thumbnail | Partial | Base | Poster | Frames |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| animated-gif | 135 | 135 | 135 | 0 | 0 | 0 | 6125 |
| animated-webp | 108 | 108 | 108 | 0 | 0 | 0 | 5998 |
| apng | 100 | 99 | 99 | 18 | 0 | 2 | 0 |
| arw | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| avif | 100 | 100 | 100 | 0 | 1 | 0 | 0 |
| bigtiff | 120 | 120 | 120 | 0 | 0 | 0 | 0 |
| bmp | 100 | 100 | 100 | 5 | 0 | 0 | 0 |
| cr2 | 104 | 104 | 104 | 0 | 0 | 0 | 0 |
| cr3 | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| dng | 104 | 104 | 104 | 0 | 0 | 0 | 0 |
| gif | 100 | 97 | 97 | 0 | 0 | 0 | 0 |
| heic | 187 | 182 | 182 | 0 | 4 | 0 | 0 |
| jpg | 200 | 200 | 200 | 1 | 0 | 0 | 0 |
| jxl | 100 | 91 | 91 | 0 | 0 | 0 | 0 |
| nef | 104 | 104 | 104 | 0 | 0 | 0 | 0 |
| nrw | 174 | 174 | 174 | 0 | 0 | 0 | 0 |
| orf | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| pef | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| png | 100 | 100 | 100 | 1 | 0 | 0 | 0 |
| raf | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| rw2 | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| srw | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| tiff | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| webp | 100 | 100 | 100 | 0 | 0 | 0 | 0 |

Supplementary replays overlap with the main corpus. Counts are kept separate.

* The Linux AMD64 comparison used both native builds on the same 200 JPEG, 100 PNG and 100 WebP files from the compatibility corpus. The output dimensions and 64-bit pixel fingerprints matched on all 400 full images and their 256-pixel thumbnails. Two damaged files (lines 1223 and 1480) used the production partial-image path in both versions. The same checks also matched for all 36 public HEIC, AVIF and JPEG XL inputs listed in the [stage 26 comparison](STAGE_26.md). The inputs were verified against their SHA-256 digests.
* The 1,002-file Internet set matched the expected first-image and thumbnail results at all five sizes. There were 979 readable files, including partial and poster results, and 23 expected rejections.
* The 273-file set matched 257 readable cases and 16 known rejections.
* WebP animation set — 300 successful cases with 17,403 frames.
* YouTube certification WebP set — 13 successful cases with 337 frames.

The native media test verified the 28 pinned display, animation and thumbnail results. The 2,736-entry replay used the same release codec as the format tests.

### Unchanged rejections by manifest line

The table identifies the exact inputs for which both display and thumbnail generation failed. The reason is the first-image decoder's diagnostic after applying the [expected outcome updates](../tests/compatibility_updates.json). The input set includes intentionally malformed streams such as the HEIC bit-flip case and six JPEG XL files labelled partial. A rejection alone does not establish whether the file is invalid.

| Line | Group | Input | Bytes | Decoder result |
| ---: | --- | --- | ---: | --- |
| [L1576](../tests/compatibility_corpus.jsonl#L1576) | APNG | syntax_num_frames_zero.png | 65 | invalid or unsupported PNG |
| [L1636](../tests/compatibility_corpus.jsonl#L1636) | GIF | bug00005_0.gif | 7,332 | invalid or unsupported GIF |
| [L1659](../tests/compatibility_corpus.jsonl#L1659) | GIF | php_bug_75571.gif | 1,731 | invalid or unsupported GIF |
| [L1683](../tests/compatibility_corpus.jsonl#L1683) | GIF | issue2012_drona1.gif | 10,508 | invalid or unsupported GIF |
| [L1876](../tests/compatibility_corpus.jsonl#L1876) | HEIC | pclr_zero_columns.heic | 3,173 | HEIF extent range/budget |
| [L1921](../tests/compatibility_corpus.jsonl#L1921) | HEIC | NegativeArraySizeException.HeifReader.processBoxes.heif | 41,389 | BMFF box size |
| [L1922](../tests/compatibility_corpus.jsonl#L1922) | HEIC | NegativeArraySizeException.ItemInfoBox.init.heif | 41,389 | HEIF infe size |
| [L1923](../tests/compatibility_corpus.jsonl#L1923) | HEIC | NullPointerException.HeifPictureHandler.processBox.heif | 41,389 | HEIF unknown/duplicate location |
| [L1973](../tests/compatibility_corpus.jsonl#L1973) | HEIC | bitflip_c002.heic | 111,897 | CTU 13,9: HEVC coefficient remainder range |
| [L2074](../tests/compatibility_corpus.jsonl#L2074) | JXL | smoothing-444-owner-partial.jxl | 112 | Invalid JPEG XL directory index |
| [L2078](../tests/compatibility_corpus.jsonl#L2078) | JXL | ac-matrices-custom-partial.jxl | 270 | JPEG XL image size limit |
| [L2089](../tests/compatibility_corpus.jsonl#L2089) | JXL | progressive-lz-owner-partial.jxl | 94 | Incomplete JPEG XL prefix tree |
| [L2098](../tests/compatibility_corpus.jsonl#L2098) | JXL | patches_ec_upsampling_dim_shift.jxl | 49 | JPEG XL converted reference |
| [L2099](../tests/compatibility_corpus.jsonl#L2099) | JXL | modular_xyb_8_owner.jxl | 176 | Invalid JPEG XL split |
| [L2115](../tests/compatibility_corpus.jsonl#L2115) | JXL | upsample4-custom-33x5-owner-partial.jxl | 141 | JPEG XL oversubscribed lengths |
| [L2131](../tests/compatibility_corpus.jsonl#L2131) | JXL | upsample8-custom-33x5-owner-partial.jxl | 451 | JPEG XL oversubscribed lengths |
| [L2147](../tests/compatibility_corpus.jsonl#L2147) | JXL | splines-duplicate-fragment.jxl | 162 | Invalid JPEG XL brand |
| [L2163](../tests/compatibility_corpus.jsonl#L2163) | JXL | subsampled-qf-owner-partial.jxl | 74 | Invalid JPEG XL directory index |

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.3.5 ports tree at [0568853](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/056885326ae14f66d1b04a9468aee556d95c4619d58a2984c8a7d8afe2763ad7). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.3.5, 1.3.6, 1.3.6, 1.3.5. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.3.6 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 17672.47 → 18520.60 (+4.8%) | 22293.51 → 23995.03 (+7.6%) | 86360.04 → 89474.59 (+3.6%) | 21197.30 → 22247.94 (+5.0%) |
| Windows ARM64 | 16489.63 → 17024.90 (+3.2%) | 19291.01 → 20376.81 (+5.6%) | 85850.96 → 87264.18 (+1.6%) | 19755.07 → 20410.88 (+3.3%) |
| macOS Apple silicon (arm64) | 16320.69 → 20768.72 (+27.3%) | 26872.06 → 22103.77 (-17.7%) | 88138.24 → 81411.14 (-7.6%) | 20294.81 → 23947.73 (+18.0%) |

## Variation between runs

CPV-2 scores are points. Each cell below is the population standard deviation divided by the mean of the two runs for that version. Two runs provide a check on variability, without establishing statistical significance. Signed changes in the throughput table include slower cases.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2.31% → 0.38% | 3.76% → 0.71% | 1.36% → 2.41% | 2.36% → 0.01% |
| Windows ARM64 | 0.13% → 0.32% | 0.26% → 1.49% | 0.22% → 0.01% | 0.15% → 0.40% |
| macOS Apple silicon (arm64) | 5.22% → 5.12% | 3.53% → 3.94% | 3.07% → 7.29% | 3.52% → 4.43% |

## Targeted decoder timings

Times in milliseconds, 1.3.5 → 1.3.6. Lower times are better. The [targeted run](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/056885326ae14f66d1b04a9468aee556d95c4619d58a2984c8a7d8afe2763ad7/tests/stage33_focus.cpp) used unchanged CPV-2 inputs in memory. PNG and 8-bit HEIC use 12 MP sources. Each animation has 12 frames at 800 × 600 for GIF and 1,920 × 1,080 for WebP and APNG. Each entry is the average of two nine-sample medians in baseline, candidate, candidate, baseline order. Each process warmed the decoder first and compared the pixel fingerprint of every measured result with its warm-up. The four fingerprints also had to match between processes for each case on each platform. Image generation, verification and display are outside the timed intervals. The animation tests time decoding and compositing. They exclude playback delays.

| Platform | PNG 256 px | HEIC 256 px | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 44.68 → 44.41 (-0.6%) | 178.73 → 176.55 (-1.2%) | 2.52 → 2.46 (-2.7%) | 30.21 → 29.81 (-1.3%) | 26.63 → 26.55 (-0.3%) |
| Windows ARM64 | 60.42 → 56.28 (-6.8%) | 247.36 → 246.18 (-0.5%) | 3.18 → 3.13 (-1.8%) | 28.35 → 27.92 (-1.5%) | 24.60 → 24.60 (-0.0%) |
| macOS arm64 | 59.72 → 60.95 (+2.1%) | 140.39 → 139.62 (-0.5%) | 3.62 → 3.06 (-15.3%) | 22.99 → 19.55 (-15.0%) | 32.67 → 31.61 (-3.2%) |

## Large streaming thumbnails

Elapsed time in milliseconds for a single native 256-pixel thumbnail of generated 24-bit BMP data, 1.3.5 → 1.3.6. The reader generated constant scanlines in memory. These tests exercise the complete reduction, check every output byte and enforce a 512 KiB limit per read. They exclude physical disk latency. The single timing pair is indicative only.

| Platform | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 34.04 → 35.53 (+4.4%) | 42.88 → 42.89 (+0.0%) | 73.51 → 71.18 (-3.2%) | 142.14 → 141.19 (-0.7%) |
| Windows ARM64 | 63.15 → 65.10 (+3.1%) | 80.10 → 78.03 (-2.6%) | 114.07 → 112.60 (-1.3%) | 228.82 → 224.93 (-1.7%) |
| macOS arm64 | 42.93 → 37.22 (-13.3%) | 53.58 → 47.63 (-11.1%) | 93.80 → 82.71 (-11.8%) | 181.96 → 215.41 (+18.4%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.3.5 → 1.3.6 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 52.34 → 56.50 | 49.32 → 48.45 | 51.41 → 56.94 |
| Windows ARM64 | 64.82 → 55.10 | 50.99 → 52.64 | 54.29 → 54.27 |
| macOS arm64 | 640.62 → 237.45 | 251.02 → 198.92 | 298.54 → 244.69 |

The native 1.3.6 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.88 | 7.93 | 7.93 | 617.136 |
| Windows ARM64 | 9.39 | 9.43 | 9.43 | 604.616 |
| macOS arm64 | 8.91 | 10.44 | 10.45 | 350.598 |

## Binary sizes

KiB, 1.3.5 → 1.3.6. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6810.0 → 6842.0 | 4650.5 → 4682.5 | 12933.0 → 12997.5 | 458.5 → 458.5 |
| Windows ARM64 | 6363.0 → 6398.0 | 4220.0 → 4254.0 | 12041.0 → 12110.5 | 458.0 → 458.0 |
| macOS arm64 | 5661.8 → 5701.7 | 5083.2 → 5123.2 | 5587.4 → 5624.2 | — |

## Animation and thumbnail rendering

Times in microseconds, 1.3.5 → 1.3.6. Lower is better. Both versions ran the same [timing code](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/056885326ae14f66d1b04a9468aee556d95c4619d58a2984c8a7d8afe2763ad7/tests/stage28_render.cpp) on the same host in old, new, new, old order. Each entry averages two process medians after a warm-up. Every displayed pixel contributed to the verification hash outside the timed intervals. Sequence fingerprints agreed across the four runs on each system. These tests exclude file I/O, entropy decoding, display uploads, scheduling and monitor refresh.

### Changing frames

Each process advanced 32 frames and recorded the last 31 execution times. APNG used three different 1280 × 720 full-size SOURCE frames with PREVIOUS disposal and loop resets. The Lottie solid layer changed position on a 512 × 512 canvas. SVG translated 16 quadratic paths on the same canvas size. Direct APNG presentation reuses the existing pixel buffers. Sub-microsecond results primarily reflect control flow and timer resolution. Where the measured time rounded to zero the percentage is omitted.

| Platform | APNG playback | Lottie motion | SVG motion |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.000 → 0.000 (timer limit) | 308.650 → 319.300 (+3.45%) | 679.450 → 662.250 (-2.53%) |
| Windows ARM64 | 0.100 → 0.100 (+0.00%) | 225.200 → 229.550 (+1.93%) | 761.950 → 768.500 (+0.86%) |
| macOS Apple silicon (arm64) | 0.104 → 0.438 (+320.673%) | 121.313 → 140.062 (+15.46%) | 467.396 → 519.604 (+11.17%) |

### Canvas, holds and thumbnails

The six historical cases use nine measured samples per process. The APNG canvas test copies into an independent canvas, even when the source is full-size. GIF uses an opaque palette frame. WebP overlays a mixed-alpha patch on a base frame. Lottie and SVG advance the clock through fixed positions. These hold times illustrate avoided work and do not predict continuous motion. The SVG thumbnail case parses and renders a fresh 128-pixel image.

| Platform | GIF | APNG canvas | WebP | Lottie hold | SVG hold | SVG thumbnail |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 193.150 → 191.200 (-1.01%) | 87.800 → 90.800 (+3.42%) | 324.200 → 292.050 (-9.92%) | 0.050 → 0.050 (+0.00%) | 0.050 → 0.000 (timer limit) | 136.650 → 135.100 (-1.13%) |
| Windows ARM64 | 335.050 → 330.100 (-1.48%) | 122.150 → 117.250 (-4.01%) | 435.750 → 431.300 (-1.02%) | 0.100 → 0.150 (+50.00%) | 0.000 → 0.050 (timer limit) | 220.200 → 221.350 (+0.52%) |
| macOS Apple silicon (arm64) | 327.084 → 334.209 (+2.18%) | 133.583 → 98.084 (-26.58%) | 306.334 → 312.104 (+1.88%) | 0.167 → 0.084 (-50.00%) | 0.084 → 0.062 (-25.15%) | 96.895 → 98.062 (+1.20%) |

### Opaque thumbnail reduction

The 12 MP cases reduce 4,000 × 3,000 rows to 256 × 192 using the shell area filter. The timing includes accumulator setup and filtering of padded BGR and BGRX rows. It excludes decoding and IO. Lower times in microseconds are better.

| Platform | BGR | BGRX |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 4330.700 → 4328.400 (-0.05%) | 4783.400 → 4721.700 (-1.29%) |
| Windows ARM64 | 4138.000 → 4099.950 (-0.92%) | 4105.400 → 4101.350 (-0.10%) |
| macOS Apple silicon (arm64) | 2877.021 → 4915.208 (+70.84%) | 3361.229 → 4090.250 (+21.69%) |

## Apple silicon GIF display preparation

The native 12-frame, 800 × 600 GIF in CPV-2 was decoded before timing. Each process measured sixteen loops after a warm-up and retained all twelve original images for the lifetime check. The timer includes advancement and creation of the Core Graphics image for each frame. It excludes entropy decoding, drawing to a window, delays and the pixel check. The final column gives the ratio of mean loop medians. All times are milliseconds for a complete loop.

| Order | 1.3.5 | 1.3.6 | Time change |
| --- | ---: | ---: | ---: |
| 1.3.5 first | 1.4374 | 1.4571 | +1.4% |
| 1.3.6 first | 1.9610 | 1.4239 | -27.4% |
| Both orders | 1.6992 | 1.4405 | -15.2% |

## Per-case results


### Windows x64 (AMD64)

[Actions run 51979435358](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51979435358) · AMD EPYC 9V45 96-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 20697.8, 22246.7, 22249.2, 21696.7.
Peak working set in MiB for the entire benchmark in that order was 584.3, 584.1, 584.1, 584.2. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.5 | Median 1.3.6 | Time change | p95 1.3.5 | p95 1.3.6 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 43.69 | 44.43 | +1.7% | 45.92 | 51.35 |
| JPEG 24 MP progressive | 143.08 | 145.30 | +1.5% | 149.86 | 151.32 |
| JPEG 48 MP baseline | 126.96 | 128.40 | +1.1% | 132.11 | 133.41 |
| PNG 4 MP RGB | 9.55 | 9.18 | -3.9% | 10.24 | 9.61 |
| PNG 12 MP RGBA | 51.05 | 51.25 | +0.4% | 54.16 | 51.90 |
| WebP 4 MP lossless | 5.87 | 5.47 | -6.8% | 6.03 | 5.49 |
| WebP 12 MP lossy | 210.11 | 140.35 | -33.2% | 215.91 | 147.51 |
| HEIC 12 MP 8-bit | 169.89 | 148.60 | -12.5% | 171.69 | 157.71 |
| HEIC 48 MP 10-bit | 761.03 | 698.71 | -8.2% | 774.45 | 752.25 |
| AVIF 4 MP 8-bit | 187.92 | 188.36 | +0.2% | 193.14 | 193.96 |
| AVIF 12 MP 10-bit | 630.27 | 629.53 | -0.1% | 652.75 | 645.83 |
| JPEG XL 12 MP lossy | 144.14 | 146.46 | +1.6% | 153.64 | 156.26 |
| JPEG XL 24 MP lossless | 476.86 | 489.11 | +2.6% | 481.08 | 499.34 |
| BMP 12 MP | 6.00 | 5.96 | -0.6% | 6.35 | 6.16 |
| BMP 48 MP | 23.65 | 23.57 | -0.4% | 24.76 | 24.53 |
| JPEG 256 px | 15.44 | 15.53 | +0.5% | 17.42 | 15.72 |
| PNG 256 px | 44.72 | 44.24 | -1.1% | 46.01 | 44.75 |
| WebP 256 px | 217.17 | 143.54 | -33.9% | 222.70 | 146.04 |
| HEIC 256 px | 151.16 | 153.63 | +1.6% | 156.31 | 156.95 |
| AVIF 256 px | 190.78 | 188.04 | -1.4% | 195.48 | 203.61 |
| JPEG XL 256 px | 148.61 | 145.86 | -1.9% | 151.91 | 146.67 |
| GIF 256 px | 1.10 | 1.13 | +2.8% | 1.21 | 1.18 |
| Animated WebP 256 px | 9.08 | 8.73 | -3.8% | 9.77 | 9.55 |
| APNG 256 px | 8.34 | 6.12 | -26.6% | 9.96 | 6.18 |
| BMP 256 px | 6.44 | 6.32 | -1.9% | 6.61 | 6.56 |
| GIF 800 x 600 | 2.44 | 2.30 | -5.8% | 2.66 | 2.54 |
| Animated WebP 1080p | 30.09 | 28.26 | -6.1% | 30.43 | 30.29 |
| APNG 1080p | 25.83 | 26.32 | +1.9% | 26.25 | 29.43 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 35.5348 ms
200 MP, 600004112 bytes, peak read 480000, 256px 42.8856 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 141.189 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 71.1778 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51979435358](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51979435358) · Cobalt 100 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 19724.8, 20329.1, 20492.7, 19785.3.
Peak working set in MiB for the entire benchmark in that order was 591.1, 590.6, 593.6, 587.8. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.5 | Median 1.3.6 | Time change | p95 1.3.5 | p95 1.3.6 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 61.90 | 62.71 | +1.3% | 62.06 | 63.61 |
| JPEG 24 MP progressive | 149.66 | 150.43 | +0.5% | 152.07 | 156.84 |
| JPEG 48 MP baseline | 115.00 | 120.53 | +4.8% | 116.75 | 121.28 |
| PNG 4 MP RGB | 8.42 | 8.40 | -0.3% | 9.04 | 8.50 |
| PNG 12 MP RGBA | 56.98 | 56.81 | -0.3% | 57.81 | 57.51 |
| WebP 4 MP lossless | 5.64 | 5.56 | -1.4% | 5.70 | 5.69 |
| WebP 12 MP lossy | 202.48 | 121.19 | -40.1% | 204.99 | 122.14 |
| HEIC 12 MP 8-bit | 226.14 | 220.53 | -2.5% | 231.93 | 221.40 |
| HEIC 48 MP 10-bit | 832.19 | 833.21 | +0.1% | 833.32 | 856.13 |
| AVIF 4 MP 8-bit | 214.08 | 213.13 | -0.4% | 215.15 | 213.85 |
| AVIF 12 MP 10-bit | 696.23 | 692.30 | -0.6% | 697.22 | 703.83 |
| JPEG XL 12 MP lossy | 172.00 | 172.05 | +0.0% | 173.14 | 172.63 |
| JPEG XL 24 MP lossless | 444.71 | 443.77 | -0.2% | 449.12 | 446.64 |
| BMP 12 MP | 5.51 | 5.40 | -2.1% | 6.45 | 5.68 |
| BMP 48 MP | 22.68 | 22.48 | -0.9% | 23.10 | 24.47 |
| JPEG 256 px | 20.87 | 20.82 | -0.3% | 20.91 | 20.86 |
| PNG 256 px | 59.66 | 56.20 | -5.8% | 59.90 | 56.29 |
| WebP 256 px | 205.83 | 124.44 | -39.5% | 207.20 | 126.10 |
| HEIC 256 px | 246.79 | 243.43 | -1.4% | 247.78 | 244.09 |
| AVIF 256 px | 219.23 | 217.92 | -0.6% | 221.32 | 219.21 |
| JPEG XL 256 px | 175.27 | 175.70 | +0.2% | 176.06 | 176.01 |
| GIF 256 px | 0.94 | 1.10 | +17.4% | 1.03 | 1.12 |
| Animated WebP 256 px | 11.24 | 10.91 | -2.9% | 11.42 | 11.21 |
| APNG 256 px | 7.04 | 6.97 | -0.9% | 7.13 | 7.00 |
| BMP 256 px | 7.78 | 7.21 | -7.3% | 7.94 | 8.06 |
| GIF 800 x 600 | 2.74 | 2.71 | -1.1% | 2.77 | 3.06 |
| Animated WebP 1080p | 28.61 | 27.76 | -3.0% | 28.84 | 28.06 |
| APNG 1080p | 24.53 | 24.35 | -0.7% | 24.91 | 24.74 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 65.1001 ms
200 MP, 600004112 bytes, peak read 480000, 256px 78.034 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 224.926 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 112.599 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51979435358](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51979435358) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 21008.2, 25009.4, 22886.1, 19581.4.
Peak working set in MiB for the entire benchmark in that order was 1043.2, 1072.5, 1116.6, 1129.2. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.5 | Median 1.3.6 | Time change | p95 1.3.5 | p95 1.3.6 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 56.00 | 50.29 | -10.2% | 58.31 | 56.98 |
| JPEG 24 MP progressive | 153.05 | 136.80 | -10.6% | 159.61 | 147.23 |
| JPEG 48 MP baseline | 183.82 | 110.91 | -39.7% | 209.36 | 135.64 |
| PNG 4 MP RGB | 9.17 | 8.42 | -8.2% | 10.49 | 9.86 |
| PNG 12 MP RGBA | 90.60 | 70.29 | -22.4% | 119.48 | 81.44 |
| WebP 4 MP lossless | 3.45 | 2.68 | -22.3% | 5.67 | 2.97 |
| WebP 12 MP lossy | 140.56 | 96.96 | -31.0% | 153.97 | 109.51 |
| HEIC 12 MP 8-bit | 192.00 | 149.88 | -21.9% | 207.69 | 171.55 |
| HEIC 48 MP 10-bit | 737.91 | 505.54 | -31.5% | 865.62 | 519.99 |
| AVIF 4 MP 8-bit | 186.67 | 132.84 | -28.8% | 202.29 | 140.87 |
| AVIF 12 MP 10-bit | 602.09 | 473.53 | -21.4% | 658.50 | 558.69 |
| JPEG XL 12 MP lossy | 168.08 | 136.57 | -18.7% | 204.36 | 157.48 |
| JPEG XL 24 MP lossless | 568.15 | 541.86 | -4.6% | 707.62 | 568.45 |
| BMP 12 MP | 7.67 | 6.45 | -15.9% | 8.93 | 7.81 |
| BMP 48 MP | 33.39 | 31.37 | -6.0% | 83.59 | 61.51 |
| JPEG 256 px | 22.72 | 20.04 | -11.8% | 26.93 | 25.18 |
| PNG 256 px | 64.09 | 56.39 | -12.0% | 77.56 | 66.63 |
| WebP 256 px | 110.46 | 117.39 | +6.3% | 133.87 | 135.84 |
| HEIC 256 px | 136.41 | 195.50 | +43.3% | 139.44 | 206.14 |
| AVIF 256 px | 151.56 | 186.26 | +22.9% | 157.37 | 198.59 |
| JPEG XL 256 px | 137.74 | 169.42 | +23.0% | 148.50 | 188.79 |
| GIF 256 px | 0.92 | 1.48 | +60.1% | 1.33 | 4.31 |
| Animated WebP 256 px | 5.61 | 8.34 | +48.8% | 6.49 | 9.89 |
| APNG 256 px | 6.83 | 9.20 | +34.6% | 7.55 | 10.85 |
| BMP 256 px | 3.36 | 4.25 | +26.4% | 3.47 | 6.79 |
| GIF 800 x 600 | 2.78 | 3.74 | +34.4% | 3.07 | 5.31 |
| Animated WebP 1080p | 21.89 | 19.24 | -12.1% | 38.16 | 22.03 |
| APNG 1080p | 30.01 | 32.69 | +8.9% | 46.14 | 35.59 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 37.2162 ms
200 MP, 600004112 bytes, peak read 480000, 256px 47.6269 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 215.413 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 82.7094 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The [same Apple silicon runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51979435358) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.3.6, 1.3.5, 1.3.5, 1.3.6 order were 24103.4, 23156.7, 24107.6, 22798.5. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 20196.51 → 19755.42 (-2.2%) | 24521.22 → 25858.55 (+5.5%) | 80342.37 → 83895.41 (+4.4%) | 23632.15 → 23450.96 (-0.8%) |

| Case | Median 1.3.5 | Median 1.3.6 | Time change | p95 1.3.5 | p95 1.3.6 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 46.31 | 45.34 | -2.1% | 53.61 | 46.75 |
| JPEG 24 MP progressive | 146.06 | 154.61 | +5.9% | 171.18 | 181.84 |
| JPEG 48 MP baseline | 129.01 | 115.25 | -10.7% | 177.11 | 226.20 |
| PNG 4 MP RGB | 8.26 | 8.65 | +4.8% | 9.82 | 9.64 |
| PNG 12 MP RGBA | 68.97 | 71.40 | +3.5% | 107.64 | 78.15 |
| WebP 4 MP lossless | 3.58 | 3.90 | +9.0% | 4.24 | 5.54 |
| WebP 12 MP lossy | 111.60 | 103.65 | -7.1% | 116.62 | 111.17 |
| HEIC 12 MP 8-bit | 131.69 | 143.88 | +9.3% | 146.54 | 158.42 |
| HEIC 48 MP 10-bit | 581.19 | 587.32 | +1.1% | 701.39 | 675.86 |
| AVIF 4 MP 8-bit | 137.43 | 140.65 | +2.3% | 159.36 | 149.59 |
| AVIF 12 MP 10-bit | 453.95 | 446.98 | -1.5% | 524.46 | 555.82 |
| JPEG XL 12 MP lossy | 134.59 | 149.78 | +11.3% | 168.09 | 184.18 |
| JPEG XL 24 MP lossless | 541.24 | 571.05 | +5.5% | 654.44 | 664.77 |
| BMP 12 MP | 6.19 | 6.97 | +12.6% | 7.21 | 10.52 |
| BMP 48 MP | 25.93 | 28.63 | +10.4% | 46.31 | 35.98 |
| JPEG 256 px | 16.65 | 18.39 | +10.4% | 19.82 | 25.18 |
| PNG 256 px | 53.55 | 57.24 | +6.9% | 61.00 | 71.10 |
| WebP 256 px | 112.24 | 98.06 | -12.6% | 116.70 | 103.52 |
| HEIC 256 px | 140.58 | 135.84 | -3.4% | 184.46 | 161.60 |
| AVIF 256 px | 137.72 | 147.76 | +7.3% | 153.60 | 203.26 |
| JPEG XL 256 px | 131.87 | 125.50 | -4.8% | 151.02 | 140.95 |
| GIF 256 px | 1.56 | 1.56 | +0.0% | 1.82 | 1.67 |
| Animated WebP 256 px | 7.70 | 5.47 | -28.9% | 9.76 | 5.88 |
| APNG 256 px | 8.42 | 6.79 | -19.4% | 10.06 | 6.97 |
| BMP 256 px | 5.74 | 5.06 | -11.9% | 9.08 | 5.30 |
| GIF 800 x 600 | 3.00 | 3.23 | +7.7% | 3.11 | 3.71 |
| Animated WebP 1080p | 22.12 | 19.95 | -9.8% | 26.19 | 25.02 |
| APNG 1080p | 35.49 | 32.43 | -8.6% | 41.25 | 34.39 |

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51979435358) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.5, 1.3.6, 1.3.6, 1.3.5 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.5 sum (ms) | 1.3.6 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1323.98 | 1330.84 | +0.5% | -6.1% |
| 96 px | 10 | 597.85 | 568.61 | -4.9% | -6.2% |
| 128 px | 10 | 607.62 | 583.11 | -4.0% | -2.1% |
| 256 px | 10 | 615.75 | 578.12 | -6.1% | -2.8% |
| 512 px | 10 | 622.45 | 639.30 | +2.7% | -1.3% |
| 1024 px | 10 | 722.58 | 666.39 | -7.8% | -9.0% |
| All thumbnails | 50 | 3166.26 | 3035.53 | -4.1% | -4.3% |

Maximum individual process peak RSS in execution order (MiB) was 385.1, 383.7, 384.0, 384.7. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.5 → 1.3.6 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.55 → 0.56 | 18.03 → 18.53 | 21.94 → 24.22 | 17.72 → 17.88 | 35.16 → 45.53 | 69.37 → 49.45 |
| JPEG 24 MP progressive | 171.01 → 159.53 | — | — | — | — | — |
| JPEG 48 MP baseline | 106.68 → 117.50 | — | — | — | — | — |
| PNG 4 MP RGB | 0.13 → 0.11 | — | — | — | — | — |
| PNG 12 MP RGBA | 1.14 → 1.42 | 64.77 → 59.79 | 58.94 → 54.70 | 60.56 → 52.30 | 71.95 → 52.78 | 88.08 → 74.75 |
| WebP 4 MP lossless | 0.16 → 0.13 | — | — | — | — | — |
| WebP 12 MP lossy | 0.22 → 0.18 | 118.92 → 98.05 | 111.78 → 104.51 | 112.07 → 97.66 | 110.61 → 122.19 | 119.16 → 101.61 |
| HEIC 12 MP 8-bit | 0.10 → 0.07 | 133.45 → 128.54 | 129.69 → 130.02 | 155.65 → 142.02 | 127.75 → 135.57 | 151.34 → 138.18 |
| HEIC 48 MP 10-bit | 465.65 → 471.52 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.06 → 0.05 | 129.06 → 127.85 | 152.05 → 127.89 | 131.85 → 132.69 | 130.58 → 140.49 | 134.01 → 145.39 |
| AVIF 12 MP 10-bit | 0.15 → 0.13 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.12 → 0.12 | 113.88 → 116.08 | 113.82 → 122.57 | 117.74 → 114.48 | 121.18 → 118.13 | 122.12 → 121.86 |
| JPEG XL 24 MP lossless | 503.94 → 510.63 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.87 → 0.58 | 0.67 → 0.63 | 1.02 → 0.98 | 1.85 → 1.43 | 0.40 → 0.39 |
| Animated WebP 1080p | — | 6.28 → 5.79 | 6.06 → 5.89 | 6.26 → 6.27 | 7.95 → 7.43 | 10.16 → 9.91 |
| APNG 1080p | — | 6.32 → 6.62 | 6.36 → 6.41 | 6.22 → 6.50 | 7.58 → 7.87 | 9.84 → 9.61 |
| BMP 12 MP | 14.45 → 14.63 | 6.27 → 6.78 | 6.30 → 6.26 | 6.67 → 7.32 | 7.84 → 7.87 | 18.11 → 15.23 |
| BMP 48 MP | 59.62 → 54.25 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51979435358) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.6, 1.3.5, 1.3.5, 1.3.6 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.5 sum (ms) | 1.3.6 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1400.06 | 1394.84 | -0.4% | -7.2% |
| 96 px | 10 | 714.25 | 656.38 | -8.1% | -5.5% |
| 128 px | 10 | 672.56 | 619.55 | -7.9% | -5.5% |
| 256 px | 10 | 662.50 | 645.83 | -2.5% | -3.7% |
| 512 px | 10 | 710.71 | 663.08 | -6.7% | -5.9% |
| 1024 px | 10 | 788.00 | 732.80 | -7.0% | -6.7% |
| All thumbnails | 50 | 3548.02 | 3317.64 | -6.5% | -5.5% |

Maximum individual process peak RSS in execution order (MiB) was 384.4, 385.1, 384.9, 384.4. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.5 → 1.3.6 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.52 → 0.50 | 18.87 → 16.80 | 16.94 → 16.95 | 17.98 → 17.50 | 26.04 → 30.02 | 49.53 → 50.91 |
| JPEG 24 MP progressive | 147.55 → 169.87 | — | — | — | — | — |
| JPEG 48 MP baseline | 114.45 → 115.56 | — | — | — | — | — |
| PNG 4 MP RGB | 0.12 → 0.09 | — | — | — | — | — |
| PNG 12 MP RGBA | 1.25 → 0.76 | 71.23 → 76.27 | 84.55 → 76.60 | 76.24 → 72.72 | 81.23 → 88.84 | 93.56 → 93.89 |
| WebP 4 MP lossless | 0.22 → 0.20 | — | — | — | — | — |
| WebP 12 MP lossy | 0.23 → 0.21 | 137.51 → 98.80 | 112.94 → 96.51 | 123.38 → 99.21 | 110.04 → 94.24 | 118.02 → 100.96 |
| HEIC 12 MP 8-bit | 0.08 → 0.08 | 151.09 → 128.79 | 131.15 → 123.92 | 132.11 → 136.99 | 127.68 → 129.45 | 154.01 → 135.16 |
| HEIC 48 MP 10-bit | 473.27 → 494.79 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.11 → 0.11 | 179.39 → 189.90 | 154.47 → 146.99 | 160.44 → 161.18 | 192.25 → 167.96 | 186.43 → 154.87 |
| AVIF 12 MP 10-bit | 0.16 → 0.18 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.21 → 0.17 | 132.35 → 122.10 | 146.76 → 135.49 | 128.36 → 135.67 | 141.35 → 124.17 | 136.42 → 150.70 |
| JPEG XL 24 MP lossless | 584.71 → 536.31 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.91 → 0.92 | 0.75 → 0.95 | 1.09 → 1.08 | 1.55 → 1.44 | 0.39 → 0.38 |
| Animated WebP 1080p | — | 7.05 → 8.34 | 8.00 → 6.84 | 7.36 → 6.62 | 9.42 → 9.30 | 14.14 → 11.83 |
| APNG 1080p | — | 8.32 → 7.05 | 9.24 → 8.17 | 6.74 → 7.11 | 11.60 → 8.94 | 15.20 → 12.40 |
| BMP 12 MP | 18.06 → 15.45 | 7.54 → 7.42 | 7.76 → 7.11 | 8.80 → 7.75 | 9.56 → 8.71 | 20.30 → 21.70 |
| BMP 48 MP | 59.12 → 60.55 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.3.6) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51982199216)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files matched. The Windows updater selected the corresponding setup file for each architecture from 1.3.5 and skipped the update from 1.3.6.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.3.6-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.6/ClassicPhotoViewer-1.3.6-Windows-ARM64-source.zip) | 1678415 | `e8d9fee64f62ee27ed849b8c287d6a294c258d4440f7b97f512eff3fdc6ef1f0` |
| [ClassicPhotoViewer-1.3.6-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.6/ClassicPhotoViewer-1.3.6-Windows-x64-AMD64-source.zip) | 1680847 | `f1acf9faa3d7ff5719be0fc61d0871921214bd0d66bc8e8c1f8d40af950b5bfe` |
| [ClassicPhotoViewer-1.3.6-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.6/ClassicPhotoViewer-1.3.6-macOS-Apple-silicon-arm64-source.zip) | 1522716 | `27d8878cab539268c02657a68dac350b6aedd8c6895d3d42f7ae50cfa9829daf` |
| [ClassicPhotoViewer-1.3.6-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.6/ClassicPhotoViewer-1.3.6-macOS-Apple-silicon-arm64.pkg) | 5759208 | `4df96d11c8ce23d3012136020c00b523f9873a80272d64273aeaa1dfc864fe69` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.6/ClassicPhotoViewerSetup-arm64.exe) | 12401152 | `c91d97e7673474cb0b8f6ce51b056aaee5959bbb0e625db83c94c16f7d8c49b4` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.6/ClassicPhotoViewerSetup.exe) | 13309440 | `0f50cda9bc511a6096d5702e7615734b9194273ef4e0b89ca0c1e542b210d5d6` |
