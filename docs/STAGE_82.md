# Stage 82 · Classic Photo Viewer UI 1.7.7

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.7.7) · [Roadmap](ROADMAP_AFTER_1.7.0.md) · [Source under test](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/64e83b5e4c155f5725f0935cdea987a7eecbf481dc9ec39616826b674fd6a155)

The tables compare 1.7.6 → 1.7.7. Lower latency and memory are better. Higher GPix/s and benchmark scores are better. The viewer, thumbnail providers and benchmark still use the project's own native C++ code. The CPV-2 default, CPV-3 option, benchmark inputs, timing scope and scoring are unchanged.

## Results at a glance

* Across 24 animated WebPs, macOS 15 spent **64.687 → 51.077 ms** per loop (−21.04%) preparing and advancing frames. All 11 files using the streamed path improved. Their geometric mean fell 42.20%. The remaining 13 were 2.82% slower on average. Playback order, delays and pixel checks matched. The 72 measured animation fingerprints also agreed across all four target systems.
* On 49 camera files, 256 px thumbnails took 1.51% less time on macOS 15 and 4.86% less on macOS 26. On Windows they took 1.22% longer on AMD64 and 1.38% longer on ARM64. Full-image time changed by −2.36% on macOS 26 and +0.50% to +0.82% on the other three hosts.
* With saved images disabled, the viewer could render 36 additional documents from layers. The unchanged originals kept the same display and thumbnail fingerprints as 1.7.6.
* Overall CPV-2 scores changed by +1.03% on Windows AMD64, −0.24% on Windows ARM64, +10.14% on macOS 15 and −0.73% on macOS 26. The independent Apple runs measured +2.64% and −13.27% respectively. The macOS 26 reference alone ranged from 41,279 to 67,916 points in the independent run. In 32 alternating trials per input on macOS 26, the three groups of latency controls changed by +0.96% for photos, −0.04% for thumbnails and +0.46% for animations. This variation limits conclusions about general throughput.

## Animated WebP

The viewer decodes independent ANMF rectangles ahead of their presentation time. A long compressed timeline can have up to three pending rectangles and at most 12 MiB of queued pixel buffers. The limit excludes decoder scratch, compressed input and the displayed canvas. Work stops at the shared worker limit, a large frame or the final loop. Composition and disposal still run in order. The new [native tests](../tests/stage82_tests.cpp) cover moving a player, finite loops, damaged future entropy and the serial path.

| Host | First frame, ms | Loop, ms | Faster loop medians |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 18.689 → 18.602 (-0.46%) | 105.493 → 80.208 (-23.97%) | 17/24 |
| Windows ARM64 | 13.323 → 13.584 (+1.96%) | 77.227 → 50.396 (-34.74%) | 15/24 |
| macOS 15 arm64 | 10.661 → 10.988 (+3.06%) | 64.687 → 51.077 (-21.04%) | 14/24 |
| macOS 26 arm64 | 8.619 → 8.593 (-0.30%) | 49.713 → 37.569 (-24.43%) | 17/24 |

Each row covers 24 animations and 1,267 frames in eight alternating pairs per input. These are geometric means of per-file medians. The loop time adds preparation and calls to advance the frame. It excludes display delays and verification. Workers can prepare future rectangles during readback. This measures caller wait time. Total CPU usage can differ. The single-playback control, retained surfaces, rolling playback and synthetic CPV-2 scores appear separately below.

### Playback by decoding path

The [route probe](../tools/stage82_webp_path.cpp) opened the exact 24 verified inputs outside the timing runs. It recorded whether the viewer kept the compressed source and the total size of the decoded frame rectangles. For these complete animations the streamed group has over 12 frames and over 32 MiB of rectangles. Every one of the 11 streamed loops improved on all four hosts. The other 13 decode their rectangles up front and do not use the new lookahead. See the [per-file medians, route and digest](stage82-webp.csv).

| Host | Streamed, ms | Predecoded, ms |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 262.001 → 143.484 (-45.24%) | 48.857 → 49.034 (+0.36%) |
| Windows ARM64 | 244.997 → 93.473 (-61.85%) | 29.074 → 29.880 (+2.77%) |
| macOS 15 arm64 | 178.034 → 102.899 (-42.20%) | 27.465 → 28.239 (+2.82%) |
| macOS 26 arm64 | 128.827 → 70.054 (-45.62%) | 22.211 → 22.174 (-0.16%) |

On macOS 15, 14 of 24 loop medians improved. Preparing the first frame across the full sample took 3.06% longer. The two 12-frame controls use small generated animations. With the rolling queue the WebP median rose 11.6% and p95 fell 18.3%. Retaining every surface lowered the median by 10.2% and raised p95 by 44.4%. These workloads and the real-file loop exercise different retention and readback patterns.

## RAW

DNG OpcodeList2 supports DeltaPerRow, DeltaPerColumn, ScalePerRow and ScalePerColumn. The decoder reads big-endian coefficients, accounts for the active area, component range and sampling pitch, and clamps each result in operation order before interpolation. Full images and reduced views use the same calibration. The generated 16-bit Bayer fixture compares four corrections against a separately constructed corrected sensor in scalar and ordinary modes. Invalid pitch, length and non-finite coefficients are checked.

The [sensor inventory](stage82-sensors.csv) covers 530 camera records. **522 records** (521 distinct inputs in 13 formats) matched the sensor reference and produced identical full-image and 256 px thumbnail fingerprints in 1.7.6 and 1.7.7. These include 103 DNGs. The 8 unavailable sources remain unverified. This inventory overlaps the timed and public sets.

Files were checked by length and SHA-256 against the [original inventory](stage80-sensors.csv). The native probe recorded SHA-256 of unpacked samples against the stored sensor reference. Separate display checks compared dimensions, thumbnail source and rolling pixel digests. These checks used offline captures and a 230-record [supplementary replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53115187088) with the [same two camera probes](../tools/stage82_sensors.py). They test consistency on available inputs. The new correction operations were tested on explicitly constructed sensor planes. Colour accuracy on every camera, every proprietary compression mode and full DNG opcode coverage remain open.

| Host | Full sensor image, ms | 256 px RAW thumbnail, ms | 256 px JPEG preview path, ms | Faster thumbnails |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 245.026 → 246.830 (+0.74%) | 19.242 → 19.477 (+1.22%) | 16.599 → 16.704 (+0.64%) | 20/49 |
| Windows ARM64 | 156.474 → 157.754 (+0.82%) | 16.509 → 16.737 (+1.38%) | 14.596 → 14.702 (+0.73%) | 18/49 |
| macOS 15 arm64 | 216.447 → 217.539 (+0.50%) | 14.549 → 14.328 (-1.51%) | 12.588 → 12.299 (-2.29%) | 24/49 |
| macOS 26 arm64 | 234.843 → 229.300 (-2.36%) | 15.017 → 14.287 (-4.86%) | 13.035 → 12.078 (-7.34%) | 23/49 |

The [camera tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136775) used [49 real originals](stage80-camera-inputs.jsonl) with pinned lengths and SHA-256 values. The [comparison driver](../tools/stage81_cameras.py) ran the binaries in opposite orders on each file. The table gives geometric means of per-file averages. All 196 pairs matched in source selection, requested byte count, thumbnail dimensions, full dimensions and pixel hashes. The same 49 image and poster hashes also matched across the four hosts. Independent scalar runs also matched the candidate on each host. See [file-level timings and hashes](stage82-camera-comparison.csv). The JPEG column covers 44 files. Three GPR and two DNG files use other paths.

## Layered artwork

Each [artwork comparison](stage82-artwork.csv) uses an original and an in-memory copy with the same saved resources disabled as in [the earlier replay](stage71-artwork.csv). The 525 cases cover 521 distinct original SHA-256 values. The [native probe](../tools/stage42_replay.cpp) recorded the route, dimensions and rolling pixel fingerprints for display and five independently requested thumbnail sizes (96, 128, 256, 512 and 1,024 px). The unmodified originals and altered copies were checked against their recorded SHA-256 values.

* With saved representations available, **523 of 525** opened with five thumbnails in both versions. The viewer used 32 reconstructed stacks, 247 saved composites and 244 previews. Every display and thumbnail fingerprint matched 1.7.6. The two remaining PSD cases have no usable visible raster stack. One declares a raw composite with insufficient bytes and the other ends immediately after the RLE compression code.
* On copies, **286 layer renders** succeeded, up from **250**. There were 23 additional Affinity Designer and 13 additional Sketch cases. Each produced all five thumbnail sizes. The repeat includes the 1,920 × 1,920 Affinity Photo regression with nested colour records. Every earlier successful result matched. The same eight surviving composites are counted separately. Of the 525 copies, 231 had no usable representation.
* A [second removal pass](stage82-stack.csv) also disabled the six surviving CLIP root surfaces and two SAI2 integrated canvases across the 14 CLIP and SAI2 cases. Seven CLIP and one SAI2 project could be reconstructed solely from layers. The other five CLIP files and one SAI2 file still need unsupported layer data or a saved representation.
* The [colour comparison](../tools/stage62_colours.cpp) averages a 32 × 32 grid over white. Among 254 pairs with a saved reference and an independently rendered stack, median absolute RGB difference was 0.052 of 255. Among the 36 newly available pairs it was 3.21, with a maximum of 31.74 on a Sketch document. Some older pairs differ by as much as 255. Preview scale, layout and rendering differences affect this metric. It cannot establish typography, colour management or pixel fidelity. Originals retain their saved fallback where available.

| Type | Cases | Layer renderings in 1.7.6 | Layer renderings in 1.7.7 | Saved composites in 1.7.7 | Unavailable in 1.7.7 |
| --- | ---: | ---: | ---: | ---: | ---: |
| AFDESIGN | 100 | 2 | 25 | 0 | 75 |
| AFPHOTO | 2 | 2 | 2 | 0 | 0 |
| CDR | 7 | 0 | 0 | 0 | 7 |
| CLIP | 12 | 3 | 3 | 6 | 3 |
| CPT | 11 | 9 | 9 | 0 | 2 |
| KRA | 59 | 57 | 57 | 0 | 2 |
| ORA | 29 | 28 | 28 | 0 | 1 |
| PROCREATE | 15 | 15 | 15 | 0 | 0 |
| PSB | 55 | 43 | 43 | 0 | 12 |
| PSD | 100 | 62 | 62 | 0 | 38 |
| PXD | 3 | 0 | 0 | 0 | 3 |
| PXM | 15 | 2 | 2 | 0 | 13 |
| SAI2 | 2 | 0 | 0 | 2 | 0 |
| SKETCH | 115 | 27 | 40 | 0 | 75 |

* Affinity supports selected local closed Bézier contours and fractional spread dimensions. It checks the layout of the handles and the number of effects. Unsupported strokes and active filters can still require a saved preview. CorelDRAW adds CMYK255 solid colours and direct painting of pixel-aligned opaque shapes.
* The Sketch reader accepts larger style indexes and releases the index before reading a page. It renders linear and radial colour stops, including repeated offsets, and single-run labels with built-in glyphs. Typeface matching, rich text, symbols and arbitrary paths remain limited.
* Photoshop and PSB apply supported exposure controls in linear light and preserve drop-shadow strength when fill opacity changes. CLIP groups use the supported layer blend operations. Krita supports erase coverage and lightness desaturation on supported legacy selections.
* Pixelmator can join separately compressed blocks even across scanlines. Procreate reads selected one-channel local masks in the same tile orientation as paint. SAI2 handles additional paint blend tags and empty paint records. Unknown layer types, complex masks, linked assets and proprietary effects still limit reconstruction. A format with no new successful file in the table has no measured coverage gain in this collection.

### Apple timing controls

The GIF columns use 24 real files and the separate three-frame queue control. The last two columns cover 40 real file provider inputs. First means the first 256 px request in a process. The next four requests share that process.

| Host | GIF first frame, ms | GIF loop, ms | GIF rolling median, ms | First 256 px, ms | Four more sizes, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 1.405 → 1.425 (+1.43%) | 4.355 → 4.406 (+1.16%) | 1.886 → 1.901 (+0.78%) | 8.308 → 8.152 (-1.88%) | 6.647 → 6.343 (-4.57%) |
| macOS 26 | 1.047 → 1.037 (-0.90%) | 3.906 → 3.884 (-0.57%) | 0.820 → 0.871 (+6.12%) | 7.495 → 7.387 (-1.44%) | 5.941 → 5.859 (-1.39%) |
## Performance

The [scores](stage82-scores.csv) average the two ABBA runs of each version. The [28 individual cases](stage82-performance.csv) include GPix/s, the mean of process medians and the mean of p95 timings. The scalar control checks dispatch separately. Benchmarks generate their inputs in memory before timing. Hosted runners have variable load. Small changes in either direction can reflect scheduling. The data describe these machines and do not guarantee equal changes on other CPUs.

| Host and CPU | Photo score | Thumbnail score | Animation score | Overall score | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) · AMD EPYC 9V74 80-Core Processor | 24453.5 → 24801.4 (+1.42%) | 43531.7 → 44065.8 (+1.23%) | 164291.7 → 160346.7 (-2.40%) | 31336.1 → 31658.7 (+1.03%) | 538.3 → 538.6 (+0.05%) |
| Windows ARM64 · Cobalt 100 | 28974.2 → 28886.7 (-0.30%) | 40580.3 → 39963.5 (-1.52%) | 198390.1 → 201657.8 (+1.65%) | 36322.4 → 36234.3 (-0.24%) | 545.5 → 544.5 (-0.19%) |
| macOS 15 arm64 · Apple M1 (Virtual) | 33102.5 → 36813.1 (+11.21%) | 49597.0 → 53555.3 (+7.98%) | 173687.4 → 187989.0 (+8.23%) | 40676.2 → 44800.6 (+10.14%) | 811.9 → 812.5 (+0.07%) |
| macOS 26 arm64 · Apple M1 (Virtual) | 47920.7 → 45787.9 (-4.45%) | 50065.7 → 58960.6 (+17.77%) | 223984.5 → 254544.2 (+13.64%) | 56135.3 → 55724.2 (-0.73%) | 903.9 → 903.9 (-0.00%) |

### Independent Apple repeat

Two [fresh Apple workers](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136784) rebuilt exactly the same two revisions. Each ran CPV-2 in ABBA then BAAB order. A denotes 1.7.6 and B denotes 1.7.7. These means of four scores per version are separate from the first measurements above. See [all 16 runs](stage82-apple-repeat.csv). Results from virtual machines include scheduling effects.

| System | Photo score | Thumbnail score | Animation score | Overall score |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | 31333 → 31326 (-0.02%) | 45219 → 48846 (+8.02%) | 147329 → 176024 (+19.48%) | 37907 → 38906 (+2.64%) |
| macOS 26 arm64 | 48918 → 41786 (-14.58%) | 55204 → 47422 (-14.10%) | 237185 → 223317 (-5.85%) | 57640 → 49992 (-13.27%) |

### CPV-2 timing controls

| Host | GIF 800 × 600, ms | GIF 256 px, ms | PNG 256 px, ms | HEIC 256 px, ms | AVIF 256 px, ms | JPEG XL 256 px, ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 1.643 → 1.756 (+6.91%) | 0.158 → 0.154 (-2.62%) | 41.456 → 41.740 (+0.69%) | 85.366 → 85.649 (+0.33%) | 150.468 → 151.220 (+0.50%) | 23.787 → 23.915 (+0.54%) |
| Windows ARM64 | 1.133 → 1.139 (+0.48%) | 0.210 → 0.220 (+4.86%) | 61.426 → 61.940 (+0.84%) | 96.615 → 95.873 (-0.77%) | 152.687 → 154.075 (+0.91%) | 20.423 → 20.673 (+1.23%) |
| macOS 15 arm64 | 1.266 → 1.353 (+6.85%) | 0.099 → 0.180 (+80.80%) | 38.063 → 43.327 (+13.83%) | 88.929 → 84.659 (-4.80%) | 112.288 → 107.248 (-4.49%) | 21.705 → 20.741 (-4.44%) |
| macOS 26 arm64 | 1.219 → 1.045 (-14.28%) | 0.272 → 0.192 (-29.33%) | 37.412 → 41.506 (+10.94%) | 64.821 → 64.199 (-0.96%) | 110.831 → 92.745 (-16.32%) | 20.903 → 18.663 (-10.72%) |

### Real animations

The [selector](../tools/stage77_motion.py) samples 24 GIF, 24 animated WebP and 24 APNG files across the retained test sets. The [native probe](../tools/stage77_motion.cpp) alternated reference and candidate, using eight pairs per input. It checked the decoded outputs and frame counts. Entries below are geometric means of per-file medians. The [individual results](stage82-real-motion.json) include all 72 file hashes and timings per host.

| Host and input | Frames | Thumbnail, ms | First frame, ms | Loop, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 GIF | 1233 | 0.427 → 0.422 (-1.09%) | 3.740 → 3.871 (+3.51%) | 8.656 → 9.186 (+6.12%) |
| Windows AMD64 WEBP | 1267 | 6.115 → 5.842 (-4.45%) | 18.689 → 18.602 (-0.46%) | 105.493 → 80.208 (-23.97%) |
| Windows AMD64 APNG | 1692 | 0.674 → 0.668 (-0.80%) | 40.306 → 40.483 (+0.44%) | 41.172 → 41.353 (+0.44%) |
| Windows AMD64 ALL | 4192 | 1.207 → 1.181 (-2.13%) | 14.123 → 14.285 (+1.15%) | 33.500 → 31.233 (-6.77%) |
| Windows ARM64 GIF | 1233 | 0.496 → 0.501 (+0.96%) | 2.918 → 2.967 (+1.68%) | 5.422 → 5.496 (+1.36%) |
| Windows ARM64 WEBP | 1267 | 5.022 → 5.031 (+0.18%) | 13.323 → 13.584 (+1.96%) | 77.227 → 50.396 (-34.74%) |
| Windows ARM64 APNG | 1692 | 0.878 → 0.858 (-2.35%) | 42.596 → 42.707 (+0.26%) | 43.440 → 43.562 (+0.28%) |
| Windows ARM64 ALL | 4192 | 1.298 → 1.293 (-0.42%) | 11.831 → 11.984 (+1.30%) | 26.300 → 22.937 (-12.79%) |
| macOS 15 GIF | 1233 | 0.251 → 0.254 (+1.01%) | 1.405 → 1.425 (+1.43%) | 4.355 → 4.406 (+1.16%) |
| macOS 15 WEBP | 1267 | 3.212 → 3.181 (-0.98%) | 10.661 → 10.988 (+3.06%) | 64.687 → 51.077 (-21.04%) |
| macOS 15 APNG | 1692 | 0.612 → 0.612 (+0.07%) | 37.908 → 37.849 (-0.16%) | 38.414 → 38.340 (-0.19%) |
| macOS 15 ALL | 4192 | 0.790 → 0.790 (+0.03%) | 8.282 → 8.401 (+1.44%) | 22.119 → 20.510 (-7.27%) |
| macOS 26 GIF | 1233 | 0.217 → 0.220 (+1.64%) | 1.047 → 1.037 (-0.90%) | 3.906 → 3.884 (-0.57%) |
| macOS 26 WEBP | 1267 | 2.390 → 2.358 (-1.35%) | 8.619 → 8.593 (-0.30%) | 49.713 → 37.569 (-24.43%) |
| macOS 26 APNG | 1692 | 0.614 → 0.605 (-1.52%) | 41.258 → 40.915 (-0.83%) | 41.802 → 41.495 (-0.73%) |
| macOS 26 ALL | 4192 | 0.683 → 0.680 (-0.42%) | 7.193 → 7.144 (-0.68%) | 20.098 → 18.227 (-9.31%) |

### Alternating in-memory controls

The [timing worker](../tools/stage70_interleave.cpp) ran 32 pairs per case. It checks the input and output outside the timer. Windows used three animated formats. Apple silicon also repeated ten thumbnail and three photo inputs. See [Windows pairs](stage82-interleave.json) and [Apple pairs](stage82-applepairs.json).

| Host and input | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| Windows AMD64 GIF | 1.253 → 1.239 (-1.18%) | 1.337 → 1.335 (-0.16%) | 18 |
| Windows AMD64 WebP | 6.552 → 6.549 (-0.04%) | 8.482 → 7.211 (-14.98%) | 22 |
| Windows AMD64 APNG | 15.916 → 15.964 (+0.30%) | 49.278 → 39.079 (-20.70%) | 17 |
| Windows ARM64 GIF | 1.610 → 1.615 (+0.33%) | 1.671 → 1.672 (+0.05%) | 14 |
| Windows ARM64 WebP | 5.799 → 5.726 (-1.26%) | 7.350 → 7.384 (+0.45%) | 16 |
| Windows ARM64 APNG | 22.810 → 22.779 (-0.14%) | 28.276 → 23.517 (-16.83%) | 18 |

| Host and task | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| macOS 15 GIF animation | 1.077 → 1.126 (+4.51%) | 2.216 → 2.884 (+30.19%) | 12 |
| macOS 15 Animated WebP animation | 7.825 → 7.282 (-6.94%) | 11.179 → 11.664 (+4.34%) | 18 |
| macOS 15 APNG animation | 18.404 → 18.788 (+2.08%) | 30.089 → 23.518 (-21.84%) | 18 |
| macOS 15 JPEG XL thumbnail | 15.744 → 15.575 (-1.07%) | 20.866 → 18.514 (-11.27%) | 21 |
| macOS 15 all animation cases | 5.373 → 5.360 (-0.24%) | — | — |
| macOS 15 all photo cases | 42.472 → 42.493 (+0.05%) | — | — |
| macOS 15 all thumbnail cases | 10.187 → 10.123 (-0.62%) | — | — |
| macOS 26 GIF animation | 0.807 → 0.827 (+2.45%) | 1.614 → 1.664 (+3.07%) | 14 |
| macOS 26 Animated WebP animation | 4.083 → 4.048 (-0.85%) | 5.296 → 5.325 (+0.54%) | 16 |
| macOS 26 APNG animation | 20.006 → 19.969 (-0.19%) | 22.944 → 22.012 (-4.06%) | 15 |
| macOS 26 JPEG XL thumbnail | 14.302 → 14.144 (-1.10%) | 15.540 → 15.325 (-1.38%) | 23 |
| macOS 26 all animation cases | 4.039 → 4.058 (+0.46%) | — | — |
| macOS 26 all photo cases | 42.360 → 42.769 (+0.96%) | — | — |
| macOS 26 all thumbnail cases | 8.900 → 8.897 (-0.04%) | — | — |

### Isolated first request

The [fresh-process test](../tools/stage78_first.py) made one 256 px request in each new [native worker](../tools/stage78_first.cpp). Timing begins inside the process before opening the file. It excludes executable launch, Finder scheduling and display. Each version ran eight times per file in balanced order. The result includes file access and decoding, with no previous thumbnails in the process. The operating system may have cached file bytes. The two versions agreed on the dimensions, alpha and pixel digest of every pair. The [same test](../tools/stage78_first.py) compared eight cached sizes with fresh stream decodes byte for byte. See the [per-file measurements](stage82-first.json).

The figures use the geometric mean of per-file medians. The 95th percentile pools all observations in each row. This set contains HEIC, JPEG XL, animated WebP and APNG.

| System and input | Files | First request, ms | p95, ms | Faster file medians |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 HEIC | 8 | 56.392 → 56.330 (-0.11%) | 950.331 → 886.761 (-6.69%) | 3 |
| macOS 15 JXL | 8 | 169.064 → 168.386 (-0.40%) | 517.466 → 495.979 (-4.15%) | 3 |
| macOS 15 WEBP | 12 | 2.297 → 2.271 (-1.13%) | 4.789 → 8.200 (+71.21%) | 7 |
| macOS 15 APNG | 12 | 0.749 → 0.754 (+0.74%) | 0.906 → 0.924 (+2.01%) | 6 |
| macOS 15 ALL | 40 | 7.354 → 7.338 (-0.22%) | 531.031 → 524.134 (-1.30%) | 19 |
| macOS 26 HEIC | 8 | 57.214 → 58.735 (+2.66%) | 949.253 → 955.129 (+0.62%) | 3 |
| macOS 26 JXL | 8 | 161.764 → 167.666 (+3.65%) | 491.967 → 537.262 (+9.21%) | 1 |
| macOS 26 WEBP | 12 | 1.970 → 1.997 (+1.34%) | 4.259 → 4.290 (+0.72%) | 4 |
| macOS 26 APNG | 12 | 0.750 → 0.744 (-0.75%) | 0.953 → 1.284 (+34.75%) | 6 |
| macOS 26 ALL | 40 | 6.984 → 7.084 (+1.42%) | 504.287 → 541.173 (+7.31%) | 14 |

## Apple file provider and viewer on original files

The [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136760) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136805) jobs launched a fresh native helper for each input, build and trial in balanced order. The [probe](../tools/stage76_mac.cpp) calls the same file provider as the Quick Look extension. It times 256 px, an immediate repeat, then 96, 128, 512 and 1,024 px. File reads are included. The operating system file cache was not flushed. Finder, extension start-up and physical scanout are outside these numbers. Each animation then goes through the viewer with native row packing. Timing includes preparing and advancing one entire loop, excluding scheduled sleeps and verification. All six thumbnails and every displayed frame and delay contribute to the digest.

The [input selector](../tools/stage76_mac.py) checks lengths and SHA-256 on the 40 public inputs. The table uses geometric means of four-trial per-file medians in ms. The p95 column pools all first requests in the row. Peak resident memory in MiB covers the entire process for that file. [Per-file results](stage82-provider.json) include all timed sizes.

| Host | Public files | First 256 px, ms | First p95, ms | Repeat, ms | First frame, ms | Loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 8 HEIC | 58.276 → 58.228 (-0.1%) | 1211.019 → 1557.539 (+28.6%) | 24.237 → 23.619 (-2.5%) | — | — | 121.4 → 123.1 (+1.4%) |
| macOS 15 | 8 JPEG XL | 166.142 → 163.769 (-1.4%) | 494.037 → 600.280 (+21.5%) | 0.243 → 0.239 (-2.0%) | — | — | 73.8 → 73.4 (-0.6%) |
| macOS 15 | 12 WebP | 2.783 → 2.677 (-3.8%) | 8.180 → 5.946 (-27.3%) | 0.094 → 0.087 (-8.0%) | 8.284 → 8.385 (+1.2%) | 58.107 → 46.262 (-20.4%) | 25.0 → 25.6 (+2.1%) |
| macOS 15 | 12 APNG | 0.919 → 0.905 (-1.4%) | 1.780 → 1.787 (+0.4%) | 0.044 → 0.041 (-7.0%) | 43.568 → 44.121 (+1.3%) | 44.413 → 44.869 (+1.0%) | 20.6 → 20.5 (-0.4%) |
| macOS 26 | 8 HEIC | 61.759 → 59.586 (-3.5%) | 1231.369 → 1080.854 (-12.2%) | 24.426 → 23.944 (-2.0%) | — | — | 102.5 → 102.5 (-0.0%) |
| macOS 26 | 8 JPEG XL | 167.739 → 171.840 (+2.4%) | 511.998 → 513.934 (+0.4%) | 0.259 → 0.267 (+2.9%) | — | — | 70.7 → 70.6 (-0.1%) |
| macOS 26 | 12 WebP | 2.068 → 2.056 (-0.6%) | 4.815 → 4.257 (-11.6%) | 0.073 → 0.071 (-1.9%) | 6.372 → 6.741 (+5.8%) | 44.180 → 35.293 (-20.1%) | 21.3 → 23.0 (+8.0%) |
| macOS 26 | 12 APNG | 0.839 → 0.810 (-3.4%) | 1.610 → 1.172 (-27.2%) | 0.043 → 0.041 (-6.0%) | 40.417 → 40.925 (+1.3%) | 40.959 → 41.466 (+1.2%) | 21.5 → 21.5 (+0.2%) |

### Fixed inputs in the same file provider

The four CPV-2 inputs were generated in a separate process and used as files in the same test. A new helper was launched for each trial. Values are medians.

| Host | Input | First 256 px, ms | Immediate repeat, ms | Whole loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | HEIC | 87.991 → 86.088 (-2.2%) | 0.092 → 0.102 (+12.0%) | — | 93.7 → 103.4 (+10.4%) |
| macOS 15 | JPEG XL | 26.216 → 26.778 (+2.1%) | 0.155 → 0.146 (-5.9%) | — | 55.4 → 60.8 (+9.8%) |
| macOS 15 | WebP | 3.907 → 4.141 (+6.0%) | 2.058 → 1.711 (-16.9%) | 4.208 → 4.444 (+5.6%) | 57.5 → 57.4 (-0.1%) |
| macOS 15 | APNG | 4.918 → 5.048 (+2.6%) | 0.126 → 0.131 (+3.8%) | 21.606 → 20.059 (-7.2%) | 40.6 → 40.6 (+0.1%) |
| macOS 26 | HEIC | 89.708 → 103.975 (+15.9%) | 0.116 → 0.118 (+1.0%) | — | 57.1 → 57.1 (+0.0%) |
| macOS 26 | JPEG XL | 24.339 → 26.293 (+8.0%) | 0.155 → 0.199 (+28.0%) | — | 29.6 → 29.6 (-0.1%) |
| macOS 26 | WebP | 4.755 → 4.871 (+2.4%) | 1.795 → 1.788 (-0.3%) | 4.532 → 4.893 (+8.0%) | 58.4 → 58.3 (-0.1%) |
| macOS 26 | APNG | 5.376 → 5.947 (+10.6%) | 0.109 → 0.118 (+7.7%) | 19.840 → 20.905 (+5.4%) | 40.9 → 40.9 (+0.1%) |

### Multiple sizes from one original

| Host and format | Files | First 256 px, ms | First p95, ms | Repeat, ms | Four other sizes, ms | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 JXL | 8 | 166.142 → 163.769 (-1.43%) | 494.037 → 600.280 (+21.51%) | 0.243 → 0.239 (-1.99%) | 205.733 → 209.599 (+1.88%) | 73.835 → 73.396 (-0.59%) |
| macOS 15 HEIC | 8 | 58.276 → 58.228 (-0.08%) | 1211.019 → 1557.539 (+28.61%) | 24.237 → 23.619 (-2.55%) | 913.954 → 903.908 (-1.10%) | 121.397 → 123.146 (+1.44%) |
| macOS 15 APNG | 12 | 0.919 → 0.905 (-1.44%) | 1.780 → 1.787 (+0.41%) | 0.044 → 0.041 (-7.02%) | 0.215 → 0.186 (-13.48%) | 20.557 → 20.473 (-0.41%) |
| macOS 15 WEBP | 12 | 2.783 → 2.677 (-3.79%) | 8.180 → 5.946 (-27.31%) | 0.094 → 0.087 (-7.98%) | 0.783 → 0.771 (-1.62%) | 25.050 → 25.573 (+2.09%) |
| macOS 26 JXL | 8 | 167.739 → 171.840 (+2.44%) | 511.998 → 513.934 (+0.38%) | 0.259 → 0.267 (+2.87%) | 205.960 → 206.403 (+0.22%) | 70.699 → 70.650 (-0.07%) |
| macOS 26 HEIC | 8 | 61.759 → 59.586 (-3.52%) | 1231.369 → 1080.854 (-12.22%) | 24.426 → 23.944 (-1.97%) | 962.975 → 940.521 (-2.33%) | 102.548 → 102.536 (-0.01%) |
| macOS 26 APNG | 12 | 0.839 → 0.810 (-3.43%) | 1.610 → 1.172 (-27.17%) | 0.043 → 0.041 (-6.02%) | 0.179 → 0.172 (-3.98%) | 21.483 → 21.518 (+0.16%) |
| macOS 26 WEBP | 12 | 2.068 → 2.056 (-0.57%) | 4.815 → 4.257 (-11.57%) | 0.073 → 0.071 (-1.92%) | 0.622 → 0.627 (+0.84%) | 21.334 → 23.046 (+8.03%) |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.7.6 and B is 1.7.7. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage82-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136760)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 13.704 → 12.549 (-8.4%) | 13.466 → 12.755 (-5.3%) | 20.685 → 17.562 (-15.1%) | 6 |
| PNG | 34.350 → 34.115 (-0.7%) | 31.984 → 32.484 (+1.6%) | 50.163 → 45.132 (-10.0%) | 4 |
| WebP | 87.784 → 83.055 (-5.4%) | 81.393 → 84.728 (+4.1%) | 116.884 → 131.733 (+12.7%) | 2 |
| HEIC | 71.083 → 71.448 (+0.5%) | 77.994 → 68.624 (-12.0%) | 117.229 → 131.149 (+11.9%) | 5 |
| AVIF | 101.480 → 92.134 (-9.2%) | 86.657 → 87.898 (+1.4%) | 143.781 → 130.791 (-9.0%) | 3 |
| JPEG XL | 20.712 → 24.185 (+16.8%) | 19.881 → 23.050 (+15.9%) | 35.749 → 37.819 (+5.8%) | 4 |
| GIF | 0.198 → 0.371 (+87.3%) | 0.102 → 0.113 (+10.9%) | 0.305 → 0.179 (-41.1%) | 4 |
| Animated WebP | 2.289 → 2.534 (+10.7%) | 1.999 → 2.159 (+8.0%) | 3.638 → 3.486 (-4.2%) | 5 |
| APNG | 4.875 → 5.317 (+9.1%) | 4.804 → 4.904 (+2.1%) | 9.886 → 7.718 (-21.9%) | 5 |
| BMP | 4.271 → 4.219 (-1.2%) | 3.335 → 3.953 (+18.5%) | 6.137 → 5.594 (-8.8%) | 3 |
| **Geometric mean** | 11.927 → 12.814 (+7.4%) | 10.443 → 10.877 (+4.1%) | 18.586 → 16.836 (-9.4%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136805)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 13.539 → 13.679 (+1.0%) | 13.584 → 13.574 (-0.1%) | 18.391 → 16.095 (-12.5%) | 4 |
| PNG | 33.585 → 34.178 (+1.8%) | 32.421 → 33.063 (+2.0%) | 40.260 → 38.530 (-4.3%) | 3 |
| WebP | 76.092 → 74.926 (-1.5%) | 67.341 → 70.195 (+4.2%) | 77.419 → 88.968 (+14.9%) | 3 |
| HEIC | 65.531 → 63.133 (-3.7%) | 51.932 → 55.025 (+6.0%) | 60.827 → 66.490 (+9.3%) | 2 |
| AVIF | 85.476 → 85.244 (-0.3%) | 78.430 → 83.412 (+6.4%) | 88.911 → 112.423 (+26.4%) | 3 |
| JPEG XL | 17.259 → 18.769 (+8.8%) | 17.477 → 17.485 (+0.1%) | 25.376 → 25.530 (+0.6%) | 4 |
| GIF | 0.169 → 0.163 (-3.3%) | 0.105 → 0.107 (+2.1%) | 0.132 → 0.142 (+7.7%) | 5 |
| Animated WebP | 1.696 → 1.412 (-16.7%) | 1.552 → 1.351 (-12.9%) | 2.033 → 2.541 (+25.0%) | 4 |
| APNG | 4.311 → 4.405 (+2.2%) | 4.191 → 4.202 (+0.3%) | 4.940 → 5.100 (+3.2%) | 5 |
| BMP | 4.020 → 3.574 (-11.1%) | 4.355 → 3.258 (-25.2%) | 6.971 → 5.187 (-25.6%) | 7 |
| **Geometric mean** | 10.518 → 10.252 (-2.5%) | 9.544 → 9.331 (-2.2%) | 12.195 → 12.599 (+3.3%) | |

## Retained images on Apple silicon

The [surface probe](../tools/stage58_surface.cpp) opens three stills and three generated animations. For animations it keeps all 12 published pictures alive until the player has been released, then checks them. Each version ran in eight processes, alternating ABBA BAAB twice. Every process ran one warm-up and five timed iterations per input. The [individual results](stage82-held.json) separate decoding, advancing and creating Core Graphics images. Totals exclude verification and display delays. Component medians need not add up to the median total.

| System | Input | Decode, ms | Advance and publish, ms | Total median, ms | Total p95, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | JPEG | 30.501 → 37.772 (+23.84%) | — | 30.501 → 37.772 (+23.84%) | 45.890 → 62.281 (+35.72%) |
| macOS 15 | PNG | 39.901 → 37.050 (-7.15%) | — | 39.901 → 37.050 (-7.15%) | 55.150 → 57.551 (+4.35%) |
| macOS 15 | WebP | 83.783 → 80.325 (-4.13%) | — | 83.783 → 80.325 (-4.13%) | 111.984 → 106.651 (-4.76%) |
| macOS 15 | GIF | 1.916 → 1.723 (-10.08%) | 0.025 → 0.023 (-7.94%) | 1.943 → 1.743 (-10.29%) | 3.473 → 2.670 (-23.11%) |
| macOS 15 | Animated WebP | 3.795 → 3.711 (-2.21%) | 11.313 → 9.440 (-16.56%) | 14.819 → 13.314 (-10.15%) | 21.710 → 31.347 (+44.39%) |
| macOS 15 | APNG | 17.827 → 19.260 (+8.04%) | 8.817 → 8.956 (+1.58%) | 27.021 → 27.912 (+3.29%) | 55.783 → 36.928 (-33.80%) |
| macOS 26 | JPEG | 21.735 → 24.764 (+13.94%) | — | 21.735 → 24.764 (+13.94%) | 43.896 → 37.331 (-14.96%) |
| macOS 26 | PNG | 34.880 → 34.589 (-0.83%) | — | 34.880 → 34.589 (-0.83%) | 41.114 → 42.225 (+2.70%) |
| macOS 26 | WebP | 71.275 → 67.884 (-4.76%) | — | 71.275 → 67.884 (-4.76%) | 81.598 → 85.259 (+4.49%) |
| macOS 26 | GIF | 0.757 → 0.778 (+2.70%) | 0.030 → 0.033 (+10.93%) | 0.783 → 0.812 (+3.70%) | 1.225 → 1.408 (+14.99%) |
| macOS 26 | Animated WebP | 2.811 → 2.860 (+1.75%) | 4.033 → 4.193 (+3.96%) | 6.904 → 7.283 (+5.48%) | 9.933 → 10.384 (+4.54%) |
| macOS 26 | APNG | 16.382 → 17.708 (+8.09%) | 3.705 → 3.999 (+7.94%) | 20.684 → 21.409 (+3.51%) | 36.069 → 30.167 (-16.36%) |

### Sequential decoder control

The [single-playback test](../tools/stage55_motion.cpp) measured preparation plus frame advancement without the presentation queue. The median covers 36 repeats per version on each Apple host. The two versions agreed on the pixel digest. This control shows the difference between decoding one stream in a tight loop and preparing three frames ahead.

| Host | GIF, ms | WebP, ms | APNG, ms |
| --- | ---: | ---: | ---: |
| macOS 15 | 1.897 → 1.508 (-20.53%) | 4.265 → 3.686 (-13.57%) | 16.360 → 15.695 (-4.06%) |
| macOS 26 | 0.628 → 0.685 (+9.04%) | 2.669 → 2.489 (-6.75%) | 13.356 → 13.626 (+2.02%) |

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage82-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136760) | GIF | 1.886 → 1.901 (+0.8%) | 2.462 → 3.252 (+32.1%) | 0.044 → 0.038 (-15.2%) | 2 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136760) | WebP | 8.633 → 9.639 (+11.6%) | 14.313 → 11.692 (-18.3%) | 5.132 → 5.413 (+5.5%) | 3 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136760) | APNG | 24.861 → 25.753 (+3.6%) | 33.966 → 33.327 (-1.9%) | 5.124 → 5.423 (+5.8%) | 5 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136805) | GIF | 0.820 → 0.871 (+6.1%) | 1.085 → 1.596 (+47.0%) | 0.036 → 0.047 (+31.0%) | 3 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136805) | WebP | 5.710 → 6.440 (+12.8%) | 9.588 → 9.586 (-0.0%) | 2.973 → 3.606 (+21.3%) | 3 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136805) | APNG | 19.761 → 21.701 (+9.8%) | 32.616 → 27.357 (-16.1%) | 3.036 → 3.380 (+11.3%) | 4 |

## Viewer launch and focused timing

The [launch test](../tools/stage25_startup.py) opens the same generated 1920 × 1080 BMP in a fresh viewer process each time. Each job records the first launch of 1.7.6 and 1.7.7, then alternates them in five blocks of old, new, new, old. Windows measures the time to the window title containing the file name. The macOS measurement includes the full application self-test and exit. These are different operations. Compare versions only within a row. The first invocation can benefit from filesystem caching and is a single observation. [All launches](stage82-startup.json) are in milliseconds.

| Host | First, ms | Subsequent median, ms | Subsequent maximum, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 65.67 → 63.49 (-3.32%) | 61.79 → 58.80 (-4.85%) | 66.42 → 67.59 (+1.77%) |
| Windows ARM64 | 61.60 → 56.70 (-7.96%) | 51.98 → 51.80 (-0.35%) | 57.87 → 58.35 (+0.82%) |
| macOS 15 arm64 | 614.51 → 291.39 (-52.58%) | 182.18 → 165.78 (-9.00%) | 232.35 → 221.94 (-4.48%) |
| macOS 26 arm64 | 701.54 → 348.36 (-50.34%) | 387.14 → 370.15 (-4.39%) | 610.13 → 626.09 (+2.62%) |

The [focused decoder test](../tests/stage33_focus.cpp) ran twice per build. Each entry is the mean of the two process medians in milliseconds. Each workload produced one fingerprint across versions and architectures. [Inputs and fingerprints](stage82-repeat.json) accompany the table.

| Host | PNG thumbnail | HEIC thumbnail | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 41.312 → 41.373 (+0.15%) | 86.410 → 86.246 (-0.19%) | 1.804 → 1.790 (-0.81%) | 7.933 → 7.994 (+0.77%) | 21.200 → 21.155 (-0.21%) |
| Windows ARM64 | 61.845 → 61.472 (-0.60%) | 97.088 → 96.415 (-0.69%) | 1.547 → 1.526 (-1.36%) | 5.475 → 5.787 (+5.70%) | 22.752 → 22.822 (+0.31%) |
| macOS 15 arm64 | 33.614 → 33.410 (-0.61%) | 71.945 → 73.105 (+1.61%) | 1.471 → 1.309 (-10.98%) | 7.038 → 6.976 (-0.89%) | 18.450 → 21.413 (+16.06%) |
| macOS 26 arm64 | 33.627 → 30.692 (-8.73%) | 52.751 → 52.008 (-1.41%) | 0.752 → 0.784 (+4.21%) | 3.432 → 4.949 (+44.21%) | 16.260 → 18.337 (+12.77%) |

## Release checks

Release binaries were built from [the candidate](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/64e83b5e4c155f5725f0935cdea987a7eecbf481dc9ec39616826b674fd6a155).

* The [Clang jobs on Linux x64 and ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136787) each ran 14 suites with AddressSanitizer and UndefinedBehaviorSanitizer. All 28 completed. Leak detection was disabled.
* [Windows AMD64 and ARM64, Linux x64 and ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136747), [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136760) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136805) ran 1,378 CTest invocations without failures or skips. Counts by host are Windows x64 (AMD64) 233, Windows ARM64 233, macOS 15 arm64 229, Linux x64 227, Linux ARM64 227, macOS 26 arm64 229. Linux validates the shared code. It has no release package.
* [The four animation shards](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136778), [the two full Windows checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136755) and the two Apple jobs each covered 681 GIF, 651 animated WebP and 532 APNG files. Each system checked 1,864 loops with 112,439 frames plus five thumbnail sizes, as well as the previous raster and regional checks. These sets overlap. Counts refer to separate tests.
* [Vector and animation checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136751) matched 1,443 recorded results and 111 SVGA controls.
* [The 2,736-file public regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136781) reproduced 2,382 recorded outcomes in the first pass. [The replay ledger](stage82-public-rechecks.csv) records the 354 remaining inputs, lengths, SHA-256 identifiers and mirror results. Rechecks brought the total to 2,651. The 85 missing originals were unavailable from the source and verified mirrors. They remain untested in this run. Reproduced outcomes include expected refusals.
* [Windows source kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53113136854) and the Apple jobs also compiled independently exported sources. [Installer lifecycle tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53116351433) covered installation of 1.7.6, upgrade to 1.7.7 and removal on four hosts. The Windows checks include Explorer registration. The Apple package includes the viewer and Quick Look extension. The public release contains three installers and three architecture-specific source kits only.

Windows packages are unsigned. The macOS application and Quick Look extension are ad hoc signed. The installer has no Developer ID signature or Apple notarization. The Windows ARM64 host does not measure a physical Snapdragon laptop. Apple measurements use virtual Apple silicon hosts. Manual interaction on individual devices remains outside these automated checks.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.7.7) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53117331496)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.7.6 and skipped the update from 1.7.7.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.7.7-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.7/ClassicPhotoViewer-1.7.7-Windows-ARM64-source.zip) | 1980790 | `e44402be9ed95760a44c93b2bdee7ad499c27c8f74a77f1bcc61e8bbf64596a6` |
| [ClassicPhotoViewer-1.7.7-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.7/ClassicPhotoViewer-1.7.7-Windows-x64-AMD64-source.zip) | 1981457 | `5a2663d77d1a6cf43f3ecc0de28545bdb9f0cae68edce7ce1614eacfe6414968` |
| [ClassicPhotoViewer-1.7.7-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.7/ClassicPhotoViewer-1.7.7-macOS-Apple-silicon-arm64-source.zip) | 1836312 | `6b7fedced4a1116ee5f3bc0bb46ec8496263a7e2dce80b59c1177cc80135a06f` |
| [ClassicPhotoViewer-1.7.7-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.7/ClassicPhotoViewer-1.7.7-macOS-Apple-silicon-arm64.pkg) | 6337419 | `106aba79c9ace5a14a346b40f1337a7d31983e2cf0fae81d9e3abf858152bd9e` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.7/ClassicPhotoViewerSetup-arm64.exe) | 13881856 | `e14c03aef90c1d52793cfa78c616c49fb9b18b5fe2265c36b412644d7c489e8a` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.7/ClassicPhotoViewerSetup.exe) | 14616576 | `911b03ec0064c6e181dd9a1418297f7f7850a4ee03fcfd3ca0b6610e716c56a0` |
