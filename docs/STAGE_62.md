# Stage 62 · Classic Photo Viewer UI 1.5.7

[Download 1.5.7](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.5.7) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage62-1.5.7) · [Roadmap](ROADMAP_AFTER_1.5.0.md) · [Build instructions](RELEASE_1.5.7_README.md#build-the-self-contained-source)

Classic Photo Viewer UI 1.5.7 targets Windows x64 (AMD64), Windows ARM64 and macOS 15 or later on Apple silicon (arm64). All viewer, decoder, thumbnail and benchmark changes use original native C++23. The file registry, default CPV-2 benchmark, optional CPV-3 suite and scoring rules are unchanged.

* **First display on macOS 26.** The geometric mean of the median times to the first AppKit draw with a file at launch fell from 538.78 to 462.94 ms (−14.07%). Twelve of 15 inputs were faster. In a ready window the change was −1.56%. File-only measurements varied. An independent four-pair run recorded a 9.2% decrease in the sum of medians. The main qualification run saw a 1.2% increase by the same measure and a 1.9% increase in the sum of means. The AVIF inputs improved in both jobs. On macOS 15 the time to first AppKit display fell from 217.45 to 186.72 ms (−14.13%).
* **Thumbnails on macOS 15.** Ten first requests at 256 pixels took 463.35 → 426.98 ms (−7.8%) in the independent job and 364.56 → 342.44 ms (−6.1%) in the main qualification job, using sums of per-file medians. Repeated requests for those same files fell by 95.5% and 95.8%. Across all five sizes the first requests improved by 2.4% and 5.0%. Some inputs were slower, including first requests for baseline JPEG and lossy JPEG XL in the independent job. In the separate K25 in-memory test, thumbnail time on macOS 15 went from 2.19 to 2.93 ms.
* **CPV-2 Standard.** Overall rose by 1.5% on Windows AMD64, 1.6% on Windows ARM64, 1.95% on macOS 15 and 5.69% on macOS 26. Apple results here combine two independent sets of four pairs per OS. In-memory thumbnail scores improved by 8.42% on macOS 15. File caching is outside that benchmark.
* **Playback.** The extended macOS 26 presentation comparison recorded a pooled p95 frame delay of 8.23 ms, up from 3.22 ms. The median was nearly unchanged. All 1,152 frame transitions per build retained order and pixel CRCs.
* **Compatibility.** The six builds passed 1,264 registered tests. Of 525 cases with saved representations deliberately disabled, 222 yielded a canvas and all five thumbnail sizes, up from 201. Three of the new layer renders have large colour differences. In the public compatibility set, 2,647 of 2,736 outcomes were verified. The 89 unavailable RAW originals are listed below.

## Layered artwork

The viewer prefers a usable saved composite for fidelity to the authoring application. A composite stores the finished canvas, a preview is a separate rendering that can be smaller, and layer rendering combines the supported objects in the file. The viewer and shell can choose different representations. In particular, PaintTool SAI 2 can use the saved JSSF thumbnail even when the viewer opens the full DPCM canvas.

* Photoshop and Large Document Format fallback rendering handles 8/16-bit CMYK and Lab and 32-bit float grayscale and RGB layers. This includes channel-plane prediction and the Lr32 layer block. GIMP XCF keeps fractional non-linear samples through blending. Krita adds integer and float colour and grayscale tile layouts. Conversion to display pixels remains bounded by the output format.
* Affinity and CorelDRAW support selected transformed shapes and groups. PHOTO-PAINT adds grayscale object data and reads selected tiles. Procreate recognises additional blend codes. Clip Studio Paint can render supported isolated groups. The file readers use the project's own parsers.
* Sketch reads supported artboards, groups, rectangles, ovals and bitmap layers, including selected Gaussian and motion blurs with premultiplied alpha. The viewer no longer treats an isolated resource from a Sketch project as a rendered document. Pixelmator can compose supported ungrouped bitmap planes in original PXMDMETA projects. Pixelmator Pro still needs a supported preview.
* PaintTool SAI 2 now reads unprotected DPCM composites. Both real examples opened at 2550 × 3300 and 3000 × 3000 with their thumbnail disabled. The stored canvas is distinct from an editable layer stack. **SAI 1 is unsupported.** Public extension searches returned unrelated files, and no readable SAI 1 drawing was verified. The registry remains at 250 extensions.
* The colour and effect checks cover specific layouts. They do not establish universal ICC matching or full support for fonts, adjustment layers, transformations, masks, effects or blends. Complex projects may need a saved composite or preview. The [generated fixtures](../tests/stage62_tests.cpp) check explicit colours, alpha, geometry and malformed data. The simplified CorelDRAW path has fixture coverage. It did not render the seven real drawings that lost their previews in the test below.

### With the original files intact

The [layer set](stage52-layers.jsonl) contains 558 cases from 554 distinct inputs. The recorded paths were 281 layer renders, 247 saved composites, 21 previews, six direct image decodes and three expected rejections. Display and thumbnail results matched 1.5.6. The same check also covered gzip and bzip2 copies of 100 XCF projects and 15 Procreate variants without the composite.

In the [second set](stage52-artwork.jsonl), 235 saved previews, 11 X11 window dumps and eight cases with no displayable page retained the previous results. Two Sketch projects that previously showed isolated images now render artboards at 128 × 128 and 256 × 192. These are separate from the 115 Sketch projects with previews below.

### With saved representations disabled

The [comparison](stage62-artwork.csv) uses 525 cases from 521 source digests. The tests used in-memory copies. They removed or disabled Photoshop final images and JPEG resources, ZIP preview and merged entries, Procreate composite tiles, Affinity thumbnail records, Clip Studio PNG previews, PHOTO-PAINT projection records or SAI 2 thumbnail records as applicable. Some formats retain an independent full composite. The table separates those from layer rendering. It measures fallback coverage, not the opening rate for the original files.

Each successful case produced an image and thumbnails at requested edges of 96, 128, 256, 512 and 1024 pixels. All 201 prior valid results retained their dimensions and pixel fingerprints at all six sizes. There are 21 additional displays from 21 distinct source files. In 66 other cases the earlier ZIP fallback selected an unplaced image. Each matched a separate member of the same Sketch package in size and pixel fingerprint. These are excluded from the earlier valid count and included in the new unavailable count. The ledger records the member digest. The renderer rejects unsupported artboards in those copies.

| Type | Cases | Earlier valid | Earlier asset only | New layers | New composite | New unavailable | Newly displayed |
|---|---:|---:|---:|---:|---:|---:|---:|
| afdesign | 100 | 2 | 0 | 2 | 0 | 98 | 0 |
| afphoto | 2 | 1 | 0 | 1 | 0 | 1 | 0 |
| cdr | 7 | 0 | 0 | 0 | 0 | 7 | 0 |
| clip | 12 | 8 | 0 | 2 | 6 | 4 | 0 |
| cpt | 11 | 9 | 0 | 9 | 0 | 2 | 0 |
| kra | 59 | 46 | 0 | 50 | 0 | 9 | 4 |
| ora | 29 | 28 | 0 | 28 | 0 | 1 | 0 |
| procreate | 15 | 15 | 0 | 15 | 0 | 0 | 0 |
| psb | 55 | 37 | 0 | 43 | 0 | 12 | 6 |
| psd | 100 | 55 | 0 | 61 | 0 | 39 | 6 |
| pxd | 3 | 0 | 0 | 0 | 0 | 3 | 0 |
| pxm | 15 | 0 | 0 | 2 | 0 | 13 | 2 |
| sai2 | 2 | 0 | 0 | 0 | 2 | 0 | 2 |
| sketch | 115 | 0 | 66 | 1 | 0 | 114 | 1 |
| All | 525 | 201 | 66 | 214 | 8 | 303 | 21 |

### Checking colour separately

The [native comparison](../tools/stage62_colours.cpp) measures each canvas over white in a 32 × 32 grid. It averages each display channel with fractional coverage at cell boundaries, then measures the mean absolute difference in byte levels. The reference is the project's saved composite or preview. For the two SAI 2 projects it is the smaller JSSF preview. This check catches broad colour differences. It cannot validate fine detail, transparency over other backgrounds or every effect.

The [21 measurements](stage62-colour.csv) include 14 differences below one byte level. The Sketch sample contains three empty artboards. Its first board and the overview are both white and have different dimensions. That case checks page selection only. The two SAI 2 differences were 0.98 and 0.53. Three large differences remain when the saved representation is removed. A CMYK Channel Mixer and a Selective Color example in Photoshop need adjustment logic that the layer fallback lacks (255 and 141 levels). A Krita Rec. 2020 PQ document needs an HDR profile conversion in its layer path (61 levels). All three originals retain the correct saved representation. Treat the layer-only counts as display coverage, not colour certification.

## First photo and thumbnail latency

The AV1 decoder reuses transform and coefficient scratch space within a tile. For a constant predictor with zero or DC-only residual it computes the final clipped value once per block. The scalar path stays available for comparison. This affects AVIF decoding on all three platforms.

The [Mac file reader](../ports/macos-arm64/media.hpp) extends the single-item thumbnail cache to eligible JPEG, WebP, GIF, APNG and AVIF inputs. Reuse requires the same requested edge and a byte-for-byte match of the entire file, including metadata. The cache retains at most 12 MiB of input and 4 MiB of pixels, with lower input limits for selected formats. It skips partial results. Large HEIF files retain sparse reads. A complete APNG snapshot can supply the default image without another file read. A new process or different file cannot rely on the repeat speed.

The [independent comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52493792833) runs the [file probe](../tools/stage25_mac_io.cpp) in a fresh process per input. The probe measures the first construction of the viewer's Media object. The timer excludes process startup, UI painting and synthetic data generation. OS file caches are left intact. A separate AppKit comparison below measures launch through first display.

The four pairs run in the orders AB, BA, BA and AB, with A denoting 1.5.6. The display dimensions and CRCs match, and each complete thumbnail at each size is compared byte for byte. For thumbnails the first request is recorded separately from the median of nine repeats at 256 pixels and five repeats at the other sizes. The table sums the median time for each input and edge across the four process pairs. It also shows individual run sums for context. Lower times are better.

### macOS 15.8.3 · Apple silicon

| Operation | Inputs × edges | 1.5.6 → 1.5.7, ms | Four sums for 1.5.6 | Four sums for 1.5.7 |
|---|---:|---:|---:|---:|
| First open | 15 | 1571.695 → 1463.885 (-6.9%) | 2041.7 / 1498.2 / 1308.3 / 1677.6 | 1760.9 / 1450.2 / 1336.5 / 1537.6 |
| First thumbnail, 256 px | 10 | 463.348 → 426.979 (-7.8%) | 565.6 / 510.3 / 432.6 / 491.3 | 459.9 / 447.4 / 380.5 / 476.8 |
| Repeated thumbnail, 256 px | 10 | 285.227 → 12.709 (-95.5%) | 299.8 / 267.6 / 276.3 / 289.5 | 15.7 / 10.7 / 11.3 / 13.3 |
| First request at each size | 50 | 2210.862 → 2156.937 (-2.4%) | 2388.6 / 2188.3 / 2126.3 / 2478.9 | 2292.8 / 2137.9 / 1982.6 / 2330.1 |
| Repeated request at each size | 50 | 1481.418 → 73.833 (-95.0%) | 1543.2 / 1365.7 / 1461.4 / 1559.1 | 82.3 / 68.7 / 67.0 / 83.5 |

| Input | First open, ms | First thumbnail at 256 px, ms | Repeat at 256 px, ms |
|---|---:|---:|---:|
| JPEG 12 MP baseline | 48.191 → 54.413 (+12.9%) | 19.163 → 22.442 (+17.1%) | 19.879 → 0.521 (-97.4%) |
| JPEG 24 MP progressive | 207.808 → 209.139 (+0.6%) | — | — |
| JPEG 48 MP baseline | 104.904 → 93.886 (-10.5%) | — | — |
| PNG 4 MP RGB | 6.428 → 7.718 (+20.1%) | — | — |
| PNG 12 MP RGBA | 49.093 → 42.028 (-14.4%) | 42.378 → 39.611 (-6.5%) | 0.505 → 0.544 (+7.7%) |
| WebP 4 MP lossless | 2.557 → 3.015 (+17.9%) | — | — |
| WebP 12 MP lossy | 95.984 → 90.798 (-5.4%) | 100.192 → 96.165 (-4.0%) | 98.863 → 0.098 (-99.901%) |
| HEIC 12 MP 8-bit | 86.094 → 94.508 (+9.8%) | 91.879 → 92.574 (+0.8%) | 0.033 → 0.021 (-36.7%) |
| HEIC 48 MP 10-bit | 373.140 → 369.140 (-1.1%) | — | — |
| AVIF 4 MP 8-bit | 153.698 → 128.597 (-16.3%) | 154.409 → 112.634 (-27.1%) | 145.760 → 0.024 (-99.984%) |
| AVIF 12 MP 10-bit | 264.394 → 210.769 (-20.3%) | — | — |
| JPEG XL 12 MP lossy | 37.862 → 31.324 (-17.3%) | 27.694 → 33.231 (+20.0%) | 0.040 → 0.074 (+85.5%) |
| JPEG XL 24 MP lossless | 38.980 → 44.889 (+15.2%) | — | — |
| GIF 800 x 600 | — | 2.103 → 1.343 (-36.1%) | 1.143 → 0.019 (-98.3%) |
| Animated WebP 1080p | — | 9.209 → 12.134 (+31.8%) | 4.998 → 3.439 (-31.2%) |
| APNG 1080p | — | 8.763 → 8.758 (-0.1%) | 6.864 → 0.583 (-91.5%) |
| BMP 12 MP | 19.278 → 19.262 (-0.1%) | 7.557 → 8.087 (+7.0%) | 7.142 → 7.386 (+3.4%) |
| BMP 48 MP | 83.284 → 64.398 (-22.7%) | — | — |

### macOS 26.7.3 · Apple silicon

| Operation | Inputs × edges | 1.5.6 → 1.5.7, ms | Four sums for 1.5.6 | Four sums for 1.5.7 |
|---|---:|---:|---:|---:|
| First open | 15 | 1444.575 → 1311.533 (-9.2%) | 2152.7 / 1395.5 / 1535.6 / 1255.2 | 1281.9 / 1303.0 / 1514.8 / 1283.1 |
| First thumbnail, 256 px | 10 | 422.415 → 357.764 (-15.3%) | 588.4 / 409.3 / 427.9 / 387.9 | 347.3 / 384.4 / 420.5 / 347.1 |
| Repeated thumbnail, 256 px | 10 | 243.717 → 10.390 (-95.7%) | 284.5 / 241.5 / 234.9 / 236.8 | 8.5 / 10.9 / 10.9 / 10.2 |
| First request at each size | 50 | 1997.320 → 1714.516 (-14.2%) | 2463.0 / 2028.4 / 2062.8 / 1838.8 | 1686.3 / 1847.3 / 1907.8 / 1703.6 |
| Repeated request at each size | 50 | 1327.137 → 59.014 (-95.6%) | 1412.7 / 1316.8 / 1381.6 / 1267.1 | 56.2 / 67.8 / 56.7 / 56.4 |

| Input | First open, ms | First thumbnail at 256 px, ms | Repeat at 256 px, ms |
|---|---:|---:|---:|
| JPEG 12 MP baseline | 51.135 → 51.079 (-0.1%) | 20.980 → 19.500 (-7.1%) | 21.187 → 0.162 (-99.2%) |
| JPEG 24 MP progressive | 199.585 → 197.332 (-1.1%) | — | — |
| JPEG 48 MP baseline | 91.980 → 88.210 (-4.1%) | — | — |
| PNG 4 MP RGB | 6.968 → 6.828 (-2.0%) | — | — |
| PNG 12 MP RGBA | 52.952 → 41.584 (-21.5%) | 41.505 → 31.343 (-24.5%) | 0.378 → 0.257 (-32.0%) |
| WebP 4 MP lossless | 3.696 → 2.204 (-40.4%) | — | — |
| WebP 12 MP lossy | 102.049 → 76.186 (-25.3%) | 89.234 → 84.293 (-5.5%) | 85.801 → 0.071 (-99.917%) |
| HEIC 12 MP 8-bit | 75.838 → 70.500 (-7.0%) | 78.522 → 69.110 (-12.0%) | 0.021 → 0.024 (+13.2%) |
| HEIC 48 MP 10-bit | 352.246 → 347.464 (-1.4%) | — | — |
| AVIF 4 MP 8-bit | 121.041 → 102.395 (-15.4%) | 125.011 → 103.779 (-17.0%) | 121.195 → 0.025 (-99.980%) |
| AVIF 12 MP 10-bit | 234.372 → 207.392 (-11.5%) | — | — |
| JPEG XL 12 MP lossy | 32.885 → 32.848 (-0.1%) | 27.056 → 27.504 (+1.7%) | 0.044 → 0.041 (-8.6%) |
| JPEG XL 24 MP lossless | 41.718 → 33.084 (-20.7%) | — | — |
| GIF 800 x 600 | — | 1.288 → 1.858 (+44.3%) | 0.767 → 0.036 (-95.3%) |
| Animated WebP 1080p | — | 16.865 → 6.002 (-64.4%) | 3.102 → 2.137 (-31.1%) |
| APNG 1080p | — | 14.944 → 7.526 (-49.6%) | 5.335 → 0.369 (-93.1%) |
| BMP 12 MP | 21.989 → 9.277 (-57.8%) | 7.012 → 6.849 (-2.3%) | 5.888 → 7.270 (+23.5%) |
| BMP 48 MP | 56.120 → 45.150 (-19.5%) | — | — |

### Interleaved runs on the qualification hosts

The main jobs repeated the probe in both orders, alternating versions per input. The following tables apply the same sums of per-file medians as above. Arithmetic means and per-input p95 results are listed later in the report.

### macOS 15 · Apple silicon

| Operation | Inputs × edges | 1.5.6 → 1.5.7, ms | Four sums for 1.5.6 | Four sums for 1.5.7 |
|---|---:|---:|---:|---:|
| First open | 15 | 1204.694 → 1158.264 (-3.9%) | 1437.9 / 1224.5 / 1288.4 / 1114.9 | 1593.8 / 1173.6 / 1204.7 / 1113.9 |
| First thumbnail, 256 px | 10 | 364.557 → 342.437 (-6.1%) | 373.1 / 397.5 / 359.2 / 370.8 | 431.3 / 347.6 / 344.2 / 330.2 |
| Repeated thumbnail, 256 px | 10 | 229.148 → 9.557 (-95.8%) | 245.3 / 245.9 / 219.6 / 219.2 | 11.9 / 9.9 / 9.5 / 9.4 |
| First request at each size | 50 | 1878.504 → 1784.046 (-5.0%) | 1955.6 / 1914.5 / 1841.9 / 1902.3 | 1949.4 / 1815.2 / 1795.0 / 1776.3 |
| Repeated request at each size | 50 | 1231.789 → 63.253 (-94.9%) | 1321.1 / 1303.7 / 1178.6 / 1192.9 | 78.2 / 65.5 / 58.5 / 63.3 |

| Input | First open, ms | First thumbnail at 256 px, ms | Repeat at 256 px, ms |
|---|---:|---:|---:|
| JPEG 12 MP baseline | 51.172 → 50.738 (-0.8%) | 18.876 → 18.862 (-0.1%) | 17.630 → 0.259 (-98.5%) |
| JPEG 24 MP progressive | 154.586 → 163.428 (+5.7%) | — | — |
| JPEG 48 MP baseline | 60.111 → 68.043 (+13.2%) | — | — |
| PNG 4 MP RGB | 19.803 → 6.940 (-65.0%) | — | — |
| PNG 12 MP RGBA | 41.646 → 41.286 (-0.9%) | 38.434 → 36.406 (-5.3%) | 0.431 → 0.434 (+0.8%) |
| WebP 4 MP lossless | 9.281 → 4.721 (-49.1%) | — | — |
| WebP 12 MP lossy | 81.694 → 83.979 (+2.8%) | 83.649 → 81.242 (-2.9%) | 81.513 → 0.066 (-99.919%) |
| HEIC 12 MP 8-bit | 82.636 → 73.796 (-10.7%) | 72.216 → 72.425 (+0.3%) | 0.018 → 0.016 (-10.0%) |
| HEIC 48 MP 10-bit | 305.230 → 287.755 (-5.7%) | — | — |
| AVIF 4 MP 8-bit | 112.827 → 94.116 (-16.6%) | 108.736 → 91.356 (-16.0%) | 112.009 → 0.023 (-99.979%) |
| AVIF 12 MP 10-bit | 198.928 → 195.952 (-1.5%) | — | — |
| JPEG XL 12 MP lossy | 23.188 → 22.166 (-4.4%) | 23.342 → 22.358 (-4.2%) | 0.037 → 0.037 (-0.6%) |
| JPEG XL 24 MP lossless | 26.518 → 28.201 (+6.3%) | — | — |
| GIF 800 x 600 | — | 1.075 → 1.127 (+4.8%) | 0.997 → 0.018 (-98.2%) |
| Animated WebP 1080p | — | 4.517 → 4.232 (-6.3%) | 4.218 → 2.513 (-40.4%) |
| APNG 1080p | — | 7.833 → 7.973 (+1.8%) | 5.975 → 0.499 (-91.6%) |
| BMP 12 MP | 8.545 → 8.953 (+4.8%) | 5.877 → 6.456 (+9.8%) | 6.319 → 5.692 (-9.9%) |
| BMP 48 MP | 28.529 → 28.190 (-1.2%) | — | — |

### macOS 26 · Apple silicon

| Operation | Inputs × edges | 1.5.6 → 1.5.7, ms | Four sums for 1.5.6 | Four sums for 1.5.7 |
|---|---:|---:|---:|---:|
| First open | 15 | 1345.726 → 1362.161 (+1.2%) | 1482.3 / 1337.9 / 1525.7 / 1336.2 | 1758.8 / 1286.9 / 1447.8 / 1295.1 |
| First thumbnail, 256 px | 10 | 366.409 → 348.072 (-5.0%) | 436.0 / 395.6 / 363.0 / 342.2 | 471.3 / 363.7 / 348.5 / 325.6 |
| Repeated thumbnail, 256 px | 10 | 226.424 → 12.239 (-94.6%) | 265.9 / 236.1 / 221.3 / 209.4 | 13.7 / 11.3 / 9.7 / 13.5 |
| First request at each size | 50 | 1839.537 → 1823.156 (-0.9%) | 2006.9 / 1952.8 / 1859.3 / 1758.8 | 2044.7 / 1990.4 / 1770.4 / 1721.8 |
| Repeated request at each size | 50 | 1193.039 → 71.000 (-94.0%) | 1336.7 / 1216.9 / 1184.0 / 1143.3 | 77.8 / 70.7 / 66.9 / 66.8 |

| Input | First open, ms | First thumbnail at 256 px, ms | Repeat at 256 px, ms |
|---|---:|---:|---:|
| JPEG 12 MP baseline | 69.263 → 74.185 (+7.1%) | 20.666 → 18.421 (-10.9%) | 17.187 → 0.129 (-99.3%) |
| JPEG 24 MP progressive | 161.688 → 194.042 (+20.0%) | — | — |
| JPEG 48 MP baseline | 74.744 → 84.200 (+12.7%) | — | — |
| PNG 4 MP RGB | 18.746 → 8.424 (-55.1%) | — | — |
| PNG 12 MP RGBA | 40.438 → 42.096 (+4.1%) | 34.964 → 33.979 (-2.8%) | 0.282 → 0.316 (+12.0%) |
| WebP 4 MP lossless | 9.078 → 2.518 (-72.3%) | — | — |
| WebP 12 MP lossy | 89.400 → 93.250 (+4.3%) | 81.525 → 79.468 (-2.5%) | 77.976 → 0.067 (-99.914%) |
| HEIC 12 MP 8-bit | 76.305 → 94.582 (+24.0%) | 67.187 → 75.519 (+12.4%) | 0.022 → 0.019 (-11.7%) |
| HEIC 48 MP 10-bit | 309.603 → 286.518 (-7.5%) | — | — |
| AVIF 4 MP 8-bit | 123.258 → 110.632 (-10.2%) | 114.441 → 98.580 (-13.9%) | 112.666 → 0.021 (-99.981%) |
| AVIF 12 MP 10-bit | 256.443 → 221.456 (-13.6%) | — | — |
| JPEG XL 12 MP lossy | 26.148 → 25.418 (-2.8%) | 24.513 → 22.389 (-8.7%) | 0.039 → 0.038 (-1.6%) |
| JPEG XL 24 MP lossless | 39.736 → 46.717 (+17.6%) | — | — |
| GIF 800 x 600 | — | 1.258 → 1.204 (-4.3%) | 1.041 → 0.020 (-98.1%) |
| Animated WebP 1080p | — | 5.890 → 4.803 (-18.5%) | 3.668 → 1.971 (-46.3%) |
| APNG 1080p | — | 7.626 → 7.101 (-6.9%) | 6.186 → 0.432 (-93.0%) |
| BMP 12 MP | 12.121 → 13.583 (+12.1%) | 8.338 → 6.607 (-20.8%) | 7.356 → 9.225 (+25.4%) |
| BMP 48 MP | 38.752 → 64.539 (+66.5%) | — | — |

## Regression coverage

### Native tests

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 214 | 0 |
| Windows ARM64 | 214 | 0 |
| macOS 15 arm64 | 210 | 0 |
| Linux x64 | 208 | 0 |
| Linux ARM64 | 208 | 0 |
| macOS 26 arm64 | 210 | 0 |
| **Total** | **1264** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

The [Windows and Linux jobs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52494266506), [macOS 15 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52494266529) and [macOS 26 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52494266526) used the release code. The [Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52493792788) and both Mac jobs also built independent platform exports. Tests covered HEIF sequences, AV1 reference and alpha handling, app launch, shell integration, thumbnails, native package contents and architecture. Release packages are unsigned. Apple binaries use ad hoc signatures without Apple notarization. Gatekeeper and Finder extension activation depend on the local Mac.

### Public and retained inputs

These sets overlap. Matching a previous result includes known rejections and explicitly identified previews, composites or partial images. Counts from different sets should not be added together.

* The [public replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52493914395) flagged 316 files for local follow-up. Of [2,736 distinct entries](../tests/compatibility_corpus.jsonl), 2,420 matched on GitHub Actions. The RAW server was unavailable for 257 entries and 59 other transfers failed. Local copies and alternate sources with the recorded byte lengths and SHA-256 digests reproduced 227 more outcomes. **2,647 of 2,736** entries were verified. The [follow-up ledger](stage62-public-rechecks.csv) includes the remaining 89 unavailable originals from raw.pixls.us. They are the same 57 DNG, 16 CR3, four NEF, three ORF, three RW2, two ARW, two RAF, one CR2 and one PEF entries that could not be checked in 1.5.6. They are excluded from the verified count.

* The [vector and animation check](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52493914257) reproduced all 1,443 [expected outcomes](stage51-vectors.jsonl). These comprise 1,000 SVG, 100 SVGZ, 46 SVG with SMIL, 113 Lottie, 55 dotLottie, 100 TGS, 12 JNG, nine MNG, five BPG and three FLIF files. The smaller groups and SVGA remain below the roadmap target of 500 real animations per family.
* The [2,653 raster files](stage58-holdout.jsonl) reproduced the [earlier outcomes](stage58-outcomes.tsv), including 16 partial displays and 76 known rejections.
* The [playback comparison](../tools/stage48_playback.cpp) checked 112,439 frames across 681 GIF, 651 animated WebP and 532 APNG inputs from the [first](stage48-motion.jsonl), [additional](stage48-additional.jsonl) and [later](stage55-motion.jsonl) manifests. It compared pixels, frame timing, order and the loop boundary against serial playback. The 1,864 files also went through the thumbnail replay.
* The [79 AVIF and 27 JPEG XL files](stage47-public.jsonl) matched 1.5.6 at six sizes. A further 187 HEIC and 100 JPEG XL comparisons retained six and nine full-image rejections respectively. The latter set also passed a scalar check. The sequence tests covered nine AVIF, eight animated JPEG XL and two progressive stills. At 4×, 8× and 16×, 131 [zoom checks](../tools/stage57_zoom.cpp) matched adjacent tiles with a single request. Two known AVIF grid rejections remained.
* All [106 ND2 comparisons](stage54-nd2.jsonl) and 1,193 scientific, medical and texture outcomes matched, including 1,013 displayed images and 1,012 first-size thumbnails. The [document replay](stage53-documents.jsonl) reproduced 2,599 displays and 556 expected rejections on 3,155 files including 2,047 PDFs.

* The [HDR comparison](../tools/stage61_reference.cpp) replayed 63 JPEG XT inputs and three gain-map JPEGs. The eight HDR results retained the linear float fingerprints and checked display headroom values from 1.5.6.

### Additional cross-platform checks

The [HDR and SVGA job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52495655673) used four processes in ABBA order for each gain-map pair. The checks compare old and new pixel fingerprints on the same architecture. In the [SVGA set](stage61-svga-all.jsonl), all 111 animations produced visible thumbnails and their four-frame fingerprints agreed on the four Windows and Apple hosts.

| System | RGB map 1∶1, ms | RGB map 1∶4, ms | SVGA 192 px median / p95, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 24.721 → 24.676 (-0.2%) | 73.654 → 74.123 (+0.6%) | 4.42 / 107.96 |
| Windows ARM64 | 21.828 → 21.938 (+0.5%) | 55.308 → 55.097 (-0.4%) | 4.92 / 60.94 |
| macOS 15 arm64 | 15.676 → 13.424 (-14.4%) | 58.393 → 43.176 (-26.1%) | 3.41 / 34.20 |
| macOS 26 arm64 | 12.210 → 13.719 (+12.4%) | 41.577 → 42.946 (+3.3%) | 5.20 / 36.35 |

The [animation check](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52495655758) compares 12-frame generated sequences. Values are median times in milliseconds, including preparation and playback. For each probe and build there are 34 trials across two processes in ABBA order. Frame fingerprints were equal between versions on each host. Hosted workloads can vary between jobs.

| Host | Path | GIF | WebP | APNG |
|---|---|---:|---:|---:|
| Windows x64 (AMD64) | Viewer | 2.213 → 2.233 (+0.9%) | 15.561 → 13.637 (-12.4%) | 32.385 → 26.028 (-19.6%) |
| Windows x64 (AMD64) | Eager decode | 2.268 → 2.195 (-3.2%) | 8.163 → 10.132 (+24.1%) | 24.142 → 27.768 (+15.0%) |
| Windows ARM64 | Viewer | 1.815 → 1.912 (+5.3%) | 9.229 → 9.125 (-1.1%) | 27.530 → 28.038 (+1.8%) |
| Windows ARM64 | Eager decode | 1.888 → 1.925 (+2.0%) | 5.797 → 5.699 (-1.7%) | 25.314 → 25.880 (+2.2%) |
| macOS 15 arm64 | Viewer | 1.395 → 1.595 (+14.4%) | 9.308 → 9.059 (-2.7%) | 25.656 → 23.517 (-8.3%) |
| macOS 15 arm64 | Eager decode | 1.212 → 1.365 (+12.7%) | 8.084 → 8.548 (+5.7%) | 23.534 → 25.997 (+10.5%) |
| macOS 26 arm64 | Viewer | 1.138 → 0.962 (-15.5%) | 7.418 → 6.260 (-15.6%) | 28.570 → 24.422 (-14.5%) |
| macOS 26 arm64 | Eager decode | 0.971 → 1.152 (+18.6%) | 3.923 → 4.569 (+16.5%) | 20.756 → 19.964 (-3.8%) |

## Performance across platforms

Each job ran both versions on the same host. Higher scores and rates are better. Lower times and memory usage are better. A small change on a hosted runner may reverse on another run. Presentation measurements describe the hosted window server. They cannot establish physical display latency.

### CPV-2 Standard

The reference is 1.5.6. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.5.7. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | INTEL(R) XEON(R) PLATINUM 8573C | 15584.45 → 15839.81 (+1.6%) | 19933.95 → 20065.44 (+0.7%) | 95678.28 → 97021.47 (+1.4%) | 19150.45 → 19441.40 (+1.5%) | 538.63 → 538.20 (-0.1%) |
| Windows ARM64 | Cobalt 100 | 27016.64 → 27511.51 (+1.8%) | 29100.65 → 29528.40 (+1.5%) | 180280.48 → 180551.90 (+0.2%) | 32906.96 → 33442.08 (+1.6%) | 544.29 → 544.04 (-0.0%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 36781.71 → 35881.53 (-2.4%) | 41487.97 → 43264.56 (+4.3%) | 177648.84 → 198255.03 (+11.6%) | 43459.64 → 43293.68 (-0.4%) | 804.91 → 807.57 (+0.3%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 38841.49 → 39738.01 (+2.3%) | 42710.40 → 44179.65 (+3.4%) | 220716.02 → 234287.75 (+6.1%) | 46615.94 → 47915.25 (+2.8%) | 902.48 → 902.45 (-0.0%) |

### Variation in CPV-2 animation scores

These are all individual scores, rounded to the nearest point. The first group ran in the order 1.5.6, 1.5.7, 1.5.7, 1.5.6. Mac hosts also ran a second group with the order reversed. Each column lists a version’s runs in chronological order. Neither the fastest nor the slowest run was discarded.

| Host | 1.5.6 | 1.5.7 |
| --- | ---: | ---: |
| Windows AMD64 | 97,277, 94,080 | 98,550, 95,493 |
| Windows ARM64 | 182,701, 177,860 | 178,399, 182,705 |
| macOS 15 | 177,299, 142,921, 146,871, 243,505 | 218,380, 199,350, 199,174, 176,116 |
| macOS 26 | 258,379, 225,264, 185,589, 213,633 | 240,250, 277,550, 191,021, 228,329 |

### Extra CPV-2 comparison on macOS 15

A [second job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52495115704) ran the same tests with four more pairs on a separate macOS 15 host. Each set used the order A B B A B A A B, with A denoting 1.5.6. The last row gives the arithmetic means of all eight scores per version. These measurements are from virtual machines. The timing of physical displays is outside this test.

| Set | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| First job | 36,782 → 35,882 (-2.45%) | 41,488 → 43,265 (+4.28%) | 177,649 → 198,255 (+11.60%) | 43,460 → 43,294 (-0.38%) |
| Second job | 33,376 → 34,547 (+3.51%) | 40,350 → 45,467 (+12.68%) | 183,746 → 189,310 (+3.03%) | 40,269 → 42,068 (+4.47%) |
| All pairs | 35,079 → 35,215 (+0.39%) | 40,919 → 44,366 (+8.42%) | 180,698 → 193,783 (+7.24%) | 41,864 → 42,681 (+1.95%) |

### Extra CPV-2 comparison on macOS 26

A [second job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52495115686) ran the same tests with four more pairs on a separate macOS 26 host. Each set used the order A B B A B A A B, with A denoting 1.5.6. The last row gives the arithmetic means of all eight scores per version. These measurements are from virtual machines. The timing of physical displays is outside this test.

| Set | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| First job | 38,841 → 39,738 (+2.31%) | 42,710 → 44,180 (+3.44%) | 220,716 → 234,288 (+6.15%) | 46,616 → 47,915 (+2.79%) |
| Second job | 44,730 → 49,782 (+11.30%) | 53,992 → 53,126 (-1.60%) | 283,518 → 272,508 (-3.88%) | 54,769 → 59,238 (+8.16%) |
| All pairs | 41,786 → 44,760 (+7.12%) | 48,351 → 48,653 (+0.62%) | 252,117 → 253,398 (+0.51%) | 50,693 → 53,577 (+5.69%) |

## Animation presentation on Apple silicon

The [AppKit check](../tools/stage55_clock.cpp) records each assignment of the front image in an instrumented build. The probe reads the index carried by the published surface since the worker can already be ahead of it. Pixel readback and checksums run after timing. It holds playback paused, then records when the front image changes relative to its scheduled deadline over two full loops. Both versions run twice each in A B B A order on each OS. Each row covers 48 transitions per version. The checks reject early transitions, missing frames, a changed frame while paused or mismatched frame CRCs across builds or loops. These are application publication times on hosted Macs. Physical panel scanout, refresh cadence and power use are outside this measurement. Lower is better.

| Host | Animation | Median lateness ms | p95 ms | Over 5 ms |
| --- | --- | ---: | ---: | ---: |
| macOS 15 | GIF | 0.467 → 0.378 (-19.0%) | 1.289 → 1.113 (-13.7%) | 0 → 0 |
| macOS 15 | WebP | 0.781 → 0.753 (-3.6%) | 1.879 → 2.139 (+13.9%) | 0 → 0 |
| macOS 15 | APNG | 0.520 → 0.511 (-1.8%) | 1.501 → 1.594 (+6.2%) | 0 → 0 |
| macOS 15 | **Combined** | 0.526 → 0.507 (-3.6%) | 1.757 → 1.937 (+10.2%) | 0 → 0 |
| macOS 26 | GIF | 0.736 → 0.610 (-17.1%) | 2.239 → 2.183 (-2.5%) | 2 → 2 |
| macOS 26 | WebP | 0.232 → 0.339 (+45.8%) | 0.716 → 2.145 (+199.5%) | 0 → 0 |
| macOS 26 | APNG | 0.337 → 0.963 (+186.0%) | 2.081 → 2.278 (+9.5%) | 0 → 0 |
| macOS 26 | **Combined** | 0.380 → 0.684 (+80.1%) | 2.081 → 2.183 (+4.9%) | 2 → 2 |

### Preparation and memory

The [split measurement](../tools/stage55_motion.cpp) uses the same three 12-frame CPV-2 sequences in native C++. Each version runs in four processes with nine measurements per sequence per process. The table compares the 1.5.6 and 1.5.7 viewer paths, including compact-frame expansion. Prepare includes the player and the first image. Active time sums preparation and the next eleven advances inside each run, with no waiting, drawing or hashing on the clock. RSS is the median resident size sampled with the player alive after the last frame. It includes allocator state from earlier sequences. CPV-2 timing in the separate table uses the public decoders and the unchanged benchmark rules. Both paths must match every recorded image digest. Expanding compact rows shifts some work to later frames on the worker queue. Percentage changes are omitted for baselines below 0.01 ms.

| Host | Sequence | Prepare ms | Eleven advances ms | Active median ms | Active p95 ms | RSS MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | GIF | 0.617 → 0.628 (+1.7%) | 0.531 → 0.545 (+2.7%) | 1.148 → 1.208 (+5.3%) | 1.809 → 1.717 (-5.1%) | 16.828 → 17.891 (+6.3%) |
| macOS 15 | WebP | 5.132 → 5.551 (+8.2%) | 1.780 → 1.942 (+9.1%) | 6.992 → 7.598 (+8.7%) | 9.716 → 16.648 (+71.4%) | 79.953 → 92.031 (+15.1%) |
| macOS 15 | APNG | 21.933 → 17.139 (-21.9%) | 2.076 → 1.825 (-12.1%) | 24.039 → 18.959 (-21.1%) | 42.313 → 23.090 (-45.4%) | 140.055 → 146.766 (+4.8%) |
| macOS 26 | GIF | 0.704 → 0.605 (-14.1%) | 0.447 → 0.482 (+7.8%) | 1.170 → 1.098 (-6.2%) | 4.259 → 2.609 (-38.7%) | 11.062 → 11.062 (+0.0%) |
| macOS 26 | WebP | 4.554 → 4.963 (+9.0%) | 1.673 → 1.998 (+19.4%) | 6.407 → 6.986 (+9.0%) | 11.997 → 12.002 (+0.0%) | 76.117 → 75.141 (-1.3%) |
| macOS 26 | APNG | 23.471 → 26.631 (+13.5%) | 1.534 → 2.158 (+40.7%) | 25.022 → 29.193 (+16.7%) | 36.576 → 42.414 (+16.0%) | 109.250 → 109.039 (-0.2%) |

### Extended presentation check on macOS 26

A [separate timing job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52493914334) used the same playback code and AppKit entry point on a separate macOS 26.7.3 runner (Apple M1 (Virtual)). It started 16 processes per version in four blocks of A B B A B A A B. Each process ran two loops of each animation. All 1,152 transitions per version matched the index and pixel CRC of the original check. No frame changed early. The table keeps the two measurements separate. Each format has 384 observations per build. The last column counts process pairs where the median delay was lower in 1.5.7.

| Animation | Median lateness ms | p95 ms | p99 ms | Over 5 ms | Lower medians out of 16 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF | 0.134 → 0.122 | 12.519 → 12.512 | 476.247 → 503.269 | 21 → 21 | 8 |
| Animated WebP | 0.128 → 0.139 | 7.529 → 25.176 | 32.797 → 60.975 | 25 → 36 | 8 |
| APNG | 0.113 → 0.112 | 0.935 → 1.669 | 3.352 → 10.234 | 3 → 7 | 6 |
| **Combined** | 0.124 → 0.123 | 3.216 → 8.232 | 381.332 → 373.586 | 49 → 64 | 7 |

## Paired frame handoff on macOS 26

The [macOS 26.7.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52494266526) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 46.405 → 47.183 (+1.7%) | 66.753 → 67.807 (+1.6%) | 4 |
| PNG 12 MP | 40.146 → 41.172 (+2.6%) | 49.898 → 57.730 (+15.7%) | 5 |
| WebP 12 MP | 79.927 → 78.174 (-2.2%) | 108.589 → 103.368 (-4.8%) | 5 |
| GIF | 2.006 → 1.788 (-10.9%) | 2.791 → 3.692 (+32.2%) | 4 |
| Animated WebP | 9.049 → 8.214 (-9.2%) | 14.153 → 19.249 (+36.0%) | 4 |
| APNG | 21.769 → 25.341 (+16.4%) | 36.574 → 38.663 (+5.7%) | 2 |
| GIF decoder | 1.105 → 1.006 (-9.0%) | 1.617 → 1.985 (+22.8%) | 5 |
| WebP animation decoder | 4.383 → 4.807 (+9.7%) | 9.102 → 8.984 (-1.3%) | 4 |
| APNG decoder | 18.104 → 20.172 (+11.4%) | 30.861 → 31.194 (+1.1%) | 4 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 0.641 → 0.606 (-5.4%) | 1.296 → 1.222 (-5.7%) | 0.048 → 0.044 (-8.1%) |
| Animated WebP | 3.882 → 3.883 (+0.0%) | 0.003 → 0.003 (-11.1%) | 4.588 → 4.108 (-10.5%) |
| APNG | 17.207 → 19.585 (+13.8%) | 0.002 → 0.004 (+71.2%) | 3.793 → 4.898 (+29.1%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Camera timings

The [paired camera job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52495115714) tests the six [Kodak K25 captures](stage60-colour.json) and [26 additional RAW files](stage60-camera-inputs.jsonl). The latter cover nine formats using copies verified by size and SHA-256 against the [1.5.4 ledger](stage59-cameras.csv). This is the same 26-file set as in the 1.5.6 timing report. The measurements compare the two versions running on the same machine with the same samples. Comparing these absolute numbers with an earlier report would mix different files and hosts.

The camera probe runs A B B A B A A B on each file. Each value is the geometric mean of per-file medians, in ms. Lower values are faster. File transfer, loading the file into memory and output hashing are excluded. The thumbnail request uses a 256 px bound and precedes full display.

| System | K25 open | K25 thumbnail | Other RAW open | Other RAW thumbnail |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 3.917 → 3.910 (-0.2%) | 4.968 → 4.958 (-0.2%) | 291.259 → 288.925 (-0.8%) | 20.401 → 20.284 (-0.6%) |
| Windows ARM64 | 3.253 → 3.267 (+0.4%) | 4.123 → 4.117 (-0.1%) | 176.241 → 176.851 (+0.3%) | 19.724 → 19.733 (+0.0%) |
| macOS 15 arm64 | 1.416 → 1.640 (+15.8%) | 2.186 → 2.929 (+34.0%) | 217.699 → 220.105 (+1.1%) | 16.276 → 15.974 (-1.9%) |
| macOS 26 arm64 | 2.229 → 2.726 (+22.3%) | 2.697 → 2.954 (+9.5%) | 229.630 → 226.444 (-1.4%) | 16.699 → 17.652 (+5.7%) |

All 26 sensor hashes agreed with the saved sensor buffers on all hosts. Within each comparison both versions produced the same display and thumbnail fingerprints. The six K25 captures matched the calibrated 1.5.6 reference for both versions. The [time and digest records](stage62-camera-timings.json) include the individual measurements.

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.5.6 → 1.5.7 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 83.61 → 77.24 | 76.98 → 76.78 | 85.31 → 82.57 |
| Windows ARM64 | 65.26 → 58.90 | 54.80 → 54.16 | 56.64 → 56.27 |
| macOS 15 arm64 | 876.98 → 349.26 | 182.21 → 158.49 | 204.15 → 192.10 |
| macOS 26 arm64 | 755.44 → 411.93 | 396.34 → 306.70 | 625.78 → 616.65 |

The native 1.5.7 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.88 | 7.91 | 7.91 | 1156.08 |
| Windows ARM64 | 9.39 | 9.43 | 9.43 | 625.925 |
| macOS 15 arm64 | 8.02 | 8.02 | 9.81 | 323.536 |
| macOS 26 arm64 | 6.31 | 6.31 | 6.31 | 422.783 |

## Binary sizes

KiB, 1.5.6 → 1.5.7. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism. The size comparison uses the 1.5.6 package from macOS 15 and the 1.5.7 package from macOS 15. Each startup comparison uses the same host and toolchain for both versions.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7048.5 → 7116.5 | 4911.5 → 4990.5 | 13439.0 → 13586.0 | 462.0 → 462.0 |
| Windows ARM64 | 6729.0 → 6798.5 | 4574.0 → 4655.0 | 12769.0 → 12919.5 | 462.0 → 462.0 |
| macOS 15 arm64 | 6115.5 → 6204.9 | 5411.8 → 5520.5 | 5872.1 → 5935.5 | — |

## Time to first display

The [test entry point](../tools/stage52_paint.cpp) calls the original AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The test uses a disposable checkout. The release contains no timing entry point. The command-line test supplies a file at process entry. The deferred test supplies the name through a test environment variable and requests the file immediately after AppKit finishes launching. Earlier tests which passed the file on the command line could let AppKit request it ahead of the test callback. This version checks that there has been no earlier request. Compare versions within this run. It reports both the total time and the portion after the request. The ready-window test pumps the event loop for 350 ms before requesting the first file. For each scenario and input, eight fresh processes run in a balanced order. Each cell gives the median of four times in ms per version. Timing starts inside the C++ entry point and ends when the AppKit display call returns. The filesystem cache stays enabled. This excludes earlier loader work and physical monitor latency.

The summary is the geometric mean of 15 per-file medians. A separate pooled p95 uses the nearest rank across the 60 individual times per build and scenario. The additional GIF row covers its first frame and stays outside both aggregates. Lower times are better.

### macOS 15 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52494266529)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 212.21 → 176.52 (-16.82%) | 174.34 → 138.94 (-20.31%) | 52.33 → 45.93 (-12.24%) | 61.21 → 59.72 (-2.44%) |
| JPEG 24 MP progressive | 282.48 → 245.95 (-12.93%) | 268.54 → 249.26 (-7.18%) | 154.35 → 157.64 (+2.13%) | 157.92 → 155.04 (-1.83%) |
| JPEG 48 MP baseline | 224.08 → 202.53 (-9.62%) | 272.93 → 253.15 (-7.25%) | 107.87 → 100.24 (-7.07%) | 80.38 → 77.79 (-3.22%) |
| PNG 4 MP RGB | 210.92 → 172.10 (-18.40%) | 246.21 → 213.22 (-13.40%) | 55.39 → 54.57 (-1.48%) | 10.63 → 10.47 (-1.50%) |
| PNG 12 MP RGBA | 213.05 → 187.44 (-12.02%) | 171.28 → 161.47 (-5.73%) | 54.92 → 58.56 (+6.63%) | 80.01 → 73.26 (-8.44%) |
| WebP 4 MP lossless | 194.28 → 164.62 (-15.27%) | 154.40 → 133.14 (-13.77%) | 37.36 → 41.81 (+11.91%) | 9.35 → 13.15 (+40.68%) |
| WebP 12 MP lossy | 170.76 → 148.03 (-13.31%) | 200.45 → 198.45 (-1.00%) | 85.20 → 94.51 (+10.92%) | 93.86 → 91.90 (-2.09%) |
| HEIC 12 MP 8-bit | 190.42 → 163.25 (-14.27%) | 168.47 → 156.27 (-7.24%) | 71.03 → 76.94 (+8.33%) | 87.54 → 94.38 (+7.82%) |
| HEIC 48 MP 10-bit | 411.77 → 365.36 (-11.27%) | 380.12 → 368.94 (-2.94%) | 279.98 → 290.84 (+3.88%) | 306.11 → 303.61 (-0.82%) |
| AVIF 4 MP 8-bit | 240.83 → 183.38 (-23.85%) | 196.85 → 161.25 (-18.08%) | 98.74 → 87.52 (-11.36%) | 114.16 → 104.87 (-8.14%) |
| AVIF 12 MP 10-bit | 334.44 → 248.21 (-25.78%) | 278.99 → 269.57 (-3.38%) | 186.33 → 173.84 (-6.70%) | 217.59 → 200.34 (-7.93%) |
| JPEG XL 12 MP lossy | 173.70 → 162.72 (-6.32%) | 161.10 → 148.64 (-7.73%) | 47.35 → 50.98 (+7.67%) | 33.02 → 36.26 (+9.81%) |
| JPEG XL 24 MP lossless | 169.89 → 153.79 (-9.48%) | 146.43 → 128.97 (-11.93%) | 51.63 → 50.78 (-1.64%) | 45.54 → 45.63 (+0.20%) |
| GIF 800 x 600 | 188.82 → 152.47 (-19.25%) | 164.41 → 114.52 (-30.34%) | 38.52 → 33.91 (-11.98%) | 11.25 → 12.60 (+12.03%) |
| BMP 12 MP | 176.53 → 151.68 (-14.08%) | 199.26 → 194.97 (-2.15%) | 50.31 → 51.96 (+3.29%) | 28.62 → 20.35 (-28.88%) |
| BMP 48 MP | 174.40 → 164.20 (-5.85%) | 212.73 → 180.82 (-15.00%) | 61.23 → 59.01 (-3.63%) | 67.16 → 71.91 (+7.07%) |
| **Geometric mean** | 217.45 → 186.72 (-14.13%) | 207.91 → 188.53 (-9.32%) | 77.82 → 78.15 (+0.42%) | 63.56 → 62.98 (-0.90%) |
| **Pooled p95** | 369.56 → 348.41 (-5.72%) | 356.21 → 364.20 (+2.24%) | 260.99 → 260.97 (-0.00%) | 303.20 → 297.87 (-1.76%) |

The 64 launches with a command-line file generated 64 open requests in 1.5.6 and 64 in 1.5.7. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

### macOS 26 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52494266526)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 491.46 → 400.92 (-18.42%) | 539.02 → 460.01 (-14.66%) | 159.84 → 169.81 (+6.24%) | 204.50 → 191.26 (-6.47%) |
| JPEG 24 MP progressive | 589.02 → 470.11 (-20.19%) | 898.99 → 695.63 (-22.62%) | 460.15 → 384.51 (-16.44%) | 228.79 → 235.66 (+3.00%) |
| JPEG 48 MP baseline | 544.88 → 559.75 (+2.73%) | 1686.64 → 1701.48 (+0.88%) | 441.63 → 412.59 (-6.57%) | 237.52 → 227.72 (-4.13%) |
| PNG 4 MP RGB | 396.96 → 337.86 (-14.89%) | 610.96 → 355.70 (-41.78%) | 106.90 → 96.09 (-10.11%) | 40.85 → 45.37 (+11.06%) |
| PNG 12 MP RGBA | 488.54 → 523.09 (+7.07%) | 627.37 → 542.80 (-13.48%) | 219.36 → 207.12 (-5.58%) | 174.39 → 141.28 (-18.98%) |
| WebP 4 MP lossless | 498.75 → 367.05 (-26.41%) | 444.99 → 358.74 (-19.38%) | 114.85 → 87.73 (-23.61%) | 56.89 → 61.87 (+8.74%) |
| WebP 12 MP lossy | 582.35 → 418.20 (-28.19%) | 490.26 → 488.32 (-0.40%) | 204.68 → 203.94 (-0.36%) | 227.25 → 212.53 (-6.48%) |
| HEIC 12 MP 8-bit | 461.45 → 385.95 (-16.36%) | 584.09 → 500.00 (-14.40%) | 187.70 → 188.11 (+0.22%) | 162.39 → 178.20 (+9.73%) |
| HEIC 48 MP 10-bit | 1379.02 → 1382.11 (+0.22%) | 1988.32 → 1975.33 (-0.65%) | 665.49 → 694.45 (+4.35%) | 604.56 → 563.51 (-6.79%) |
| AVIF 4 MP 8-bit | 409.01 → 291.03 (-28.85%) | 825.21 → 541.15 (-34.42%) | 237.45 → 183.93 (-22.54%) | 151.10 → 139.49 (-7.69%) |
| AVIF 12 MP 10-bit | 654.94 → 553.63 (-15.47%) | 744.97 → 607.99 (-18.39%) | 365.03 → 329.17 (-9.82%) | 336.11 → 306.68 (-8.75%) |
| JPEG XL 12 MP lossy | 402.88 → 347.36 (-13.78%) | 483.33 → 417.01 (-13.72%) | 154.82 → 135.42 (-12.53%) | 203.06 → 174.04 (-14.29%) |
| JPEG XL 24 MP lossless | 479.64 → 385.54 (-19.62%) | 548.39 → 433.96 (-20.87%) | 237.19 → 180.99 (-23.69%) | 149.88 → 170.33 (+13.65%) |
| GIF 800 x 600 | 380.91 → 338.86 (-11.04%) | 418.83 → 336.90 (-19.56%) | 92.55 → 67.79 (-26.75%) | 20.07 → 22.28 (+11.00%) |
| BMP 12 MP | 517.99 → 502.99 (-2.89%) | 545.46 → 563.87 (+3.38%) | 138.46 → 169.04 (+22.08%) | 77.54 → 78.80 (+1.63%) |
| BMP 48 MP | 617.25 → 580.26 (-5.99%) | 642.56 → 592.59 (-7.78%) | 312.93 → 289.09 (-7.62%) | 234.85 → 257.24 (+9.54%) |
| **Geometric mean** | 538.78 → 462.94 (-14.07%) | 697.84 → 589.62 (-15.51%) | 232.24 → 214.07 (-7.82%) | 169.86 → 167.21 (-1.56%) |
| **Pooled p95** | 1318.99 → 706.86 (-46.41%) | 1756.67 → 1907.02 (+8.56%) | 665.09 → 641.20 (-3.59%) | 508.01 → 537.74 (+5.85%) |

The 64 launches with a command-line file generated 64 open requests in 1.5.6 and 64 in 1.5.7. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

## Apple silicon file and thumbnail latency

The interleaved comparison uses the [desktop file interfaces](../tools/stage25_mac_io.cpp) in fresh processes. The four generated CPV-2 files are identical for both versions. No input generation, comparison, process start or drawing time is in these measurements. OS cache stays on. For each file the two builds alternate in a balanced order with six processes per version. The JPEG XL decoding changes in this run are identical to the release. Subsequent scientific container changes are included in full regression.

Each cell shows 1.5.6 → 1.5.7 in milliseconds unless noted. First open includes reading the file. Repeat uses the next five opens in the same process. A 64 MiB decoded-image budget means the large files generally require another decode. The first thumbnail measurement at each size is a cache miss. Repeat times include rereading and comparing the complete compressed file before returning a cached bitmap. A new Quick Look process or another file can prevent reuse.

### macOS 15

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52494266529)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 69.32 → 69.89 (+0.82%) | 79.04 → 90.84 (+14.93%) | 0.0912 → 0.0828 (-9.21%) | 175.58 → 175.77 (+0.11%) |
| HEIC 48 MP, 10-bit | 282.99 → 277.37 (-1.99%) | 302.95 → 283.04 (-6.57%) | 286.1555 → 282.9290 (-1.13%) | 356.77 → 355.59 (-0.33%) |
| JPEG XL 12 MP, VarDCT | 21.20 → 19.63 (-7.41%) | 21.97 → 22.09 (+0.55%) | 0.1411 → 0.1348 (-4.49%) | 125.55 → 125.16 (-0.30%) |
| JPEG XL 24 MP, Modular | 33.73 → 32.82 (-2.71%) | 44.80 → 42.76 (-4.55%) | 36.4869 → 27.7502 (-23.94%) | 111.08 → 109.93 (-1.03%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 73.76 → 71.18 (-3.50%) | 87.09 → 81.29 (-6.65%) | 0.0133 → 0.0139 (+4.86%) | 0.0706 → 0.0895 (+26.75%) |
| HEIC 12 MP, 8-bit | 128 | 71.85 → 72.02 (+0.23%) | 84.90 → 91.85 (+8.18%) | 0.0137 → 0.0171 (+25.11%) | 0.0785 → 0.0752 (-4.27%) |
| HEIC 12 MP, 8-bit | 256 | 71.54 → 72.96 (+1.99%) | 76.56 → 82.66 (+7.96%) | 0.0163 → 0.0163 (+0.26%) | 0.0854 → 0.0944 (+10.49%) |
| HEIC 12 MP, 8-bit | 512 | 73.11 → 71.01 (-2.87%) | 99.12 → 83.04 (-16.23%) | 0.0274 → 0.0277 (+1.22%) | 0.1534 → 0.1392 (-9.28%) |
| HEIC 12 MP, 8-bit | 1024 | 78.62 → 76.49 (-2.71%) | 91.09 → 81.58 (-10.45%) | 0.2342 → 0.2379 (+1.58%) | 0.3470 → 0.3256 (-6.16%) |
| JPEG XL 12 MP, VarDCT | 96 | 22.58 → 21.39 (-5.27%) | 25.91 → 23.30 (-10.07%) | 0.0341 → 0.0382 (+11.91%) | 0.1260 → 0.1316 (+4.43%) |
| JPEG XL 12 MP, VarDCT | 128 | 22.42 → 21.55 (-3.90%) | 23.92 → 33.37 (+39.52%) | 0.0462 → 0.0476 (+3.06%) | 0.1457 → 0.1347 (-7.58%) |
| JPEG XL 12 MP, VarDCT | 256 | 21.92 → 20.86 (-4.84%) | 24.09 → 24.07 (-0.07%) | 0.0387 → 0.0375 (-3.18%) | 0.1550 → 0.1458 (-5.94%) |
| JPEG XL 12 MP, VarDCT | 512 | 21.91 → 22.51 (+2.72%) | 27.81 → 35.34 (+27.04%) | 0.0577 → 0.0533 (-7.69%) | 0.2066 → 0.1974 (-4.49%) |
| JPEG XL 12 MP, VarDCT | 1024 | 27.48 → 28.59 (+4.02%) | 33.15 → 34.45 (+3.93%) | 0.2958 → 0.2841 (-3.93%) | 0.4341 → 0.4563 (+5.12%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### macOS 26

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52494266526)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 71.66 → 82.47 (+15.08%) | 137.12 → 104.62 (-23.70%) | 0.1075 → 0.1148 (+6.76%) | 136.59 → 136.63 (+0.03%) |
| HEIC 48 MP, 10-bit | 257.00 → 266.29 (+3.61%) | 310.11 → 313.06 (+0.95%) | 225.9465 → 220.5785 (-2.38%) | 346.65 → 346.69 (+0.01%) |
| JPEG XL 12 MP, VarDCT | 27.60 → 26.73 (-3.16%) | 31.45 → 33.23 (+5.68%) | 0.1512 → 0.1553 (+2.74%) | 111.25 → 111.29 (+0.04%) |
| JPEG XL 24 MP, Modular | 36.78 → 32.81 (-10.78%) | 49.00 → 39.86 (-18.66%) | 24.1895 → 24.2601 (+0.29%) | 108.45 → 108.39 (-0.06%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 63.71 → 75.02 (+17.77%) | 106.99 → 93.40 (-12.70%) | 0.0150 → 0.0171 (+13.44%) | 0.0884 → 0.0949 (+7.30%) |
| HEIC 12 MP, 8-bit | 128 | 58.76 → 76.51 (+30.22%) | 83.33 → 91.33 (+9.59%) | 0.0160 → 0.0192 (+19.76%) | 0.0876 → 0.0889 (+1.57%) |
| HEIC 12 MP, 8-bit | 256 | 65.31 → 69.29 (+6.08%) | 107.57 → 108.54 (+0.90%) | 0.0180 → 0.0186 (+2.89%) | 0.0993 → 0.0899 (-9.40%) |
| HEIC 12 MP, 8-bit | 512 | 73.09 → 75.62 (+3.47%) | 120.69 → 87.93 (-27.14%) | 0.0350 → 0.0391 (+11.80%) | 0.1947 → 0.2415 (+24.02%) |
| HEIC 12 MP, 8-bit | 1024 | 74.83 → 73.65 (-1.58%) | 95.68 → 100.25 (+4.78%) | 0.0941 → 0.1049 (+11.50%) | 0.1761 → 0.2141 (+21.57%) |
| JPEG XL 12 MP, VarDCT | 96 | 21.61 → 24.21 (+12.00%) | 22.73 → 28.68 (+26.16%) | 0.0387 → 0.0400 (+3.50%) | 0.1634 → 0.1511 (-7.50%) |
| JPEG XL 12 MP, VarDCT | 128 | 21.49 → 23.77 (+10.59%) | 29.04 → 28.32 (-2.50%) | 0.0366 → 0.0776 (+112.19%) | 0.1311 → 0.2165 (+65.14%) |
| JPEG XL 12 MP, VarDCT | 256 | 25.85 → 25.70 (-0.57%) | 49.58 → 27.22 (-45.10%) | 0.0395 → 0.0410 (+4.01%) | 0.1563 → 0.1544 (-1.20%) |
| JPEG XL 12 MP, VarDCT | 512 | 23.95 → 22.34 (-6.75%) | 30.31 → 35.58 (+17.40%) | 0.0616 → 0.0579 (-5.89%) | 0.2244 → 0.2135 (-4.86%) |
| JPEG XL 12 MP, VarDCT | 1024 | 31.06 → 27.94 (-10.02%) | 45.01 → 43.79 (-2.71%) | 0.1323 → 0.1486 (+12.33%) | 0.5265 → 0.6196 (+17.70%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### Public HEIC and JPEG XL files on macOS 15

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52494266529) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 143.68 → 143.00 (-0.47%) | 8.51 → 8.44 (-0.81%) | 0.3744 → 0.2946 (-21.31%) |
| HEIC 381c81913d9f | 8000×6000 | 899.41 → 904.42 (+0.56%) | 890.74 → 962.72 (+8.08%) | 920.3160 → 956.1555 (+3.89%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 229.42 → 239.36 (+4.34%) | 254.13 → 240.77 (-5.26%) | 0.2636 → 0.2836 (+7.59%) |
| HEIC d4ca85af5574 | 4032×3024 | 505.60 → 523.58 (+3.55%) | 8.75 → 9.09 (+3.90%) | 8.5938 → 8.7339 (+1.63%) |
| HEIC 183072b6bdb7 | 3024×4032 | 868.98 → 881.97 (+1.49%) | 873.10 → 875.19 (+0.24%) | 869.3465 → 873.8475 (+0.52%) |
| HEIC 4a604f5f28de | 3000×4000 | 112.28 → 112.59 (+0.27%) | 4.42 → 4.38 (-0.89%) | 4.1079 → 4.1353 (+0.67%) |
| HEIC 6a185aa94b51 | 7008×4672 | 1855.90 → 1983.36 (+6.87%) | 100.67 → 110.87 (+10.13%) | 101.7765 → 106.6455 (+4.78%) |
| HEIC 7d677d740f93 | 3024×4032 | 572.69 → 527.43 (-7.90%) | 542.49 → 534.72 (-1.43%) | 478.7485 → 498.6350 (+4.15%) |
| JXL 69d2f377330a | 2268×1512 | 368.81 → 371.88 (+0.83%) | 354.56 → 369.93 (+4.33%) | 0.6679 → 0.6765 (+1.30%) |
| JXL e1772c603a30 | 2268×1512 | 438.29 → 433.30 (-1.14%) | 428.93 → 438.74 (+2.29%) | 1.0029 → 0.7849 (-21.74%) |
| JXL a30abf0a98a7 | 2268×1512 | 463.16 → 459.55 (-0.78%) | 459.43 → 449.86 (-2.08%) | 0.6341 → 0.7059 (+11.31%) |
| JXL b86339533a63 | 2268×1512 | 474.17 → 494.79 (+4.35%) | 476.25 → 480.76 (+0.95%) | 0.6202 → 0.5911 (-4.70%) |
| JXL f626d866323d | 2268×1512 | 426.53 → 410.02 (-3.87%) | 403.62 → 404.59 (+0.24%) | 0.6986 → 0.7685 (+10.01%) |
| JXL fc2f06a2c3ef | 2268×1512 | 138.82 → 138.51 (-0.22%) | 17.55 → 18.04 (+2.80%) | 0.1545 → 0.1624 (+5.05%) |
| JXL 9ecb01bed20c | 2268×1512 | 132.15 → 131.18 (-0.74%) | 124.37 → 124.03 (-0.27%) | 0.2679 → 0.2686 (+0.27%) |
| JXL 0ff5da49a712 | 2268×1512 | 94.19 → 88.09 (-6.47%) | 95.54 → 89.89 (-5.91%) | 0.2149 → 0.2734 (+27.25%) |
| **HEIC geometric mean** | 8 inputs | 445.60 → 450.07 (+1.00%) | 87.86 → 89.29 (+1.63%) | 24.6390 → 24.5991 (-0.16%) |
| **JXL geometric mean** | 8 inputs | 267.43 → 264.63 (-1.05%) | 202.25 → 202.75 (+0.25%) | 0.4485 → 0.4607 (+2.73%) |

### Public HEIC and JPEG XL files on macOS 26

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52494266526) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 197.86 → 202.01 (+2.09%) | 8.26 → 9.20 (+11.39%) | 0.2238 → 0.2201 (-1.67%) |
| HEIC 381c81913d9f | 8000×6000 | 1065.89 → 1032.24 (-3.16%) | 1055.49 → 1039.47 (-1.52%) | 1033.7550 → 1012.7000 (-2.04%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 251.94 → 250.80 (-0.45%) | 245.29 → 250.91 (+2.29%) | 0.2502 → 0.2876 (+14.96%) |
| HEIC d4ca85af5574 | 4032×3024 | 628.81 → 616.60 (-1.94%) | 8.01 → 7.85 (-1.96%) | 7.8071 → 7.7704 (-0.47%) |
| HEIC 183072b6bdb7 | 3024×4032 | 865.25 → 884.96 (+2.28%) | 856.94 → 824.67 (-3.77%) | 905.8000 → 829.5760 (-8.42%) |
| HEIC 4a604f5f28de | 3000×4000 | 148.71 → 155.39 (+4.49%) | 3.82 → 4.17 (+9.20%) | 3.6716 → 3.8188 (+4.01%) |
| HEIC 6a185aa94b51 | 7008×4672 | 1864.87 → 1920.68 (+2.99%) | 98.15 → 98.72 (+0.58%) | 98.4849 → 98.6774 (+0.20%) |
| HEIC 7d677d740f93 | 3024×4032 | 688.84 → 578.08 (-16.08%) | 567.90 → 567.79 (-0.02%) | 570.6000 → 553.4105 (-3.01%) |
| JXL 69d2f377330a | 2268×1512 | 450.81 → 484.04 (+7.37%) | 441.92 → 460.52 (+4.21%) | 0.8344 → 0.8193 (-1.81%) |
| JXL e1772c603a30 | 2268×1512 | 449.17 → 463.88 (+3.27%) | 450.00 → 446.53 (-0.77%) | 0.6893 → 0.7158 (+3.85%) |
| JXL a30abf0a98a7 | 2268×1512 | 472.35 → 467.55 (-1.02%) | 469.61 → 495.83 (+5.58%) | 0.5370 → 0.5071 (-5.56%) |
| JXL b86339533a63 | 2268×1512 | 514.93 → 528.03 (+2.54%) | 541.92 → 517.63 (-4.48%) | 0.8101 → 0.6527 (-19.43%) |
| JXL f626d866323d | 2268×1512 | 450.85 → 454.71 (+0.86%) | 444.77 → 424.27 (-4.61%) | 0.9653 → 0.7654 (-20.70%) |
| JXL fc2f06a2c3ef | 2268×1512 | 225.27 → 215.32 (-4.42%) | 23.03 → 23.23 (+0.86%) | 0.1103 → 0.1515 (+37.33%) |
| JXL 9ecb01bed20c | 2268×1512 | 114.96 → 113.50 (-1.27%) | 109.46 → 105.75 (-3.39%) | 0.2056 → 0.2111 (+2.72%) |
| JXL 0ff5da49a712 | 2268×1512 | 79.22 → 80.05 (+1.05%) | 75.90 → 74.54 (-1.79%) | 0.2250 → 0.2359 (+4.82%) |
| **HEIC geometric mean** | 8 inputs | 522.12 → 514.67 (-1.43%) | 86.48 → 88.13 (+1.90%) | 23.2178 → 23.2761 (+0.25%) |
| **JXL geometric mean** | 8 inputs | 286.63 → 289.48 (+1.00%) | 213.44 → 212.13 (-0.61%) | 0.4328 → 0.4278 (-1.18%) |

## Opening files through the Apple viewer

The [file probe](../tools/stage25_mac_io.cpp) opens each input through the viewer’s native Media constructor. Each case ran in both orders, one alternating group per input. This is a different measurement from decoding the entire in-memory CPV-2 suite or starting the viewer and drawing through AppKit. Times are in ms. SD is the population standard deviation across four run medians. The repeated p95 is the mean of the slowest of five opens in each run.

### macOS 15 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 70.76 → 54.95 (-22.3%) | 0.53 → 0.49 (-6.0%) | 0.68 → 0.72 (+6.8%) | 0.02 → 0.02 |
| JPEG 24 MP progressive | 154.10 → 159.41 (+3.4%) | 153.34 → 149.98 (-2.2%) | 176.73 → 190.78 (+7.9%) | 27.27 → 28.27 |
| JPEG 48 MP baseline | 60.75 → 67.37 (+10.9%) | 64.19 → 66.66 (+3.8%) | 72.23 → 70.55 (-2.3%) | 4.88 → 2.85 |
| PNG 4 MP RGB | 19.83 → 12.98 (-34.5%) | 0.09 → 0.07 (-13.3%) | 0.11 → 0.11 (-1.0%) | 0.01 → 0.01 |
| PNG 12 MP RGBA | 42.08 → 44.45 (+5.6%) | 0.76 → 0.73 (-3.7%) | 1.05 → 0.77 (-27.3%) | 0.07 → 0.03 |
| WebP 4 MP lossless | 11.25 → 6.92 (-38.5%) | 0.13 → 0.11 (-14.1%) | 0.24 → 0.21 (-14.8%) | 0.00 → 0.02 |
| WebP 12 MP lossy | 81.18 → 84.88 (+4.6%) | 0.19 → 0.18 (-8.0%) | 0.45 → 0.25 (-44.3%) | 0.02 → 0.01 |
| HEIC 12 MP 8-bit | 82.71 → 78.70 (-4.8%) | 0.09 → 0.07 (-19.8%) | 0.14 → 0.09 (-33.3%) | 0.01 → 0.01 |
| HEIC 48 MP 10-bit | 316.32 → 320.95 (+1.5%) | 294.22 → 299.66 (+1.8%) | 308.54 → 325.65 (+5.5%) | 19.76 → 24.37 |
| AVIF 4 MP 8-bit | 117.78 → 94.99 (-19.4%) | 0.08 → 0.06 (-27.7%) | 0.14 → 0.11 (-22.5%) | 0.02 → 0.01 |
| AVIF 12 MP 10-bit | 206.50 → 198.50 (-3.9%) | 0.15 → 0.17 (+10.7%) | 0.18 → 0.22 (+22.5%) | 0.00 → 0.01 |
| JPEG XL 12 MP lossy | 27.06 → 26.06 (-3.7%) | 0.15 → 0.14 (-8.7%) | 0.19 → 0.22 (+18.5%) | 0.01 → 0.01 |
| JPEG XL 24 MP lossless | 28.17 → 33.33 (+18.3%) | 26.57 → 25.59 (-3.7%) | 29.31 → 27.63 (-5.7%) | 0.92 → 0.70 |
| BMP 12 MP | 11.31 → 21.15 (+87.1%) | 8.04 → 7.27 (-9.6%) | 10.32 → 8.09 (-21.6%) | 1.61 → 0.96 |
| BMP 48 MP | 36.64 → 66.85 (+82.4%) | 27.74 → 26.64 (-3.9%) | 30.98 → 33.15 (+7.0%) | 2.68 → 1.03 |

### macOS 26 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 76.52 → 75.87 (-0.9%) | 0.48 → 0.38 (-22.3%) | 0.76 → 1.02 (+34.5%) | 0.11 → 0.08 |
| JPEG 24 MP progressive | 157.46 → 193.49 (+22.9%) | 127.24 → 140.32 (+10.3%) | 140.74 → 160.79 (+14.2%) | 7.55 → 6.11 |
| JPEG 48 MP baseline | 75.13 → 83.22 (+10.8%) | 61.95 → 67.82 (+9.5%) | 69.35 → 75.96 (+9.5%) | 4.02 → 13.58 |
| PNG 4 MP RGB | 19.24 → 14.41 (-25.1%) | 0.12 → 0.12 (-2.3%) | 0.17 → 0.14 (-15.6%) | 0.03 → 0.04 |
| PNG 12 MP RGBA | 41.33 → 42.21 (+2.1%) | 0.50 → 0.49 (-0.8%) | 0.78 → 0.88 (+11.8%) | 0.04 → 0.02 |
| WebP 4 MP lossless | 9.15 → 5.96 (-34.8%) | 0.18 → 0.17 (-6.5%) | 0.24 → 0.20 (-17.1%) | 0.07 → 0.01 |
| WebP 12 MP lossy | 92.30 → 89.77 (-2.7%) | 0.22 → 0.19 (-11.7%) | 0.30 → 0.23 (-22.4%) | 0.03 → 0.01 |
| HEIC 12 MP 8-bit | 80.85 → 92.80 (+14.8%) | 0.12 → 0.13 (+14.7%) | 0.17 → 0.19 (+11.6%) | 0.01 → 0.05 |
| HEIC 48 MP 10-bit | 309.18 → 316.08 (+2.2%) | 238.42 → 243.47 (+2.1%) | 289.59 → 280.28 (-3.2%) | 14.86 → 16.07 |
| AVIF 4 MP 8-bit | 132.72 → 109.73 (-17.3%) | 0.10 → 0.11 (+10.8%) | 0.15 → 0.19 (+26.6%) | 0.02 → 0.02 |
| AVIF 12 MP 10-bit | 259.22 → 218.21 (-15.8%) | 0.17 → 0.20 (+14.0%) | 0.41 → 0.24 (-40.7%) | 0.03 → 0.07 |
| JPEG XL 12 MP lossy | 32.63 → 29.25 (-10.4%) | 0.15 → 0.15 (+0.8%) | 0.17 → 0.23 (+35.3%) | 0.01 → 0.01 |
| JPEG XL 24 MP lossless | 40.60 → 49.39 (+21.7%) | 25.60 → 26.91 (+5.1%) | 30.15 → 31.71 (+5.2%) | 2.22 → 3.00 |
| BMP 12 MP | 14.17 → 24.97 (+76.1%) | 5.04 → 5.76 (+14.3%) | 6.07 → 7.05 (+16.1%) | 0.24 → 0.66 |
| BMP 48 MP | 80.02 → 101.79 (+27.2%) | 19.73 → 22.33 (+13.2%) | 23.03 → 31.87 (+38.4%) | 1.81 → 4.46 |

### macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.5.6 → 1.5.7. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 | 1266.4 → 1271.5 (+0.40%) | 576.3 → 577.8 (+0.27%) | 232.5 → 10.2 (-95.63%) | 1249.1 → 66.4 (-94.69%) |
| macOS 26 | 1420.5 → 1447.1 (+1.87%) | 480.0 → 508.5 (+5.94%) | 233.2 → 12.1 (-94.83%) | 1220.2 → 70.6 (-94.22%) |

## Navigation in large folders

The [folder test](../tools/stage53_folder.cpp) populates a separate temporary folder for each run with 10,000 supported file names in eight formats, 1,000 unsupported files and 100 directories named like images. The files are empty. The test measures the native selectors without file decoding. It checks both neighbours, wraparound in both directions and list updates after insertion and rename. Windows may reuse its directory index while the change watch remains valid. The Mac reader scans the folder and keeps the two nearest entries.

The [Windows job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52493914306) and both Apple jobs run the two versions twice each in balanced order. In milliseconds, the first column is the mean first lookup, followed by the median and nearest-rank p95 of the 80 following lookups per version. The last column averages the first lookup after each change. Neither selector changed in this release. These first lookups are too variable to establish a change in performance.

| Host | First | Following | Following p95 | After change |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 4.0063 → 4.0754 | 0.0005 → 0.0006 | 0.0008 → 0.0009 | 3.2607 → 3.3935 |
| Windows ARM64 | 3.7330 → 4.0199 | 0.0007 → 0.0006 | 0.0014 → 0.0008 | 3.3716 → 3.2085 |
| macOS 15 arm64 | 16.5730 → 15.8903 | 15.1463 → 14.7683 | 16.6767 → 16.2428 | 16.7541 → 16.1971 |
| macOS 26 arm64 | 19.8651 → 23.2518 | 15.7178 → 15.4785 | 29.0295 → 20.6451 | 19.8270 → 16.7119 |

## Large raster and animation checks

The [large raster test](../tests/large_raster_tests.cpp) streams generated 24-bit BMP input. The table shows a single 256 px thumbnail request per size and version in ms. Maximum read size did not increase and stayed at or below 510,000 bytes. The same suite verifies full-size crops, an overview and viewport access. These single timings indicate scale and can vary substantially.

| Host | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 62.52 → 64.80 | 95.86 → 85.89 | 141.73 → 149.68 | 283.85 → 301.77 |
| Windows ARM64 | 62.33 → 65.37 | 79.62 → 79.46 | 113.94 → 114.06 | 227.12 → 229.30 |
| macOS 15 arm64 | 34.95 → 35.73 | 45.35 → 45.53 | 73.43 → 73.02 | 146.18 → 149.04 |
| macOS 26 arm64 | 53.11 → 34.34 | 58.16 → 43.13 | 108.56 → 90.50 | 253.04 → 197.41 |

The [frame test](../tests/stage28_render.cpp) times in-memory rendering. Each value in ms is the average of the two per-run medians. Pixel fingerprints matched in every rendering, focus and colour probe. This measures rendering cost separately from playback pacing.

| Host | GIF | APNG | WebP | SVG motion | Lottie motion |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.248 → 0.265 | 0.252 → 0.255 | 0.658 → 0.665 | 1.347 → 1.269 | 0.463 → 0.464 |
| Windows ARM64 | 0.360 → 0.359 | 0.119 → 0.116 | 0.439 → 0.434 | 0.777 → 0.778 | 0.059 → 0.059 |
| macOS 15 arm64 | 0.315 → 0.324 | 0.092 → 0.105 | 0.280 → 0.304 | 0.502 → 0.497 | 0.069 → 0.066 |
| macOS 26 arm64 | 0.307 → 0.335 | 0.090 → 0.100 | 0.290 → 0.343 | 0.538 → 0.543 | 0.071 → 0.081 |

In the [Apple surface test](../tests/stage34_apple.cpp), the animation player advances through 12 GIF frames. The test retains the first 12 surfaces across 16 further loops, releases the player and verifies all retained pixels. Values are the median of four per-run medians and of four per-run maxima, in ms per loop.

| Host | Median | Maximum |
| --- | ---: | ---: |
| macOS 15 arm64 | 0.340 → 0.305 | 0.784 → 0.823 |
| macOS 26 arm64 | 0.286 → 0.307 | 0.824 → 1.031 |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The HEIC and AVIF thumbnail cases are 12 MP and 4 MP respectively, both 8-bit. JPEG XL is 12 MP lossy. The labels correspond to CPV-2 inputs 4, 7, 9 and 11. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | PNG 96 px | 34.98 → 38.66 (+10.5%) | 0.49 → 0.56 (+15.9%) | 0.70 → 0.77 (+10.8%) | 0.08 → 0.28 |
| macOS 15 arm64 | PNG 128 px | 36.65 → 36.25 (-1.1%) | 0.84 → 0.48 (-43.7%) | 1.09 → 0.68 (-37.5%) | 0.33 → 0.04 |
| macOS 15 arm64 | PNG 256 px | 38.36 → 36.97 (-3.6%) | 0.47 → 0.44 (-5.8%) | 1.02 → 0.69 (-32.1%) | 0.09 → 0.03 |
| macOS 15 arm64 | PNG 512 px | 42.33 → 34.26 (-19.1%) | 0.55 → 0.52 (-6.3%) | 0.87 → 0.88 (+0.4%) | 0.10 → 0.06 |
| macOS 15 arm64 | PNG 1024 px | 42.52 → 35.60 (-16.3%) | 1.00 → 0.80 (-19.8%) | 1.38 → 1.00 (-27.9%) | 0.19 → 0.05 |
| macOS 15 arm64 | HEIC 96 px | 73.45 → 73.40 (-0.1%) | 0.0147 → 0.0138 (-6.314%) | 0.0809 → 0.0656 (-18.851%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 128 px | 72.24 → 70.24 (-2.8%) | 0.0155 → 0.0147 (-4.714%) | 0.0754 → 0.0710 (-5.802%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 256 px | 74.95 → 72.04 (-3.9%) | 0.0182 → 0.0165 (-9.387%) | 0.0869 → 0.1454 (+67.314%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 512 px | 71.97 → 73.62 (+2.3%) | 0.0450 → 0.0294 (-34.638%) | 0.15 → 0.13 (-14.0%) | 0.03 → 0.00 |
| macOS 15 arm64 | HEIC 1024 px | 79.42 → 79.42 (+0.0%) | 0.24 → 0.24 (-3.4%) | 0.35 → 0.38 (+7.7%) | 0.03 → 0.01 |
| macOS 15 arm64 | AVIF 96 px | 106.10 → 99.59 (-6.1%) | 114.8983 → 0.0197 (-99.983%) | 121.9928 → 0.0905 (-99.926%) | 10.46 → 0.00 |
| macOS 15 arm64 | AVIF 128 px | 105.48 → 95.69 (-9.3%) | 113.6725 → 0.0311 (-99.973%) | 122.2608 → 0.0965 (-99.921%) | 8.73 → 0.02 |
| macOS 15 arm64 | AVIF 256 px | 113.94 → 90.99 (-20.1%) | 113.7955 → 0.0324 (-99.972%) | 135.76 → 0.18 (-99.9%) | 8.11 → 0.02 |
| macOS 15 arm64 | AVIF 512 px | 108.59 → 91.63 (-15.6%) | 117.9055 → 0.0437 (-99.963%) | 123.09 → 0.18 (-99.8%) | 14.46 → 0.01 |
| macOS 15 arm64 | AVIF 1024 px | 113.40 → 96.95 (-14.5%) | 120.95 → 0.34 (-99.7%) | 133.00 → 0.53 (-99.6%) | 6.73 → 0.02 |
| macOS 15 arm64 | JPEG XL 96 px | 23.81 → 23.29 (-2.2%) | 0.0370 → 0.0431 (+16.413%) | 0.17 → 0.15 (-13.9%) | 0.00 → 0.01 |
| macOS 15 arm64 | JPEG XL 128 px | 22.56 → 24.53 (+8.7%) | 0.0363 → 0.0548 (+51.248%) | 0.13 → 0.16 (+24.3%) | 0.00 → 0.03 |
| macOS 15 arm64 | JPEG XL 256 px | 23.48 → 22.11 (-5.8%) | 0.0388 → 0.0383 (-1.289%) | 0.17 → 0.17 (-0.4%) | 0.00 → 0.00 |
| macOS 15 arm64 | JPEG XL 512 px | 22.79 → 23.75 (+4.2%) | 0.0524 → 0.0596 (+13.770%) | 0.21 → 0.19 (-6.2%) | 0.00 → 0.01 |
| macOS 15 arm64 | JPEG XL 1024 px | 31.18 → 29.87 (-4.2%) | 0.30 → 0.36 (+21.6%) | 0.44 → 0.55 (+24.5%) | 0.04 → 0.12 |
| macOS 26 arm64 | PNG 96 px | 38.18 → 39.77 (+4.2%) | 0.32 → 0.53 (+67.1%) | 0.56 → 0.78 (+40.2%) | 0.11 → 0.27 |
| macOS 26 arm64 | PNG 128 px | 37.47 → 39.85 (+6.3%) | 0.29 → 0.29 (+1.3%) | 0.54 → 0.64 (+19.4%) | 0.04 → 0.02 |
| macOS 26 arm64 | PNG 256 px | 41.36 → 42.61 (+3.0%) | 0.28 → 0.43 (+53.7%) | 0.67 → 0.91 (+35.3%) | 0.02 → 0.21 |
| macOS 26 arm64 | PNG 512 px | 37.50 → 34.76 (-7.3%) | 0.34 → 0.39 (+15.3%) | 0.59 → 0.61 (+4.7%) | 0.02 → 0.17 |
| macOS 26 arm64 | PNG 1024 px | 38.92 → 37.47 (-3.7%) | 0.51 → 0.50 (-1.8%) | 0.91 → 0.96 (+6.0%) | 0.09 → 0.04 |
| macOS 26 arm64 | HEIC 96 px | 63.46 → 70.21 (+10.6%) | 0.0242 → 0.0176 (-27.252%) | 0.13 → 0.12 (-3.2%) | 0.01 → 0.00 |
| macOS 26 arm64 | HEIC 128 px | 67.23 → 79.36 (+18.1%) | 0.0232 → 0.0228 (-1.881%) | 0.11 → 0.12 (+9.5%) | 0.01 → 0.01 |
| macOS 26 arm64 | HEIC 256 px | 69.79 → 73.61 (+5.5%) | 0.0270 → 0.0227 (-15.900%) | 0.12 → 0.12 (+3.6%) | 0.01 → 0.01 |
| macOS 26 arm64 | HEIC 512 px | 77.97 → 70.12 (-10.1%) | 0.0688 → 0.0596 (-13.442%) | 0.72 → 0.45 (-37.3%) | 0.04 → 0.04 |
| macOS 26 arm64 | HEIC 1024 px | 73.53 → 78.39 (+6.6%) | 0.12 → 0.12 (-1.0%) | 0.20 → 0.21 (+5.0%) | 0.04 → 0.02 |
| macOS 26 arm64 | AVIF 96 px | 111.72 → 96.39 (-13.7%) | 109.2378 → 0.0252 (-99.977%) | 117.40 → 0.11 (-99.9%) | 7.35 → 0.01 |
| macOS 26 arm64 | AVIF 128 px | 107.57 → 96.38 (-10.4%) | 102.7451 → 0.0289 (-99.972%) | 114.47 → 0.13 (-99.9%) | 3.47 → 0.01 |
| macOS 26 arm64 | AVIF 256 px | 115.03 → 99.09 (-13.9%) | 118.2782 → 0.0221 (-99.981%) | 136.38 → 0.11 (-99.9%) | 16.43 → 0.00 |
| macOS 26 arm64 | AVIF 512 px | 101.78 → 94.96 (-6.7%) | 102.6518 → 0.0616 (-99.940%) | 107.81 → 0.30 (-99.7%) | 3.92 → 0.04 |
| macOS 26 arm64 | AVIF 1024 px | 104.33 → 105.65 (+1.3%) | 120.68 → 0.19 (-99.8%) | 137.39 → 1.30 (-99.1%) | 17.08 → 0.03 |
| macOS 26 arm64 | JPEG XL 96 px | 23.43 → 22.01 (-6.1%) | 0.0431 → 0.0620 (+44.107%) | 0.15 → 0.17 (+10.5%) | 0.01 → 0.04 |
| macOS 26 arm64 | JPEG XL 128 px | 21.37 → 21.97 (+2.8%) | 0.0386 → 0.0518 (+34.268%) | 0.14 → 0.16 (+14.7%) | 0.00 → 0.03 |
| macOS 26 arm64 | JPEG XL 256 px | 25.41 → 22.33 (-12.1%) | 0.0444 → 0.0382 (-13.965%) | 0.16 → 0.14 (-9.1%) | 0.01 → 0.00 |
| macOS 26 arm64 | JPEG XL 512 px | 22.72 → 23.48 (+3.3%) | 0.0582 → 0.1029 (+76.931%) | 0.23 → 0.26 (+10.3%) | 0.01 → 0.08 |
| macOS 26 arm64 | JPEG XL 1024 px | 31.28 → 31.76 (+1.5%) | 0.16 → 0.20 (+29.3%) | 0.48 → 0.46 (-4.1%) | 0.06 → 0.13 |

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. Throughput is in GPix/s. Both versions report the recorded rate directly in this unit. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 67.46 → 68.44 (+1.5%) | 68.37 → 76.82 (+12.4%) | 0.03 → 0.26 | 0.177873 → 0.175333 (-1.4%) |
| JPEG 24 MP progressive | 258.71 → 263.25 (+1.8%) | 261.52 → 267.22 (+2.2%) | 0.45 → 1.70 | 0.092769 → 0.091173 (-1.7%) |
| JPEG 48 MP baseline | 169.09 → 170.56 (+0.9%) | 181.41 → 180.86 (-0.3%) | 0.68 → 0.30 | 0.283875 → 0.281433 (-0.9%) |
| PNG 4 MP RGB | 15.78 → 15.84 (+0.4%) | 15.94 → 15.92 (-0.2%) | 0.03 → 0.08 | 0.253426 → 0.252468 (-0.4%) |
| PNG 12 MP RGBA | 89.26 → 88.80 (-0.5%) | 91.57 → 90.23 (-1.5%) | 0.28 → 0.14 | 0.134446 → 0.135139 (+0.5%) |
| WebP 4 MP lossless | 5.09 → 5.13 (+0.7%) | 5.14 → 5.14 (+0.0%) | 0.01 → 0.00 | 0.786056 → 0.780290 (-0.7%) |
| WebP 12 MP lossy | 146.93 → 143.07 (-2.6%) | 156.51 → 144.29 (-7.8%) | 3.41 → 0.26 | 0.081714 → 0.083876 (+2.6%) |
| HEIC 12 MP 8-bit | 132.47 → 135.66 (+2.4%) | 137.29 → 137.18 (-0.1%) | 0.15 → 0.29 | 0.090587 → 0.088455 (-2.4%) |
| HEIC 48 MP 10-bit | 588.43 → 597.31 (+1.5%) | 632.71 → 608.45 (-3.8%) | 4.71 → 1.55 | 0.081578 → 0.080360 (-1.5%) |
| AVIF 4 MP 8-bit | 264.03 → 195.13 (-26.1%) | 271.44 → 204.54 (-24.6%) | 45.16 → 0.75 | 0.015606 → 0.020499 (+31.3%) |
| AVIF 12 MP 10-bit | 479.47 → 450.10 (-6.1%) | 551.19 → 459.53 (-16.6%) | 6.48 → 2.81 | 0.025032 → 0.026662 (+6.5%) |
| JPEG XL 12 MP lossy | 47.62 → 48.05 (+0.9%) | 49.45 → 48.33 (-2.3%) | 0.17 → 0.05 | 0.252002 → 0.249755 (-0.9%) |
| JPEG XL 24 MP lossless | 114.79 → 113.52 (-1.1%) | 121.54 → 130.30 (+7.2%) | 3.38 → 1.83 | 0.209251 → 0.211463 (+1.1%) |
| BMP 12 MP | 18.22 → 18.21 (-0.1%) | 18.59 → 18.42 (-0.9%) | 0.02 → 0.03 | 0.658466 → 0.658808 (+0.1%) |
| BMP 48 MP | 71.63 → 71.65 (+0.0%) | 74.28 → 74.82 (+0.7%) | 0.26 → 0.00 | 0.670103 → 0.669968 (-0.0%) |
| JPEG 256 px | 21.31 → 21.21 (-0.5%) | 21.94 → 21.52 (-1.9%) | 0.10 → 0.10 | 0.002306 → 0.002317 (+0.5%) |
| PNG 256 px | 58.30 → 58.69 (+0.7%) | 58.68 → 58.96 (+0.5%) | 0.17 → 0.21 | 0.000843 → 0.000838 (-0.7%) |
| WebP 256 px | 153.10 → 151.76 (-0.9%) | 159.31 → 162.05 (+1.7%) | 0.66 → 0.30 | 0.000321 → 0.000324 (+0.9%) |
| HEIC 256 px | 141.93 → 144.83 (+2.0%) | 150.08 → 149.60 (-0.3%) | 0.94 → 0.72 | 0.000346 → 0.000339 (-2.0%) |
| AVIF 256 px | 224.30 → 198.61 (-11.5%) | 268.35 → 204.35 (-23.8%) | 0.84 → 0.22 | 0.000292 → 0.000330 (+12.9%) |
| JPEG XL 256 px | 55.55 → 55.14 (-0.7%) | 62.88 → 55.85 (-11.2%) | 0.49 → 0.33 | 0.000885 → 0.000891 (+0.7%) |
| GIF 256 px | 2.06 → 2.09 (+1.1%) | 2.12 → 2.17 (+2.3%) | 0.00 → 0.01 | 0.023802 → 0.023550 (-1.1%) |
| Animated WebP 256 px | 11.43 → 11.55 (+1.1%) | 11.66 → 11.60 (-0.5%) | 0.03 → 0.09 | 0.003227 → 0.003191 (-1.1%) |
| APNG 256 px | 10.53 → 10.59 (+0.5%) | 11.30 → 11.02 (-2.4%) | 0.07 → 0.01 | 0.003500 → 0.003483 (-0.5%) |
| BMP 256 px | 12.11 → 12.39 (+2.4%) | 12.44 → 12.69 (+2.0%) | 0.04 → 0.20 | 0.004060 → 0.003968 (-2.3%) |
| GIF 800 x 600 | 3.04 → 2.96 (-2.5%) | 3.60 → 3.55 (-1.2%) | 0.15 → 0.11 | 1.899734 → 1.946928 (+2.5%) |
| Animated WebP 1080p | 15.70 → 15.51 (-1.2%) | 18.95 → 15.67 (-17.3%) | 0.03 → 0.13 | 1.585238 → 1.604531 (+1.2%) |
| APNG 1080p | 29.21 → 29.07 (-0.5%) | 29.53 → 29.38 (-0.5%) | 0.07 → 0.05 | 0.851897 → 0.855915 (+0.5%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 57.84 → 57.95 (+0.2%) | 57.91 → 58.29 (+0.6%) | 0.06 → 0.00 | 0.207478 → 0.207064 (-0.2%) |
| JPEG 24 MP progressive | 157.38 → 157.62 (+0.2%) | 163.75 → 161.52 (-1.4%) | 0.92 → 0.06 | 0.152505 → 0.152269 (-0.2%) |
| JPEG 48 MP baseline | 85.31 → 84.65 (-0.8%) | 86.52 → 85.16 (-1.6%) | 0.06 → 0.17 | 0.562621 → 0.567065 (+0.8%) |
| PNG 4 MP RGB | 8.58 → 8.64 (+0.6%) | 8.74 → 8.78 (+0.5%) | 0.04 → 0.00 | 0.465944 → 0.463092 (-0.6%) |
| PNG 12 MP RGBA | 57.05 → 57.01 (-0.1%) | 57.31 → 57.15 (-0.3%) | 0.22 → 0.11 | 0.210363 → 0.210504 (+0.1%) |
| WebP 4 MP lossless | 1.78 → 1.82 (+2.2%) | 1.81 → 1.85 (+2.1%) | 0.05 → 0.01 | 2.245742 → 2.196622 (-2.2%) |
| WebP 12 MP lossy | 82.90 → 83.28 (+0.5%) | 83.73 → 85.26 (+1.8%) | 0.16 → 0.04 | 0.144749 → 0.144095 (-0.5%) |
| HEIC 12 MP 8-bit | 97.65 → 96.90 (-0.8%) | 98.05 → 97.65 (-0.4%) | 0.72 → 0.73 | 0.122897 → 0.123852 (+0.8%) |
| HEIC 48 MP 10-bit | 400.67 → 399.10 (-0.4%) | 402.82 → 400.36 (-0.6%) | 1.22 → 0.26 | 0.119800 → 0.120271 (+0.4%) |
| AVIF 4 MP 8-bit | 174.42 → 147.22 (-15.6%) | 174.97 → 147.49 (-15.7%) | 0.21 → 0.26 | 0.022933 → 0.027171 (+18.5%) |
| AVIF 12 MP 10-bit | 328.77 → 284.55 (-13.5%) | 341.47 → 284.76 (-16.6%) | 0.02 → 0.03 | 0.036499 → 0.042172 (+15.5%) |
| JPEG XL 12 MP lossy | 23.35 → 23.16 (-0.8%) | 23.78 → 23.34 (-1.9%) | 0.28 → 0.02 | 0.513920 → 0.518153 (+0.8%) |
| JPEG XL 24 MP lossless | 33.26 → 35.51 (+6.8%) | 36.32 → 35.94 (-1.1%) | 0.09 → 0.21 | 0.721592 → 0.675982 (-6.3%) |
| BMP 12 MP | 6.33 → 6.30 (-0.5%) | 6.46 → 6.40 (-1.1%) | 0.02 → 0.03 | 1.894625 → 1.904208 (+0.5%) |
| BMP 48 MP | 26.24 → 25.53 (-2.7%) | 26.63 → 26.29 (-1.3%) | 0.07 → 0.23 | 1.829316 → 1.880074 (+2.8%) |
| JPEG 256 px | 18.51 → 18.55 (+0.2%) | 18.55 → 18.59 (+0.2%) | 0.04 → 0.00 | 0.002655 → 0.002650 (-0.2%) |
| PNG 256 px | 66.86 → 66.73 (-0.2%) | 67.07 → 66.99 (-0.1%) | 0.35 → 0.25 | 0.000735 → 0.000737 (+0.2%) |
| WebP 256 px | 86.05 → 86.66 (+0.7%) | 87.40 → 87.67 (+0.3%) | 0.28 → 0.08 | 0.000571 → 0.000567 (-0.7%) |
| HEIC 256 px | 104.34 → 104.19 (-0.1%) | 105.00 → 105.08 (+0.1%) | 0.02 → 0.24 | 0.000471 → 0.000472 (+0.1%) |
| AVIF 256 px | 180.58 → 152.95 (-15.3%) | 182.78 → 153.28 (-16.1%) | 0.25 → 0.80 | 0.000363 → 0.000428 (+18.1%) |
| JPEG XL 256 px | 25.56 → 25.70 (+0.5%) | 25.92 → 26.14 (+0.9%) | 0.02 → 0.02 | 0.001923 → 0.001913 (-0.5%) |
| GIF 256 px | 0.93 → 0.93 (-0.9%) | 1.02 → 0.94 (-7.3%) | 0.00 → 0.01 | 0.052570 → 0.053060 (+0.9%) |
| Animated WebP 256 px | 6.25 → 6.33 (+1.3%) | 6.45 → 6.43 (-0.4%) | 0.01 → 0.03 | 0.005899 → 0.005827 (-1.2%) |
| APNG 256 px | 9.57 → 9.58 (+0.2%) | 9.78 → 9.83 (+0.5%) | 0.00 → 0.04 | 0.003853 → 0.003847 (-0.2%) |
| BMP 256 px | 8.03 → 8.06 (+0.4%) | 8.15 → 8.40 (+3.2%) | 0.08 → 0.06 | 0.006123 → 0.006098 (-0.4%) |
| GIF 800 x 600 | 1.50 → 1.50 (-0.0%) | 1.53 → 1.56 (+2.1%) | 0.04 → 0.02 | 3.845333 → 3.844104 (-0.0%) |
| Animated WebP 1080p | 5.54 → 5.57 (+0.7%) | 5.81 → 5.65 (-2.9%) | 0.06 → 0.08 | 4.493202 → 4.464523 (-0.6%) |
| APNG 1080p | 25.07 → 24.79 (-1.1%) | 25.98 → 27.46 (+5.7%) | 0.03 → 0.16 | 0.992691 → 1.003737 (+1.1%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 38.04 → 39.26 (+3.2%) | 45.32 → 47.11 (+3.9%) | 6.25 → 5.54 | 0.323958 → 0.312167 (-3.6%) |
| JPEG 24 MP progressive | 143.08 → 137.91 (-3.6%) | 158.05 → 152.27 (-3.7%) | 18.66 → 12.55 | 0.170389 → 0.175459 (+3.0%) |
| JPEG 48 MP baseline | 73.11 → 77.87 (+6.5%) | 130.15 → 103.50 (-20.5%) | 14.49 → 14.07 | 0.678542 → 0.636774 (-6.2%) |
| PNG 4 MP RGB | 5.21 → 5.46 (+4.7%) | 5.98 → 5.76 (-3.7%) | 0.84 → 0.57 | 0.790210 → 0.740569 (-6.3%) |
| PNG 12 MP RGBA | 37.28 → 39.66 (+6.4%) | 45.08 → 44.55 (-1.2%) | 5.52 → 4.69 | 0.328998 → 0.307185 (-6.6%) |
| WebP 4 MP lossless | 1.58 → 1.55 (-1.9%) | 1.97 → 2.07 (+5.4%) | 0.41 → 0.36 | 2.697453 → 2.769388 (+2.7%) |
| WebP 12 MP lossy | 77.03 → 84.51 (+9.7%) | 90.49 → 92.82 (+2.6%) | 14.17 → 11.57 | 0.160518 → 0.145148 (-9.6%) |
| HEIC 12 MP 8-bit | 72.45 → 76.14 (+5.1%) | 76.15 → 83.78 (+10.0%) | 12.96 → 10.06 | 0.170409 → 0.160762 (-5.7%) |
| HEIC 48 MP 10-bit | 308.90 → 318.71 (+3.2%) | 351.82 → 354.31 (+0.7%) | 61.15 → 33.06 | 0.161255 → 0.152218 (-5.6%) |
| AVIF 4 MP 8-bit | 103.66 → 94.86 (-8.5%) | 112.80 → 103.50 (-8.2%) | 15.64 → 5.44 | 0.039448 → 0.042316 (+7.3%) |
| AVIF 12 MP 10-bit | 203.83 → 191.09 (-6.2%) | 221.43 → 205.94 (-7.0%) | 25.79 → 12.94 | 0.059875 → 0.063083 (+5.4%) |
| JPEG XL 12 MP lossy | 21.66 → 19.43 (-10.3%) | 23.96 → 23.19 (-3.2%) | 5.07 → 1.56 | 0.584351 → 0.621489 (+6.4%) |
| JPEG XL 24 MP lossless | 25.18 → 25.97 (+3.1%) | 28.95 → 32.42 (+12.0%) | 3.84 → 2.98 | 0.975267 → 0.936619 (-4.0%) |
| BMP 12 MP | 5.46 → 5.52 (+1.1%) | 6.02 → 6.73 (+11.9%) | 1.30 → 0.46 | 2.335349 → 2.187437 (-6.3%) |
| BMP 48 MP | 26.17 → 24.69 (-5.7%) | 48.42 → 28.61 (-40.9%) | 7.51 → 1.50 | 1.993539 → 1.951576 (-2.1%) |
| JPEG 256 px | 17.02 → 16.68 (-2.0%) | 17.96 → 18.80 (+4.7%) | 1.75 → 0.61 | 0.002920 → 0.002950 (+1.1%) |
| PNG 256 px | 36.65 → 34.66 (-5.4%) | 42.61 → 36.19 (-15.1%) | 5.35 → 3.36 | 0.001369 → 0.001431 (+4.5%) |
| WebP 256 px | 82.58 → 82.37 (-0.3%) | 95.86 → 88.42 (-7.8%) | 7.69 → 3.11 | 0.000600 → 0.000598 (-0.5%) |
| HEIC 256 px | 85.01 → 76.57 (-9.9%) | 90.27 → 86.41 (-4.3%) | 21.54 → 5.81 | 0.000612 → 0.000645 (+5.5%) |
| AVIF 256 px | 111.16 → 92.67 (-16.6%) | 125.61 → 104.63 (-16.7%) | 19.64 → 8.93 | 0.000607 → 0.000713 (+17.5%) |
| JPEG XL 256 px | 25.86 → 22.69 (-12.2%) | 29.45 → 24.73 (-16.0%) | 4.74 → 1.91 | 0.001964 → 0.002181 (+11.1%) |
| GIF 256 px | 0.89 → 0.90 (+0.4%) | 1.26 → 1.11 (-12.2%) | 0.30 → 0.30 | 0.061502 → 0.059978 (-2.5%) |
| Animated WebP 256 px | 3.45 → 3.21 (-7.0%) | 4.04 → 3.49 (-13.7%) | 0.18 → 0.14 | 0.010717 → 0.011514 (+7.4%) |
| APNG 256 px | 5.65 → 5.33 (-5.7%) | 6.59 → 6.34 (-3.8%) | 0.75 → 0.65 | 0.006659 → 0.007011 (+5.3%) |
| BMP 256 px | 4.14 → 4.12 (-0.6%) | 5.31 → 4.52 (-14.9%) | 1.18 → 0.70 | 0.012734 → 0.012354 (-3.0%) |
| GIF 800 x 600 | 1.20 → 1.11 (-7.6%) | 1.47 → 1.30 (-11.4%) | 0.20 → 0.11 | 4.950485 → 5.232483 (+5.7%) |
| Animated WebP 1080p | 8.51 → 7.72 (-9.2%) | 17.58 → 8.54 (-51.4%) | 1.74 → 0.27 | 3.063519 → 3.226878 (+5.3%) |
| APNG 1080p | 24.39 → 18.62 (-23.7%) | 29.90 → 21.10 (-29.4%) | 5.61 → 2.38 | 1.085348 → 1.355796 (+24.9%) |

### macOS 26 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 48.05 → 46.41 (-3.4%) | 55.28 → 62.22 (+12.6%) | 6.49 → 7.02 | 0.254392 → 0.264482 (+4.0%) |
| JPEG 24 MP progressive | 148.63 → 141.13 (-5.0%) | 158.23 → 150.49 (-4.9%) | 5.18 → 11.08 | 0.161666 → 0.171131 (+5.9%) |
| JPEG 48 MP baseline | 58.07 → 64.69 (+11.4%) | 100.45 → 77.11 (-23.2%) | 3.69 → 2.98 | 0.829708 → 0.743676 (-10.4%) |
| PNG 4 MP RGB | 5.32 → 5.07 (-4.8%) | 6.67 → 5.58 (-16.3%) | 0.49 → 0.62 | 0.757687 → 0.800305 (+5.6%) |
| PNG 12 MP RGBA | 40.86 → 38.29 (-6.3%) | 55.21 → 47.31 (-14.3%) | 1.18 → 2.92 | 0.293912 → 0.315407 (+7.3%) |
| WebP 4 MP lossless | 0.69 → 0.90 (+30.5%) | 1.10 → 1.25 (+13.9%) | 0.49 → 0.41 | 8.141638 → 5.646029 (-30.7%) |
| WebP 12 MP lossy | 81.51 → 79.76 (-2.1%) | 92.35 → 90.67 (-1.8%) | 6.08 → 1.57 | 0.148011 → 0.150514 (+1.7%) |
| HEIC 12 MP 8-bit | 67.57 → 69.85 (+3.4%) | 76.67 → 83.23 (+8.6%) | 8.69 → 8.08 | 0.180292 → 0.174156 (-3.4%) |
| HEIC 48 MP 10-bit | 267.07 → 262.24 (-1.8%) | 301.15 → 288.98 (-4.0%) | 14.67 → 5.99 | 0.180290 → 0.183133 (+1.6%) |
| AVIF 4 MP 8-bit | 119.80 → 97.71 (-18.4%) | 141.73 → 118.32 (-16.5%) | 14.20 → 4.91 | 0.033892 → 0.041040 (+21.1%) |
| AVIF 12 MP 10-bit | 251.86 → 202.50 (-19.6%) | 289.58 → 230.45 (-20.4%) | 43.78 → 13.26 | 0.048989 → 0.059524 (+21.5%) |
| JPEG XL 12 MP lossy | 24.40 → 21.36 (-12.4%) | 33.25 → 31.17 (-6.2%) | 5.60 → 2.89 | 0.513190 → 0.571483 (+11.4%) |
| JPEG XL 24 MP lossless | 26.15 → 21.31 (-18.5%) | 37.89 → 23.68 (-37.5%) | 8.49 → 1.68 | 0.997647 → 1.133327 (+13.6%) |
| BMP 12 MP | 3.82 → 3.78 (-0.9%) | 5.06 → 4.14 (-18.1%) | 0.40 → 0.30 | 3.178513 → 3.192018 (+0.4%) |
| BMP 48 MP | 13.50 → 13.41 (-0.7%) | 17.15 → 14.74 (-14.0%) | 1.38 → 1.24 | 3.590789 → 3.610446 (+0.5%) |
| JPEG 256 px | 19.47 → 20.07 (+3.1%) | 21.60 → 23.32 (+8.0%) | 1.79 → 1.79 | 0.002545 → 0.002469 (-3.0%) |
| PNG 256 px | 37.85 → 39.18 (+3.5%) | 41.29 → 50.68 (+22.7%) | 4.12 → 1.90 | 0.001314 → 0.001257 (-4.3%) |
| WebP 256 px | 83.27 → 81.37 (-2.3%) | 97.48 → 108.88 (+11.7%) | 6.27 → 5.22 | 0.000594 → 0.000606 (+2.2%) |
| HEIC 256 px | 69.96 → 65.11 (-6.9%) | 78.88 → 78.19 (-0.9%) | 4.13 → 4.36 | 0.000705 → 0.000758 (+7.5%) |
| AVIF 256 px | 114.28 → 95.76 (-16.2%) | 118.54 → 111.39 (-6.0%) | 11.61 → 6.37 | 0.000580 → 0.000687 (+18.6%) |
| JPEG XL 256 px | 21.80 → 23.85 (+9.4%) | 25.11 → 30.72 (+22.3%) | 0.53 → 2.66 | 0.002256 → 0.002087 (-7.5%) |
| GIF 256 px | 0.92 → 0.88 (-3.7%) | 1.09 → 1.25 (+14.3%) | 0.07 → 0.31 | 0.053818 → 0.063587 (+18.2%) |
| Animated WebP 256 px | 2.29 → 2.34 (+2.2%) | 3.25 → 3.30 (+1.3%) | 0.66 → 0.43 | 0.017407 → 0.016308 (-6.3%) |
| APNG 256 px | 5.31 → 5.08 (-4.2%) | 6.67 → 10.55 (+58.1%) | 1.10 → 0.58 | 0.007201 → 0.007346 (+2.0%) |
| BMP 256 px | 4.77 → 4.24 (-11.1%) | 6.47 → 5.33 (-17.6%) | 1.58 → 1.34 | 0.011303 → 0.012547 (+11.0%) |
| GIF 800 x 600 | 1.24 → 1.07 (-13.6%) | 1.56 → 3.15 (+102.7%) | 0.32 → 0.29 | 4.890641 → 5.694901 (+16.4%) |
| Animated WebP 1080p | 4.78 → 4.69 (-1.7%) | 5.87 → 7.63 (+30.1%) | 0.68 → 0.70 | 5.339781 → 5.448026 (+2.0%) |
| APNG 1080p | 20.33 → 20.23 (-0.5%) | 22.72 → 27.53 (+21.2%) | 0.76 → 1.14 | 1.225802 → 1.233704 (+0.6%) |

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.5.7) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52506987987)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.5.6 and skipped the update from 1.5.7.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.5.7-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.7/ClassicPhotoViewer-1.5.7-Windows-ARM64-source.zip) | 1853619 | `2f9c40784a97f40ffd9c8660e842d5a32e5966e7418568ba9310ee64e1bb2ba1` |
| [ClassicPhotoViewer-1.5.7-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.7/ClassicPhotoViewer-1.5.7-Windows-x64-AMD64-source.zip) | 1854631 | `29d218eac5b434f714f417358475c87ae5509e687afd0502a52fff7db25b4c4a` |
| [ClassicPhotoViewer-1.5.7-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.7/ClassicPhotoViewer-1.5.7-macOS-Apple-silicon-arm64-source.zip) | 1703767 | `95da84888e28ad5890334c0f42b2f5862cfea37461e3dc28dd401b22d3cf75da` |
| [ClassicPhotoViewer-1.5.7-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.7/ClassicPhotoViewer-1.5.7-macOS-Apple-silicon-arm64.pkg) | 6077938 | `dc782ce395f3970aead2b60727dc615aa1f188e57b80924fef0e6acfa4a31d6e` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.7/ClassicPhotoViewerSetup-arm64.exe) | 13229568 | `cf9200f788d075cc068fdaf5d90733a1132275a5afaab0fd5d2782cfa76653fa` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.7/ClassicPhotoViewerSetup.exe) | 13912064 | `dd68b2a7cef476287f6459c6ec03e179cb82831f119d3a5df62ce73d18f40d41` |
