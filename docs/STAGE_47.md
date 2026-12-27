# Stage 47 · Classic Photo Viewer UI 1.4.2

[Development revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/d6796f669dfe6a465d7d178886819db71a98fd82980429c9854121871786a26a) · [Production source](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/f91085f66ad63497c5348396909b5e8d5e1449b9d1db52556f6b7d03a61fbc5c) · [Reference 1.4.1](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.4.1) · [Roadmap](ROADMAP_AFTER_1.4.0.md)

[Native matrix](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52099814014) · [Apple silicon on macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52099813994) · [First display](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52099813991) · [Standalone Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52099813988)

## Results at a glance

All 1,174 registered test executions passed across six configurations. All 2,736 pinned inputs matched the expected outcomes. The additional AVIF suite exposed five remaining problem cases. All 27 JPEG XL conformance files in the additional suite opened with thumbnails.

The four format columns show mean per-run median decode time in milliseconds for 1.4.1 → 1.4.2. Lower is better. The last column is the percentage change in overall CPV-2 points. Higher is better.

| Host | AVIF 4 MP | AVIF 12 MP | JPEG XL 12 MP | JPEG XL 24 MP | CPV-2 overall |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 305.29 → 226.69 (-25.7%) | 1064.13 → 482.43 (-54.7%) | 259.41 → 247.07 (-4.8%) | 573.32 → 537.24 (-6.3%) | +8.0% |
| Windows ARM64 | 201.79 → 174.04 (-13.8%) | 649.89 → 328.15 (-49.5%) | 166.87 → 166.60 (-0.2%) | 305.92 → 303.49 (-0.8%) | +7.4% |
| macOS 26 arm64 | 125.62 → 133.69 (+6.4%) | 416.06 → 245.44 (-41.0%) | 113.94 → 125.19 (+9.9%) | 306.95 → 346.46 (+12.9%) | +1.9% |
| macOS 15 arm64 | 135.55 → 114.45 (-15.6%) | 434.20 → 216.46 (-50.1%) | 133.93 → 116.18 (-13.3%) | 348.83 → 303.61 (-13.0%) | +3.5% |

The clearest improvement was the 12 MP 10-bit AVIF. In a separate test that included the Apple viewer’s file access, the first open fell from 465.66 to 316.12 ms on macOS 15 and from 483.31 to 280.64 ms on macOS 26. The summed first-open time of 15 photos fell by 11.14% and 12.11% respectively. Repeat opens may hit the viewer cache.

The time from an open request to the first AppKit display fell by 16.98% and 10.65% across the same set. Counting from application entry gave a 10.43% reduction on macOS 15 and a 0.73% increase on macOS 26. These totals are sums of per-file medians. They are distinct from a single photo’s latency.

Results were mixed for JPEG XL. On macOS 26 the two in-memory decodes took 9.9% and 12.9% longer, despite first file opens being 1.4% and 1.3% faster. The first two CPV-2 runs there averaged a 13.6% overall drop. Including the opposite order brought the four-run overall difference to +1.9%. Load and run order on shared machines are material sources of variation. The release uses all four runs. The animation score fell 5.9% on macOS 15 and 2.3% on macOS 26. Peak memory was slightly higher on both Macs.

Across the five file thumbnail sizes, summed AVIF repeat medians fell by 12.3% on macOS 15 and 15.3% on macOS 26. The JPEG XL totals rose 2.1% on macOS 15 and fell 2.2% on macOS 26. Both formats improved at 256 px on both hosts.

### macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.4.1 → 1.4.2. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 26 | 2136.1 → 1877.5 (-12.11%) | 871.8 → 790.9 (-9.28%) | 489.0 → 458.4 (-6.25%) | 2489.8 → 2408.5 (-3.26%) |
| macOS 15 | 2140.0 → 1901.6 (-11.14%) | 986.2 → 959.1 (-2.75%) | 516.5 → 503.7 (-2.47%) | 2645.9 → 2602.8 (-1.63%) |

## What changed

### AVIF

* Select the requested AV1 operating point and spatial layer in supported scalable items. Check layer boundaries, frame geometry and the timing fields before using the selected picture. Account for hidden key frames, the refresh on display of a hidden key, invalid repeat displays and intra-only and switch frames.
* Use separate decode positions for colour and alpha. Split presentation intervals at changes to either track, including a still colour picture with an animated mask. Handle supported composition time offsets and premultiplied colour. The two tracks must cover the same interval.
* When a sequence lacks `pitm`, allow a single unambiguous visible AV1 item to provide the primary image. This also enables the thumbnail. It does not establish that every later sample can be decoded.
* Avoid plane copies and inactive filter passes where the selected AV1 filters cannot change pixels. Allow bounded parallel work on independent tiles. Keep the entropy and reference checks in place.

### JPEG XL

* Keep encoded XYB reference data and extra channels through VarDCT and modular patch composition. Read earlier references before publishing a frame that reuses their slot. Support nested patches, masks and both blending orders. Preserve fractional values through supported deep modular RGB and alpha layer stacks before display conversion.
* Permit progressive presentation on more inputs, including supported low-frequency refinements and alpha channels, up to the 16 Mi-pixel eligibility threshold. Reconstruct dependencies for the final pass. Larger or ineligible images use the full decode path.
* Use a short prefix lookup for canonical Huffman codes. Long codes and the final bits of a stream still use the bounded reader.

### Apple silicon and JPEG

* Apple silicon uses system dispatch workers for native C++ parallel loops. Baseline JPEG can overlap coefficient decoding with block reconstruction on a bounded worker, using two 512-block buffers. The first experiment regressed 48 MP request-to-display time by 21.27% on macOS 15 and 19.69% on macOS 26. The shipped pipeline therefore applies only to eligible scans between 2 and 16 Mi-pixels. [Initial experiment](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52096061252)
* Detect immediate end-of-block symbols to avoid scanning another 63 zero coefficients. An intermediate build changed tie rounding on half- and quarter-scale JPEG thumbnails. A new grayscale test reproduced that problem. These two scales retain the original basis averaging. The shortcut applies to full scale and one-eighth scale only.
* Both benchmark suites are unchanged. CPV-2 remains the default. The package contains project-owned native C++ codecs. External tools used for test generation and reference measurements stay outside the application and thumbnail extension.

## Image and playback checks

### Public AVIF and JPEG XL

The [additional sample results](stage47-public.jsonl) include source URLs and SHA-256. The AVIF files come from AOMediaCodec test data and the JPEG XL inputs come from the conformance collection. These collections include intentionally unusual or invalid files. The `main` field indicates overlap with the 2,736-file regression corpus.

| Collection | Files | Display | 256 px thumbnail | Playback and refinement |
| --- | ---: | ---: | ---: | --- |
| AVIF without the `avis` brand | 70 | 68 | 68 | Still images |
| AVIF with the `avis` brand | 9 | 8 | 8 | 6 complete sequences, 73 presentations |
| JPEG XL conformance | 27 | 27 | 27 | 3 animations with 144 frames, 1 progressive final, 23 other stills |

There are 17 overlapping AVIF inputs and 19 overlapping JPEG XL inputs. Across these two sets the distinct counts are 162 AVIF and 108 JPEG XL. The popular-format targets of 1,000 real images and 500 animations per family remain open. The file counts are compatibility observations on these collections. They do not measure coverage of all valid files.

[Playback probe](../tools/stage47_playback.cpp) compares frame pixels, geometry and timing against serial full decoding. The AVIF check also verifies loop boundaries and advancement. The JPEG XL check compares the last progressive image with a full decode. On the 100 JPEG XL files in the main corpus, 91 succeeded, including eight animations with 176 frames and two progressive finals. Nine files were rejected by both CPV and the independent libjxl 0.13.0 test decoder. This agreement alone does not prove that every rejected file is invalid.

All twelve generated JPEG XL files matched the serial decode, including five that took the progressive path. The generated set includes RGB and RGBA gradients and edges, progressive AC and DC passes, modular lossless streams and patch options. [JPEG XL regression tests](../tests/stage47_jxl_tests.cpp) exercise masked patches, reference reuse, deep layers and prefix tails.

[AVIF regression tests](../tests/thumbnail_avif_tests.cpp) exercise hidden keys, scalable selection, separate colour and opacity timelines, composition offsets, primary selection and thumbnails. The generated AVIF runs cover 100 independent, 100 predictive grayscale and 100 predictive colour sequences, nine additional tile, film grain and adaptive quantisation cases, a 72-frame streaming case, frame IDs and error resilience.

### Pixel comparisons

The [400-file results](stage47-pixels.jsonl) use the SHA-256 keys from the [main manifest](../tests/compatibility_corpus.jsonl). The six columns within each array are display, 96, 128, 256, 512 and 1,024 px. Each fingerprint is a rolling unsigned 64-bit BGRA checksum with multiplier 131. A dash marks a rejected operation. [The probe](../tools/stage42_replay.cpp) also compares the new in-memory and seekable-stream thumbnails byte for byte with `--compare-memory`. The two input paths must agree on failed operations too.

Compared with 1.4.1, 398 of the 400 sets of geometry and fingerprints were identical. The two changed images are the weighted JPEG XL patch case and a 10-bit layered JPEG XL with orientation 7. Both were checked against independent output. All 2,000 thumbnail requests agreed between in-memory and seekable paths, including matching rejections. The 100 AVIF files produced all five sizes. Nine JPEG XL cases were rejected. Of 200 JPEG files, `hopper_bad_exif.jpg` retained a thumbnail even though the full decode failed and `speed_bench_prog_v_sampling.jpg` retained the two large-thumbnail failures at 512 and 1,024 px.

Two independent checks used libjxl 0.13.0 in the test environment. For `weighted_patch_modes.jxl`, 1.4.1 differed in 16 alpha values. All 2,240 output channels now match the rounded, clipped reference. For the 1,024 × 1,024 12-bit `blendmodes` image, 41,565 of 4,194,304 channels differed by one level after mapping 0–4095 to 0–255. No channel differed by more than one level.

For an additional comparison, djxl 0.11.2 exported floating point arrays, clipped and rounded only at display. The two-layer 10-bit `sunset_logo.jxl` now matches all 5,122,656 display channels. Version 1.4.1 rounded via a 10-bit intermediate and differed by one level in 61,451 channels. With `blendmodes` the floating point comparison differs by one in 18 channels. Reference releases disagree on the 16 alpha values of the two-alpha weighted patch test. CPV 1.4.1 matches the earlier 0.11.2 first alpha result and 1.4.2 matches the newer 0.13.0 RGBA result.

### Known AVIF limitations

* `Chimera-AV1-10bit-480x270.avif` now opens and provides a thumbnail. Playback reaches 17 of 95 frames. A dependent hidden picture in sample 18 fails tile entropy validation. In the 17 ungrained 10-bit frames compared against an independent decode, luma matched and a small number of chroma samples differed. This file remains an open inter-prediction case.
* `animated_alpha_sample_without_shown_frame` opens but a later alpha sample supplies no displayable frame. The viewer does not fabricate a mask.
* Two shared colour and opacity grid cases fail auxiliary validation. `poc_b_506387278` fails the direct-frame order and count check. Its first picture is readable with an independent decoder.
* More complex prediction chains, layer combinations, colour profiles, unusual channel layouts and damaged data remain subject to format and resource limits. A matching serial result establishes consistency of two native paths. Only the explicitly listed external comparisons establish agreement with an independent decoder.

## Full replay and additional suites

The native viewer and thumbnail probes processed 35,712,662,275 bytes on Linux x64. Each of the 2,736 files was verified by size and SHA-256. Results use the [compatibility manifest](../tests/compatibility_corpus.jsonl), [recorded updates](../tests/compatibility_updates.json) and [AVIF replay baseline](../tests/p51_public_replay.csv). See [counts by group](stage47-replay.json). An expected result can include a rejection, a partial image or a poster.

* 2,718 viewer results and 2,718 thumbnails were readable. Viewer results include 25 partial decodes, 4 base layers, 0 previews and 2 posters. Animated groups cover 12,123 presentations.
* The additional 273-file replay matched 257 readable inputs and 16 expected rejections. All 1,002 Internet cases matched at five sizes, with 979 readable results including partial images and posters.
* All 300 WebP animations passed with 17,403 frames. The separate 13-file YTLR set passed with 337 frames across the animations. The supplementary sets overlap the main suite and are counted separately.
* The AVIF, JPEG XL and WebP supplementary runs exercised the same codec revisions as the release. A final adjustment isolated to JPEG rounding was followed by a fresh six-configuration matrix, 2,736-file replay, five-size and pixel comparisons.
* On the installed platforms, regression included the earlier HEIF sequence checks and five thumbnail sizes. Windows checks covered the diagnostic UI, shell component, native binaries and CPV-3. Apple checks included AppKit, the Quick Look extension, the source-only build and installer payload.

## Scope of the measurements

These are hosted machines. They do not substitute for Snapdragon and Apple silicon device coverage across generations, physical HDR testing, hardware performance counters, large interactive folder navigation or measurements of Finder and Explorer cache hits. There was no interactive install, upgrade, default-app change or removal on personal devices. The Windows installers lack a publisher signature. The Mac app has an ad-hoc signature and the package has no Developer ID signature or notarisation.

[Machine-readable benchmark results](stage47-performance.json) include the host summaries, per-case statistics and Apple file thumbnail measurements. The GitHub Actions runs above retain the original logs and time-limited artifacts.

## Time to first display across all 15 still images

The [test entry point](../tools/stage45_paint.cpp) invokes the original viewer’s AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The [test builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52099813991) use a disposable checkout. The release app contains no timing entry point. Each file runs in eight fresh processes, alternating old, new, new, old and the reverse. Each cell is the median of four timings in ms per build. Tests use the CPV-2 files on disk with filesystem caching. The first column starts at the C++ entry point, excluding earlier loader work. The second starts at the open request. Both stop when AppKit’s display call returns. Compositor and monitor latency are outside the measurement.

### Full set on macOS 26 arm64

| Input | Entry to display | Open request to display |
| --- | ---: | ---: |
| JPEG 12 MP baseline | 529.52 → 530.25 (+0.14%) | 223.71 → 206.77 (-7.57%) |
| JPEG 24 MP progressive | 870.18 → 675.47 (-22.38%) | 483.09 → 349.43 (-27.67%) |
| JPEG 48 MP baseline | 1351.32 → 1506.32 (+11.47%) | 504.94 → 481.63 (-4.62%) |
| PNG 4 MP RGB | 452.61 → 435.26 (-3.83%) | 103.74 → 108.97 (+5.04%) |
| PNG 12 MP RGBA | 604.96 → 670.19 (+10.78%) | 256.11 → 249.12 (-2.73%) |
| WebP 4 MP lossless | 496.03 → 484.75 (-2.27%) | 117.09 → 132.94 (+13.54%) |
| WebP 12 MP lossy | 789.70 → 994.98 (+25.99%) | 467.66 → 427.04 (-8.69%) |
| HEIC 12 MP 8-bit | 876.23 → 795.14 (-9.25%) | 418.44 → 395.55 (-5.47%) |
| HEIC 48 MP 10-bit | 2672.02 → 3324.14 (+24.41%) | 1529.60 → 1544.84 (+1.00%) |
| AVIF 4 MP 8-bit | 730.42 → 619.35 (-15.21%) | 390.74 → 326.46 (-16.45%) |
| AVIF 12 MP 10-bit | 1225.12 → 955.91 (-21.97%) | 991.32 → 571.83 (-42.32%) |
| JPEG XL 12 MP lossy | 550.11 → 600.42 (+9.14%) | 340.29 → 353.68 (+3.94%) |
| JPEG XL 24 MP lossless | 850.10 → 972.82 (+14.43%) | 605.71 → 630.61 (+4.11%) |
| GIF 800 x 600 | 467.86 → 434.70 (-7.09%) | 91.67 → 75.41 (-17.73%) |
| BMP 12 MP | 631.92 → 589.48 (-6.72%) | 172.33 → 181.65 (+5.41%) |
| BMP 48 MP | 1597.12 → 1176.08 (-26.36%) | 465.54 → 356.72 (-23.38%) |
| **Sum of 15 still-image medians** | 14227.35 → 14330.54 (+0.73%) | 7070.31 → 6317.23 (-10.65%) |

### Full set on macOS 15 arm64

| Input | Entry to display | Open request to display |
| --- | ---: | ---: |
| JPEG 12 MP baseline | 211.04 → 177.58 (-15.86%) | 100.72 → 70.73 (-29.78%) |
| JPEG 24 MP progressive | 399.52 → 427.91 (+7.11%) | 264.88 → 256.24 (-3.26%) |
| JPEG 48 MP baseline | 360.19 → 278.98 (-22.55%) | 229.37 → 154.97 (-32.44%) |
| PNG 4 MP RGB | 160.68 → 166.21 (+3.44%) | 39.33 → 37.56 (-4.50%) |
| PNG 12 MP RGBA | 284.74 → 316.57 (+11.18%) | 133.43 → 137.21 (+2.84%) |
| WebP 4 MP lossless | 230.90 → 233.90 (+1.30%) | 56.29 → 54.70 (-2.82%) |
| WebP 12 MP lossy | 399.23 → 440.65 (+10.38%) | 230.18 → 261.60 (+13.65%) |
| HEIC 12 MP 8-bit | 432.89 → 452.64 (+4.56%) | 283.14 → 282.09 (-0.37%) |
| HEIC 48 MP 10-bit | 1424.03 → 1486.82 (+4.41%) | 1221.01 → 1261.15 (+3.29%) |
| AVIF 4 MP 8-bit | 548.46 → 551.64 (+0.58%) | 358.87 → 335.16 (-6.61%) |
| AVIF 12 MP 10-bit | 1580.95 → 893.74 (-43.47%) | 1396.91 → 673.84 (-51.76%) |
| JPEG XL 12 MP lossy | 462.83 → 474.68 (+2.56%) | 289.91 → 297.32 (+2.56%) |
| JPEG XL 24 MP lossless | 764.49 → 614.94 (-19.56%) | 508.34 → 433.00 (-14.82%) |
| GIF 800 x 600 | 234.45 → 243.08 (+3.68%) | 49.58 → 60.44 (+21.90%) |
| BMP 12 MP | 213.75 → 197.62 (-7.55%) | 60.80 → 47.50 (-21.88%) |
| BMP 48 MP | 319.85 → 267.11 (-16.49%) | 153.07 → 118.62 (-22.50%) |
| **Sum of 15 still-image medians** | 7793.54 → 6980.98 (-10.43%) | 5326.24 → 4421.69 (-16.98%) |

## Opening files through the Apple viewer

The [file probe](../tools/stage25_mac_io.cpp) opens each input through the viewer’s native Media constructor. Each case ran in both orders, one alternating group per input. This is a different measurement from decoding the entire in-memory CPV-2 suite or starting the viewer and drawing through AppKit. Times are in ms. SD is the population standard deviation across four run medians. The repeated p95 is the mean of the slowest of five opens in each run.

### macOS 15 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 66.67 → 61.68 (-7.5%) | 0.47 → 0.46 (-2.0%) | 0.61 → 0.86 (+40.5%) | 0.03 → 0.03 |
| JPEG 24 MP progressive | 169.69 → 156.21 (-7.9%) | 145.16 → 150.39 (+3.6%) | 155.45 → 170.90 (+9.9%) | 8.05 → 10.17 |
| JPEG 48 MP baseline | 118.48 → 62.60 (-47.2%) | 109.00 → 70.91 (-34.9%) | 132.09 → 81.93 (-38.0%) | 5.85 → 6.73 |
| PNG 4 MP RGB | 13.25 → 12.77 (-3.6%) | 0.08 → 0.06 (-21.7%) | 0.14 → 0.11 (-20.5%) | 0.02 → 0.00 |
| PNG 12 MP RGBA | 50.67 → 56.13 (+10.8%) | 0.87 → 0.91 (+4.1%) | 1.51 → 1.36 (-10.3%) | 0.22 → 0.20 |
| WebP 4 MP lossless | 11.78 → 7.97 (-32.4%) | 0.20 → 0.12 (-39.2%) | 0.32 → 0.25 (-22.1%) | 0.09 → 0.01 |
| WebP 12 MP lossy | 100.66 → 97.71 (-2.9%) | 0.20 → 0.21 (+4.5%) | 0.34 → 0.34 (-0.2%) | 0.04 → 0.06 |
| HEIC 12 MP 8-bit | 109.80 → 111.59 (+1.6%) | 0.10 → 0.08 (-18.9%) | 0.13 → 0.11 (-11.6%) | 0.03 → 0.01 |
| HEIC 48 MP 10-bit | 368.95 → 363.74 (-1.4%) | 357.31 → 357.09 (-0.1%) | 384.69 → 401.58 (+4.4%) | 11.42 → 13.86 |
| AVIF 4 MP 8-bit | 128.45 → 125.61 (-2.2%) | 0.05 → 0.09 (+75.3%) | 0.09 → 0.15 (+59.5%) | 0.01 → 0.03 |
| AVIF 12 MP 10-bit | 465.66 → 316.12 (-32.1%) | 0.19 → 0.19 (+0.3%) | 0.41 → 0.34 (-15.7%) | 0.05 → 0.05 |
| JPEG XL 12 MP lossy | 122.53 → 109.39 (-10.7%) | 0.14 → 0.14 (+2.1%) | 0.26 → 0.22 (-16.9%) | 0.05 → 0.04 |
| JPEG XL 24 MP lossless | 315.30 → 308.25 (-2.2%) | 301.36 → 303.99 (+0.9%) | 331.90 → 364.82 (+9.9%) | 21.55 → 51.14 |
| BMP 12 MP | 19.40 → 26.29 (+35.5%) | 14.54 → 15.35 (+5.5%) | 15.33 → 16.98 (+10.7%) | 0.58 → 1.15 |
| BMP 48 MP | 78.69 → 85.58 (+8.7%) | 56.56 → 59.14 (+4.5%) | 62.86 → 63.43 (+0.9%) | 4.15 → 10.43 |

### macOS 26 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 58.57 → 71.99 (+22.9%) | 0.32 → 0.37 (+16.2%) | 0.48 → 0.70 (+46.7%) | 0.01 → 0.02 |
| JPEG 24 MP progressive | 150.87 → 139.07 (-7.8%) | 120.34 → 121.22 (+0.7%) | 128.17 → 141.54 (+10.4%) | 14.37 → 18.24 |
| JPEG 48 MP baseline | 108.35 → 75.10 (-30.7%) | 82.83 → 50.38 (-39.2%) | 115.07 → 57.59 (-49.9%) | 9.25 → 7.89 |
| PNG 4 MP RGB | 18.83 → 18.41 (-2.2%) | 0.08 → 0.09 (+13.7%) | 0.11 → 0.11 (+4.9%) | 0.02 → 0.01 |
| PNG 12 MP RGBA | 46.37 → 51.49 (+11.0%) | 0.47 → 0.47 (+0.5%) | 0.72 → 0.68 (-4.9%) | 0.02 → 0.02 |
| WebP 4 MP lossless | 12.07 → 11.67 (-3.3%) | 0.16 → 0.14 (-9.0%) | 0.26 → 0.25 (-5.0%) | 0.02 → 0.02 |
| WebP 12 MP lossy | 94.20 → 98.33 (+4.4%) | 0.16 → 0.18 (+11.6%) | 0.23 → 0.19 (-17.7%) | 0.01 → 0.02 |
| HEIC 12 MP 8-bit | 92.29 → 97.89 (+6.1%) | 0.09 → 0.08 (-11.4%) | 0.11 → 0.11 (-1.0%) | 0.01 → 0.02 |
| HEIC 48 MP 10-bit | 331.52 → 336.18 (+1.4%) | 321.32 → 312.05 (-2.9%) | 350.62 → 322.38 (-8.1%) | 18.14 → 26.25 |
| AVIF 4 MP 8-bit | 176.26 → 145.03 (-17.7%) | 0.12 → 0.13 (+8.7%) | 0.17 → 0.18 (+8.0%) | 0.02 → 0.03 |
| AVIF 12 MP 10-bit | 483.31 → 280.64 (-41.9%) | 0.20 → 0.21 (+8.3%) | 0.25 → 0.29 (+16.9%) | 0.01 → 0.02 |
| JPEG XL 12 MP lossy | 152.73 → 150.52 (-1.4%) | 0.14 → 0.15 (+12.2%) | 0.18 → 0.17 (-4.1%) | 0.03 → 0.02 |
| JPEG XL 24 MP lossless | 295.44 → 291.46 (-1.3%) | 285.00 → 246.74 (-13.4%) | 361.36 → 268.03 (-25.8%) | 42.46 → 10.67 |
| BMP 12 MP | 23.75 → 28.54 (+20.2%) | 14.22 → 12.08 (-15.1%) | 19.69 → 14.31 (-27.3%) | 2.29 → 0.74 |
| BMP 48 MP | 91.60 → 81.19 (-11.4%) | 46.34 → 46.57 (+0.5%) | 52.62 → 52.79 (+0.3%) | 4.91 → 6.67 |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.4.1 → 1.4.2 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 80.12 → 79.44 | 77.77 → 76.88 | 84.19 → 81.29 |
| Windows ARM64 | 64.87 → 51.39 | 52.44 → 52.88 | 53.69 → 54.61 |
| macOS arm64 | 1025.04 → 544.08 | 540.99 → 512.04 | 1165.81 → 733.01 |

The native 1.4.2 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.91 | 7.91 | 1159.91 |
| Windows ARM64 | 9.39 | 9.43 | 9.43 | 622.247 |
| macOS arm64 | 6.33 | 6.33 | 6.33 | 390.393 |

## Binary sizes

KiB, 1.4.1 → 1.4.2. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6961.0 → 6980.5 | 4851.0 → 4865.5 | 13287.0 → 13321.0 | 459.5 → 459.5 |
| Windows ARM64 | 6537.5 → 6552.5 | 4405.5 → 4419.0 | 12404.5 → 12433.0 | 459.5 → 459.5 |
| macOS arm64 | 6235.6 → 6166.3 | 5585.5 → 5499.3 | 5941.0 → 5887.5 | — |

## Native regression

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 199 | 0 |
| Windows ARM64 | 199 | 0 |
| macOS 26 arm64 | 195 | 0 |
| Linux x64 | 193 | 0 |
| Linux ARM64 | 193 | 0 |
| macOS 15 arm64 | 195 | 0 |
| **Total** | **1174** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

## Performance

The reference is 1.4.1. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.4.2. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | INTEL(R) XEON(R) PLATINUM 8573C | 11644.92 → 12748.40 (+9.5%) | 14787.44 → 15138.31 (+2.4%) | 44939.93 → 46080.09 (+2.5%) | 13650.81 → 14747.62 (+8.0%) | 584.13 → 584.26 (+0.0%) |
| Windows ARM64 | Cobalt 100 | 18760.27 → 20520.40 (+9.4%) | 21889.70 → 21858.42 (-0.1%) | 94744.08 → 94999.15 (+0.3%) | 22401.14 → 24069.81 (+7.4%) | 589.27 → 590.11 (+0.1%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 26789.59 → 27423.02 (+2.4%) | 32611.99 → 34133.03 (+4.7%) | 126117.12 → 123185.95 (-2.3%) | 31871.37 → 32483.87 (+1.9%) | 1089.29 → 1091.38 (+0.2%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 23730.82 → 24945.33 (+5.1%) | 31645.12 → 31903.14 (+0.8%) | 115355.11 → 108606.47 (-5.9%) | 28589.16 → 29589.38 (+3.5%) | 1077.50 → 1082.51 (+0.5%) |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The HEIC and AVIF thumbnail cases are 12 MP and 4 MP respectively, both 8-bit. JPEG XL is 12 MP lossy. The labels correspond to CPV-2 inputs 4, 7, 9 and 11. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 26 arm64 | PNG 96 px | 43.78 → 38.15 (-12.9%) | 41.74 → 40.33 (-3.4%) | 42.51 → 42.10 (-1.0%) | 5.45 → 4.24 |
| macOS 26 arm64 | PNG 128 px | 36.57 → 40.11 (+9.7%) | 38.69 → 42.70 (+10.3%) | 44.65 → 44.66 (+0.0%) | 2.85 → 7.05 |
| macOS 26 arm64 | PNG 256 px | 40.60 → 38.96 (-4.0%) | 43.13 → 39.65 (-8.1%) | 49.29 → 47.77 (-3.1%) | 8.20 → 2.99 |
| macOS 26 arm64 | PNG 512 px | 38.82 → 42.93 (+10.6%) | 39.44 → 43.80 (+11.0%) | 44.10 → 46.09 (+4.5%) | 3.11 → 8.55 |
| macOS 26 arm64 | PNG 1024 px | 43.05 → 45.75 (+6.3%) | 40.51 → 41.60 (+2.7%) | 46.82 → 46.15 (-1.4%) | 2.04 → 7.07 |
| macOS 26 arm64 | HEIC 96 px | 70.01 → 79.65 (+13.8%) | 71.68 → 74.46 (+3.9%) | 76.86 → 84.21 (+9.6%) | 4.46 → 8.66 |
| macOS 26 arm64 | HEIC 128 px | 74.35 → 74.61 (+0.4%) | 71.86 → 76.90 (+7.0%) | 76.07 → 87.97 (+15.6%) | 4.40 → 11.35 |
| macOS 26 arm64 | HEIC 256 px | 75.86 → 72.62 (-4.3%) | 73.61 → 75.45 (+2.5%) | 92.79 → 82.50 (-11.1%) | 6.34 → 19.01 |
| macOS 26 arm64 | HEIC 512 px | 70.03 → 71.88 (+2.6%) | 70.28 → 75.58 (+7.5%) | 75.72 → 88.19 (+16.5%) | 5.27 → 6.98 |
| macOS 26 arm64 | HEIC 1024 px | 77.24 → 80.72 (+4.5%) | 75.93 → 83.47 (+9.9%) | 83.09 → 99.14 (+19.3%) | 5.20 → 10.79 |
| macOS 26 arm64 | AVIF 96 px | 155.24 → 123.39 (-20.5%) | 146.04 → 122.36 (-16.2%) | 160.33 → 135.12 (-15.7%) | 17.49 → 13.72 |
| macOS 26 arm64 | AVIF 128 px | 153.69 → 139.49 (-9.2%) | 134.40 → 135.81 (+1.0%) | 152.59 → 156.89 (+2.8%) | 7.42 → 19.13 |
| macOS 26 arm64 | AVIF 256 px | 152.11 → 120.34 (-20.9%) | 142.62 → 120.76 (-15.3%) | 192.37 → 143.88 (-25.2%) | 15.70 → 3.32 |
| macOS 26 arm64 | AVIF 512 px | 142.83 → 140.71 (-1.5%) | 154.00 → 121.86 (-20.9%) | 166.42 → 137.69 (-17.3%) | 21.98 → 6.81 |
| macOS 26 arm64 | AVIF 1024 px | 161.57 → 121.94 (-24.5%) | 157.76 → 121.90 (-22.7%) | 170.58 → 130.65 (-23.4%) | 14.74 → 5.06 |
| macOS 26 arm64 | JPEG XL 96 px | 110.97 → 99.88 (-10.0%) | 102.95 → 100.19 (-2.7%) | 119.52 → 110.45 (-7.6%) | 17.70 → 8.21 |
| macOS 26 arm64 | JPEG XL 128 px | 102.92 → 103.10 (+0.2%) | 99.00 → 103.86 (+4.9%) | 106.51 → 119.90 (+12.6%) | 14.77 → 7.91 |
| macOS 26 arm64 | JPEG XL 256 px | 108.86 → 115.91 (+6.5%) | 111.45 → 103.95 (-6.7%) | 131.48 → 112.99 (-14.1%) | 24.94 → 10.39 |
| macOS 26 arm64 | JPEG XL 512 px | 110.18 → 100.19 (-9.1%) | 107.71 → 103.37 (-4.0%) | 121.36 → 111.84 (-7.8%) | 15.20 → 5.42 |
| macOS 26 arm64 | JPEG XL 1024 px | 107.79 → 109.53 (+1.6%) | 108.69 → 106.58 (-1.9%) | 111.18 → 115.86 (+4.2%) | 15.42 → 5.28 |
| macOS 15 arm64 | PNG 96 px | 43.03 → 38.70 (-10.1%) | 45.26 → 39.47 (-12.8%) | 52.77 → 44.74 (-15.2%) | 5.10 → 3.04 |
| macOS 15 arm64 | PNG 128 px | 42.13 → 38.54 (-8.5%) | 46.49 → 40.08 (-13.8%) | 56.87 → 44.38 (-22.0%) | 6.55 → 5.22 |
| macOS 15 arm64 | PNG 256 px | 39.99 → 52.42 (+31.1%) | 44.22 → 40.22 (-9.0%) | 51.28 → 51.32 (+0.1%) | 6.06 → 6.66 |
| macOS 15 arm64 | PNG 512 px | 44.76 → 47.86 (+6.9%) | 42.29 → 39.58 (-6.4%) | 48.76 → 57.05 (+17.0%) | 4.86 → 4.51 |
| macOS 15 arm64 | PNG 1024 px | 45.26 → 41.31 (-8.7%) | 44.97 → 40.10 (-10.8%) | 48.98 → 45.78 (-6.5%) | 5.42 → 4.37 |
| macOS 15 arm64 | HEIC 96 px | 95.64 → 121.17 (+26.7%) | 91.76 → 97.29 (+6.0%) | 96.37 → 122.56 (+27.2%) | 6.99 → 9.96 |
| macOS 15 arm64 | HEIC 128 px | 87.95 → 92.60 (+5.3%) | 88.32 → 94.12 (+6.6%) | 109.50 → 108.40 (-1.0%) | 3.48 → 7.73 |
| macOS 15 arm64 | HEIC 256 px | 121.27 → 100.32 (-17.3%) | 92.40 → 99.27 (+7.4%) | 105.95 → 114.31 (+7.9%) | 6.81 → 17.31 |
| macOS 15 arm64 | HEIC 512 px | 95.73 → 93.77 (-2.0%) | 92.19 → 96.54 (+4.7%) | 103.79 → 110.57 (+6.5%) | 5.15 → 14.01 |
| macOS 15 arm64 | HEIC 1024 px | 95.61 → 111.73 (+16.9%) | 97.90 → 104.71 (+7.0%) | 104.05 → 113.84 (+9.4%) | 7.75 → 11.84 |
| macOS 15 arm64 | AVIF 96 px | 125.63 → 103.47 (-17.6%) | 126.42 → 100.01 (-20.9%) | 132.39 → 114.29 (-13.7%) | 1.22 → 2.71 |
| macOS 15 arm64 | AVIF 128 px | 127.45 → 98.87 (-22.4%) | 123.63 → 103.07 (-16.6%) | 130.64 → 111.11 (-15.0%) | 4.51 → 7.57 |
| macOS 15 arm64 | AVIF 256 px | 134.85 → 120.77 (-10.4%) | 124.84 → 109.05 (-12.6%) | 149.80 → 121.86 (-18.7%) | 4.21 → 7.95 |
| macOS 15 arm64 | AVIF 512 px | 123.12 → 104.33 (-15.3%) | 123.03 → 120.34 (-2.2%) | 126.82 → 139.67 (+10.1%) | 1.70 → 21.33 |
| macOS 15 arm64 | AVIF 1024 px | 123.51 → 117.23 (-5.1%) | 132.85 → 120.72 (-9.1%) | 143.37 → 135.31 (-5.6%) | 13.07 → 19.93 |
| macOS 15 arm64 | JPEG XL 96 px | 120.60 → 111.80 (-7.3%) | 120.50 → 119.18 (-1.1%) | 134.87 → 135.75 (+0.7%) | 18.63 → 14.95 |
| macOS 15 arm64 | JPEG XL 128 px | 115.22 → 117.77 (+2.2%) | 115.61 → 121.04 (+4.7%) | 135.93 → 129.09 (-5.0%) | 16.05 → 9.63 |
| macOS 15 arm64 | JPEG XL 256 px | 144.55 → 118.79 (-17.8%) | 122.80 → 121.72 (-0.9%) | 148.38 → 143.87 (-3.0%) | 13.74 → 18.97 |
| macOS 15 arm64 | JPEG XL 512 px | 130.72 → 107.85 (-17.5%) | 118.14 → 120.79 (+2.2%) | 131.69 → 132.24 (+0.4%) | 17.81 → 21.87 |
| macOS 15 arm64 | JPEG XL 1024 px | 121.69 → 126.86 (+4.2%) | 124.03 → 130.69 (+5.4%) | 134.74 → 143.55 (+6.5%) | 14.24 → 22.09 |

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. The rate is MPix/s for photos, thumbnails per second for thumbnail cases and frames per second for animations. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | Rate |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 74.64 → 69.00 (-7.6%) | 88.00 → 75.93 (-13.7%) | 0.18 → 0.01 | 160.77 → 173.92 (+8.2%) |
| JPEG 24 MP progressive | 260.03 → 261.66 (+0.6%) | 265.93 → 270.05 (+1.5%) | 0.23 → 1.60 | 92.30 → 91.73 (-0.6%) |
| JPEG 48 MP baseline | 215.24 → 168.90 (-21.5%) | 229.19 → 183.38 (-20.0%) | 1.59 → 0.36 | 223.02 → 284.19 (+27.4%) |
| PNG 4 MP RGB | 15.90 → 16.14 (+1.5%) | 16.11 → 17.37 (+7.9%) | 0.10 → 0.13 | 251.62 → 247.88 (-1.5%) |
| PNG 12 MP RGBA | 92.54 → 93.24 (+0.8%) | 94.19 → 105.94 (+12.5%) | 0.28 → 1.72 | 129.68 → 128.74 (-0.7%) |
| WebP 4 MP lossless | 9.53 → 9.55 (+0.2%) | 9.65 → 9.92 (+2.7%) | 0.11 → 0.02 | 419.81 → 418.97 (-0.2%) |
| WebP 12 MP lossy | 208.87 → 211.25 (+1.1%) | 216.71 → 220.09 (+1.6%) | 2.12 → 1.24 | 57.46 → 56.81 (-1.1%) |
| HEIC 12 MP 8-bit | 160.89 → 162.12 (+0.8%) | 163.26 → 167.15 (+2.4%) | 0.85 → 0.66 | 74.59 → 74.02 (-0.8%) |
| HEIC 48 MP 10-bit | 702.63 → 712.35 (+1.4%) | 707.20 → 725.38 (+2.6%) | 3.86 → 3.64 | 68.32 → 67.38 (-1.4%) |
| AVIF 4 MP 8-bit | 305.29 → 226.69 (-25.7%) | 318.30 → 229.20 (-28.0%) | 44.46 → 3.52 | 13.39 → 17.65 (+31.8%) |
| AVIF 12 MP 10-bit | 1064.13 → 482.43 (-54.7%) | 1081.72 → 509.67 (-52.9%) | 149.68 → 11.50 | 11.50 → 24.89 (+116.3%) |
| JPEG XL 12 MP lossy | 259.41 → 247.07 (-4.8%) | 269.15 → 257.90 (-4.2%) | 8.44 → 2.90 | 46.31 → 48.58 (+4.9%) |
| JPEG XL 24 MP lossless | 573.32 → 537.24 (-6.3%) | 583.06 → 543.74 (-6.7%) | 17.61 → 3.94 | 41.90 → 44.68 (+6.6%) |
| BMP 12 MP | 18.31 → 18.66 (+1.9%) | 19.34 → 20.25 (+4.7%) | 0.10 → 0.37 | 655.42 → 643.28 (-1.9%) |
| BMP 48 MP | 73.07 → 73.69 (+0.8%) | 74.63 → 75.34 (+1.0%) | 0.09 → 0.71 | 656.87 → 651.46 (-0.8%) |
| JPEG 256 px | 22.70 → 21.30 (-6.1%) | 23.06 → 21.52 (-6.7%) | 0.26 → 0.57 | 44.07 → 46.98 (+6.6%) |
| PNG 256 px | 64.27 → 65.73 (+2.3%) | 67.56 → 67.16 (-0.6%) | 0.98 → 0.26 | 15.56 → 15.21 (-2.2%) |
| WebP 256 px | 217.41 → 221.09 (+1.7%) | 222.10 → 229.27 (+3.2%) | 3.27 → 3.14 | 4.60 → 4.52 (-1.7%) |
| HEIC 256 px | 171.99 → 173.51 (+0.9%) | 177.29 → 179.08 (+1.0%) | 2.60 → 2.82 | 5.82 → 5.76 (-0.9%) |
| AVIF 256 px | 266.42 → 224.06 (-15.9%) | 272.00 → 228.21 (-16.1%) | 6.89 → 4.38 | 3.76 → 4.46 (+18.9%) |
| JPEG XL 256 px | 261.49 → 255.99 (-2.1%) | 268.37 → 265.69 (-1.0%) | 3.68 → 3.82 | 3.83 → 3.91 (+2.1%) |
| GIF 256 px | 2.15 → 2.11 (-1.9%) | 2.22 → 2.18 (-1.7%) | 0.01 → 0.03 | 465.43 → 474.65 (+2.0%) |
| Animated WebP 256 px | 17.54 → 17.40 (-0.8%) | 17.91 → 20.66 (+15.3%) | 0.10 → 0.44 | 57.01 → 57.51 (+0.9%) |
| APNG 256 px | 11.48 → 11.47 (-0.0%) | 11.82 → 11.70 (-1.0%) | 0.23 → 0.00 | 87.17 → 87.16 (-0.0%) |
| BMP 256 px | 12.22 → 12.26 (+0.4%) | 12.49 → 12.76 (+2.2%) | 0.02 → 0.00 | 81.85 → 81.54 (-0.4%) |
| GIF 800 x 600 | 5.28 → 4.96 (-6.0%) | 6.58 → 5.21 (-20.7%) | 0.14 → 0.13 | 2275.88 → 2422.10 (+6.4%) |
| Animated WebP 1080p | 52.53 → 51.51 (-1.9%) | 53.23 → 54.91 (+3.2%) | 0.91 → 0.83 | 228.49 → 233.01 (+2.0%) |
| APNG 1080p | 48.50 → 48.80 (+0.6%) | 49.28 → 49.75 (+0.9%) | 0.90 → 0.94 | 247.50 → 246.00 (-0.6%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | Rate |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 63.81 → 59.42 (-6.9%) | 64.14 → 60.96 (-5.0%) | 0.01 → 1.71 | 188.07 → 202.11 (+7.5%) |
| JPEG 24 MP progressive | 154.27 → 156.07 (+1.2%) | 155.72 → 156.51 (+0.5%) | 0.31 → 1.10 | 155.58 → 153.78 (-1.2%) |
| JPEG 48 MP baseline | 125.45 → 84.93 (-32.3%) | 128.32 → 86.37 (-32.7%) | 0.25 → 0.56 | 382.64 → 565.20 (+47.7%) |
| PNG 4 MP RGB | 8.60 → 8.48 (-1.4%) | 8.67 → 8.51 (-1.9%) | 0.03 → 0.03 | 464.99 → 471.63 (+1.4%) |
| PNG 12 MP RGBA | 59.75 → 59.49 (-0.4%) | 60.08 → 59.71 (-0.6%) | 0.06 → 0.03 | 200.84 → 201.72 (+0.4%) |
| WebP 4 MP lossless | 5.57 → 5.70 (+2.2%) | 5.61 → 5.76 (+2.7%) | 0.01 → 0.03 | 717.81 → 702.09 (-2.2%) |
| WebP 12 MP lossy | 122.72 → 122.62 (-0.1%) | 123.51 → 124.23 (+0.6%) | 0.04 → 0.00 | 97.78 → 97.86 (+0.1%) |
| HEIC 12 MP 8-bit | 124.56 → 125.08 (+0.4%) | 124.89 → 125.51 (+0.5%) | 0.43 → 0.63 | 96.34 → 95.94 (-0.4%) |
| HEIC 48 MP 10-bit | 506.21 → 507.35 (+0.2%) | 507.29 → 508.29 (+0.2%) | 0.15 → 1.59 | 94.82 → 94.61 (-0.2%) |
| AVIF 4 MP 8-bit | 201.79 → 174.04 (-13.8%) | 202.14 → 174.56 (-13.6%) | 0.12 → 0.09 | 19.82 → 22.98 (+15.9%) |
| AVIF 12 MP 10-bit | 649.89 → 328.15 (-49.5%) | 650.38 → 329.69 (-49.3%) | 0.87 → 0.15 | 18.46 → 36.57 (+98.0%) |
| JPEG XL 12 MP lossy | 166.87 → 166.60 (-0.2%) | 167.53 → 168.37 (+0.5%) | 0.03 → 0.61 | 71.91 → 72.03 (+0.2%) |
| JPEG XL 24 MP lossless | 305.92 → 303.49 (-0.8%) | 306.79 → 306.19 (-0.2%) | 0.36 → 1.14 | 78.45 → 79.08 (+0.8%) |
| BMP 12 MP | 6.23 → 6.25 (+0.3%) | 6.32 → 6.37 (+0.7%) | 0.01 → 0.06 | 1926.64 → 1921.13 (-0.3%) |
| BMP 48 MP | 25.43 → 25.28 (-0.6%) | 25.93 → 25.64 (-1.1%) | 0.15 → 0.17 | 1887.39 → 1899.19 (+0.6%) |
| JPEG 256 px | 20.92 → 18.53 (-11.4%) | 21.18 → 18.61 (-12.1%) | 0.02 → 0.07 | 47.80 → 53.98 (+12.9%) |
| PNG 256 px | 56.87 → 56.98 (+0.2%) | 56.93 → 57.18 (+0.4%) | 0.03 → 0.02 | 17.59 → 17.55 (-0.2%) |
| WebP 256 px | 127.10 → 126.73 (-0.3%) | 127.53 → 127.50 (-0.0%) | 0.07 → 0.44 | 7.87 → 7.89 (+0.3%) |
| HEIC 256 px | 131.37 → 132.10 (+0.6%) | 132.33 → 132.57 (+0.2%) | 0.24 → 0.30 | 7.61 → 7.57 (-0.5%) |
| AVIF 256 px | 206.23 → 179.35 (-13.0%) | 206.70 → 179.77 (-13.0%) | 0.10 → 0.22 | 4.85 → 5.58 (+15.0%) |
| JPEG XL 256 px | 170.94 → 169.53 (-0.8%) | 173.49 → 169.73 (-2.2%) | 0.03 → 0.45 | 5.85 → 5.90 (+0.8%) |
| GIF 256 px | 0.85 → 1.08 (+26.6%) | 0.87 → 1.09 (+25.1%) | 0.00 → 0.15 | 1170.59 → 943.04 (-19.4%) |
| Animated WebP 256 px | 11.58 → 11.74 (+1.3%) | 11.83 → 11.89 (+0.5%) | 0.03 → 0.02 | 86.33 → 85.20 (-1.3%) |
| APNG 256 px | 7.35 → 7.30 (-0.7%) | 7.38 → 7.34 (-0.6%) | 0.01 → 0.03 | 136.04 → 136.99 (+0.7%) |
| BMP 256 px | 7.79 → 8.17 (+4.9%) | 8.01 → 8.28 (+3.4%) | 0.24 → 0.01 | 128.43 → 122.34 (-4.7%) |
| GIF 800 x 600 | 2.06 → 2.00 (-2.7%) | 2.17 → 2.08 (-4.3%) | 0.00 → 0.05 | 5825.56 → 5990.94 (+2.8%) |
| Animated WebP 1080p | 27.39 → 28.04 (+2.4%) | 27.66 → 28.26 (+2.2%) | 0.02 → 0.01 | 438.13 → 427.92 (-2.3%) |
| APNG 1080p | 25.40 → 25.30 (-0.4%) | 25.60 → 25.43 (-0.7%) | 0.02 → 0.07 | 472.50 → 474.35 (+0.4%) |

### macOS 26 arm64

| Input | Median ms | p95 ms | SD ms | Rate |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 44.89 → 55.77 (+24.3%) | 59.41 → 65.00 (+9.4%) | 3.81 → 14.05 | 269.13 → 231.08 (-14.1%) |
| JPEG 24 MP progressive | 123.81 → 143.12 (+15.6%) | 158.99 → 163.65 (+2.9%) | 10.66 → 23.67 | 195.21 → 172.96 (-11.4%) |
| JPEG 48 MP baseline | 96.95 → 68.18 (-29.7%) | 113.08 → 77.35 (-31.6%) | 14.75 → 19.81 | 507.24 → 763.04 (+50.4%) |
| PNG 4 MP RGB | 6.92 → 6.80 (-1.7%) | 7.40 → 7.73 (+4.6%) | 1.30 → 1.31 | 596.37 → 610.54 (+2.4%) |
| PNG 12 MP RGBA | 60.96 → 66.93 (+9.8%) | 66.38 → 73.44 (+10.6%) | 5.35 → 13.04 | 198.30 → 186.13 (-6.1%) |
| WebP 4 MP lossless | 1.78 → 1.77 (-0.5%) | 2.31 → 2.28 (-1.4%) | 0.13 → 0.24 | 2261.23 → 2298.77 (+1.7%) |
| WebP 12 MP lossy | 90.02 → 100.48 (+11.6%) | 99.87 → 109.75 (+9.9%) | 7.10 → 21.62 | 134.11 → 125.09 (-6.7%) |
| HEIC 12 MP 8-bit | 92.19 → 100.10 (+8.6%) | 102.57 → 106.68 (+4.0%) | 13.98 → 27.08 | 133.44 → 129.28 (-3.1%) |
| HEIC 48 MP 10-bit | 353.86 → 423.69 (+19.7%) | 432.06 → 445.15 (+3.0%) | 5.52 → 104.20 | 135.68 → 121.08 (-10.8%) |
| AVIF 4 MP 8-bit | 125.62 → 133.69 (+6.4%) | 146.57 → 145.36 (-0.8%) | 16.88 → 30.45 | 32.39 → 31.57 (-2.5%) |
| AVIF 12 MP 10-bit | 416.06 → 245.44 (-41.0%) | 447.05 → 267.98 (-40.1%) | 37.65 → 48.83 | 29.07 → 51.06 (+75.6%) |
| JPEG XL 12 MP lossy | 113.94 → 125.19 (+9.9%) | 121.75 → 134.80 (+10.7%) | 21.04 → 31.04 | 108.51 → 102.32 (-5.7%) |
| JPEG XL 24 MP lossless | 306.95 → 346.46 (+12.9%) | 339.18 → 396.06 (+16.8%) | 42.28 → 95.86 | 79.76 → 74.95 (-6.0%) |
| BMP 12 MP | 3.75 → 3.55 (-5.2%) | 4.61 → 4.78 (+3.7%) | 0.80 → 0.33 | 3360.86 → 3407.85 (+1.4%) |
| BMP 48 MP | 12.57 → 12.55 (-0.1%) | 15.36 → 16.51 (+7.5%) | 2.41 → 1.55 | 3942.91 → 3882.72 (-1.5%) |
| JPEG 256 px | 19.83 → 21.57 (+8.8%) | 22.56 → 25.15 (+11.5%) | 1.93 → 3.33 | 50.97 → 47.53 (-6.7%) |
| PNG 256 px | 45.25 → 45.71 (+1.0%) | 48.81 → 48.09 (-1.5%) | 8.56 → 7.58 | 22.85 → 22.48 (-1.6%) |
| WebP 256 px | 93.42 → 98.98 (+5.9%) | 113.27 → 110.62 (-2.3%) | 7.25 → 19.33 | 10.77 → 10.44 (-3.0%) |
| HEIC 256 px | 89.41 → 105.44 (+17.9%) | 106.28 → 118.73 (+11.7%) | 12.88 → 31.35 | 11.42 → 10.30 (-9.8%) |
| AVIF 256 px | 134.43 → 122.95 (-8.5%) | 160.80 → 133.90 (-16.7%) | 20.65 → 19.04 | 7.60 → 8.34 (+9.7%) |
| JPEG XL 256 px | 112.86 → 111.06 (-1.6%) | 142.55 → 123.43 (-13.4%) | 14.46 → 15.11 | 9.01 → 9.17 (+1.8%) |
| GIF 256 px | 0.75 → 0.56 (-25.6%) | 0.84 → 0.94 (+11.1%) | 0.22 → 0.15 | 1453.14 → 1935.87 (+33.2%) |
| Animated WebP 256 px | 3.78 → 3.65 (-3.2%) | 4.54 → 5.09 (+12.0%) | 0.56 → 0.59 | 270.95 → 281.10 (+3.7%) |
| APNG 256 px | 6.01 → 5.72 (-4.8%) | 6.99 → 6.96 (-0.3%) | 0.49 → 0.66 | 167.60 → 177.14 (+5.7%) |
| BMP 256 px | 4.34 → 3.94 (-9.2%) | 5.64 → 4.40 (-22.0%) | 0.34 → 0.90 | 231.94 → 266.03 (+14.7%) |
| GIF 800 x 600 | 1.76 → 2.00 (+13.6%) | 2.18 → 2.66 (+22.1%) | 0.18 → 0.38 | 6891.23 → 6251.99 (-9.3%) |
| Animated WebP 1080p | 13.49 → 14.23 (+5.5%) | 16.19 → 18.20 (+12.4%) | 1.42 → 2.86 | 899.79 → 881.19 (-2.1%) |
| APNG 1080p | 26.64 → 25.21 (-5.4%) | 31.79 → 29.73 (-6.5%) | 4.75 → 3.52 | 465.36 → 485.62 (+4.4%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | Rate |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 46.97 → 46.44 (-1.1%) | 52.09 → 53.38 (+2.5%) | 5.01 → 9.35 | 258.11 → 268.23 (+3.9%) |
| JPEG 24 MP progressive | 140.97 → 147.84 (+4.9%) | 163.55 → 168.78 (+3.2%) | 18.91 → 6.18 | 173.57 → 162.62 (-6.3%) |
| JPEG 48 MP baseline | 109.01 → 83.97 (-23.0%) | 139.25 → 96.85 (-30.4%) | 13.66 → 9.19 | 447.33 → 577.93 (+29.2%) |
| PNG 4 MP RGB | 7.33 → 7.61 (+3.8%) | 9.12 → 9.74 (+6.8%) | 0.33 → 0.74 | 546.92 → 530.45 (-3.0%) |
| PNG 12 MP RGBA | 64.02 → 71.65 (+11.9%) | 79.06 → 76.48 (-3.3%) | 7.54 → 8.83 | 189.97 → 170.42 (-10.3%) |
| WebP 4 MP lossless | 2.31 → 2.46 (+6.4%) | 2.38 → 3.25 (+36.7%) | 0.12 → 0.08 | 1735.53 → 1628.98 (-6.1%) |
| WebP 12 MP lossy | 91.46 → 101.87 (+11.4%) | 108.22 → 127.38 (+17.7%) | 10.23 → 17.36 | 132.88 → 121.03 (-8.9%) |
| HEIC 12 MP 8-bit | 97.48 → 101.13 (+3.7%) | 106.57 → 113.35 (+6.4%) | 14.13 → 12.91 | 125.72 → 120.61 (-4.1%) |
| HEIC 48 MP 10-bit | 411.64 → 414.16 (+0.6%) | 456.58 → 452.23 (-1.0%) | 62.74 → 59.18 | 119.39 → 118.39 (-0.8%) |
| AVIF 4 MP 8-bit | 135.55 → 114.45 (-15.6%) | 142.81 → 128.68 (-9.9%) | 19.03 → 14.15 | 30.09 → 35.53 (+18.1%) |
| AVIF 12 MP 10-bit | 434.20 → 216.46 (-50.1%) | 490.82 → 232.17 (-52.7%) | 66.78 → 26.54 | 28.29 → 56.29 (+98.9%) |
| JPEG XL 12 MP lossy | 133.93 → 116.18 (-13.3%) | 143.03 → 133.35 (-6.8%) | 23.30 → 13.16 | 92.31 → 104.65 (+13.4%) |
| JPEG XL 24 MP lossless | 348.83 → 303.61 (-13.0%) | 385.65 → 317.12 (-17.8%) | 28.38 → 12.96 | 69.22 → 79.20 (+14.4%) |
| BMP 12 MP | 6.16 → 6.08 (-1.3%) | 7.13 → 7.59 (+6.5%) | 0.30 → 0.56 | 1952.86 → 1989.83 (+1.9%) |
| BMP 48 MP | 25.48 → 26.88 (+5.5%) | 47.09 → 41.10 (-12.7%) | 2.85 → 4.33 | 1905.09 → 1831.55 (-3.9%) |
| JPEG 256 px | 19.01 → 16.90 (-11.1%) | 20.98 → 19.38 (-7.6%) | 2.71 → 1.18 | 53.68 → 59.43 (+10.7%) |
| PNG 256 px | 39.75 → 40.92 (+2.9%) | 61.75 → 45.15 (-26.9%) | 6.28 → 5.11 | 25.72 → 24.83 (-3.5%) |
| WebP 256 px | 97.11 → 97.23 (+0.1%) | 102.32 → 105.05 (+2.7%) | 8.51 → 8.74 | 10.37 → 10.37 (-0.0%) |
| HEIC 256 px | 99.42 → 101.37 (+2.0%) | 107.45 → 111.16 (+3.5%) | 13.71 → 13.58 | 10.23 → 10.04 (-1.8%) |
| AVIF 256 px | 127.77 → 115.01 (-10.0%) | 139.73 → 130.95 (-6.3%) | 12.24 → 15.12 | 7.90 → 8.85 (+12.0%) |
| JPEG XL 256 px | 122.15 → 119.61 (-2.1%) | 133.36 → 128.34 (-3.8%) | 13.35 → 9.93 | 8.28 → 8.42 (+1.6%) |
| GIF 256 px | 0.78 → 1.08 (+38.1%) | 1.22 → 1.33 (+9.0%) | 0.13 → 0.47 | 1328.27 → 1122.16 (-15.5%) |
| Animated WebP 256 px | 4.98 → 5.14 (+3.1%) | 5.76 → 6.70 (+16.3%) | 0.44 → 1.64 | 202.22 → 210.98 (+4.3%) |
| APNG 256 px | 5.82 → 5.59 (-4.0%) | 6.66 → 7.78 (+16.8%) | 0.07 → 0.64 | 171.71 → 181.29 (+5.6%) |
| BMP 256 px | 4.33 → 4.28 (-1.2%) | 5.11 → 5.44 (+6.4%) | 0.39 → 0.84 | 233.07 → 243.73 (+4.6%) |
| GIF 800 x 600 | 1.92 → 2.20 (+14.7%) | 2.13 → 2.61 (+23.0%) | 0.11 → 0.16 | 6287.58 → 5486.47 (-12.7%) |
| Animated WebP 1080p | 16.00 → 16.45 (+2.8%) | 18.76 → 20.49 (+9.2%) | 2.48 → 1.52 | 771.23 → 736.18 (-4.5%) |
| APNG 1080p | 26.80 → 27.03 (+0.9%) | 28.82 → 36.16 (+25.5%) | 2.03 → 3.30 | 450.54 → 451.74 (+0.3%) |

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.4.2) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52102995049)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.4.1 and skipped the update from 1.4.2.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.4.2-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.2/ClassicPhotoViewer-1.4.2-Windows-ARM64-source.zip) | 1733705 | `8eaf7c3d998d4d1c001f5908f6934b977d2d80c281aaa0f6d9b467f4aeb24e5a` |
| [ClassicPhotoViewer-1.4.2-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.2/ClassicPhotoViewer-1.4.2-Windows-x64-AMD64-source.zip) | 1735797 | `05cb0f5431f023e7411500c14b29f505512ad99ddf20fbb7139ba46bf49e4949` |
| [ClassicPhotoViewer-1.4.2-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.2/ClassicPhotoViewer-1.4.2-macOS-Apple-silicon-arm64-source.zip) | 1578999 | `effe05d40a73e491a2790b9a6bc0ce98f6d517d10d6c20bdcd73d3c84d5c0fc9` |
| [ClassicPhotoViewer-1.4.2-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.2/ClassicPhotoViewer-1.4.2-macOS-Apple-silicon-arm64.pkg) | 6028783 | `90a0c91b7947839b6391b2d51f0a5af3ffd2f245e78ad4bd3b775cc2810897c6` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.2/ClassicPhotoViewerSetup-arm64.exe) | 12731392 | `6c479054fa0e931369400db5db29aa950b59a4ddf5ad086ae4a6cc71e38471da` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.4.2/ClassicPhotoViewerSetup.exe) | 13640704 | `61a87947d815c56cfe52f16639cde33d7f026a7ec71d7b4496f0c81d6a472c2d` |
