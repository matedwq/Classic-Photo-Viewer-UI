# Stage 80 · Classic Photo Viewer UI 1.7.5

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.7.5) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage80-1.7.5) · [Roadmap](ROADMAP_AFTER_1.7.0.md) · [Previous measurements](STAGE_79.md)

## RAW development

Windows x64 (AMD64), Windows ARM64 and Apple silicon share the same C++23 sensor and colour pipeline. This release improves rendering of supported cameras. It adds no new file associations, external runtime libraries or system codecs.

* The [Bayer and X-Trans interpolator](../src/raw.cpp) uses measured green samples to guide red and blue interpolation across strong edges. With X-Trans it selects nearby samples on the same side of a step when the colour signal supports that choice. Textures and unclear edges keep the original fallback. The measured colour at each ordinary photosite is preserved.
* [DNG processing](../src/dng.cpp) accepts lists of defective points and rectangles with a combined limit of 65,536 sites before deduplication. Bracketing samples are weighted by distance and local variation. The correction never uses another repaired site as an input. Constant defects can use more distant samples if every immediate neighbour is bad. The search extends up to 32 photosites. Unresolved sites keep their input value.
* An explicit AsShotNeutral takes priority. With an AsShotWhiteXY value the renderer derives the camera neutral from the scene white, analog balance and matrices at the estimated illuminant. A mismatched calibration signature disables the individual body correction. A valid BaselineExposureOffset contributes to the bounded exposure adjustment.
* For a single clipped channel, the renderer uses the two remaining channels only when they agree after white balance. It reduces correction as the other channels approach saturation. The full render and supported reduced sensor paths share this rule. Embedded JPEGs retain their camera rendering.
* Lens correction evaluates the radius from bounded sensor coordinates and performs both bilinear interpolation steps in double precision before converting to float. The Sigma fp L capture previously had matching sensor samples but different Windows and Apple display fingerprints. The new renderer agreed on all four hosts.
* The [SSE2 and NEON path](../src/raw_bayer.hpp) works on four adjacent Bayer pairs. Reflected borders, unusual geometries and blocks requiring highlight recovery can take the scalar path. The [native tests](../tests/stage80_tests.cpp) compare scalar and automatic BGRA bytes on 960 combinations of CFA phase, orientation, crop, width and sample depth. They also check invalid geometry, white point, calibration, clipping, clustered defects and direction-dependent colour interpolation.

## RAW performance

The first [camera run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53098397961) showed longer full-resolution development on macOS 15 (+11.25%) and macOS 26 (+9.55%). This prompted the SIMD work. The [final run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426272) compares the optimized build with 1.7.4 from the same job on each host.

| Host | Full sensor image, ms | 256 px thumbnail, ms | Full image, scalar control to SIMD, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 256.654 → 170.781 (-33.46%) | 13.872 → 13.781 (-0.65%) | 281.412 → 170.781 (-39.31%) |
| Windows ARM64 | 214.101 → 159.542 (-25.48%) | 20.115 → 20.014 (-0.50%) | 223.284 → 159.542 (-28.55%) |
| macOS 15 arm64 | 270.806 → 214.059 (-20.95%) | 16.236 → 16.608 (+2.29%) | 292.933 → 214.059 (-26.93%) |
| macOS 26 arm64 | 313.385 → 240.686 (-23.20%) | 18.002 → 18.092 (+0.50%) | 340.842 → 240.686 (-29.38%) |

The [driver](../tools/stage80_cameras.py) verified the lengths and SHA-256 digests of [49 public captures](stage80-camera-inputs.jsonl) on every host. It measured old, new, new, old in separate processes, then ran a scalar output check. Each result is the geometric mean of per-file mean times, in milliseconds. A negative percentage means less time. The scalar column is a single control run per file, outside the balanced comparison. Timings cover the native calls after loading the file into memory. They exclude process startup, file transfer and screen presentation. [Individual measurements](stage80-camera-comparison.csv) include bytes requested by the seekable thumbnail reader.

Every file produced the same dimensions in both versions. The 256 px results and bytes requested agreed with the previous release. On each host both repetitions agreed with the scalar image and thumbnail fingerprints. The jobs also verified 96, 128, 256, 512 and 1,024 px requests for 22 inputs per host. All 49 display and thumbnail hashes also agree between the four hosts.

Full development took less time on 39 of 49 inputs on Windows x64, 41 on Windows ARM64, 41 on macOS 15 and 42 on macOS 26. The speedup comes mainly from Bayer images. The X-Trans path does more work on high-contrast edges. For example, the Fujifilm X-T5 took 7.9% longer on Windows x64, 17.5% longer on macOS 15 and 31.8% longer on macOS 26. The Nikon sRAW sample retained-2227 took 57.4% longer on macOS 15. The three GoPro GPR thumbnails took 6.2%, 3.9%, 4.3% and 18.6% longer in the same host order as the table. Each subgroup has few observations.

CPV-2 measures a different workload. Overall scores rose 0.88% on Windows x64, 0.57% on Windows ARM64 and 1.32% on macOS 26. On macOS 15 the overall score fell 0.16%. Its thumbnail score rose 15.44% while the animation score fell 14.21%. In that job the two 1.7.4 animation scores themselves varied from 142,307 to 176,469. The 32 alternating pairs on macOS 15 showed changes of +1.08% in GIF time, −0.97% in WebP and −1.95% in APNG. Across the separate 72 real animations the loop time fell from 28.754 to 28.645 ms on macOS 15 and from 18.866 to 18.787 ms on macOS 26. These samples do not establish a general change in playback speed.

## Independent RAW checks

* The [sensor inventory](stage80-sensors.csv) contains 530 records. All 522 accessible captures representing 521 distinct input hashes produced a full image and a native thumbnail. The eight other sources were unavailable again. No smaller preview was counted as sensor development. [Five-size stream checks](stage80-raw-thumbnails.csv) cover 131 captures and 655 requests.
* The paired Linux checks compared the development pipeline before and after vectorization on the same bytes. All 522 displayed images and corresponding thumbnails matched between those builds, including all five sizes on the subset. Relative to 1.7.4, 440 full images and 30 256 px thumbnails changed. These changes include deliberate differences in interpolation and defect correction. All 655 requests in the separate five-size subset retained their prior pixels. The byte counts requested for all 522 default thumbnails matched 1.7.4.
* 513 raw sample buffers matched the previous release exactly. All 9 differences were checked against camera defect instructions. The [repair audit](stage80-repairs.csv) includes an unchanged monochrome control. For each file a second in-memory decode omitted the defect opcode. For a linearized input we also isolated the sensor codes and applied its original lookup table after defect correction. An independent check enumerated the affected locations and recalculated each replacement from the original uncorrected sites. It checked that other samples stayed untouched. The comparison counts include masked margins outside the final crop.
* The DJI FC220 supplied 2,169 listed sites. Canon PowerShot A540 and ELPH 160 CHDK files carried optional constant-value repair instructions. Four Leica Q3 43 and SL3 records changed only outside the final crop compared with 1.7.4. Independent sensor reference coverage varies by camera and is recorded in the [previous survey](STAGE_79.md).
* An [additional panel](stage80-additional.csv) used 57 other public files with distinct hashes from the retained stage 60 corpus. All 32 RAW, 16 CRW, seven CR2, one MDC and one MOS opened and produced a 256 px thumbnail. Automatic and scalar fingerprints agreed for each pair. Together the two inventories cover 578 distinct RAW file hashes.
* The [analytic scene generator](../tools/stage80_edges.cpp) evaluated all four Bayer and 36 X-Trans phase offsets at depths from 10 to 16 bits. It compared each reconstructed RGB channel with a neutral target, excluding a two-pixel border. On vertical and horizontal steps, summed squared error fell to zero for Bayer and by 53.09% for X-Trans. Diagonal error fell by 8.80% and 15.45%, respectively. Ramp error was unchanged. See the [five scenes](stage80-edges.csv). These results describe those targets only.
* The [colour chart comparison](../tests/stage69_dng.py) evaluated 16 generated DNGs, 384 patches and 903,168 interior RGB channel values. Mean absolute error was 0.01042 on the 8-bit scale and the maximum was one step.

## Colour and HDR

Offline comparison tools use independent writers and reference transforms where available. None are linked into the viewer, thumbnail provider or benchmark. These comparisons used the scalar development build before the Bayer optimization. The final platform checks repeated the native colour tests and the scalar comparisons. The 16 DNG chart cases also ran against the final vectorized core with the same error bounds.

* ICC v2 and v4 tests covered nine RGB profiles from Adobe-compatible RGB, Display P3, ProPhoto and Rec. 2020. Each used 65,536 samples. Maximum error against the independent transform was one 8-bit step. Alpha matched. On the standard Ghostscript CMYK profile, the 65,536-colour comparison to Little CMS without black point compensation had mean absolute error 0.113 and maximum two in media-relative mode. Perceptual and saturation intents had mean 8.442 and maximum 33. Print proofing remains limited.
* [Transfer tests](../tests/stage60_tests.cpp) compare PQ and HLG at 8, 10 and 12 bits with scalar conversion, including limited and full range. [Gain-map tests](../tests/stage61_tests.cpp) exercise metadata and arithmetic. The [headroom comparison](../tools/stage61_reference.cpp) verified three real gain-map JPEGs and five supported enhanced JPEG XT images at full range and 1, 1.25, 2, 4 and 8 times reference white. Linear float values and display output matched scalar processing byte for byte. [Per-file results](stage80-hdr.json) distinguish enhanced output from SDR. All 63 JPEG XT base images and thumbnails passed.
* JPEG XR passed 1,300 existing image and thumbnail cases, plus [51 cases](../tests/stage69_jxr.py) for 16-bit CMYK, CMYKA and floating-point alpha. JPEG 2000 passed 100 JP2 and 100 J2K cases. The [HTJ2K comparison](../tests/p522_htj2k_oracle.py) matched all 192 lossless examples per container. Each of JHC and JPH had 28 one-step differences among 2,026,734 lossy values. At 675 endpoints the viewer produced 255 and the comparison decoder returned zero. Of those input values, 674 were at maximum and one was one below maximum. This is unchanged.
* The [OpenEXR checks](../tests/p62_hdr_oracle.py) covered 32 images with thumbnails per compression mode for B44, B44A, DWAA and DWAB. The maximum difference was one display step. Deep ordering, premultiplied alpha, named layers and ACES white adaptation passed.

No calibrated physical panel was available. The comparisons check the computed pixels. Camera-specific colour, proprietary compression and unsupported DNG opcodes remain limitations. Clipped detail in multiple channels cannot be recovered from these samples. JPEG XT enhancement coverage is partial. No universal support for every camera or HDR profile is claimed.

## Performance

The [scores](stage80-scores.csv) average the two ABBA runs of each version. The [28 individual cases](stage80-performance.csv) include GPix/s, the mean of process medians and the mean of p95 timings. The scalar control checks dispatch separately. Benchmarks generate their inputs in memory before timing. Hosted runners have variable load. Small changes in either direction can reflect scheduling. The data describe these machines and do not guarantee equal changes on other CPUs.

| Host and CPU | Photo score | Thumbnail score | Animation score | Overall score | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) · INTEL(R) XEON(R) PLATINUM 8573C | 15825.4 → 15923.5 (+0.62%) | 29714.2 → 30332.3 (+2.08%) | 99661.3 → 101315.3 (+1.66%) | 20257.4 → 20435.6 (+0.88%) | 538.5 → 538.5 (-0.00%) |
| Windows ARM64 · Cobalt 100 | 28722.9 → 28853.0 (+0.45%) | 38746.3 → 39365.2 (+1.60%) | 203449.0 → 204512.1 (+0.52%) | 35995.7 → 36201.7 (+0.57%) | 544.5 → 544.6 (+0.01%) |
| macOS 15 arm64 · Apple M1 (Virtual) | 32624.2 → 32584.0 (-0.12%) | 41938.7 → 48414.1 (+15.44%) | 159387.8 → 136733.9 (-14.21%) | 39174.5 → 39110.0 (-0.16%) | 812.1 → 774.5 (-4.63%) |
| macOS 26 arm64 · Apple M1 (Virtual) | 48084.0 → 48666.6 (+1.21%) | 59323.6 → 61584.8 (+3.81%) | 248866.9 → 247040.2 (-0.73%) | 57846.9 → 58608.3 (+1.32%) | 899.8 → 903.9 (+0.45%) |

### CPV-2 timing controls

| Host | GIF 800 × 600, ms | GIF 256 px, ms | PNG 256 px, ms | HEIC 256 px, ms | AVIF 256 px, ms | JPEG XL 256 px, ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2.858 → 2.654 (-7.12%) | 0.185 → 0.186 (+0.54%) | 59.568 → 59.856 (+0.48%) | 127.377 → 127.264 (-0.09%) | 220.783 → 200.515 (-9.18%) | 34.258 → 34.828 (+1.66%) |
| Windows ARM64 | 1.126 → 1.109 (-1.50%) | 0.261 → 0.228 (-12.50%) | 61.972 → 61.891 (-0.13%) | 98.312 → 97.937 (-0.38%) | 153.460 → 152.770 (-0.45%) | 20.010 → 20.128 (+0.59%) |
| macOS 15 arm64 | 1.303 → 1.523 (+16.91%) | 0.209 → 0.167 (-20.29%) | 39.306 → 38.434 (-2.22%) | 102.563 → 77.646 (-24.29%) | 116.514 → 108.676 (-6.73%) | 26.037 → 24.458 (-6.07%) |
| macOS 26 arm64 | 0.947 → 0.991 (+4.72%) | 0.111 → 0.107 (-4.06%) | 36.969 → 33.057 (-10.58%) | 59.974 → 66.669 (+11.16%) | 84.600 → 98.941 (+16.95%) | 16.837 → 18.473 (+9.72%) |

### Real animations

The [selector](../tools/stage77_motion.py) samples 24 GIF, 24 animated WebP and 24 APNG files across the retained test sets. The [native probe](../tools/stage77_motion.cpp) alternated reference and candidate, using eight pairs per input. It checked the decoded outputs and frame counts. Entries below are geometric means of per-file medians. The [individual results](stage80-real-motion.json) include all 72 file hashes and timings per host.

| Host and input | Frames | Thumbnail, ms | First frame, ms | Loop, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 GIF | 1233 | 0.334 → 0.324 (-2.97%) | 2.846 → 2.836 (-0.34%) | 6.756 → 6.450 (-4.53%) |
| Windows AMD64 WEBP | 1267 | 4.182 → 4.215 (+0.80%) | 13.935 → 13.923 (-0.09%) | 78.573 → 78.616 (+0.05%) |
| Windows AMD64 APNG | 1692 | 0.510 → 0.504 (-1.14%) | 31.435 → 31.232 (-0.65%) | 31.920 → 31.732 (-0.59%) |
| Windows AMD64 ALL | 4192 | 0.893 → 0.883 (-1.11%) | 10.763 → 10.724 (-0.36%) | 25.684 → 25.245 (-1.71%) |
| Windows ARM64 GIF | 1233 | 0.485 → 0.480 (-0.97%) | 2.927 → 2.874 (-1.82%) | 5.377 → 5.315 (-1.15%) |
| Windows ARM64 WEBP | 1267 | 4.974 → 4.959 (-0.30%) | 12.812 → 12.770 (-0.33%) | 74.093 → 73.716 (-0.51%) |
| Windows ARM64 APNG | 1692 | 0.864 → 0.856 (-0.89%) | 42.839 → 42.893 (+0.13%) | 43.631 → 43.686 (+0.12%) |
| Windows ARM64 ALL | 4192 | 1.277 → 1.268 (-0.72%) | 11.712 → 11.632 (-0.68%) | 25.904 → 25.772 (-0.51%) |
| macOS 15 GIF | 1233 | 0.362 → 0.336 (-7.23%) | 2.136 → 2.146 (+0.45%) | 6.256 → 6.199 (-0.91%) |
| macOS 15 WEBP | 1267 | 3.753 → 3.834 (+2.15%) | 12.823 → 12.838 (+0.11%) | 79.010 → 79.261 (+0.32%) |
| macOS 15 APNG | 1692 | 0.733 → 0.737 (+0.52%) | 47.394 → 47.156 (-0.50%) | 48.096 → 47.836 (-0.54%) |
| macOS 15 ALL | 4192 | 0.998 → 0.982 (-1.60%) | 10.909 → 10.911 (+0.02%) | 28.754 → 28.645 (-0.38%) |
| macOS 26 GIF | 1233 | 0.210 → 0.212 (+0.87%) | 1.020 → 1.009 (-1.13%) | 3.768 → 3.747 (-0.55%) |
| macOS 26 WEBP | 1267 | 2.367 → 2.344 (-0.98%) | 8.219 → 8.191 (-0.35%) | 47.180 → 46.906 (-0.58%) |
| macOS 26 APNG | 1692 | 0.567 → 0.569 (+0.32%) | 37.298 → 37.244 (-0.14%) | 37.776 → 37.725 (-0.13%) |
| macOS 26 ALL | 4192 | 0.656 → 0.656 (+0.07%) | 6.788 → 6.751 (-0.54%) | 18.866 → 18.787 (-0.42%) |

### Alternating in-memory controls

The [timing worker](../tools/stage70_interleave.cpp) ran 32 pairs per case. It checks the input and output outside the timer. Windows used three animated formats. Apple silicon also repeated ten thumbnail and three photo inputs. See [Windows pairs](stage80-interleave.json) and [Apple pairs](stage80-applepairs.json).

| Host and input | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| Windows AMD64 GIF | 2.380 → 2.208 (-7.23%) | 2.716 → 2.486 (-8.50%) | 32 |
| Windows AMD64 WebP | 9.438 → 9.459 (+0.22%) | 12.323 → 12.498 (+1.42%) | 19 |
| Windows AMD64 APNG | 27.374 → 26.850 (-1.91%) | 36.637 → 33.869 (-7.55%) | 26 |
| Windows ARM64 GIF | 1.550 → 1.568 (+1.16%) | 1.652 → 1.745 (+5.64%) | 15 |
| Windows ARM64 WebP | 5.651 → 5.683 (+0.56%) | 6.646 → 6.564 (-1.24%) | 13 |
| Windows ARM64 APNG | 22.818 → 22.904 (+0.38%) | 27.455 → 27.389 (-0.24%) | 18 |

| Host and task | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| macOS 15 GIF animation | 1.423 → 1.438 (+1.08%) | 2.356 → 2.115 (-10.23%) | 15 |
| macOS 15 Animated WebP animation | 8.579 → 8.495 (-0.97%) | 10.873 → 10.999 (+1.16%) | 16 |
| macOS 15 APNG animation | 23.932 → 23.465 (-1.95%) | 31.235 → 25.953 (-16.91%) | 22 |
| macOS 15 JPEG XL thumbnail | 27.642 → 28.241 (+2.17%) | 34.719 → 34.666 (-0.15%) | 12 |
| macOS 15 all animation cases | 6.635 → 6.594 (-0.62%) | — | — |
| macOS 15 all photo cases | 48.752 → 49.491 (+1.52%) | — | — |
| macOS 15 all thumbnail cases | 14.631 → 12.845 (-12.20%) | — | — |
| macOS 26 GIF animation | 0.795 → 0.797 (+0.27%) | 0.876 → 0.840 (-4.13%) | 19 |
| macOS 26 Animated WebP animation | 3.480 → 3.194 (-8.22%) | 4.848 → 4.810 (-0.79%) | 8 |
| macOS 26 APNG animation | 14.191 → 14.136 (-0.39%) | 19.619 → 18.066 (-7.91%) | 15 |
| macOS 26 JPEG XL thumbnail | 13.767 → 13.777 (+0.08%) | 21.308 → 19.571 (-8.15%) | 13 |
| macOS 26 all animation cases | 3.398 → 3.301 (-2.86%) | — | — |
| macOS 26 all photo cases | 34.146 → 34.650 (+1.48%) | — | — |
| macOS 26 all thumbnail cases | 8.353 → 8.407 (+0.64%) | — | — |

### Isolated first request

The [fresh-process test](../tools/stage78_first.py) made one 256 px request in each new [native worker](../tools/stage78_first.cpp). Timing begins inside the process before opening the file. It excludes executable launch, Finder scheduling and display. Each version ran eight times per file in balanced order. The result includes file access and decoding, with no previous thumbnails in the process. The operating system may have cached file bytes. The two versions agreed on the dimensions, alpha and pixel digest of every pair. The [same test](../tools/stage78_first.py) compared eight cached sizes with fresh stream decodes byte for byte. See the [per-file measurements](stage80-first.json).

The figures use the geometric mean of per-file medians. The 95th percentile pools all observations in each row. This set contains HEIC, JPEG XL, animated WebP and APNG.

| System and input | Files | First request, ms | p95, ms | Faster file medians |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 HEIC | 8 | 60.272 → 60.454 (+0.30%) | 1232.664 → 1201.775 (-2.51%) | 3 |
| macOS 15 JXL | 8 | 182.562 → 181.518 (-0.57%) | 533.442 → 551.702 (+3.42%) | 5 |
| macOS 15 WEBP | 12 | 2.659 → 2.562 (-3.65%) | 6.283 → 5.148 (-18.06%) | 6 |
| macOS 15 APNG | 12 | 0.761 → 0.769 (+1.07%) | 1.072 → 1.597 (+48.95%) | 5 |
| macOS 15 ALL | 40 | 7.947 → 7.879 (-0.85%) | 533.442 → 551.702 (+3.42%) | 19 |
| macOS 26 HEIC | 8 | 52.089 → 52.766 (+1.30%) | 814.585 → 831.384 (+2.06%) | 1 |
| macOS 26 JXL | 8 | 179.895 → 176.653 (-1.80%) | 431.141 → 413.433 (-4.11%) | 5 |
| macOS 26 WEBP | 12 | 2.587 → 2.387 (-7.74%) | 7.633 → 6.640 (-13.01%) | 7 |
| macOS 26 APNG | 12 | 0.895 → 0.872 (-2.58%) | 1.584 → 1.904 (+20.21%) | 4 |
| macOS 26 ALL | 40 | 8.013 → 7.752 (-3.25%) | 450.690 → 450.337 (-0.08%) | 17 |

## Apple file provider and viewer on original files

The [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426253) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426267) jobs launched a fresh native helper for each input, build and trial in balanced order. The [probe](../tools/stage76_mac.cpp) calls the same file provider as the Quick Look extension. It times 256 px, an immediate repeat, then 96, 128, 512 and 1,024 px. File reads are included. The operating system file cache was not flushed. Finder, extension start-up and physical scanout are outside these numbers. Each animation then goes through the viewer with native row packing. Timing includes preparing and advancing one entire loop, excluding scheduled sleeps and verification. All six thumbnails and every displayed frame and delay contribute to the digest.

The [input selector](../tools/stage76_mac.py) checks lengths and SHA-256 on the 40 public inputs. The table uses geometric means of four-trial per-file medians in ms. The p95 column pools all first requests in the row. Peak resident memory in MiB covers the entire process for that file. [Per-file results](stage80-provider.json) include all timed sizes.

| Host | Public files | First 256 px, ms | First p95, ms | Repeat, ms | First frame, ms | Loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 8 HEIC | 62.686 → 63.470 (+1.2%) | 1208.518 → 1130.654 (-6.4%) | 26.696 → 25.546 (-4.3%) | — | — | 126.6 → 125.7 (-0.7%) |
| macOS 15 | 8 JPEG XL | 199.550 → 195.757 (-1.9%) | 569.688 → 584.878 (+2.7%) | 0.277 → 0.266 (-3.9%) | — | — | 73.8 → 73.7 (-0.2%) |
| macOS 15 | 12 WebP | 2.766 → 2.830 (+2.3%) | 5.763 → 5.749 (-0.2%) | 0.099 → 0.100 (+0.9%) | 8.761 → 8.638 (-1.4%) | 59.409 → 59.356 (-0.1%) | 25.8 → 25.9 (+0.5%) |
| macOS 15 | 12 APNG | 0.894 → 0.828 (-7.4%) | 1.595 → 1.030 (-35.4%) | 0.046 → 0.041 (-11.4%) | 42.947 → 42.249 (-1.6%) | 43.486 → 42.802 (-1.6%) | 20.4 → 20.4 (-0.1%) |
| macOS 26 | 8 HEIC | 58.715 → 58.200 (-0.9%) | 1126.496 → 1061.445 (-5.8%) | 24.332 → 24.163 (-0.7%) | — | — | 102.6 → 102.6 (-0.0%) |
| macOS 26 | 8 JPEG XL | 155.002 → 159.024 (+2.6%) | 441.308 → 429.026 (-2.8%) | 0.254 → 0.261 (+2.7%) | — | — | 70.8 → 70.8 (+0.0%) |
| macOS 26 | 12 WebP | 2.185 → 2.148 (-1.7%) | 7.146 → 3.981 (-44.3%) | 0.086 → 0.077 (-9.9%) | 6.332 → 6.157 (-2.8%) | 44.631 → 43.083 (-3.5%) | 21.7 → 21.6 (-0.3%) |
| macOS 26 | 12 APNG | 0.760 → 0.756 (-0.4%) | 1.026 → 0.990 (-3.5%) | 0.034 → 0.032 (-5.2%) | 38.708 → 39.123 (+1.1%) | 39.351 → 39.800 (+1.1%) | 21.5 → 21.5 (-0.1%) |

### Fixed inputs in the same file provider

The four CPV-2 inputs were generated in a separate process and used as files in the same test. A new helper was launched for each trial. Values are medians.

| Host | Input | First 256 px, ms | Immediate repeat, ms | Whole loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | HEIC | 91.539 → 101.016 (+10.4%) | 0.158 → 0.124 (-21.5%) | — | 102.8 → 102.7 (-0.1%) |
| macOS 15 | JPEG XL | 22.275 → 26.615 (+19.5%) | 0.148 → 0.198 (+33.5%) | — | 63.7 → 54.6 (-14.2%) |
| macOS 15 | WebP | 3.537 → 5.316 (+50.3%) | 1.949 → 1.979 (+1.6%) | 4.308 → 4.215 (-2.2%) | 57.4 → 57.4 (+0.0%) |
| macOS 15 | APNG | 5.600 → 5.212 (-6.9%) | 0.157 → 0.122 (-22.2%) | 22.278 → 21.233 (-4.7%) | 40.5 → 40.6 (+0.2%) |
| macOS 26 | HEIC | 72.657 → 74.214 (+2.1%) | 0.134 → 0.109 (-18.6%) | — | 57.2 → 57.1 (-0.0%) |
| macOS 26 | JPEG XL | 25.308 → 24.392 (-3.6%) | 0.241 → 0.211 (-12.4%) | — | 29.5 → 29.6 (+0.2%) |
| macOS 26 | WebP | 3.093 → 3.290 (+6.4%) | 2.169 → 1.708 (-21.2%) | 4.036 → 4.556 (+12.9%) | 58.3 → 58.3 (+0.0%) |
| macOS 26 | APNG | 5.109 → 4.708 (-7.8%) | 0.206 → 0.123 (-40.5%) | 19.150 → 19.020 (-0.7%) | 40.8 → 40.9 (+0.1%) |

### Multiple sizes from one original

| Host and format | Files | First 256 px, ms | First p95, ms | Repeat, ms | Four other sizes, ms | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 JXL | 8 | 199.550 → 195.757 (-1.90%) | 569.688 → 584.878 (+2.67%) | 0.277 → 0.266 (-3.86%) | 256.553 → 252.628 (-1.53%) | 73.847 → 73.680 (-0.23%) |
| macOS 15 HEIC | 8 | 62.686 → 63.470 (+1.25%) | 1208.518 → 1130.654 (-6.44%) | 26.696 → 25.546 (-4.31%) | 1094.740 → 1070.335 (-2.23%) | 126.649 → 125.726 (-0.73%) |
| macOS 15 APNG | 12 | 0.894 → 0.828 (-7.36%) | 1.595 → 1.030 (-35.41%) | 0.046 → 0.041 (-11.37%) | 0.199 → 0.184 (-7.55%) | 20.449 → 20.427 (-0.11%) |
| macOS 15 WEBP | 12 | 2.766 → 2.830 (+2.31%) | 5.763 → 5.749 (-0.23%) | 0.099 → 0.100 (+0.86%) | 0.815 → 0.798 (-2.09%) | 25.812 → 25.931 (+0.46%) |
| macOS 26 JXL | 8 | 155.002 → 159.024 (+2.59%) | 441.308 → 429.026 (-2.78%) | 0.254 → 0.261 (+2.69%) | 188.075 → 194.907 (+3.63%) | 70.804 → 70.804 (+0.00%) |
| macOS 26 HEIC | 8 | 58.715 → 58.200 (-0.88%) | 1126.496 → 1061.445 (-5.77%) | 24.332 → 24.163 (-0.69%) | 886.233 → 881.279 (-0.56%) | 102.635 → 102.586 (-0.05%) |
| macOS 26 APNG | 12 | 0.760 → 0.756 (-0.44%) | 1.026 → 0.990 (-3.52%) | 0.034 → 0.032 (-5.21%) | 0.168 → 0.168 (+0.01%) | 21.489 → 21.477 (-0.06%) |
| macOS 26 WEBP | 12 | 2.185 → 2.148 (-1.70%) | 7.146 → 3.981 (-44.29%) | 0.086 → 0.077 (-9.94%) | 0.662 → 0.626 (-5.36%) | 21.683 → 21.628 (-0.26%) |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.7.4 and B is 1.7.5. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage80-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426253)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 16.328 → 16.480 (+0.9%) | 15.515 → 16.552 (+6.7%) | 17.623 → 19.509 (+10.7%) | 3 |
| PNG | 34.494 → 34.545 (+0.1%) | 33.057 → 34.794 (+5.3%) | 37.490 → 48.015 (+28.1%) | 4 |
| WebP | 82.710 → 87.536 (+5.8%) | 84.540 → 84.319 (-0.3%) | 93.569 → 101.346 (+8.3%) | 2 |
| HEIC | 75.953 → 72.735 (-4.2%) | 71.022 → 71.259 (+0.3%) | 84.519 → 85.295 (+0.9%) | 3 |
| AVIF | 90.823 → 88.248 (-2.8%) | 91.009 → 91.454 (+0.5%) | 107.327 → 101.674 (-5.3%) | 6 |
| JPEG XL | 19.543 → 22.049 (+12.8%) | 19.277 → 21.720 (+12.7%) | 29.417 → 35.509 (+20.7%) | 3 |
| GIF | 0.203 → 0.220 (+8.8%) | 0.112 → 0.112 (+0.2%) | 0.169 → 0.309 (+83.4%) | 3 |
| Animated WebP | 2.249 → 2.145 (-4.6%) | 2.301 → 1.926 (-16.3%) | 3.195 → 3.878 (+21.4%) | 6 |
| APNG | 5.381 → 5.165 (-4.0%) | 5.288 → 5.146 (-2.7%) | 6.222 → 6.017 (-3.3%) | 5 |
| BMP | 5.230 → 4.753 (-9.1%) | 4.798 → 4.091 (-14.7%) | 6.350 → 7.887 (+24.2%) | 5 |
| **Geometric mean** | 12.320 → 12.341 (+0.2%) | 11.345 → 11.208 (-1.2%) | 14.275 → 16.678 (+16.8%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426267)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 15.431 → 14.864 (-3.7%) | 15.293 → 15.073 (-1.4%) | 17.565 → 16.515 (-6.0%) | 4 |
| PNG | 33.681 → 33.785 (+0.3%) | 33.446 → 32.721 (-2.2%) | 36.420 → 38.135 (+4.7%) | 4 |
| WebP | 72.825 → 72.604 (-0.3%) | 65.789 → 67.243 (+2.2%) | 70.887 → 73.725 (+4.0%) | 4 |
| HEIC | 61.398 → 59.916 (-2.4%) | 52.419 → 49.932 (-4.7%) | 66.943 → 57.218 (-14.5%) | 5 |
| AVIF | 84.929 → 79.829 (-6.0%) | 78.561 → 76.616 (-2.5%) | 92.265 → 83.566 (-9.4%) | 4 |
| JPEG XL | 16.724 → 17.071 (+2.1%) | 14.860 → 15.856 (+6.7%) | 32.038 → 21.503 (-32.9%) | 3 |
| GIF | 0.175 → 0.185 (+5.7%) | 0.100 → 0.102 (+1.6%) | 0.127 → 0.123 (-3.0%) | 3 |
| Animated WebP | 1.565 → 1.443 (-7.8%) | 1.303 → 1.253 (-3.8%) | 1.801 → 1.482 (-17.7%) | 6 |
| APNG | 4.351 → 4.178 (-4.0%) | 4.112 → 4.006 (-2.6%) | 4.431 → 4.401 (-0.7%) | 4 |
| BMP | 3.093 → 3.608 (+16.6%) | 3.030 → 3.363 (+11.0%) | 5.455 → 5.145 (-5.7%) | 2 |
| **Geometric mean** | 10.198 → 10.182 (-0.2%) | 8.962 → 8.990 (+0.3%) | 11.736 → 10.702 (-8.8%) | |

## Retained images on Apple silicon

The [surface probe](../tools/stage58_surface.cpp) opens three stills and three generated animations. For animations it keeps all 12 published pictures alive until the player has been released, then checks them. Each version ran in eight processes, alternating ABBA BAAB twice. Every process ran one warm-up and five timed iterations per input. The [individual results](stage80-held.json) separate decoding, advancing and creating Core Graphics images. Totals exclude verification and display delays. Component medians need not add up to the median total.

| System | Input | Decode, ms | Advance and publish, ms | Total median, ms | Total p95, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | JPEG | 38.244 → 33.149 (-13.32%) | — | 38.244 → 33.149 (-13.32%) | 46.762 → 49.132 (+5.07%) |
| macOS 15 | PNG | 38.583 → 40.632 (+5.31%) | — | 38.583 → 40.632 (+5.31%) | 46.156 → 50.744 (+9.94%) |
| macOS 15 | WebP | 84.737 → 87.876 (+3.70%) | — | 84.737 → 87.876 (+3.70%) | 98.330 → 112.350 (+14.26%) |
| macOS 15 | GIF | 1.902 → 1.797 (-5.50%) | 0.027 → 0.028 (+2.83%) | 1.931 → 1.823 (-5.58%) | 2.875 → 2.488 (-13.46%) |
| macOS 15 | Animated WebP | 3.756 → 3.763 (+0.19%) | 9.122 → 9.287 (+1.80%) | 13.277 → 13.223 (-0.41%) | 17.669 → 25.534 (+44.51%) |
| macOS 15 | APNG | 21.834 → 20.685 (-5.26%) | 9.676 → 9.102 (-5.93%) | 31.892 → 30.311 (-4.96%) | 38.708 → 40.509 (+4.65%) |
| macOS 26 | JPEG | 24.276 → 24.578 (+1.24%) | — | 24.276 → 24.578 (+1.24%) | 35.055 → 36.814 (+5.02%) |
| macOS 26 | PNG | 35.826 → 36.458 (+1.76%) | — | 35.826 → 36.458 (+1.76%) | 51.367 → 43.992 (-14.36%) |
| macOS 26 | WebP | 71.700 → 71.298 (-0.56%) | — | 71.700 → 71.298 (-0.56%) | 87.561 → 84.042 (-4.02%) |
| macOS 26 | GIF | 0.774 → 0.751 (-2.88%) | 0.029 → 0.028 (-4.60%) | 0.802 → 0.787 (-1.93%) | 1.428 → 1.336 (-6.45%) |
| macOS 26 | Animated WebP | 2.760 → 2.712 (-1.72%) | 3.818 → 3.558 (-6.80%) | 6.647 → 6.159 (-7.35%) | 10.355 → 13.230 (+27.76%) |
| macOS 26 | APNG | 15.816 → 17.052 (+7.81%) | 3.597 → 3.641 (+1.21%) | 19.502 → 20.819 (+6.75%) | 23.075 → 27.278 (+18.22%) |

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage80-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426253) | GIF | 1.400 → 1.369 (-2.2%) | 2.229 → 1.797 (-19.4%) | 0.029 → 0.031 (+4.2%) | 5 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426253) | WebP | 6.951 → 6.811 (-2.0%) | 9.838 → 10.208 (+3.8%) | 4.076 → 3.984 (-2.2%) | 5 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426253) | APNG | 19.634 → 18.456 (-6.0%) | 29.099 → 32.576 (+11.9%) | 3.702 → 3.671 (-0.9%) | 5 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426267) | GIF | 0.656 → 0.687 (+4.7%) | 1.340 → 1.170 (-12.7%) | 0.029 → 0.033 (+13.1%) | 4 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426267) | WebP | 4.799 → 5.262 (+9.6%) | 9.755 → 6.698 (-31.3%) | 2.699 → 2.904 (+7.6%) | 6 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426267) | APNG | 16.738 → 16.832 (+0.6%) | 20.607 → 23.850 (+15.7%) | 2.787 → 2.754 (-1.2%) | 3 |

## Viewer launch and focused timing

The [launch test](../tools/stage25_startup.py) opens the same generated 1920 × 1080 BMP in a fresh viewer process each time. Each job records the first launch of 1.7.4 and 1.7.5, then alternates them in five blocks of old, new, new, old. Windows measures the time to the window title containing the file name. The macOS measurement includes the full application self-test and exit. These are different operations. Compare versions only within a row. The first invocation can benefit from filesystem caching and is a single observation. [All launches](stage80-startup.json) are in milliseconds.

| Host | First, ms | Subsequent median, ms | Subsequent maximum, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 90.72 → 84.00 (-7.40%) | 81.96 → 81.98 (+0.02%) | 129.28 → 88.77 (-31.33%) |
| Windows ARM64 | 64.54 → 57.75 (-10.52%) | 53.94 → 53.98 (+0.06%) | 56.79 → 56.12 (-1.17%) |
| macOS 15 arm64 | 860.97 → 483.65 (-43.82%) | 232.60 → 186.55 (-19.80%) | 273.18 → 215.99 (-20.93%) |
| macOS 26 arm64 | 876.01 → 436.85 (-50.13%) | 427.47 → 327.50 (-23.39%) | 719.16 → 418.34 (-41.83%) |

The [focused decoder test](../tests/stage33_focus.cpp) ran twice per build. Each entry is the mean of the two process medians in milliseconds. Each workload produced one fingerprint across versions and architectures. [Inputs and fingerprints](stage80-repeat.json) accompany the table.

| Host | PNG thumbnail | HEIC thumbnail | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 64.949 → 59.044 (-9.09%) | 127.048 → 127.000 (-0.04%) | 3.244 → 3.293 (+1.52%) | 14.964 → 15.616 (+4.36%) | 29.153 → 29.059 (-0.32%) |
| Windows ARM64 | 62.999 → 62.675 (-0.51%) | 99.568 → 99.585 (+0.02%) | 1.571 → 1.554 (-1.07%) | 6.051 → 5.516 (-8.84%) | 22.854 → 26.860 (+17.53%) |
| macOS 15 arm64 | 34.774 → 34.460 (-0.90%) | 73.721 → 73.964 (+0.33%) | 1.335 → 1.199 (-10.22%) | 9.752 → 8.924 (-8.49%) | 25.041 → 25.859 (+3.27%) |
| macOS 26 arm64 | 45.383 → 44.487 (-1.97%) | 81.586 → 73.359 (-10.08%) | 1.076 → 1.551 (+44.17%) | 5.393 → 6.166 (+14.35%) | 23.753 → 27.876 (+17.35%) |

## Release checks

All release qualification jobs used [the SIMD revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/7b6f73d54a48b173ad7c54f019362e067ccb8db6b661817e3c4b9f919542ce17). The version tag contains the production sources generated from this revision.

* The [Clang jobs on Linux x64 and ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426345) each ran 12 suites with AddressSanitizer and UndefinedBehaviorSanitizer. All 24 completed. Leak detection was disabled.
* [Windows AMD64 and ARM64, Linux x64 and ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426257), [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426253) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426267) ran 1,366 CTest invocations without failures or skips. Counts by host are Windows x64 (AMD64) 231, Windows ARM64 231, macOS 15 arm64 227, Linux x64 225, Linux ARM64 225, macOS 26 arm64 227. Linux validates the shared code. It has no release package.
* [The four animation shards](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426296), [the two full Windows checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426282) and the two Apple jobs each covered 681 GIF, 651 animated WebP and 532 APNG files. Each system checked 1,864 loops with 112,439 frames plus five thumbnail sizes, as well as the previous raster and regional checks. These sets overlap. Counts refer to separate tests.
* [Vector and animation checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426321) matched 1,443 recorded results and 111 SVGA controls.
* [The 2,736-file public regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426248) reproduced 2,408 recorded outcomes in the first pass. [The replay ledger](stage80-public-rechecks.csv) records the 328 remaining inputs, lengths, SHA-256 identifiers and mirror results. Rechecks brought the total to 2,651. The 85 missing originals were unavailable from the source and verified mirrors. They remain untested in this run. Reproduced outcomes include expected refusals.
* [Windows source kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53099426290) and the Apple jobs also compiled independently exported sources. [Installer lifecycle tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53102632436) covered installation of 1.7.4, upgrade to 1.7.5 and removal on four hosts. The Windows checks include Explorer registration. The Apple package includes the viewer and Quick Look extension. The public release contains three installers and three architecture-specific source kits only.

Windows packages are unsigned. The macOS application and Quick Look extension are ad hoc signed. The installer has no Developer ID signature or Apple notarization. The Windows ARM64 host does not measure a physical Snapdragon laptop. Apple measurements use virtual Apple silicon hosts. Manual interaction on individual devices remains outside these automated checks.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.7.5) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53103151119)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.7.4 and skipped the update from 1.7.5.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.7.5-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.5/ClassicPhotoViewer-1.7.5-Windows-ARM64-source.zip) | 1970506 | `17f856a80536a1f2b9759a33f69fe5efb58635fd76247669747439c179d23556` |
| [ClassicPhotoViewer-1.7.5-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.5/ClassicPhotoViewer-1.7.5-Windows-x64-AMD64-source.zip) | 1971172 | `1d9692c54ba0e4238c185af57376c7809e828a296971b35ee1a8e29958fe0d14` |
| [ClassicPhotoViewer-1.7.5-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.5/ClassicPhotoViewer-1.7.5-macOS-Apple-silicon-arm64-source.zip) | 1826027 | `86c6ba75a4b5d1596888698a5917f0dfca29c342cbe30408d16ff0669c36aaef` |
| [ClassicPhotoViewer-1.7.5-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.5/ClassicPhotoViewer-1.7.5-macOS-Apple-silicon-arm64.pkg) | 6288543 | `296c1a752a3f265373b1cc0d1fcc842d4ab1e47f03f1ab0d891bdfa5ea3179ea` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.5/ClassicPhotoViewerSetup-arm64.exe) | 13814272 | `95d3f344053becae93f65fa44514b01d04ba28ffdfc020271c853f16707d9918` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.5/ClassicPhotoViewerSetup.exe) | 14522880 | `8f3d0a2154a8f6a591187f25d39d1508a1c8f5ff567e60a226e5697ea730611b` |
