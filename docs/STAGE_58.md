# Stage 58 · Classic Photo Viewer UI 1.5.3

[Stage plan](ROADMAP_AFTER_1.5.0.md) · [Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.5.3) · [Product and build guide](RELEASE_1.5.3_README.md) · [Results by file](stage58-outcomes.tsv)

Version 1.5.3 speeds up frame preparation on Apple silicon and extends the shared raster reader for Windows x64 (AMD64), Windows ARM64 and macOS arm64. All comparisons below go from 1.5.2 to 1.5.3 unless otherwise indicated.

* On macOS 26 the CPV-2 animation score rose from 229,063 to 240,197 (+4.9%). Median work to prepare twelve display surfaces, including decode and advances, fell by 7.6% for GIF, 15.8% for animated WebP and 8.3% for APNG. The corresponding p95 times fell by 10.0%, 10.4% and 10.7%. All readbacks agreed. Isolating the public decoders gave mixed results. APNG took 7.7% longer at the median. GIF and WebP had higher p95 decode times.
* The [AppKit checks](#animation-presentation-on-apple-silicon) showed mixed frame timing on macOS 26. In the first test the median lateness rose from 0.349 to 0.551 ms. In the [longer test](#extended-presentation-check-on-macos-26) the medians were 0.140 and 0.142 ms. Lateness at p95 fell from 14.236 to 8.353 ms, while p99 rose from 401 to 431 ms. Both versions had one long stall per process on the second host. A first-loop pause remains unresolved.
* On macOS 26, first display at launch improved from 319 to 294 ms across 15 photos and from 208 to 187 ms for the first GIF frame. The photo p95 at launch rose from 526 to 795 ms. In a ready window, first display took 102 → 112 ms across the photos and 18.9 → 13.3 ms for GIF. See [time to first display](#time-to-first-display).
* The CPV-2 overall score changed by +1.9% on Windows AMD64, −1.7% on Windows ARM64 and +6.6% on macOS 15. It stayed within 0.1% on macOS 26. The Windows animation scores fell 2.6% and 8.6% respectively. On Windows ARM64 and macOS 26, thumbnail scores declined by 5.2% and 2.0%. See [performance](#performance) for paired results and host details.
* An independent set of 2,653 files yielded 19 more displays and 19 more thumbnails. The additions were 18 full TIFF images and a partial BMP. Six damaged GIFs now report partial recovery. The set still includes 76 rejections. The [holdout results](#independent-public-holdout) distinguish the first blind run from the subsequent retest.
* The native tests checked a 104.9 MP PNG at source resolution without allocating a full image buffer. This path has explicit size and layout limits. See [panorama checks](#panorama-checks).
* All 1,240 registered test executions passed. A separate replay checked 112,439 animation frames. The [file regression](#file-regression) explains the 87 local follow-ups to the hosted public corpus job and the known rejections.

## Native implementation

The same C++23 core serves Windows AMD64, Windows ARM64 and macOS on Apple silicon. Codecs and pixel operations stay in the project. System APIs still supply windows, presentation and shell integration. CPV-2 and CPV-3 use the existing generators and scoring rules.

### Animation on macOS 26

* The one-shot timer for the visible frame keeps its deadline when several preparation callbacks finish together. A change of deadline, suspension or firing clears or replaces the active request. Playback still uses the encoded delays.
* For independent APNG and animated WebP frames the player can retain consecutive identical rows. [The Apple surface builder](../ports/macos-arm64/animation_surface.hpp) now premultiplies the first row of a run directly into its owned output and copies the result for repetitions. At 4 MiB and above the conversion can run in three non-overlapping horizontal bands. A band starts with its own conversion, even in the middle of a run. Readers that need straight BGRA still get the full original samples on demand.
* GIF retains its indexed storage policy above 8 MiB. Interlaced frames with a full palette can copy rows directly or use the native palette expansion. The Apple LZW decoder copies 33 to 64 byte phrases with two fixed-size reads inside the completed phrase.
* For repeated scanlines the Apple PNG reader checks all residual bytes including the filter. When equal, it reuses the change in Adler A and adjusts Adler B for the new starting sum, including at the 32 KiB history boundary. The normal trailer check stays in force. A retained Sub row is converted back to straight RGBA only when the next vertical predictor needs it. Lossless WebP can copy a growing span of identical rows.
* The [first paired measurement](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52352149046) exposed a GIF regression. Eagerly expanding up to 24 MiB reduced the time in advance but increased median decode from 1.436 to 1.820 ms and increased retained memory. That experiment and an extra copy in the full-frame PNG path were removed. The performance tables below use only the final build.
* [Stage 58 tests](../tests/stage58_tests.cpp) compare the direct row path with normal playback during 25 successive frame visits, mixing band rendering and straight reads. Five scanline strides test repeated and changing residuals, checksum rejection after history compaction and the switch from Sub to Up filtering. Mac checks also retain display providers past player release, then verify all twelve outputs.

### Common raster formats

| Format | Change | Scope |
| --- | --- | --- |
| JPEG | Read the number of lines after the first scan when the frame height is zero. The reduced thumbnail path uses the same geometry. | Require the correct DNL length and value. Skip byte stuffing and restart markers. Do not search embedded application data or subsequent scans. |
| PNG | Generate an overview and a lossless row index during a single decode. The viewer can request a rectangular region at source resolution and cancel obsolete requests. | Non-interlaced stills above 64 Mi pixels and up to 128 Mi pixels, bounded by 65,536 per side, compressed input and filtered sizes. Ordinary full-raster limits stay in force. |
| BMP and DIB | Recognise the short OS/2 header and retain complete samples from more truncated indexed, high-colour and bitfield images. Retain a usable RLE prefix where available. | Display recovery is separate from strict decoding. Undecoded pixels remain transparent. |
| TIFF | Convert 8- and 16-bit ICCLab and default 8-bit ITULab. Read unassociated Lab alpha, packed 4-bit RGB and RGBA, uncompressed chunky RGBX and selected auxiliary samples. Tiled images can carry a redundant RowsPerStrip field. | An undeclared fourth uncompressed RGB sample is treated as padding. Explicit alpha is honoured. Custom ITU Decode ranges, competing strip and tile arrays and ambiguous alpha positions remain unsupported. |
| GIF | Propagate partial recovery to the generic display API when an interrupted GIF still yields an image. | The recovered first frame alone cannot establish that all frames were restored. |
| WebP | The display reader tolerates nonzero pad bytes and interrupted trailing EXIF or XMP on extended still images. Animated recovery exposes partial status. | Chunk sizes and frame boundaries still have to validate. The strict reader rejects the malformed fixtures. Missing metadata cannot be reconstructed. |

[Diagnostics](../src/diagnostic.cpp) now compare recognised signatures with supported filename hints and report selected layout, sample and recovery categories. Tests include a JPEG named as a BMP. Reports omit the private test path and free-form file metadata. They can still contain technical information such as image dimensions.

### Panorama checks

The generated 25,601 × 4,096 fixture contains 104,861,696 RGBA pixels. It exercises the 4,096 × 655 overview, the 256 × 41 thumbnail, twelve 201 × 97 crops at both ends and in the middle, hidden colour under zero alpha, cancellation, invalid rectangles and a rejected CRC error. The crop checks compare all channels against the generating formula.

The [detail source](../src/png_detail.inc) stores a complete row every 64 lines and the changed span on intervening lines. It keeps at most 48 MiB of patch payload. If the budget is exceeded, it releases the index, retains the validated compressed bytes and reconstructs rows up to the requested rectangle. This avoids a full 400 MiB raster for this example. Repeated zoom near the bottom of a high-detail PNG can cost another pass through almost the entire compressed image. The cap on patch payload is not a total process memory limit.

The main fixture changes colour every eight rows, crossing the patch budget. A second Linux pass changed the colour and alpha intervals from eight to sixteen rows, asserted that the compressed input had not been transferred to the fallback and checked the same twelve regions against the updated formula. Both modes passed.

## Independent public holdout

The [input list](stage58-holdout.jsonl) was frozen before implementation in [this commit](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/10c8388bd51b3253200f7ef461cf7dbb179202164a06633a206251d62ac7c8b8). Its 2,653 distinct SHA-256 digests cover 20 public repositories and 301,333,138 bytes. Each download had to match the frozen length and digest. The table groups inputs by the original extension. Actual format detection uses the bytes. Some names disagree with their signature.

The first run uses the [initial raster changes](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/a919d4928395615ec2ccd54e193e3cafd87ffcc1315de706f6a854cd4373fedd). Its column stays separate from the final retest after examining TIFF rejections. See [per-file results](stage58-outcomes.tsv) for the zero-based input index, display result and 256 px thumbnail path. Each cell in the last three columns shows **full first image / partial first image / successful thumbnail**. A recovered thumbnail counts as successful. A first frame says nothing about later animation frames.

| Source group | Files | 1.5.2 | First blind run | 1.5.3 retest |
| --- | ---: | ---: | ---: | ---: |
| BMP | 108 | 101 / 5 / 106 | 101 / 6 / 107 | 101 / 6 / 107 |
| GIF | 196 | 196 / 0 / 196 | 190 / 6 / 196 | 190 / 6 / 196 |
| JPEG | 863 | 845 / 2 / 843 | 845 / 2 / 843 | 845 / 2 / 843 |
| PNG | 1,000 | 998 / 2 / 1,000 | 998 / 2 / 1,000 | 998 / 2 / 1,000 |
| TIFF | 291 | 214 / 0 / 214 | 214 / 0 / 214 | 232 / 0 / 232 |
| WebP | 195 | 195 / 0 / 195 | 195 / 0 / 195 | 195 / 0 / 195 |
| **Total** | 2,653 | 2,549 / 9 / 2,554 | 2,543 / 16 / 2,555 | 2,561 / 16 / 2,573 |

The mixed public set contains corruption tests, unsupported profiles and over-budget headers, including TIFF files declaring billion-pixel dimensions. There is no independent validity label for every input. These are raw counts across the entire set. They cannot establish the roadmap target of 99.99% on valid mainstream files. Six recovered GIF frames that used to count as full images are now labelled partial. Their pixels did not change.

An additional comparison used the first-image and stream-thumbnail probes on both versions. For the final build the modified TIFF family was replayed in full. All 15,321 previously produced output geometries and 64-bit BGRA fingerprints matched. Counts in order for first image and 96, 128, 256, 512, 1,024 px thumbnails were 2,550, 2,555, 2,554, 2,554, 2,554, 2,554. There were 19 new first images and 19 new thumbnails at each of the five sizes. Checksums measure parity with the prior decoder. The generic probe omits the dedicated JPEG and PNG display fallbacks. Eight more inputs used those paths in both versions. For them the old and new JPEG, PNG and DEFLATE implementations were linked separately against the shared supporting code and all decoded BGRA bytes compared equal. The generated regression tests also compare specific pixels against known values.

To repeat, run [stage58_holdout.py](../tests/stage58_holdout.py) from the development repository with the old and new `compatibility_probe` executables as its two arguments. For the pixel pass provide the two [stage42_replay](../tools/stage42_replay.cpp) binaries and add `--pixels`. Requests alternate old-first and new-first by input index. The external files are never included in release packages.

## File regression

The portable runs use the project C++ decoders on Linux AMD64. The sets overlap and their counts must not be added. Unless specified otherwise the thumbnail edges are 96, 128, 256, 512 and 1,024 px.

| Animation | Unique inputs | Frames per pass |
| --- | ---: | ---: |
| GIF | 681 | 39,771 |
| Animated WebP | 651 | 37,036 |
| APNG | 532 | 35,632 |
| **Total** | 1,864 | 112,439 |

The [animation probe](../tools/stage48_playback.cpp) compared frame pixels, timing, disposal and the first loop boundary against the project’s serial path. The from-memory and stream probes also checked poster or first-frame and thumbnail fingerprints for the published [motion inputs](stage48-motion.jsonl), [additional set](stage48-additional.jsonl) and [Stage 55 set](stage55-motion.jsonl). These checks measure consistency with the serial path. They cannot prove universal decoder conformance.

The [public compatibility set](../tests/compatibility_corpus.jsonl) covers 35,712,662,275 bytes and 2,736 distinct inputs. Across the hosted replay and local verification, 2,718 produced an image and a 256 px thumbnail, including 31 partial results, four base layers and two posters. The other 18 reproduced recorded rejections.

The [four public replay shards](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52349619445) remain red by design when any outcome or input needs review. For this run there were 57 download errors, 26 length mismatches and four newly labelled partial GIFs. We locally verified all 87 using the original length and SHA-256. For the four GIFs, the viewer and five thumbnail fingerprints matched 1.5.2 before the [expected status](../tests/compatibility_updates.json) was updated. The remaining tuning is conditional on Apple or ARM64. Repeating the AMD64 Linux replay build against the shipping codec produced an identical executable. The final TIFF changes were followed by another run of all 100 TIFFs, 120 BigTIFFs and 100 GIFs in the set. All 2,736 outcomes are accounted for.

* The 79 AVIF and 27 JPEG XL [conformance inputs](stage47-public.jsonl) and 100 other JPEG XL inputs kept the 1.5.2 geometry and output fingerprints, including expected failures. On those 100 inputs, scalar and automatic JPEG XL paths agreed for 91 images and nine rejections. The playback cross-check included eight animations and two progressive stills. Of 133 [viewport probes](../tools/stage57_zoom.cpp), 131 passed and two AVIF files retained the known invalid colour or alpha selection rejection.
* All 106 [Nikon ND2 inputs](stage54-nd2.jsonl) matched prior results for the tested planes and thumbnails. The scientific, medical and texture sets matched all 1,193 recorded results. The main pass produced 1,013 images and 1,012 first-size thumbnails. The largest [XISF](stage43-xisf.jsonl) also passed the dedicated large-file path.
* All 3,155 [document checks](stage53-documents.jsonl), including 2,047 PDFs, matched recorded dimensions and fingerprints for the tested views. Of these, 2,599 displayed and 556 reproduced known rejections. This is a regression comparison of selected views. It cannot establish the accuracy of every page or font.
* Additional comparisons covered 1,443 [vector and motion records](stage51-vectors.jsonl), 256 [artwork inputs](stage52-artwork.jsonl) and 558 [layered files](stage52-layers.jsonl) with 773 original and derived cases. There were 496 layered renders, 247 merged images, 21 previews, six regular images and three rejections.

## Native regression

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 210 | 0 |
| Windows ARM64 | 210 | 0 |
| macOS 15 arm64 | 206 | 0 |
| Linux x64 | 204 | 0 |
| Linux ARM64 | 204 | 0 |
| macOS 26 arm64 | 206 | 0 |
| **Total** | **1240** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

## Performance

The reference is 1.5.2. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.5.3. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V45 96-Core Processor | 29302.80 → 29922.62 (+2.1%) | 35427.60 → 37098.42 (+4.7%) | 152446.91 → 148439.67 (-2.6%) | 35217.07 → 35882.68 (+1.9%) | 538.06 → 538.35 (+0.1%) |
| Windows ARM64 | Cobalt 200 | 31559.99 → 31468.39 (-0.3%) | 36448.27 → 34549.94 (-5.2%) | 168836.84 → 154316.53 (-8.6%) | 37862.83 → 37211.71 (-1.7%) | 546.18 → 546.56 (+0.1%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 39225.24 → 41056.35 (+4.7%) | 45094.96 → 49188.49 (+9.1%) | 154765.60 → 186212.74 (+20.3%) | 45591.85 → 48605.38 (+6.6%) | 809.32 → 799.71 (-1.2%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 52575.48 → 52412.01 (-0.3%) | 59826.10 → 58611.46 (-2.0%) | 229062.58 → 240197.09 (+4.9%) | 61688.23 → 61704.98 (+0.0%) | 905.69 → 908.03 (+0.3%) |

### Variation in CPV-2 animation scores

These are all individual scores, rounded to the nearest point. The first group ran in the order 1.5.2, 1.5.3, 1.5.3, 1.5.2. Mac hosts also ran a second group with the order reversed. Each column lists a version’s runs in chronological order. Neither the fastest nor the slowest run was discarded.

| Host | 1.5.2 | 1.5.3 |
| --- | ---: | ---: |
| Windows AMD64 | 151,366, 153,527 | 148,922, 147,957 |
| Windows ARM64 | 167,876, 169,798 | 171,824, 136,809 |
| macOS 15 | 146,608, 124,885, 190,286, 157,284 | 199,773, 128,354, 205,014, 211,710 |
| macOS 26 | 223,786, 202,240, 245,157, 245,066 | 226,136, 213,414, 262,520, 258,719 |

On macOS 26 each 1.5.3 score was higher than the corresponding 1.5.2 score within its group. Animated WebP made the largest contribution. APNG median time rose from 15.68 to 16.18 ms in CPV-2. The first Windows ARM64 animation score with 1.5.3 exceeded both baseline scores, while the second was lower than either one. With only two samples per version, the mean on that host warrants another measurement on physical hardware.

## Animation presentation on Apple silicon

The [AppKit check](../tools/stage55_clock.cpp) records each assignment of the front image in an instrumented build. The probe reads the index carried by the published surface since the worker can already be ahead of it. Pixel readback and checksums run after timing. It holds playback paused, then records when the front image changes relative to its scheduled deadline over two full loops. Both versions run twice each in A B B A order on each OS. Each format covers 48 transitions per version. The combined row covers 144. The checks reject early transitions, missing frames, a changed frame while paused or mismatched frame CRCs across builds or loops. These are application publication times on hosted Macs. Physical panel scanout, refresh cadence and power use are outside this measurement. Lower is better.

| Host | Animation | Median lateness ms | p95 ms | Over 5 ms |
| --- | --- | ---: | ---: | ---: |
| macOS 15 | GIF | 0.557 → 0.398 (-28.5%) | 1.315 → 1.727 (+31.3%) | 0 → 0 |
| macOS 15 | WebP | 0.602 → 0.642 (+6.6%) | 1.762 → 2.104 (+19.4%) | 0 → 0 |
| macOS 15 | APNG | 0.751 → 0.401 (-46.6%) | 1.835 → 2.029 (+10.6%) | 0 → 0 |
| macOS 15 | **Combined** | 0.683 → 0.437 (-36.0%) | 1.663 → 2.019 (+21.4%) | 0 → 0 |
| macOS 26 | GIF | 0.527 → 0.462 (-12.4%) | 1.198 → 2.052 (+71.2%) | 0 → 0 |
| macOS 26 | WebP | 0.309 → 0.613 (+98.3%) | 1.692 → 1.548 (-8.5%) | 0 → 0 |
| macOS 26 | APNG | 0.264 → 0.400 (+51.8%) | 1.265 → 1.278 (+1.0%) | 0 → 0 |
| macOS 26 | **Combined** | 0.349 → 0.551 (+57.9%) | 1.272 → 1.768 (+39.0%) | 0 → 0 |

### Extended presentation check on macOS 26

The initial result above showed higher lateness on macOS 26 despite lower preparation time. A [second job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52365408889) used the same two source commits and AppKit entry point on a separate macOS 26.7.3 runner (Apple M1 (Virtual)). It started 16 processes per version in four blocks of A B B A B A A B, where A is 1.5.2 and B is 1.5.3. Each process ran two loops of each animation. All 1,152 transitions per version matched the index and pixel CRC of the original check. No frame changed early. The table keeps the two measurements separate. Each format has 384 observations per build. The last column counts process pairs where the median delay was lower in 1.5.3.

| Animation | Median lateness ms | p95 ms | p99 ms | Over 5 ms | Lower medians out of 16 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF | 0.137 → 0.144 | 17.522 → 27.742 | 653.926 → 623.163 | 31 → 24 | 7 |
| Animated WebP | 0.139 → 0.142 | 20.961 → 12.719 | 51.258 → 55.831 | 35 → 25 | 9 |
| APNG | 0.143 → 0.137 | 1.596 → 3.211 | 20.477 → 40.125 | 8 → 13 | 8 |
| **Combined** | 0.140 → 0.142 | 14.236 → 8.353 | 401.455 → 430.764 | 74 → 62 | 9 |

Each of the 32 processes had exactly one delay over 100 ms. In 15 of 16 baseline processes and all 16 candidate processes it was the eleventh GIF transition, near the end of the first loop. The remaining baseline process stalled during WebP. The same GIF transition on the second loop took at most 1.09 ms of extra time in 1.5.2 and 1.58 ms in 1.5.3. Maximum lateness across the whole test rose from 802 to 882 ms. The first host showed no delays over 5 ms. These records localise the pause to the first loop on this host. They do not identify its cause or establish that playback will be smooth on a physical panel.

### Preparation and memory

The [split measurement](../tools/stage55_motion.cpp) uses the same three 12-frame CPV-2 sequences in native C++. Each version runs in four processes with nine measurements per sequence per process. The table compares the 1.5.2 and 1.5.3 viewer paths, including compact-frame expansion. Prepare includes the player and the first image. Active time sums preparation and the next eleven advances inside each run, with no waiting, drawing or hashing on the clock. RSS is the median resident size sampled with the player alive after the last frame. It includes allocator state from earlier sequences. CPV-2 timing in the separate table uses the public decoders and the unchanged benchmark rules. Both paths must match every recorded image digest. Expanding compact rows shifts some work to later frames on the worker queue. Percentage changes are omitted for baselines below 0.01 ms.

| Host | Sequence | Prepare ms | Eleven advances ms | Active median ms | Active p95 ms | RSS MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | GIF | 1.292 → 1.157 (-10.4%) | 0.580 → 0.515 (-11.3%) | 1.930 → 1.666 (-13.7%) | 3.268 → 2.187 (-33.1%) | 23.375 → 25.555 (+9.3%) |
| macOS 15 | WebP | 13.947 → 10.629 (-23.8%) | 2.751 → 2.347 (-14.7%) | 17.316 → 12.773 (-26.2%) | 55.436 → 17.745 (-68.0%) | 101.828 → 97.977 (-3.8%) |
| macOS 15 | APNG | 19.510 → 18.910 (-3.1%) | 2.297 → 2.256 (-1.8%) | 22.398 → 21.782 (-2.7%) | 34.865 → 27.702 (-20.5%) | 154.992 → 144.680 (-6.7%) |
| macOS 26 | GIF | 0.698 → 0.685 (-1.8%) | 0.425 → 0.437 (+2.8%) | 1.117 → 1.128 (+1.0%) | 1.722 → 1.675 (-2.7%) | 16.609 → 16.852 (+1.5%) |
| macOS 26 | WebP | 6.365 → 6.034 (-5.2%) | 1.327 → 1.344 (+1.3%) | 7.696 → 7.335 (-4.7%) | 8.978 → 9.116 (+1.5%) | 85.000 → 85.039 (+0.0%) |
| macOS 26 | APNG | 14.391 → 14.889 (+3.5%) | 1.397 → 1.384 (-1.0%) | 15.784 → 16.308 (+3.3%) | 17.392 → 17.616 (+1.3%) | 124.609 → 124.773 (+0.1%) |

## Paired frame handoff on macOS 26

The [macOS 26.7.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52360682520) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 32.105 → 29.300 (-8.7%) | 51.998 → 37.566 (-27.8%) | 5 |
| PNG 12 MP | 29.830 → 29.180 (-2.2%) | 41.372 → 38.843 (-6.1%) | 4 |
| WebP 12 MP | 70.415 → 64.724 (-8.1%) | 78.905 → 106.046 (+34.4%) | 5 |
| GIF | 1.548 → 1.430 (-7.6%) | 2.082 → 1.873 (-10.0%) | 6 |
| Animated WebP | 11.918 → 10.038 (-15.8%) | 13.984 → 12.536 (-10.4%) | 8 |
| APNG | 21.861 → 20.036 (-8.3%) | 32.874 → 29.354 (-10.7%) | 5 |
| GIF decoder | 1.293 → 1.171 (-9.5%) | 1.438 → 1.797 (+25.0%) | 5 |
| WebP animation decoder | 5.462 → 4.721 (-13.6%) | 6.022 → 6.721 (+11.6%) | 6 |
| APNG decoder | 16.021 → 17.247 (+7.7%) | 25.022 → 26.699 (+6.7%) | 4 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 0.832 → 0.748 (-10.1%) | 0.714 → 0.643 (-10.0%) | 0.026 → 0.029 (+13.0%) |
| Animated WebP | 6.619 → 6.349 (-4.1%) | 1.699 → 0.002 (-99.9%) | 3.395 → 3.539 (+4.2%) |
| APNG | 16.377 → 16.643 (+1.6%) | 1.786 → 0.002 (-99.9%) | 3.939 → 3.503 (-11.1%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Time to first display

The [test entry point](../tools/stage52_paint.cpp) calls the original AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The test uses a disposable checkout. The release contains no timing entry point. The command-line test supplies a file at process entry. The deferred test supplies the name through a test environment variable and requests the file immediately after AppKit finishes launching. Earlier tests which passed the file on the command line could let AppKit request it ahead of the test callback. This version checks that there has been no earlier request. Compare versions within this run. It reports both the total time and the portion after the request. The ready-window test pumps the event loop for 350 ms before requesting the first file. For each scenario and input, eight fresh processes run in a balanced order. Each cell gives the median of four times in ms per version. Timing starts inside the C++ entry point and ends when the AppKit display call returns. The filesystem cache stays enabled. This excludes earlier loader work and physical monitor latency.

The summary is the geometric mean of 15 per-file medians. A separate pooled p95 uses the nearest rank across the 60 individual times per build and scenario. The additional GIF row covers its first frame and stays outside both aggregates. Lower times are better.

### macOS 15 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52360682658)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 139.48 → 118.99 (-14.68%) | 138.63 → 120.62 (-13.00%) | 42.06 → 43.98 (+4.57%) | 51.39 → 47.06 (-8.44%) |
| JPEG 24 MP progressive | 218.29 → 211.13 (-3.28%) | 347.99 → 312.37 (-10.23%) | 189.26 → 195.24 (+3.16%) | 146.88 → 157.49 (+7.22%) |
| JPEG 48 MP baseline | 174.18 → 151.28 (-13.15%) | 199.66 → 174.84 (-12.43%) | 68.20 → 77.38 (+13.47%) | 69.58 → 72.54 (+4.25%) |
| PNG 4 MP RGB | 132.36 → 113.06 (-14.59%) | 148.68 → 132.43 (-10.93%) | 36.54 → 38.18 (+4.50%) | 15.61 → 14.85 (-4.84%) |
| PNG 12 MP RGBA | 148.46 → 116.30 (-21.66%) | 137.73 → 126.23 (-8.35%) | 42.19 → 43.56 (+3.25%) | 45.15 → 52.98 (+17.35%) |
| WebP 4 MP lossless | 134.96 → 114.89 (-14.87%) | 146.00 → 120.04 (-17.78%) | 36.31 → 38.71 (+6.62%) | 9.47 → 8.13 (-14.18%) |
| WebP 12 MP lossy | 144.27 → 125.44 (-13.06%) | 188.28 → 171.44 (-8.95%) | 86.42 → 84.31 (-2.43%) | 88.26 → 93.70 (+6.16%) |
| HEIC 12 MP 8-bit | 141.20 → 130.70 (-7.44%) | 173.01 → 162.42 (-6.13%) | 72.51 → 77.61 (+7.04%) | 80.08 → 80.75 (+0.83%) |
| HEIC 48 MP 10-bit | 324.44 → 375.74 (+15.81%) | 564.91 → 571.73 (+1.21%) | 398.13 → 428.34 (+7.59%) | 283.26 → 275.87 (-2.61%) |
| AVIF 4 MP 8-bit | 156.28 → 136.17 (-12.87%) | 274.31 → 270.15 (-1.52%) | 120.99 → 132.89 (+9.83%) | 109.25 → 107.87 (-1.26%) |
| AVIF 12 MP 10-bit | 236.45 → 221.30 (-6.41%) | 376.97 → 377.81 (+0.22%) | 237.97 → 242.22 (+1.78%) | 189.56 → 197.40 (+4.14%) |
| JPEG XL 12 MP lossy | 192.89 → 187.97 (-2.55%) | 202.40 → 180.01 (-11.06%) | 62.72 → 57.49 (-8.35%) | 35.88 → 35.77 (-0.30%) |
| JPEG XL 24 MP lossless | 177.41 → 135.02 (-23.90%) | 206.37 → 179.02 (-13.25%) | 58.67 → 57.13 (-2.62%) | 42.82 → 43.90 (+2.51%) |
| GIF 800 x 600 | 131.72 → 113.34 (-13.96%) | 173.81 → 182.21 (+4.83%) | 41.41 → 43.35 (+4.70%) | 6.92 → 8.40 (+21.49%) |
| BMP 12 MP | 134.55 → 117.95 (-12.33%) | 194.27 → 216.90 (+11.65%) | 57.37 → 64.42 (+12.29%) | 15.04 → 19.77 (+31.48%) |
| BMP 48 MP | 165.99 → 140.90 (-15.12%) | 247.83 → 175.53 (-29.18%) | 61.76 → 51.19 (-17.11%) | 50.82 → 40.76 (-19.79%) |
| **Geometric mean** | 169.02 → 150.26 (-11.10%) | 216.84 → 197.11 (-9.10%) | 78.87 → 80.92 (+2.60%) | 56.08 → 56.55 (+0.84%) |
| **Pooled p95** | 319.35 → 301.49 (-5.59%) | 473.44 → 420.83 (-11.11%) | 348.06 → 329.89 (-5.22%) | 273.37 → 261.25 (-4.43%) |

The 64 launches with a command-line file generated 64 open requests in 1.5.2 and 64 in 1.5.3. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

### macOS 26 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52360682520)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 263.15 → 265.15 (+0.76%) | 295.01 → 283.91 (-3.76%) | 107.12 → 102.92 (-3.92%) | 75.31 → 80.09 (+6.36%) |
| JPEG 24 MP progressive | 393.89 → 369.86 (-6.10%) | 426.02 → 389.05 (-8.68%) | 237.72 → 213.77 (-10.08%) | 196.14 → 203.53 (+3.77%) |
| JPEG 48 MP baseline | 396.68 → 358.24 (-9.69%) | 701.12 → 978.05 (+39.50%) | 232.72 → 225.21 (-3.23%) | 200.18 → 213.79 (+6.80%) |
| PNG 4 MP RGB | 221.74 → 200.22 (-9.70%) | 239.20 → 204.87 (-14.35%) | 54.53 → 51.92 (-4.77%) | 30.01 → 38.78 (+29.22%) |
| PNG 12 MP RGBA | 283.50 → 267.74 (-5.56%) | 271.05 → 265.17 (-2.17%) | 103.47 → 102.58 (-0.86%) | 84.06 → 87.18 (+3.72%) |
| WebP 4 MP lossless | 236.16 → 217.60 (-7.86%) | 229.31 → 217.03 (-5.36%) | 52.52 → 57.47 (+9.43%) | 24.38 → 35.94 (+47.40%) |
| WebP 12 MP lossy | 257.04 → 236.11 (-8.14%) | 330.09 → 280.61 (-14.99%) | 143.19 → 124.03 (-13.38%) | 118.64 → 120.12 (+1.25%) |
| HEIC 12 MP 8-bit | 266.72 → 243.69 (-8.63%) | 293.23 → 293.16 (-0.02%) | 110.50 → 119.42 (+8.08%) | 101.07 → 110.45 (+9.28%) |
| HEIC 48 MP 10-bit | 1077.11 → 970.16 (-9.93%) | 1081.20 → 1097.62 (+1.52%) | 377.30 → 365.59 (-3.10%) | 365.22 → 370.49 (+1.44%) |
| AVIF 4 MP 8-bit | 228.23 → 223.84 (-1.92%) | 332.14 → 311.73 (-6.14%) | 154.12 → 131.77 (-14.50%) | 119.86 → 127.36 (+6.26%) |
| AVIF 12 MP 10-bit | 351.00 → 303.14 (-13.63%) | 436.40 → 395.10 (-9.46%) | 253.80 → 231.06 (-8.96%) | 220.66 → 228.84 (+3.71%) |
| JPEG XL 12 MP lossy | 312.65 → 269.98 (-13.65%) | 258.69 → 234.82 (-9.23%) | 88.94 → 88.73 (-0.23%) | 63.99 → 68.33 (+6.78%) |
| JPEG XL 24 MP lossless | 319.55 → 278.60 (-12.82%) | 342.48 → 292.26 (-14.66%) | 164.46 → 137.96 (-16.11%) | 108.48 → 116.07 (+7.00%) |
| GIF 800 x 600 | 207.52 → 186.63 (-10.07%) | 231.17 → 204.28 (-11.63%) | 42.61 → 39.43 (-7.45%) | 18.89 → 13.29 (-29.64%) |
| BMP 12 MP | 256.29 → 229.61 (-10.41%) | 249.23 → 234.20 (-6.03%) | 81.77 → 81.77 (-0.01%) | 49.80 → 57.44 (+15.34%) |
| BMP 48 MP | 389.45 → 395.20 (+1.48%) | 387.23 → 347.22 (-10.33%) | 218.01 → 200.79 (-7.90%) | 187.16 → 187.17 (+0.00%) |
| **Geometric mean** | 318.98 → 293.99 (-7.83%) | 353.74 → 336.14 (-4.97%) | 136.54 → 129.84 (-4.91%) | 102.09 → 111.58 (+9.30%) |
| **Pooled p95** | 526.02 → 794.98 (+51.13%) | 985.44 → 1083.65 (+9.97%) | 373.93 → 356.51 (-4.66%) | 358.42 → 362.97 (+1.27%) |

The 64 launches with a command-line file generated 64 open requests in 1.5.2 and 64 in 1.5.3. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

## macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.5.2 → 1.5.3. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 | 1158.0 → 1223.6 (+5.66%) | 577.9 → 579.6 (+0.31%) | 216.0 → 207.2 (-4.06%) | 1129.0 → 1119.0 (-0.89%) |
| macOS 26 | 1028.2 → 1028.2 (+0.00%) | 404.9 → 383.2 (-5.36%) | 186.3 → 184.9 (-0.74%) | 993.7 → 996.8 (+0.31%) |

## Opening files through the Apple viewer

The [file probe](../tools/stage25_mac_io.cpp) opens each input through the viewer’s native Media constructor. Each case ran in both orders, one alternating group per input. This is a different measurement from decoding the entire in-memory CPV-2 suite or starting the viewer and drawing through AppKit. Times are in ms. SD is the population standard deviation across four run medians. The repeated p95 is the mean of the slowest of five opens in each run.

### macOS 15 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 41.65 → 47.88 (+14.9%) | 0.45 → 0.48 (+8.4%) | 0.63 → 0.71 (+12.7%) | 0.07 → 0.06 |
| JPEG 24 MP progressive | 148.84 → 151.65 (+1.9%) | 150.75 → 145.53 (-3.5%) | 161.25 → 157.24 (-2.5%) | 40.49 → 27.65 |
| JPEG 48 MP baseline | 58.85 → 60.54 (+2.9%) | 67.80 → 57.00 (-15.9%) | 76.20 → 66.24 (-13.1%) | 18.18 → 7.66 |
| PNG 4 MP RGB | 16.61 → 13.06 (-21.4%) | 0.07 → 0.07 (+8.0%) | 0.12 → 0.16 (+35.0%) | 0.02 → 0.03 |
| PNG 12 MP RGBA | 32.65 → 40.66 (+24.5%) | 0.65 → 0.68 (+5.8%) | 0.73 → 0.71 (-2.4%) | 0.07 → 0.01 |
| WebP 4 MP lossless | 8.67 → 7.75 (-10.6%) | 0.11 → 0.12 (+3.8%) | 0.20 → 0.20 (-2.3%) | 0.03 → 0.04 |
| WebP 12 MP lossy | 84.42 → 79.02 (-6.4%) | 0.17 → 0.16 (-6.6%) | 0.27 → 0.23 (-15.3%) | 0.02 → 0.02 |
| HEIC 12 MP 8-bit | 74.32 → 76.70 (+3.2%) | 0.07 → 0.07 (+8.6%) | 0.11 → 0.14 (+30.9%) | 0.01 → 0.01 |
| HEIC 48 MP 10-bit | 286.79 → 291.99 (+1.8%) | 291.64 → 303.67 (+4.1%) | 336.76 → 347.51 (+3.2%) | 20.25 → 12.98 |
| AVIF 4 MP 8-bit | 108.72 → 111.35 (+2.4%) | 0.06 → 0.06 (-10.1%) | 0.11 → 0.20 (+83.6%) | 0.01 → 0.02 |
| AVIF 12 MP 10-bit | 179.38 → 186.71 (+4.1%) | 0.13 → 0.13 (+2.4%) | 0.18 → 0.19 (+5.8%) | 0.00 → 0.01 |
| JPEG XL 12 MP lossy | 25.86 → 27.85 (+7.7%) | 0.11 → 0.12 (+10.9%) | 0.27 → 0.16 (-40.7%) | 0.00 → 0.02 |
| JPEG XL 24 MP lossless | 32.07 → 41.04 (+28.0%) | 30.85 → 35.39 (+14.7%) | 32.89 → 37.17 (+13.0%) | 4.17 → 8.16 |
| BMP 12 MP | 11.66 → 19.38 (+66.2%) | 6.55 → 7.27 (+11.0%) | 7.93 → 11.75 (+48.2%) | 1.34 → 1.35 |
| BMP 48 MP | 47.49 → 68.01 (+43.2%) | 28.45 → 28.89 (+1.5%) | 32.74 → 43.22 (+32.0%) | 6.38 → 4.19 |

### macOS 26 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 34.76 → 34.26 (-1.4%) | 0.32 → 0.30 (-3.9%) | 0.44 → 0.48 (+7.1%) | 0.02 → 0.02 |
| JPEG 24 MP progressive | 136.92 → 122.89 (-10.2%) | 119.86 → 106.72 (-11.0%) | 132.45 → 129.26 (-2.4%) | 16.54 → 10.32 |
| JPEG 48 MP baseline | 59.83 → 67.34 (+12.6%) | 47.45 → 45.64 (-3.8%) | 48.84 → 50.10 (+2.6%) | 6.29 → 4.70 |
| PNG 4 MP RGB | 17.67 → 5.75 (-67.4%) | 0.06 → 0.06 (+0.7%) | 0.09 → 0.09 (-2.1%) | 0.01 → 0.01 |
| PNG 12 MP RGBA | 31.02 → 38.41 (+23.8%) | 0.44 → 0.44 (-0.7%) | 0.61 → 0.62 (+2.3%) | 0.01 → 0.02 |
| WebP 4 MP lossless | 11.17 → 2.44 (-78.2%) | 0.10 → 0.10 (-3.4%) | 0.15 → 0.15 (+2.2%) | 0.01 → 0.01 |
| WebP 12 MP lossy | 70.58 → 70.07 (-0.7%) | 0.15 → 0.15 (-2.8%) | 0.17 → 0.19 (+9.7%) | 0.00 → 0.01 |
| HEIC 12 MP 8-bit | 69.91 → 59.44 (-15.0%) | 0.06 → 0.06 (-1.2%) | 0.07 → 0.08 (+6.1%) | 0.01 → 0.01 |
| HEIC 48 MP 10-bit | 222.34 → 239.15 (+7.6%) | 201.10 → 194.66 (-3.2%) | 207.41 → 209.86 (+1.2%) | 11.84 → 6.44 |
| AVIF 4 MP 8-bit | 105.24 → 93.32 (-11.3%) | 0.04 → 0.06 (+23.1%) | 0.07 → 0.08 (+23.0%) | 0.00 → 0.01 |
| AVIF 12 MP 10-bit | 176.48 → 170.41 (-3.4%) | 0.14 → 0.14 (+1.3%) | 0.14 → 0.16 (+10.5%) | 0.00 → 0.00 |
| JPEG XL 12 MP lossy | 29.77 → 19.88 (-33.2%) | 0.10 → 0.11 (+5.2%) | 0.11 → 0.13 (+14.5%) | 0.02 → 0.01 |
| JPEG XL 24 MP lossless | 26.82 → 30.92 (+15.3%) | 19.35 → 18.85 (-2.6%) | 20.98 → 19.65 (-6.3%) | 1.06 → 0.69 |
| BMP 12 MP | 7.39 → 21.32 (+188.2%) | 3.47 → 3.56 (+2.5%) | 3.69 → 3.72 (+0.8%) | 0.06 → 0.22 |
| BMP 48 MP | 28.28 → 52.58 (+86.0%) | 12.22 → 12.32 (+0.8%) | 12.54 → 13.55 (+8.1%) | 0.53 → 0.37 |

## Apple silicon file and thumbnail latency

The interleaved comparison uses the [desktop file interfaces](../tools/stage25_mac_io.cpp) in fresh processes. The four generated CPV-2 files are identical for both versions. No input generation, comparison, process start or drawing time is in these measurements. OS cache stays on. For each file the two builds alternate in a balanced order with six processes per version. The JPEG XL decoding changes in this run are identical to the release. Subsequent scientific container changes are included in full regression.

Each cell shows 1.5.2 → 1.5.3 in milliseconds unless noted. First open includes reading the file. Repeat uses the next five opens in the same process. A 64 MiB decoded-image budget means the large files generally require another decode. The first thumbnail measurement at each size is a cache miss. Repeat times include rereading and comparing the complete compressed file before returning a cached bitmap. A new Quick Look process or another file can prevent reuse.

### macOS 15

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52360682658)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 68.82 → 70.67 (+2.70%) | 98.37 → 79.16 (-19.52%) | 0.0688 → 0.0622 (-9.48%) | 168.09 → 174.80 (+3.99%) |
| HEIC 48 MP, 10-bit | 262.64 → 264.55 (+0.73%) | 331.32 → 271.05 (-18.19%) | 255.9935 → 253.3585 (-1.03%) | 355.64 → 356.05 (+0.11%) |
| JPEG XL 12 MP, VarDCT | 17.75 → 19.64 (+10.64%) | 24.05 → 23.40 (-2.71%) | 0.1113 → 0.1091 (-1.95%) | 124.63 → 123.37 (-1.02%) |
| JPEG XL 24 MP, Modular | 25.76 → 24.64 (-4.33%) | 26.92 → 27.89 (+3.60%) | 22.8059 → 23.1759 (+1.62%) | 108.59 → 108.47 (-0.12%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 70.70 → 69.87 (-1.17%) | 76.82 → 80.59 (+4.91%) | 0.0131 → 0.0138 (+5.23%) | 0.0683 → 0.0768 (+12.51%) |
| HEIC 12 MP, 8-bit | 128 | 70.81 → 69.14 (-2.36%) | 95.76 → 92.71 (-3.18%) | 0.0136 → 0.0136 (-0.15%) | 0.0754 → 0.0790 (+4.78%) |
| HEIC 12 MP, 8-bit | 256 | 71.24 → 70.32 (-1.30%) | 86.23 → 74.65 (-13.44%) | 0.0165 → 0.0163 (-1.01%) | 0.0863 → 0.0991 (+14.90%) |
| HEIC 12 MP, 8-bit | 512 | 73.88 → 72.36 (-2.05%) | 84.95 → 86.45 (+1.77%) | 0.0281 → 0.0275 (-1.93%) | 0.1285 → 0.1343 (+4.52%) |
| HEIC 12 MP, 8-bit | 1024 | 75.55 → 76.67 (+1.49%) | 88.30 → 88.67 (+0.42%) | 0.1963 → 0.2084 (+6.14%) | 0.2890 → 0.3121 (+8.00%) |
| JPEG XL 12 MP, VarDCT | 96 | 19.51 → 21.39 (+9.62%) | 23.17 → 25.53 (+10.20%) | 0.0339 → 0.0348 (+2.83%) | 0.0892 → 0.1116 (+25.05%) |
| JPEG XL 12 MP, VarDCT | 128 | 19.81 → 20.83 (+5.13%) | 22.77 → 23.82 (+4.63%) | 0.0371 → 0.0354 (-4.77%) | 0.1240 → 0.0999 (-19.39%) |
| JPEG XL 12 MP, VarDCT | 256 | 19.97 → 20.78 (+4.05%) | 24.20 → 24.00 (-0.80%) | 0.0363 → 0.0375 (+3.33%) | 0.1214 → 0.1351 (+11.29%) |
| JPEG XL 12 MP, VarDCT | 512 | 21.17 → 19.76 (-6.63%) | 36.35 → 24.37 (-32.96%) | 0.0543 → 0.0510 (-6.06%) | 0.1937 → 0.1681 (-13.24%) |
| JPEG XL 12 MP, VarDCT | 1024 | 25.18 → 25.93 (+2.94%) | 28.43 → 49.68 (+74.74%) | 0.2618 → 0.2954 (+12.84%) | 0.3808 → 0.4304 (+13.00%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### macOS 26

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52360682520)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 55.39 → 55.04 (-0.63%) | 60.13 → 58.53 (-2.67%) | 0.0737 → 0.0686 (-6.82%) | 136.67 → 136.62 (-0.04%) |
| HEIC 48 MP, 10-bit | 214.15 → 213.72 (-0.20%) | 222.73 → 240.13 (+7.81%) | 189.0325 → 187.9430 (-0.58%) | 346.73 → 346.69 (-0.01%) |
| JPEG XL 12 MP, VarDCT | 17.13 → 17.37 (+1.36%) | 19.12 → 19.19 (+0.37%) | 0.1149 → 0.1087 (-5.44%) | 111.32 → 111.20 (-0.11%) |
| JPEG XL 24 MP, Modular | 24.19 → 24.96 (+3.18%) | 27.26 → 27.82 (+2.04%) | 18.3023 → 18.4396 (+0.75%) | 108.45 → 108.43 (-0.02%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 47.84 → 47.84 (-0.00%) | 52.13 → 51.44 (-1.32%) | 0.0138 → 0.0142 (+3.32%) | 0.0765 → 0.0856 (+11.87%) |
| HEIC 12 MP, 8-bit | 128 | 47.81 → 47.56 (-0.53%) | 51.97 → 51.68 (-0.55%) | 0.0141 → 0.0140 (-0.74%) | 0.0702 → 0.0780 (+11.04%) |
| HEIC 12 MP, 8-bit | 256 | 50.33 → 49.80 (-1.06%) | 54.11 → 53.85 (-0.47%) | 0.0163 → 0.0163 (+0.00%) | 0.0797 → 0.0780 (-2.14%) |
| HEIC 12 MP, 8-bit | 512 | 48.06 → 48.71 (+1.34%) | 51.26 → 51.02 (-0.47%) | 0.0266 → 0.0295 (+10.79%) | 0.1455 → 0.1615 (+10.98%) |
| HEIC 12 MP, 8-bit | 1024 | 54.91 → 54.98 (+0.12%) | 56.99 → 59.48 (+4.37%) | 0.0723 → 0.0790 (+9.28%) | 0.1623 → 0.1631 (+0.54%) |
| JPEG XL 12 MP, VarDCT | 96 | 16.44 → 16.08 (-2.17%) | 21.35 → 18.86 (-11.68%) | 0.0351 → 0.0360 (+2.49%) | 0.1081 → 0.1158 (+7.09%) |
| JPEG XL 12 MP, VarDCT | 128 | 15.63 → 15.50 (-0.83%) | 17.32 → 19.87 (+14.75%) | 0.0352 → 0.0359 (+2.01%) | 0.1153 → 0.1204 (+4.45%) |
| JPEG XL 12 MP, VarDCT | 256 | 17.67 → 18.14 (+2.66%) | 19.72 → 19.45 (-1.38%) | 0.0362 → 0.0371 (+2.53%) | 0.1361 → 0.1334 (-2.05%) |
| JPEG XL 12 MP, VarDCT | 512 | 15.64 → 16.30 (+4.25%) | 16.35 → 19.34 (+18.30%) | 0.0502 → 0.0495 (-1.41%) | 0.1746 → 0.1659 (-4.98%) |
| JPEG XL 12 MP, VarDCT | 1024 | 21.02 → 21.10 (+0.41%) | 22.81 → 24.49 (+7.35%) | 0.1221 → 0.1030 (-15.64%) | 0.3812 → 0.4279 (+12.25%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### Public HEIC and JPEG XL files on macOS 15

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52360682658) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 143.37 → 145.67 (+1.60%) | 7.51 → 7.55 (+0.47%) | 0.2233 → 0.2168 (-2.89%) |
| HEIC 381c81913d9f | 8000×6000 | 906.01 → 948.37 (+4.68%) | 927.47 → 951.83 (+2.63%) | 965.6390 → 1008.1830 (+4.41%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 259.04 → 262.47 (+1.32%) | 267.26 → 266.41 (-0.32%) | 0.2445 → 0.2372 (-2.98%) |
| HEIC d4ca85af5574 | 4032×3024 | 560.75 → 650.33 (+15.98%) | 8.15 → 8.17 (+0.21%) | 7.9526 → 7.8460 (-1.34%) |
| HEIC 183072b6bdb7 | 3024×4032 | 809.39 → 841.83 (+4.01%) | 809.88 → 847.95 (+4.70%) | 831.6815 → 814.0755 (-2.12%) |
| HEIC 4a604f5f28de | 3000×4000 | 121.72 → 120.08 (-1.35%) | 4.35 → 4.27 (-1.82%) | 4.1120 → 4.0322 (-1.94%) |
| HEIC 6a185aa94b51 | 7008×4672 | 1805.49 → 1852.88 (+2.62%) | 97.00 → 97.22 (+0.22%) | 97.4876 → 100.6536 (+3.25%) |
| HEIC 7d677d740f93 | 3024×4032 | 452.59 → 450.02 (-0.57%) | 467.93 → 449.61 (-3.92%) | 458.8275 → 450.6360 (-1.79%) |
| JXL 69d2f377330a | 2268×1512 | 353.10 → 353.90 (+0.23%) | 358.96 → 352.28 (-1.86%) | 0.5552 → 0.5187 (-6.58%) |
| JXL e1772c603a30 | 2268×1512 | 354.97 → 356.16 (+0.33%) | 353.24 → 352.33 (-0.26%) | 0.5427 → 0.5331 (-1.76%) |
| JXL a30abf0a98a7 | 2268×1512 | 366.65 → 364.47 (-0.59%) | 369.81 → 362.81 (-1.89%) | 0.4960 → 0.4575 (-7.76%) |
| JXL b86339533a63 | 2268×1512 | 486.34 → 472.39 (-2.87%) | 441.85 → 534.44 (+20.95%) | 0.4861 → 0.6717 (+38.19%) |
| JXL f626d866323d | 2268×1512 | 381.87 → 394.63 (+3.34%) | 381.00 → 399.31 (+4.81%) | 0.6331 → 0.5787 (-8.59%) |
| JXL fc2f06a2c3ef | 2268×1512 | 193.65 → 167.10 (-13.71%) | 20.69 → 18.42 (-10.97%) | 0.1842 → 0.1591 (-13.63%) |
| JXL 9ecb01bed20c | 2268×1512 | 126.71 → 135.59 (+7.01%) | 126.30 → 136.73 (+8.25%) | 0.1905 → 0.2148 (+12.77%) |
| JXL 0ff5da49a712 | 2268×1512 | 81.87 → 84.76 (+3.53%) | 84.16 → 83.16 (-1.18%) | 0.2190 → 0.2166 (-1.08%) |
| **HEIC geometric mean** | 8 inputs | 444.32 → 459.50 (+3.42%) | 83.77 → 83.98 (+0.24%) | 22.4324 → 22.2730 (-0.71%) |
| **JXL geometric mean** | 8 inputs | 253.67 → 252.35 (-0.52%) | 190.52 → 194.08 (+1.87%) | 0.3703 → 0.3717 (+0.37%) |

### Public HEIC and JPEG XL files on macOS 26

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52360682520) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 129.86 → 129.22 (-0.49%) | 7.11 → 7.12 (+0.10%) | 0.1116 → 0.1230 (+10.27%) |
| HEIC 381c81913d9f | 8000×6000 | 970.28 → 806.01 (-16.93%) | 906.57 → 959.48 (+5.84%) | 841.5580 → 893.5545 (+6.18%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 187.16 → 188.15 (+0.53%) | 182.44 → 190.12 (+4.21%) | 0.2432 → 0.2478 (+1.87%) |
| HEIC d4ca85af5574 | 4032×3024 | 469.34 → 450.99 (-3.91%) | 7.64 → 7.50 (-1.83%) | 7.4816 → 7.2401 (-3.23%) |
| HEIC 183072b6bdb7 | 3024×4032 | 1006.89 → 1031.46 (+2.44%) | 912.93 → 995.77 (+9.07%) | 951.7485 → 940.1165 (-1.22%) |
| HEIC 4a604f5f28de | 3000×4000 | 198.73 → 223.82 (+12.62%) | 4.25 → 4.74 (+11.58%) | 4.2535 → 4.1901 (-1.49%) |
| HEIC 6a185aa94b51 | 7008×4672 | 2156.30 → 2321.66 (+7.67%) | 123.01 → 117.37 (-4.59%) | 117.5620 → 108.2605 (-7.91%) |
| HEIC 7d677d740f93 | 3024×4032 | 574.14 → 591.76 (+3.07%) | 595.18 → 552.39 (-7.19%) | 580.1670 → 532.4015 (-8.23%) |
| JXL 69d2f377330a | 2268×1512 | 415.25 → 420.49 (+1.26%) | 421.57 → 399.63 (-5.20%) | 1.1023 → 0.8778 (-20.37%) |
| JXL e1772c603a30 | 2268×1512 | 420.13 → 484.45 (+15.31%) | 418.49 → 449.52 (+7.41%) | 0.7051 → 0.6971 (-1.14%) |
| JXL a30abf0a98a7 | 2268×1512 | 424.23 → 412.40 (-2.79%) | 427.51 → 413.25 (-3.34%) | 0.4858 → 0.5501 (+13.24%) |
| JXL b86339533a63 | 2268×1512 | 462.47 → 467.35 (+1.05%) | 464.27 → 474.57 (+2.22%) | 0.7223 → 0.6287 (-12.96%) |
| JXL f626d866323d | 2268×1512 | 433.22 → 409.06 (-5.58%) | 400.20 → 405.65 (+1.36%) | 0.6356 → 0.6721 (+5.73%) |
| JXL fc2f06a2c3ef | 2268×1512 | 133.68 → 141.26 (+5.67%) | 16.81 → 17.35 (+3.25%) | 0.1350 → 0.1514 (+12.14%) |
| JXL 9ecb01bed20c | 2268×1512 | 123.72 → 134.00 (+8.32%) | 128.17 → 117.26 (-8.51%) | 0.2155 → 0.2226 (+3.28%) |
| JXL 0ff5da49a712 | 2268×1512 | 80.81 → 80.18 (-0.78%) | 75.36 → 79.77 (+5.86%) | 0.2109 → 0.2421 (+14.77%) |
| **HEIC geometric mean** | 8 inputs | 478.36 → 479.69 (+0.28%) | 84.32 → 85.97 (+1.96%) | 21.5880 → 21.4475 (-0.65%) |
| **JXL geometric mean** | 8 inputs | 258.30 → 265.08 (+2.62%) | 197.07 → 197.55 (+0.25%) | 0.4250 → 0.4296 (+1.09%) |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The HEIC and AVIF thumbnail cases are 12 MP and 4 MP respectively, both 8-bit. JPEG XL is 12 MP lossy. The labels correspond to CPV-2 inputs 4, 7, 9 and 11. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | PNG 96 px | 29.15 → 29.49 (+1.2%) | 0.41 → 0.37 (-10.0%) | 0.66 → 0.58 (-11.6%) | 0.06 → 0.05 |
| macOS 15 arm64 | PNG 128 px | 29.41 → 29.71 (+1.0%) | 0.40 → 0.39 (-1.5%) | 0.62 → 0.58 (-6.1%) | 0.05 → 0.04 |
| macOS 15 arm64 | PNG 256 px | 29.35 → 30.10 (+2.6%) | 0.41 → 0.39 (-5.1%) | 0.63 → 0.61 (-4.4%) | 0.06 → 0.06 |
| macOS 15 arm64 | PNG 512 px | 29.82 → 30.23 (+1.4%) | 0.44 → 0.47 (+6.4%) | 0.68 → 0.66 (-3.1%) | 0.06 → 0.06 |
| macOS 15 arm64 | PNG 1024 px | 32.08 → 32.75 (+2.1%) | 0.74 → 0.70 (-5.6%) | 0.90 → 0.91 (+0.1%) | 0.08 → 0.07 |
| macOS 15 arm64 | HEIC 96 px | 68.51 → 67.84 (-1.0%) | 0.0129 → 0.0182 (+40.885%) | 0.0633 → 0.0798 (+26.100%) | 0.00 → 0.01 |
| macOS 15 arm64 | HEIC 128 px | 67.23 → 67.90 (+1.0%) | 0.0139 → 0.0148 (+7.068%) | 0.0706 → 0.0762 (+8.014%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 256 px | 66.78 → 68.80 (+3.0%) | 0.0166 → 0.0162 (-2.266%) | 0.0739 → 0.0845 (+14.283%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 512 px | 73.70 → 73.84 (+0.2%) | 0.0271 → 0.0283 (+4.774%) | 0.14 → 0.12 (-8.6%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 1024 px | 79.55 → 76.77 (-3.5%) | 0.24 → 0.27 (+11.5%) | 0.35 → 0.37 (+5.1%) | 0.06 → 0.08 |
| macOS 15 arm64 | AVIF 96 px | 103.29 → 102.87 (-0.4%) | 108.59 → 106.87 (-1.6%) | 125.10 → 112.77 (-9.9%) | 9.87 → 10.51 |
| macOS 15 arm64 | AVIF 128 px | 107.94 → 102.80 (-4.8%) | 100.20 → 101.86 (+1.7%) | 106.71 → 102.66 (-3.8%) | 5.37 → 6.67 |
| macOS 15 arm64 | AVIF 256 px | 106.54 → 106.81 (+0.3%) | 104.35 → 100.73 (-3.5%) | 128.96 → 108.93 (-15.5%) | 5.00 → 5.80 |
| macOS 15 arm64 | AVIF 512 px | 99.33 → 101.09 (+1.8%) | 99.43 → 102.96 (+3.5%) | 102.71 → 111.30 (+8.4%) | 4.04 → 5.91 |
| macOS 15 arm64 | AVIF 1024 px | 102.22 → 103.63 (+1.4%) | 101.83 → 103.92 (+2.0%) | 104.01 → 114.26 (+9.9%) | 3.46 → 5.78 |
| macOS 15 arm64 | JPEG XL 96 px | 24.07 → 23.77 (-1.2%) | 0.0372 → 0.0651 (+74.959%) | 0.12 → 0.28 (+136.3%) | 0.01 → 0.04 |
| macOS 15 arm64 | JPEG XL 128 px | 22.22 → 22.88 (+3.0%) | 0.0449 → 0.0509 (+13.312%) | 0.12 → 0.12 (+2.6%) | 0.01 → 0.01 |
| macOS 15 arm64 | JPEG XL 256 px | 25.72 → 22.53 (-12.4%) | 0.0370 → 0.0404 (+9.379%) | 0.14 → 0.14 (-2.8%) | 0.00 → 0.01 |
| macOS 15 arm64 | JPEG XL 512 px | 24.75 → 22.47 (-9.2%) | 0.0493 → 0.0522 (+5.960%) | 0.19 → 0.20 (+4.8%) | 0.00 → 0.01 |
| macOS 15 arm64 | JPEG XL 1024 px | 28.93 → 27.46 (-5.1%) | 0.27 → 0.26 (-2.6%) | 0.43 → 0.45 (+4.2%) | 0.04 → 0.09 |
| macOS 26 arm64 | PNG 96 px | 28.48 → 29.02 (+1.9%) | 0.25 → 0.21 (-16.2%) | 0.58 → 0.52 (-10.5%) | 0.06 → 0.02 |
| macOS 26 arm64 | PNG 128 px | 30.55 → 29.34 (-3.9%) | 0.22 → 0.23 (+3.2%) | 0.48 → 0.54 (+13.8%) | 0.03 → 0.03 |
| macOS 26 arm64 | PNG 256 px | 29.18 → 28.80 (-1.3%) | 0.22 → 0.24 (+7.5%) | 0.56 → 0.51 (-8.4%) | 0.02 → 0.05 |
| macOS 26 arm64 | PNG 512 px | 28.67 → 29.12 (+1.6%) | 0.26 → 0.24 (-6.9%) | 0.61 → 0.54 (-11.6%) | 0.03 → 0.03 |
| macOS 26 arm64 | PNG 1024 px | 30.62 → 33.13 (+8.2%) | 0.40 → 0.38 (-7.0%) | 0.85 → 0.93 (+9.9%) | 0.05 → 0.05 |
| macOS 26 arm64 | HEIC 96 px | 50.25 → 50.99 (+1.5%) | 0.0136 → 0.0141 (+3.824%) | 0.0852 → 0.0743 (-12.761%) | 0.00 → 0.00 |
| macOS 26 arm64 | HEIC 128 px | 48.88 → 49.34 (+0.9%) | 0.0153 → 0.0146 (-4.890%) | 0.0732 → 0.0613 (-16.278%) | 0.00 → 0.00 |
| macOS 26 arm64 | HEIC 256 px | 52.92 → 53.27 (+0.7%) | 0.0168 → 0.0170 (+1.116%) | 0.0790 → 0.0846 (+7.150%) | 0.00 → 0.00 |
| macOS 26 arm64 | HEIC 512 px | 49.98 → 49.56 (-0.8%) | 0.0289 → 0.0296 (+2.269%) | 0.16 → 0.15 (-7.0%) | 0.00 → 0.01 |
| macOS 26 arm64 | HEIC 1024 px | 55.88 → 54.70 (-2.1%) | 0.0684 → 0.0700 (+2.407%) | 0.17 → 0.15 (-13.0%) | 0.00 → 0.00 |
| macOS 26 arm64 | AVIF 96 px | 89.45 → 89.03 (-0.5%) | 88.42 → 88.54 (+0.1%) | 89.84 → 91.61 (+2.0%) | 0.18 → 0.21 |
| macOS 26 arm64 | AVIF 128 px | 89.21 → 91.52 (+2.6%) | 90.63 → 90.68 (+0.1%) | 91.61 → 92.80 (+1.3%) | 3.49 → 3.68 |
| macOS 26 arm64 | AVIF 256 px | 91.62 → 89.83 (-2.0%) | 89.20 → 88.72 (-0.5%) | 92.94 → 90.07 (-3.1%) | 0.81 → 0.20 |
| macOS 26 arm64 | AVIF 512 px | 93.04 → 91.68 (-1.5%) | 90.34 → 94.74 (+4.9%) | 92.16 → 98.17 (+6.5%) | 0.32 → 7.66 |
| macOS 26 arm64 | AVIF 1024 px | 93.90 → 96.09 (+2.3%) | 96.06 → 95.44 (-0.6%) | 97.13 → 96.75 (-0.4%) | 4.32 → 6.08 |
| macOS 26 arm64 | JPEG XL 96 px | 16.95 → 16.76 (-1.1%) | 0.0347 → 0.0360 (+3.968%) | 0.11 → 0.11 (-7.0%) | 0.00 → 0.00 |
| macOS 26 arm64 | JPEG XL 128 px | 16.92 → 16.94 (+0.1%) | 0.0387 → 0.0365 (-5.730%) | 0.11 → 0.10 (-3.6%) | 0.00 → 0.00 |
| macOS 26 arm64 | JPEG XL 256 px | 18.93 → 18.86 (-0.4%) | 0.0390 → 0.0371 (-4.863%) | 0.13 → 0.13 (-1.8%) | 0.00 → 0.00 |
| macOS 26 arm64 | JPEG XL 512 px | 17.21 → 16.74 (-2.7%) | 0.0604 → 0.0509 (-15.689%) | 0.16 → 0.15 (-10.7%) | 0.01 → 0.00 |
| macOS 26 arm64 | JPEG XL 1024 px | 23.25 → 22.77 (-2.0%) | 0.11 → 0.13 (+15.7%) | 0.38 → 0.42 (+10.1%) | 0.01 → 0.04 |

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. Throughput is in GPix/s. Both versions report the recorded rate directly in this unit. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 38.83 → 38.82 (-0.0%) | 45.72 → 43.13 (-5.7%) | 0.90 → 1.06 | 0.309223 → 0.309359 (+0.0%) |
| JPEG 24 MP progressive | 145.81 → 147.69 (+1.3%) | 155.76 → 192.47 (+23.6%) | 3.53 → 0.32 | 0.164691 → 0.162504 (-1.3%) |
| JPEG 48 MP baseline | 94.89 → 95.59 (+0.7%) | 106.16 → 123.74 (+16.6%) | 1.30 → 4.77 | 0.505957 → 0.503406 (-0.5%) |
| PNG 4 MP RGB | 8.73 → 9.19 (+5.2%) | 9.14 → 10.73 (+17.4%) | 0.11 → 0.11 | 0.458189 → 0.435375 (-5.0%) |
| PNG 12 MP RGBA | 48.67 → 49.17 (+1.0%) | 54.44 → 52.44 (-3.7%) | 0.74 → 0.05 | 0.246639 → 0.244036 (-1.1%) |
| WebP 4 MP lossless | 1.91 → 1.85 (-3.2%) | 2.10 → 1.88 (-10.6%) | 0.05 → 0.03 | 2.091657 → 2.160003 (+3.3%) |
| WebP 12 MP lossy | 89.00 → 90.08 (+1.2%) | 95.90 → 92.18 (-3.9%) | 2.06 → 0.89 | 0.134905 → 0.133233 (-1.2%) |
| HEIC 12 MP 8-bit | 79.50 → 69.27 (-12.9%) | 81.83 → 71.04 (-13.2%) | 9.62 → 0.38 | 0.153191 → 0.173252 (+13.1%) |
| HEIC 48 MP 10-bit | 351.18 → 304.07 (-13.4%) | 366.76 → 312.26 (-14.9%) | 43.00 → 5.48 | 0.138763 → 0.157909 (+13.8%) |
| AVIF 4 MP 8-bit | 135.26 → 130.93 (-3.2%) | 148.81 → 133.32 (-10.4%) | 1.28 → 2.00 | 0.029574 → 0.030558 (+3.3%) |
| AVIF 12 MP 10-bit | 277.78 → 272.13 (-2.0%) | 311.12 → 287.74 (-7.5%) | 6.42 → 0.13 | 0.043222 → 0.044096 (+2.0%) |
| JPEG XL 12 MP lossy | 21.76 → 22.46 (+3.2%) | 22.29 → 23.56 (+5.7%) | 0.51 → 0.27 | 0.551677 → 0.534262 (-3.2%) |
| JPEG XL 24 MP lossless | 59.26 → 60.53 (+2.1%) | 63.46 → 63.72 (+0.4%) | 1.91 → 0.38 | 0.405408 → 0.396544 (-2.2%) |
| BMP 12 MP | 6.36 → 6.46 (+1.7%) | 6.70 → 7.17 (+7.0%) | 0.03 → 0.18 | 1.887985 → 1.858371 (-1.6%) |
| BMP 48 MP | 24.32 → 23.65 (-2.7%) | 25.38 → 24.45 (-3.7%) | 0.30 → 0.79 | 1.974138 → 2.031778 (+2.9%) |
| JPEG 256 px | 13.20 → 13.02 (-1.4%) | 13.36 → 13.20 (-1.2%) | 0.29 → 0.41 | 0.003727 → 0.003780 (+1.4%) |
| PNG 256 px | 39.45 → 39.62 (+0.4%) | 41.18 → 47.79 (+16.1%) | 0.08 → 0.17 | 0.001246 → 0.001241 (-0.4%) |
| WebP 256 px | 94.54 → 95.28 (+0.8%) | 101.64 → 97.36 (-4.2%) | 1.70 → 1.25 | 0.000520 → 0.000516 (-0.8%) |
| HEIC 256 px | 75.05 → 72.65 (-3.2%) | 91.58 → 74.84 (-18.3%) | 0.17 → 0.72 | 0.000655 → 0.000677 (+3.3%) |
| AVIF 256 px | 138.05 → 132.68 (-3.9%) | 146.58 → 141.32 (-3.6%) | 1.02 → 2.78 | 0.000475 → 0.000494 (+4.1%) |
| JPEG XL 256 px | 27.44 → 25.92 (-5.5%) | 29.97 → 28.89 (-3.6%) | 0.47 → 1.23 | 0.001792 → 0.001901 (+6.1%) |
| GIF 256 px | 1.00 → 0.98 (-2.4%) | 1.08 → 1.04 (-3.2%) | 0.01 → 0.02 | 0.049040 → 0.050279 (+2.5%) |
| Animated WebP 256 px | 5.58 → 4.81 (-13.8%) | 5.85 → 5.06 (-13.5%) | 0.54 → 0.13 | 0.006665 → 0.007667 (+15.0%) |
| APNG 256 px | 5.91 → 5.64 (-4.6%) | 6.10 → 5.84 (-4.2%) | 0.06 → 0.24 | 0.006238 → 0.006551 (+5.0%) |
| BMP 256 px | 7.03 → 6.28 (-10.6%) | 7.47 → 6.96 (-6.8%) | 0.58 → 0.24 | 0.007042 → 0.007839 (+11.3%) |
| GIF 800 x 600 | 1.85 → 1.95 (+5.4%) | 2.08 → 2.08 (-0.2%) | 0.10 → 0.03 | 3.123669 → 2.957339 (-5.3%) |
| Animated WebP 1080p | 8.23 → 8.05 (-2.1%) | 8.64 → 8.87 (+2.6%) | 0.25 → 0.31 | 3.026797 → 3.094251 (+2.2%) |
| APNG 1080p | 22.65 → 23.79 (+5.0%) | 23.13 → 33.64 (+45.5%) | 0.03 → 1.06 | 1.098661 → 1.048013 (-4.6%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 53.08 → 53.43 (+0.7%) | 53.41 → 54.19 (+1.5%) | 0.38 → 0.33 | 0.226088 → 0.224591 (-0.7%) |
| JPEG 24 MP progressive | 139.20 → 140.08 (+0.6%) | 139.94 → 140.96 (+0.7%) | 1.13 → 0.79 | 0.172420 → 0.171336 (-0.6%) |
| JPEG 48 MP baseline | 69.89 → 71.71 (+2.6%) | 71.18 → 72.76 (+2.2%) | 0.23 → 1.74 | 0.686818 → 0.669786 (-2.5%) |
| PNG 4 MP RGB | 8.50 → 8.68 (+2.1%) | 8.72 → 8.84 (+1.3%) | 0.04 → 0.15 | 0.470586 → 0.461071 (-2.0%) |
| PNG 12 MP RGBA | 50.58 → 50.07 (-1.0%) | 52.09 → 51.18 (-1.7%) | 0.20 → 0.57 | 0.237275 → 0.239691 (+1.0%) |
| WebP 4 MP lossless | 1.75 → 1.83 (+4.6%) | 1.78 → 1.89 (+6.6%) | 0.02 → 0.04 | 2.284130 → 2.184536 (-4.4%) |
| WebP 12 MP lossy | 76.39 → 76.05 (-0.4%) | 77.93 → 77.34 (-0.8%) | 0.86 → 0.03 | 0.157112 → 0.157792 (+0.4%) |
| HEIC 12 MP 8-bit | 78.48 → 77.71 (-1.0%) | 79.53 → 78.76 (-1.0%) | 0.36 → 0.61 | 0.152917 → 0.154437 (+1.0%) |
| HEIC 48 MP 10-bit | 322.04 → 318.76 (-1.0%) | 322.69 → 320.37 (-0.7%) | 2.95 → 1.31 | 0.149064 → 0.150588 (+1.0%) |
| AVIF 4 MP 8-bit | 130.53 → 130.22 (-0.2%) | 131.39 → 130.51 (-0.7%) | 0.07 → 0.41 | 0.030645 → 0.030717 (+0.2%) |
| AVIF 12 MP 10-bit | 257.07 → 257.05 (-0.0%) | 258.28 → 259.28 (+0.4%) | 0.90 → 1.28 | 0.046681 → 0.046684 (+0.0%) |
| JPEG XL 12 MP lossy | 18.25 → 18.30 (+0.3%) | 18.65 → 18.76 (+0.6%) | 0.05 → 0.02 | 0.657383 → 0.655717 (-0.3%) |
| JPEG XL 24 MP lossless | 28.54 → 27.49 (-3.7%) | 29.00 → 28.15 (-2.9%) | 0.29 → 0.38 | 0.841057 → 0.873241 (+3.8%) |
| BMP 12 MP | 4.92 → 4.88 (-1.0%) | 5.03 → 5.32 (+5.7%) | 0.09 → 0.03 | 2.438188 → 2.461226 (+0.9%) |
| BMP 48 MP | 20.19 → 19.97 (-1.1%) | 21.60 → 21.15 (-2.1%) | 0.14 → 0.40 | 2.377871 → 2.404242 (+1.1%) |
| JPEG 256 px | 16.33 → 16.40 (+0.4%) | 16.40 → 16.50 (+0.7%) | 0.16 → 0.14 | 0.003011 → 0.002998 (-0.4%) |
| PNG 256 px | 45.75 → 46.96 (+2.6%) | 45.95 → 48.11 (+4.7%) | 0.21 → 0.21 | 0.001074 → 0.001047 (-2.6%) |
| WebP 256 px | 78.71 → 78.66 (-0.1%) | 80.37 → 79.39 (-1.2%) | 0.35 → 0.22 | 0.000625 → 0.000625 (+0.1%) |
| HEIC 256 px | 85.62 → 84.33 (-1.5%) | 86.60 → 84.91 (-1.9%) | 0.08 → 0.60 | 0.000574 → 0.000583 (+1.5%) |
| AVIF 256 px | 135.69 → 139.24 (+2.6%) | 136.22 → 142.49 (+4.6%) | 0.13 → 0.00 | 0.000483 → 0.000471 (-2.6%) |
| JPEG XL 256 px | 21.08 → 25.37 (+20.4%) | 21.93 → 26.47 (+20.7%) | 0.26 → 3.35 | 0.002332 → 0.001971 (-15.4%) |
| GIF 256 px | 0.87 → 0.92 (+5.9%) | 0.93 → 1.11 (+19.3%) | 0.11 → 0.10 | 0.057413 → 0.054023 (-5.9%) |
| Animated WebP 256 px | 5.07 → 6.00 (+18.4%) | 5.30 → 6.86 (+29.4%) | 0.10 → 1.01 | 0.007274 → 0.006319 (-13.1%) |
| APNG 256 px | 6.23 → 6.49 (+4.2%) | 6.40 → 6.76 (+5.7%) | 0.03 → 0.26 | 0.005920 → 0.005688 (-3.9%) |
| BMP 256 px | 6.20 → 6.69 (+7.9%) | 6.43 → 7.72 (+20.1%) | 0.25 → 0.89 | 0.007939 → 0.007481 (-5.8%) |
| GIF 800 x 600 | 1.59 → 1.92 (+21.0%) | 1.94 → 2.21 (+14.1%) | 0.02 → 0.35 | 3.633069 → 3.103633 (-14.6%) |
| Animated WebP 1080p | 5.49 → 5.95 (+8.5%) | 5.72 → 6.24 (+9.1%) | 0.00 → 0.66 | 4.532957 → 4.231126 (-6.7%) |
| APNG 1080p | 29.09 → 30.31 (+4.2%) | 30.51 → 30.99 (+1.6%) | 0.18 → 1.41 | 0.855323 → 0.822793 (-3.8%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 41.97 → 29.67 (-29.3%) | 45.53 → 35.92 (-21.1%) | 12.68 → 1.83 | 0.313187 → 0.405954 (+29.6%) |
| JPEG 24 MP progressive | 135.05 → 122.92 (-9.0%) | 149.35 → 141.58 (-5.2%) | 15.95 → 1.98 | 0.180169 → 0.195294 (+8.4%) |
| JPEG 48 MP baseline | 60.93 → 56.45 (-7.4%) | 98.18 → 68.91 (-29.8%) | 10.36 → 4.06 | 0.807897 → 0.854751 (+5.8%) |
| PNG 4 MP RGB | 4.94 → 4.53 (-8.3%) | 5.25 → 4.98 (-5.1%) | 0.70 → 0.49 | 0.824012 → 0.892017 (+8.3%) |
| PNG 12 MP RGBA | 31.00 → 35.13 (+13.3%) | 32.46 → 37.37 (+15.1%) | 2.15 → 6.93 | 0.388836 → 0.354147 (-8.9%) |
| WebP 4 MP lossless | 1.51 → 1.37 (-9.4%) | 1.59 → 1.63 (+2.5%) | 0.35 → 0.35 | 2.785576 → 3.082141 (+10.6%) |
| WebP 12 MP lossy | 76.52 → 79.67 (+4.1%) | 85.72 → 89.45 (+4.4%) | 9.56 → 16.84 | 0.159315 → 0.156406 (-1.8%) |
| HEIC 12 MP 8-bit | 67.74 → 70.38 (+3.9%) | 75.62 → 76.61 (+1.3%) | 4.49 → 12.80 | 0.177938 → 0.175364 (-1.4%) |
| HEIC 48 MP 10-bit | 292.70 → 267.17 (-8.7%) | 303.75 → 301.64 (-0.7%) | 42.19 → 11.22 | 0.167274 → 0.179973 (+7.6%) |
| AVIF 4 MP 8-bit | 103.05 → 92.72 (-10.0%) | 117.45 → 95.18 (-19.0%) | 17.13 → 3.36 | 0.039766 → 0.043199 (+8.6%) |
| AVIF 12 MP 10-bit | 189.70 → 189.07 (-0.3%) | 200.27 → 196.60 (-1.8%) | 21.85 → 14.95 | 0.064029 → 0.063851 (-0.3%) |
| JPEG XL 12 MP lossy | 17.83 → 17.43 (-2.2%) | 20.70 → 19.22 (-7.1%) | 1.53 → 1.36 | 0.677791 → 0.692508 (+2.2%) |
| JPEG XL 24 MP lossless | 24.80 → 25.74 (+3.8%) | 25.77 → 28.11 (+9.1%) | 3.10 → 6.70 | 0.981587 → 0.988960 (+0.8%) |
| BMP 12 MP | 4.97 → 5.23 (+5.3%) | 5.52 → 5.77 (+4.5%) | 0.83 → 1.08 | 2.479591 → 2.393206 (-3.5%) |
| BMP 48 MP | 21.79 → 25.24 (+15.8%) | 31.09 → 31.91 (+2.7%) | 3.43 → 8.07 | 2.250599 → 2.071338 (-8.0%) |
| JPEG 256 px | 16.18 → 17.38 (+7.4%) | 16.79 → 19.65 (+17.0%) | 1.08 → 2.79 | 0.003051 → 0.002893 (-5.2%) |
| PNG 256 px | 28.08 → 31.48 (+12.1%) | 29.48 → 34.32 (+16.4%) | 1.09 → 3.47 | 0.001753 → 0.001580 (-9.9%) |
| WebP 256 px | 76.41 → 79.04 (+3.4%) | 78.07 → 80.58 (+3.2%) | 8.40 → 9.49 | 0.000650 → 0.000630 (-3.1%) |
| HEIC 256 px | 70.57 → 72.21 (+2.3%) | 79.44 → 81.23 (+2.2%) | 9.08 → 11.33 | 0.000707 → 0.000695 (-1.7%) |
| AVIF 256 px | 99.30 → 96.98 (-2.3%) | 107.31 → 101.76 (-5.2%) | 8.63 → 9.08 | 0.000665 → 0.000681 (+2.4%) |
| JPEG XL 256 px | 23.21 → 20.57 (-11.4%) | 25.42 → 23.37 (-8.1%) | 3.55 → 3.31 | 0.002171 → 0.002444 (+12.6%) |
| GIF 256 px | 0.94 → 0.68 (-27.4%) | 1.28 → 0.95 (-25.7%) | 0.32 → 0.32 | 0.058875 → 0.083950 (+42.6%) |
| Animated WebP 256 px | 3.28 → 2.65 (-19.1%) | 3.98 → 3.52 (-11.6%) | 0.84 → 0.53 | 0.012040 → 0.014455 (+20.1%) |
| APNG 256 px | 5.47 → 4.42 (-19.2%) | 7.33 → 5.16 (-29.6%) | 1.44 → 0.45 | 0.007174 → 0.008419 (+17.3%) |
| BMP 256 px | 4.07 → 3.30 (-18.8%) | 4.68 → 3.61 (-22.8%) | 0.93 → 0.78 | 0.012663 → 0.015557 (+22.9%) |
| GIF 800 x 600 | 1.94 → 1.68 (-13.3%) | 2.24 → 2.01 (-9.9%) | 0.46 → 0.52 | 3.143537 → 3.691446 (+17.4%) |
| Animated WebP 1080p | 8.94 → 6.65 (-25.6%) | 10.37 → 8.17 (-21.1%) | 1.05 → 1.13 | 2.825917 → 3.833942 (+35.7%) |
| APNG 1080p | 20.75 → 19.21 (-7.4%) | 26.43 → 21.29 (-19.4%) | 4.36 → 3.91 | 1.246475 → 1.340456 (+7.5%) |

### macOS 26 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 26.73 → 29.22 (+9.3%) | 28.11 → 32.08 (+14.2%) | 0.56 → 3.77 | 0.449166 → 0.416739 (-7.2%) |
| JPEG 24 MP progressive | 99.40 → 109.73 (+10.4%) | 109.63 → 123.79 (+12.9%) | 5.13 → 14.29 | 0.242099 → 0.222203 (-8.2%) |
| JPEG 48 MP baseline | 47.88 → 47.92 (+0.1%) | 55.56 → 49.43 (-11.0%) | 7.64 → 3.35 | 1.025188 → 1.006452 (-1.8%) |
| PNG 4 MP RGB | 3.60 → 3.91 (+8.5%) | 3.76 → 4.37 (+16.2%) | 0.23 → 0.56 | 1.115399 → 1.042721 (-6.5%) |
| PNG 12 MP RGBA | 29.58 → 28.95 (-2.1%) | 33.91 → 29.74 (-12.3%) | 2.30 → 1.27 | 0.407941 → 0.415284 (+1.8%) |
| WebP 4 MP lossless | 0.82 → 0.57 (-30.0%) | 1.12 → 0.65 (-42.2%) | 0.14 → 0.06 | 5.012368 → 7.072144 (+41.1%) |
| WebP 12 MP lossy | 69.99 → 64.36 (-8.0%) | 76.96 → 74.83 (-2.8%) | 7.79 → 1.78 | 0.173360 → 0.186591 (+7.6%) |
| HEIC 12 MP 8-bit | 50.70 → 51.52 (+1.6%) | 51.39 → 56.58 (+10.1%) | 2.50 → 2.46 | 0.237273 → 0.233475 (-1.6%) |
| HEIC 48 MP 10-bit | 208.16 → 216.42 (+4.0%) | 217.21 → 236.49 (+8.9%) | 17.88 → 22.33 | 0.232297 → 0.224138 (-3.5%) |
| AVIF 4 MP 8-bit | 89.64 → 92.38 (+3.1%) | 96.88 → 120.69 (+24.6%) | 4.63 → 7.32 | 0.044741 → 0.043572 (-2.6%) |
| AVIF 12 MP 10-bit | 161.85 → 165.36 (+2.2%) | 168.06 → 182.69 (+8.7%) | 4.81 → 10.05 | 0.074206 → 0.072824 (-1.9%) |
| JPEG XL 12 MP lossy | 13.53 → 13.23 (-2.2%) | 13.80 → 14.31 (+3.7%) | 0.44 → 0.27 | 0.887527 → 0.907216 (+2.2%) |
| JPEG XL 24 MP lossless | 16.49 → 16.40 (-0.5%) | 17.92 → 16.81 (-6.2%) | 0.38 → 0.27 | 1.455995 → 1.463500 (+0.5%) |
| BMP 12 MP | 2.49 → 2.72 (+9.4%) | 2.68 → 3.02 (+12.7%) | 0.10 → 0.37 | 4.830865 → 4.485564 (-7.1%) |
| BMP 48 MP | 9.75 → 9.80 (+0.5%) | 12.24 → 10.61 (-13.3%) | 0.32 → 0.49 | 4.925717 → 4.908087 (-0.4%) |
| JPEG 256 px | 16.11 → 16.55 (+2.7%) | 16.49 → 17.73 (+7.5%) | 0.86 → 1.26 | 0.003059 → 0.002987 (-2.4%) |
| PNG 256 px | 27.61 → 27.68 (+0.3%) | 27.85 → 31.80 (+14.2%) | 1.32 → 1.15 | 0.001784 → 0.001779 (-0.3%) |
| WebP 256 px | 69.59 → 66.89 (-3.9%) | 76.53 → 72.92 (-4.7%) | 10.38 → 3.35 | 0.000720 → 0.000737 (+2.3%) |
| HEIC 256 px | 51.92 → 56.37 (+8.6%) | 53.25 → 60.25 (+13.1%) | 0.40 → 4.18 | 0.000947 → 0.000877 (-7.4%) |
| AVIF 256 px | 94.07 → 101.08 (+7.5%) | 123.81 → 110.82 (-10.5%) | 4.29 → 11.40 | 0.000698 → 0.000657 (-5.9%) |
| JPEG XL 256 px | 15.46 → 16.06 (+3.9%) | 16.13 → 16.95 (+5.0%) | 0.88 → 1.42 | 0.003189 → 0.003082 (-3.4%) |
| GIF 256 px | 0.47 → 0.46 (-1.2%) | 0.49 → 0.60 (+22.4%) | 0.10 → 0.15 | 0.109173 → 0.114526 (+4.9%) |
| Animated WebP 256 px | 1.48 → 1.60 (+8.2%) | 1.59 → 1.98 (+24.8%) | 0.13 → 0.25 | 0.025132 → 0.023614 (-6.0%) |
| APNG 256 px | 3.96 → 3.90 (-1.4%) | 4.09 → 4.58 (+12.0%) | 0.39 → 0.31 | 0.009407 → 0.009505 (+1.0%) |
| BMP 256 px | 2.86 → 2.90 (+1.6%) | 3.06 → 3.36 (+9.8%) | 0.12 → 0.20 | 0.017230 → 0.017008 (-1.3%) |
| GIF 800 x 600 | 1.15 → 1.15 (-0.4%) | 1.25 → 1.40 (+12.2%) | 0.13 → 0.18 | 5.060290 → 5.128427 (+1.3%) |
| Animated WebP 1080p | 5.72 → 4.88 (-14.8%) | 5.79 → 5.11 (-11.6%) | 0.45 → 0.44 | 4.372753 → 5.141147 (+17.6%) |
| APNG 1080p | 15.68 → 16.18 (+3.2%) | 16.59 → 17.01 (+2.6%) | 0.97 → 1.31 | 1.592330 → 1.547409 (-2.8%) |

## Navigation in large folders

The [folder test](../tools/stage53_folder.cpp) populates a separate temporary folder for each run with 10,000 supported file names in eight formats, 1,000 unsupported files and 100 directories named like images. The files are empty. The test measures the native selectors without file decoding. It checks both neighbours, wraparound in both directions and list updates after insertion and rename. Windows may reuse its directory index while the change watch remains valid. The Mac reader scans the folder and keeps the two nearest entries.

The [Windows job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52360682410) and both Apple jobs run the two versions twice each in balanced order. In milliseconds, the first column is the mean first lookup, followed by the median and nearest-rank p95 of the 80 following lookups per version. The last column averages the first lookup after each change. Neither selector changed in this release. These first lookups are too variable to establish a change in performance.

| Host | First | Following | Following p95 | After change |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 4.8815 → 4.4680 | 0.0008 → 0.0008 | 0.0009 → 0.0009 | 4.0684 → 3.9611 |
| Windows ARM64 | 3.6262 → 3.7746 | 0.0007 → 0.0006 | 0.0011 → 0.0008 | 3.0842 → 3.0383 |
| macOS 15 arm64 | 15.4938 → 15.3956 | 14.0022 → 13.8864 | 15.2022 → 15.0811 | 15.0029 → 15.1560 |
| macOS 26 arm64 | 15.9546 → 15.8131 | 14.1623 → 13.7610 | 15.8203 → 15.1866 | 15.1744 → 14.7550 |

## Large raster and animation checks

The [large raster test](../tests/large_raster_tests.cpp) streams generated 24-bit BMP input. The table shows a single 256 px thumbnail request per size and version in ms. Maximum read size did not increase and stayed at or below 510,000 bytes. The same suite verifies full-size crops, an overview and viewport access. These single timings indicate scale and can vary substantially.

| Host | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 33.28 → 35.40 | 42.52 → 42.55 | 69.11 → 69.22 | 144.40 → 138.37 |
| Windows ARM64 | 51.97 → 54.06 | 61.58 → 61.55 | 90.98 → 91.44 | 181.82 → 183.13 |
| macOS 15 arm64 | 33.55 → 34.60 | 41.78 → 56.04 | 75.74 → 74.46 | 146.35 → 146.96 |
| macOS 26 arm64 | 39.52 → 33.60 | 46.47 → 41.95 | 77.26 → 66.29 | 154.71 → 133.87 |

The [frame test](../tests/stage28_render.cpp) times in-memory rendering. Each value in ms is the average of the two per-run medians. Pixel fingerprints matched in every rendering, focus and colour probe. This measures rendering cost separately from playback pacing.

| Host | GIF | APNG | WebP | SVG motion | Lottie motion |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.186 → 0.213 | 0.123 → 0.111 | 0.301 → 0.270 | 0.642 → 0.677 | 0.189 → 0.189 |
| Windows ARM64 | 0.283 → 0.280 | 0.117 → 0.114 | 0.382 → 0.386 | 0.678 → 0.682 | 0.048 → 0.046 |
| macOS 15 arm64 | 0.315 → 0.337 | 0.086 → 0.076 | 0.313 → 0.275 | 0.533 → 0.560 | 0.074 → 0.088 |
| macOS 26 arm64 | 0.338 → 0.323 | 0.092 → 0.075 | 0.290 → 0.258 | 0.503 → 0.524 | 0.068 → 0.076 |

In the [Apple surface test](../tests/stage34_apple.cpp), the animation player advances through 12 GIF frames. The test retains the first 12 surfaces across 16 further loops, releases the player and verifies all retained pixels. Values are the median of four per-run medians and of four per-run maxima, in ms per loop.

| Host | Median | Maximum |
| --- | ---: | ---: |
| macOS 15 arm64 | 0.006 → 0.005 | 2.778 → 2.576 |
| macOS 26 arm64 | 0.006 → 0.006 | 1.483 → 1.519 |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.5.2 → 1.5.3 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 51.55 → 48.66 | 49.82 → 51.42 | 58.41 → 54.10 |
| Windows ARM64 | 50.96 → 51.14 | 42.89 → 41.22 | 44.61 → 46.45 |
| macOS 15 arm64 | 595.04 → 307.88 | 143.72 → 127.09 | 164.72 → 139.77 |
| macOS 26 arm64 | 582.01 → 270.42 | 283.38 → 244.57 | 476.68 → 289.65 |

The native 1.5.3 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.84 | 7.89 | 7.89 | 592.367 |
| Windows ARM64 | 9.39 | 9.43 | 9.43 | 490.835 |
| macOS 15 arm64 | 8.25 | 8.25 | 10.08 | 290.474 |
| macOS 26 arm64 | 6.33 | 6.33 | 6.33 | 317.223 |

## Binary sizes

KiB, 1.5.2 → 1.5.3. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism. The size comparison uses the 1.5.2 package from macOS 15 and the 1.5.3 package from macOS 15. Each startup comparison uses the same host and toolchain for both versions.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6932.0 → 6946.0 | 4819.0 → 4822.5 | 13229.5 → 13247.0 | 461.5 → 461.5 |
| Windows ARM64 | 6616.5 → 6630.5 | 4488.5 → 4492.0 | 12570.0 → 12587.5 | 461.0 → 461.0 |
| macOS 15 arm64 | 5948.3 → 5973.2 | 5278.7 → 5302.3 | 5752.0 → 5768.7 | — |

## Qualification records

The [development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage58-1.5.3) carries the tests and provenance. The tested release sources are [149981434e7e](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/149981434e7e152961424acc0b8ad44d1cc0c5a6ea3599a972bd3da033aa0d85). The 1.5.3 macOS installer comes from the minimum supported OS, macOS 15. Bundle contents matched the tested app and Quick Look extension. Both Apple jobs record frame indices and timestamps directly after the front image assignment and compute CRCs after playback. The paired baseline uses [cf393cc532fe](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/cf393cc532fe198bb7676470c1e0f95232916a99f9f076e158f357a70298c4dd) (1.5.2). The [shipping tree](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.5.3) is a separate production export. It excludes the corpora, test tools and workflows.

[Windows and portable regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52360682510) · [Standalone Windows kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52360682497) · [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52360682658) · [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52360682520) · [Windows folder navigation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52360682410) · [Public corpus replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52349619445)

### How to repeat the checks

1. In the development tree use the [build instructions](RELEASE_1.5.3_README.md#build-the-self-contained-source) with testing enabled. See [the qualification jobs](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/149981434e7e152961424acc0b8ad44d1cc0c5a6ea3599a972bd3da033aa0d85/.github/workflows) for the exact toolchain, baseline commits, commands and run order. Run the complete registered suite in a Release build with `ctest --test-dir build -C Release --output-on-failure --no-tests=error`. For single-configuration builds choose Release during configuration.
2. For the [raster tests](../tests/stage58_tests.cpp), run the native_stage58_rasters CTest target. For [viewport checks](../tools/stage57_zoom.cpp), link the probe against the same native libraries as stage57_pixels and send one file at a time to standard input. The [reference test](../tests/stage57_tests.cpp) checks reference projection, block dimensions, sample boundaries, incomplete streams and concurrent rows. The registered [long timeline test](../tests/stage56_tests.cpp) covers streamed tails, late failure, vector holds and looping. The [row test](../tests/stage55_tests.cpp) checks exact row restoration, palette handling and playback against scalar decoding. For the external motion sets fetch each HTTPS item as bytes, check the declared length and SHA-256 and pipe the bytes separately to [stage48_playback](../tools/stage48_playback.cpp) and [stage42_replay](../tools/stage42_replay.cpp) with `--motion` on the latter. Compare frame count, plays, wrap, sizes and image hashes. Timing fields depend on the host. The test entry points link against the project codec and thumbnail libraries. The release does not download a test corpus.
3. For the Apple timing runs, use the unmodified application builds for package and performance checks first. The clock and paint tests then replace only the entry point in two disposable copies. Never ship the instrumented app. Verify installer payloads, architectures and versions and compare the production export against the tag.

Windows installers are unsigned. The macOS application and Quick Look extension are ad hoc signed. The installer is unsigned and has no Apple notarisation. System policy can restrict installation or extension activation. Hosted checks do not cover physical Snapdragon hardware, panel latency, cold boot, manual Explorer or Finder interaction or an in-place macOS upgrade. Finder routing for specialised formats depends on its content-type classification. Known codec and document limitations are listed in the [product overview](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/1.5.3/README.md#supported-files) and [Stage 57 report](STAGE_57.md).

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.5.3) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52368970911)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.5.2 and skipped the update from 1.5.3.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.5.3-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.3/ClassicPhotoViewer-1.5.3-Windows-ARM64-source.zip) | 1823649 | `71de589eea63a11647c98d1bc048365d6f8896bf150633ea8af4ba1acd09c1e4` |
| [ClassicPhotoViewer-1.5.3-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.3/ClassicPhotoViewer-1.5.3-Windows-x64-AMD64-source.zip) | 1824619 | `d776624ad364d157ddcf001b6b9d45689d0ff7f2cd09688bfb7c87d065e6eb35` |
| [ClassicPhotoViewer-1.5.3-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.3/ClassicPhotoViewer-1.5.3-macOS-Apple-silicon-arm64-source.zip) | 1673522 | `65d2df3f239409c3c0843633105f9bb68ae6423e2573cad66e290f49df1a5b5f` |
| [ClassicPhotoViewer-1.5.3-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.3/ClassicPhotoViewer-1.5.3-macOS-Apple-silicon-arm64.pkg) | 5907140 | `1966b46328be264d69a0e7dc99b2d06ddaac859182e1135c55980e5e015f4b6c` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.3/ClassicPhotoViewerSetup-arm64.exe) | 12889600 | `70c92ab9eb9fb3d240450a6efdbd068b50589df8ab033fdfc09d596dd4dce7a1` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.3/ClassicPhotoViewerSetup.exe) | 13564928 | `164a11702792b70146f8c0f8b1560c173e485adc8714f5b11f1406f2af1e38c9` |
