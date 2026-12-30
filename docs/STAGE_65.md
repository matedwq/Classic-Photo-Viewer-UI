# Stage 65 · Classic Photo Viewer UI 1.6.0

[Download 1.6.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.6.0) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage65-1.6.0) · [Roadmap](ROADMAP_AFTER_1.5.0.md) · [Build instructions](RELEASE_1.6.0_README.md#build-the-self-contained-source)

This release covers Windows x64 (AMD64), Windows ARM64 and macOS 15+ on Apple silicon. The viewer, thumbnail providers, codecs, and benchmarks use original C++23. CPV-2 remains the default. CPV-3 stays optional. The benchmark input generators, scoring and workload definitions are unchanged.

## Results at a glance

The main measurement uses four runs per version and host. Scores are throughput indices. A positive score change is faster. The DICOM columns measure elapsed time, where a negative change is faster. The [cycle table](#cycle-comparison) gives absolute values for all three releases. The [independent qualification](#performance) includes a second comparison on separate hosts and details by input.

| Host | Thumbnail score vs 1.5.9 | Animation score vs 1.5.9 | DICOM display time | DICOM 256 px time |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | +11.6% | +10.1% | -37.2% | -46.7% |
| Windows ARM64 | +11.5% | +9.2% | -37.6% | -46.7% |
| macOS 15 arm64 | +6.2% | +6.7% | -24.7% | -42.9% |
| macOS 26 arm64 | +6.3% | -7.3% | -32.2% | -39.3% |

The largest DICOM gains came from palette RLE and deflated RGB. The timing sample uses three files. JPEG XL was more variable, including a 3.6% increase in display time on macOS 15. The compatibility set retained the same results on all 147 DICOM inputs, with 114 displays and 33 inputs still without an image.

On macOS 26, [16 paired runs](#additional-macos-26-measurements) across three machines gave a 1.5% gain for thumbnails and a 4.2% loss in the synthetic animation score. In the [24-file replay](#real-animation-files-on-apple-silicon), the complete loop took 0.6% less time and the thumbnail 4.9% less time on that system. GIF loops took 2.5% longer. On macOS 15, the 24 files took 1.9% less time per loop and 8.2% less time per thumbnail. The short AppKit tests recorded lower 95th-percentile frame lateness on both Macs. In the extended macOS 15 test that percentile rose from 1.602 to 1.672 ms, while the number of frames over 5 ms late fell from 22 to 13 out of 1,152. These measures describe different parts of playback.

File timings also varied. On macOS 26 the ten 256 px requests took 11.5 ms in total, up from 10.7 ms. K25 thumbnail time rose by 12.0% on macOS 26 and 2.1% on macOS 15. The first-open total on macOS 15 rose by 5.2%. Both the gains and the regressions are included below.

Over the full cycle from 1.5.0, the CPV-2 overall score rose by 4.6–7.9% depending on the host. The cycle fell short of the [throughput, memory and size targets](ROADMAP_AFTER_1.5.0.md#targets-and-limits). The macOS 15 thumbnail score remains 9.5% below 1.5.0. Peak benchmark memory changed by −0.7% to +4.2%, and the viewer grew by 3.8–6.7%. Compared with 1.5.9, the Windows viewer shrank by 0.4% on AMD64 and 0.5% on ARM64.

## Changes to the native code

* **AMD64.** The [Adler implementation](../src/arch/amd64/adler_wide.inc) weights input blocks with SSE4.1, AVX2 or AVX-512 VNNI according to CPU and OS support. [Capability checks](../src/pixel_ops.hpp) test the required register state and instruction flags. The packed monochrome path can use BMI2. The [vertical sums](../src/arch/amd64/thumbnail_sums.hpp) use FMA only for a bounded integer domain with an exact binary32 representation. Other cases retain integer paths.
* **Windows.** Bounded [worker batches](../src/windows_decode_pool.cpp) use the system pool. The caller participates, cancels unstarted callbacks after draining the shared work and waits for active callbacks before releasing buffers. No permanent thread is owned by the Explorer provider.
* **ARM64.** [Topology detection](../src/arch/arm64/topology.cpp) accounts for performance and efficiency cores, with a lower cap on small-memory systems. The NEON checksum path can use dot product when available. On Apple silicon, the area reducer limits each strip to control working data and can distribute output bands across the available cores. The benchmark reports the selected instruction families, including DotProd and VNNI where available. Individual kernels use only the instructions appropriate to the input.
* **Thumbnails.** The [PNG decoder](../src/png.cpp) can feed a repeated independent scanline to the native reducer without unfiltering it again. [Area reduction](../src/thumbnail_rows.hpp) works from original samples with exact edge weights. Transparent and unsupported layouts retain their general paths. No preview substitution, lower resolution or shortened validation was used to improve the scores.
* **Animation.** GIF expands longer dictionary phrases and distributes independent work in bounded batches. WebP compares lossless rows in larger units while preserving the exact bit offset. Its animation batches account for scratch space. [Frame expansion](../src/animation_rows.hpp) leaves identical edges of a band intact after checking all bytes, including hidden colour under zero alpha. Frame count, disposal, loop points and delays remain part of the comparisons.
* **DICOM.** The [reader](../src/scientific_dicom.inc) expands byte runs directly and consumes the first deflated member once. Padding and optional trailers are checked after the end of the member. [Rendering](../src/scientific.cpp) reuses precomputed palette entries and reduces opaque RGB with exact weights. [JPEG XL](../src/jxl_modular.cpp) evaluates common modular prediction trees with fewer intermediate values and exact small-error weights. The fallback handles other trees.
* **Correctness controls.** The [native stage test](../tests/stage65_tests.cpp) covers feature masks, checksums, scalar and automatic paths, packed pixels, fractional sums, band updates and error propagation from workers. The [generated DICOM controls](../tools/stage65_dicom.cpp) cover three odd image sizes, interleaved and planar RGB, signed and unsigned palettes, RLE and DEFLATE. Full images are checked against the generated source pixels. Each target compares 240 scalar/native BGRA pairs and rejects extra non-padding bytes after a deflated dataset.

## Cycle comparison

The [three-build comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52678010536) rebuilt 1.5.0, 1.5.9 and 1.6.0 with the same toolchain on each host. The [raw measurements](stage65-cycle.json) retain all individual scores, peak bytes, binary sizes and DICOM pixel fingerprints. The [test driver](../tools/stage65_cycle.py) uses four CPV-2 runs per release in the order ABC CBA BCA ACB. Each run includes 28 workloads. The CPV-2 data and scoring were unchanged. The separate release qualification below uses other runner instances. A small change on a shared runner can be noise.

| Host | Processor reported by OS | 1.6.0 features |
| --- | --- | --- |
| Windows x64 (AMD64) | AMD EPYC 9V45 96-Core Processor | SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512 VNNI |
| Windows ARM64 | Cobalt 100 | NEON DotProd |
| macOS 15 arm64 | Apple M1 (Virtual) | NEON DotProd |
| macOS 26 arm64 | Apple M1 (Virtual) | NEON DotProd |

Each row compares the named version with 1.6.0. Scores are arithmetic means on that host, higher is better.

| Target | From | Photo | Thumbnails | Animation | Overall |
| --- | --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 1.5.0 | 26,775 → 27,692 (+3.4%) | 33,064 → 37,084 (+12.2%) | 131,071 → 191,242 (+45.9%) | 32,050 → 34,588 (+7.9%) |
| Windows x64 (AMD64) | 1.5.9 | 26,964 → 27,692 (+2.7%) | 33,241 → 37,084 (+11.6%) | 173,694 → 191,242 (+10.1%) | 33,169 → 34,588 (+4.3%) |
| Windows ARM64 | 1.5.0 | 26,296 → 27,312 (+3.9%) | 29,126 → 31,374 (+7.7%) | 133,410 → 190,031 (+42.4%) | 31,250 → 33,619 (+7.6%) |
| Windows ARM64 | 1.5.9 | 26,991 → 27,312 (+1.2%) | 28,135 → 31,374 (+11.5%) | 174,061 → 190,031 (+9.2%) | 32,657 → 33,619 (+2.9%) |
| macOS 15 arm64 | 1.5.0 | 29,568 → 32,735 (+10.7%) | 40,386 → 36,533 (-9.5%) | 157,332 → 164,499 (+4.6%) | 36,022 → 38,814 (+7.7%) |
| macOS 15 arm64 | 1.5.9 | 30,075 → 32,735 (+8.8%) | 34,412 → 36,533 (+6.2%) | 154,143 → 164,499 (+6.7%) | 35,865 → 38,814 (+8.2%) |
| macOS 26 arm64 | 1.5.0 | 40,618 → 41,951 (+3.3%) | 46,368 → 47,515 (+2.5%) | 170,158 → 202,965 (+19.3%) | 47,456 → 49,662 (+4.6%) |
| macOS 26 arm64 | 1.5.9 | 41,291 → 41,951 (+1.6%) | 44,704 → 47,515 (+6.3%) | 218,931 → 202,965 (-7.3%) | 49,169 → 49,662 (+1.0%) |

Mean peak memory reported by CPV-2 and file sizes of the Release executables, in MiB. Peak memory includes synthetic benchmark data. The two files are the viewer and thumbnail provider before packaging.

| Target | From | Peak MiB | Viewer MiB | Provider MiB |
| --- | --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 1.5.0 | 538.34 → 538.29 (-0.0%) | 6.73 → 6.99 (+3.8%) | 4.68 → 4.91 (+5.1%) |
| Windows x64 (AMD64) | 1.5.9 | 538.24 → 538.29 (+0.0%) | 7.01 → 6.99 (-0.4%) | 4.94 → 4.91 (-0.4%) |
| Windows ARM64 | 1.5.0 | 542.53 → 544.67 (+0.4%) | 6.43 → 6.67 (+3.8%) | 4.36 → 4.58 (+5.1%) |
| Windows ARM64 | 1.5.9 | 544.78 → 544.67 (-0.0%) | 6.70 → 6.67 (-0.5%) | 4.61 → 4.58 (-0.6%) |
| macOS 15 arm64 | 1.5.0 | 783.26 → 816.05 (+4.2%) | 5.74 → 6.12 (+6.7%) | 5.11 → 5.45 (+6.6%) |
| macOS 15 arm64 | 1.5.9 | 807.39 → 816.05 (+1.1%) | 6.12 → 6.12 (+0.0%) | 5.44 → 5.45 (+0.3%) |
| macOS 26 arm64 | 1.5.0 | 908.03 → 901.97 (-0.7%) | 5.94 → 6.32 (+6.5%) | 5.28 → 5.63 (+6.6%) |
| macOS 26 arm64 | 1.5.9 | 902.43 → 901.97 (-0.1%) | 6.32 → 6.32 (+0.0%) | 5.63 → 5.63 (+0.0%) |

## DICOM on the four test systems

Each 1.5.9 and 1.6.0 pair replayed the same three SHA-256-verified [public files](../tests/p66_scientific_corpus.jsonl). Eight runs per file and release in two ABBA BAAB blocks. Every run checked all six geometries and BGRA fingerprints and compared streamed thumbnails with in-memory input. Timings include fingerprinting and exclude process startup, network and file acquisition. Tables show milliseconds, lower is better. Each summary uses the geometric mean of per-file medians.

| Host | Display | 96 px | 128 px | 256 px | 512 px | 1,024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 23.365 → 14.677 (-37.2%) | 23.862 → 12.239 (-48.7%) | 25.504 → 12.783 (-49.9%) | 28.637 → 15.250 (-46.7%) | 36.855 → 20.829 (-43.5%) | 28.009 → 17.334 (-38.1%) |
| Windows ARM64 | 24.175 → 15.074 (-37.6%) | 32.005 → 16.889 (-47.2%) | 33.076 → 17.481 (-47.1%) | 37.815 → 20.142 (-46.7%) | 48.765 → 25.693 (-47.3%) | 30.040 → 17.278 (-42.5%) |
| macOS 15 arm64 | 25.757 → 19.384 (-24.7%) | 27.942 → 18.155 (-35.0%) | 28.484 → 17.855 (-37.3%) | 35.431 → 20.230 (-42.9%) | 43.467 → 25.818 (-40.6%) | 32.511 → 20.021 (-38.4%) |
| macOS 26 arm64 | 23.659 → 16.045 (-32.2%) | 24.096 → 14.993 (-37.8%) | 24.658 → 15.075 (-38.9%) | 29.234 → 17.750 (-39.3%) | 36.652 → 22.829 (-37.7%) | 28.810 → 17.929 (-37.8%) |

| Host | Encoding | Display | 256 px |
| --- | --- | ---: | ---: |
| Windows x64 (AMD64) | JPEG XL | 50.029 → 44.782 (-10.5%) | 49.039 → 42.839 (-12.6%) |
| Windows x64 (AMD64) | Palette RLE | 5.444 → 2.854 (-47.6%) | 9.380 → 2.930 (-68.8%) |
| Windows x64 (AMD64) | Deflated RGB | 46.831 → 24.735 (-47.2%) | 51.054 → 28.253 (-44.7%) |
| Windows ARM64 | JPEG XL | 47.536 → 46.738 (-1.7%) | 45.489 → 45.617 (+0.3%) |
| Windows ARM64 | Palette RLE | 5.476 → 2.280 (-58.4%) | 14.771 → 4.551 (-69.2%) |
| Windows ARM64 | Deflated RGB | 54.283 → 32.139 (-40.8%) | 80.481 → 39.358 (-51.1%) |
| macOS 15 arm64 | JPEG XL | 56.616 → 58.642 (+3.6%) | 54.190 → 53.191 (-1.8%) |
| macOS 15 arm64 | Palette RLE | 5.774 → 3.438 (-40.5%) | 12.925 → 4.351 (-66.3%) |
| macOS 15 arm64 | Deflated RGB | 52.269 → 36.120 (-30.9%) | 63.505 → 35.767 (-43.7%) |
| macOS 26 arm64 | JPEG XL | 55.596 → 49.940 (-10.2%) | 49.188 → 48.161 (-2.1%) |
| macOS 26 arm64 | Palette RLE | 5.092 → 2.698 (-47.0%) | 9.039 → 3.637 (-59.8%) |
| macOS 26 arm64 | Deflated RGB | 46.782 → 30.660 (-34.5%) | 56.199 → 31.929 (-43.2%) |

These results apply to the three measured transfer syntaxes and images. The viewer is not qualified for clinical diagnosis.

## Additional macOS 26 measurements

Animation varied between shared machines. To check that variation, the [repeat job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52684393162) ran eight more pairs on macOS 26.7.3 (Apple M1 (Virtual)). Each pair ran both releases in fresh processes. The order was ABBA BAAB BAAB ABBA, where A is 1.5.9. All values are included in the [observations](stage65-mac26.json). Each line reports the mean CPV-2 points for both versions on the same machine. Higher is better.

| Group | Runs per version | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: | ---: |
| Cycle | 4 | 41,290.6 → 41,950.9 (+1.6%) | 44,704.1 → 47,514.8 (+6.3%) | 218,930.9 → 202,965.1 (-7.3%) | 49,168.6 → 49,661.7 (+1.0%) |
| Release | 4 | 41,199.1 → 43,499.6 (+5.6%) | 45,446.1 → 43,588.2 (-4.1%) | 225,124.8 → 197,546.5 (-12.3%) | 49,293.8 → 50,524.4 (+2.5%) |
| Repeat | 8 | 37,702.0 → 39,128.7 (+3.8%) | 40,285.2 → 41,146.0 (+2.1%) | 195,727.1 → 198,989.5 (+1.7%) | 44,705.9 → 46,231.1 (+3.4%) |

The following changes use the geometric mean of the three within-host score ratios, weighted by run count (4, 4 and 8). This gives the same weight to each run and avoids comparing absolute scores across hosts.

| Photo | Thumbnails | Animation | Overall |
| ---: | ---: | ---: | ---: |
| +3.7% | +1.5% | -4.2% | +2.6% |

The 12-frame CPV-2 workload measures decoding and frame advances. Frame presentation deadlines are measured separately. The repeat job produced the following arithmetic means of the eight per-run medians, in milliseconds. Lower is better.

| Workload | 1.5.9 → 1.6.0 |
| --- | ---: |
| GIF | 1.267 → 1.505 (+18.8%) |
| Animated WebP | 5.971 → 5.136 (-14.0%) |
| APNG | 22.904 → 21.820 (-4.7%) |

## Real animation files on Apple silicon

The [paired replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52687192625) covers eight GIF, eight WebP and eight APNG files. The [selection script](../tools/stage65_animation.py) uses the eight interior ninths by compressed length from two public hosts. Eligible files were 150,000–2,000,000 bytes with 8–100 frames. This sample mostly represents animated icons. Each input was verified by byte count and SHA-256. Each A B B A B A A B block used new processes and both releases on one machine. The [C++ probe](../tools/stage65_animation.cpp) measures the viewer from in-memory bytes through the first frame, subsequent advances including the loop boundary, and a separate 256 px thumbnail request. The timer excludes fingerprinting. The two versions and hosts matched on every frame sequence, delay and thumbnail fingerprint.

Values are geometric means of the per-file medians in ms. Lower is faster. The loop measurement is the median of the combined time per file. The [individual observations](stage65-animation.json) include frame counts, fingerprints and times in ns. Each run lists the build index (0 for 1.5.9 or 1 for 1.6.0), preparation, advances and thumbnail time.

| System | Files | Prepare | Advance | Complete loop | 256 px |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | GIF | 2.358 → 2.423 (+2.8%) | 4.483 → 4.481 (-0.0%) | 6.903 → 6.965 (+0.9%) | 0.686 → 0.581 (-15.3%) |
| macOS 15 | WEBP | 5.065 → 4.822 (-4.8%) | 25.015 → 22.783 (-8.9%) | 47.147 → 44.777 (-5.0%) | 3.326 → 3.183 (-4.3%) |
| macOS 15 | APNG | 25.999 → 25.593 (-1.6%) | 0.600 → 0.592 (-1.4%) | 26.591 → 26.173 (-1.6%) | 0.595 → 0.569 (-4.5%) |
| macOS 15 | ALL | 6.771 → 6.687 (-1.2%) | 4.067 → 3.923 (-3.5%) | 20.531 → 20.135 (-1.9%) | 1.108 → 1.017 (-8.2%) |
| macOS 26 | GIF | 4.644 → 4.478 (-3.6%) | 7.347 → 7.712 (+5.0%) | 12.257 → 12.561 (+2.5%) | 1.513 → 1.280 (-15.4%) |
| macOS 26 | WEBP | 7.444 → 7.293 (-2.0%) | 43.943 → 40.851 (-7.0%) | 76.067 → 74.431 (-2.2%) | 5.403 → 4.901 (-9.3%) |
| macOS 26 | APNG | 44.752 → 43.816 (-2.1%) | 1.132 → 1.143 (+0.9%) | 45.945 → 45.000 (-2.1%) | 0.852 → 0.955 (+12.0%) |
| macOS 26 | ALL | 11.565 → 11.269 (-2.6%) | 7.150 → 7.114 (-0.5%) | 34.989 → 34.780 (-0.6%) | 1.910 → 1.816 (-4.9%) |

## Cycle scope and remaining limits

The [format registry](../src/format_registry.hpp) grew from 248 extensions in 1.5.0 to 257. This step keeps the 1.5.9 registry. An extension can represent more than one profile or a sidecar requiring a companion file. Known unsupported data includes the ECW and MrSID controls in the [stage 64 ledger](stage64-images.jsonl). Review [stage 64](STAGE_64.md) for the scope of the recent scientific and legacy additions.

By the same inventory rule as [stage 55](STAGE_55.md), the count grew from 18,677 to 21,586 distinct SHA-256 values paired with HTTP(S) URLs in top-level JSONL manifests under tests and docs plus CSV files under tests. The separate [camera ledger](stage59-cameras.csv) contains 1,655 entries with sensor data and 1,363 camera/mode pairs after trimming and case folding. Adding the sensor entries to the earlier inventory gives 22,346 linked file hashes and 1,814 camera/mode pairs. Counts include aliases, different capture settings, reference files and invalid inputs. Neither a model label nor a URL verifies a complete camera implementation. The goals of 265 extensions, 100,000 distinct real verified images and 99.99% full display on valid blind files are still open. The existing holdout is a regression set after its first use.

All timings are from the systems listed in the tables. A hosted Windows ARM64 run does not establish performance on a physical Snapdragon PC. A hosted Mac cannot validate display calibration, real HDR panel behaviour or Finder cache hit rates. No public signing or notarisation identity was provided. The Windows installers are unsigned. The macOS app and extension use ad hoc signatures and the package is not notarised.

## Native regression

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 217 | 0 |
| Windows ARM64 | 217 | 0 |
| macOS 15 arm64 | 213 | 0 |
| Linux x64 | 211 | 0 |
| Linux ARM64 | 211 | 0 |
| macOS 26 arm64 | 213 | 0 |
| **Total** | **1282** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

The [Windows and Linux qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52677449925), [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52678536004) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52678535980) exercise the release builds. The [standalone Windows packages](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52677449850) build outside the development tree. Each macOS job rebuilds its source export. A first AppKit self-test expected only NEON. It now checks the DotProd indicator on capable systems, and both Apple jobs were rerun. The [camera comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52678973136) reran with the correct path to the existing Quick Look probe. The [DICOM comparisons](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52679661200) run separately from CTest.

### Public and retained inputs

These sets overlap. Their counts include known partial decodes, previews and rejections. Regression agreement is distinct from full-format coverage.

* The [public job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52678010541) matched 2,410 of [2,736 files](../tests/compatibility_corpus.jsonl). It flagged 326 remote inputs for local follow-up. With size and SHA-256 verification, cached inputs and alternate public sources recovered 237 more comparisons, for **2,647 verified outcomes**. The [follow-up ledger](stage65-public-rechecks.csv) lists 89 unavailable originals from raw.pixls.us. These files are excluded from the tested count. The remote jobs retain their failure status to record the fetch errors.
* All 1,443 [vector and motion controls](stage51-vectors.jsonl) matched in the [native replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52678010522). The [2,653 raster checks](stage58-holdout.jsonl) reproduced the [earlier results](stage58-outcomes.tsv), including 16 partial displays and 76 rejections.
* The [playback replay](../tools/stage48_playback.cpp) compared 112,439 frames across 681 GIF, 651 animated WebP and 532 APNG inputs, including frame timing, order and the loop boundary. The [first](stage48-motion.jsonl), [additional](stage48-additional.jsonl) and [later](stage55-motion.jsonl) lists identify the files.
* The [public AVIF and JPEG XL set](stage47-public.jsonl) matched 1.5.9 at all six sizes. In the separate 187 HEIC and 100 JPEG XL checks, six HEIC and nine JPEG XL full images still had no output. The 100 JPEG XL cases also passed scalar comparison. The sequence checks used nine AVIF files, eight animated JPEG XL files and two progressive still images.
* All 152 [stage 64 files and pairs](stage64-images.jsonl) retained their sizes and fingerprints, including four microscopy pairs and seven negative ECW/MrSID controls. Of the 145 in the image set, 90 produced all six bitmaps. The [106 ND2 checks](stage54-nd2.jsonl) and 260 page checks retained their recorded results.
* The [256 artwork checks](stage52-artwork.jsonl) and 558 retained layered files reproduced previous outcomes, including merged images, previews and expected rejections. The 133 zoom controls compared selected regions and thumbnail outputs.
* The [HDR probe](../tools/stage61_reference.cpp) replayed 63 JPEG XT files and three gain-map JPEGs. The eight HDR results retained the expected float fingerprints and checks at different display headroom levels.

### More cross-platform controls

The [HDR and SVGA comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52678010597) used ABBA order for each gain-map pair. The pixel checks compare both versions on each architecture. All 111 [SVGA controls](stage61-svga-all.jsonl) produced visible thumbnails and consistent four-frame fingerprints across systems.

| System | RGB map 1∶1, ms | RGB map 1∶4, ms | SVGA 192 px median / p95, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 29.717 → 28.730 (-3.3%) | 102.388 → 102.882 (+0.5%) | 4.40 / 105.49 |
| Windows ARM64 | 21.970 → 21.697 (-1.2%) | 54.933 → 54.264 (-1.2%) | 4.69 / 57.37 |
| macOS 15 arm64 | 15.953 → 17.218 (+7.9%) | 59.172 → 54.174 (-8.4%) | 4.51 / 38.79 |
| macOS 26 arm64 | 16.571 → 18.786 (+13.4%) | 57.425 → 61.473 (+7.0%) | 4.33 / 35.71 |

The [Windows motion comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52678010513) and [Apple comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52687192625) used 12-frame sequences. The first Apple job could not fetch the repository on macOS 15. The Apple comparison repeated both versions on both Mac systems. The first macOS 26 measurements are also included below. Each path ran 34 trials per release across two processes per version in ABBA order. The table reports the median combined preparation and playback time in milliseconds. The viewer path includes the viewer's row representation. Frame fingerprints matched within each host.

| Host | Path | GIF | WebP | APNG |
| --- | --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | Decoder | 2.044 → 1.855 (-9.3%) | 7.880 → 7.758 (-1.5%) | 21.755 → 21.010 (-3.4%) |
| Windows x64 (AMD64) | Viewer | 2.083 → 1.815 (-12.9%) | 13.545 → 13.812 (+2.0%) | 25.710 → 25.635 (-0.3%) |
| Windows ARM64 | Decoder | 1.790 → 1.503 (-16.0%) | 5.569 → 5.690 (+2.2%) | 24.852 → 24.380 (-1.9%) |
| Windows ARM64 | Viewer | 1.858 → 1.516 (-18.4%) | 9.078 → 9.074 (-0.0%) | 27.128 → 26.893 (-0.9%) |
| macOS 15 arm64 | Decoder | 0.903 → 1.039 (+15.0%) | 6.929 → 6.017 (-13.2%) | 22.892 → 18.960 (-17.2%) |
| macOS 15 arm64 | Viewer | 1.023 → 1.055 (+3.2%) | 6.609 → 7.085 (+7.2%) | 16.487 → 18.563 (+12.6%) |
| macOS 26 arm64 | Decoder | 1.183 → 1.084 (-8.4%) | 5.200 → 5.146 (-1.0%) | 23.342 → 22.390 (-4.1%) |
| macOS 26 arm64 | Viewer | 1.242 → 1.213 (-2.3%) | 7.106 → 7.582 (+6.7%) | 21.699 → 23.758 (+9.5%) |
| macOS 26 first run | Decoder | 0.912 → 0.920 (+0.9%) | 4.433 → 3.587 (-19.1%) | 16.382 → 17.816 (+8.8%) |
| macOS 26 first run | Viewer | 0.998 → 0.928 (-7.0%) | 5.229 → 4.691 (-10.3%) | 17.064 → 17.390 (+1.9%) |

## Performance

The reference is 1.5.9. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.6.0. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 7763 64-Core Processor | 20136.31 → 20982.29 (+4.2%) | 23440.92 → 26209.70 (+11.8%) | 137103.91 → 143090.91 (+4.4%) | 24767.45 → 25994.75 (+5.0%) | 538.09 → 537.78 (-0.1%) |
| Windows ARM64 | Cobalt 100 | 27393.92 → 27873.03 (+1.7%) | 29344.10 → 31888.11 (+8.7%) | 180011.42 → 192816.51 (+7.1%) | 33297.02 → 34275.59 (+2.9%) | 537.83 → 539.92 (+0.4%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 31709.31 → 34059.83 (+7.4%) | 38431.82 → 41536.12 (+8.1%) | 158819.01 → 171512.19 (+8.0%) | 37962.63 → 40826.74 (+7.5%) | 810.15 → 807.87 (-0.3%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 41199.06 → 43499.64 (+5.6%) | 45446.13 → 43588.16 (-4.1%) | 225124.84 → 197546.52 (-12.3%) | 49293.83 → 50524.35 (+2.5%) | 901.36 → 902.85 (+0.2%) |

### Variation in CPV-2 animation scores

These are all individual scores, rounded to the nearest point. The first group ran in the order 1.5.9, 1.6.0, 1.6.0, 1.5.9. Mac hosts also ran a second group with the order reversed. Each column lists a version’s runs in chronological order. Neither the fastest nor the slowest run was discarded.

| Host | 1.5.9 | 1.6.0 |
| --- | ---: | ---: |
| Windows AMD64 | 136,149, 138,059 | 145,019, 141,163 |
| Windows ARM64 | 180,894, 179,129 | 195,754, 189,879 |
| macOS 15 | 143,816, 163,993, 174,317, 153,150 | 154,251, 178,660, 198,092, 155,046 |
| macOS 26 | 218,698, 218,156, 223,171, 240,475 | 204,859, 140,812, 237,286, 207,230 |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.5.9 → 1.6.0 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 77.40 → 79.66 | 80.96 → 79.46 | 89.97 → 83.13 |
| Windows ARM64 | 75.55 → 63.89 | 63.94 → 63.17 | 66.99 → 77.60 |
| macOS 15 arm64 | 743.46 → 291.83 | 245.70 → 189.28 | 284.56 → 234.74 |
| macOS 26 arm64 | 1044.12 → 785.82 | 759.76 → 675.51 | 909.16 → 868.14 |

The native 1.6.0 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.87 | 7.91 | 7.91 | 1031.62 |
| Windows ARM64 | 9.41 | 9.45 | 9.45 | 592.886 |
| macOS 15 arm64 | 8.08 | 9.89 | 9.92 | 341.694 |
| macOS 26 arm64 | 6.36 | 6.36 | 6.36 | 418.467 |

## Binary sizes

KiB, 1.5.9 → 1.6.0. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism. The size comparison uses the 1.5.9 package from macOS 15 and the 1.6.0 package from macOS 15. Each startup comparison uses the same host and toolchain for both versions.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7183.0 → 7157.5 | 5053.5 → 5032.5 | 13718.0 → 13671.5 | 463.0 → 463.0 |
| Windows ARM64 | 6864.5 → 6830.5 | 4718.0 → 4688.0 | 13051.0 → 12987.0 | 463.0 → 463.0 |
| macOS 15 arm64 | 6289.2 → 6289.6 | 5585.7 → 5602.2 | 6012.2 → 6018.1 | — |

## Animation presentation on Apple silicon

The [AppKit check](../tools/stage55_clock.cpp) records each assignment of the front image in an instrumented build. The probe reads the index carried by the published surface since the worker can already be ahead of it. Pixel readback and checksums run after timing. It holds playback paused, then records when the front image changes relative to its scheduled deadline over two full loops. Both versions run twice each in A B B A order on each OS. Each row covers 48 transitions per version. The checks reject early transitions, missing frames, a changed frame while paused or mismatched frame CRCs across builds or loops. These are application publication times on hosted Macs. Physical panel scanout, refresh cadence and power use are outside this measurement. Lower is better.

| Host | Animation | Median lateness ms | p95 ms | Over 5 ms |
| --- | --- | ---: | ---: | ---: |
| macOS 15 | GIF | 0.750 → 0.348 (-53.7%) | 1.899 → 1.327 (-30.1%) | 0 → 0 |
| macOS 15 | WebP | 0.917 → 0.307 (-66.5%) | 2.107 → 0.869 (-58.8%) | 0 → 0 |
| macOS 15 | APNG | 0.570 → 0.366 (-35.8%) | 1.571 → 1.701 (+8.3%) | 0 → 0 |
| macOS 15 | **Combined** | 0.636 → 0.339 (-46.6%) | 1.946 → 1.365 (-29.9%) | 0 → 0 |
| macOS 26 | GIF | 0.564 → 0.495 (-12.2%) | 1.975 → 1.381 (-30.1%) | 0 → 0 |
| macOS 26 | WebP | 0.425 → 0.757 (+78.2%) | 2.055 → 1.937 (-5.8%) | 0 → 0 |
| macOS 26 | APNG | 0.370 → 0.289 (-21.9%) | 1.628 → 1.067 (-34.5%) | 0 → 0 |
| macOS 26 | **Combined** | 0.456 → 0.420 (-7.8%) | 1.953 → 1.659 (-15.1%) | 0 → 0 |

### Preparation and memory

The [split measurement](../tools/stage55_motion.cpp) uses the same three 12-frame CPV-2 sequences in native C++. Each version runs in four processes with nine measurements per sequence per process. The table compares the 1.5.9 and 1.6.0 viewer paths, including compact-frame expansion. Prepare includes the player and the first image. Active time sums preparation and the next eleven advances inside each run, with no waiting, drawing or hashing on the clock. RSS is the median resident size sampled with the player alive after the last frame. It includes allocator state from earlier sequences. CPV-2 timing in the separate table uses the public decoders and the unchanged benchmark rules. Both paths must match every recorded image digest. Expanding compact rows shifts some work to later frames on the worker queue. Percentage changes are omitted for baselines below 0.01 ms.

| Host | Sequence | Prepare ms | Eleven advances ms | Active median ms | Active p95 ms | RSS MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | GIF | 1.043 → 0.982 (-5.9%) | 1.093 → 1.027 (-6.1%) | 2.283 → 1.976 (-13.5%) | 8.818 → 6.714 (-23.9%) | 17.508 → 17.320 (-1.1%) |
| macOS 15 | WebP | 7.618 → 8.590 (+12.8%) | 3.015 → 4.453 (+47.7%) | 10.587 → 13.370 (+26.3%) | 16.167 → 21.208 (+31.2%) | 92.617 → 94.164 (+1.7%) |
| macOS 15 | APNG | 28.704 → 23.679 (-17.5%) | 3.436 → 3.469 (+1.0%) | 31.938 → 27.467 (-14.0%) | 49.231 → 36.082 (-26.7%) | 147.375 → 140.797 (-4.5%) |
| macOS 26 | GIF | 0.644 → 0.703 (+9.3%) | 0.421 → 0.565 (+34.1%) | 1.113 → 1.346 (+20.9%) | 7.346 → 7.247 (-1.4%) | 11.047 → 11.031 (-0.1%) |
| macOS 26 | WebP | 5.495 → 5.798 (+5.5%) | 2.494 → 2.963 (+18.8%) | 8.216 → 8.772 (+6.8%) | 12.507 → 18.547 (+48.3%) | 75.000 → 74.508 (-0.7%) |
| macOS 26 | APNG | 22.981 → 24.960 (+8.6%) | 2.081 → 2.056 (-1.2%) | 24.779 → 26.846 (+8.3%) | 34.146 → 45.880 (+34.4%) | 109.578 → 109.484 (-0.1%) |

### Extended presentation check on macOS 15

A [separate timing job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52678010559) used the same playback code and AppKit entry point on a separate macOS 15.8.3 runner (Apple M1 (Virtual)). It started 16 processes per version in four blocks of A B B A B A A B. Each process ran two loops of each animation. All 1,152 transitions per version matched the index and pixel CRC of the original check. No frame changed early. The table keeps the two measurements separate. Each format has 384 observations per build. The last column counts process pairs where the median delay was lower in 1.6.0.

| Animation | Median lateness ms | p95 ms | p99 ms | Over 5 ms | Lower medians out of 16 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF | 0.144 → 0.125 | 1.602 → 1.822 | 27.694 → 5.960 | 11 → 7 | 10 |
| Animated WebP | 0.137 → 0.133 | 1.217 → 0.744 | 5.452 → 2.544 | 4 → 2 | 9 |
| APNG | 0.148 → 0.148 | 1.668 → 1.737 | 9.744 → 5.132 | 7 → 4 | 7 |
| **Combined** | 0.142 → 0.136 | 1.602 → 1.672 | 10.847 → 5.132 | 22 → 13 | 8 |

## Paired frame handoff on macOS 26

The [macOS 26.7.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52678535980) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 54.966 → 56.438 (+2.7%) | 71.810 → 73.558 (+2.4%) | 4 |
| PNG 12 MP | 40.080 → 39.134 (-2.4%) | 50.325 → 51.047 (+1.4%) | 5 |
| WebP 12 MP | 82.435 → 81.031 (-1.7%) | 111.037 → 97.722 (-12.0%) | 4 |
| GIF | 2.095 → 2.219 (+5.9%) | 3.885 → 3.522 (-9.3%) | 3 |
| Animated WebP | 9.425 → 9.417 (-0.1%) | 13.104 → 13.836 (+5.6%) | 3 |
| APNG | 25.910 → 25.969 (+0.2%) | 29.417 → 40.158 (+36.5%) | 3 |
| GIF decoder | 1.279 → 1.197 (-6.4%) | 2.274 → 2.234 (-1.8%) | 4 |
| WebP animation decoder | 5.224 → 5.222 (-0.0%) | 7.405 → 8.533 (+15.2%) | 4 |
| APNG decoder | 20.154 → 20.869 (+3.5%) | 25.608 → 30.286 (+18.3%) | 2 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 0.670 → 0.743 (+11.0%) | 1.460 → 1.398 (-4.3%) | 0.045 → 0.057 (+26.6%) |
| Animated WebP | 3.863 → 3.717 (-3.8%) | 0.004 → 0.004 (-1.9%) | 5.204 → 5.451 (+4.8%) |
| APNG | 20.429 → 20.631 (+1.0%) | 0.004 → 0.005 (+20.2%) | 5.185 → 5.252 (+1.3%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Camera timings

The [paired camera job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52678973136) tests the six [Kodak K25 captures](stage60-colour.json) and [26 additional RAW files](stage60-camera-inputs.jsonl). The latter cover nine formats using copies verified by size and SHA-256 against the [1.5.4 ledger](stage59-cameras.csv). This is the same 26-file set as in the 1.5.9 timing report. The measurements compare the two versions running on the same machine with the same samples. Comparing these absolute numbers with an earlier report would mix different files and hosts.

The camera probe runs A B B A B A A B on each file. Each value is the geometric mean of per-file medians, in ms. Lower values are faster. File transfer, loading the file into memory and output hashing are excluded. The thumbnail request uses a 256 px bound and precedes full display.

| System | K25 open | K25 thumbnail | Other RAW open | Other RAW thumbnail |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2.245 → 2.175 (-3.1%) | 3.152 → 3.156 (+0.1%) | 297.952 → 297.099 (-0.3%) | 20.526 → 20.526 (-0.0%) |
| Windows ARM64 | 2.445 → 2.438 (-0.3%) | 3.236 → 3.229 (-0.2%) | 165.415 → 165.138 (-0.2%) | 19.376 → 19.383 (+0.0%) |
| macOS 15 arm64 | 1.674 → 1.694 (+1.2%) | 2.600 → 2.654 (+2.1%) | 251.179 → 245.521 (-2.3%) | 18.410 → 18.853 (+2.4%) |
| macOS 26 arm64 | 2.100 → 1.943 (-7.5%) | 2.347 → 2.629 (+12.0%) | 231.410 → 229.618 (-0.8%) | 17.513 → 17.468 (-0.3%) |

All 26 sensor hashes agreed with the saved sensor buffers on all hosts. Within each comparison both versions produced the same display and thumbnail fingerprints. The six K25 captures matched the calibrated 1.5.9 reference for both versions. The [time and digest records](stage65-camera-timings.json) include the individual measurements.

## Interleaved Quick Look requests

The [native file test](../tools/stage64_scrub.cpp) calls the Quick Look provider’s thumbnail function directly, without the Finder or OS thumbnail cache. Four generated inputs fit the byte budget together. Each process visits the four files nine times at 256 px, then changes the requested edge. The timer includes file access, comparison and returning the bitmap. Input generation, pixel verification and file creation are outside the timer. This is a repeated folder workload. The first visit and unrelated first-file measurements are separate.

Four processes per version ran in the order ABBA BAAB, with A denoting 1.5.9. Times in milliseconds are medians of the process medians. A round comprises all four visits. The hash for each input matched across versions and the in-process checks compared the pixel buffers byte for byte.

| macOS | File | First 1.5.9 | First 1.6.0 | Repeat 1.5.9 | Repeat 1.6.0 | Repeat time |
|---|---|---:|---:|---:|---:|---:|
| 15.8.3 | JPEG 12 MP | 24.202 | 23.343 | 0.418 | 0.398 | -4.9% |
| 15.8.3 | PNG 4 MP RGB | 4.394 | 4.506 | 0.069 | 0.098 | +43.0% |
| 15.8.3 | PNG 12 MP RGBA | 44.320 | 50.917 | 0.697 | 0.832 | +19.3% |
| 15.8.3 | WebP 12 MP | 115.381 | 110.773 | 0.187 | 0.247 | +31.9% |
| 15.8.3 | **Four files** | 194.093 | 196.638 | 1.445 | 1.632 | +12.9% |
| 26.7.3 | JPEG 12 MP | 21.454 | 21.680 | 0.374 | 0.361 | -3.4% |
| 26.7.3 | PNG 4 MP RGB | 6.500 | 5.817 | 0.085 | 0.084 | -0.5% |
| 26.7.3 | PNG 12 MP RGBA | 40.371 | 42.450 | 0.607 | 0.617 | +1.7% |
| 26.7.3 | WebP 12 MP | 103.122 | 110.218 | 0.232 | 0.185 | -20.4% |
| 26.7.3 | **Four files** | 170.427 | 183.716 | 1.433 | 1.309 | -8.7% |

## Existing scientific and texture samples

The public [texture](../tests/p63_texture_corpus.jsonl), [scientific](../tests/p66_scientific_corpus.jsonl), [XISF](stage43-xisf.jsonl) and [legacy](../tests/p64_legacy_corpus.jsonl) manifests identify the inputs. The [change list](stage65-scientific-changes.csv) includes differences in dimensions or BGRA fingerprints at all six output sizes. The table counts bitmaps, including any partial results. Failure to display does not establish a corrupt input.

| Family | Files | Full 1.5.9 → 1.6.0 | 96 px | 256 px | Changed files |
| --- | ---: | ---: | ---: | ---: | ---: |
| astc | 100 | 83 → 83 | 83 → 83 | 83 → 83 | 0 |
| basis | 87 | 52 → 52 | 52 → 52 | 52 → 52 | 0 |
| czi | 4 | 4 → 4 | 4 → 4 | 4 → 4 | 0 |
| dcm | 147 | 114 → 114 | 114 → 114 | 114 → 114 | 0 |
| dds | 115 | 112 → 112 | 112 → 112 | 112 → 112 | 0 |
| fits | 154 | 111 → 111 | 111 → 111 | 111 → 111 | 0 |
| jls | 29 | 23 → 23 | 23 → 23 | 23 → 23 | 0 |
| ktx | 104 | 104 → 104 | 104 → 104 | 104 → 104 | 0 |
| ktx2 | 104 | 93 → 93 | 93 → 93 | 93 → 93 | 0 |
| map | 19 | 2 → 2 | 2 → 2 | 2 → 2 | 0 |
| nii | 10 | 10 → 10 | 10 → 10 | 10 → 10 | 0 |
| nii.gz | 100 | 100 → 100 | 100 → 100 | 100 → 100 | 0 |
| nrrd | 15 | 15 → 15 | 15 → 15 | 15 → 15 | 0 |
| ome.tif | 1 | 1 → 1 | 1 → 1 | 1 → 1 | 0 |
| ome.tiff | 3 | 3 → 3 | 3 → 3 | 3 → 3 | 0 |
| svs | 3 | 2 → 2 | 2 → 2 | 2 → 2 | 0 |
| xisf | 198 | 187 → 187 | 186 → 186 | 186 → 186 | 0 |
| **Total** | 1,193 | 1,016 → 1,016 | 1,015 → 1,015 | 1,015 → 1,015 | 0 |

## Documents and drawings

The [public manifest](stage53-documents.jsonl) pins the source URLs, lengths and SHA-256 digests. The local AMD64 replay compares a fresh read with the recorded 1.5.9 outputs for the same bytes. For every available first page and thumbnail the [native probe](../tools/stage42_replay.cpp) records the dimensions and a fingerprint of all BGRA bytes. At 96, 128, 256, 512 and 1,024 pixels the in-memory and streamed thumbnail paths must agree byte for byte. A changed output means a different size or fingerprint at one or more sizes. The [change list](stage65-document-changes.csv) records all such cases.

| Format | Files | First image 1.5.9 → 1.6.0 | All five thumbnails | Changed files | Lost outputs |
| --- | ---: | ---: | ---: | ---: | ---: |
| PDF | 2,047 | 1,892 → 1,892 | 1,892 → 1,892 | 0 | 0 |
| DjVu | 179 | 81 → 81 | 81 → 81 | 0 | 0 |
| JBIG2 | 50 | 42 → 42 | 42 → 42 | 0 | 0 |
| PS | 230 | 40 → 40 | 40 → 40 | 0 | 0 |
| EPS | 100 | 68 → 68 | 68 → 68 | 0 | 0 |
| XPS | 100 | 99 → 99 | 99 → 99 | 0 | 0 |
| DXF | 249 | 209 → 209 | 209 → 209 | 0 | 0 |
| EMF | 100 | 78 → 78 | 78 → 78 | 0 | 0 |
| WMF | 100 | 90 → 90 | 90 → 90 | 0 | 0 |
| **Total** | 3,155 | 2,599 → 2,599 | 2,599 → 2,599 | 0 | 0 |

The replay contains incomplete documents, unsupported features and format probes. 556 files still did not produce a first image. This check cannot establish visual accuracy on every page. It does not treat an unavailable result as a displayed page.

## File timing on local AMD64

The [paired measurements](stage65-paired-images.jsonl) cover selected files from the scientific and texture sets. Each row stores pairs of full display and 256 px streamed thumbnail times in microseconds. In each family the eligible inputs were sorted by pixel count and SHA-256 and sampled at the quarter, half and three-quarter positions, omitting duplicate selections. A control had to display at all six sizes in 1.5.9, have 0.38–17 MP and use fewer than 40 million bytes. Only the families in the table were timed.

The [replay tool](../tools/stage42_replay.cpp) ran as a new process each time, in three ABBA BAAB blocks per file. Input reads are outside the timer. The timed operations include computing a fingerprint. All six pixel fingerprints and dimensions matched. Values are geometric means of per-file medians, in milliseconds. A small sample does not predict a folder-wide gain.

| Family | Files | Full 1.5.9 → 1.6.0 | Thumbnail 1.5.9 → 1.6.0 |
| --- | ---: | ---: | ---: |
| BASIS | 3 | 30.008 → 26.744 (-10.9%) | 19.322 → 16.636 (-13.9%) |
| CZI | 2 | 36.532 → 12.665 (-65.3%) | 62.618 → 9.882 (-84.2%) |
| DICOM | 3 | 154.237 → 105.890 (-31.3%) | 180.183 → 77.640 (-56.9%) |
| DDS | 3 | 66.680 → 52.764 (-20.9%) | 0.956 → 0.841 (-12.1%) |
| FITS | 3 | 39.651 → 43.855 (+10.6%) | 21.577 → 25.111 (+16.4%) |
| KTX | 3 | 29.153 → 29.660 (+1.7%) | 1.370 → 1.906 (+39.2%) |
| KTX2 | 3 | 88.409 → 59.829 (-32.3%) | 33.712 → 23.855 (-29.2%) |
| XISF | 3 | 100.022 → 113.880 (+13.9%) | 77.653 → 63.474 (-18.3%) |

## Time to first display

The [test entry point](../tools/stage52_paint.cpp) calls the original AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The test uses a disposable checkout. The release contains no timing entry point. The command-line test supplies a file at process entry. The deferred test supplies the name through a test environment variable and requests the file immediately after AppKit finishes launching. Earlier tests which passed the file on the command line could let AppKit request it ahead of the test callback. This version checks that there has been no earlier request. Compare versions within this run. It reports both the total time and the portion after the request. The ready-window test pumps the event loop for 350 ms before requesting the first file. For each scenario and input, eight fresh processes run in a balanced order. Each cell gives the median of four times in ms per version. Timing starts inside the C++ entry point and ends when the AppKit display call returns. The filesystem cache stays enabled. This excludes earlier loader work and physical monitor latency.

The summary is the geometric mean of 15 per-file medians. A separate pooled p95 uses the nearest rank across the 60 individual times per build and scenario. The additional GIF row covers its first frame and stays outside both aggregates. Lower times are better.

### macOS 15 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52678536004)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 172.08 → 156.58 (-9.01%) | 256.79 → 224.44 (-12.60%) | 69.51 → 66.48 (-4.36%) | 53.28 → 66.90 (+25.56%) |
| JPEG 24 MP progressive | 299.18 → 235.59 (-21.26%) | 329.89 → 355.68 (+7.82%) | 175.53 → 204.65 (+16.59%) | 162.39 → 160.95 (-0.89%) |
| JPEG 48 MP baseline | 244.09 → 239.97 (-1.69%) | 224.82 → 203.51 (-9.48%) | 77.56 → 79.00 (+1.86%) | 81.25 → 76.79 (-5.49%) |
| PNG 4 MP RGB | 254.44 → 170.82 (-32.87%) | 177.08 → 162.22 (-8.40%) | 41.01 → 45.20 (+10.23%) | 17.21 → 17.43 (+1.24%) |
| PNG 12 MP RGBA | 218.51 → 213.73 (-2.19%) | 197.99 → 176.09 (-11.06%) | 58.40 → 55.16 (-5.55%) | 60.93 → 60.08 (-1.39%) |
| WebP 4 MP lossless | 215.89 → 193.87 (-10.20%) | 175.23 → 142.30 (-18.79%) | 42.33 → 36.42 (-13.97%) | 9.58 → 11.13 (+16.23%) |
| WebP 12 MP lossy | 212.30 → 204.37 (-3.73%) | 250.53 → 231.51 (-7.59%) | 101.85 → 99.66 (-2.15%) | 92.90 → 99.98 (+7.61%) |
| HEIC 12 MP 8-bit | 202.13 → 178.25 (-11.81%) | 254.77 → 212.70 (-16.51%) | 91.31 → 94.63 (+3.63%) | 88.26 → 88.37 (+0.13%) |
| HEIC 48 MP 10-bit | 407.05 → 380.58 (-6.50%) | 470.45 → 460.03 (-2.21%) | 314.92 → 332.36 (+5.54%) | 305.11 → 302.90 (-0.72%) |
| AVIF 4 MP 8-bit | 182.32 → 147.17 (-19.28%) | 244.22 → 222.20 (-9.02%) | 102.09 → 116.89 (+14.50%) | 105.94 → 103.46 (-2.34%) |
| AVIF 12 MP 10-bit | 284.01 → 266.53 (-6.16%) | 311.25 → 306.49 (-1.53%) | 189.97 → 196.80 (+3.60%) | 199.74 → 182.41 (-8.68%) |
| JPEG XL 12 MP lossy | 168.47 → 154.78 (-8.12%) | 152.03 → 145.40 (-4.36%) | 44.68 → 47.01 (+5.21%) | 37.64 → 40.91 (+8.69%) |
| JPEG XL 24 MP lossless | 170.37 → 176.86 (+3.81%) | 184.39 → 145.41 (-21.14%) | 55.04 → 50.77 (-7.75%) | 43.20 → 47.50 (+9.95%) |
| GIF 800 x 600 | 162.79 → 138.75 (-14.77%) | 159.44 → 133.02 (-16.57%) | 36.30 → 40.55 (+11.68%) | 7.91 → 7.57 (-4.28%) |
| BMP 12 MP | 166.52 → 168.77 (+1.35%) | 166.17 → 142.09 (-14.50%) | 43.99 → 40.72 (-7.42%) | 23.60 → 22.93 (-2.81%) |
| BMP 48 MP | 192.74 → 181.05 (-6.06%) | 181.53 → 166.12 (-8.49%) | 51.66 → 54.64 (+5.78%) | 44.25 → 34.36 (-22.34%) |
| **Geometric mean** | 218.75 → 198.15 (-9.42%) | 227.47 → 205.94 (-9.46%) | 79.23 → 80.32 (+1.38%) | 61.21 → 61.87 (+1.08%) |
| **Pooled p95** | 381.10 → 361.57 (-5.12%) | 428.10 → 429.44 (+0.31%) | 305.75 → 287.77 (-5.88%) | 289.13 → 291.34 (+0.77%) |

The 64 launches with a command-line file generated 64 open requests in 1.5.9 and 64 in 1.6.0. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

### macOS 26 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52678535980)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 394.16 → 347.82 (-11.75%) | 524.42 → 425.90 (-18.79%) | 175.83 → 165.31 (-5.99%) | 115.40 → 123.37 (+6.90%) |
| JPEG 24 MP progressive | 547.42 → 510.44 (-6.75%) | 640.65 → 556.88 (-13.08%) | 310.49 → 283.06 (-8.84%) | 273.86 → 253.57 (-7.41%) |
| JPEG 48 MP baseline | 535.09 → 477.79 (-10.71%) | 1223.89 → 1320.64 (+7.91%) | 315.71 → 330.42 (+4.66%) | 267.88 → 260.78 (-2.65%) |
| PNG 4 MP RGB | 336.00 → 269.00 (-19.94%) | 416.95 → 299.58 (-28.15%) | 108.72 → 73.33 (-32.55%) | 41.31 → 39.64 (-4.06%) |
| PNG 12 MP RGBA | 422.43 → 346.84 (-17.89%) | 422.49 → 361.49 (-14.44%) | 163.60 → 130.80 (-20.05%) | 111.01 → 110.56 (-0.40%) |
| WebP 4 MP lossless | 345.31 → 277.84 (-19.54%) | 390.60 → 333.46 (-14.63%) | 107.97 → 81.70 (-24.32%) | 43.91 → 44.40 (+1.10%) |
| WebP 12 MP lossy | 393.77 → 342.26 (-13.08%) | 554.73 → 489.45 (-11.77%) | 219.02 → 191.75 (-12.45%) | 148.08 → 162.86 (+9.98%) |
| HEIC 12 MP 8-bit | 391.53 → 378.57 (-3.31%) | 495.19 → 389.19 (-21.41%) | 213.26 → 154.61 (-27.50%) | 129.53 → 127.60 (-1.49%) |
| HEIC 48 MP 10-bit | 1333.86 → 966.17 (-27.57%) | 1401.18 → 1480.58 (+5.67%) | 496.49 → 474.42 (-4.44%) | 456.21 → 451.72 (-0.98%) |
| AVIF 4 MP 8-bit | 389.80 → 335.00 (-14.06%) | 439.79 → 349.45 (-20.54%) | 177.34 → 130.79 (-26.25%) | 137.44 → 130.89 (-4.76%) |
| AVIF 12 MP 10-bit | 426.35 → 365.95 (-14.17%) | 674.99 → 500.11 (-25.91%) | 363.32 → 257.18 (-29.21%) | 252.43 → 275.56 (+9.16%) |
| JPEG XL 12 MP lossy | 412.07 → 346.54 (-15.90%) | 447.07 → 347.67 (-22.23%) | 162.64 → 124.70 (-23.33%) | 85.98 → 93.62 (+8.89%) |
| JPEG XL 24 MP lossless | 461.54 → 401.62 (-12.98%) | 524.65 → 387.25 (-26.19%) | 218.76 → 162.40 (-25.76%) | 148.28 → 149.67 (+0.94%) |
| GIF 800 x 600 | 355.95 → 306.74 (-13.82%) | 348.54 → 274.01 (-21.38%) | 91.82 → 58.48 (-36.32%) | 27.14 → 30.31 (+11.69%) |
| BMP 12 MP | 402.84 → 347.49 (-13.74%) | 415.03 → 321.04 (-22.65%) | 152.98 → 105.87 (-30.80%) | 256.00 → 164.29 (-35.82%) |
| BMP 48 MP | 552.46 → 540.86 (-2.10%) | 578.30 → 520.16 (-10.05%) | 308.07 → 267.30 (-13.23%) | 422.24 → 414.79 (-1.76%) |
| **Geometric mean** | 458.01 → 394.81 (-13.80%) | 563.21 → 471.20 (-16.34%) | 212.77 → 171.57 (-19.37%) | 154.96 → 151.59 (-2.17%) |
| **Pooled p95** | 1216.54 → 739.14 (-39.24%) | 1373.35 → 1470.73 (+7.09%) | 496.14 → 472.30 (-4.81%) | 450.57 → 443.79 (-1.50%) |

The 64 launches with a command-line file generated 64 open requests in 1.5.9 and 64 in 1.6.0. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

## Apple silicon file and thumbnail latency

The interleaved comparison uses the [desktop file interfaces](../tools/stage25_mac_io.cpp) in fresh processes. The four generated CPV-2 files are identical for both versions. No input generation, comparison, process start or drawing time is in these measurements. OS cache stays on. For each file the two builds alternate in a balanced order with six processes per version. This run includes the release decoder and thumbnail changes.

Each cell shows 1.5.9 → 1.6.0 in milliseconds unless noted. First open includes reading the file. Repeat uses the next five opens in the same process. A 64 MiB decoded-image budget means the large files generally require another decode. The first thumbnail measurement at each size is a cache miss. Repeat times include rereading and comparing the complete compressed file before returning a cached bitmap. A new Quick Look process or another file can prevent reuse.

### macOS 15

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52678536004)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 68.66 → 69.19 (+0.77%) | 72.76 → 83.02 (+14.11%) | 0.0739 → 0.0750 (+1.47%) | 179.48 → 179.48 (+0.00%) |
| HEIC 48 MP, 10-bit | 274.20 → 272.22 (-0.72%) | 297.71 → 347.72 (+16.80%) | 269.0090 → 269.0145 (+0.00%) | 357.13 → 355.15 (-0.56%) |
| JPEG XL 12 MP, VarDCT | 23.59 → 21.20 (-10.12%) | 27.16 → 25.71 (-5.32%) | 0.1252 → 0.1254 (+0.17%) | 123.97 → 123.23 (-0.60%) |
| JPEG XL 24 MP, Modular | 30.65 → 29.55 (-3.60%) | 34.20 → 35.22 (+2.98%) | 27.5013 → 25.7419 (-6.40%) | 108.53 → 109.13 (+0.55%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 71.15 → 69.71 (-2.03%) | 80.92 → 96.05 (+18.70%) | 0.0132 → 0.0135 (+2.21%) | 0.0762 → 0.0796 (+4.48%) |
| HEIC 12 MP, 8-bit | 128 | 70.35 → 71.77 (+2.02%) | 79.24 → 98.20 (+23.93%) | 0.0138 → 0.0143 (+3.77%) | 0.0811 → 0.0815 (+0.49%) |
| HEIC 12 MP, 8-bit | 256 | 68.76 → 70.87 (+3.07%) | 82.69 → 75.08 (-9.21%) | 0.0164 → 0.0163 (-0.89%) | 0.0974 → 0.0980 (+0.58%) |
| HEIC 12 MP, 8-bit | 512 | 77.27 → 70.21 (-9.14%) | 83.96 → 87.42 (+4.13%) | 0.0295 → 0.0285 (-3.46%) | 0.1802 → 0.1441 (-20.00%) |
| HEIC 12 MP, 8-bit | 1024 | 77.83 → 73.87 (-5.08%) | 82.13 → 87.45 (+6.48%) | 0.2550 → 0.2330 (-8.64%) | 0.3572 → 0.3401 (-4.78%) |
| JPEG XL 12 MP, VarDCT | 96 | 25.90 → 25.08 (-3.19%) | 30.03 → 31.71 (+5.60%) | 0.0345 → 0.0360 (+4.41%) | 0.1795 → 0.1401 (-21.92%) |
| JPEG XL 12 MP, VarDCT | 128 | 23.76 → 27.00 (+13.65%) | 27.47 → 37.03 (+34.79%) | 0.0399 → 0.0354 (-11.23%) | 0.1395 → 0.1500 (+7.56%) |
| JPEG XL 12 MP, VarDCT | 256 | 25.72 → 25.35 (-1.44%) | 26.74 → 30.59 (+14.40%) | 0.0368 → 0.0380 (+3.11%) | 0.2129 → 0.1779 (-16.48%) |
| JPEG XL 12 MP, VarDCT | 512 | 25.01 → 23.74 (-5.09%) | 27.69 → 29.43 (+6.29%) | 0.0483 → 0.0512 (+5.99%) | 0.2001 → 0.2009 (+0.39%) |
| JPEG XL 12 MP, VarDCT | 1024 | 30.34 → 28.59 (-5.75%) | 39.86 → 32.98 (-17.26%) | 0.3004 → 0.2696 (-10.26%) | 0.4686 → 0.4027 (-14.05%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### macOS 26

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52678535980)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 59.63 → 61.13 (+2.53%) | 70.78 → 66.29 (-6.34%) | 0.0772 → 0.0861 (+11.52%) | 137.10 → 137.05 (-0.03%) |
| HEIC 48 MP, 10-bit | 235.18 → 246.80 (+4.94%) | 252.06 → 265.66 (+5.39%) | 201.7410 → 210.0505 (+4.12%) | 346.73 → 346.75 (+0.00%) |
| JPEG XL 12 MP, VarDCT | 24.38 → 22.55 (-7.50%) | 28.38 → 27.89 (-1.71%) | 0.1336 → 0.1310 (-1.98%) | 112.91 → 112.82 (-0.08%) |
| JPEG XL 24 MP, Modular | 30.64 → 31.25 (+2.01%) | 32.87 → 32.43 (-1.34%) | 23.2395 → 23.6410 (+1.73%) | 107.89 → 108.42 (+0.49%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 51.98 → 52.38 (+0.76%) | 53.54 → 55.04 (+2.82%) | 0.0139 → 0.0148 (+6.45%) | 0.0710 → 0.0937 (+31.99%) |
| HEIC 12 MP, 8-bit | 128 | 51.09 → 52.17 (+2.10%) | 58.24 → 54.08 (-7.14%) | 0.0152 → 0.0149 (-2.05%) | 0.0714 → 0.0709 (-0.70%) |
| HEIC 12 MP, 8-bit | 256 | 54.32 → 56.38 (+3.78%) | 56.69 → 58.12 (+2.52%) | 0.0171 → 0.0174 (+1.83%) | 0.0796 → 0.0803 (+0.97%) |
| HEIC 12 MP, 8-bit | 512 | 52.59 → 52.39 (-0.38%) | 61.16 → 61.91 (+1.22%) | 0.0285 → 0.0286 (+0.07%) | 0.1616 → 0.1785 (+10.43%) |
| HEIC 12 MP, 8-bit | 1024 | 61.01 → 56.29 (-7.74%) | 75.32 → 72.27 (-4.05%) | 0.0883 → 0.0907 (+2.71%) | 0.1629 → 0.1627 (-0.08%) |
| JPEG XL 12 MP, VarDCT | 96 | 21.66 → 20.58 (-4.98%) | 23.01 → 22.20 (-3.52%) | 0.0395 → 0.0403 (+2.00%) | 0.1370 → 0.1491 (+8.79%) |
| JPEG XL 12 MP, VarDCT | 128 | 21.21 → 20.53 (-3.23%) | 22.97 → 22.97 (-0.02%) | 0.0366 → 0.0421 (+15.14%) | 0.1456 → 0.1606 (+10.27%) |
| JPEG XL 12 MP, VarDCT | 256 | 24.57 → 23.87 (-2.85%) | 26.59 → 26.77 (+0.67%) | 0.0379 → 0.0377 (-0.38%) | 0.1611 → 0.1573 (-2.33%) |
| JPEG XL 12 MP, VarDCT | 512 | 21.91 → 22.30 (+1.77%) | 26.02 → 25.25 (-2.96%) | 0.0545 → 0.0833 (+52.95%) | 0.2481 → 0.3228 (+30.12%) |
| JPEG XL 12 MP, VarDCT | 1024 | 27.40 → 23.74 (-13.36%) | 36.60 → 26.97 (-26.30%) | 0.1332 → 0.1316 (-1.17%) | 0.4652 → 0.4775 (+2.64%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### Public HEIC and JPEG XL files on macOS 15

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52678536004) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 173.13 → 170.73 (-1.39%) | 8.18 → 8.02 (-1.90%) | 0.3517 → 0.4184 (+18.96%) |
| HEIC 381c81913d9f | 8000×6000 | 968.08 → 1015.61 (+4.91%) | 986.34 → 1012.56 (+2.66%) | 1000.8455 → 1059.8300 (+5.89%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 213.72 → 234.62 (+9.78%) | 212.22 → 214.17 (+0.92%) | 0.4295 → 0.3671 (-14.53%) |
| HEIC d4ca85af5574 | 4032×3024 | 476.88 → 482.94 (+1.27%) | 8.32 → 8.55 (+2.74%) | 8.3098 → 8.3856 (+0.91%) |
| HEIC 183072b6bdb7 | 3024×4032 | 892.74 → 772.39 (-13.48%) | 859.07 → 781.42 (-9.04%) | 871.9475 → 821.1275 (-5.83%) |
| HEIC 4a604f5f28de | 3000×4000 | 143.64 → 150.02 (+4.44%) | 4.39 → 4.55 (+3.61%) | 4.6447 → 4.3865 (-5.56%) |
| HEIC 6a185aa94b51 | 7008×4672 | 2181.53 → 2271.32 (+4.12%) | 120.30 → 108.62 (-9.71%) | 117.3790 → 109.4325 (-6.77%) |
| HEIC 7d677d740f93 | 3024×4032 | 547.20 → 520.96 (-4.80%) | 544.01 → 505.54 (-7.07%) | 518.8475 → 577.5465 (+11.31%) |
| JXL 69d2f377330a | 2268×1512 | 410.17 → 415.03 (+1.18%) | 395.39 → 433.61 (+9.67%) | 0.5617 → 0.5465 (-2.72%) |
| JXL e1772c603a30 | 2268×1512 | 388.78 → 424.07 (+9.08%) | 409.19 → 424.40 (+3.72%) | 0.6346 → 0.5806 (-8.52%) |
| JXL a30abf0a98a7 | 2268×1512 | 473.82 → 473.87 (+0.01%) | 463.03 → 443.55 (-4.21%) | 1.0352 → 1.0440 (+0.85%) |
| JXL b86339533a63 | 2268×1512 | 536.61 → 553.27 (+3.10%) | 525.72 → 514.44 (-2.15%) | 0.7604 → 0.5451 (-28.32%) |
| JXL f626d866323d | 2268×1512 | 393.64 → 392.37 (-0.32%) | 378.85 → 394.43 (+4.11%) | 0.5579 → 0.5804 (+4.04%) |
| JXL fc2f06a2c3ef | 2268×1512 | 129.10 → 137.44 (+6.46%) | 15.64 → 16.61 (+6.18%) | 0.0903 → 0.1205 (+33.44%) |
| JXL 9ecb01bed20c | 2268×1512 | 116.06 → 113.39 (-2.30%) | 116.56 → 119.28 (+2.33%) | 0.2200 → 0.2158 (-1.90%) |
| JXL 0ff5da49a712 | 2268×1512 | 74.49 → 75.02 (+0.72%) | 73.99 → 76.05 (+2.78%) | 0.2130 → 0.2017 (-5.30%) |
| **HEIC geometric mean** | 8 inputs | 475.53 → 477.31 (+0.37%) | 87.74 → 85.67 (-2.37%) | 27.3144 → 27.3241 (+0.04%) |
| **JXL geometric mean** | 8 inputs | 254.88 → 260.44 (+2.18%) | 194.08 → 199.36 (+2.72%) | 0.4006 → 0.3913 (-2.31%) |

### Public HEIC and JPEG XL files on macOS 26

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52678535980) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 143.97 → 145.28 (+0.91%) | 7.69 → 7.31 (-4.91%) | 0.1953 → 0.1340 (-31.37%) |
| HEIC 381c81913d9f | 8000×6000 | 858.63 → 855.86 (-0.32%) | 888.44 → 974.36 (+9.67%) | 962.0795 → 946.7965 (-1.59%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 199.11 → 199.47 (+0.18%) | 194.98 → 188.11 (-3.52%) | 0.2302 → 0.2285 (-0.76%) |
| HEIC d4ca85af5574 | 4032×3024 | 567.96 → 569.57 (+0.28%) | 8.28 → 8.33 (+0.59%) | 8.1725 → 8.1092 (-0.77%) |
| HEIC 183072b6bdb7 | 3024×4032 | 948.53 → 938.82 (-1.02%) | 983.19 → 885.75 (-9.91%) | 940.4330 → 939.3445 (-0.12%) |
| HEIC 4a604f5f28de | 3000×4000 | 158.16 → 161.29 (+1.98%) | 4.14 → 5.63 (+35.98%) | 4.3537 → 5.8314 (+33.94%) |
| HEIC 6a185aa94b51 | 7008×4672 | 2233.78 → 2261.82 (+1.26%) | 118.90 → 111.33 (-6.37%) | 109.5910 → 119.3955 (+8.95%) |
| HEIC 7d677d740f93 | 3024×4032 | 603.13 → 508.54 (-15.68%) | 528.37 → 520.87 (-1.42%) | 492.2025 → 527.6430 (+7.20%) |
| JXL 69d2f377330a | 2268×1512 | 410.00 → 405.53 (-1.09%) | 434.95 → 434.38 (-0.13%) | 0.7122 → 0.7119 (-0.05%) |
| JXL e1772c603a30 | 2268×1512 | 454.25 → 456.53 (+0.50%) | 429.59 → 459.60 (+6.98%) | 1.1948 → 1.3826 (+15.72%) |
| JXL a30abf0a98a7 | 2268×1512 | 489.31 → 474.90 (-2.95%) | 466.08 → 473.13 (+1.51%) | 0.5134 → 0.5572 (+8.52%) |
| JXL b86339533a63 | 2268×1512 | 599.47 → 586.55 (-2.16%) | 552.71 → 648.82 (+17.39%) | 0.7166 → 1.3435 (+87.47%) |
| JXL f626d866323d | 2268×1512 | 487.92 → 471.93 (-3.28%) | 484.05 → 478.35 (-1.18%) | 0.7581 → 0.7548 (-0.44%) |
| JXL fc2f06a2c3ef | 2268×1512 | 174.49 → 162.53 (-6.85%) | 18.81 → 19.44 (+3.37%) | 0.1500 → 0.1654 (+10.25%) |
| JXL 9ecb01bed20c | 2268×1512 | 142.31 → 134.16 (-5.73%) | 139.37 → 142.94 (+2.56%) | 0.2282 → 0.2221 (-2.69%) |
| JXL 0ff5da49a712 | 2268×1512 | 84.58 → 87.17 (+3.07%) | 84.00 → 82.80 (-1.43%) | 0.2339 → 0.2344 (+0.21%) |
| **HEIC geometric mean** | 8 inputs | 480.16 → 471.93 (-1.71%) | 85.36 → 86.81 (+1.70%) | 22.9916 → 23.1023 (+0.48%) |
| **JXL geometric mean** | 8 inputs | 294.10 → 287.18 (-2.36%) | 218.16 → 225.75 (+3.48%) | 0.4569 → 0.5129 (+12.24%) |

## Opening files through the Apple viewer

The [file probe](../tools/stage25_mac_io.cpp) opens each input through the viewer’s native Media constructor. Each case ran in both orders, one alternating group per input. This is a different measurement from decoding the entire in-memory CPV-2 suite or starting the viewer and drawing through AppKit. Times are in ms. SD is the population standard deviation across four run medians. The repeated p95 is the mean of the slowest of five opens in each run.

### macOS 15 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 74.10 → 92.82 (+25.3%) | 0.50 → 0.54 (+7.1%) | 1.21 → 0.80 (-33.4%) | 0.06 → 0.07 |
| JPEG 24 MP progressive | 177.64 → 206.61 (+16.3%) | 139.01 → 144.02 (+3.6%) | 145.59 → 163.31 (+12.2%) | 2.50 → 7.47 |
| JPEG 48 MP baseline | 67.37 → 64.03 (-5.0%) | 61.64 → 63.30 (+2.7%) | 71.34 → 68.78 (-3.6%) | 2.61 → 4.23 |
| PNG 4 MP RGB | 18.08 → 5.73 (-68.3%) | 0.05 → 0.06 (+4.1%) | 0.09 → 0.11 (+20.1%) | 0.01 → 0.01 |
| PNG 12 MP RGBA | 36.66 → 40.58 (+10.7%) | 0.67 → 0.79 (+17.7%) | 0.70 → 1.00 (+41.9%) | 0.02 → 0.18 |
| WebP 4 MP lossless | 5.42 → 1.62 (-70.2%) | 0.11 → 0.14 (+22.1%) | 0.21 → 0.24 (+15.2%) | 0.00 → 0.04 |
| WebP 12 MP lossy | 77.18 → 75.17 (-2.6%) | 0.17 → 0.16 (-1.5%) | 0.21 → 0.22 (+2.0%) | 0.01 → 0.01 |
| HEIC 12 MP 8-bit | 84.25 → 75.86 (-10.0%) | 0.07 → 0.07 (-0.9%) | 0.10 → 0.09 (-12.2%) | 0.01 → 0.01 |
| HEIC 48 MP 10-bit | 290.51 → 325.08 (+11.9%) | 305.43 → 283.56 (-7.2%) | 348.94 → 318.91 (-8.6%) | 35.18 → 20.96 |
| AVIF 4 MP 8-bit | 92.36 → 107.51 (+16.4%) | 0.08 → 0.11 (+50.8%) | 0.17 → 0.37 (+113.6%) | 0.02 → 0.07 |
| AVIF 12 MP 10-bit | 197.42 → 212.56 (+7.7%) | 0.18 → 0.18 (-1.2%) | 0.30 → 0.27 (-9.7%) | 0.02 → 0.03 |
| JPEG XL 12 MP lossy | 32.93 → 29.08 (-11.7%) | 0.14 → 0.19 (+37.6%) | 0.21 → 0.44 (+104.2%) | 0.02 → 0.08 |
| JPEG XL 24 MP lossless | 36.85 → 31.38 (-14.8%) | 30.00 → 33.12 (+10.4%) | 35.25 → 38.02 (+7.9%) | 4.72 → 7.99 |
| BMP 12 MP | 11.14 → 9.05 (-18.8%) | 8.02 → 6.36 (-20.7%) | 9.11 → 6.78 (-25.6%) | 0.88 → 0.54 |
| BMP 48 MP | 48.24 → 38.27 (-20.7%) | 28.62 → 28.60 (-0.1%) | 33.48 → 32.43 (-3.1%) | 5.90 → 3.43 |

### macOS 26 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 59.93 → 61.20 (+2.1%) | 0.35 → 0.35 (-0.3%) | 0.59 → 0.67 (+13.1%) | 0.02 → 0.01 |
| JPEG 24 MP progressive | 177.06 → 169.49 (-4.3%) | 135.94 → 136.48 (+0.4%) | 148.96 → 151.80 (+1.9%) | 2.64 → 5.50 |
| JPEG 48 MP baseline | 75.80 → 69.23 (-8.7%) | 53.35 → 52.21 (-2.1%) | 64.31 → 60.69 (-5.6%) | 0.46 → 4.05 |
| PNG 4 MP RGB | 20.37 → 13.28 (-34.8%) | 0.08 → 0.08 (-3.8%) | 0.16 → 0.09 (-41.7%) | 0.01 → 0.01 |
| PNG 12 MP RGBA | 40.40 → 36.44 (-9.8%) | 0.50 → 0.51 (+2.4%) | 0.71 → 0.69 (-2.8%) | 0.01 → 0.02 |
| WebP 4 MP lossless | 8.45 → 6.41 (-24.1%) | 0.15 → 0.15 (-1.5%) | 0.23 → 0.28 (+22.3%) | 0.03 → 0.01 |
| WebP 12 MP lossy | 84.44 → 81.44 (-3.6%) | 0.20 → 0.18 (-8.6%) | 0.26 → 0.25 (-6.6%) | 0.03 → 0.00 |
| HEIC 12 MP 8-bit | 77.62 → 72.65 (-6.4%) | 0.09 → 0.09 (+5.2%) | 0.11 → 0.10 (-11.9%) | 0.01 → 0.00 |
| HEIC 48 MP 10-bit | 260.31 → 249.49 (-4.2%) | 215.25 → 208.73 (-3.0%) | 254.85 → 226.97 (-10.9%) | 12.45 → 2.72 |
| AVIF 4 MP 8-bit | 96.62 → 92.72 (-4.0%) | 0.07 → 0.08 (+10.0%) | 0.09 → 0.10 (+14.0%) | 0.01 → 0.01 |
| AVIF 12 MP 10-bit | 183.60 → 181.80 (-1.0%) | 0.17 → 0.17 (-0.6%) | 0.19 → 0.18 (-1.5%) | 0.00 → 0.01 |
| JPEG XL 12 MP lossy | 35.17 → 32.65 (-7.2%) | 0.14 → 0.14 (+0.4%) | 0.20 → 0.17 (-16.2%) | 0.01 → 0.01 |
| JPEG XL 24 MP lossless | 30.21 → 35.59 (+17.8%) | 22.34 → 22.94 (+2.6%) | 25.38 → 24.60 (-3.1%) | 0.91 → 0.94 |
| BMP 12 MP | 10.26 → 19.28 (+87.9%) | 5.07 → 5.24 (+3.3%) | 5.65 → 6.32 (+11.9%) | 0.25 → 0.24 |
| BMP 48 MP | 51.75 → 69.43 (+34.2%) | 19.38 → 18.07 (-6.8%) | 20.40 → 21.65 (+6.1%) | 1.20 → 0.78 |

### macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.5.9 → 1.6.0. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 | 1250.1 → 1315.3 (+5.22%) | 574.7 → 561.2 (-2.35%) | 10.6 → 9.9 (-6.77%) | 66.2 → 64.0 (-3.34%) |
| macOS 26 | 1212.0 → 1191.1 (-1.72%) | 453.1 → 445.4 (-1.69%) | 10.7 → 11.5 (+7.35%) | 66.4 → 68.7 (+3.53%) |

## Navigation in large folders

The [folder test](../tools/stage53_folder.cpp) populates a separate temporary folder for each run with 10,000 supported file names in eight formats, 1,000 unsupported files and 100 directories named like images. The files are empty. The test measures the native selectors without file decoding. It checks both neighbours, wraparound in both directions and list updates after insertion and rename. Windows may reuse its directory index while the change watch remains valid. The Mac reader scans the folder and keeps the two nearest entries.

The [Windows job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/FOLDERSRUN) and both Apple jobs run the two versions twice each in balanced order. In milliseconds, the first column is the mean first lookup, followed by the median and nearest-rank p95 of the 80 following lookups per version. The last column averages the first lookup after each change. Neither selector changed in this release. These first lookups are too variable to establish a change in performance.

| Host | First | Following | Following p95 | After change |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 4.7130 → 4.5465 | 0.0009 → 0.0008 | 0.0015 → 0.0010 | 4.0973 → 4.0544 |
| Windows ARM64 | 4.9676 → 5.2948 | 0.0010 → 0.0010 | 0.0012 → 0.0012 | 4.1991 → 4.1949 |
| macOS 15 arm64 | 16.2591 → 16.2848 | 14.8791 → 14.7211 | 18.2316 → 16.5789 | 16.0132 → 16.3191 |
| macOS 26 arm64 | 16.4357 → 17.2816 | 15.1279 → 15.5492 | 21.1545 → 19.0346 | 15.8956 → 15.6305 |

## Large raster and animation checks

The [large raster test](../tests/large_raster_tests.cpp) streams generated 24-bit BMP input. The table shows a single 256 px thumbnail request per size and version in ms. Maximum read size did not increase and stayed at or below 510,000 bytes. The same suite verifies full-size crops, an overview and viewport access. These single timings indicate scale and can vary substantially.

| Host | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 64.68 → 64.74 | 81.37 → 81.06 | 126.07 → 126.60 | 252.41 → 254.55 |
| Windows ARM64 | 62.62 → 64.25 | 79.11 → 82.75 | 114.54 → 114.29 | 227.44 → 227.47 |
| macOS 15 arm64 | 61.99 → 42.85 | 81.43 → 47.96 | 85.99 → 135.82 | 203.28 → 196.63 |
| macOS 26 arm64 | 34.91 → 39.24 | 45.38 → 52.36 | 77.31 → 90.59 | 148.53 → 176.17 |

The [frame test](../tests/stage28_render.cpp) times in-memory rendering. Each value in ms is the average of the two per-run medians. Pixel fingerprints matched in every rendering, focus and colour probe. This measures rendering cost separately from playback pacing.

| Host | GIF | APNG | WebP | SVG motion | Lottie motion |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.334 → 0.346 | 0.146 → 0.147 | 0.438 → 0.438 | 1.125 → 1.111 | 0.275 → 0.266 |
| Windows ARM64 | 0.362 → 0.366 | 0.145 → 0.150 | 0.529 → 0.536 | 0.966 → 0.970 | 0.060 → 0.062 |
| macOS 15 arm64 | 0.336 → 0.317 | 0.124 → 0.088 | 0.367 → 0.288 | 0.541 → 0.548 | 0.069 → 0.069 |
| macOS 26 arm64 | 0.406 → 0.385 | 0.161 → 0.225 | 0.352 → 0.728 | 0.559 → 0.747 | 0.110 → 0.099 |

In the [Apple surface test](../tests/stage34_apple.cpp), the animation player advances through 12 GIF frames. The test retains the first 12 surfaces across 16 further loops, releases the player and verifies all retained pixels. Values are the median of four per-run medians and of four per-run maxima, in ms per loop.

| Host | Median | Maximum |
| --- | ---: | ---: |
| macOS 15 arm64 | 0.284 → 0.290 | 0.812 → 1.041 |
| macOS 26 arm64 | 0.307 → 0.290 | 1.640 → 1.167 |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The HEIC and AVIF thumbnail cases are 12 MP and 4 MP respectively, both 8-bit. JPEG XL is 12 MP lossy. The labels correspond to CPV-2 inputs 4, 7, 9 and 11. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | PNG 96 px | 33.76 → 37.06 (+9.8%) | 0.58 → 0.56 (-2.5%) | 0.77 → 0.75 (-3.8%) | 0.17 → 0.20 |
| macOS 15 arm64 | PNG 128 px | 33.54 → 39.23 (+17.0%) | 0.47 → 0.43 (-9.7%) | 0.65 → 0.58 (-11.7%) | 0.05 → 0.06 |
| macOS 15 arm64 | PNG 256 px | 32.89 → 35.13 (+6.8%) | 0.46 → 0.47 (+1.4%) | 0.63 → 0.62 (-1.6%) | 0.02 → 0.07 |
| macOS 15 arm64 | PNG 512 px | 33.02 → 36.47 (+10.5%) | 0.50 → 0.55 (+9.5%) | 0.69 → 0.73 (+5.3%) | 0.02 → 0.14 |
| macOS 15 arm64 | PNG 1024 px | 33.93 → 38.24 (+12.7%) | 0.76 → 0.84 (+10.7%) | 0.96 → 1.00 (+4.0%) | 0.06 → 0.11 |
| macOS 15 arm64 | HEIC 96 px | 68.52 → 70.85 (+3.4%) | 0.0163 → 0.0140 (-13.977%) | 0.0789 → 0.0676 (-14.318%) | 0.01 → 0.00 |
| macOS 15 arm64 | HEIC 128 px | 70.44 → 69.44 (-1.4%) | 0.0138 → 0.0152 (+9.631%) | 0.0795 → 0.0715 (-10.042%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 256 px | 69.88 → 74.77 (+7.0%) | 0.0167 → 0.0186 (+11.278%) | 0.0936 → 0.1514 (+61.834%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 512 px | 77.60 → 73.36 (-5.5%) | 0.0391 → 0.0273 (-30.163%) | 0.15 → 0.18 (+18.5%) | 0.02 → 0.00 |
| macOS 15 arm64 | HEIC 1024 px | 84.61 → 76.47 (-9.6%) | 0.27 → 0.23 (-13.7%) | 0.46 → 0.28 (-38.0%) | 0.04 → 0.03 |
| macOS 15 arm64 | AVIF 96 px | 106.77 → 127.34 (+19.3%) | 0.0316 → 0.0203 (-35.791%) | 0.1402 → 0.0961 (-31.431%) | 0.02 → 0.00 |
| macOS 15 arm64 | AVIF 128 px | 94.15 → 92.35 (-1.9%) | 0.0323 → 0.0206 (-36.360%) | 0.0970 → 0.1047 (+7.927%) | 0.03 → 0.00 |
| macOS 15 arm64 | AVIF 256 px | 94.98 → 93.59 (-1.5%) | 0.0216 → 0.0232 (+7.537%) | 0.14 → 0.12 (-11.0%) | 0.00 → 0.00 |
| macOS 15 arm64 | AVIF 512 px | 107.30 → 110.67 (+3.1%) | 0.0389 → 0.0577 (+48.447%) | 0.17 → 0.19 (+11.7%) | 0.00 → 0.04 |
| macOS 15 arm64 | AVIF 1024 px | 120.71 → 102.84 (-14.8%) | 0.39 → 0.56 (+44.5%) | 0.72 → 0.76 (+5.4%) | 0.03 → 0.12 |
| macOS 15 arm64 | JPEG XL 96 px | 24.52 → 27.78 (+13.3%) | 0.0377 → 0.0533 (+41.446%) | 0.18 → 0.16 (-11.0%) | 0.00 → 0.03 |
| macOS 15 arm64 | JPEG XL 128 px | 24.97 → 28.61 (+14.6%) | 0.0381 → 0.0881 (+131.480%) | 0.14 → 0.22 (+50.3%) | 0.00 → 0.06 |
| macOS 15 arm64 | JPEG XL 256 px | 30.11 → 29.87 (-0.8%) | 0.0497 → 0.0635 (+27.709%) | 0.30 → 0.23 (-23.1%) | 0.01 → 0.04 |
| macOS 15 arm64 | JPEG XL 512 px | 22.30 → 27.16 (+21.8%) | 0.0537 → 0.0540 (+0.581%) | 0.24 → 0.22 (-7.5%) | 0.01 → 0.01 |
| macOS 15 arm64 | JPEG XL 1024 px | 29.70 → 25.98 (-12.5%) | 0.31 → 0.34 (+12.0%) | 0.50 → 0.49 (-0.7%) | 0.06 → 0.03 |
| macOS 26 arm64 | PNG 96 px | 32.09 → 38.61 (+20.3%) | 0.29 → 0.28 (-4.5%) | 0.68 → 0.65 (-3.3%) | 0.03 → 0.03 |
| macOS 26 arm64 | PNG 128 px | 32.71 → 38.10 (+16.5%) | 0.29 → 0.41 (+38.8%) | 0.68 → 0.77 (+13.1%) | 0.03 → 0.22 |
| macOS 26 arm64 | PNG 256 px | 31.68 → 34.87 (+10.1%) | 0.27 → 0.48 (+79.5%) | 0.66 → 0.95 (+44.1%) | 0.01 → 0.29 |
| macOS 26 arm64 | PNG 512 px | 35.24 → 33.07 (-6.2%) | 0.38 → 0.32 (-15.9%) | 0.74 → 0.71 (-3.7%) | 0.04 → 0.01 |
| macOS 26 arm64 | PNG 1024 px | 36.79 → 40.22 (+9.3%) | 0.55 → 0.47 (-15.7%) | 1.15 → 0.98 (-14.1%) | 0.13 → 0.01 |
| macOS 26 arm64 | HEIC 96 px | 55.78 → 54.44 (-2.4%) | 0.0153 → 0.0207 (+35.057%) | 0.0921 → 0.1198 (+30.102%) | 0.00 → 0.01 |
| macOS 26 arm64 | HEIC 128 px | 53.08 → 53.52 (+0.8%) | 0.0152 → 0.0150 (-1.574%) | 0.0765 → 0.0806 (+5.295%) | 0.00 → 0.00 |
| macOS 26 arm64 | HEIC 256 px | 55.59 → 56.14 (+1.0%) | 0.0191 → 0.0176 (-7.814%) | 0.0904 → 0.0831 (-8.122%) | 0.00 → 0.00 |
| macOS 26 arm64 | HEIC 512 px | 53.91 → 54.30 (+0.7%) | 0.0485 → 0.0285 (-41.249%) | 0.22 → 0.17 (-20.9%) | 0.04 → 0.00 |
| macOS 26 arm64 | HEIC 1024 px | 61.80 → 63.38 (+2.6%) | 0.0835 → 0.0842 (+0.786%) | 0.18 → 0.17 (-2.6%) | 0.00 → 0.00 |
| macOS 26 arm64 | AVIF 96 px | 80.99 → 82.30 (+1.6%) | 0.0293 → 0.0199 (-32.055%) | 0.1069 → 0.0910 (-14.873%) | 0.02 → 0.00 |
| macOS 26 arm64 | AVIF 128 px | 79.63 → 80.95 (+1.7%) | 0.0192 → 0.0189 (-1.788%) | 0.0985 → 0.0994 (+0.942%) | 0.00 → 0.00 |
| macOS 26 arm64 | AVIF 256 px | 81.75 → 84.94 (+3.9%) | 0.0214 → 0.0222 (+3.743%) | 0.11 → 0.11 (+4.8%) | 0.00 → 0.00 |
| macOS 26 arm64 | AVIF 512 px | 85.15 → 82.78 (-2.8%) | 0.0410 → 0.0366 (-10.770%) | 0.12 → 0.12 (-1.2%) | 0.01 → 0.00 |
| macOS 26 arm64 | AVIF 1024 px | 87.38 → 87.28 (-0.1%) | 0.13 → 0.14 (+9.3%) | 0.61 → 0.89 (+46.0%) | 0.01 → 0.01 |
| macOS 26 arm64 | JPEG XL 96 px | 21.91 → 21.63 (-1.2%) | 0.0576 → 0.0380 (-34.117%) | 0.14 → 0.15 (+4.2%) | 0.03 → 0.00 |
| macOS 26 arm64 | JPEG XL 128 px | 22.21 → 22.45 (+1.1%) | 0.0354 → 0.0509 (+43.547%) | 0.14 → 0.17 (+19.2%) | 0.00 → 0.03 |
| macOS 26 arm64 | JPEG XL 256 px | 24.00 → 24.48 (+2.0%) | 0.0408 → 0.0389 (-4.523%) | 0.17 → 0.15 (-12.6%) | 0.00 → 0.00 |
| macOS 26 arm64 | JPEG XL 512 px | 20.61 → 22.59 (+9.6%) | 0.0774 → 0.0564 (-27.168%) | 0.27 → 0.26 (-1.2%) | 0.04 → 0.01 |
| macOS 26 arm64 | JPEG XL 1024 px | 29.62 → 24.43 (-17.5%) | 0.20 → 0.13 (-33.8%) | 0.50 → 0.41 (-18.0%) | 0.13 → 0.01 |

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. Throughput is in GPix/s. Both versions report the recorded rate directly in this unit. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 65.09 → 64.85 (-0.4%) | 68.69 → 65.90 (-4.1%) | 0.15 → 0.05 | 0.184354 → 0.185044 (+0.4%) |
| JPEG 24 MP progressive | 223.88 → 221.82 (-0.9%) | 231.68 → 237.83 (+2.7%) | 1.43 → 1.73 | 0.107202 → 0.108205 (+0.9%) |
| JPEG 48 MP baseline | 129.91 → 128.98 (-0.7%) | 139.22 → 141.40 (+1.6%) | 0.22 → 0.24 | 0.369497 → 0.372145 (+0.7%) |
| PNG 4 MP RGB | 11.76 → 10.74 (-8.7%) | 11.82 → 10.93 (-7.5%) | 0.03 → 0.03 | 0.340121 → 0.372518 (+9.5%) |
| PNG 12 MP RGBA | 68.11 → 60.23 (-11.6%) | 70.77 → 60.75 (-14.2%) | 0.17 → 0.20 | 0.176189 → 0.199234 (+13.1%) |
| WebP 4 MP lossless | 2.43 → 2.39 (-1.3%) | 2.48 → 2.46 (-0.9%) | 0.00 → 0.02 | 1.649111 → 1.670560 (+1.3%) |
| WebP 12 MP lossy | 135.57 → 135.89 (+0.2%) | 141.14 → 149.04 (+5.6%) | 0.09 → 0.14 | 0.088514 → 0.088309 (-0.2%) |
| HEIC 12 MP 8-bit | 126.64 → 115.50 (-8.8%) | 129.97 → 119.13 (-8.3%) | 11.35 → 0.57 | 0.095523 → 0.103900 (+8.8%) |
| HEIC 48 MP 10-bit | 542.99 → 500.21 (-7.9%) | 552.69 → 505.58 (-8.5%) | 45.15 → 1.45 | 0.089015 → 0.095961 (+7.8%) |
| AVIF 4 MP 8-bit | 191.87 → 191.20 (-0.3%) | 198.52 → 198.39 (-0.1%) | 0.01 → 0.37 | 0.020848 → 0.020920 (+0.3%) |
| AVIF 12 MP 10-bit | 400.30 → 393.75 (-1.6%) | 423.57 → 404.69 (-4.5%) | 0.74 → 2.15 | 0.029977 → 0.030477 (+1.7%) |
| JPEG XL 12 MP lossy | 33.89 → 33.59 (-0.9%) | 35.51 → 35.54 (+0.1%) | 0.10 → 0.10 | 0.354059 → 0.357299 (+0.9%) |
| JPEG XL 24 MP lossless | 83.54 → 86.88 (+4.0%) | 89.67 → 89.48 (-0.2%) | 4.49 → 3.05 | 0.288106 → 0.276569 (-4.0%) |
| BMP 12 MP | 8.43 → 7.66 (-9.1%) | 8.66 → 7.80 (-9.8%) | 0.82 → 0.09 | 1.437178 → 1.566883 (+9.0%) |
| BMP 48 MP | 29.86 → 29.75 (-0.4%) | 32.10 → 32.25 (+0.5%) | 0.13 → 0.20 | 1.607386 → 1.613368 (+0.4%) |
| JPEG 256 px | 21.57 → 20.88 (-3.2%) | 21.70 → 20.99 (-3.3%) | 0.18 → 0.13 | 0.002279 → 0.002354 (+3.3%) |
| PNG 256 px | 57.30 → 50.49 (-11.9%) | 57.55 → 52.38 (-9.0%) | 0.08 → 0.07 | 0.000858 → 0.000973 (+13.5%) |
| WebP 256 px | 142.39 → 140.61 (-1.3%) | 147.47 → 154.94 (+5.1%) | 0.91 → 0.18 | 0.000345 → 0.000350 (+1.3%) |
| HEIC 256 px | 127.62 → 121.50 (-4.8%) | 135.33 → 124.13 (-8.3%) | 5.18 → 0.22 | 0.000386 → 0.000405 (+4.9%) |
| AVIF 256 px | 194.01 → 194.87 (+0.4%) | 194.91 → 206.99 (+6.2%) | 0.22 → 2.02 | 0.000338 → 0.000336 (-0.4%) |
| JPEG XL 256 px | 39.98 → 38.81 (-2.9%) | 45.01 → 39.65 (-11.9%) | 0.16 → 0.01 | 0.001229 → 0.001267 (+3.0%) |
| GIF 256 px | 1.71 → 1.49 (-12.6%) | 1.74 → 1.57 (-9.4%) | 0.00 → 0.00 | 0.028742 → 0.032881 (+14.4%) |
| Animated WebP 256 px | 7.55 → 7.19 (-4.7%) | 7.75 → 7.36 (-5.1%) | 0.07 → 0.00 | 0.004885 → 0.005124 (+4.9%) |
| APNG 256 px | 8.29 → 7.76 (-6.4%) | 8.35 → 7.92 (-5.2%) | 0.11 → 0.00 | 0.004450 → 0.004752 (+6.8%) |
| BMP 256 px | 10.78 → 5.77 (-46.5%) | 11.87 → 5.87 (-50.6%) | 0.72 → 0.03 | 0.004581 → 0.008522 (+86.0%) |
| GIF 800 x 600 | 2.10 → 1.93 (-8.2%) | 2.31 → 2.08 (-10.0%) | 0.06 → 0.09 | 2.749304 → 2.999133 (+9.1%) |
| Animated WebP 1080p | 8.97 → 8.72 (-2.8%) | 9.10 → 11.60 (+27.4%) | 0.03 → 0.02 | 2.773330 → 2.854117 (+2.9%) |
| APNG 1080p | 25.15 → 24.82 (-1.3%) | 31.23 → 24.97 (-20.1%) | 0.07 → 0.13 | 0.989544 → 1.002614 (+1.3%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 57.32 → 57.78 (+0.8%) | 57.61 → 58.47 (+1.5%) | 0.16 → 0.17 | 0.209337 → 0.207699 (-0.8%) |
| JPEG 24 MP progressive | 155.02 → 154.93 (-0.1%) | 156.19 → 158.04 (+1.2%) | 0.40 → 0.23 | 0.154820 → 0.154906 (+0.1%) |
| JPEG 48 MP baseline | 83.28 → 83.68 (+0.5%) | 86.42 → 85.97 (-0.5%) | 0.09 → 0.36 | 0.576401 → 0.573632 (-0.5%) |
| PNG 4 MP RGB | 8.87 → 7.94 (-10.5%) | 9.16 → 8.00 (-12.6%) | 0.05 → 0.10 | 0.450750 → 0.503659 (+11.7%) |
| PNG 12 MP RGBA | 57.25 → 49.74 (-13.1%) | 59.39 → 50.86 (-14.4%) | 1.08 → 0.08 | 0.209681 → 0.241277 (+15.1%) |
| WebP 4 MP lossless | 1.80 → 1.89 (+5.2%) | 1.83 → 1.99 (+8.5%) | 0.06 → 0.12 | 2.227207 → 2.122761 (-4.7%) |
| WebP 12 MP lossy | 82.75 → 82.34 (-0.5%) | 85.12 → 84.30 (-1.0%) | 0.26 → 0.05 | 0.145023 → 0.145736 (+0.5%) |
| HEIC 12 MP 8-bit | 100.79 → 100.51 (-0.3%) | 102.93 → 100.94 (-1.9%) | 0.96 → 0.15 | 0.119068 → 0.119396 (+0.3%) |
| HEIC 48 MP 10-bit | 412.33 → 417.89 (+1.3%) | 415.54 → 419.99 (+1.1%) | 0.23 → 0.82 | 0.116411 → 0.114862 (-1.3%) |
| AVIF 4 MP 8-bit | 151.49 → 151.68 (+0.1%) | 151.86 → 151.90 (+0.0%) | 0.14 → 0.01 | 0.026405 → 0.026372 (-0.1%) |
| AVIF 12 MP 10-bit | 292.12 → 292.22 (+0.0%) | 293.06 → 293.21 (+0.1%) | 0.47 → 0.11 | 0.041080 → 0.041065 (-0.0%) |
| JPEG XL 12 MP lossy | 22.83 → 22.56 (-1.2%) | 23.25 → 22.98 (-1.2%) | 0.14 → 0.21 | 0.525754 → 0.531921 (+1.2%) |
| JPEG XL 24 MP lossless | 35.62 → 35.49 (-0.4%) | 37.55 → 38.05 (+1.3%) | 0.21 → 0.00 | 0.673836 → 0.676226 (+0.4%) |
| BMP 12 MP | 6.10 → 6.34 (+3.9%) | 6.88 → 6.49 (-5.7%) | 0.03 → 0.08 | 1.965794 → 1.893065 (-3.7%) |
| BMP 48 MP | 23.53 → 24.00 (+2.0%) | 24.12 → 25.44 (+5.5%) | 0.48 → 0.29 | 2.041198 → 1.999984 (-2.0%) |
| JPEG 256 px | 18.96 → 18.65 (-1.6%) | 19.01 → 18.73 (-1.5%) | 0.22 → 0.05 | 0.002593 → 0.002636 (+1.6%) |
| PNG 256 px | 67.45 → 63.55 (-5.8%) | 67.82 → 64.14 (-5.4%) | 0.19 → 0.11 | 0.000729 → 0.000773 (+6.1%) |
| WebP 256 px | 85.71 → 85.75 (+0.1%) | 86.07 → 86.63 (+0.7%) | 0.14 → 0.50 | 0.000573 → 0.000573 (-0.1%) |
| HEIC 256 px | 108.93 → 108.62 (-0.3%) | 109.63 → 109.19 (-0.4%) | 1.31 → 0.76 | 0.000451 → 0.000453 (+0.3%) |
| AVIF 256 px | 156.97 → 157.23 (+0.2%) | 157.25 → 157.84 (+0.4%) | 0.66 → 0.17 | 0.000418 → 0.000417 (-0.2%) |
| JPEG XL 256 px | 25.83 → 25.08 (-2.9%) | 26.39 → 61.14 (+131.7%) | 0.35 → 0.20 | 0.001903 → 0.001960 (+3.0%) |
| GIF 256 px | 0.92 → 0.79 (-13.8%) | 0.98 → 0.82 (-16.4%) | 0.02 → 0.24 | 0.053373 → 0.068227 (+27.8%) |
| Animated WebP 256 px | 5.92 → 5.75 (-2.8%) | 6.46 → 6.08 (-5.8%) | 0.05 → 0.21 | 0.006229 → 0.006415 (+3.0%) |
| APNG 256 px | 9.43 → 9.32 (-1.1%) | 9.61 → 11.71 (+21.9%) | 0.02 → 0.21 | 0.003910 → 0.003956 (+1.2%) |
| BMP 256 px | 8.52 → 5.29 (-37.9%) | 8.76 → 5.39 (-38.5%) | 0.16 → 0.33 | 0.005773 → 0.009329 (+61.6%) |
| GIF 800 x 600 | 1.56 → 1.31 (-16.2%) | 1.71 → 1.50 (-12.2%) | 0.00 → 0.01 | 3.693755 → 4.408785 (+19.4%) |
| Animated WebP 1080p | 5.35 → 5.30 (-0.9%) | 5.65 → 5.64 (-0.2%) | 0.05 → 0.17 | 4.654241 → 4.701119 (+1.0%) |
| APNG 1080p | 25.06 → 24.58 (-1.9%) | 28.08 → 26.24 (-6.5%) | 0.19 → 0.09 | 0.993062 → 1.012483 (+2.0%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 45.62 → 40.32 (-11.6%) | 58.97 → 57.64 (-2.2%) | 7.59 → 3.74 | 0.271373 → 0.300134 (+10.6%) |
| JPEG 24 MP progressive | 154.15 → 155.85 (+1.1%) | 181.55 → 188.92 (+4.1%) | 5.90 → 4.86 | 0.155927 → 0.154147 (-1.1%) |
| JPEG 48 MP baseline | 81.79 → 81.71 (-0.1%) | 115.16 → 121.55 (+5.5%) | 12.37 → 16.82 | 0.599237 → 0.608927 (+1.6%) |
| PNG 4 MP RGB | 5.99 → 5.34 (-10.9%) | 6.69 → 6.45 (-3.6%) | 0.32 → 0.76 | 0.669681 → 0.763413 (+14.0%) |
| PNG 12 MP RGBA | 40.06 → 44.58 (+11.3%) | 45.23 → 51.05 (+12.9%) | 2.89 → 6.87 | 0.301216 → 0.274976 (-8.7%) |
| WebP 4 MP lossless | 2.22 → 1.86 (-16.4%) | 2.80 → 2.48 (-11.6%) | 0.39 → 0.14 | 1.857554 → 2.162125 (+16.4%) |
| WebP 12 MP lossy | 91.70 → 81.24 (-11.4%) | 112.02 → 94.18 (-15.9%) | 15.27 → 3.82 | 0.134550 → 0.148038 (+10.0%) |
| HEIC 12 MP 8-bit | 82.46 → 85.42 (+3.6%) | 94.79 → 99.86 (+5.3%) | 13.64 → 11.40 | 0.149241 → 0.143061 (-4.1%) |
| HEIC 48 MP 10-bit | 379.63 → 327.66 (-13.7%) | 492.86 → 362.96 (-26.4%) | 97.78 → 38.16 | 0.134614 → 0.148506 (+10.3%) |
| AVIF 4 MP 8-bit | 106.79 → 99.54 (-6.8%) | 132.54 → 111.46 (-15.9%) | 17.72 → 10.40 | 0.038555 → 0.040612 (+5.3%) |
| AVIF 12 MP 10-bit | 199.29 → 179.66 (-9.9%) | 230.40 → 196.60 (-14.7%) | 28.43 → 12.43 | 0.061411 → 0.067109 (+9.3%) |
| JPEG XL 12 MP lossy | 26.48 → 19.54 (-26.2%) | 30.01 → 22.60 (-24.7%) | 4.50 → 1.37 | 0.465285 → 0.617158 (+32.6%) |
| JPEG XL 24 MP lossless | 33.20 → 23.69 (-28.7%) | 38.01 → 26.64 (-29.9%) | 4.68 → 0.94 | 0.737879 → 1.014832 (+37.5%) |
| BMP 12 MP | 7.38 → 6.15 (-16.8%) | 10.23 → 7.09 (-30.6%) | 0.95 → 0.64 | 1.652948 → 1.971806 (+19.3%) |
| BMP 48 MP | 28.33 → 24.49 (-13.6%) | 96.03 → 50.75 (-47.2%) | 5.67 → 1.29 | 1.764598 → 1.965559 (+11.4%) |
| JPEG 256 px | 18.21 → 17.14 (-5.8%) | 19.93 → 18.38 (-7.7%) | 2.73 → 1.27 | 0.002753 → 0.002882 (+4.7%) |
| PNG 256 px | 38.05 → 38.16 (+0.3%) | 43.96 → 45.08 (+2.5%) | 5.25 → 3.27 | 0.001314 → 0.001298 (-1.2%) |
| WebP 256 px | 93.52 → 85.43 (-8.7%) | 104.87 → 89.65 (-14.5%) | 5.65 → 9.05 | 0.000528 → 0.000581 (+10.2%) |
| HEIC 256 px | 91.81 → 76.74 (-16.4%) | 123.21 → 86.03 (-30.2%) | 14.26 → 6.12 | 0.000550 → 0.000645 (+17.3%) |
| AVIF 256 px | 105.82 → 99.55 (-5.9%) | 122.08 → 110.04 (-9.9%) | 14.34 → 10.68 | 0.000631 → 0.000666 (+5.6%) |
| JPEG XL 256 px | 25.92 → 23.96 (-7.6%) | 29.71 → 27.64 (-7.0%) | 1.72 → 2.16 | 0.001904 → 0.002068 (+8.6%) |
| GIF 256 px | 1.00 → 0.95 (-4.2%) | 1.34 → 1.26 (-6.5%) | 0.26 → 0.39 | 0.054620 → 0.059186 (+8.4%) |
| Animated WebP 256 px | 3.99 → 3.63 (-9.0%) | 4.72 → 4.74 (+0.4%) | 0.48 → 1.03 | 0.009367 → 0.010824 (+15.6%) |
| APNG 256 px | 5.66 → 5.55 (-2.0%) | 8.27 → 6.80 (-17.8%) | 0.33 → 0.59 | 0.006535 → 0.006715 (+2.8%) |
| BMP 256 px | 4.44 → 4.02 (-9.5%) | 5.14 → 4.64 (-9.7%) | 1.04 → 0.73 | 0.011761 → 0.012598 (+7.1%) |
| GIF 800 x 600 | 1.36 → 1.36 (-0.1%) | 1.56 → 1.87 (+19.7%) | 0.23 → 0.23 | 4.352645 → 4.377385 (+0.6%) |
| Animated WebP 1080p | 9.72 → 8.00 (-17.7%) | 10.90 → 9.44 (-13.3%) | 0.69 → 0.63 | 2.571149 → 3.128894 (+21.7%) |
| APNG 1080p | 23.75 → 23.09 (-2.8%) | 27.76 → 26.20 (-5.6%) | 2.81 → 1.71 | 1.062705 → 1.083388 (+1.9%) |

### macOS 26 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 44.92 → 45.34 (+0.9%) | 51.94 → 55.07 (+6.0%) | 1.56 → 2.28 | 0.267477 → 0.265351 (-0.8%) |
| JPEG 24 MP progressive | 141.79 → 139.36 (-1.7%) | 156.07 → 156.88 (+0.5%) | 12.70 → 9.94 | 0.170631 → 0.173097 (+1.4%) |
| JPEG 48 MP baseline | 72.56 → 58.04 (-20.0%) | 80.29 → 63.63 (-20.7%) | 17.52 → 7.23 | 0.697848 → 0.840090 (+20.4%) |
| PNG 4 MP RGB | 4.93 → 4.86 (-1.5%) | 5.57 → 5.93 (+6.4%) | 0.25 → 0.18 | 0.813555 → 0.824766 (+1.4%) |
| PNG 12 MP RGBA | 40.05 → 35.58 (-11.2%) | 52.77 → 41.47 (-21.4%) | 8.22 → 5.58 | 0.311865 → 0.345354 (+10.7%) |
| WebP 4 MP lossless | 0.53 → 0.38 (-27.4%) | 1.06 → 0.42 (-60.7%) | 0.08 → 0.03 | 7.710563 → 10.462389 (+35.7%) |
| WebP 12 MP lossy | 74.71 → 74.82 (+0.1%) | 78.07 → 83.36 (+6.8%) | 7.09 → 7.53 | 0.162080 → 0.161994 (-0.1%) |
| HEIC 12 MP 8-bit | 66.83 → 64.79 (-3.1%) | 84.60 → 74.57 (-11.9%) | 15.64 → 10.99 | 0.189362 → 0.190730 (+0.7%) |
| HEIC 48 MP 10-bit | 278.40 → 262.90 (-5.6%) | 322.60 → 278.00 (-13.8%) | 34.08 → 44.37 | 0.175159 → 0.187732 (+7.2%) |
| AVIF 4 MP 8-bit | 96.94 → 88.01 (-9.2%) | 108.25 → 94.04 (-13.1%) | 16.87 → 10.73 | 0.042505 → 0.046125 (+8.5%) |
| AVIF 12 MP 10-bit | 180.58 → 196.34 (+8.7%) | 219.52 → 238.64 (+8.7%) | 10.66 → 17.42 | 0.066683 → 0.061617 (-7.6%) |
| JPEG XL 12 MP lossy | 20.52 → 21.24 (+3.5%) | 22.18 → 24.19 (+9.0%) | 3.08 → 2.80 | 0.596907 → 0.574387 (-3.8%) |
| JPEG XL 24 MP lossless | 21.91 → 22.51 (+2.7%) | 26.49 → 25.05 (-5.4%) | 0.78 → 2.32 | 1.096825 → 1.076570 (-1.8%) |
| BMP 12 MP | 3.98 → 3.70 (-6.9%) | 4.25 → 4.30 (+1.1%) | 0.45 → 0.27 | 3.055635 → 3.257233 (+6.6%) |
| BMP 48 MP | 13.57 → 14.25 (+5.0%) | 16.03 → 19.36 (+20.8%) | 0.97 → 0.81 | 3.553745 → 3.380511 (-4.9%) |
| JPEG 256 px | 19.35 → 19.40 (+0.3%) | 22.32 → 22.29 (-0.1%) | 3.65 → 2.47 | 0.002625 → 0.002576 (-1.9%) |
| PNG 256 px | 36.69 → 36.85 (+0.4%) | 41.22 → 44.42 (+7.8%) | 4.47 → 6.95 | 0.001359 → 0.001376 (+1.2%) |
| WebP 256 px | 75.98 → 79.67 (+4.9%) | 79.59 → 88.30 (+10.9%) | 7.39 → 7.37 | 0.000653 → 0.000622 (-4.7%) |
| HEIC 256 px | 67.02 → 66.71 (-0.5%) | 73.04 → 74.85 (+2.5%) | 15.26 → 15.30 | 0.000772 → 0.000776 (+0.6%) |
| AVIF 256 px | 93.06 → 96.90 (+4.1%) | 116.01 → 105.14 (-9.4%) | 13.86 → 16.69 | 0.000720 → 0.000697 (-3.3%) |
| JPEG XL 256 px | 21.75 → 24.11 (+10.8%) | 27.58 → 27.82 (+0.9%) | 0.40 → 5.14 | 0.002260 → 0.002121 (-6.1%) |
| GIF 256 px | 0.83 → 0.83 (+0.4%) | 1.01 → 1.00 (-1.1%) | 0.13 → 0.41 | 0.060715 → 0.074133 (+22.1%) |
| Animated WebP 256 px | 2.14 → 3.32 (+54.7%) | 2.74 → 3.83 (+39.7%) | 0.23 → 1.74 | 0.017405 → 0.013926 (-20.0%) |
| APNG 256 px | 4.97 → 5.70 (+14.8%) | 7.01 → 6.70 (-4.4%) | 0.60 → 1.92 | 0.007518 → 0.007042 (-6.3%) |
| BMP 256 px | 4.86 → 6.28 (+29.1%) | 6.32 → 7.05 (+11.5%) | 0.64 → 2.60 | 0.010263 → 0.009067 (-11.7%) |
| GIF 800 x 600 | 1.05 → 1.45 (+39.0%) | 1.26 → 1.79 (+42.3%) | 0.17 → 0.53 | 5.645493 → 4.430131 (-21.5%) |
| Animated WebP 1080p | 5.16 → 5.30 (+2.7%) | 6.01 → 6.46 (+7.5%) | 0.57 → 0.72 | 4.871346 → 4.770749 (-2.1%) |
| APNG 1080p | 20.24 → 23.58 (+16.5%) | 24.20 → 27.85 (+15.1%) | 1.47 → 4.47 | 1.235895 → 1.094419 (-11.4%) |

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.6.0) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52688472791)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.5.9 and skipped the update from 1.6.0.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.6.0-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.0/ClassicPhotoViewer-1.6.0-Windows-ARM64-source.zip) | 1880021 | `f771eff9200c24b3088e069240cb46689db27da8ad509fe1f497863a0f705285` |
| [ClassicPhotoViewer-1.6.0-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.0/ClassicPhotoViewer-1.6.0-Windows-x64-AMD64-source.zip) | 1883037 | `54798bd9f602c1c7e1a491d26cd3a457211365d158f46189169e39222a746f04` |
| [ClassicPhotoViewer-1.6.0-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.0/ClassicPhotoViewer-1.6.0-macOS-Apple-silicon-arm64-source.zip) | 1732536 | `427e6bba4db9078d9d3037f5599c99a244c6d3a46cf095f12f88466bd0dacd83` |
| [ClassicPhotoViewer-1.6.0-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.0/ClassicPhotoViewer-1.6.0-macOS-Apple-silicon-arm64.pkg) | 6162571 | `df1b883e31c93b5c277f7cab111b7c04eac7fb42f2150903b7ada898f9cdf748` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.0/ClassicPhotoViewerSetup-arm64.exe) | 13298688 | `5a07a30a42f0851c6e3c97937b2fd9f4485ce6e78db9ecf4cc5e1c99d163cf85` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.6.0/ClassicPhotoViewerSetup.exe) | 13999616 | `4bbf3f23b26a2fafcdadba2210aceb78b2dda6b20eb2cee799f8cbebcd1742de` |
