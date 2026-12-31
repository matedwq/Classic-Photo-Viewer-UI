# Stage 79 · Classic Photo Viewer UI 1.7.4

[Roadmap](ROADMAP_AFTER_1.7.0.md) · [Previous stage](STAGE_78.md) · [Qualified revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/18beb15647dd064027fa3c442ce6219620a81fd1662035835ddf160d877dfafc)

1.7.3 → 1.7.4 on Windows x64 (AMD64), Windows ARM64 and macOS Apple silicon (arm64). Lower elapsed time and peak memory are better. Higher throughput and scores are better. The viewer, all image decoders, thumbnail paths and benchmarks use the project's own native C++23. The benchmark suites and default selection are unchanged.

## What changes in the viewer

The viewer can now develop 20 more original photographs from ten camera layouts. The embedded image remains useful for a quick first view and for small thumbnails. It no longer sets the resolution limit for those photographs.

| Camera and tested layout | Previous preview, example | Developed image | What changed |
| --- | ---: | ---: | --- |
| Canon EOS R1 | 6000 × 4000 | 6032 × 4024 | CR3 sensor profile |
| Nikon ZR | 6048 × 4032 | 6064 × 4040 | Nikon HE layout and camera profile |
| Sony α7 IV | 7008 × 4672 | 7028 × 4688 | Early firmware with placeholder model name |
| Sony α7S III | 4240 × 2832 | 4256 × 2848 | Early firmware with placeholder model name |
| Sony ZV-E1 | 4240 × 2832 | 4256 × 2848 | ARW sensor profile |
| Panasonic Lumix TZ99 | 1920 × 1440 | 5200 × 3904 | RW2 sensor profile |
| Leica C-Lux | 1280 × 1920 | 3664 × 5488 | RWL sensor profile including orientation |
| Leica M11 | 4752 × 3160 | 9528 × 6328 | DNG with padding after a complete lossless JPEG strip |
| Leica Q2 Monochrom | 8368 × 5584 | 8368 × 5584 | Single-channel DNG processing and defect repair |
| Hasselblad 907X with CFV II 50C | 4136 × 3100 | 8278 × 6208 | 3FR sensor profile |

For a Sigma fp L DNG the 640 × 480 thumbnail did not have enough detail for a 1,024 px request. The full-size JPEG is 39,010,836 bytes. A larger single JPEG strip up to 40 MiB is now eligible if the usual preview cannot meet the request. The total 64 MiB input limit, pixel ceiling and range checks remain. [Boundary cases](../tests/stage59_tests.cpp) exercise truncated extents and both sides of the limit.

The two early Sony profiles require a matching MakerNote camera ID, storage layout and colour filter array. A placeholder name alone cannot select them. The M11 path checks for complete samples and a valid end marker before accepting up to 1,023 bytes of sector padding. Monochrome repairs use measured neighbours one site away. Bayer repairs use the same colour two sites away. Both avoid using previously repaired pixels as measurements.

The ARQ path accepts additional assembled Sony α1 and α1 II Pixel Shift layouts at 8672 × 5784 and accounts for unequal black levels on the two green channels. It expects an assembled file. It does not merge a burst. [Generated controls](../tests/stage79_tests.cpp) and [sensor tests](../tests/stage68_tests.cpp) cover the additional geometries. These tests include a generated full α1 layout and a 5568 × 4872 GoPro directory with reduced wavelet reconstruction. Real files in these specific modes are still needed. All claimed real examples have [separate input and output digests](stage79-sensors.csv).

## RAW verification

* 522 successful checks represent 521 distinct originals across 13 RAW extensions. Of 399 historical entries, 391 could be obtained and matched the recorded sensor hashes. Eight originals remained unavailable. Of 126 review, mobile and manufacturer inputs, one CFV capture duplicates a retained file. Five additional GoPro files complete the set. The ledger keeps duplicate provenance and unavailable rows visible.
* 502 checks kept the full rendered image identical. The other 20 moved from preview to sensor output, with two captures per newly handled layout. All 522 thumbnails at 256 px match the previous dimensions and pixel digest. [The five-size comparison](stage79-raw-thumbnails.csv) covers the seekable thumbnail API at 96, 128, 256, 512 and 1,024 px on 131 inputs. All 655 requests succeeded. The 654 previously available results were identical. The Sigma fp L at 1,024 px was newly available.
* The checks include Canon CR3 and C-RAW, Nikon HE and HE*, Sony lossless, Fujifilm X-Trans and GFX, Panasonic, Leica, Hasselblad, five Phase One IIQ files, Sigma, OM System, four DJI DNG originals and Apple and Samsung phone captures. These results cover the recorded camera settings. Other bit depths, pixel-shift variants, private compression and firmware may use different layouts.
* The independent offline comparison of the 126 inputs found 103 exact sensor matches plus two exact linear RGB matches after dropping the unused reference plane. This used rawpy 0.28.0 only for measurements outside the project. Six Quattro files matched a [separate plane reconstruction](../tools/stage68_x3f_reference.cpp). For four Leica SL3 and Q3 43 images, differences outside the crop occur in the last eight storage columns. The second Q3 43 also required 87 marked zero samples to be repaired. Those and 281 marked Q2 Monochrom sites matched a separate calculation. Six manufacturer GPR files retained their sensor hashes.
* For both ZR captures, a Z50 II and an α7 V, an independent full sensor reference was unavailable. Channel correlations with the correctly oriented embedded image on a 54 × 36 grid ranged from 0.948 to 0.995. This checks structure only. In particular the ZR colour matrix uses a related Z6 III profile. Sensor agreement alone cannot certify camera colour, tone mapping or a manufacturer's JPEG rendering.
* Ten negative controls covered mismatched Sony camera IDs and filter arrays, unterminated or excessively padded M11 strips, a malformed monochrome warp and a truncated VC-5 extent. All were refused by the sensor path.

## RAW time and data read

The [four native jobs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773201) used [49 pinned originals](stage79-camera-inputs.jsonl). For each file the [driver](../tools/stage79_cameras.py) ran old/new followed by new/old. It checked the new sensor digest, both thumbnail digests and the display digests where both versions developed the image. It requested five sizes on 22 inputs per host. The [table](stage79-camera-comparison.csv) preserves the elapsed milliseconds and bytes requested. Each cell below is the geometric mean of per-file mean times in ms. The third timing column compares different work and stays separate from like-for-like speed.

| Host | 49 RAW thumbnails | 38 full images in both | 11 preview → sensor | 3 GPR thumbnails |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 21.744 → 20.668 (-4.95%) | 363.734 → 355.341 (-2.31%) | 151.605 → 477.402 (+214.90%) | 18.229 → 17.347 (-4.84%) |
| Windows ARM64 | 20.591 → 19.957 (-3.08%) | 206.144 → 203.693 (-1.19%) | 122.439 → 250.292 (+104.42%) | 13.128 → 11.969 (-8.83%) |
| macOS 15 arm64 | 16.869 → 15.455 (-8.38%) | 257.034 → 248.870 (-3.18%) | 90.634 → 306.133 (+237.77%) | 11.857 → 10.922 (-7.88%) |
| macOS 26 arm64 | 18.538 → 16.606 (-10.42%) | 295.251 → 287.859 (-2.50%) | 103.047 → 329.265 (+219.53%) | 18.390 → 11.368 (-38.18%) |

All 49 sensor digests agree across all four hosts. The 49 thumbnails at 256 px and all 110 additional size checks per host also agree. The rendered image digest agrees across systems for 48 of 49 originals. The full Sigma fp L image has different digests on Windows and Apple silicon. Both digests match 1.7.3 on the corresponding platform. The difference is unresolved and predates this release. The new 1,024 px thumbnail is identical across all four hosts.

The five-file DNG subset (Apple, Samsung and selected Leica captures) took Windows x64 (AMD64) -7.30%, Windows ARM64 -4.92%, macOS 15 arm64 +7.72%, macOS 26 arm64 -5.93% for a 256 px request, relative to 1.7.3. This small subset illustrates the variation within the broader set.

The seekable DNG reader fetches distant directory fields by offset, including end-of-file directories. It skips optional profile gain data when selecting an embedded JPEG. A 256 px iPhone 13 Pro request fell from 43,696,644 to 7,743,761 bytes. Across four DJI inputs the total fell from 134,974,653 to 1,424,502 bytes. The Galaxy S23 Ultra capture still requires the linear RGB fallback and went from 41,700,471 to 41,761,911 bytes. In GoPro GPR files the VC-5 path validates all 40 band extents, then fetches the bands used by the requested reconstruction level. Across 11 GoPro originals, requests totalled 43,860,756 → 7,334,684 bytes (−83.28%). These figures count transferred input bytes, including repeated reads. They are independent of drive caching.

## First thumbnails and GIF on Apple silicon

| Host | GIF first frame, ms | GIF loop, ms | GIF rolling median, ms | First 256 px, ms | Four more sizes, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 1.428 → 1.277 (-10.56%) | 4.460 → 4.142 (-7.12%) | 1.867 → 1.532 (-17.97%) | 7.925 → 7.470 (-5.74%) | 6.666 → 5.912 (-11.31%) |
| macOS 26 | 1.331 → 1.194 (-10.34%) | 4.409 → 4.080 (-7.46%) | 1.102 → 1.042 (-5.40%) | 7.864 → 7.419 (-5.65%) | 6.708 → 6.137 (-8.50%) |

The first two columns use 24 real GIFs. The loop includes the first frame and all following frames without playback sleeps. The rolling median includes three-frame lookahead in a separate generated animation. The last two columns time the Quick Look file provider on 40 originals, with the first request in a fresh process, followed by a repeated request and four different sizes. The isolated first-request test below uses eight pairs per file. The two measurements use separate runs on the same input list.

Both Apple jobs reduced time to the first visible frame and complete playback of the 24 GIFs. Their 256 px GIF posters changed by less than one percent. The median time for the generated lookahead case fell by 18.0% on macOS 15 and 5.4% on macOS 26. Other generated inputs varied. The separate retained-surface GIF test took 13.9% longer on macOS 15, and its p95 fell 12.0%. On macOS 26 that median fell 4.0%. The 32-pair in-memory GIF test on macOS 26 had a higher p95.

The real file provider used less time for first requests and the complete six-request sequence on both Macs. In-memory thumbnail timings varied by input. CPV-2 thumbnail and animation throughput increased on both Macs, while the macOS 15 photo score fell 5.4% and overall fell 3.1%. On Windows ARM64 the CPV-2 animation score fell 1.5% and the thumbnail score fell 0.1%. Overall scores rose 1.6% on Windows AMD64 and 2.7% on macOS 26, and were nearly unchanged on Windows ARM64. Real GIF loop times on Windows rose 0.5% on AMD64 and 0.9% on ARM64. Small differences on shared hosts may reflect scheduling.

The thumbnail path handles an exact 2 × 2 box with unrounded weighted colour and alpha products. ARM64 processes eight output pixels together when the layout permits. Quick Look can reuse straight pixels and prepare the associated output directly. The GIF decoder can emit pairs of established dictionary strings. Clear codes, changing widths and incomplete pairs retain the general path. Apple silicon can process opaque spans inside transparent overlays. Small frame updates share bounded dispatches. First-frame decoding avoids copying a prefix when the original bytes can be borrowed.
## Performance

The [scores](stage79-scores.csv) average the two ABBA runs of each version. The [28 individual cases](stage79-performance.csv) include GPix/s, the mean of process medians and the mean of p95 timings. The scalar control checks dispatch separately. Benchmarks generate their inputs in memory before timing. Hosted runners have variable load. Small changes in either direction can reflect scheduling. The data describe these machines and do not guarantee equal changes on other CPUs.

| Host and CPU | Photo score | Thumbnail score | Animation score | Overall score | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) · INTEL(R) XEON(R) PLATINUM 8573C | 15703.0 → 15927.6 (+1.43%) | 30154.9 → 30327.3 (+0.57%) | 97500.1 → 101069.1 (+3.66%) | 20119.1 → 20434.5 (+1.57%) | 538.6 → 538.6 (+0.00%) |
| Windows ARM64 · Cobalt 100 | 29904.2 → 29993.5 (+0.30%) | 39922.1 → 39867.0 (-0.14%) | 208879.9 → 205758.8 (-1.49%) | 37384.9 → 37412.4 (+0.07%) | 542.7 → 542.1 (-0.10%) |
| macOS 15 arm64 · Apple M1 (Virtual) | 33886.3 → 32060.4 (-5.39%) | 48122.8 → 51368.4 (+6.74%) | 162577.8 → 174686.7 (+7.45%) | 41051.9 → 39799.0 (-3.05%) | 801.9 → 800.2 (-0.20%) |
| macOS 26 arm64 · Apple M1 (Virtual) | 41264.4 → 41920.3 (+1.59%) | 49820.5 → 53242.4 (+6.87%) | 191649.4 → 207296.9 (+8.16%) | 49021.9 → 50369.6 (+2.75%) | 903.6 → 904.0 (+0.04%) |

### CPV-2 timing controls

| Host | GIF 800 × 600, ms | GIF 256 px, ms | PNG 256 px, ms | HEIC 256 px, ms | AVIF 256 px, ms | JPEG XL 256 px, ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2.929 → 2.599 (-11.25%) | 0.188 → 0.185 (-1.88%) | 58.166 → 59.806 (+2.82%) | 124.958 → 126.005 (+0.84%) | 205.827 → 197.530 (-4.03%) | 35.013 → 34.682 (-0.95%) |
| Windows ARM64 | 1.072 → 1.111 (+3.56%) | 0.256 → 0.249 (-2.97%) | 61.826 → 62.086 (+0.42%) | 95.493 → 94.320 (-1.23%) | 153.426 → 152.114 (-0.86%) | 19.621 → 20.462 (+4.28%) |
| macOS 15 arm64 | 1.438 → 1.282 (-10.83%) | 0.093 → 0.109 (+17.54%) | 35.654 → 38.513 (+8.02%) | 88.655 → 80.168 (-9.57%) | 118.307 → 104.596 (-11.59%) | 26.028 → 22.610 (-13.13%) |
| macOS 26 arm64 | 1.479 → 1.182 (-20.09%) | 0.093 → 0.103 (+10.61%) | 49.467 → 38.038 (-23.10%) | 83.188 → 75.542 (-9.19%) | 108.317 → 115.695 (+6.81%) | 24.483 → 23.566 (-3.74%) |

### Real animations

The [selector](../tools/stage77_motion.py) samples 24 GIF, 24 animated WebP and 24 APNG files across the retained test sets. The [native probe](../tools/stage77_motion.cpp) alternated reference and candidate, using eight pairs per input. It checked the decoded outputs and frame counts. Entries below are geometric means of per-file medians. The [individual results](stage79-real-motion.json) include all 72 file hashes and timings per host.

| Host and input | Frames | Thumbnail, ms | First frame, ms | Loop, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 GIF | 1233 | 0.403 → 0.409 (+1.64%) | 3.476 → 3.528 (+1.50%) | 8.603 → 8.646 (+0.50%) |
| Windows AMD64 WEBP | 1267 | 5.941 → 6.345 (+6.81%) | 18.011 → 19.768 (+9.75%) | 101.849 → 105.141 (+3.23%) |
| Windows AMD64 APNG | 1692 | 0.641 → 0.635 (-0.86%) | 39.316 → 38.768 (-1.39%) | 39.884 → 39.340 (-1.36%) |
| Windows AMD64 ALL | 4192 | 1.153 → 1.182 (+2.48%) | 13.502 → 13.931 (+3.18%) | 32.694 → 32.947 (+0.77%) |
| Windows ARM64 GIF | 1233 | 0.508 → 0.504 (-0.77%) | 3.004 → 3.067 (+2.11%) | 5.508 → 5.558 (+0.91%) |
| Windows ARM64 WEBP | 1267 | 5.343 → 4.987 (-6.65%) | 12.733 → 12.782 (+0.39%) | 73.436 → 73.732 (+0.40%) |
| Windows ARM64 APNG | 1692 | 0.851 → 0.839 (-1.36%) | 42.145 → 42.270 (+0.30%) | 42.854 → 42.978 (+0.29%) |
| Windows ARM64 ALL | 4192 | 1.322 → 1.283 (-2.96%) | 11.725 → 11.834 (+0.93%) | 25.879 → 26.018 (+0.54%) |
| macOS 15 GIF | 1233 | 0.247 → 0.245 (-0.97%) | 1.428 → 1.277 (-10.56%) | 4.460 → 4.142 (-7.12%) |
| macOS 15 WEBP | 1267 | 3.417 → 3.205 (-6.21%) | 10.835 → 10.718 (-1.08%) | 64.362 → 64.075 (-0.45%) |
| macOS 15 APNG | 1692 | 0.685 → 0.678 (-1.10%) | 42.228 → 41.572 (-1.55%) | 42.803 → 42.150 (-1.53%) |
| macOS 15 ALL | 4192 | 0.834 → 0.810 (-2.79%) | 8.677 → 8.286 (-4.50%) | 23.075 → 22.365 (-3.08%) |
| macOS 26 GIF | 1233 | 0.223 → 0.221 (-0.66%) | 1.331 → 1.194 (-10.34%) | 4.409 → 4.080 (-7.46%) |
| macOS 26 WEBP | 1267 | 3.086 → 2.627 (-14.88%) | 10.492 → 10.129 (-3.45%) | 62.526 → 61.880 (-1.03%) |
| macOS 26 APNG | 1692 | 0.652 → 0.657 (+0.66%) | 43.916 → 43.745 (-0.39%) | 44.489 → 44.374 (-0.26%) |
| macOS 26 ALL | 4192 | 0.766 → 0.726 (-5.23%) | 8.497 → 8.087 (-4.82%) | 23.062 → 22.377 (-2.97%) |

### Alternating in-memory controls

The [timing worker](../tools/stage70_interleave.cpp) ran 32 pairs per case. It checks the input and output outside the timer. Windows used three animated formats. Apple silicon also repeated ten thumbnail and three photo inputs. See [Windows pairs](stage79-interleave.json) and [Apple pairs](stage79-applepairs.json).

| Host and input | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| Windows AMD64 GIF | 1.427 → 1.441 (+1.00%) | 1.558 → 1.782 (+14.34%) | 13 |
| Windows AMD64 WebP | 7.284 → 7.279 (-0.08%) | 10.177 → 10.106 (-0.70%) | 15 |
| Windows AMD64 APNG | 17.416 → 17.266 (-0.87%) | 21.681 → 21.291 (-1.80%) | 19 |
| Windows ARM64 GIF | 1.478 → 1.499 (+1.46%) | 1.523 → 1.540 (+1.07%) | 11 |
| Windows ARM64 WebP | 5.606 → 5.647 (+0.74%) | 6.896 → 6.446 (-6.53%) | 14 |
| Windows ARM64 APNG | 23.011 → 22.865 (-0.63%) | 29.182 → 28.276 (-3.10%) | 17 |

| Host and task | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| macOS 15 GIF animation | 1.158 → 1.202 (+3.71%) | 1.569 → 1.600 (+1.97%) | 13 |
| macOS 15 Animated WebP animation | 7.617 → 7.111 (-6.64%) | 9.752 → 18.215 (+86.79%) | 13 |
| macOS 15 APNG animation | 19.525 → 19.705 (+0.92%) | 27.041 → 24.718 (-8.59%) | 16 |
| macOS 15 JPEG XL thumbnail | 21.597 → 21.986 (+1.80%) | 26.734 → 27.063 (+1.23%) | 16 |
| macOS 15 all animation cases | 5.564 → 5.522 (-0.77%) | — | — |
| macOS 15 all photo cases | 38.694 → 38.588 (-0.27%) | — | — |
| macOS 15 all thumbnail cases | 11.111 → 11.432 (+2.88%) | — | — |
| macOS 26 GIF animation | 1.086 → 1.063 (-2.13%) | 1.903 → 2.730 (+43.50%) | 16 |
| macOS 26 Animated WebP animation | 5.200 → 5.441 (+4.64%) | 6.786 → 7.316 (+7.81%) | 14 |
| macOS 26 APNG animation | 22.131 → 22.136 (+0.02%) | 30.741 → 46.313 (+50.65%) | 14 |
| macOS 26 JPEG XL thumbnail | 16.902 → 17.818 (+5.42%) | 24.163 → 25.084 (+3.81%) | 14 |
| macOS 26 all animation cases | 4.999 → 5.040 (+0.80%) | — | — |
| macOS 26 all photo cases | 40.801 → 43.225 (+5.94%) | — | — |
| macOS 26 all thumbnail cases | 9.724 → 9.918 (+1.99%) | — | — |

### Independent Apple runs

The [earlier comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53033077273) used the [candidate before the Sigma DNG adjustment](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/c0911e01b8006d645b081deb47f0da38b5db6e3211908c5efa4e5f5767d8415a). The final rows come from the same jobs as the main results above. Both used the same 1.7.3 comparison build recipe and input list. The per-file verification values agree between runs. The earlier run measures repeatability and is excluded from the final figures. [Earlier measurements](stage79-recheck.json).

| System | First GIF frame, ms | Complete GIF, ms | Isolated first thumbnail, ms | Provider first thumbnail, ms | Six requests, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 earlier | 1.735 → 1.530 (-11.82%) | 5.288 → 4.929 (-6.80%) | 8.785 → 8.647 (-1.58%) | 8.328 → 7.873 (-5.47%) | 23.170 → 21.558 (-6.96%) |
| macOS 15 final | 1.428 → 1.277 (-10.56%) | 4.460 → 4.142 (-7.12%) | 7.100 → 6.933 (-2.35%) | 7.925 → 7.470 (-5.74%) | 22.038 → 20.403 (-7.42%) |
| macOS 26 earlier | 1.622 → 1.428 (-11.98%) | 5.557 → 4.968 (-10.59%) | 7.701 → 7.475 (-2.94%) | 10.190 → 9.480 (-6.97%) | 28.491 → 26.215 (-7.99%) |
| macOS 26 final | 1.331 → 1.194 (-10.34%) | 4.409 → 4.080 (-7.46%) | 8.703 → 8.451 (-2.90%) | 7.864 → 7.419 (-5.65%) | 21.611 → 20.313 (-6.01%) |

### File-by-file changes in elapsed time

Each file has equal weight. Divide each new median by the old median and subtract one. For the six-request sequence each trial contributes the sum of six times. Percentiles use linear interpolation. Negative values indicate less time.

| System | Workload | Faster files | 25th percentile | Median | 75th percentile |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 final | GIF first frame | 22 / 24 | -16.19% | -9.15% | -5.30% |
| macOS 15 final | GIF full loop | 23 / 24 | -8.77% | -7.49% | -4.69% |
| macOS 15 final | Six thumbnail requests | 30 / 40 | -11.37% | -7.84% | -0.29% |
| macOS 15 final | Isolated first thumbnail | 26 / 40 | -5.14% | -0.85% | +0.45% |
| macOS 26 final | GIF first frame | 23 / 24 | -13.08% | -11.04% | -6.14% |
| macOS 26 final | GIF full loop | 24 / 24 | -9.58% | -5.53% | -3.52% |
| macOS 26 final | Six thumbnail requests | 32 / 40 | -10.76% | -6.05% | -1.13% |
| macOS 26 final | Isolated first thumbnail | 27 / 40 | -6.86% | -1.45% | +1.39% |

### Isolated first request

The [fresh-process test](../tools/stage78_first.py) made one 256 px request in each new [native worker](../tools/stage78_first.cpp). Timing begins inside the process before opening the file. It excludes executable launch, Finder scheduling and display. Each version ran eight times per file in balanced order. The result includes file access and decoding, with no previous thumbnails in the process. The operating system may have cached file bytes. The two versions agreed on the dimensions, alpha and pixel digest of every pair. The [same test](../tools/stage78_first.py) compared eight cached sizes with fresh stream decodes byte for byte. See the [per-file measurements](stage79-first.json).

The figures use the geometric mean of per-file medians. The 95th percentile pools all observations in each row. This set contains HEIC, JPEG XL, animated WebP and APNG.

| System and input | Files | First request, ms | p95, ms | Faster file medians |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 HEIC | 8 | 53.369 → 53.587 (+0.41%) | 904.066 → 932.549 (+3.15%) | 4 |
| macOS 15 JXL | 8 | 144.212 → 143.669 (-0.38%) | 428.848 → 401.213 (-6.44%) | 3 |
| macOS 15 WEBP | 12 | 2.369 → 2.192 (-7.48%) | 5.059 → 4.852 (-4.09%) | 12 |
| macOS 15 APNG | 12 | 0.745 → 0.744 (-0.19%) | 0.965 → 1.568 (+62.49%) | 7 |
| macOS 15 ALL | 40 | 7.100 → 6.933 (-2.35%) | 448.782 → 469.090 (+4.53%) | 26 |
| macOS 26 HEIC | 8 | 60.037 → 59.747 (-0.48%) | 1105.383 → 1068.043 (-3.38%) | 6 |
| macOS 26 JXL | 8 | 170.662 → 171.847 (+0.69%) | 502.586 → 492.807 (-1.95%) | 4 |
| macOS 26 WEBP | 12 | 3.791 → 3.424 (-9.68%) | 8.163 → 7.530 (-7.75%) | 11 |
| macOS 26 APNG | 12 | 0.758 → 0.760 (+0.23%) | 1.155 → 1.513 (+31.01%) | 6 |
| macOS 26 ALL | 40 | 8.703 → 8.451 (-2.90%) | 502.586 → 494.742 (-1.56%) | 27 |

## Apple file provider and viewer on original files

The [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773255) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773193) jobs launched a fresh native helper for each input, build and trial in balanced order. The [probe](../tools/stage76_mac.cpp) calls the same file provider as the Quick Look extension. It times 256 px, an immediate repeat, then 96, 128, 512 and 1,024 px. File reads are included. The operating system file cache was not flushed. Finder, extension start-up and physical scanout are outside these numbers. Each animation then goes through the viewer with native row packing. Timing includes preparing and advancing one entire loop, excluding scheduled sleeps and verification. All six thumbnails and every displayed frame and delay contribute to the digest.

The [input selector](../tools/stage76_mac.py) checks lengths and SHA-256 on the 40 public inputs. The table uses geometric means of four-trial per-file medians in ms. The p95 column pools all first requests in the row. Peak resident memory in MiB covers the entire process for that file. [Per-file results](stage79-provider.json) include all timed sizes.

| Host | Public files | First 256 px, ms | First p95, ms | Repeat, ms | First frame, ms | Loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 8 HEIC | 62.104 → 62.565 (+0.7%) | 1480.210 → 1163.086 (-21.4%) | 24.749 → 25.267 (+2.1%) | — | — | 123.3 → 121.3 (-1.6%) |
| macOS 15 | 8 JPEG XL | 179.387 → 175.162 (-2.4%) | 715.871 → 543.698 (-24.1%) | 0.264 → 0.249 (-5.8%) | — | — | 73.2 → 73.4 (+0.4%) |
| macOS 15 | 12 WebP | 2.534 → 2.260 (-10.8%) | 5.111 → 4.876 (-4.6%) | 0.086 → 0.063 (-27.1%) | 7.043 → 6.629 (-5.9%) | 49.389 → 48.196 (-2.4%) | 26.0 → 25.7 (-1.2%) |
| macOS 15 | 12 APNG | 0.785 → 0.731 (-6.9%) | 1.588 → 1.031 (-35.1%) | 0.033 → 0.031 (-6.5%) | 39.120 → 38.344 (-2.0%) | 39.767 → 38.953 (-2.0%) | 20.5 → 20.4 (-0.3%) |
| macOS 26 | 8 HEIC | 59.422 → 57.472 (-3.3%) | 1169.446 → 1114.216 (-4.7%) | 23.917 → 23.666 (-1.0%) | — | — | 102.5 → 102.5 (+0.0%) |
| macOS 26 | 8 JPEG XL | 178.707 → 182.968 (+2.4%) | 581.567 → 536.684 (-7.7%) | 0.314 → 0.302 (-3.6%) | — | — | 70.6 → 70.7 (+0.2%) |
| macOS 26 | 12 WebP | 2.457 → 2.079 (-15.4%) | 7.028 → 4.270 (-39.2%) | 0.094 → 0.078 (-16.9%) | 6.562 → 6.442 (-1.8%) | 45.461 → 44.137 (-2.9%) | 21.7 → 21.6 (-0.1%) |
| macOS 26 | 12 APNG | 0.815 → 0.798 (-2.0%) | 1.613 → 1.475 (-8.6%) | 0.036 → 0.039 (+8.1%) | 40.150 → 40.896 (+1.9%) | 40.829 → 41.595 (+1.9%) | 21.4 → 21.4 (-0.1%) |

### Fixed inputs in the same file provider

The four CPV-2 inputs were generated in a separate process and used as files in the same test. A new helper was launched for each trial. Values are medians.

| Host | Input | First 256 px, ms | Immediate repeat, ms | Whole loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | HEIC | 82.546 → 82.836 (+0.4%) | 0.106 → 0.102 (-3.8%) | — | 103.7 → 108.9 (+5.0%) |
| macOS 15 | JPEG XL | 32.647 → 20.224 (-38.1%) | 0.242 → 0.136 (-44.0%) | — | 63.4 → 53.1 (-16.2%) |
| macOS 15 | WebP | 3.018 → 3.065 (+1.6%) | 1.705 → 1.645 (-3.5%) | 4.029 → 3.427 (-14.9%) | 57.4 → 57.4 (+0.0%) |
| macOS 15 | APNG | 5.452 → 5.512 (+1.1%) | 0.130 → 0.144 (+11.1%) | 20.674 → 21.308 (+3.1%) | 40.5 → 40.5 (+0.0%) |
| macOS 26 | HEIC | 51.605 → 54.218 (+5.1%) | 0.080 → 0.084 (+5.7%) | — | 57.2 → 57.1 (-0.1%) |
| macOS 26 | JPEG XL | 15.285 → 14.728 (-3.6%) | 0.127 → 0.117 (-7.9%) | — | 29.6 → 29.5 (-0.1%) |
| macOS 26 | WebP | 2.376 → 2.390 (+0.6%) | 1.340 → 1.321 (-1.4%) | 2.566 → 2.550 (-0.6%) | 58.4 → 58.3 (-0.0%) |
| macOS 26 | APNG | 3.880 → 3.937 (+1.5%) | 0.045 → 0.045 (-0.6%) | 13.534 → 13.246 (-2.1%) | 40.9 → 40.9 (+0.0%) |

### Multiple sizes from one original

| Host and format | Files | First 256 px, ms | First p95, ms | Repeat, ms | Four other sizes, ms | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 JXL | 8 | 179.387 → 175.162 (-2.35%) | 715.871 → 543.698 (-24.05%) | 0.264 → 0.249 (-5.80%) | 219.304 → 216.623 (-1.22%) | 73.191 → 73.449 (+0.35%) |
| macOS 15 HEIC | 8 | 62.104 → 62.565 (+0.74%) | 1480.210 → 1163.086 (-21.42%) | 24.749 → 25.267 (+2.09%) | 1049.025 → 1018.134 (-2.94%) | 123.310 → 121.287 (-1.64%) |
| macOS 15 APNG | 12 | 0.785 → 0.731 (-6.92%) | 1.588 → 1.031 (-35.08%) | 0.033 → 0.031 (-6.54%) | 0.247 → 0.169 (-31.41%) | 20.457 → 20.402 (-0.27%) |
| macOS 15 WEBP | 12 | 2.534 → 2.260 (-10.81%) | 5.111 → 4.876 (-4.58%) | 0.086 → 0.063 (-27.09%) | 0.602 → 0.605 (+0.50%) | 25.980 → 25.678 (-1.16%) |
| macOS 26 JXL | 8 | 178.707 → 182.968 (+2.38%) | 581.567 → 536.684 (-7.72%) | 0.314 → 0.302 (-3.59%) | 222.407 → 225.712 (+1.49%) | 70.616 → 70.742 (+0.18%) |
| macOS 26 HEIC | 8 | 59.422 → 57.472 (-3.28%) | 1169.446 → 1114.216 (-4.72%) | 23.917 → 23.666 (-1.05%) | 909.114 → 864.428 (-4.92%) | 102.527 → 102.533 (+0.01%) |
| macOS 26 APNG | 12 | 0.815 → 0.798 (-2.00%) | 1.613 → 1.475 (-8.58%) | 0.036 → 0.039 (+8.08%) | 0.266 → 0.194 (-27.15%) | 21.446 → 21.433 (-0.06%) |
| macOS 26 WEBP | 12 | 2.457 → 2.079 (-15.40%) | 7.028 → 4.270 (-39.24%) | 0.094 → 0.078 (-16.93%) | 0.620 → 0.649 (+4.53%) | 21.662 → 21.636 (-0.12%) |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.7.3 and B is 1.7.4. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage79-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773255)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 16.234 → 16.671 (+2.7%) | 15.571 → 16.478 (+5.8%) | 22.527 → 17.882 (-20.6%) | 4 |
| PNG | 32.971 → 38.901 (+18.0%) | 34.321 → 33.701 (-1.8%) | 51.301 → 41.737 (-18.6%) | 5 |
| WebP | 89.645 → 88.842 (-0.9%) | 83.947 → 84.759 (+1.0%) | 105.919 → 96.166 (-9.2%) | 3 |
| HEIC | 73.762 → 75.490 (+2.3%) | 73.606 → 74.166 (+0.8%) | 90.240 → 83.548 (-7.4%) | 3 |
| AVIF | 93.864 → 93.664 (-0.2%) | 94.558 → 94.873 (+0.3%) | 109.770 → 107.365 (-2.2%) | 4 |
| JPEG XL | 25.587 → 24.580 (-3.9%) | 24.665 → 24.413 (-1.0%) | 29.568 → 31.859 (+7.7%) | 5 |
| GIF | 0.330 → 0.304 (-8.1%) | 0.100 → 0.105 (+5.8%) | 0.172 → 0.165 (-3.5%) | 2 |
| Animated WebP | 2.618 → 2.552 (-2.5%) | 2.528 → 2.465 (-2.5%) | 3.378 → 3.105 (-8.1%) | 4 |
| APNG | 5.241 → 4.987 (-4.9%) | 4.912 → 5.200 (+5.9%) | 5.708 → 7.042 (+23.4%) | 2 |
| BMP | 5.484 → 5.216 (-4.9%) | 4.792 → 4.737 (-1.1%) | 5.738 → 5.335 (-7.0%) | 5 |
| **Geometric mean** | 13.566 → 13.505 (-0.5%) | 11.640 → 11.786 (+1.3%) | 15.250 → 14.446 (-5.3%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773193)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 14.592 → 14.443 (-1.0%) | 13.937 → 14.599 (+4.8%) | 17.140 → 15.933 (-7.0%) | 2 |
| PNG | 30.157 → 31.015 (+2.8%) | 30.243 → 30.741 (+1.6%) | 35.204 → 34.360 (-2.4%) | 3 |
| WebP | 71.557 → 64.782 (-9.5%) | 67.071 → 61.468 (-8.4%) | 76.201 → 72.973 (-4.2%) | 8 |
| HEIC | 57.081 → 54.660 (-4.2%) | 47.967 → 47.330 (-1.3%) | 61.176 → 52.525 (-14.1%) | 6 |
| AVIF | 78.724 → 77.015 (-2.2%) | 73.962 → 73.259 (-1.0%) | 97.874 → 81.559 (-16.7%) | 4 |
| JPEG XL | 16.042 → 14.401 (-10.2%) | 13.944 → 13.977 (+0.2%) | 20.249 → 17.101 (-15.5%) | 7 |
| GIF | 0.147 → 0.142 (-3.2%) | 0.090 → 0.092 (+2.5%) | 0.103 → 0.104 (+1.0%) | 2 |
| Animated WebP | 1.390 → 1.345 (-3.2%) | 1.151 → 1.117 (-2.9%) | 1.393 → 1.379 (-1.1%) | 4 |
| APNG | 3.921 → 3.843 (-2.0%) | 3.848 → 3.909 (+1.6%) | 4.774 → 4.644 (-2.7%) | 5 |
| BMP | 2.939 → 2.974 (+1.2%) | 2.784 → 2.839 (+2.0%) | 4.050 → 3.428 (-15.3%) | 6 |
| **Geometric mean** | 9.393 → 9.090 (-3.2%) | 8.298 → 8.286 (-0.1%) | 10.444 → 9.603 (-8.0%) | |

## Retained images on Apple silicon

The [surface probe](../tools/stage58_surface.cpp) opens three stills and three generated animations. For animations it keeps all 12 published pictures alive until the player has been released, then checks them. Each version ran in eight processes, alternating ABBA BAAB twice. Every process ran one warm-up and five timed iterations per input. The [individual results](stage79-held.json) separate decoding, advancing and creating Core Graphics images. Totals exclude verification and display delays. Component medians need not add up to the median total.

| System | Input | Decode, ms | Advance and publish, ms | Total median, ms | Total p95, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | JPEG | 34.940 → 34.303 (-1.82%) | — | 34.940 → 34.303 (-1.82%) | 52.134 → 44.574 (-14.50%) |
| macOS 15 | PNG | 37.705 → 39.651 (+5.16%) | — | 37.705 → 39.651 (+5.16%) | 50.816 → 53.034 (+4.36%) |
| macOS 15 | WebP | 82.885 → 86.241 (+4.05%) | — | 82.885 → 86.241 (+4.05%) | 102.254 → 108.208 (+5.82%) |
| macOS 15 | GIF | 1.723 → 1.933 (+12.24%) | 0.026 → 0.027 (+4.01%) | 1.751 → 1.995 (+13.90%) | 3.396 → 2.988 (-12.02%) |
| macOS 15 | Animated WebP | 3.749 → 3.454 (-7.86%) | 9.449 → 9.036 (-4.37%) | 13.393 → 12.613 (-5.83%) | 29.626 → 18.303 (-38.22%) |
| macOS 15 | APNG | 20.285 → 18.703 (-7.80%) | 9.327 → 9.114 (-2.28%) | 29.777 → 28.261 (-5.09%) | 42.057 → 35.918 (-14.60%) |
| macOS 26 | JPEG | 37.184 → 36.686 (-1.34%) | — | 37.184 → 36.686 (-1.34%) | 43.737 → 42.427 (-3.00%) |
| macOS 26 | PNG | 35.129 → 36.849 (+4.90%) | — | 35.129 → 36.849 (+4.90%) | 48.020 → 50.375 (+4.90%) |
| macOS 26 | WebP | 76.854 → 75.872 (-1.28%) | — | 76.854 → 75.872 (-1.28%) | 113.568 → 85.208 (-24.97%) |
| macOS 26 | GIF | 1.089 → 1.045 (-4.06%) | 0.045 → 0.031 (-30.83%) | 1.127 → 1.082 (-4.04%) | 2.843 → 1.664 (-41.49%) |
| macOS 26 | Animated WebP | 3.158 → 3.267 (+3.46%) | 5.431 → 5.154 (-5.09%) | 8.646 → 8.692 (+0.53%) | 11.468 → 11.007 (-4.02%) |
| macOS 26 | APNG | 19.351 → 18.914 (-2.26%) | 5.299 → 5.202 (-1.83%) | 24.960 → 23.870 (-4.36%) | 35.253 → 32.095 (-8.96%) |

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage79-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773255) | GIF | 1.867 → 1.532 (-18.0%) | 3.146 → 2.249 (-28.5%) | 0.038 → 0.035 (-7.4%) | 5 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773255) | WebP | 7.650 → 8.130 (+6.3%) | 13.619 → 11.975 (-12.1%) | 4.304 → 4.519 (+5.0%) | 3 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773255) | APNG | 21.011 → 25.760 (+22.6%) | 27.053 → 37.298 (+37.9%) | 4.348 → 5.400 (+24.2%) | 1 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773193) | GIF | 1.102 → 1.042 (-5.4%) | 1.693 → 1.468 (-13.3%) | 0.048 → 0.048 (-1.0%) | 5 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773193) | WebP | 6.093 → 5.669 (-7.0%) | 8.353 → 10.409 (+24.6%) | 3.304 → 3.149 (-4.7%) | 3 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773193) | APNG | 20.837 → 21.708 (+4.2%) | 30.345 → 30.040 (-1.0%) | 3.284 → 3.496 (+6.4%) | 4 |

## Viewer launch and focused timing

The [launch test](../tools/stage25_startup.py) opens the same generated 1920 × 1080 BMP in a fresh viewer process each time. Each job records the first launch of 1.7.3 and 1.7.4, then alternates them in five blocks of old, new, new, old. Windows measures the time to the window title containing the file name. The macOS measurement includes the full application self-test and exit. These are different operations. Compare versions only within a row. The first invocation can benefit from filesystem caching and is a single observation. [All launches](stage79-startup.json) are in milliseconds.

| Host | First, ms | Subsequent median, ms | Subsequent maximum, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 85.42 → 88.76 (+3.91%) | 80.24 → 85.31 (+6.33%) | 94.15 → 91.40 (-2.92%) |
| Windows ARM64 | 60.91 → 55.17 (-9.42%) | 49.81 → 50.03 (+0.45%) | 53.75 → 54.31 (+1.03%) |
| macOS 15 arm64 | 485.67 → 265.44 (-45.35%) | 246.13 → 202.07 (-17.90%) | 306.35 → 274.63 (-10.35%) |
| macOS 26 arm64 | 974.76 → 410.63 (-57.87%) | 735.49 → 629.15 (-14.46%) | 1101.78 → 896.47 (-18.63%) |

The [focused decoder test](../tests/stage33_focus.cpp) ran twice per build. Each entry is the mean of the two process medians in milliseconds. Each workload produced one fingerprint across versions and architectures. [Inputs and fingerprints](stage79-repeat.json) accompany the table.

| Host | PNG thumbnail | HEIC thumbnail | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 58.229 → 64.769 (+11.23%) | 125.678 → 125.621 (-0.05%) | 3.120 → 3.462 (+10.95%) | 15.311 → 15.106 (-1.34%) | 29.498 → 29.378 (-0.40%) |
| Windows ARM64 | 61.828 → 62.876 (+1.69%) | 99.195 → 98.583 (-0.62%) | 1.499 → 1.529 (+2.01%) | 6.112 → 5.384 (-11.91%) | 22.806 → 23.061 (+1.12%) |
| macOS 15 arm64 | 40.180 → 38.949 (-3.06%) | 110.331 → 91.725 (-16.86%) | 1.902 → 1.307 (-31.26%) | 10.256 → 10.104 (-1.48%) | 22.304 → 23.497 (+5.35%) |
| macOS 26 arm64 | 32.502 → 34.119 (+4.97%) | 50.960 → 53.924 (+5.82%) | 0.717 → 0.814 (+13.40%) | 3.053 → 3.305 (+8.23%) | 14.786 → 16.602 (+12.29%) |

## Release checks

The final jobs tested the [same source revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/18beb15647dd064027fa3c442ce6219620a81fd1662035835ddf160d877dfafc) including the Sigma fp L adjustment. The earlier independent timings above are labelled separately.

* The [Linux x64 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773211) and [ARM64 Clang replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53041952286) ran eleven suites each with AddressSanitizer and UndefinedBehaviorSanitizer. All 22 completed with no errors. The original serial GCC ARM64 run reached its time limit. The replacement checked out the same verified commit, used three parallel test workers and disabled the separate LeakSanitizer pass. The results cover RAW, DNG, thumbnails, GIF and animation.
* [Windows AMD64 and ARM64, Linux x64 and ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773224), [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773255) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773193) ran 1,360 CTest invocations without failures or skips. Counts by host are Windows x64 (AMD64) 230, Windows ARM64 230, macOS 15 arm64 226, Linux x64 224, Linux ARM64 224, macOS 26 arm64 226. Linux validates the shared code. It has no release package.
* [The four animation shards](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773188), [the two full Windows checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773267) and the two Apple jobs each covered 681 GIF, 651 animated WebP and 532 APNG files. Each system checked 1,864 loops with 112,439 frames plus five thumbnail sizes, as well as the previous raster and regional checks. These sets overlap. Counts refer to separate tests.
* [Vector and animation checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773237) matched 1,443 recorded results and 111 SVGA controls.
* [The 2,736-file public regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773271) reproduced 2,410 recorded outcomes in the first pass. [The replay ledger](stage79-public-rechecks.csv) records the 326 remaining inputs, lengths, SHA-256 identifiers and mirror results. Rechecks brought the total to 2,651. The 85 missing originals were unavailable from the source and verified mirrors. They remain untested in this run. Reproduced outcomes include expected refusals.
* [Windows source kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53036773213) and the Apple jobs also compiled independently exported sources. [Installer lifecycle tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53040839572) covered installation of 1.7.3, upgrade to 1.7.4 and removal on four hosts. The Windows checks include Explorer registration. The Apple package includes the viewer and Quick Look extension. The public release contains three installers and three architecture-specific source kits only.

Windows packages are unsigned. The macOS application and Quick Look extension are ad hoc signed. The installer has no Developer ID signature or Apple notarization. The Windows ARM64 host does not measure a physical Snapdragon laptop. Apple measurements use virtual Apple silicon hosts. Manual interaction on individual devices remains outside these automated checks.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.7.4) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53043247334)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.7.3 and skipped the update from 1.7.4.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.7.4-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.4/ClassicPhotoViewer-1.7.4-Windows-ARM64-source.zip) | 1965596 | `0d841a3004711a3d2c408539f0e4f0a7e4ec5b4f7a91f2c516234a7235bbef52` |
| [ClassicPhotoViewer-1.7.4-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.4/ClassicPhotoViewer-1.7.4-Windows-x64-AMD64-source.zip) | 1966255 | `ef6e98cecc87e6d8379870438e0f72ed4ba0b556f5aa90840d1f154d679860ef` |
| [ClassicPhotoViewer-1.7.4-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.4/ClassicPhotoViewer-1.7.4-macOS-Apple-silicon-arm64-source.zip) | 1821092 | `ae7f18a5820cf408c530327abfb297930fc1832669a6de37232b227237546377` |
| [ClassicPhotoViewer-1.7.4-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.4/ClassicPhotoViewer-1.7.4-macOS-Apple-silicon-arm64.pkg) | 6275357 | `d45b2828e69e6c9ab183d11b1e2bad3ffc9095f914b7be94887f05013ae7341a` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.4/ClassicPhotoViewerSetup-arm64.exe) | 13790208 | `3edb9a43e81396a63492cc4387a78a68cc892d8cd0302087176037028abba6d3` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.4/ClassicPhotoViewerSetup.exe) | 14491136 | `466248b8ebab6aec5d8a0c98e2cead6f5651250f4ee0982e2af3b155806c7d15` |
