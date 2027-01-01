# Stage 81 · Classic Photo Viewer UI 1.7.6

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.7.6) · [Roadmap](ROADMAP_AFTER_1.7.0.md) · [Source under test](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/946f07694a2af6b20e419163da4d57a2585c024ddb4320217daedd0c33d5ce8c)

The tables compare 1.7.5 → 1.7.6. Lower latency and memory are better. Higher GPix/s and benchmark scores are better. The viewer, thumbnail providers and benchmark still use the project's own native C++ code. The CPV-2 default, CPV-3 option, benchmark inputs, timing scope and scoring are unchanged.

## What changed in everyday use

The 256 px RAW thumbnail time fell on all four systems. The largest change was on Windows ARM64 (−17.79%). On macOS 15 the geometric mean fell from 12.707 to 11.128 ms and 41 of 49 files were faster. The full RAW image took 0.23–1.53% longer across these runs. The display and thumbnail hashes agreed across all four hosts on every camera file.

On macOS 15, preparing three frames ahead cut median times by 7.3% for GIF, 14.9% for WebP and 15.0% for APNG. The independent sequential test took 6.9%, 8.8% and 2.0% longer, respectively. Over 72 real animations the geometric mean loop time barely moved (22.744 to 22.712 ms). GIF improved by 2.60%, WebP took 2.42% longer and APNG improved by 0.19%. The first 256 px poster for those animations took 0.89% longer. Individual files and other animation workloads can still regress.

On macOS 26 the real loop time fell 1.07%. On Windows x64 it fell 1.58% and on Windows ARM64 it fell 0.20%. The 32-pair synthetic controls on macOS 15 took 4.25% longer across the three animations. Repeating GIF in that control took 11.86% longer. These figures should be taken into account alongside the improvements with three frames queued.

The macOS 15 CPV-2 animation score rose 51.06% on the first virtual M1 and 9.91% on the second. On macOS 26 it fell 6.73% on the first worker and rose 27.95% on the second. This spread makes either synthetic result a poor estimate for an arbitrary user file. The jobs measure decoder and presentation costs on hosted CPUs. They do not measure a physical panel, battery use or a retail Snapdragon computer.

### Apple timing summary

The GIF columns use the 24 real files and the separate three-frame queue control. The last two columns cover the 40 real file provider inputs. First means the first 256 px request in a process. The next four requests share that process.

| Host | GIF first frame, ms | GIF loop, ms | GIF rolling median, ms | First 256 px, ms | Four more sizes, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 1.749 → 1.703 (-2.62%) | 4.717 → 4.595 (-2.60%) | 1.514 → 1.403 (-7.29%) | 7.423 → 7.261 (-2.17%) | 6.098 → 5.972 (-2.08%) |
| macOS 26 | 1.668 → 1.568 (-5.95%) | 5.180 → 5.070 (-2.11%) | 1.238 → 1.086 (-12.24%) | 8.332 → 8.184 (-1.78%) | 6.724 → 6.812 (+1.30%) |

## RAW thumbnails and animation

| Host | Full sensor image, ms | 256 px RAW thumbnail, ms | 256 px JPEG preview path, ms | Faster thumbnails |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 244.364 → 248.112 (+1.53%) | 20.790 → 19.404 (-6.66%) | 18.120 → 16.746 (-7.58%) | 37/49 |
| Windows ARM64 | 170.984 → 171.382 (+0.23%) | 20.218 → 16.621 (-17.79%) | 18.229 → 14.652 (-19.62%) | 45/49 |
| macOS 15 arm64 | 161.220 → 162.189 (+0.60%) | 12.707 → 11.128 (-12.43%) | 10.924 → 9.518 (-12.87%) | 41/49 |
| macOS 26 arm64 | 231.781 → 234.384 (+1.12%) | 17.598 → 14.893 (-15.37%) | 15.452 → 12.614 (-18.37%) | 38/49 |

The [camera tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256273) used [49 real originals](stage80-camera-inputs.jsonl) with pinned lengths and SHA-256 values. The [comparison driver](../tools/stage81_cameras.py) ran the binaries in opposite orders on each file. The table gives geometric means of per-file averages. All 196 pairs matched in source selection, requested byte count, thumbnail dimensions, full dimensions and pixel hashes. The same 49 image and poster hashes also matched across the four hosts. Independent scalar runs also matched the candidate on each host. See [file-level timings and hashes](stage81-camera-comparison.csv). The JPEG column covers 44 files. Three GPR and two DNG files use other paths.

* Apple silicon reads short entropy codes in one window on reduced JPEG previews. At one sample per block it still consumes the AC codes and checks run lengths, then stores the DC result without constructing a full block. Half and quarter reductions preserve the order of the nonzero terms of the averaged IDCT. The omitted terms have zero basis weights.
* On Apple silicon the GIF decoder can expand longer pairs of complete dictionary entries with NEON. The WebP decoder schedules larger independent rectangles earlier while keeping the poster first and committing to the original timeline slots. It rechecks an incomplete prefix on failure. The shared row cache avoids a second comparison on unchanged regions. Frame delays, disposal and alpha semantics remain unchanged.

## Graphics and motion

* [SVG and SVGZ](../src/svg.cpp) now handle multiple stylesheets, attribute selectors on the current element, font width keywords, small capitals and local motion paths with timed key points. CSS colour functions and blur operate in order. Quoted local mask references and linear RGB mask luminance work alongside the existing alpha masks. Large style sheets, deep graphs and expensive filters remain bounded. Full browser layout, all selectors and advanced text shaping are outside this subset.
* [Lottie](../src/lottie.cpp) adds tritone mapping and blend with original. Nested package images are resolved inside the selected dotLottie or [SVGA](../src/svga.inc) archive. SVGA also accepts small embedded binary images and inline image data. The viewer does not run scripts, fetch resources or extract these images to the filesystem.
* [MNG](../src/scene.cpp) distinguishes independent and shared image buffers and supports renumbering, signed clone offsets and explicit IPNG deltas on supported PNG objects. A seek can recover an earlier revision. Unimplemented delta operations and unsupported object graphs can still be limited to a poster.
* [JNG](../src/jpeg.cpp) retains the precision of three 12-bit planes through chroma sampling and colour conversion within the memory budget. The final output is eight-bit BGRA. Alpha decoding validates JPEG dimensions and component count or reads a lossless PNG mask. Dual renditions still prefer the eight-bit stream for a small thumbnail.
* [FLIF](../src/flif.inc) scanline duplicates reuse predictor slots while preserving logical lookback distances. The extra lookback plane can be released before conversion. Progressive streams keep their individual seed samples. [BPG](../src/bpg.inc) supports clean random access refresh pictures in the existing low-delay prediction path and skips display conversion for intermediate references when seeking. Multi-reference prediction, leading pictures and arbitrary video streams remain unsupported.

### Pixel checks

[Native fixtures](../tests/stage81_tests.cpp) test clone and delta history, invalid references, RGB rounding with 12-bit codes and alpha, masks, key points, chained filters, tritone and packaged images. The [JNG grid](../tools/stage70_jng.cpp) passed 1,792 raster comparisons. A [second grid](../tools/stage81_jng.cpp) checked 2,560 constant YCbCr blocks with a separate fixed-point colour calculation at four output sizes. For [four BPG files](stage51-bpg.json), [the probe](../tools/stage70_bpg.cpp) checked all 115 recorded durations and frame CRCs, non-reference tails and backwards seeks. A [test-only rewrite](../tools/stage81_cra.cpp) replaced the initial IDR access points with CRA headers, including the separate alpha layer where present. The unchanged coded samples produced all 115 reference CRCs and the same durations again. This is a controlled header test on the same four clips. Broader coverage of original CRA streams remains open.

[112 retained FLIF fixtures](stage81-flif.csv) produced the expected straight BGRA bytes for 320 frames, with source widths 8, 37, 64 and 256 and height 8. The [probe](../tools/stage44_flif.cpp) also checks each frame delay, the first image and five thumbnail sizes. These are generated grayscale patterns with duplicate frames, changing row spans and lookbacks. Their expected channel value at pixel j in source pattern i is (17j + 91i) modulo 256.

The [initial vector replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256276) found one changed image. The [W3C example](https://raw.githubusercontent.com/w3c/svgwg/d34127e2c13bd29b46735ec152617db995210cd6/specs/svg-authoring/examples/aria-list.svg) styles a heading and a fruit group by role. Removing the two rules reproduced all six prior CRCs. Writing the corresponding size, weight, colour and stroke width directly on the elements reproduced the new full image and all five thumbnails. The [replay test](../tools/stage59_vectors.py) verifies both controls and both sets of fixed hashes.

### Rive assessment

The [artboard](https://rive.app/docs/editor/fundamentals/artboards) and [timeline](https://rive.app/docs/editor/animate-mode/timeline) guides describe objects, keyed properties, work areas and looping. The materials reviewed did not provide a complete independent binary schema for typed property IDs, object dependencies and interpolation. The [inventory](stage81-rive.csv) records 57 distinct official fixtures at a pinned revision, 51 new relative to the stage 70 survey. The viewer and 256 px thumbnail probe rejected all 57. Rive remains unsupported. The registry stays at 259 extensions. No Rive runtime or code was imported.

## Performance

The [scores](stage81-scores.csv) average the two ABBA runs of each version. The [28 individual cases](stage81-performance.csv) include GPix/s, the mean of process medians and the mean of p95 timings. The scalar control checks dispatch separately. Benchmarks generate their inputs in memory before timing. Hosted runners have variable load. Small changes in either direction can reflect scheduling. The data describe these machines and do not guarantee equal changes on other CPUs.

| Host and CPU | Photo score | Thumbnail score | Animation score | Overall score | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) · Intel(R) Xeon(R) 6973P-C | 19209.6 → 19494.3 (+1.48%) | 36523.0 → 39327.8 (+7.68%) | 106467.9 → 114815.2 (+7.84%) | 24299.3 → 24968.4 (+2.75%) | 538.6 → 538.4 (-0.04%) |
| Windows ARM64 · Cobalt 200 | 34201.3 → 34438.5 (+0.69%) | 45634.1 → 49635.9 (+8.77%) | 250369.9 → 253565.7 (+1.28%) | 42954.3 → 43613.3 (+1.53%) | 546.1 → 543.1 (-0.55%) |
| macOS 15 arm64 · Apple M1 (Virtual) | 43225.5 → 44363.0 (+2.63%) | 60104.3 → 65865.5 (+9.59%) | 152705.1 → 230670.1 (+51.06%) | 50668.1 → 54416.2 (+7.40%) | 805.0 → 813.0 (+0.99%) |
| macOS 26 arm64 · Apple M1 (Virtual) | 42088.3 → 42821.1 (+1.74%) | 49288.1 → 55271.4 (+12.14%) | 214167.6 → 199764.3 (-6.73%) | 50305.5 → 51241.8 (+1.86%) | 903.8 → 904.1 (+0.03%) |

### Independent Apple repeat

The initial animation scores moved in opposite directions on the two Apple systems. Two [fresh Apple workers](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53107785379) rebuilt exactly the same two revisions. Each ran CPV-2 in ABBA then BAAB order. A denotes 1.7.5 and B denotes 1.7.6. These means of four scores per version are separate from the first measurements above. See [all 16 runs](stage81-apple-repeat.csv). Results from virtual machines include scheduling effects.

| System | Photo score | Thumbnail score | Animation score | Overall score |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | 30969 → 31919 (+3.07%) | 42806 → 47831 (+11.74%) | 144706 → 159051 (+9.91%) | 37299 → 38995 (+4.55%) |
| macOS 26 arm64 | 48615 → 49698 (+2.23%) | 54149 → 63473 (+17.22%) | 223064 → 285409 (+27.95%) | 56992 → 60542 (+6.23%) |

### CPV-2 timing controls

| Host | GIF 800 × 600, ms | GIF 256 px, ms | PNG 256 px, ms | HEIC 256 px, ms | AVIF 256 px, ms | JPEG XL 256 px, ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2.878 → 2.411 (-16.24%) | 0.151 → 0.138 (-8.81%) | 49.648 → 46.127 (-7.09%) | 97.749 → 95.119 (-2.69%) | 154.081 → 144.273 (-6.37%) | 26.097 → 24.572 (-5.85%) |
| Windows ARM64 | 0.903 → 0.860 (-4.70%) | 0.240 → 0.150 (-37.64%) | 50.812 → 51.518 (+1.39%) | 78.444 → 78.429 (-0.02%) | 117.937 → 116.073 (-1.58%) | 15.515 → 15.896 (+2.45%) |
| macOS 15 arm64 | 1.723 → 0.884 (-48.70%) | 0.102 → 0.099 (-2.99%) | 30.181 → 29.275 (-3.00%) | 66.654 → 63.860 (-4.19%) | 87.729 → 82.944 (-5.45%) | 18.694 → 17.102 (-8.51%) |
| macOS 26 arm64 | 1.114 → 1.250 (+12.18%) | 0.201 → 0.128 (-36.38%) | 40.492 → 40.171 (-0.79%) | 72.702 → 68.907 (-5.22%) | 114.015 → 124.654 (+9.33%) | 23.893 → 22.072 (-7.62%) |

### Real animations

The [selector](../tools/stage77_motion.py) samples 24 GIF, 24 animated WebP and 24 APNG files across the retained test sets. The [native probe](../tools/stage77_motion.cpp) alternated reference and candidate, using eight pairs per input. It checked the decoded outputs and frame counts. Entries below are geometric means of per-file medians. The [individual results](stage81-real-motion.json) include all 72 file hashes and timings per host.

| Host and input | Frames | Thumbnail, ms | First frame, ms | Loop, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 GIF | 1233 | 0.407 → 0.403 (-0.98%) | 3.479 → 3.399 (-2.31%) | 8.400 → 8.184 (-2.58%) |
| Windows AMD64 WEBP | 1267 | 5.523 → 5.453 (-1.28%) | 18.295 → 18.061 (-1.28%) | 103.369 → 102.030 (-1.30%) |
| Windows AMD64 APNG | 1692 | 0.647 → 0.641 (-0.91%) | 39.385 → 39.052 (-0.85%) | 40.112 → 39.768 (-0.86%) |
| Windows AMD64 ALL | 4192 | 1.133 → 1.121 (-1.06%) | 13.584 → 13.383 (-1.48%) | 32.658 → 32.142 (-1.58%) |
| Windows ARM64 GIF | 1233 | 0.405 → 0.402 (-0.76%) | 2.469 → 2.410 (-2.41%) | 4.572 → 4.554 (-0.41%) |
| Windows ARM64 WEBP | 1267 | 3.997 → 3.982 (-0.36%) | 10.239 → 10.168 (-0.69%) | 59.770 → 59.474 (-0.50%) |
| Windows ARM64 APNG | 1692 | 0.731 → 0.751 (+2.73%) | 37.580 → 37.696 (+0.31%) | 38.292 → 38.410 (+0.31%) |
| Windows ARM64 ALL | 4192 | 1.057 → 1.063 (+0.52%) | 9.830 → 9.739 (-0.94%) | 21.873 → 21.829 (-0.20%) |
| macOS 15 GIF | 1233 | 0.251 → 0.260 (+3.77%) | 1.749 → 1.703 (-2.62%) | 4.717 → 4.595 (-2.60%) |
| macOS 15 WEBP | 1267 | 3.081 → 3.197 (+3.76%) | 10.662 → 10.894 (+2.18%) | 64.156 → 65.708 (+2.42%) |
| macOS 15 APNG | 1692 | 0.658 → 0.628 (-4.64%) | 38.375 → 38.305 (-0.18%) | 38.879 → 38.805 (-0.19%) |
| macOS 15 ALL | 4192 | 0.798 → 0.805 (+0.89%) | 8.944 → 8.923 (-0.23%) | 22.744 → 22.712 (-0.14%) |
| macOS 26 GIF | 1233 | 0.241 → 0.241 (-0.04%) | 1.668 → 1.568 (-5.95%) | 5.180 → 5.070 (-2.11%) |
| macOS 26 WEBP | 1267 | 2.610 → 2.621 (+0.42%) | 10.442 → 10.366 (-0.73%) | 61.932 → 61.520 (-0.67%) |
| macOS 26 APNG | 1692 | 0.641 → 0.639 (-0.19%) | 43.097 → 42.912 (-0.43%) | 43.701 → 43.510 (-0.44%) |
| macOS 26 ALL | 4192 | 0.739 → 0.739 (+0.06%) | 9.087 → 8.869 (-2.40%) | 24.112 → 23.853 (-1.07%) |

### Alternating in-memory controls

The [timing worker](../tools/stage70_interleave.cpp) ran 32 pairs per case. It checks the input and output outside the timer. Windows used three animated formats. Apple silicon also repeated ten thumbnail and three photo inputs. See [Windows pairs](stage81-interleave.json) and [Apple pairs](stage81-applepairs.json).

| Host and input | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| Windows AMD64 GIF | 2.132 → 2.112 (-0.94%) | 2.278 → 2.367 (+3.93%) | 19 |
| Windows AMD64 WebP | 9.896 → 10.041 (+1.46%) | 10.414 → 12.819 (+23.10%) | 14 |
| Windows AMD64 APNG | 25.381 → 25.656 (+1.08%) | 33.097 → 33.245 (+0.45%) | 8 |
| Windows ARM64 GIF | 1.457 → 1.545 (+6.09%) | 1.644 → 1.684 (+2.43%) | 5 |
| Windows ARM64 WebP | 5.532 → 5.574 (+0.75%) | 6.403 → 5.845 (-8.72%) | 12 |
| Windows ARM64 APNG | 22.733 → 22.753 (+0.09%) | 28.742 → 23.665 (-17.66%) | 16 |

| Host and task | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| macOS 15 GIF animation | 1.757 → 1.965 (+11.86%) | 2.796 → 3.223 (+15.27%) | 10 |
| macOS 15 Animated WebP animation | 10.064 → 10.124 (+0.60%) | 15.348 → 20.620 (+34.35%) | 14 |
| macOS 15 APNG animation | 24.265 → 24.433 (+0.69%) | 36.757 → 30.031 (-18.30%) | 16 |
| macOS 15 JPEG XL thumbnail | 25.223 → 24.652 (-2.27%) | 28.166 → 27.873 (-1.04%) | 19 |
| macOS 15 all animation cases | 7.542 → 7.863 (+4.25%) | — | — |
| macOS 15 all photo cases | 48.157 → 47.003 (-2.39%) | — | — |
| macOS 15 all thumbnail cases | 11.557 → 10.840 (-6.21%) | — | — |
| macOS 26 GIF animation | 0.994 → 0.976 (-1.80%) | 1.484 → 1.226 (-17.41%) | 14 |
| macOS 26 Animated WebP animation | 5.037 → 4.898 (-2.77%) | 6.784 → 6.179 (-8.91%) | 15 |
| macOS 26 APNG animation | 20.435 → 20.817 (+1.87%) | 25.702 → 29.470 (+14.66%) | 13 |
| macOS 26 JPEG XL thumbnail | 25.879 → 25.363 (-1.99%) | 28.880 → 32.189 (+11.46%) | 17 |
| macOS 26 all animation cases | 4.677 → 4.634 (-0.92%) | — | — |
| macOS 26 all photo cases | 46.225 → 45.998 (-0.49%) | — | — |
| macOS 26 all thumbnail cases | 11.090 → 10.889 (-1.81%) | — | — |

### Isolated first request

The [fresh-process test](../tools/stage78_first.py) made one 256 px request in each new [native worker](../tools/stage78_first.cpp). Timing begins inside the process before opening the file. It excludes executable launch, Finder scheduling and display. Each version ran eight times per file in balanced order. The result includes file access and decoding, with no previous thumbnails in the process. The operating system may have cached file bytes. The two versions agreed on the dimensions, alpha and pixel digest of every pair. The [same test](../tools/stage78_first.py) compared eight cached sizes with fresh stream decodes byte for byte. See the [per-file measurements](stage81-first.json).

The figures use the geometric mean of per-file medians. The 95th percentile pools all observations in each row. This set contains HEIC, JPEG XL, animated WebP and APNG.

| System and input | Files | First request, ms | p95, ms | Faster file medians |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 HEIC | 8 | 55.150 → 55.305 (+0.28%) | 1030.423 → 1003.451 (-2.62%) | 4 |
| macOS 15 JXL | 8 | 161.245 → 164.976 (+2.31%) | 495.331 → 489.706 (-1.14%) | 2 |
| macOS 15 WEBP | 12 | 2.171 → 2.188 (+0.80%) | 4.363 → 7.889 (+80.82%) | 4 |
| macOS 15 APNG | 12 | 0.719 → 0.709 (-1.36%) | 0.915 → 0.933 (+2.02%) | 10 |
| macOS 15 ALL | 40 | 7.045 → 7.069 (+0.34%) | 473.697 → 489.706 (+3.38%) | 20 |
| macOS 26 HEIC | 8 | 76.303 → 72.355 (-5.17%) | 1232.835 → 1217.551 (-1.24%) | 7 |
| macOS 26 JXL | 8 | 218.764 → 222.258 (+1.60%) | 587.034 → 609.539 (+3.83%) | 3 |
| macOS 26 WEBP | 12 | 2.544 → 2.538 (-0.24%) | 5.514 → 5.272 (-4.40%) | 6 |
| macOS 26 APNG | 12 | 0.854 → 0.848 (-0.65%) | 1.230 → 1.456 (+18.34%) | 6 |
| macOS 26 ALL | 40 | 8.822 → 8.733 (-1.01%) | 643.881 → 646.970 (+0.48%) | 22 |

## Apple file provider and viewer on original files

The [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256214) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256263) jobs launched a fresh native helper for each input, build and trial in balanced order. The [probe](../tools/stage76_mac.cpp) calls the same file provider as the Quick Look extension. It times 256 px, an immediate repeat, then 96, 128, 512 and 1,024 px. File reads are included. The operating system file cache was not flushed. Finder, extension start-up and physical scanout are outside these numbers. Each animation then goes through the viewer with native row packing. Timing includes preparing and advancing one entire loop, excluding scheduled sleeps and verification. All six thumbnails and every displayed frame and delay contribute to the digest.

The [input selector](../tools/stage76_mac.py) checks lengths and SHA-256 on the 40 public inputs. The table uses geometric means of four-trial per-file medians in ms. The p95 column pools all first requests in the row. Peak resident memory in MiB covers the entire process for that file. [Per-file results](stage81-provider.json) include all timed sizes.

| Host | Public files | First 256 px, ms | First p95, ms | Repeat, ms | First frame, ms | Loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 8 HEIC | 65.522 → 65.353 (-0.3%) | 1283.988 → 1258.098 (-2.0%) | 25.296 → 24.774 (-2.1%) | — | — | 123.7 → 122.2 (-1.2%) |
| macOS 15 | 8 JPEG XL | 157.400 → 148.636 (-5.6%) | 474.721 → 425.714 (-10.3%) | 0.245 → 0.229 (-6.4%) | — | — | 73.8 → 73.2 (-0.8%) |
| macOS 15 | 12 WebP | 2.317 → 2.245 (-3.1%) | 8.416 → 4.970 (-40.9%) | 0.077 → 0.068 (-11.6%) | 7.484 → 7.363 (-1.6%) | 52.985 → 52.831 (-0.3%) | 25.9 → 25.3 (-2.2%) |
| macOS 15 | 12 APNG | 0.727 → 0.725 (-0.2%) | 0.971 → 0.932 (-4.0%) | 0.026 → 0.028 (+7.7%) | 37.589 → 37.607 (+0.0%) | 38.188 → 38.192 (+0.0%) | 20.4 → 20.4 (+0.2%) |
| macOS 26 | 8 HEIC | 70.741 → 66.072 (-6.6%) | 1145.222 → 1192.767 (+4.2%) | 26.322 → 26.104 (-0.8%) | — | — | 102.7 → 102.7 (-0.0%) |
| macOS 26 | 8 JPEG XL | 208.238 → 204.094 (-2.0%) | 787.054 → 734.727 (-6.6%) | 0.310 → 0.307 (-1.1%) | — | — | 70.3 → 70.3 (+0.1%) |
| macOS 26 | 12 WebP | 2.267 → 2.334 (+3.0%) | 4.587 → 4.637 (+1.1%) | 0.104 → 0.108 (+4.3%) | 7.415 → 7.604 (+2.5%) | 52.885 → 53.097 (+0.4%) | 21.7 → 21.2 (-2.2%) |
| macOS 26 | 12 APNG | 0.861 → 0.835 (-3.0%) | 1.279 → 1.140 (-10.9%) | 0.039 → 0.040 (+3.4%) | 42.957 → 43.044 (+0.2%) | 43.673 → 43.785 (+0.3%) | 21.5 → 21.5 (-0.1%) |

### Fixed inputs in the same file provider

The four CPV-2 inputs were generated in a separate process and used as files in the same test. A new helper was launched for each trial. Values are medians.

| Host | Input | First 256 px, ms | Immediate repeat, ms | Whole loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | HEIC | 95.781 → 100.172 (+4.6%) | 0.110 → 0.099 (-10.6%) | — | 105.2 → 105.3 (+0.1%) |
| macOS 15 | JPEG XL | 25.222 → 29.098 (+15.4%) | 0.159 → 0.226 (+41.9%) | — | 58.5 → 65.8 (+12.5%) |
| macOS 15 | WebP | 4.146 → 4.614 (+11.3%) | 1.996 → 2.039 (+2.1%) | 4.798 → 5.242 (+9.3%) | 57.4 → 57.5 (+0.1%) |
| macOS 15 | APNG | 5.051 → 6.381 (+26.3%) | 0.130 → 0.211 (+61.6%) | 22.589 → 22.817 (+1.0%) | 40.6 → 40.6 (+0.1%) |
| macOS 26 | HEIC | 64.636 → 68.731 (+6.3%) | 0.111 → 0.120 (+8.1%) | — | 57.2 → 57.1 (-0.1%) |
| macOS 26 | JPEG XL | 23.187 → 24.176 (+4.3%) | 0.183 → 0.148 (-19.4%) | — | 29.6 → 29.6 (-0.2%) |
| macOS 26 | WebP | 3.235 → 3.249 (+0.4%) | 1.747 → 1.785 (+2.2%) | 3.822 → 4.038 (+5.7%) | 58.3 → 58.3 (+0.0%) |
| macOS 26 | APNG | 5.789 → 5.361 (-7.4%) | 0.144 → 0.137 (-5.3%) | 21.396 → 19.952 (-6.7%) | 40.8 → 40.8 (-0.1%) |

### Multiple sizes from one original

| Host and format | Files | First 256 px, ms | First p95, ms | Repeat, ms | Four other sizes, ms | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 JXL | 8 | 157.400 → 148.636 (-5.57%) | 474.721 → 425.714 (-10.32%) | 0.245 → 0.229 (-6.38%) | 196.065 → 187.108 (-4.57%) | 73.839 → 73.214 (-0.85%) |
| macOS 15 HEIC | 8 | 65.522 → 65.353 (-0.26%) | 1283.988 → 1258.098 (-2.02%) | 25.296 → 24.774 (-2.06%) | 1060.408 → 1054.854 (-0.52%) | 123.695 → 122.205 (-1.20%) |
| macOS 15 APNG | 12 | 0.727 → 0.725 (-0.16%) | 0.971 → 0.932 (-4.02%) | 0.026 → 0.028 (+7.68%) | 0.165 → 0.165 (-0.06%) | 20.409 → 20.447 (+0.19%) |
| macOS 15 WEBP | 12 | 2.317 → 2.245 (-3.13%) | 8.416 → 4.970 (-40.95%) | 0.077 → 0.068 (-11.62%) | 0.713 → 0.689 (-3.40%) | 25.898 → 25.334 (-2.18%) |
| macOS 26 JXL | 8 | 208.238 → 204.094 (-1.99%) | 787.054 → 734.727 (-6.65%) | 0.310 → 0.307 (-1.09%) | 257.147 → 252.464 (-1.82%) | 70.252 → 70.299 (+0.07%) |
| macOS 26 HEIC | 8 | 70.741 → 66.072 (-6.60%) | 1145.222 → 1192.767 (+4.15%) | 26.322 → 26.104 (-0.83%) | 1082.740 → 1063.456 (-1.78%) | 102.673 → 102.655 (-0.02%) |
| macOS 26 APNG | 12 | 0.861 → 0.835 (-2.98%) | 1.279 → 1.140 (-10.88%) | 0.039 → 0.040 (+3.38%) | 0.186 → 0.193 (+3.53%) | 21.499 → 21.480 (-0.09%) |
| macOS 26 WEBP | 12 | 2.267 → 2.334 (+2.96%) | 4.587 → 4.637 (+1.10%) | 0.104 → 0.108 (+4.33%) | 0.724 → 0.748 (+3.31%) | 21.726 → 21.241 (-2.23%) |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.7.5 and B is 1.7.6. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage81-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256214)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 16.204 → 13.631 (-15.9%) | 15.774 → 13.118 (-16.8%) | 17.927 → 13.682 (-23.7%) | 8 |
| PNG | 31.974 → 31.483 (-1.5%) | 32.990 → 31.779 (-3.7%) | 42.575 → 72.242 (+69.7%) | 6 |
| WebP | 83.499 → 92.039 (+10.2%) | 82.582 → 83.915 (+1.6%) | 100.623 → 186.904 (+85.7%) | 4 |
| HEIC | 72.211 → 72.902 (+1.0%) | 69.555 → 72.686 (+4.5%) | 79.689 → 210.210 (+163.8%) | 2 |
| AVIF | 89.247 → 90.518 (+1.4%) | 89.228 → 92.222 (+3.4%) | 97.641 → 135.771 (+39.1%) | 4 |
| JPEG XL | 19.194 → 23.141 (+20.6%) | 18.721 → 23.108 (+23.4%) | 29.277 → 30.607 (+4.5%) | 1 |
| GIF | 0.358 → 0.209 (-41.7%) | 0.109 → 0.117 (+7.1%) | 0.186 → 0.264 (+41.8%) | 4 |
| Animated WebP | 2.421 → 2.551 (+5.4%) | 2.358 → 2.332 (-1.1%) | 2.904 → 4.222 (+45.4%) | 3 |
| APNG | 4.926 → 4.717 (-4.2%) | 5.077 → 4.721 (-7.0%) | 6.939 → 6.004 (-13.5%) | 5 |
| BMP | 4.180 → 5.266 (+26.0%) | 3.807 → 4.461 (+17.2%) | 6.395 → 6.980 (+9.1%) | 4 |
| **Geometric mean** | 12.532 → 12.310 (-1.8%) | 10.949 → 11.199 (+2.3%) | 14.530 → 19.395 (+33.5%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256263)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 17.127 → 14.304 (-16.5%) | 16.617 → 13.722 (-17.4%) | 20.570 → 16.064 (-21.9%) | 8 |
| PNG | 35.679 → 35.511 (-0.5%) | 35.624 → 36.515 (+2.5%) | 37.534 → 47.312 (+26.0%) | 2 |
| WebP | 77.553 → 79.424 (+2.4%) | 75.684 → 76.926 (+1.6%) | 84.284 → 87.072 (+3.3%) | 1 |
| HEIC | 65.680 → 69.750 (+6.2%) | 59.360 → 60.032 (+1.1%) | 77.670 → 74.701 (-3.8%) | 4 |
| AVIF | 95.083 → 94.806 (-0.3%) | 90.270 → 89.302 (-1.1%) | 113.972 → 103.508 (-9.2%) | 4 |
| JPEG XL | 22.340 → 23.247 (+4.1%) | 22.962 → 22.270 (-3.0%) | 25.777 → 24.811 (-3.7%) | 5 |
| GIF | 0.188 → 0.173 (-7.6%) | 0.107 → 0.106 (-1.3%) | 0.161 → 0.130 (-19.3%) | 5 |
| Animated WebP | 1.900 → 1.789 (-5.9%) | 1.541 → 1.528 (-0.8%) | 1.949 → 2.017 (+3.5%) | 4 |
| APNG | 4.790 → 4.717 (-1.5%) | 4.610 → 4.760 (+3.2%) | 6.686 → 6.261 (-6.4%) | 3 |
| BMP | 5.296 → 4.976 (-6.0%) | 4.950 → 5.062 (+2.3%) | 6.308 → 6.034 (-4.4%) | 3 |
| **Geometric mean** | 11.958 → 11.627 (-2.8%) | 10.761 → 10.602 (-1.5%) | 13.473 → 12.883 (-4.4%) | |

## Retained images on Apple silicon

The [surface probe](../tools/stage58_surface.cpp) opens three stills and three generated animations. For animations it keeps all 12 published pictures alive until the player has been released, then checks them. Each version ran in eight processes, alternating ABBA BAAB twice. Every process ran one warm-up and five timed iterations per input. The [individual results](stage81-held.json) separate decoding, advancing and creating Core Graphics images. Totals exclude verification and display delays. Component medians need not add up to the median total.

| System | Input | Decode, ms | Advance and publish, ms | Total median, ms | Total p95, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | JPEG | 31.448 → 30.508 (-2.99%) | — | 31.448 → 30.508 (-2.99%) | 40.365 → 42.138 (+4.39%) |
| macOS 15 | PNG | 35.252 → 35.460 (+0.59%) | — | 35.252 → 35.460 (+0.59%) | 47.115 → 49.463 (+4.98%) |
| macOS 15 | WebP | 75.656 → 77.236 (+2.09%) | — | 75.656 → 77.236 (+2.09%) | 87.546 → 94.519 (+7.96%) |
| macOS 15 | GIF | 1.636 → 1.726 (+5.52%) | 0.022 → 0.024 (+6.35%) | 1.658 → 1.763 (+6.34%) | 2.092 → 3.118 (+49.07%) |
| macOS 15 | Animated WebP | 3.430 → 3.669 (+6.96%) | 9.110 → 9.087 (-0.25%) | 12.754 → 12.321 (-3.39%) | 16.103 → 21.594 (+34.10%) |
| macOS 15 | APNG | 17.098 → 18.591 (+8.74%) | 8.128 → 8.380 (+3.10%) | 25.502 → 27.165 (+6.52%) | 31.007 → 40.057 (+29.19%) |
| macOS 26 | JPEG | 36.928 → 38.317 (+3.76%) | — | 36.928 → 38.317 (+3.76%) | 48.791 → 45.171 (-7.42%) |
| macOS 26 | PNG | 42.385 → 41.354 (-2.43%) | — | 42.385 → 41.354 (-2.43%) | 51.107 → 54.295 (+6.24%) |
| macOS 26 | WebP | 82.792 → 85.716 (+3.53%) | — | 82.792 → 85.716 (+3.53%) | 107.692 → 97.574 (-9.40%) |
| macOS 26 | GIF | 1.122 → 1.135 (+1.14%) | 0.028 → 0.034 (+20.91%) | 1.155 → 1.188 (+2.93%) | 2.160 → 1.962 (-9.15%) |
| macOS 26 | Animated WebP | 3.363 → 3.345 (-0.55%) | 5.488 → 5.547 (+1.09%) | 8.955 → 9.076 (+1.34%) | 11.312 → 12.388 (+9.51%) |
| macOS 26 | APNG | 21.461 → 19.591 (-8.71%) | 5.583 → 5.086 (-8.91%) | 26.879 → 24.614 (-8.43%) | 38.198 → 30.973 (-18.92%) |

### Sequential decoder control

The [single-playback test](../tools/stage55_motion.cpp) measured preparation plus frame advancement without the presentation queue. The median covers 36 repeats per version on each Apple host. The two versions agreed on the pixel digest. This control shows the difference between decoding one stream in a tight loop and preparing three frames ahead.

| Host | GIF, ms | WebP, ms | APNG, ms |
| --- | ---: | ---: | ---: |
| macOS 15 | 1.885 → 2.014 (+6.85%) | 4.322 → 4.702 (+8.79%) | 18.949 → 19.324 (+1.97%) |
| macOS 26 | 1.000 → 1.048 (+4.82%) | 3.791 → 3.623 (-4.43%) | 19.123 → 19.242 (+0.62%) |

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage81-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256214) | GIF | 1.514 → 1.403 (-7.3%) | 3.011 → 1.930 (-35.9%) | 0.032 → 0.028 (-12.4%) | 5 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256214) | WebP | 7.650 → 6.511 (-14.9%) | 12.929 → 8.597 (-33.5%) | 4.367 → 3.781 (-13.4%) | 5 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256214) | APNG | 21.845 → 18.576 (-15.0%) | 28.165 → 24.036 (-14.7%) | 4.227 → 3.667 (-13.3%) | 6 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256263) | GIF | 1.238 → 1.086 (-12.2%) | 1.822 → 1.525 (-16.3%) | 0.069 → 0.041 (-40.0%) | 5 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256263) | WebP | 7.339 → 7.199 (-1.9%) | 10.331 → 9.105 (-11.9%) | 3.962 → 3.879 (-2.1%) | 3 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256263) | APNG | 23.566 → 23.550 (-0.1%) | 30.578 → 28.761 (-5.9%) | 4.037 → 3.969 (-1.7%) | 4 |

## Viewer launch and focused timing

The [launch test](../tools/stage25_startup.py) opens the same generated 1920 × 1080 BMP in a fresh viewer process each time. Each job records the first launch of 1.7.5 and 1.7.6, then alternates them in five blocks of old, new, new, old. Windows measures the time to the window title containing the file name. The macOS measurement includes the full application self-test and exit. These are different operations. Compare versions only within a row. The first invocation can benefit from filesystem caching and is a single observation. [All launches](stage81-startup.json) are in milliseconds.

| Host | First, ms | Subsequent median, ms | Subsequent maximum, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 67.17 → 56.11 (-16.47%) | 57.06 → 56.60 (-0.81%) | 67.80 → 67.05 (-1.12%) |
| Windows ARM64 | 48.61 → 40.83 (-16.01%) | 37.87 → 37.29 (-1.55%) | 41.69 → 38.73 (-7.09%) |
| macOS 15 arm64 | 471.49 → 223.28 (-52.64%) | 147.19 → 131.09 (-10.94%) | 215.23 → 155.17 (-27.90%) |
| macOS 26 arm64 | 840.64 → 426.97 (-49.21%) | 643.77 → 408.12 (-36.60%) | 818.72 → 667.02 (-18.53%) |

The [focused decoder test](../tests/stage33_focus.cpp) ran twice per build. Each entry is the mean of the two process medians in milliseconds. Each workload produced one fingerprint across versions and architectures. [Inputs and fingerprints](stage81-repeat.json) accompany the table.

| Host | PNG thumbnail | HEIC thumbnail | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 45.926 → 45.896 (-0.07%) | 102.292 → 94.688 (-7.43%) | 3.031 → 3.135 (+3.43%) | 13.587 → 13.579 (-0.06%) | 24.506 → 24.422 (-0.34%) |
| Windows ARM64 | 52.206 → 52.473 (+0.51%) | 79.251 → 78.529 (-0.91%) | 1.208 → 1.226 (+1.44%) | 5.309 → 4.587 (-13.62%) | 18.692 → 18.663 (-0.16%) |
| macOS 15 arm64 | 34.235 → 37.891 (+10.68%) | 72.039 → 80.271 (+11.43%) | 1.282 → 1.558 (+21.51%) | 8.734 → 9.639 (+10.36%) | 21.350 → 22.660 (+6.14%) |
| macOS 26 arm64 | 45.830 → 42.966 (-6.25%) | 67.560 → 74.921 (+10.89%) | 1.188 → 1.579 (+32.93%) | 4.919 → 5.728 (+16.44%) | 22.147 → 25.593 (+15.56%) |

## Release checks

Release binaries were built from [the candidate](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/946f07694a2af6b20e419163da4d57a2585c024ddb4320217daedd0c33d5ce8c). The repeated vector job used [the additional test](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/3c3d92cc3662436e469453d89adea76d48ed4498b46fe846fb7d30e2ab0f44b4) with identical production code.

* The [Clang jobs on Linux x64 and ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256199) each ran 13 suites with AddressSanitizer and UndefinedBehaviorSanitizer. All 26 completed. Leak detection was disabled.
* [Windows AMD64 and ARM64, Linux x64 and ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256210), [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256214) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256263) ran 1,372 CTest invocations without failures or skips. Counts by host are Windows x64 (AMD64) 232, Windows ARM64 232, macOS 15 arm64 228, Linux x64 226, Linux ARM64 226, macOS 26 arm64 228. Linux validates the shared code. It has no release package.
* [The four animation shards](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256271), [the two full Windows checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256303) and the two Apple jobs each covered 681 GIF, 651 animated WebP and 532 APNG files. Each system checked 1,864 loops with 112,439 frames plus five thumbnail sizes, as well as the previous raster and regional checks. These sets overlap. Counts refer to separate tests.
* [Vector and animation checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106717597) matched 1,443 recorded results and 111 SVGA controls.
* [The 2,736-file public regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256200) reproduced 2,422 recorded outcomes in the first pass. [The replay ledger](stage81-public-rechecks.csv) records the 314 remaining inputs, lengths, SHA-256 identifiers and mirror results. Rechecks brought the total to 2,651. The 85 missing originals were unavailable from the source and verified mirrors. They remain untested in this run. Reproduced outcomes include expected refusals.
* [Windows source kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53106256209) and the Apple jobs also compiled independently exported sources. [Installer lifecycle tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53108905673) covered installation of 1.7.5, upgrade to 1.7.6 and removal on four hosts. The Windows checks include Explorer registration. The Apple package includes the viewer and Quick Look extension. The public release contains three installers and three architecture-specific source kits only.

Windows packages are unsigned. The macOS application and Quick Look extension are ad hoc signed. The installer has no Developer ID signature or Apple notarization. The Windows ARM64 host does not measure a physical Snapdragon laptop. Apple measurements use virtual Apple silicon hosts. Manual interaction on individual devices remains outside these automated checks.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.7.6) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53109753992)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.7.5 and skipped the update from 1.7.6.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.7.6-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.6/ClassicPhotoViewer-1.7.6-Windows-ARM64-source.zip) | 1975950 | `30f3d66c117459fe60f9ce41d5608f0d104ddb6570539f030ce216994ef7ec0d` |
| [ClassicPhotoViewer-1.7.6-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.6/ClassicPhotoViewer-1.7.6-Windows-x64-AMD64-source.zip) | 1976619 | `c6fa217e8b940d351e2d4b48d6b1396c78099e43c0cb8feb05db169e3b8c9aff` |
| [ClassicPhotoViewer-1.7.6-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.6/ClassicPhotoViewer-1.7.6-macOS-Apple-silicon-arm64-source.zip) | 1831472 | `c9145dd28bd46a811eec93759e05653546848200c614ab36a163c837a197e0e3` |
| [ClassicPhotoViewer-1.7.6-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.6/ClassicPhotoViewer-1.7.6-macOS-Apple-silicon-arm64.pkg) | 6323325 | `70d50a971991f2a3ea6b28886b9ba8d4d52894fcb02098d52139a0820a1a24b3` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.6/ClassicPhotoViewerSetup-arm64.exe) | 13852160 | `a45fded66fb7b5c0311f624a6bfd57e429ef549bc558f0eb329ffbf8d4d44168` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.6/ClassicPhotoViewerSetup.exe) | 14573568 | `5cc67fa61eb0c72c2d46c0f08a2bfe29ca1e6a83c17be4c7605df50a7269c8a2` |
