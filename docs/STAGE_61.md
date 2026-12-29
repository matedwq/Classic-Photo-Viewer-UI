# Stage 61 · Classic Photo Viewer UI 1.5.6

[Download 1.5.6](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.5.6) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage61-1.5.6) · [Roadmap](ROADMAP_AFTER_1.5.0.md)

This stage covers Windows x64 (AMD64), Windows ARM64 and macOS 15 or later on Apple silicon (arm64). The viewer, decoders, thumbnail providers and new format reader use original native C++23. The [registry](../src/format_registry.hpp) now lists 250 extensions. The two built-in benchmark suites, default selection and scoring remain unchanged.

On macOS 26 the full APNG decoder and player took 22.3% less time on the generated 12-frame case. The viewer path took 1.7% more in the 34-trial check and 4.5% less in the separate 36-trial check. On macOS 26.7.3, preparing and stepping through 48 public APNGs took 5.6% less time across the set. The median time for a separate generated APNG workload including twelve Mac display surfaces fell by 3.0%. The p95 for that workload rose by 19.6%. In a longer deadline test APNG missed the 5 ms threshold 13 times in 384 transitions, up from eight. The total across all three animation formats fell from 110 to 61 out of 1,152. Faster decoding did not eliminate scheduling delays.

For a full-size textured RGB gain map, median end-to-end time fell by 27.5% on Windows AMD64, 26.2% on Windows ARM64, 40.1% on macOS 15 and 23.4% on macOS 26. A smaller colour map gave mixed results. SVGA is the new file type. All 111 samples opened with visible thumbnails on all four hosts. Rive remains unregistered.

The six native builds passed 1,258 tests. The public file replay verified 2,647 entries. Its 89 unavailable RAW originals are tracked separately below.

## APNG in the viewer

The PNG decoder can now use a byte comparison already made by the [DEFLATE reader](../src/deflate.cpp). Matching scanlines are reusable only for independent None and Sub rows on eligible 8-bit RGBA frame paths. The comparison includes the filter byte. Rows that use the preceding row as a predictor still execute that predictor. The signal is synchronous. Interlaced, high-depth, recovery and thumbnail paths retain their own handling.

Wide frames amortize the cost of moving the 32 KiB history window across more rows. On ARM64 independent 64-byte copies require a match distance of at least 64. Shorter distances retain their required load and store order. On Apple silicon the [APNG scheduler](../src/apng.cpp) uses the existing CPU and memory policy up to six lanes, with a ceiling of 16 queued jobs. This leaves frame dimensions, alpha, disposal and delays intact.

### Viewer preparation and playback

The [paired run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475017809) uses the [same C++ probe](../tools/stage55_motion.cpp) in both trees. A denotes 1.5.5 and B denotes 1.5.6. Each host ran A B B A, 17 trials per process. The figures are medians of 34 totals per build and format, from preparation through the 12-frame sequence. Frame checks run outside the timer. Every fingerprint agreed across versions on the same host. Negative changes mean less time. File I/O, waiting for display deadlines and physical scanout are outside this test.

| System | GIF, ms | WebP, ms | APNG, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 1.710 → 1.655 (-3.2%) | 12.175 → 12.572 (+3.3%) | 26.510 → 25.301 (-4.6%) |
| Windows ARM64 | 1.724 → 1.740 (+0.9%) | 8.967 → 8.821 (-1.6%) | 35.311 → 26.782 (-24.2%) |
| macOS 15 arm64 | 1.165 → 1.145 (-1.7%) | 7.495 → 7.339 (-2.1%) | 20.049 → 18.574 (-7.4%) |
| macOS 26 arm64 | 1.289 → 1.089 (-15.5%) | 7.124 → 7.449 (+4.6%) | 25.599 → 26.030 (+1.7%) |

### Eager decode and playback

This path materializes the regular animation before running the player. It uses the same sequence and comparison method. The [per-host results](stage61-motion.json) store the median total, the median preparation time and the median stepping time in that order. The latter two can sum to a different value.

| System | GIF, ms | WebP, ms | APNG, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 1.853 → 1.681 (-9.3%) | 9.371 → 9.052 (-3.4%) | 24.305 → 22.436 (-7.7%) |
| Windows ARM64 | 1.748 → 1.818 (+4.0%) | 5.557 → 5.533 (-0.4%) | 33.291 → 24.937 (-25.1%) |
| macOS 15 arm64 | 1.056 → 1.089 (+3.1%) | 6.640 → 8.339 (+25.6%) | 19.854 → 19.436 (-2.1%) |
| macOS 26 arm64 | 1.046 → 1.236 (+18.2%) | 5.967 → 4.908 (-17.7%) | 28.768 → 22.348 (-22.3%) |

### Public APNG files on macOS 26.7.3

The [real-file check](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52478922522) used [48 files](stage61-apng.json) from the 532 public APNGs. The [selection script](../tools/stage61_real_apng.py) took the middle of each equal-count interval after sorting by compressed size. All are 256 × 256 Microsoft Fluent emoji. They cover 3,202 frames per pass. The [viewer probe](../tools/stage61_apng.cpp) compared dimensions, decoded bytes and presentation intervals for each sequence. The fingerprints matched on every pass. Each build ran three trials per input in each direction, with the processes ordered A B B A and the last two reversing file order. Reading, hashing, display and waiting for deadlines are outside the timer. The second column sums the 48 per-file medians. The third shows the median relative change per file. Lower times are better.

| Measurement | Sum of medians, ms | Median change | Faster files |
| --- | ---: | ---: | ---: |
| Preparation | 2407.89 → 2278.03 (-5.4%) | -3.7% | 31/48 |
| Stepping through one loop | 40.63 → 38.45 (-5.4%) | -5.9% | 32/48 |
| Combined | 2453.60 → 2317.39 (-5.6%) | -3.9% | 31/48 |

These short animations exercise small rectangles and transparency. The sample offers limited evidence about large, highly repetitive backgrounds. The generated APNG above exercises a different workload.

## HDR gain maps

The [gain-map renderer](../src/professional.cpp) skips the identity matrix for full-size JPEG maps in the base sRGB space. It distinguishes monochrome and RGB maps, retains the full transfer and exposure calculations and reuses a computed pixel only when the source and map bytes both match the preceding pair. For a smaller monochrome map with four equal interpolation samples, the renderer can use the exact factor for that code. Other samples still use bilinear interpolation. Alternate primaries, embedded profiles, phone gain maps and the scalar reference preserve their respective transforms.

The [colour comparison](../tests/stage40_timing.cpp) includes a uniform 1,024 × 1,024 gain-map case. Equal runs benefit disproportionately from pixel reuse. The table gives the mean of two nine-trial medians per version on each host, in A B B A order. Output digests agreed.

| System | Gain map, ms | ICC PNG, ms |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 24.577 → 11.305 (-54.0%) | 34.865 → 34.255 (-1.7%) |
| Windows ARM64 | 16.660 → 7.350 (-55.9%) | 31.609 → 31.806 (+0.6%) |
| macOS 15 arm64 | 18.879 → 8.384 (-55.6%) | 28.550 → 22.300 (-21.9%) |
| macOS 26 arm64 | 10.609 → 5.931 (-44.1%) | 20.113 → 19.315 (-4.0%) |

The [second comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52476766953) uses an in-memory [textured 1,280 × 960 base and a separate colour gain JPEG](../tools/stage61_gain.cpp). The map dimensions are 1,280 × 960 or 320 × 240. Each trial includes both JPEG decodes, gain reconstruction and creation of the display and floating-point buffers. Each process warms up once before nine trials, with 18 timed trials per release in A B B A order. Display bytes and linear floats matched the scalar result exactly, and the run checked fingerprints across versions. The smaller RGB case still needs interpolation. The same-size optimization does not apply to it. On macOS 26 the four process medians on that case were 78.33, 66.97, 87.39 and 67.70 ms in order. At this scale both faster and slower runs were observed. On Windows the smaller map took 1.1–1.5% longer.

| System | RGB map 1∶1, ms | RGB map 1∶4, ms | SVGA 192 px median / p95, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 45.752 → 33.165 (-27.5%) | 93.998 → 95.366 (+1.5%) | 5.30 / 104.85 |
| Windows ARM64 | 29.534 → 21.782 (-26.2%) | 54.239 → 54.830 (+1.1%) | 4.76 / 56.80 |
| macOS 15 arm64 | 25.132 → 15.048 (-40.1%) | 63.735 → 55.931 (-12.2%) | 3.38 / 31.99 |
| macOS 26 arm64 | 27.137 → 20.780 (-23.4%) | 73.893 → 77.458 (+4.8%) | 3.67 / 36.61 |

The [measurements](stage61-textured.json) include SVGA thumbnail timings in the order of the [sample list](stage61-svga-all.jsonl). Thumbnail times cover one native 192 px request per movie after loading its bytes. The timings exclude transfer, file reading and shell startup.

The [HDR replay](../tools/stage61_reference.cpp) checked all 63 earlier JPEG XT inputs and three gain-map JPEGs, including both Apple examples. Every input returned an image and a thumbnail. Five JPEG XT cases and the three gain-map cases produced enhanced output. The other 58 JPEG XT files retained base display only. For the eight enhanced files, the [record](stage61-hdr.json) includes full-rendition linear hashes. The probe checked the full alternate rendition and headroom factors of 1, 1.25, 2, 4 and 8. Linear values were finite. All 48 comparisons agreed bit for bit with scalar rendering in both output buffers. The tests check numeric output and simulated headroom. Physical HDR and EDR panels, calibration and scanout remain unverified.

## Animation and vector formats

* **SVGA.** The [native reader](../src/svga.inc) handles bounded zlib and protobuf movies and supported ZIP movies with movie.spec or movie.binary. It supports embedded images, shape paths, transforms, clipping, retained shapes, alpha mattes and frame timing. It can skip rendering a held frame again. A thumbnail can search for a visible frame when the animation begins transparent. Audio, scripts, callbacks and external assets remain disabled. The Windows installer appends the registration and preserves existing format indices on upgrade.
* **SVG and SVGZ.** Local declarative CSS keyframes can animate opacity, stroke properties and rotation, including alternating direction. SMIL supports compatible path and point lists, with discrete arc flags. The filter compositor adds overlay, hard light, soft light, difference, exclusion, colour dodge and colour burn. Local masks and filters still have limits, including complex CSS, geometry with differing commands and unsupported filter graphs.
* **Lottie, dotLottie and TGS.** Layer tint and fill effects use the native colour compositor. The renderer maps luminance between selected colours and applies the effect amount. Expressions, scripts and the full After Effects feature set remain outside the renderer.
* **FLIF, MNG, JNG and BPG.** FLIF can retain duplicate surfaces while respecting each delay. MNG honours supported object bounds and clipping. Dual-rendition JNG uses the complete 8-bit companion and checks the second stream boundaries. It does not decode the 12-bit companion. BPG reuses temporary packet storage between access units. General MNG delta and object operations, some predicted BPG streams and other uncommon sequence variants remain limited.
* **Rive evaluation.** The [public documentation](https://rive.app/docs/) and [runtime repository](https://github.com/rive-app/rive-runtime) describe the runtime, generated types, artboards and state machines. I could not establish a complete, independently verifiable rendering specification for that combination. No Rive SDK was imported. The viewer leaves .riv unregistered.

The [new tests](../tests/stage61_tests.cpp) include frame timing, repeat seeks, geometry, opacity, blending, tint, alpha, JNG boundaries, invalid SVGA fields, row comparison limits and scaled and full-size gain maps.

The [111 distinct SVGA samples](stage61-svga-all.jsonl) include the [35 initial examples](stage61-svga.jsonl). The [test driver](../tools/stage61_samples.py) verifies length and SHA-256 before the [native probe](../tools/stage61_replay.cpp) requests a nonempty thumbnail with visible alpha, then renders the first, middle, last and first frames and checks geometry and positive delays. This tests opening, seeking and thumbnail availability. It cannot establish pixel accuracy against an independent SVGA renderer or coverage of every frame.

All 111 opened and returned visible thumbnails on each Windows and Mac host. Every movie's combined fingerprint for the four sampled frames matched across all four hosts. Median thumbnail times were 5.30 ms on AMD64, 4.76 ms on Windows ARM64, 3.38 ms on macOS 15 and 3.67 ms on macOS 26. Some requests took substantially longer. The slowest 5% started around 105 ms on AMD64.

## Regression coverage

### Native tests

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 213 | 0 |
| Windows ARM64 | 213 | 0 |
| macOS 15 arm64 | 209 | 0 |
| Linux x64 | 207 | 0 |
| Linux ARM64 | 207 | 0 |
| macOS 26 arm64 | 209 | 0 |
| **Total** | **1258** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

The [Windows and Linux jobs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475968092), [macOS 15 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475967953) and [macOS 26 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475967987) use the release source. The [Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475967996) and each Mac job build from separate platform exports. The Mac jobs also check the app and Quick Look extension. The Windows checks inspect both installer architectures and the version and contents of each embedded component. The first Windows check caught a registration ordering problem. The corrected jobs above verify the fix.

The qualification builds use [5f18459](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/5f184592d752c78fe7ca2a66f348c96d735f4ebc2ea1e95ee156e7843deae22f). The dedicated motion comparison, extended presentation check and first extra CPV-2 comparison use [cfd5175](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/cfd5175d71b178fb86b84699c7e3ed150afbd180684c3fbf2d2a577d369a916f). The only later changes in production files were the Windows installer migration and moving the SVGA row to the end of the format registry. Later test probes and documentation updates leave the production sources unchanged.

### Public and retained inputs

These groups overlap. A match includes a known rejection or a documented fallback where applicable. Counts from different sets must not be added as distinct-file coverage.

* The [public corpus workflow](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475017736) reports a failure because 328 downloads needed follow-up. Of the [2,736 distinct entries](../tests/compatibility_corpus.jsonl), 2,408 passed directly. The RAW server was unavailable for 257 entries, 57 transfers failed and 14 responses had different lengths. Rechecks using original bytes verified by length and SHA-256 matched 239 more outcomes. **2,647 of 2,736** entries were verified. The [ledger](stage61-public-rechecks.csv) lists each follow-up and the remaining **89 unavailable originals** from raw.pixls.us. These are 57 DNG, 16 CR3, four NEF, three ORF, three RW2, two ARW, two RAF, one CR2 and one PEF. They are excluded from the pass count.

* The [vector and animation check](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475017775) reproduced all 1,443 [expected outcomes](stage51-vectors.jsonl). These comprise 1,000 SVG, 100 SVGZ, 46 SVG with SMIL, 113 Lottie, 55 dotLottie, 100 TGS, 12 JNG, nine MNG, five BPG and three FLIF files. The smaller groups and SVGA remain below the roadmap target of 500 real animations per family.
* The [2,653 raster files](stage58-holdout.jsonl) reproduced the [earlier outcomes](stage58-outcomes.tsv), including 16 partial displays and 76 known rejections. The artwork and layered suites matched on [256](stage52-artwork.jsonl) and [558](stage52-layers.jsonl) inputs.
* The [playback comparison](../tools/stage48_playback.cpp) checked 112,439 frames across 681 GIF, 651 animated WebP and 532 APNG inputs from the [first](stage48-motion.jsonl), [additional](stage48-additional.jsonl) and [later](stage55-motion.jsonl) manifests. It compared pixels, frame timing, order and the loop boundary against serial playback. The 1,864 files also went through the thumbnail replay.
* The [79 AVIF and 27 JPEG XL files](stage47-public.jsonl) matched 1.5.5 at six sizes. A further 187 HEIC and 100 JPEG XL comparisons retained six and nine full-image rejections respectively. The latter set also passed a scalar check. The sequence tests covered nine AVIF, eight animated JPEG XL and two progressive stills. At 4×, 8× and 16×, 131 [zoom checks](../tools/stage57_zoom.cpp) matched adjacent tiles with a single request. Two known AVIF grid rejections remained.
* All [106 ND2 comparisons](stage54-nd2.jsonl) and 1,193 scientific, medical and texture outcomes matched, including 1,013 displayed images and 1,012 first-size thumbnails. The [document replay](stage53-documents.jsonl) reproduced 2,599 displays and 556 expected rejections on 3,155 files including 2,047 PDFs.

## Interpreting the other timings

Measurements compare the two versions on the same host in each job. Scores and rates improve as they rise. Times and memory improve as they fall. A change of a few percent on a hosted runner can reverse on a repeat run. Frame decoding, the time to prepare display surfaces and lateness against playback deadlines measure different things.

On Windows the Overall score changed by +1.5% on AMD64 and +1.9% on ARM64. On macOS 15 the eight paired runs gave +0.97% Overall, −5.12% for thumbnails and −3.73% for animation. On macOS 26 the average across eight pairs rose by 1.10% for Overall and 4.39% for animation, while the thumbnail score declined by 1.09%. Variability between the paired runs was larger than several changes.

The 15-file test on Mac took 5.54% more time for a first open on macOS 15 and 10.42% more on macOS 26. The corresponding measurements to first AppKit display for a file supplied at launch fell by 8.24% and 15.28%. The two probes start at different points and use different processes. The repeated thumbnail test across all sizes took 3.37% longer on macOS 15 and 2.63% less on macOS 26.

### CPV-2 Standard

The reference is 1.5.5. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.5.6. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V74 80-Core Processor | 23258.95 → 23587.91 (+1.4%) | 27990.19 → 28232.28 (+0.9%) | 144878.26 → 148845.05 (+2.7%) | 28448.96 → 28873.50 (+1.5%) | 538.19 → 538.42 (+0.0%) |
| Windows ARM64 | Cobalt 200 | 32816.98 → 33029.04 (+0.6%) | 36266.93 → 36285.40 (+0.1%) | 198819.50 → 227520.57 (+14.4%) | 39687.53 → 40437.81 (+1.9%) | 546.84 → 546.17 (-0.1%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 33894.60 → 34952.23 (+3.1%) | 42219.85 → 39984.56 (-5.3%) | 181904.15 → 180150.86 (-1.0%) | 40886.07 → 41708.35 (+2.0%) | 802.39 → 801.49 (-0.1%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 53920.00 → 53358.77 (-1.0%) | 58638.07 → 59213.09 (+1.0%) | 314783.50 → 322082.50 (+2.3%) | 64841.99 → 64526.69 (-0.5%) | 898.19 → 902.12 (+0.4%) |

### Variation in CPV-2 animation scores

These are the individual scores from the primary jobs, rounded to the nearest point. The first group ran in the order 1.5.5, 1.5.6, 1.5.6, 1.5.5. Mac hosts also ran a second group with the order reversed. Each column lists a version’s runs in chronological order. Neither the fastest nor the slowest run was discarded.

| Host | 1.5.5 | 1.5.6 |
| --- | ---: | ---: |
| Windows AMD64 | 145,149, 144,608 | 149,336, 148,354 |
| Windows ARM64 | 193,961, 203,678 | 228,935, 226,106 |
| macOS 15 | 155,535, 173,714, 238,757, 159,611 | 132,806, 152,113, 224,832, 210,852 |
| macOS 26 | 307,308, 320,218, 293,439, 338,168 | 323,089, 332,541, 348,211, 284,489 |

### Preliminary CPV-2 comparison on macOS 15

The [earlier four-pair run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475017761) used the same codecs before the Windows association fix and the move of SVGA to the end of the registry. Its results are separate from the shipping build.

| Photo | Thumbnails | Animation | Overall |
| ---: | ---: | ---: | ---: |
| 33,092 → 32,670 (-1.28%) | 39,778 → 38,032 (-4.39%) | 168,673 → 157,868 (-6.41%) | 39,657 → 38,776 (-2.22%) |

### Extra CPV-2 comparison on macOS 15

A [second job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475386315) ran the same tests with four more pairs on a separate macOS 15 host. Each set used the order A B B A B A A B, with A denoting 1.5.5. The last row gives the arithmetic means of all eight scores per version. These measurements are from virtual machines. The timing of physical displays is outside this test.

| Set | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| First job | 33,895 → 34,952 (+3.12%) | 42,220 → 39,985 (-5.29%) | 181,904 → 180,151 (-0.96%) | 40,886 → 41,708 (+2.01%) |
| Second job | 29,465 → 29,857 (+1.33%) | 36,778 → 34,966 (-4.93%) | 158,994 → 148,031 (-6.90%) | 35,636 → 35,554 (-0.23%) |
| All pairs | 31,680 → 32,404 (+2.29%) | 39,499 → 37,475 (-5.12%) | 170,449 → 164,091 (-3.73%) | 38,261 → 38,631 (+0.97%) |

### Extra CPV-2 comparison on macOS 26

A [second job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475017721) ran the same tests with four more pairs on a separate macOS 26 host. Each set used the order A B B A B A A B, with A denoting 1.5.5. The last row gives the arithmetic means of all eight scores per version. These measurements are from virtual machines. The timing of physical displays is outside this test.

| Set | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| First job | 53,920 → 53,359 (-1.04%) | 58,638 → 59,213 (+0.98%) | 314,784 → 322,083 (+2.32%) | 64,842 → 64,527 (-0.49%) |
| Second job | 38,768 → 40,147 (+3.56%) | 44,350 → 42,649 (-3.84%) | 217,155 → 233,219 (+7.40%) | 46,554 → 48,089 (+3.30%) |
| All pairs | 46,344 → 46,753 (+0.88%) | 51,494 → 50,931 (-1.09%) | 265,969 → 277,651 (+4.39%) | 55,698 → 56,308 (+1.10%) |

## Animation presentation on Apple silicon

The [AppKit check](../tools/stage55_clock.cpp) records each assignment of the front image in an instrumented build. The probe reads the index carried by the published surface since the worker can already be ahead of it. Pixel readback and checksums run after timing. It holds playback paused, then records when the front image changes relative to its scheduled deadline over two full loops. Both versions run twice each in A B B A order on each OS. Each row covers 48 transitions per version. The checks reject early transitions, missing frames, a changed frame while paused or mismatched frame CRCs across builds or loops. These are application publication times on hosted Macs. Physical panel scanout, refresh cadence and power use are outside this measurement. Lower is better.

| Host | Animation | Median lateness ms | p95 ms | Over 5 ms |
| --- | --- | ---: | ---: | ---: |
| macOS 15 | GIF | 0.489 → 0.429 (-12.3%) | 1.197 → 1.475 (+23.2%) | 0 → 1 |
| macOS 15 | WebP | 0.454 → 0.600 (+32.2%) | 1.425 → 1.159 (-18.7%) | 0 → 0 |
| macOS 15 | APNG | 0.576 → 0.521 (-9.5%) | 1.876 → 1.928 (+2.8%) | 0 → 0 |
| macOS 15 | **Combined** | 0.497 → 0.507 (+2.0%) | 1.568 → 1.550 (-1.2%) | 0 → 1 |
| macOS 26 | GIF | 0.639 → 0.536 (-16.1%) | 2.208 → 23.745 (+975.4%) | 2 → 4 |
| macOS 26 | WebP | 0.726 → 0.500 (-31.2%) | 2.120 → 1.505 (-29.0%) | 0 → 0 |
| macOS 26 | APNG | 0.203 → 0.208 (+2.6%) | 1.476 → 1.025 (-30.5%) | 0 → 0 |
| macOS 26 | **Combined** | 0.461 → 0.349 (-24.3%) | 2.087 → 1.570 (-24.8%) | 2 → 4 |

### Preparation and memory

The [split measurement](../tools/stage55_motion.cpp) uses the same three 12-frame CPV-2 sequences in native C++. Each version runs in four processes with nine measurements per sequence per process. The table compares the 1.5.5 and 1.5.6 viewer paths, including compact-frame expansion. Prepare includes the player and the first image. Active time sums preparation and the next eleven advances inside each run, with no waiting, drawing or hashing on the clock. RSS is the median resident size sampled with the player alive after the last frame. It includes allocator state from earlier sequences. CPV-2 timing in the separate table uses the public decoders and the unchanged benchmark rules. Both paths must match every recorded image digest. Expanding compact rows shifts some work to later frames on the worker queue. Percentage changes are omitted for baselines below 0.01 ms.

| Host | Sequence | Prepare ms | Eleven advances ms | Active median ms | Active p95 ms | RSS MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | GIF | 0.719 → 0.790 (+9.9%) | 0.599 → 0.697 (+16.5%) | 1.391 → 1.598 (+14.9%) | 3.202 → 3.191 (-0.3%) | 16.883 → 20.391 (+20.8%) |
| macOS 15 | WebP | 5.982 → 7.126 (+19.1%) | 2.202 → 2.486 (+12.9%) | 8.397 → 9.839 (+17.2%) | 12.783 → 23.710 (+85.5%) | 92.219 → 88.766 (-3.7%) |
| macOS 15 | APNG | 24.678 → 19.360 (-21.6%) | 2.248 → 2.191 (-2.5%) | 27.132 → 21.312 (-21.4%) | 42.402 → 29.655 (-30.1%) | 140.578 → 137.289 (-2.3%) |
| macOS 26 | GIF | 0.437 → 0.358 (-18.2%) | 0.355 → 0.343 (-3.2%) | 0.807 → 0.697 (-13.6%) | 1.251 → 1.177 (-5.9%) | 11.047 → 11.047 (+0.0%) |
| macOS 26 | WebP | 3.480 → 3.201 (-8.0%) | 1.169 → 1.155 (-1.2%) | 4.721 → 4.324 (-8.4%) | 6.430 → 8.640 (+34.4%) | 74.906 → 75.328 (+0.6%) |
| macOS 26 | APNG | 14.470 → 13.639 (-5.7%) | 1.078 → 1.098 (+1.8%) | 15.587 → 14.879 (-4.5%) | 23.709 → 21.211 (-10.5%) | 109.547 → 109.547 (+0.0%) |

### Extended presentation check on macOS 26

A [separate timing job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475017711) used the same playback code and AppKit entry point on a separate macOS 26.7.3 runner (Apple M1 (Virtual)). It started 16 processes per version in four blocks of A B B A B A A B. Each process ran two loops of each animation. All 1,152 transitions per version matched the index and pixel CRC of the original check. No frame changed early. The table keeps the two measurements separate. Each format has 384 observations per build. The last column counts process pairs where the median delay was lower in 1.5.6.

| Animation | Median lateness ms | p95 ms | p99 ms | Over 5 ms | Lower medians out of 16 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF | 0.108 → 0.106 | 35.920 → 6.085 | 617.607 → 566.293 | 38 → 21 | 9 |
| Animated WebP | 0.102 → 0.103 | 32.717 → 8.759 | 60.591 → 36.293 | 64 → 27 | 6 |
| APNG | 0.098 → 0.102 | 1.099 → 1.827 | 16.195 → 23.695 | 8 → 13 | 8 |
| **Combined** | 0.102 → 0.104 | 23.611 → 5.551 | 399.560 → 361.187 | 110 → 61 | 6 |

## Paired frame handoff on macOS 26

The [macOS 26.7.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475967987) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 30.086 → 28.047 (-6.8%) | 39.821 → 32.441 (-18.5%) | 6 |
| PNG 12 MP | 31.123 → 32.812 (+5.4%) | 40.717 → 45.039 (+10.6%) | 3 |
| WebP 12 MP | 77.090 → 68.115 (-11.6%) | 107.464 → 84.969 (-20.9%) | 6 |
| GIF | 1.613 → 1.546 (-4.1%) | 2.434 → 2.149 (-11.7%) | 4 |
| Animated WebP | 5.966 → 6.226 (+4.4%) | 8.699 → 8.610 (-1.0%) | 2 |
| APNG | 18.691 → 18.121 (-3.0%) | 22.310 → 26.684 (+19.6%) | 6 |
| GIF decoder | 0.867 → 0.795 (-8.3%) | 1.142 → 1.123 (-1.7%) | 4 |
| WebP animation decoder | 3.664 → 3.258 (-11.1%) | 5.302 → 4.979 (-6.1%) | 5 |
| APNG decoder | 15.187 → 15.654 (+3.1%) | 21.086 → 22.390 (+6.2%) | 4 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 0.473 → 0.413 (-12.7%) | 1.097 → 1.080 (-1.5%) | 0.030 → 0.027 (-10.1%) |
| Animated WebP | 2.571 → 2.722 (+5.9%) | 0.002 → 0.002 (+8.0%) | 3.407 → 3.458 (+1.5%) |
| APNG | 15.236 → 14.584 (-4.3%) | 0.002 → 0.002 (-3.3%) | 3.382 → 3.463 (+2.4%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

An [earlier run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475017693) before the extension order fix used the same image processing code. The APNG surface median on that runner rose from 26.823 to 27.835 ms (+3.8%). Its separate preparation and stepping test fell from 25.680 to 20.034 ms (−22.0%). The final release comparison above is reported separately. The results support lower APNG processing times on the tested files, with inconsistent tail latency and frame handoff times across hosts.

## Camera timings

The [paired camera job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52476948897) tests the six [Kodak K25 captures](stage60-colour.json) and [26 additional RAW files](stage60-camera-inputs.jsonl). The latter cover nine formats using copies verified by size and SHA-256 against the [1.5.4 ledger](stage59-cameras.csv). This is the same 26-file set as in the 1.5.5 timing report. The measurements compare the two versions running on the same machine with the same samples. Comparing these absolute numbers with an earlier report would mix different files and hosts.

The camera probe runs A B B A B A A B on each file. Each value is the geometric mean of per-file medians, in ms. Lower values are faster. File transfer, loading the file into memory and output hashing are excluded. The thumbnail request uses a 256 px bound and precedes full display.

| System | K25 open | K25 thumbnail | Other RAW open | Other RAW thumbnail |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2.142 → 2.151 (+0.4%) | 2.855 → 2.794 (-2.1%) | 181.940 → 182.564 (+0.3%) | 12.635 → 12.678 (+0.3%) |
| Windows ARM64 | 2.932 → 2.922 (-0.3%) | 3.557 → 3.568 (+0.3%) | 140.654 → 141.810 (+0.8%) | 16.790 → 16.781 (-0.1%) |
| macOS 15 arm64 | 2.082 → 1.903 (-8.6%) | 2.816 → 2.880 (+2.3%) | 217.178 → 219.282 (+1.0%) | 16.997 → 17.195 (+1.2%) |
| macOS 26 arm64 | 1.488 → 1.492 (+0.3%) | 2.007 → 2.040 (+1.7%) | 180.659 → 180.782 (+0.1%) | 13.618 → 13.773 (+1.1%) |

All 26 sensor hashes agreed with the saved sensor buffers on all hosts. Within each comparison both versions produced the same display and thumbnail fingerprints. The six K25 captures matched the calibrated 1.5.5 reference for both versions. The [time and digest records](stage61-camera-timings.json) include the individual measurements.

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.5.5 → 1.5.6 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 64.06 → 60.57 | 59.51 → 61.92 | 67.00 → 66.53 |
| Windows ARM64 | 47.18 → 37.46 | 35.39 → 35.24 | 38.99 → 44.20 |
| macOS 15 arm64 | 609.65 → 347.68 | 224.40 → 180.80 | 295.48 → 219.23 |
| macOS 26 arm64 | 634.14 → 366.51 | 309.27 → 269.85 | 608.73 → 562.80 |

The native 1.5.6 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.87 | 7.90 | 7.90 | 925.587 |
| Windows ARM64 | 9.39 | 9.43 | 9.43 | 472.672 |
| macOS 15 arm64 | 6.45 | 8.05 | 9.84 | 375.008 |
| macOS 26 arm64 | 6.31 | 6.31 | 6.31 | 361.694 |

## Binary sizes

KiB, 1.5.5 → 1.5.6. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism. The size comparison uses the 1.5.5 package from macOS 15 and the 1.5.6 package from macOS 15. Each startup comparison uses the same host and toolchain for both versions.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6982.5 → 7048.5 | 4853.5 → 4911.5 | 13314.5 → 13439.0 | 461.5 → 462.0 |
| Windows ARM64 | 6663.5 → 6729.0 | 4519.0 → 4574.0 | 12647.5 → 12769.0 | 461.0 → 462.0 |
| macOS 15 arm64 | 6028.7 → 6115.5 | 5341.1 → 5411.8 | 5815.1 → 5872.1 | — |

## Time to first display

The [test entry point](../tools/stage52_paint.cpp) calls the original AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The test uses a disposable checkout. The release contains no timing entry point. The command-line test supplies a file at process entry. The deferred test supplies the name through a test environment variable and requests the file immediately after AppKit finishes launching. Earlier tests which passed the file on the command line could let AppKit request it ahead of the test callback. This version checks that there has been no earlier request. Compare versions within this run. It reports both the total time and the portion after the request. The ready-window test pumps the event loop for 350 ms before requesting the first file. For each scenario and input, eight fresh processes run in a balanced order. Each cell gives the median of four times in ms per version. Timing starts inside the C++ entry point and ends when the AppKit display call returns. The filesystem cache stays enabled. This excludes earlier loader work and physical monitor latency.

The summary is the geometric mean of 15 per-file medians. A separate pooled p95 uses the nearest rank across the 60 individual times per build and scenario. The additional GIF row covers its first frame and stays outside both aggregates. Lower times are better.

### macOS 15 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475967953)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 185.16 → 164.32 (-11.25%) | 188.75 → 169.67 (-10.11%) | 50.40 → 53.63 (+6.40%) | 51.50 → 49.00 (-4.84%) |
| JPEG 24 MP progressive | 248.04 → 212.40 (-14.37%) | 297.72 → 273.08 (-8.28%) | 166.52 → 162.97 (-2.14%) | 143.81 → 147.82 (+2.79%) |
| JPEG 48 MP baseline | 191.95 → 191.75 (-0.10%) | 225.68 → 203.38 (-9.88%) | 81.16 → 83.17 (+2.48%) | 66.96 → 73.68 (+10.03%) |
| PNG 4 MP RGB | 197.47 → 168.92 (-14.46%) | 176.16 → 154.28 (-12.42%) | 38.29 → 40.74 (+6.40%) | 15.17 → 15.14 (-0.20%) |
| PNG 12 MP RGBA | 191.55 → 160.53 (-16.20%) | 199.04 → 167.86 (-15.66%) | 57.71 → 53.03 (-8.12%) | 53.69 → 67.80 (+26.29%) |
| WebP 4 MP lossless | 192.81 → 153.34 (-20.47%) | 177.06 → 153.67 (-13.21%) | 43.61 → 40.44 (-7.25%) | 14.58 → 13.32 (-8.59%) |
| WebP 12 MP lossy | 196.72 → 171.65 (-12.74%) | 226.14 → 204.52 (-9.56%) | 94.33 → 93.58 (-0.80%) | 94.97 → 99.12 (+4.37%) |
| HEIC 12 MP 8-bit | 171.69 → 151.07 (-12.01%) | 212.52 → 195.05 (-8.22%) | 80.03 → 84.82 (+5.98%) | 102.64 → 93.21 (-9.19%) |
| HEIC 48 MP 10-bit | 395.33 → 358.07 (-9.43%) | 434.22 → 427.11 (-1.64%) | 301.15 → 310.62 (+3.15%) | 356.49 → 317.39 (-10.97%) |
| AVIF 4 MP 8-bit | 157.06 → 163.02 (+3.79%) | 250.90 → 229.45 (-8.55%) | 115.99 → 109.84 (-5.31%) | 117.03 → 126.57 (+8.15%) |
| AVIF 12 MP 10-bit | 271.47 → 255.16 (-6.01%) | 381.31 → 346.87 (-9.03%) | 244.19 → 233.65 (-4.31%) | 207.69 → 217.73 (+4.83%) |
| JPEG XL 12 MP lossy | 151.25 → 166.83 (+10.30%) | 190.54 → 161.17 (-15.41%) | 47.86 → 46.82 (-2.18%) | 41.96 → 38.29 (-8.73%) |
| JPEG XL 24 MP lossless | 214.67 → 204.70 (-4.65%) | 208.57 → 172.56 (-17.26%) | 62.45 → 59.50 (-4.73%) | 54.86 → 43.50 (-20.70%) |
| GIF 800 x 600 | 182.79 → 145.05 (-20.64%) | 185.31 → 168.87 (-8.87%) | 38.89 → 41.84 (+7.58%) | 7.51 → 8.55 (+13.88%) |
| BMP 12 MP | 176.91 → 188.73 (+6.68%) | 185.26 → 159.69 (-13.80%) | 44.04 → 44.33 (+0.67%) | 33.18 → 35.02 (+5.52%) |
| BMP 48 MP | 163.02 → 136.17 (-16.47%) | 192.20 → 165.01 (-14.15%) | 53.14 → 52.12 (-1.92%) | 47.03 → 41.44 (-11.88%) |
| **Geometric mean** | 200.60 → 184.07 (-8.24%) | 227.24 → 201.72 (-11.23%) | 79.08 → 78.38 (-0.89%) | 65.58 → 64.61 (-1.49%) |
| **Pooled p95** | 369.75 → 340.63 (-7.88%) | 426.55 → 414.96 (-2.72%) | 297.39 → 307.41 (+3.37%) | 328.70 → 292.29 (-11.08%) |

The 64 launches with a command-line file generated 64 open requests in 1.5.5 and 64 in 1.5.6. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

### macOS 26 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475967987)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 634.15 → 471.91 (-25.58%) | 501.15 → 458.49 (-8.51%) | 162.31 → 155.11 (-4.44%) | 114.91 → 178.44 (+55.29%) |
| JPEG 24 MP progressive | 616.70 → 550.83 (-10.68%) | 739.41 → 634.68 (-14.16%) | 369.41 → 345.85 (-6.38%) | 233.91 → 239.90 (+2.56%) |
| JPEG 48 MP baseline | 660.24 → 626.57 (-5.10%) | 1386.31 → 1364.17 (-1.60%) | 352.81 → 289.13 (-18.05%) | 286.24 → 282.35 (-1.36%) |
| PNG 4 MP RGB | 419.66 → 343.24 (-18.21%) | 455.05 → 313.84 (-31.03%) | 101.31 → 78.83 (-22.19%) | 69.45 → 74.36 (+7.07%) |
| PNG 12 MP RGBA | 432.21 → 350.76 (-18.85%) | 477.80 → 373.91 (-21.74%) | 172.72 → 135.40 (-21.61%) | 186.75 → 245.82 (+31.63%) |
| WebP 4 MP lossless | 373.43 → 319.18 (-14.53%) | 471.89 → 362.22 (-23.24%) | 105.88 → 89.48 (-15.49%) | 74.78 → 67.78 (-9.37%) |
| WebP 12 MP lossy | 478.94 → 421.76 (-11.94%) | 491.81 → 398.71 (-18.93%) | 198.12 → 150.77 (-23.90%) | 208.34 → 226.08 (+8.52%) |
| HEIC 12 MP 8-bit | 502.14 → 432.60 (-13.85%) | 414.17 → 333.72 (-19.42%) | 170.76 → 122.13 (-28.48%) | 163.34 → 189.89 (+16.25%) |
| HEIC 48 MP 10-bit | 1564.45 → 1074.02 (-31.35%) | 1324.91 → 1296.40 (-2.15%) | 447.37 → 440.78 (-1.47%) | 632.37 → 521.00 (-17.61%) |
| AVIF 4 MP 8-bit | 382.90 → 305.31 (-20.26%) | 480.34 → 345.17 (-28.14%) | 184.05 → 144.22 (-21.64%) | 197.11 → 158.57 (-19.55%) |
| AVIF 12 MP 10-bit | 511.21 → 421.60 (-17.53%) | 717.30 → 610.47 (-14.89%) | 363.80 → 343.43 (-5.60%) | 396.93 → 434.24 (+9.40%) |
| JPEG XL 12 MP lossy | 382.73 → 345.91 (-9.62%) | 466.38 → 380.33 (-18.45%) | 172.35 → 132.11 (-23.35%) | 107.55 → 131.92 (+22.65%) |
| JPEG XL 24 MP lossless | 504.20 → 504.54 (+0.07%) | 564.94 → 488.45 (-13.54%) | 248.70 → 214.95 (-13.57%) | 156.73 → 160.26 (+2.25%) |
| GIF 800 x 600 | 402.85 → 308.17 (-23.50%) | 495.72 → 390.46 (-21.23%) | 81.90 → 80.98 (-1.13%) | 19.88 → 19.85 (-0.20%) |
| BMP 12 MP | 448.03 → 369.91 (-17.44%) | 557.11 → 445.22 (-20.08%) | 158.85 → 159.61 (+0.48%) | 85.08 → 84.29 (-0.93%) |
| BMP 48 MP | 580.57 → 527.00 (-9.23%) | 1356.29 → 1170.57 (-13.69%) | 360.60 → 428.36 (+18.79%) | 267.38 → 250.72 (-6.23%) |
| **Geometric mean** | 525.66 → 445.32 (-15.28%) | 629.92 → 522.69 (-17.02%) | 215.08 → 186.58 (-13.25%) | 176.00 → 185.15 (+5.20%) |
| **Pooled p95** | 1396.58 → 779.62 (-44.18%) | 1502.33 → 1491.97 (-0.69%) | 458.55 → 460.90 (+0.51%) | 523.53 → 475.62 (-9.15%) |

The 64 launches with a command-line file generated 64 open requests in 1.5.5 and 64 in 1.5.6. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

## Apple silicon file and thumbnail latency

The interleaved comparison uses the [desktop file interfaces](../tools/stage25_mac_io.cpp) in fresh processes. The four generated CPV-2 files are identical for both versions. No input generation, comparison, process start or drawing time is in these measurements. OS cache stays on. For each file the two builds alternate in a balanced order with six processes per version. The JPEG XL decoding changes in this run are identical to the release. Subsequent scientific container changes are included in full regression.

Each cell shows 1.5.5 → 1.5.6 in milliseconds unless noted. First open includes reading the file. Repeat uses the next five opens in the same process. A 64 MiB decoded-image budget means the large files generally require another decode. The first thumbnail measurement at each size is a cache miss. Repeat times include rereading and comparing the complete compressed file before returning a cached bitmap. A new Quick Look process or another file can prevent reuse.

### macOS 15

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475967953)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 65.70 → 65.88 (+0.27%) | 73.93 → 70.38 (-4.79%) | 0.0683 → 0.0673 (-1.43%) | 179.23 → 179.38 (+0.08%) |
| HEIC 48 MP, 10-bit | 265.66 → 269.10 (+1.29%) | 316.73 → 295.29 (-6.77%) | 266.4315 → 266.4965 (+0.02%) | 356.07 → 357.08 (+0.28%) |
| JPEG XL 12 MP, VarDCT | 24.94 → 23.10 (-7.38%) | 29.47 → 26.55 (-9.90%) | 0.1179 → 0.1277 (+8.36%) | 122.86 → 126.44 (+2.91%) |
| JPEG XL 24 MP, Modular | 28.37 → 28.46 (+0.33%) | 29.75 → 30.10 (+1.15%) | 28.2377 → 28.1971 (-0.14%) | 108.57 → 108.67 (+0.09%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 69.79 → 69.67 (-0.18%) | 81.96 → 80.84 (-1.38%) | 0.0134 → 0.0131 (-2.79%) | 0.0741 → 0.0775 (+4.58%) |
| HEIC 12 MP, 8-bit | 128 | 70.25 → 70.31 (+0.08%) | 82.22 → 78.42 (-4.62%) | 0.0135 → 0.0143 (+5.54%) | 0.0741 → 0.0737 (-0.48%) |
| HEIC 12 MP, 8-bit | 256 | 69.51 → 69.07 (-0.64%) | 72.50 → 95.84 (+32.20%) | 0.0163 → 0.0163 (-0.13%) | 0.0932 → 0.0938 (+0.58%) |
| HEIC 12 MP, 8-bit | 512 | 71.60 → 74.28 (+3.74%) | 92.70 → 86.95 (-6.20%) | 0.0269 → 0.0269 (+0.08%) | 0.1283 → 0.1268 (-1.17%) |
| HEIC 12 MP, 8-bit | 1024 | 75.39 → 76.61 (+1.62%) | 79.82 → 86.44 (+8.30%) | 0.2610 → 0.2301 (-11.85%) | 0.3458 → 0.3195 (-7.60%) |
| JPEG XL 12 MP, VarDCT | 96 | 26.37 → 26.92 (+2.09%) | 30.58 → 28.36 (-7.29%) | 0.0357 → 0.0339 (-5.07%) | 0.1399 → 0.1293 (-7.55%) |
| JPEG XL 12 MP, VarDCT | 128 | 26.90 → 25.45 (-5.38%) | 30.47 → 31.54 (+3.50%) | 0.0363 → 0.0441 (+21.58%) | 0.1536 → 0.1607 (+4.57%) |
| JPEG XL 12 MP, VarDCT | 256 | 25.89 → 25.57 (-1.24%) | 29.42 → 25.91 (-11.94%) | 0.0375 → 0.0367 (-2.11%) | 0.2030 → 0.1483 (-26.95%) |
| JPEG XL 12 MP, VarDCT | 512 | 26.38 → 27.15 (+2.92%) | 27.82 → 35.05 (+25.98%) | 0.0503 → 0.0529 (+5.30%) | 0.2067 → 0.2314 (+11.94%) |
| JPEG XL 12 MP, VarDCT | 1024 | 32.38 → 35.05 (+8.25%) | 34.17 → 39.34 (+15.11%) | 0.2852 → 0.2732 (-4.19%) | 0.3952 → 0.4229 (+7.01%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### macOS 26

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475967987)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 79.57 → 87.85 (+10.40%) | 89.39 → 99.30 (+11.09%) | 0.1135 → 0.1148 (+1.17%) | 136.55 → 136.56 (+0.01%) |
| HEIC 48 MP, 10-bit | 288.35 → 300.02 (+4.05%) | 390.29 → 353.38 (-9.46%) | 228.0630 → 239.1490 (+4.86%) | 346.66 → 346.66 (+0.00%) |
| JPEG XL 12 MP, VarDCT | 27.46 → 24.79 (-9.72%) | 30.18 → 30.94 (+2.50%) | 0.1694 → 0.1372 (-18.99%) | 111.21 → 111.26 (+0.04%) |
| JPEG XL 24 MP, Modular | 31.47 → 32.44 (+3.07%) | 34.88 → 39.62 (+13.59%) | 24.7871 → 24.5706 (-0.87%) | 108.43 → 108.35 (-0.07%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 58.58 → 62.15 (+6.10%) | 89.29 → 75.17 (-15.81%) | 0.0175 → 0.0166 (-5.58%) | 0.0923 → 0.0826 (-10.45%) |
| HEIC 12 MP, 8-bit | 128 | 67.87 → 68.59 (+1.06%) | 106.27 → 82.24 (-22.61%) | 0.0158 → 0.0186 (+17.83%) | 0.0924 → 0.0826 (-10.56%) |
| HEIC 12 MP, 8-bit | 256 | 66.10 → 65.56 (-0.81%) | 74.69 → 74.78 (+0.13%) | 0.0210 → 0.0201 (-4.37%) | 0.0997 → 0.0974 (-2.28%) |
| HEIC 12 MP, 8-bit | 512 | 72.48 → 72.18 (-0.41%) | 92.12 → 99.49 (+8.00%) | 0.0474 → 0.0349 (-26.26%) | 0.2102 → 0.2177 (+3.58%) |
| HEIC 12 MP, 8-bit | 1024 | 81.28 → 75.40 (-7.24%) | 96.43 → 112.68 (+16.85%) | 0.1153 → 0.1157 (+0.34%) | 0.1936 → 0.2021 (+4.42%) |
| JPEG XL 12 MP, VarDCT | 96 | 23.66 → 20.73 (-12.42%) | 24.15 → 25.06 (+3.78%) | 0.0474 → 0.0414 (-12.67%) | 0.1152 → 0.1307 (+13.45%) |
| JPEG XL 12 MP, VarDCT | 128 | 23.38 → 22.57 (-3.46%) | 28.88 → 25.00 (-13.42%) | 0.0447 → 0.0426 (-4.52%) | 0.1270 → 0.1492 (+17.49%) |
| JPEG XL 12 MP, VarDCT | 256 | 24.94 → 24.76 (-0.73%) | 30.97 → 28.63 (-7.54%) | 0.0462 → 0.0420 (-9.19%) | 0.1525 → 0.1493 (-2.06%) |
| JPEG XL 12 MP, VarDCT | 512 | 23.54 → 23.94 (+1.70%) | 27.32 → 25.84 (-5.41%) | 0.0636 → 0.0663 (+4.36%) | 0.2104 → 0.1954 (-7.13%) |
| JPEG XL 12 MP, VarDCT | 1024 | 31.04 → 28.18 (-9.22%) | 37.26 → 42.94 (+15.25%) | 0.1867 → 0.1893 (+1.43%) | 0.4510 → 0.4623 (+2.50%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### Public HEIC and JPEG XL files on macOS 15

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475967953) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 175.68 → 180.01 (+2.46%) | 8.09 → 7.93 (-1.99%) | 0.3521 → 0.3775 (+7.19%) |
| HEIC 381c81913d9f | 8000×6000 | 992.40 → 921.06 (-7.19%) | 907.13 → 1002.86 (+10.55%) | 878.8845 → 913.6470 (+3.96%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 233.40 → 206.91 (-11.35%) | 215.68 → 247.02 (+14.53%) | 0.2478 → 0.2534 (+2.26%) |
| HEIC d4ca85af5574 | 4032×3024 | 510.38 → 513.16 (+0.54%) | 8.14 → 8.60 (+5.62%) | 8.2871 → 8.4332 (+1.76%) |
| HEIC 183072b6bdb7 | 3024×4032 | 866.72 → 859.93 (-0.78%) | 875.01 → 836.67 (-4.38%) | 848.1325 → 829.5295 (-2.19%) |
| HEIC 4a604f5f28de | 3000×4000 | 131.34 → 135.49 (+3.16%) | 4.29 → 4.42 (+2.95%) | 4.0872 → 4.1505 (+1.55%) |
| HEIC 6a185aa94b51 | 7008×4672 | 1835.92 → 1897.22 (+3.34%) | 101.79 → 105.83 (+3.97%) | 100.2109 → 106.2335 (+6.01%) |
| HEIC 7d677d740f93 | 3024×4032 | 576.32 → 581.16 (+0.84%) | 593.64 → 584.06 (-1.61%) | 588.7215 → 583.5940 (-0.87%) |
| JXL 69d2f377330a | 2268×1512 | 428.18 → 373.78 (-12.70%) | 414.31 → 390.35 (-5.78%) | 0.7553 → 0.6811 (-9.82%) |
| JXL e1772c603a30 | 2268×1512 | 433.71 → 419.60 (-3.25%) | 431.17 → 395.38 (-8.30%) | 1.4163 → 0.9982 (-29.52%) |
| JXL a30abf0a98a7 | 2268×1512 | 404.89 → 411.24 (+1.57%) | 416.45 → 437.50 (+5.05%) | 0.5203 → 0.5422 (+4.22%) |
| JXL b86339533a63 | 2268×1512 | 501.16 → 491.20 (-1.99%) | 495.19 → 503.65 (+1.71%) | 0.6396 → 0.5533 (-13.49%) |
| JXL f626d866323d | 2268×1512 | 393.60 → 388.24 (-1.36%) | 401.79 → 404.18 (+0.60%) | 0.6900 → 0.5928 (-14.08%) |
| JXL fc2f06a2c3ef | 2268×1512 | 138.73 → 150.76 (+8.67%) | 16.16 → 18.74 (+15.92%) | 0.1475 → 0.1580 (+7.12%) |
| JXL 9ecb01bed20c | 2268×1512 | 133.09 → 130.55 (-1.91%) | 131.01 → 126.33 (-3.57%) | 0.2372 → 0.2365 (-0.29%) |
| JXL 0ff5da49a712 | 2268×1512 | 87.59 → 90.19 (+2.97%) | 90.00 → 86.64 (-3.73%) | 0.2393 → 0.2290 (-4.31%) |
| **HEIC geometric mean** | 8 inputs | 472.91 → 466.98 (-1.25%) | 85.75 → 88.78 (+3.53%) | 24.5038 → 25.0955 (+2.42%) |
| **JXL geometric mean** | 8 inputs | 264.54 → 261.45 (-1.17%) | 202.44 → 202.42 (-0.01%) | 0.4615 → 0.4235 (-8.23%) |

### Public HEIC and JPEG XL files on macOS 26

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475967987) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 194.00 → 188.81 (-2.67%) | 8.82 → 8.11 (-8.05%) | 0.2249 → 0.2047 (-8.98%) |
| HEIC 381c81913d9f | 8000×6000 | 1058.53 → 1095.18 (+3.46%) | 1146.24 → 958.41 (-16.39%) | 996.4910 → 926.3960 (-7.03%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 310.25 → 337.68 (+8.84%) | 298.35 → 319.01 (+6.93%) | 0.3312 → 0.3494 (+5.48%) |
| HEIC d4ca85af5574 | 4032×3024 | 766.37 → 783.52 (+2.24%) | 9.72 → 10.16 (+4.56%) | 9.3525 → 9.4790 (+1.35%) |
| HEIC 183072b6bdb7 | 3024×4032 | 1145.28 → 1108.55 (-3.21%) | 1082.86 → 1066.73 (-1.49%) | 1004.5980 → 1071.5035 (+6.66%) |
| HEIC 4a604f5f28de | 3000×4000 | 109.18 → 111.14 (+1.80%) | 3.76 → 3.84 (+2.13%) | 3.5443 → 3.5329 (-0.32%) |
| HEIC 6a185aa94b51 | 7008×4672 | 2004.02 → 2087.62 (+4.17%) | 106.24 → 110.44 (+3.96%) | 106.3160 → 112.7445 (+6.05%) |
| HEIC 7d677d740f93 | 3024×4032 | 705.36 → 691.73 (-1.93%) | 648.94 → 658.75 (+1.51%) | 663.2360 → 620.9845 (-6.37%) |
| JXL 69d2f377330a | 2268×1512 | 578.27 → 530.23 (-8.31%) | 591.71 → 533.31 (-9.87%) | 1.4640 → 1.4568 (-0.49%) |
| JXL e1772c603a30 | 2268×1512 | 523.32 → 524.54 (+0.23%) | 493.60 → 496.00 (+0.49%) | 1.2151 → 1.4495 (+19.29%) |
| JXL a30abf0a98a7 | 2268×1512 | 574.09 → 525.32 (-8.49%) | 533.45 → 528.53 (-0.92%) | 0.4843 → 0.5271 (+8.85%) |
| JXL b86339533a63 | 2268×1512 | 567.03 → 585.46 (+3.25%) | 621.66 → 613.31 (-1.34%) | 1.0758 → 1.0628 (-1.21%) |
| JXL f626d866323d | 2268×1512 | 492.62 → 489.27 (-0.68%) | 467.86 → 486.35 (+3.95%) | 1.0021 → 1.3054 (+30.27%) |
| JXL fc2f06a2c3ef | 2268×1512 | 164.37 → 165.09 (+0.44%) | 18.06 → 18.29 (+1.31%) | 0.1529 → 0.1819 (+18.97%) |
| JXL 9ecb01bed20c | 2268×1512 | 148.13 → 165.72 (+11.88%) | 152.62 → 144.17 (-5.54%) | 0.2170 → 0.2765 (+27.38%) |
| JXL 0ff5da49a712 | 2268×1512 | 112.83 → 102.78 (-8.90%) | 106.31 → 104.13 (-2.05%) | 0.2063 → 0.2706 (+31.19%) |
| **HEIC geometric mean** | 8 inputs | 552.08 → 560.45 (+1.52%) | 97.61 → 96.50 (-1.14%) | 25.4190 → 25.2732 (-0.57%) |
| **JXL geometric mean** | 8 inputs | 327.80 → 322.73 (-1.55%) | 245.69 → 241.19 (-1.83%) | 0.5314 → 0.6170 (+16.12%) |

## Opening files through the Apple viewer

The [file probe](../tools/stage25_mac_io.cpp) opens each input through the viewer’s native Media constructor. Each case ran in both orders, one alternating group per input. This is a different measurement from decoding the entire in-memory CPV-2 suite or starting the viewer and drawing through AppKit. Times are in ms. SD is the population standard deviation across four run medians. The repeated p95 is the mean of the slowest of five opens in each run.

### macOS 15 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 48.24 → 54.98 (+14.0%) | 0.45 → 0.54 (+20.6%) | 0.65 → 1.45 (+124.4%) | 0.01 → 0.10 |
| JPEG 24 MP progressive | 131.15 → 136.27 (+3.9%) | 131.18 → 120.69 (-8.0%) | 149.26 → 133.89 (-10.3%) | 20.40 → 1.09 |
| JPEG 48 MP baseline | 64.18 → 60.48 (-5.8%) | 59.04 → 61.14 (+3.6%) | 63.89 → 67.62 (+5.8%) | 4.07 → 0.40 |
| PNG 4 MP RGB | 17.27 → 5.95 (-65.6%) | 0.07 → 0.07 (-2.1%) | 0.13 → 0.11 (-16.7%) | 0.01 → 0.01 |
| PNG 12 MP RGBA | 34.10 → 35.94 (+5.4%) | 0.81 → 0.62 (-23.0%) | 0.91 → 0.80 (-12.2%) | 0.21 → 0.02 |
| WebP 4 MP lossless | 10.47 → 1.80 (-82.8%) | 0.12 → 0.12 (+1.7%) | 0.20 → 0.19 (-7.5%) | 0.03 → 0.05 |
| WebP 12 MP lossy | 83.79 → 77.99 (-6.9%) | 0.17 → 0.16 (-4.9%) | 0.27 → 0.24 (-11.5%) | 0.03 → 0.02 |
| HEIC 12 MP 8-bit | 86.08 → 71.40 (-17.1%) | 0.07 → 0.06 (-9.6%) | 0.16 → 0.10 (-37.5%) | 0.02 → 0.01 |
| HEIC 48 MP 10-bit | 282.51 → 311.23 (+10.2%) | 288.76 → 284.96 (-1.3%) | 336.39 → 315.09 (-6.3%) | 21.88 → 26.50 |
| AVIF 4 MP 8-bit | 104.16 → 104.45 (+0.3%) | 0.06 → 0.07 (+11.9%) | 0.13 → 0.10 (-24.7%) | 0.02 → 0.02 |
| AVIF 12 MP 10-bit | 201.95 → 201.80 (-0.1%) | 0.14 → 0.13 (-10.4%) | 0.19 → 0.16 (-14.0%) | 0.01 → 0.01 |
| JPEG XL 12 MP lossy | 28.20 → 24.59 (-12.8%) | 0.14 → 0.15 (+9.0%) | 0.22 → 0.22 (+0.8%) | 0.02 → 0.04 |
| JPEG XL 24 MP lossless | 31.44 → 33.64 (+7.0%) | 26.74 → 26.91 (+0.7%) | 29.67 → 33.08 (+11.5%) | 2.10 → 1.57 |
| BMP 12 MP | 13.98 → 25.57 (+82.9%) | 8.11 → 8.38 (+3.3%) | 9.36 → 9.94 (+6.1%) | 1.18 → 1.49 |
| BMP 48 MP | 37.62 → 94.17 (+150.3%) | 29.47 → 28.86 (-2.1%) | 32.18 → 36.35 (+13.0%) | 2.64 → 2.22 |

### macOS 26 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 48.54 → 45.09 (-7.1%) | 0.36 → 0.39 (+7.7%) | 0.49 → 0.54 (+10.8%) | 0.04 → 0.08 |
| JPEG 24 MP progressive | 167.29 → 232.51 (+39.0%) | 131.00 → 132.82 (+1.4%) | 145.13 → 138.86 (-4.3%) | 25.99 → 24.53 |
| JPEG 48 MP baseline | 87.69 → 120.43 (+37.3%) | 64.43 → 68.00 (+5.5%) | 68.52 → 71.74 (+4.7%) | 19.15 → 20.12 |
| PNG 4 MP RGB | 20.35 → 13.04 (-35.9%) | 0.13 → 0.11 (-13.2%) | 0.15 → 0.16 (+6.8%) | 0.03 → 0.03 |
| PNG 12 MP RGBA | 44.08 → 43.02 (-2.4%) | 0.61 → 0.60 (-0.4%) | 0.78 → 0.82 (+4.2%) | 0.12 → 0.18 |
| WebP 4 MP lossless | 10.38 → 9.33 (-10.1%) | 0.17 → 0.15 (-7.2%) | 0.27 → 0.22 (-17.9%) | 0.06 → 0.04 |
| WebP 12 MP lossy | 85.31 → 124.21 (+45.6%) | 0.21 → 0.19 (-8.6%) | 0.27 → 0.31 (+16.5%) | 0.04 → 0.03 |
| HEIC 12 MP 8-bit | 86.49 → 85.53 (-1.1%) | 0.10 → 0.10 (+0.3%) | 0.12 → 0.16 (+35.4%) | 0.02 → 0.03 |
| HEIC 48 MP 10-bit | 295.18 → 306.97 (+4.0%) | 249.36 → 267.29 (+7.2%) | 260.28 → 284.85 (+9.4%) | 57.15 → 64.80 |
| AVIF 4 MP 8-bit | 123.45 → 125.43 (+1.6%) | 0.08 → 0.06 (-21.3%) | 0.12 → 0.10 (-18.2%) | 0.02 → 0.01 |
| AVIF 12 MP 10-bit | 201.06 → 198.97 (-1.0%) | 0.16 → 0.17 (+10.4%) | 0.18 → 0.21 (+11.9%) | 0.01 → 0.03 |
| JPEG XL 12 MP lossy | 27.70 → 27.15 (-2.0%) | 0.15 → 0.15 (-6.1%) | 0.19 → 0.17 (-8.8%) | 0.03 → 0.01 |
| JPEG XL 24 MP lossless | 34.35 → 35.59 (+3.6%) | 22.27 → 22.15 (-0.5%) | 24.44 → 28.85 (+18.1%) | 3.68 → 4.11 |
| BMP 12 MP | 12.89 → 18.88 (+46.4%) | 4.15 → 3.76 (-9.4%) | 4.69 → 4.31 (-8.0%) | 0.64 → 0.24 |
| BMP 48 MP | 41.94 → 34.65 (-17.4%) | 17.78 → 15.42 (-13.2%) | 20.47 → 18.89 (-7.7%) | 2.24 → 1.35 |

### macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.5.5 → 1.5.6. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 | 1175.2 → 1240.3 (+5.54%) | 545.3 → 532.9 (-2.28%) | 208.4 → 225.9 (+8.39%) | 1130.4 → 1168.4 (+3.37%) |
| macOS 26 | 1286.7 → 1420.8 (+10.42%) | 490.9 → 511.4 (+4.16%) | 216.4 → 206.3 (-4.68%) | 1159.9 → 1129.4 (-2.63%) |

## Navigation in large folders

The [folder test](../tools/stage53_folder.cpp) populates a separate temporary folder for each run with 10,000 supported file names in eight formats, 1,000 unsupported files and 100 directories named like images. The files are empty. The test measures the native selectors without file decoding. It checks both neighbours, wraparound in both directions and list updates after insertion and rename. Windows may reuse its directory index while the change watch remains valid. The Mac reader scans the folder and keeps the two nearest entries.

The [Windows job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52475017722) and both Apple jobs run the two versions twice each in balanced order. In milliseconds, the first column is the mean first lookup, followed by the median and nearest-rank p95 of the 80 following lookups per version. The last column averages the first lookup after each change. Neither selector changed in this release. These first lookups are too variable to establish a change in performance.

| Host | First | Following | Following p95 | After change |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 5.4988 → 5.6199 | 0.0010 → 0.0010 | 0.0011 → 0.0011 | 4.9831 → 4.9371 |
| Windows ARM64 | 4.9290 → 4.9084 | 0.0010 → 0.0010 | 0.0014 → 0.0012 | 4.2519 → 4.4711 |
| macOS 15 arm64 | 17.3544 → 19.6043 | 16.4729 → 15.0543 | 20.7617 → 17.2532 | 17.7111 → 17.1063 |
| macOS 26 arm64 | 21.3802 → 18.2390 | 16.5722 → 16.6980 | 19.1580 → 18.5348 | 18.3678 → 18.3387 |

## Large raster and animation checks

The [large raster test](../tests/large_raster_tests.cpp) streams generated 24-bit BMP input. The table shows a single 256 px thumbnail request per size and version in ms. Maximum read size did not increase and stayed at or below 510,000 bytes. The same suite verifies full-size crops, an overview and viewport access. These single timings indicate scale and can vary substantially.

| Host | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 60.20 → 58.39 | 74.45 → 65.50 | 107.58 → 100.45 | 213.46 → 207.00 |
| Windows ARM64 | 53.61 → 54.69 | 61.49 → 61.64 | 91.22 → 91.25 | 182.64 → 182.87 |
| macOS 15 arm64 | 37.37 → 37.24 | 47.40 → 45.43 | 78.12 → 73.56 | 157.90 → 150.75 |
| macOS 26 arm64 | 35.80 → 34.52 | 43.20 → 41.70 | 72.55 → 70.76 | 144.57 → 143.65 |

The [frame test](../tests/stage28_render.cpp) times in-memory rendering. Each value in ms is the average of the two per-run medians. Pixel fingerprints matched in every rendering, focus and colour probe. This measures rendering cost separately from playback pacing.

| Host | GIF | APNG | WebP | SVG motion | Lottie motion |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.268 → 0.269 | 0.130 → 0.133 | 0.341 → 0.332 | 0.933 → 0.956 | 0.274 → 0.278 |
| Windows ARM64 | 0.278 → 0.279 | 0.106 → 0.112 | 0.360 → 0.404 | 0.688 → 0.688 | 0.045 → 0.045 |
| macOS 15 arm64 | 0.347 → 0.395 | 0.110 → 0.151 | 0.346 → 0.429 | 0.689 → 0.645 | 0.098 → 0.112 |
| macOS 26 arm64 | 0.312 → 0.313 | 0.089 → 0.081 | 0.297 → 0.286 | 0.477 → 0.518 | 0.064 → 0.069 |

In the [Apple surface test](../tests/stage34_apple.cpp), the animation player advances through 12 GIF frames. The test retains the first 12 surfaces across 16 further loops, releases the player and verifies all retained pixels. Values are the median of four per-run medians and of four per-run maxima, in ms per loop.

| Host | Median | Maximum |
| --- | ---: | ---: |
| macOS 15 arm64 | 0.348 → 0.341 | 0.760 → 0.642 |
| macOS 26 arm64 | 0.283 → 0.284 | 0.589 → 0.604 |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The HEIC and AVIF thumbnail cases are 12 MP and 4 MP respectively, both 8-bit. JPEG XL is 12 MP lossy. The labels correspond to CPV-2 inputs 4, 7, 9 and 11. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | PNG 96 px | 29.66 → 34.97 (+17.9%) | 0.36 → 0.49 (+35.9%) | 0.56 → 0.71 (+27.1%) | 0.03 → 0.15 |
| macOS 15 arm64 | PNG 128 px | 30.94 → 36.93 (+19.3%) | 0.38 → 0.41 (+8.0%) | 0.64 → 0.57 (-9.8%) | 0.07 → 0.13 |
| macOS 15 arm64 | PNG 256 px | 32.49 → 34.18 (+5.2%) | 0.41 → 0.38 (-7.5%) | 0.65 → 0.60 (-7.5%) | 0.06 → 0.08 |
| macOS 15 arm64 | PNG 512 px | 30.97 → 39.66 (+28.1%) | 0.47 → 0.61 (+30.5%) | 0.65 → 0.85 (+30.2%) | 0.08 → 0.31 |
| macOS 15 arm64 | PNG 1024 px | 30.59 → 34.38 (+12.4%) | 0.76 → 0.75 (-1.8%) | 0.99 → 0.91 (-7.5%) | 0.17 → 0.09 |
| macOS 15 arm64 | HEIC 96 px | 70.86 → 80.33 (+13.4%) | 0.0133 → 0.0149 (+12.262%) | 0.1905 → 0.0685 (-64.044%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 128 px | 72.61 → 88.02 (+21.2%) | 0.0143 → 0.0152 (+5.668%) | 0.0642 → 0.0571 (-11.156%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 256 px | 78.27 → 74.06 (-5.4%) | 0.0160 → 0.0322 (+101.958%) | 0.0929 → 0.1174 (+26.461%) | 0.00 → 0.01 |
| macOS 15 arm64 | HEIC 512 px | 74.76 → 78.19 (+4.6%) | 0.0299 → 0.0399 (+33.078%) | 0.14 → 0.16 (+13.6%) | 0.00 → 0.02 |
| macOS 15 arm64 | HEIC 1024 px | 78.01 → 77.51 (-0.6%) | 0.25 → 0.25 (-0.9%) | 0.34 → 0.48 (+43.1%) | 0.03 → 0.10 |
| macOS 15 arm64 | AVIF 96 px | 102.48 → 103.58 (+1.1%) | 101.29 → 107.38 (+6.0%) | 109.26 → 113.57 (+3.9%) | 3.30 → 12.35 |
| macOS 15 arm64 | AVIF 128 px | 97.00 → 99.31 (+2.4%) | 103.41 → 102.08 (-1.3%) | 109.23 → 108.42 (-0.7%) | 4.60 → 3.67 |
| macOS 15 arm64 | AVIF 256 px | 101.20 → 114.63 (+13.3%) | 100.95 → 113.25 (+12.2%) | 107.76 → 130.35 (+21.0%) | 4.83 → 9.71 |
| macOS 15 arm64 | AVIF 512 px | 102.40 → 106.47 (+4.0%) | 103.23 → 109.29 (+5.9%) | 106.23 → 118.43 (+11.5%) | 2.96 → 9.51 |
| macOS 15 arm64 | AVIF 1024 px | 104.80 → 114.33 (+9.1%) | 107.42 → 109.36 (+1.8%) | 112.18 → 115.17 (+2.7%) | 6.87 → 4.92 |
| macOS 15 arm64 | JPEG XL 96 px | 21.52 → 23.63 (+9.8%) | 0.0341 → 0.0395 (+15.938%) | 0.15 → 0.17 (+16.8%) | 0.00 → 0.01 |
| macOS 15 arm64 | JPEG XL 128 px | 23.13 → 25.55 (+10.4%) | 0.0454 → 0.0542 (+19.354%) | 0.15 → 0.19 (+33.5%) | 0.01 → 0.02 |
| macOS 15 arm64 | JPEG XL 256 px | 22.85 → 22.41 (-1.9%) | 0.0361 → 0.0406 (+12.709%) | 0.13 → 0.15 (+14.3%) | 0.00 → 0.00 |
| macOS 15 arm64 | JPEG XL 512 px | 23.50 → 22.16 (-5.7%) | 0.0807 → 0.0496 (-38.544%) | 0.21 → 0.17 (-18.1%) | 0.04 → 0.00 |
| macOS 15 arm64 | JPEG XL 1024 px | 29.60 → 30.02 (+1.4%) | 0.28 → 0.41 (+43.8%) | 0.40 → 0.53 (+33.3%) | 0.05 → 0.14 |
| macOS 26 arm64 | PNG 96 px | 37.88 → 37.16 (-1.9%) | 0.43 → 0.32 (-25.9%) | 0.69 → 0.57 (-18.2%) | 0.23 → 0.06 |
| macOS 26 arm64 | PNG 128 px | 37.96 → 39.15 (+3.1%) | 0.35 → 0.34 (-2.4%) | 0.61 → 0.63 (+2.7%) | 0.10 → 0.08 |
| macOS 26 arm64 | PNG 256 px | 37.93 → 37.88 (-0.1%) | 0.48 → 0.33 (-31.2%) | 0.75 → 0.70 (-6.5%) | 0.22 → 0.09 |
| macOS 26 arm64 | PNG 512 px | 38.02 → 36.21 (-4.7%) | 0.51 → 0.43 (-15.6%) | 0.81 → 0.63 (-21.6%) | 0.24 → 0.12 |
| macOS 26 arm64 | PNG 1024 px | 35.37 → 40.59 (+14.8%) | 0.48 → 0.56 (+16.8%) | 1.05 → 1.20 (+13.6%) | 0.08 → 0.11 |
| macOS 26 arm64 | HEIC 96 px | 63.77 → 67.07 (+5.2%) | 0.0179 → 0.0231 (+29.355%) | 0.0958 → 0.1436 (+49.945%) | 0.00 → 0.01 |
| macOS 26 arm64 | HEIC 128 px | 62.31 → 76.42 (+22.6%) | 0.0230 → 0.0292 (+26.913%) | 0.10 → 0.12 (+18.5%) | 0.01 → 0.01 |
| macOS 26 arm64 | HEIC 256 px | 65.56 → 75.52 (+15.2%) | 0.0179 → 0.0268 (+49.999%) | 0.11 → 0.12 (+13.6%) | 0.00 → 0.01 |
| macOS 26 arm64 | HEIC 512 px | 67.46 → 72.03 (+6.8%) | 0.0400 → 0.0490 (+22.596%) | 0.18 → 0.24 (+30.6%) | 0.02 → 0.02 |
| macOS 26 arm64 | HEIC 1024 px | 78.68 → 72.79 (-7.5%) | 0.15 → 0.15 (-2.0%) | 0.25 → 0.23 (-6.3%) | 0.10 → 0.07 |
| macOS 26 arm64 | AVIF 96 px | 102.62 → 96.26 (-6.2%) | 105.44 → 95.89 (-9.1%) | 112.74 → 103.49 (-8.2%) | 12.86 → 3.98 |
| macOS 26 arm64 | AVIF 128 px | 102.28 → 106.21 (+3.8%) | 103.49 → 98.35 (-5.0%) | 113.36 → 105.68 (-6.8%) | 10.39 → 7.95 |
| macOS 26 arm64 | AVIF 256 px | 107.87 → 105.16 (-2.5%) | 105.86 → 97.32 (-8.1%) | 112.72 → 104.97 (-6.9%) | 13.32 → 3.84 |
| macOS 26 arm64 | AVIF 512 px | 103.00 → 97.39 (-5.5%) | 104.59 → 97.90 (-6.4%) | 112.44 → 102.84 (-8.5%) | 8.71 → 3.44 |
| macOS 26 arm64 | AVIF 1024 px | 108.39 → 102.23 (-5.7%) | 113.88 → 108.00 (-5.2%) | 120.56 → 113.52 (-5.8%) | 15.63 → 14.89 |
| macOS 26 arm64 | JPEG XL 96 px | 18.06 → 17.44 (-3.4%) | 0.0416 → 0.0397 (-4.553%) | 0.14 → 0.13 (-3.9%) | 0.00 → 0.00 |
| macOS 26 arm64 | JPEG XL 128 px | 19.37 → 17.79 (-8.1%) | 0.0607 → 0.0415 (-31.669%) | 0.14 → 0.14 (-2.1%) | 0.03 → 0.01 |
| macOS 26 arm64 | JPEG XL 256 px | 21.41 → 22.54 (+5.3%) | 0.0403 → 0.0385 (-4.368%) | 0.15 → 0.15 (+3.6%) | 0.00 → 0.00 |
| macOS 26 arm64 | JPEG XL 512 px | 17.88 → 21.15 (+18.3%) | 0.0648 → 0.0598 (-7.808%) | 0.20 → 0.22 (+12.5%) | 0.01 → 0.00 |
| macOS 26 arm64 | JPEG XL 1024 px | 26.10 → 23.72 (-9.1%) | 0.18 → 0.23 (+25.6%) | 0.56 → 0.58 (+4.0%) | 0.05 → 0.14 |

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. Throughput is in GPix/s. Both versions report the recorded rate directly in this unit. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 50.35 → 50.53 (+0.3%) | 50.51 → 55.15 (+9.2%) | 0.12 → 0.01 | 0.238310 → 0.237506 (-0.3%) |
| JPEG 24 MP progressive | 194.32 → 193.51 (-0.4%) | 199.28 → 204.70 (+2.7%) | 0.53 → 0.16 | 0.123506 → 0.124027 (+0.4%) |
| JPEG 48 MP baseline | 115.33 → 115.09 (-0.2%) | 118.99 → 123.61 (+3.9%) | 0.04 → 0.38 | 0.416204 → 0.417080 (+0.2%) |
| PNG 4 MP RGB | 10.56 → 10.85 (+2.7%) | 10.61 → 11.36 (+7.2%) | 0.02 → 0.01 | 0.378807 → 0.368802 (-2.6%) |
| PNG 12 MP RGBA | 58.51 → 59.18 (+1.2%) | 60.03 → 61.67 (+2.7%) | 0.50 → 0.15 | 0.205114 → 0.202758 (-1.1%) |
| WebP 4 MP lossless | 2.73 → 2.74 (+0.6%) | 2.77 → 2.78 (+0.4%) | 0.02 → 0.02 | 1.467559 → 1.458509 (-0.6%) |
| WebP 12 MP lossy | 111.85 → 111.96 (+0.1%) | 120.10 → 113.99 (-5.1%) | 0.05 → 0.48 | 0.107290 → 0.107186 (-0.1%) |
| HEIC 12 MP 8-bit | 98.52 → 90.73 (-7.9%) | 102.18 → 94.47 (-7.5%) | 8.47 → 0.30 | 0.122714 → 0.132259 (+7.8%) |
| HEIC 48 MP 10-bit | 426.71 → 395.69 (-7.3%) | 430.51 → 399.61 (-7.2%) | 34.65 → 2.73 | 0.113235 → 0.121314 (+7.1%) |
| AVIF 4 MP 8-bit | 172.90 → 169.68 (-1.9%) | 179.82 → 171.98 (-4.4%) | 1.53 → 0.63 | 0.023136 → 0.023574 (+1.9%) |
| AVIF 12 MP 10-bit | 351.17 → 342.10 (-2.6%) | 389.18 → 348.41 (-10.5%) | 1.58 → 2.31 | 0.034172 → 0.035079 (+2.7%) |
| JPEG XL 12 MP lossy | 28.16 → 28.13 (-0.1%) | 28.36 → 28.34 (-0.1%) | 0.09 → 0.16 | 0.426187 → 0.426667 (+0.1%) |
| JPEG XL 24 MP lossless | 74.67 → 72.00 (-3.6%) | 79.03 → 76.70 (-2.9%) | 0.34 → 1.51 | 0.321403 → 0.333470 (+3.8%) |
| BMP 12 MP | 7.80 → 7.82 (+0.4%) | 7.87 → 8.63 (+9.7%) | 0.01 → 0.02 | 1.539144 → 1.533751 (-0.4%) |
| BMP 48 MP | 30.20 → 30.27 (+0.2%) | 31.48 → 30.55 (-3.0%) | 0.04 → 0.11 | 1.589338 → 1.585895 (-0.2%) |
| JPEG 256 px | 16.98 → 17.05 (+0.4%) | 17.12 → 17.15 (+0.2%) | 0.14 → 0.01 | 0.002895 → 0.002884 (-0.4%) |
| PNG 256 px | 45.47 → 45.25 (-0.5%) | 45.74 → 45.50 (-0.5%) | 0.15 → 0.03 | 0.001081 → 0.001086 (+0.5%) |
| WebP 256 px | 116.88 → 116.15 (-0.6%) | 124.51 → 120.19 (-3.5%) | 0.50 → 0.04 | 0.000421 → 0.000423 (+0.6%) |
| HEIC 256 px | 102.73 → 95.52 (-7.0%) | 103.74 → 97.81 (-5.7%) | 5.04 → 1.38 | 0.000480 → 0.000515 (+7.3%) |
| AVIF 256 px | 173.47 → 172.37 (-0.6%) | 177.63 → 181.83 (+2.4%) | 0.93 → 1.48 | 0.000378 → 0.000380 (+0.6%) |
| JPEG XL 256 px | 32.35 → 32.52 (+0.5%) | 32.56 → 34.77 (+6.8%) | 0.35 → 0.21 | 0.001519 → 0.001512 (-0.5%) |
| GIF 256 px | 1.58 → 1.57 (-0.9%) | 1.64 → 1.61 (-2.0%) | 0.02 → 0.01 | 0.031063 → 0.031356 (+0.9%) |
| Animated WebP 256 px | 7.15 → 7.08 (-0.9%) | 7.44 → 7.37 (-1.0%) | 0.01 → 0.02 | 0.005157 → 0.005203 (+0.9%) |
| APNG 256 px | 7.45 → 7.71 (+3.5%) | 7.62 → 7.95 (+4.4%) | 0.02 → 0.24 | 0.004945 → 0.004783 (-3.3%) |
| BMP 256 px | 7.75 → 7.59 (-2.1%) | 8.04 → 8.04 (-0.0%) | 0.01 → 0.06 | 0.006341 → 0.006478 (+2.2%) |
| GIF 800 x 600 | 2.12 → 2.11 (-0.5%) | 2.21 → 2.21 (+0.0%) | 0.01 → 0.04 | 2.720543 → 2.735441 (+0.5%) |
| Animated WebP 1080p | 8.06 → 8.08 (+0.1%) | 8.17 → 8.28 (+1.4%) | 0.07 → 0.06 | 3.085811 → 3.081164 (-0.2%) |
| APNG 1080p | 23.47 → 21.73 (-7.4%) | 23.92 → 24.95 (+4.3%) | 0.02 → 0.07 | 1.060166 → 1.145343 (+8.0%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 52.35 → 52.42 (+0.1%) | 52.63 → 52.57 (-0.1%) | 0.00 → 0.04 | 0.229209 → 0.228938 (-0.1%) |
| JPEG 24 MP progressive | 136.22 → 135.87 (-0.3%) | 137.01 → 138.29 (+0.9%) | 0.61 → 0.02 | 0.176186 → 0.176635 (+0.3%) |
| JPEG 48 MP baseline | 69.55 → 68.83 (-1.0%) | 70.52 → 70.52 (+0.0%) | 0.22 → 0.24 | 0.690206 → 0.697411 (+1.0%) |
| PNG 4 MP RGB | 7.89 → 7.81 (-1.1%) | 8.01 → 8.14 (+1.5%) | 0.06 → 0.07 | 0.506778 → 0.512210 (+1.1%) |
| PNG 12 MP RGBA | 48.88 → 48.49 (-0.8%) | 49.21 → 49.44 (+0.5%) | 0.85 → 0.05 | 0.245557 → 0.247492 (+0.8%) |
| WebP 4 MP lossless | 1.44 → 1.50 (+4.0%) | 1.70 → 1.54 (-9.2%) | 0.01 → 0.09 | 2.775439 → 2.679219 (-3.5%) |
| WebP 12 MP lossy | 75.02 → 74.98 (-0.1%) | 75.36 → 75.74 (+0.5%) | 0.06 → 0.06 | 0.159954 → 0.160047 (+0.1%) |
| HEIC 12 MP 8-bit | 74.21 → 73.77 (-0.6%) | 76.45 → 75.46 (-1.3%) | 0.61 → 0.09 | 0.161716 → 0.162666 (+0.6%) |
| HEIC 48 MP 10-bit | 315.11 → 309.18 (-1.9%) | 321.81 → 310.31 (-3.6%) | 3.50 → 0.37 | 0.152346 → 0.155249 (+1.9%) |
| AVIF 4 MP 8-bit | 128.60 → 129.31 (+0.6%) | 128.79 → 129.48 (+0.5%) | 0.33 → 0.56 | 0.031105 → 0.030935 (-0.5%) |
| AVIF 12 MP 10-bit | 254.80 → 254.85 (+0.0%) | 255.89 → 256.15 (+0.1%) | 0.39 → 0.51 | 0.047097 → 0.047086 (-0.0%) |
| JPEG XL 12 MP lossy | 17.78 → 17.55 (-1.3%) | 18.16 → 18.11 (-0.3%) | 0.07 → 0.04 | 0.675032 → 0.683594 (+1.3%) |
| JPEG XL 24 MP lossless | 27.12 → 27.00 (-0.4%) | 27.53 → 27.75 (+0.8%) | 0.12 → 0.35 | 0.884914 → 0.888958 (+0.5%) |
| BMP 12 MP | 5.18 → 4.55 (-12.1%) | 5.54 → 4.95 (-10.7%) | 0.47 → 0.00 | 2.337946 → 2.639164 (+12.9%) |
| BMP 48 MP | 18.64 → 18.90 (+1.4%) | 19.34 → 19.97 (+3.3%) | 0.05 → 0.27 | 2.575393 → 2.539770 (-1.4%) |
| JPEG 256 px | 16.16 → 16.58 (+2.6%) | 16.21 → 16.85 (+3.9%) | 0.01 → 0.08 | 0.003042 → 0.002964 (-2.6%) |
| PNG 256 px | 56.40 → 56.26 (-0.3%) | 56.72 → 56.57 (-0.3%) | 0.02 → 0.18 | 0.000871 → 0.000874 (+0.3%) |
| WebP 256 px | 77.97 → 77.59 (-0.5%) | 79.02 → 82.82 (+4.8%) | 0.34 → 0.18 | 0.000630 → 0.000633 (+0.5%) |
| HEIC 256 px | 81.21 → 80.48 (-0.9%) | 83.45 → 80.96 (-3.0%) | 0.18 → 0.26 | 0.000605 → 0.000611 (+0.9%) |
| AVIF 256 px | 133.28 → 133.73 (+0.3%) | 133.54 → 133.89 (+0.3%) | 0.49 → 0.27 | 0.000492 → 0.000490 (-0.3%) |
| JPEG XL 256 px | 20.49 → 19.97 (-2.5%) | 20.86 → 20.46 (-1.9%) | 0.23 → 0.01 | 0.002399 → 0.002461 (+2.6%) |
| GIF 256 px | 0.86 → 0.84 (-2.0%) | 0.92 → 0.88 (-3.6%) | 0.16 → 0.12 | 0.059037 → 0.059480 (+0.7%) |
| Animated WebP 256 px | 4.55 → 4.66 (+2.3%) | 4.63 → 4.79 (+3.5%) | 0.02 → 0.05 | 0.008097 → 0.007918 (-2.2%) |
| APNG 256 px | 7.68 → 7.76 (+1.0%) | 7.96 → 8.07 (+1.4%) | 0.08 → 0.05 | 0.004799 → 0.004751 (-1.0%) |
| BMP 256 px | 5.47 → 5.40 (-1.2%) | 5.64 → 5.59 (-0.8%) | 0.02 → 0.06 | 0.008994 → 0.009099 (+1.2%) |
| GIF 800 x 600 | 1.16 → 1.14 (-1.2%) | 1.43 → 1.22 (-14.9%) | 0.02 → 0.00 | 4.988564 → 5.048686 (+1.2%) |
| Animated WebP 1080p | 4.42 → 4.38 (-0.9%) | 4.90 → 4.85 (-1.2%) | 0.01 → 0.02 | 5.635111 → 5.685420 (+0.9%) |
| APNG 1080p | 30.57 → 20.72 (-32.2%) | 31.82 → 21.17 (-33.5%) | 2.91 → 0.21 | 0.821411 → 1.200885 (+46.2%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 46.16 → 42.90 (-7.1%) | 60.18 → 47.27 (-21.4%) | 10.74 → 9.11 | 0.277732 → 0.293023 (+5.5%) |
| JPEG 24 MP progressive | 159.64 → 136.12 (-14.7%) | 185.22 → 151.34 (-18.3%) | 25.83 → 21.71 | 0.155118 → 0.180837 (+16.6%) |
| JPEG 48 MP baseline | 89.23 → 77.05 (-13.6%) | 116.29 → 107.27 (-7.8%) | 25.82 → 20.92 | 0.586139 → 0.666503 (+13.7%) |
| PNG 4 MP RGB | 5.58 → 5.36 (-4.0%) | 5.82 → 6.00 (+3.1%) | 0.32 → 0.72 | 0.718648 → 0.758596 (+5.6%) |
| PNG 12 MP RGBA | 34.54 → 38.29 (+10.9%) | 37.93 → 44.45 (+17.2%) | 2.73 → 5.14 | 0.349636 → 0.319169 (-8.7%) |
| WebP 4 MP lossless | 1.81 → 1.93 (+6.4%) | 2.08 → 2.60 (+24.7%) | 0.13 → 0.58 | 2.216126 → 2.264322 (+2.2%) |
| WebP 12 MP lossy | 81.85 → 83.03 (+1.4%) | 86.93 → 87.96 (+1.2%) | 10.83 → 8.57 | 0.149214 → 0.146210 (-2.0%) |
| HEIC 12 MP 8-bit | 80.10 → 76.07 (-5.0%) | 85.53 → 80.58 (-5.8%) | 14.15 → 9.76 | 0.154574 → 0.160498 (+3.8%) |
| HEIC 48 MP 10-bit | 312.62 → 318.41 (+1.9%) | 356.55 → 374.15 (+4.9%) | 45.49 → 43.11 | 0.156869 → 0.153742 (-2.0%) |
| AVIF 4 MP 8-bit | 104.60 → 110.99 (+6.1%) | 110.22 → 120.19 (+9.0%) | 10.95 → 15.15 | 0.038648 → 0.036714 (-5.0%) |
| AVIF 12 MP 10-bit | 218.57 → 237.12 (+8.5%) | 250.63 → 250.10 (-0.2%) | 36.21 → 44.55 | 0.056452 → 0.052334 (-7.3%) |
| JPEG XL 12 MP lossy | 20.34 → 21.13 (+3.9%) | 23.07 → 23.54 (+2.1%) | 2.35 → 4.90 | 0.599070 → 0.597572 (-0.2%) |
| JPEG XL 24 MP lossless | 25.42 → 28.46 (+12.0%) | 28.79 → 32.53 (+13.0%) | 3.17 → 6.09 | 0.959549 → 0.883507 (-7.9%) |
| BMP 12 MP | 6.56 → 5.83 (-11.2%) | 6.88 → 6.79 (-1.2%) | 0.52 → 1.44 | 1.840539 → 2.189518 (+19.0%) |
| BMP 48 MP | 39.43 → 25.55 (-35.2%) | 70.69 → 45.61 (-35.5%) | 22.55 → 6.06 | 1.567059 → 1.974355 (+26.0%) |
| JPEG 256 px | 17.56 → 18.55 (+5.6%) | 18.85 → 22.01 (+16.8%) | 2.28 → 2.43 | 0.002840 → 0.002693 (-5.2%) |
| PNG 256 px | 31.62 → 42.20 (+33.5%) | 35.07 → 43.69 (+24.6%) | 4.92 → 6.33 | 0.001588 → 0.001194 (-24.8%) |
| WebP 256 px | 88.75 → 90.96 (+2.5%) | 96.34 → 95.92 (-0.4%) | 18.54 → 10.53 | 0.000577 → 0.000547 (-5.0%) |
| HEIC 256 px | 78.79 → 81.45 (+3.4%) | 116.23 → 85.95 (-26.1%) | 14.59 → 14.73 | 0.000642 → 0.000621 (-3.3%) |
| AVIF 256 px | 110.46 → 113.89 (+3.1%) | 125.14 → 123.14 (-1.6%) | 20.15 → 22.70 | 0.000611 → 0.000597 (-2.4%) |
| JPEG XL 256 px | 24.40 → 24.37 (-0.1%) | 28.60 → 27.84 (-2.7%) | 3.51 → 5.61 | 0.002064 → 0.002119 (+2.7%) |
| GIF 256 px | 1.52 → 0.99 (-34.9%) | 3.08 → 1.17 (-62.2%) | 1.23 → 0.33 | 0.052431 → 0.057910 (+10.5%) |
| Animated WebP 256 px | 3.28 → 3.60 (+9.6%) | 4.02 → 4.34 (+8.0%) | 0.98 → 0.58 | 0.012150 → 0.010487 (-13.7%) |
| APNG 256 px | 5.30 → 6.06 (+14.3%) | 5.79 → 6.73 (+16.2%) | 0.93 → 1.34 | 0.007162 → 0.006371 (-11.0%) |
| BMP 256 px | 3.95 → 4.36 (+10.5%) | 4.17 → 4.94 (+18.4%) | 0.84 → 1.58 | 0.013087 → 0.012902 (-1.4%) |
| GIF 800 x 600 | 1.20 → 1.21 (+0.3%) | 1.66 → 1.56 (-5.6%) | 0.27 → 0.33 | 5.050611 → 5.149114 (+2.0%) |
| Animated WebP 1080p | 7.92 → 8.90 (+12.4%) | 9.24 → 10.33 (+11.8%) | 0.99 → 2.33 | 3.199202 → 2.996470 (-6.3%) |
| APNG 1080p | 23.34 → 22.71 (-2.7%) | 26.15 → 28.65 (+9.5%) | 3.57 → 3.46 | 1.096683 → 1.125461 (+2.6%) |

### macOS 26 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 27.75 → 27.66 (-0.3%) | 29.94 → 28.80 (-3.8%) | 0.96 → 1.07 | 0.432899 → 0.434483 (+0.4%) |
| JPEG 24 MP progressive | 104.30 → 101.16 (-3.0%) | 106.05 → 105.17 (-0.8%) | 6.31 → 1.97 | 0.230930 → 0.237327 (+2.8%) |
| JPEG 48 MP baseline | 43.26 → 44.81 (+3.6%) | 52.13 → 48.77 (-6.4%) | 1.34 → 2.79 | 1.110733 → 1.075352 (-3.2%) |
| PNG 4 MP RGB | 3.65 → 3.79 (+3.7%) | 3.74 → 4.46 (+19.3%) | 0.02 → 0.27 | 1.096204 → 1.061963 (-3.1%) |
| PNG 12 MP RGBA | 28.97 → 30.88 (+6.6%) | 29.87 → 31.31 (+4.8%) | 0.05 → 1.42 | 0.414192 → 0.389453 (-6.0%) |
| WebP 4 MP lossless | 0.35 → 0.38 (+10.3%) | 0.37 → 0.46 (+24.7%) | 0.03 → 0.03 | 11.655703 → 10.565515 (-9.4%) |
| WebP 12 MP lossy | 66.04 → 66.21 (+0.3%) | 67.61 → 82.73 (+22.4%) | 2.36 → 2.62 | 0.181942 → 0.181523 (-0.2%) |
| HEIC 12 MP 8-bit | 53.05 → 62.50 (+17.8%) | 57.84 → 65.31 (+12.9%) | 3.13 → 20.96 | 0.226979 → 0.208951 (-7.9%) |
| HEIC 48 MP 10-bit | 223.71 → 209.62 (-6.3%) | 246.04 → 221.13 (-10.1%) | 17.51 → 5.08 | 0.215856 → 0.229115 (+6.1%) |
| AVIF 4 MP 8-bit | 94.12 → 95.00 (+0.9%) | 106.77 → 99.48 (-6.8%) | 3.41 → 7.94 | 0.042557 → 0.042380 (-0.4%) |
| AVIF 12 MP 10-bit | 170.66 → 171.42 (+0.4%) | 180.12 → 192.23 (+6.7%) | 10.95 → 8.73 | 0.070602 → 0.070180 (-0.6%) |
| JPEG XL 12 MP lossy | 14.90 → 13.67 (-8.3%) | 17.13 → 14.62 (-14.6%) | 1.59 → 0.44 | 0.814349 → 0.878805 (+7.9%) |
| JPEG XL 24 MP lossless | 18.49 → 16.92 (-8.4%) | 19.54 → 17.36 (-11.2%) | 2.21 → 0.65 | 1.316428 → 1.420088 (+7.9%) |
| BMP 12 MP | 2.95 → 2.54 (-13.8%) | 3.21 → 2.93 (-8.8%) | 0.52 → 0.08 | 4.191067 → 4.727732 (+12.8%) |
| BMP 48 MP | 10.71 → 9.97 (-6.9%) | 11.87 → 10.47 (-11.8%) | 1.30 → 0.29 | 4.547660 → 4.816768 (+5.9%) |
| JPEG 256 px | 17.40 → 16.46 (-5.4%) | 18.55 → 17.58 (-5.2%) | 1.62 → 0.28 | 0.002848 → 0.002986 (+4.9%) |
| PNG 256 px | 29.85 → 30.75 (+3.0%) | 32.20 → 31.77 (-1.4%) | 0.98 → 1.17 | 0.001648 → 0.001601 (-2.9%) |
| WebP 256 px | 67.35 → 66.93 (-0.6%) | 69.38 → 69.61 (+0.3%) | 1.87 → 1.99 | 0.000730 → 0.000735 (+0.6%) |
| HEIC 256 px | 51.70 → 51.58 (-0.2%) | 52.52 → 52.38 (-0.3%) | 1.72 → 1.32 | 0.000952 → 0.000954 (+0.2%) |
| AVIF 256 px | 93.52 → 95.77 (+2.4%) | 95.25 → 100.07 (+5.1%) | 3.80 → 4.14 | 0.000702 → 0.000686 (-2.3%) |
| JPEG XL 256 px | 15.76 → 15.55 (-1.4%) | 16.63 → 16.08 (-3.3%) | 1.04 → 0.63 | 0.003131 → 0.003167 (+1.1%) |
| GIF 256 px | 0.44 → 0.40 (-9.2%) | 0.52 → 0.42 (-18.2%) | 0.07 → 0.06 | 0.114451 → 0.125245 (+9.4%) |
| Animated WebP 256 px | 1.51 → 1.46 (-3.7%) | 1.57 → 1.52 (-2.9%) | 0.10 → 0.10 | 0.024457 → 0.025422 (+3.9%) |
| APNG 256 px | 4.06 → 4.10 (+1.0%) | 4.18 → 4.23 (+1.2%) | 0.15 → 0.13 | 0.009086 → 0.008992 (-1.0%) |
| BMP 256 px | 2.99 → 3.12 (+4.5%) | 3.08 → 3.28 (+6.7%) | 0.13 → 0.21 | 0.016489 → 0.015822 (-4.0%) |
| GIF 800 x 600 | 0.77 → 0.80 (+4.9%) | 0.89 → 0.90 (+1.4%) | 0.06 → 0.07 | 7.567556 → 7.227783 (-4.5%) |
| Animated WebP 1080p | 3.41 → 3.29 (-3.6%) | 4.14 → 4.07 (-1.7%) | 0.35 → 0.26 | 7.367937 → 7.614588 (+3.3%) |
| APNG 1080p | 15.14 → 14.07 (-7.1%) | 16.49 → 16.26 (-1.3%) | 0.25 → 1.10 | 1.643491 → 1.778775 (+8.2%) |

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.5.6) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52487358179)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.5.5 and skipped the update from 1.5.6.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.5.6-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.6/ClassicPhotoViewer-1.5.6-Windows-ARM64-source.zip) | 1842643 | `431aaa1a641b2e8c1f097e8487d4eb9e0d2e9bf86b86a4d567c46cb51572f70c` |
| [ClassicPhotoViewer-1.5.6-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.6/ClassicPhotoViewer-1.5.6-Windows-x64-AMD64-source.zip) | 1843628 | `b70b1871678cb94183b3e3d878c05433a7df1c95bd2eb37f54efcd77517eef1c` |
| [ClassicPhotoViewer-1.5.6-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.6/ClassicPhotoViewer-1.5.6-macOS-Apple-silicon-arm64-source.zip) | 1692531 | `a29fa5f6574c3212371810f8e46a1ba61776b1f3a779128744620a0b5e1d1031` |
| [ClassicPhotoViewer-1.5.6-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.6/ClassicPhotoViewer-1.5.6-macOS-Apple-silicon-arm64.pkg) | 6013029 | `36aaec11ddb3237add7c6b7d1eb25924fd593f932fa509f074daef9b6cbf6d68` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.6/ClassicPhotoViewerSetup-arm64.exe) | 13075456 | `6d65904b4000daada15c46d273f15bd41318dd2616d0017b4a8ecfa2468c37b7` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.6/ClassicPhotoViewerSetup.exe) | 13761536 | `15dac283e91d279b2aede20b1ceb8f57f8a4b0021f54cb2ee3be85c832f966fc` |
