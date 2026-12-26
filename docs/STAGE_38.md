# Stage 38 · Classic Photo Viewer UI 1.3.3

[Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.3.3) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage38-1.3.3) · [Roadmap](ROADMAP_AFTER_1.3.0.md)

The release targets Windows x64 (AMD64), Windows ARM64 and macOS 15 or later on Apple silicon (arm64). The shared decoders and platform integrations use project-owned C++23. CPV-2 generation, workloads and scoring are unchanged.

## First open on Apple silicon

* The macOS viewer reads eligible 24-bit BMP files in bounded batches directly into the output surface. It recognises them with or without a filename extension. It verifies the header, length and file timestamp, checks cancellation and keeps the existing threshold for large-image overviews. This avoids keeping a second full copy of the input for medium-sized rasters.
* AVIF and HEVC validate groups of 16 unsigned samples using arm64 NEON or AMD64 SSE2. They check unaligned tails and preserve validation at each filter and colour boundary. Scalar dispatch uses the original range checks. AVIF clears only the active reconstruction block. For DCT blocks with just one DC term, it computes the common result once with the same intermediate rounding, clipping and rectangular scaling. A nonzero AC term selects the full transform.
* HEIC skips a temporary residual plane for eligible constant HEVC DCT blocks. It preserves the two integer shifts and final clipping. Transform skip, the luma sine transform, tracing and scalar verification retain their individual paths.
* The cross-platform test checks all 19 AV1 block shapes at 8, 10 and 12 bits against the full scalar transform, including both coefficient limits, negative rounding and a nonzero AC term. File tests distinguish first open from a repeat that may reuse a cached display surface.

## Performance summary

CPV-2 Standard with automatic scheduling and SIMD, in points. Higher is better. Each pair compares 1.3.2 with 1.3.3 on the same host. The table uses the arithmetic mean of every completed automatic run per version in this qualification. For Apple silicon it includes both test orders. The tables below show the two orders separately. Hosted CPUs are shared. Treat small changes and differences between test orders with caution.

| Platform | Runs per version | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2 | 13,263.9 → 14,703.0 (+10.8%) | 17,290.0 → 17,944.4 (+3.8%) | 58,746.2 → 59,439.3 (+1.2%) | 15,804.6 → 17,247.3 (+9.1%) |
| Windows ARM64 | 2 | 14,424.3 → 15,297.4 (+6.1%) | 17,830.4 → 18,075.4 (+1.4%) | 77,884.6 → 76,825.4 (-1.4%) | 17,439.6 → 18,278.6 (+4.8%) |
| macOS Apple silicon (arm64) | 4 | 21,732.9 → 22,135.3 (+1.9%) | 26,664.7 → 27,519.3 (+3.2%) | 86,234.5 → 77,600.0 (-10.0%) | 25,422.0 → 25,618.6 (+0.8%) |

### Interpreting the results

* **First open on Mac.** On a virtual Apple M1 the sum for the 15 generated files fell from 3,307.01 to 3,025.85 ms (8.5%). The new version finished sooner in all four paired runs. The two AVIF cases account for 211 of the 281 ms saved. The total for the remaining 13 fell by 2.8%. A 48 MP HEIC took 7.4% less time. The progressive JPEG, 12 MP PNG and smaller lossless WebP took longer. The WebP increase was 5.6 ms on an 11.4 ms baseline.
* **Public images.** In a separate run, 13 of 18 files had a lower median. The sum of medians fell 2.8%. The four AVIF files improved 8.2% in aggregate. Excluding AVIF, the total increased by 0.7%. The five HEIC files took 0.4% more time overall and the five JPEGs took 2.9% more. The sole WebP took 12.0% longer. The pooled median increased while p95 decreased. Faster opening depends on the files in the folder. Neither run measured a cold boot or time to the first painted window.
* **Repeat opens and thumbnails.** The sum of repeated-open times for the 15 generated photos fell 8.6%. Repeated BMP opens slowed down at both sizes. Quick Look took 11.8% and 14.4% less time across 50 file and size pairs in the two test orders, with byte-identical results.
* **CPV-2.** Both Windows targets gained in photo and overall scores. Mac photo and thumbnail scores improved, with little overall change. Animation lost 1.4% on Windows ARM64 and 10.0% on Mac. The two Mac orders gave different results for animation. The animation score increased by 2.9% in the first test order and fell by 21.0% in the opposite order. Relative standard deviations over all four animation scores were 20.8% for 1.3.2 and 7.4% for 1.3.3. The animation decoders did not change. A repeat on a dedicated machine would help distinguish scheduling variance from a persistent regression.

## Opening files on Apple silicon

The 15 files contain the generated CPV-2 photo streams written to disk under extensionless names. The two orders each contribute two runs per version. Each run starts a separate process per input. The first open includes the file read and production Media constructor with an empty viewer cache. The filesystem cache stays enabled. Repeated opens can use the viewer cache. A repeat is the median of the next five opens. The test excludes executable launch, display conversion to Core Graphics and drawing. Full image dimensions and CRC32 agree on every open. Quick Look checks all output bytes independently.

Each input below shows the mean of four first opens and the mean of four repeat medians in milliseconds. The total is a sum across the 15 inputs. The total percentage compares the sums. Negative percentages mean less time.

| Input | First 1.3.2 | First 1.3.3 | Change | Repeat 1.3.2 | Repeat 1.3.3 | Change |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 119.485 | 103.084 | -13.727% | 0.375 | 0.358 | -4.554% |
| JPEG 24 MP progressive | 226.771 | 257.887 | +13.722% | 174.044 | 161.351 | -7.293% |
| JPEG 48 MP baseline | 144.450 | 147.614 | +2.191% | 134.945 | 120.763 | -10.510% |
| PNG 4 MP RGB | 22.956 | 22.563 | -1.710% | 0.133 | 0.134 | +0.774% |
| PNG 12 MP RGBA | 77.196 | 88.563 | +14.725% | 0.723 | 0.742 | +2.662% |
| WebP 4 MP lossless | 11.381 | 16.974 | +49.142% | 0.225 | 0.195 | -13.418% |
| WebP 12 MP lossy | 148.548 | 138.330 | -6.879% | 0.233 | 0.230 | -1.279% |
| HEIC 12 MP 8-bit | 202.179 | 196.452 | -2.833% | 0.089 | 0.097 | +8.262% |
| HEIC 48 MP 10-bit | 819.178 | 758.672 | -7.386% | 699.087 | 596.551 | -14.667% |
| AVIF 4 MP 8-bit | 197.174 | 154.545 | -21.620% | 0.076 | 0.062 | -18.188% |
| AVIF 12 MP 10-bit | 578.695 | 410.529 | -29.059% | 0.143 | 0.159 | +11.220% |
| JPEG XL 12 MP lossy | 117.917 | 125.362 | +6.314% | 0.132 | 0.138 | +4.445% |
| JPEG XL 24 MP lossless | 517.017 | 489.456 | -5.331% | 495.969 | 471.222 | -4.990% |
| BMP 12 MP | 23.760 | 27.294 | +14.875% | 9.285 | 13.591 | +46.376% |
| BMP 48 MP | 100.308 | 88.524 | -11.748% | 34.322 | 51.139 | +49.000% |
| **Total** | 3307.014 | 3025.851 | -8.502% | 1549.781 | 1416.731 | -8.585% |

The following table keeps the four runs separate. Runs 1 and 2 put the new version first in the four-process comparison for each file. Runs 3 and 4 put the old version first. Each cell is a sum over the 15 inputs in milliseconds. The median gives the middle of the four run totals. Relative variation is the population standard deviation divided by the mean.

| Operation | Version | Run 1 | Run 2 | Run 3 | Run 4 | Median | Relative variation |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| First | 1.3.2 | 3422.87 | 3097.14 | 3453.30 | 3254.75 | 3338.81 | 4.32% |
| First | 1.3.3 | 3295.62 | 2797.63 | 3072.77 | 2937.39 | 3005.08 | 6.07% |
| Repeat | 1.3.2 | 1463.47 | 1564.39 | 1594.51 | 1576.75 | 1570.57 | 3.29% |
| Repeat | 1.3.3 | 1264.26 | 1310.35 | 1595.47 | 1496.85 | 1403.60 | 9.53% |

## First opens on public files

[Separate Apple silicon run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51940246887) · [Measurement tool](../tools/stage38_first.cpp) · [Input manifest](../tests/compatibility_corpus.jsonl)

Each input is identified by its one-based manifest line and verified against its SHA-256 before opening. Four separate processes per input and version use the two orders ABBA and BAAB. A is 1.3.2 and B is 1.3.3. The timer includes reading the local file and constructing the macOS viewer’s Media object up to the first image. It excludes launching the executable, drawing to the screen and verifying the entire BGRA surface. The operating system file cache remains enabled. All eight results for each file had the same dimensions and pixel SHA-256. RSS measures the peak for each separate process just after opening, including process overhead.

The rows show medians in milliseconds and peak RSS in MiB across four runs. The total time adds the per-file medians. The last row uses the largest measured RSS in each version.

| Line | File | Dimensions | 1.3.2 ms | 1.3.3 ms | Change | Peak RSS 1.3.2 → 1.3.3 |
| ---: | --- | --- | ---: | ---: | ---: | ---: |
| 1190 | JPG | 4032 × 3024 | 184.49 | 199.19 | +8.0% | 61.1 → 61.1 |
| 1187 | JPG | 4608 × 3456 | 151.54 | 167.05 | +10.2% | 75.1 → 75.1 |
| 1220 | JPG | 4080 × 3072 | 115.20 | 112.72 | -2.2% | 60.4 → 60.4 |
| 1235 | JPG | 4032 × 3024 | 116.76 | 108.51 | -7.1% | 56.5 → 56.4 |
| 1280 | JPG | 3264 × 2448 | 65.98 | 64.69 | -2.0% | 38.0 → 38.0 |
| 1915 | HEIC | 3024 × 4032 | 581.62 | 652.84 | +12.2% | 95.8 → 95.4 |
| 1887 | HEIC | 4032 × 3024 | 732.69 | 727.24 | -0.7% | 94.6 → 94.7 |
| 1888 | HEIC | 3024 × 4032 | 558.15 | 618.85 | +10.9% | 141.0 → 141.0 |
| 1899 | HEIC | 3024 × 4032 | 1116.24 | 1046.15 | -6.3% | 95.3 → 95.4 |
| 1909 | HEIC | 3000 × 4000 | 224.68 | 182.67 | -18.7% | 136.8 → 137.2 |
| 1986 | AVIF | 2048 × 858 | 827.43 | 695.26 | -16.0% | 46.4 → 46.4 |
| 2048 | AVIF | 6400 × 2880 | 1429.70 | 1348.19 | -5.7% | 168.5 → 169.7 |
| 1977 | AVIF | 3078 × 2048 | 345.97 | 333.18 | -3.7% | 77.2 → 77.2 |
| 2041 | AVIF | 2048 × 858 | 299.63 | 289.37 | -3.4% | 28.6 → 28.7 |
| 1479 | PNG | 2048 × 1641 | 153.40 | 147.70 | -3.7% | 34.2 → 34.2 |
| 1485 | PNG | 2048 × 858 | 67.99 | 67.55 | -0.7% | 14.5 → 14.5 |
| 1708 | WEBP | 3648 × 2736 | 291.48 | 326.60 | +12.0% | 85.4 → 85.3 |
| 2158 | JXL | 2268 × 1512 | 166.79 | 136.94 | -17.9% | 62.1 → 62.2 |
| | **Total** | | **7429.74** | **7224.70** | **-2.8%** | 169.6 → 169.8 |

Across all 72 opens per version, the median was 257.58 → 277.05 ms and nearest-rank p95 was 1398.28 → 1302.39 ms. The sample emphasises HEIC, AVIF and phone JPEGs. These timings depend on the chosen files and the host.

## Camera development

The [camera audit](stage38-cameras.csv) records the public [raw.pixls.us](https://raw.pixls.us/) sample number, model, capture mode, source SHA-256, sensor digests, viewer classification and thumbnail route. The images themselves are excluded. To retrieve the original, use the sample ID in the raw.pixls.us catalogue and verify its SHA-256. The sensor hash covers little-endian 16-bit words before demosaicing. The display and thumbnail fingerprints use the [C++ RAW probe](../tests/p60_raw_probe.cpp) with an unsigned 64-bit accumulator starting at zero. For each output byte, multiply by 131 and add the byte. The camera tests use the production core on Linux AMD64. Their results complement the native platform suites. The samples target existing extensions and several formats share a container. The audit does not claim 100 new files for each camera.

* **Canon.** CR2 adds the EOS 200D, EOS M5, EOS Rebel T7 and PowerShot G5 X. Each profile records sensor geometry, precision, lossless JPEG configuration, black level, phase, colour matrix and the maker-note white balance position. CR3 handles both green gains when consistent and corrects the EOS 90D and R6 Mark III black references. These changes preserve CRX entropy decoding.
* **Nikon.** NEF adds a D810 layout and square, widescreen and full-width Z5 II modes. The D300, D5300 and Z fc paths scale sensor levels for the actual 12- or 14-bit depth. The cropped Z6 III mode now uses the matrix verified on the full sensor. The Coolpix P7000 profile preserves zero-based shadow codes. The NRW reader handles three versions of the private white balance block in the Coolpix P6000, P7000 and P7100. Unrecognised versions do not supply gains.
* **Sony, Panasonic and Leica.** New ARW profiles cover ILCE-7CR and ILCE-9M3. The same stored dimensions can represent Bayer data or reduced 4:2:2. The parser distinguishes the two. RW2 adds GH5, GX8 and four LX7 layouts. RWL adds D-Lux 5, C (Typ 112) and three V-Lux (Typ 114) layouts.
* **Olympus, OM System and Pentax.** Added the E-M1 Mark III 10400 × 7792 mode. Supported PEF and ORF maker notes now provide separate R, G1, G2 and B pedestals on RGGB and BGGR sensors. OM-1 Mark II and OM-3 high-resolution modes scale 12-bit maker-note offsets to the 14-bit sensor domain. The four-exposure Pentax merger retains its common pedestal.
* **Medium format and stacked sensors.** Hasselblad 3FR and FFF use complete valid rational triples for AsShotNeutral and AnalogBalance. Phase One IIQ applies signed split-row and split-column black corrections during development, including reduced sensor previews. Its raw probe still exports uncorrected words. Sigma X3F distinguishes SD14, SD15, DP1 and DP1S on the shared 2688 × 1792 layout using bounded property reads. Other bodies retain the existing fallback.
* **DNG.** The 6 × 6 path validates translated Fujifilm X-Trans phases and uses the existing X-Trans demosaicer. Reduced thumbnails sum samples per actual CFA channel. Unrecognised patterns and incompatible correction opcodes are rejected. The JPEG XL path handles independent linear modular strips and tiles at 8–16 bits for mosaic or RGB data, with geometry, precision, channel and allocation checks. It clips padded edges, runs disjoint small tiles in parallel and keeps the single-segment path. It does not cover arbitrary VarDCT tiles, ICC payloads, floating point samples or every DNG opcode.

### How to read the results

“Old sensor” counts sensor arrays returned by 1.3.2. “Added” counts transitions from an embedded JPEG to sensor development. “Full view” excludes preview fallback. “Thumb” counts actual 256-pixel thumbnail requests including embedded preview routes. These routes avoid developing the full sensor where possible.

The exact-word comparison uses an independent offline reader (rawpy 0.28.0). It has no role in the viewer, plugins or installers. It compares unpacked 16-bit codes before rendering. For two scanner files, iPhone 12 Pro and Galaxy S21 Ultra, it ignores an extra storage channel in the reference and compares every RGB code. Metadata columns show matches divided by comparable cases. CFA phase is aligned to the sensor origin for cropped CR2. Black compares four sites, white compares the first channel, white balance compares red and blue relative to green within 0.01, and matrices compare nine coefficients within one unit of 0.0001. Missing reference values are excluded. Equal sensor data alone cannot establish colour accuracy.

| Format | Cases | Old sensor | Added | Full view | Thumb | Exact words | CFA | Black | White | WB | Matrix |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 3FR | 11 | 11 | 0 | 11 | 11 | 11 | 11/11 | 8/11 | 11/11 | 10/10 | 11/11 |
| ARW | 25 | 16 | 9 | 25 | 25 | 21 | 18/18 | 18/18 | 21/21 | 21/21 | 21/21 |
| CR2 | 12 | 8 | 4 | 12 | 12 | 12 | 12/12 | 4/12 | 12/12 | 9/9 | 12/12 |
| CR3 | 27 | 27 | 0 | 27 | 27 | 27 | 27/27 | 10/27 | 27/27 | 27/27 | 26/26 |
| DNG | 15 | 15 | 0 | 15 | 15 | 12 | 9/9 | 9/9 | 12/12 | 11/11 | 0/8 |
| FFF | 5 | 5 | 0 | 5 | 5 | 5 | 5/5 | 5/5 | 5/5 | 5/5 | 5/5 |
| IIQ | 7 | 7 | 0 | 7 | 7 | 7 | 7/7 | 0/7 | 7/7 | 7/7 | 7/7 |
| NEF | 35 | 26 | 9 | 35 | 35 | 23 | 21/21 | 21/21 | 22/23 | 20/20 | 18/18 |
| NRW | 12 | 12 | 0 | 12 | 12 | 12 | 12/12 | 12/12 | 12/12 | 12/12 | 11/11 |
| ORF | 22 | 21 | 1 | 22 | 22 | 22 | 22/22 | 20/22 | 22/22 | 16/16 | 19/19 |
| PEF | 19 | 19 | 0 | 19 | 19 | 19 | 18/18 | 17/18 | 19/19 | 17/17 | 18/18 |
| RAF | 21 | 21 | 0 | 21 | 21 | 21 | 21/21 | 4/5 | 21/21 | 21/21 | 16/16 |
| RW2 | 19 | 13 | 6 | 19 | 19 | 19 | 19/19 | 18/19 | 19/19 | 19/19 | 18/18 |
| RWL | 8 | 3 | 5 | 8 | 8 | 8 | 8/8 | 8/8 | 8/8 | 8/8 | 8/8 |
| X3F | 15 | 15 | 0 | 15 | 15 | 11 | – | – | 15/15 | – | – |
| Total | 253 | 219 | 34 | 253 | 253 | 230 | 210/210 | 154/194 | 233/234 | 203/203 | 190/198 |

Of 253 distinct real files, all 253 opened from sensor data and produced a thumbnail. In 1.3.2, 219 had direct sensor output. Those 219 unpacked arrays stayed bit-identical. The other 34 previously displayed embedded previews. The gains comprise nine NEF, nine ARW, six RW2, five RWL, four CR2 and one ORF. Of all 253 thumbnail requests, 213 used JPEG previews. The table counts full display and thumbnail independently. The six HE geometry checks were supplemented with ordinary Z5 II NEF samples. Two ordinary samples that previously needed a preview now have exact unpacked comparisons (7744 and 7745). File 7746 retains the earlier cropped path.

The independent reader yielded 230 exact comparisons, 19 unavailable comparisons and four discrepancies. All 210 comparable CFA patterns and 203 comparable white balances agreed under the criteria above. Of the 40 differing black level records, 26 are within two codes. Larger differences include the split IIQ pedestal, Canon fallbacks and the GX-1L maker note. The one differing white point is Nikon COOLSCAN IV ED, reported in 8-bit units by the reference and expanded to 16-bit units here. All eight differing matrix checks concern DNG profiles. The checks compare the first CPV matrix with the reference camera table, which need not be the same illuminant or embedded calibration. The CSV retains discrepant values. The colour checks do not use the embedded preview as a substitute for developing the full sensor.

The 28 new sensor results with an independent unpacker match every code. The other six come from two Z5 II HE files in each of three aspect ratios (raw.pixls.us 7735, 7736, 7738, 7740, 7741 and 7743). The independent reader could not unpack those streams. We checked the 14-bit tags, RGGB pattern, 1008 black levels, codestream dimensions, active crops and the relationship between log green samples and the camera JPEG. Correlations ranged from 0.862 to 0.886 at an eight-pixel step. This is a spatial sanity check. The viewer reads sensor data in all six cases.

For Apple ProRAW and Samsung Expert RAW the independent RGB comparison covers files 4264 and 6728. Other phone modes that the external reader could not unpack only have regression checks. The four Quattro cases (1111, 2494, 5540 and 6756) retain the 1.3.2 sensor digest but differ from the independent reader, including at some sampled locations. The colour result is approximate. The viewer still uses camera-specific white and black levels or fallbacks when per-site data is unavailable. Embedded DNG matrices can also differ from reference camera tables. These checks are not a colour-chart calibration or a claim of universal RAW support.

### Independent DNG tile checks

The checked-in C++ test uses two independently encoded linear ramps. It compares every decoded sample against an arithmetic formula and rejects mismatched geometry, bit depth, channel count, invalid X-Trans phases and truncation. Another nine generated files used 64- or 256-pixel square tiles with one or three 16-bit channels. Their Bayer, X-Trans and linear RGB grids had six or 108 independent tiles. The largest active image was 3069 × 2299. All nine produced thumbnails and matched the expected cropped samples byte for byte. The JPEG XL encoder was used only to construct test data. These generated layouts are separate from the real camera counts.

### Stacked sensor calibration and orientation

A pre-release Windows ARM64 build failed an exact orientation comparison on the generated Quattro sensor. AddressSanitizer reproduced an out-of-bounds read in `sensor_display` with a single shared black level. The synthetic case supplied one value while the X3F file reader normally supplied three. The fix uses the shared value for all channels, preserves the three-channel and four-site RGBE cases and rejects inconsistent layouts before sampling.

The same orientation test passed locally with AddressSanitizer and UndefinedBehaviorSanitizer after the correction. The [regression case](../tests/stage27_tests.cpp) checks all eight orientations on Bayer, X-Trans and Quattro sensors. It now also compares a shared nonzero level with three identical values on full and subsampled stacked sensors and rejects empty or two-value inputs. Both Windows architectures passed 100 additional consecutive repetitions. The new DNG, JPEG XL and AV1 tests also passed locally with the relevant codec translation units instrumented with both sanitizers.

The corrected renderer processed all 253 public camera inputs again. Display and thumbnail dimensions, routes and pixel fingerprints were checked against the audit. For the 15 X3F inputs, the unpacked sensor arrays were also hashed again. This check is separate from the comparison with an independent reader.

## Release qualification

[Qualified revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/55c665d7a31b37cc65ff8bea078b3228be8b1f176803cecbd3e2ddb319decf67) · [Native suites and benchmarks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51939903180) · [Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51939903179)

The installer targets are Windows x64, Windows ARM64 and Apple silicon. Linux runs the portable regression suite on both CPU architectures. The last two columns show one synthetic 16,000 × 12,500 grayscale JPEG and a 1,027 × 513 corner region, timed separately in milliseconds. They measure a generated fixture in a test process, without disk I/O or window presentation.

| Platform | CTest passed | Failed | Skipped | Overview ms | Region ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 188 | 0 | 0 | 754.32 | 2.15 |
| Windows ARM64 | 188 | 0 | 0 | 1287.66 | 2.06 |
| macOS Apple silicon (arm64) | 184 | 0 | 0 | 448.12 | 1.55 |
| Linux AMD64 | 182 | 0 | 0 | 795.65 | 2.06 |
| Linux ARM64 | 182 | 0 | 0 | 855.62 | 1.79 |

The Windows checks exercise install and cleanup, update selection, viewer and diagnostic windows, report export, Explorer components and the benchmark UI. The Apple run checks the AppKit bundle, Quick Look extension, native architecture and package contents. The three platform source builds exclude development fixtures. The release gate checks the tag's production files, the architecture and embedded Windows payloads, and the six uploaded digests. The macOS app carries an ad hoc signature. The package is unsigned and has no Apple notarisation. The Windows installers are unsigned. Hosted checks cannot cover every physical monitor, local policy or shell cache.

### Compatibility replay

The [compatibility corpus](../tests/compatibility_corpus.jsonl) covered 2,736 entries (2,736 distinct SHA-256 digests, 35.71 GB). All expected classifications matched. Both display and thumbnail succeeded for 2,718 entries. These include 25 partial images, 5 base results and 2 posters. The animation pass checked 12,123 frame records. These are compatibility outcomes. Pixel equivalence was tested separately.

The 18 remaining rejections are unchanged from 1.3.2. Five HEICs hit a container range, box size, item information, location or HEVC coefficient check. Nine JPEG XL files hit directory, prefix, split, brand, reference or size limits. Three GIFs and one APNG were rejected by their stream parsers. Some are negative fixtures. This is not an estimate of the share of valid photos that fail in everyday use.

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

* Full image and 256-pixel thumbnail dimensions and pixel fingerprints match 1.3.2 on all 36 public HEIC, AVIF and JPEG XL inputs from the [stage 26 comparison](STAGE_26.md). Both versions used the same files verified against their SHA-256 digests.
* The 1,002-file Internet set matched the expected first-image and thumbnail results at all five sizes. There were 979 readable files, including partial and poster results, and 23 expected rejections.
* The 273-file set matched 257 readable cases and 16 known rejections.
* WebP animation set — 300 successful cases with 17,403 frames.
* YouTube certification WebP set — 13 successful cases with 337 frames.

The native media test verified all 28 pinned display, animation and thumbnail results. The 2,493 first-image cases were rerun after the camera profile and plane validation changes. The subsequent Foveon fix was exercised in the final native suites and the separate camera replay. The GIF and WebP animation corpus was replayed on the same development branch. Neither animation decoder changed.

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

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.3.2 ports tree at [1504fbc](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1504fbc1261887a5c477c05d03ae8735754c13d0d01a8fa68d17d696fd207940). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.3.2, 1.3.3, 1.3.3, 1.3.2. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.3.3 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 13263.94 → 14702.97 (+10.8%) | 17290.04 → 17944.41 (+3.8%) | 58746.17 → 59439.33 (+1.2%) | 15804.57 → 17247.30 (+9.1%) |
| Windows ARM64 | 14424.35 → 15297.35 (+6.1%) | 17830.39 → 18075.40 (+1.4%) | 77884.64 → 76825.37 (-1.4%) | 17439.60 → 18278.65 (+4.8%) |
| macOS Apple silicon (arm64) | 19857.43 → 20377.48 (+2.6%) | 25501.19 → 27109.54 (+6.3%) | 79074.73 → 81405.61 (+2.9%) | 23308.62 → 24071.96 (+3.3%) |

## Variation between runs

CPV-2 scores are points. Each cell below is the population standard deviation divided by the mean of the two runs for that version. Two runs provide a check on variability, without establishing statistical significance. Signed changes in the throughput table include slower cases.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 3.10% → 0.31% | 0.41% → 0.64% | 0.54% → 0.88% | 2.50% → 0.22% |
| Windows ARM64 | 0.15% → 0.05% | 0.70% → 2.10% | 0.32% → 0.45% | 0.02% → 0.29% |
| macOS Apple silicon (arm64) | 2.49% → 1.31% | 7.09% → 4.01% | 27.69% → 7.49% | 5.54% → 0.10% |

## Targeted decoder timings

Times in milliseconds, 1.3.2 → 1.3.3. Lower times are better. The [targeted run](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/55c665d7a31b37cc65ff8bea078b3228be8b1f176803cecbd3e2ddb319decf67/tests/stage33_focus.cpp) used unchanged CPV-2 inputs in memory. PNG and 8-bit HEIC use 12 MP sources. Each animation has 12 frames at 800 × 600 for GIF and 1,920 × 1,080 for WebP and APNG. Each entry is the average of two nine-sample medians in baseline, candidate, candidate, baseline order. Each process warmed the decoder first and compared the pixel fingerprint of every measured result with its warm-up. The four fingerprints also had to match between processes for each case on each platform. Image generation, verification and display are outside the timed intervals. The animation tests time decoding and compositing. They exclude playback delays.

| Platform | PNG 256 px | HEIC 256 px | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 49.17 → 47.32 (-3.8%) | 237.80 → 208.67 (-12.3%) | 3.56 → 3.60 (+1.0%) | 49.76 → 49.70 (-0.1%) | 34.10 → 34.47 (+1.1%) |
| Windows ARM64 | 57.59 → 57.48 (-0.2%) | 281.65 → 248.41 (-11.8%) | 3.30 → 3.29 (-0.4%) | 34.75 → 35.00 (+0.7%) | 26.39 → 26.53 (+0.5%) |
| macOS arm64 | 53.59 → 51.88 (-3.2%) | 149.72 → 119.10 (-20.5%) | 1.93 → 2.23 (+15.9%) | 23.30 → 23.29 (-0.1%) | 32.37 → 23.80 (-26.5%) |

## Large streaming thumbnails

Elapsed time in milliseconds for a single native 256-pixel thumbnail of generated 24-bit BMP data, 1.3.2 → 1.3.3. The reader generated constant scanlines in memory. These tests exercise the complete reduction, check every output byte and enforce a 512 KiB limit per read. They exclude physical disk latency. The single timing pair is indicative only.

| Platform | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 51.47 → 59.11 (+14.8%) | 65.46 → 65.43 (-0.1%) | 100.55 → 101.13 (+0.6%) | 208.52 → 201.87 (-3.2%) |
| Windows ARM64 | 63.13 → 65.36 (+3.5%) | 80.18 → 79.97 (-0.3%) | 114.11 → 114.49 (+0.3%) | 227.64 → 228.18 (+0.2%) |
| macOS arm64 | 44.24 → 35.75 (-19.2%) | 55.54 → 41.63 (-25.0%) | 103.16 → 87.58 (-15.1%) | 192.81 → 171.24 (-11.2%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.3.2 → 1.3.3 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 66.89 → 59.81 | 62.74 → 63.92 | 68.10 → 67.60 |
| Windows ARM64 | 66.13 → 56.26 | 55.97 → 54.99 | 59.04 → 56.91 |
| macOS arm64 | 802.32 → 329.71 | 401.98 → 407.63 | 680.36 → 775.54 |

The native 1.3.3 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.85 | 7.90 | 7.90 | 934.147 |
| Windows ARM64 | 9.38 | 9.43 | 9.43 | 624.215 |
| macOS arm64 | 6.31 | 6.31 | 6.31 | 377.706 |

## Binary sizes

KiB, 1.3.2 → 1.3.3. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6772.0 → 6787.0 | 4613.5 → 4628.0 | 12858.0 → 12887.0 | 458.5 → 458.5 |
| Windows ARM64 | 6326.0 → 6340.0 | 4183.0 → 4196.0 | 11967.0 → 11994.0 | 458.0 → 458.0 |
| macOS arm64 | 5627.2 → 5959.6 | 5032.6 → 5360.9 | 5532.5 → 5685.9 | — |

## Animation and thumbnail rendering

Times in microseconds, 1.3.2 → 1.3.3. Lower is better. Both versions ran the same [timing code](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/55c665d7a31b37cc65ff8bea078b3228be8b1f176803cecbd3e2ddb319decf67/tests/stage28_render.cpp) on the same host in old, new, new, old order. Each entry averages two process medians after a warm-up. Every displayed pixel contributed to the verification hash outside the timed intervals. Sequence fingerprints agreed across the four runs on each system. These tests exclude file I/O, entropy decoding, display uploads, scheduling and monitor refresh.

### Changing frames

Each process advanced 32 frames and recorded the last 31 execution times. APNG used three different 1280 × 720 full-size SOURCE frames with PREVIOUS disposal and loop resets. The Lottie solid layer changed position on a 512 × 512 canvas. SVG translated 16 quadratic paths on the same canvas size. Direct APNG presentation reuses the existing pixel buffers. Sub-microsecond results primarily reflect control flow and timer resolution. Where the measured time rounded to zero the percentage is omitted.

| Platform | APNG playback | Lottie motion | SVG motion |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.100 → 0.100 (+0.00%) | 407.650 → 407.350 (-0.07%) | 862.900 → 865.900 (+0.35%) |
| Windows ARM64 | 0.100 → 0.100 (+0.00%) | 223.850 → 223.400 (-0.20%) | 767.650 → 772.800 (+0.67%) |
| macOS Apple silicon (arm64) | 0.208 → 0.125 (-40.05%) | 116.979 → 129.022 (+10.29%) | 500.687 → 503.521 (+0.57%) |

### Canvas, holds and thumbnails

The six historical cases use nine measured samples per process. The APNG canvas test copies into an independent canvas, even when the source is full-size. GIF uses an opaque palette frame. WebP overlays a mixed-alpha patch on a base frame. Lottie and SVG advance the clock through fixed positions. These hold times illustrate avoided work and do not predict continuous motion. The SVG thumbnail case parses and renders a fresh 128-pixel image.

| Platform | GIF | APNG canvas | WebP | Lottie hold | SVG hold | SVG thumbnail |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 267.300 → 266.400 (-0.34%) | 130.150 → 130.800 (+0.50%) | 334.150 → 324.000 (-3.04%) | 0.100 → 0.150 (+50.00%) | 0.050 → 0.050 (+0.00%) | 175.750 → 232.350 (+32.20%) |
| Windows ARM64 | 330.350 → 330.150 (-0.06%) | 114.950 → 114.250 (-0.61%) | 433.950 → 427.700 (-1.44%) | 0.100 → 0.150 (+50.00%) | 0.100 → 0.000 (timer limit) | 221.800 → 223.100 (+0.59%) |
| macOS Apple silicon (arm64) | 303.062 → 309.438 (+2.10%) | 69.624 → 97.041 (+39.38%) | 241.771 → 291.125 (+20.41%) | 0.042 → 0.104 (+148.810%) | 0.042 → 0.083 (+100.000%) | 96.146 → 107.979 (+12.31%) |

### Opaque thumbnail reduction

The 12 MP cases reduce 4,000 × 3,000 rows to 256 × 192 using the shell area filter. The timing includes accumulator setup and filtering of padded BGR and BGRX rows. It excludes decoding and IO. Lower times in microseconds are better.

| Platform | BGR | BGRX |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 4879.250 → 4980.400 (+2.07%) | 5468.900 → 5342.050 (-2.32%) |
| Windows ARM64 | 4086.150 → 4179.500 (+2.28%) | 4189.050 → 4161.000 (-0.67%) |
| macOS Apple silicon (arm64) | 2314.396 → 4297.250 (+85.67%) | 2433.208 → 4781.750 (+96.52%) |

## Apple silicon GIF display preparation

The native 12-frame, 800 × 600 GIF in CPV-2 was decoded before timing. Each process measured sixteen loops after a warm-up and retained all twelve original images for the lifetime check. The timer includes advancement and creation of the Core Graphics image for each frame. It excludes entropy decoding, drawing to a window, delays and the pixel check. The final column gives the ratio of mean loop medians. All times are milliseconds for a complete loop.

| Order | 1.3.2 | 1.3.3 | Time change |
| --- | ---: | ---: | ---: |
| 1.3.2 first | 1.3880 | 1.4701 | +5.9% |
| 1.3.3 first | 1.2561 | 1.2923 | +2.9% |
| Both orders | 1.3221 | 1.3812 | +4.5% |

## Per-case results


### Windows x64 (AMD64)

[Actions run 51939903180](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51939903180) · AMD EPYC 9V74 80-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 15410.2, 17209.0, 17285.6, 16199.0.
Peak working set in MiB for the entire benchmark in that order was 584.4, 584.1, 584.0, 584.4. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.2 | Median 1.3.3 | Time change | p95 1.3.2 | p95 1.3.3 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 58.48 | 55.38 | -5.3% | 63.74 | 55.58 |
| JPEG 24 MP progressive | 215.09 | 203.32 | -5.5% | 224.14 | 212.16 |
| JPEG 48 MP baseline | 168.16 | 147.09 | -12.5% | 179.21 | 155.00 |
| PNG 4 MP RGB | 10.76 | 10.76 | -0.0% | 11.71 | 11.51 |
| PNG 12 MP RGBA | 60.30 | 58.78 | -2.5% | 70.81 | 59.01 |
| WebP 4 MP lossless | 7.34 | 7.39 | +0.7% | 7.40 | 7.49 |
| WebP 12 MP lossy | 271.69 | 268.64 | -1.1% | 283.63 | 270.55 |
| HEIC 12 MP 8-bit | 238.97 | 180.07 | -24.6% | 251.21 | 183.69 |
| HEIC 48 MP 10-bit | 1051.03 | 795.78 | -24.3% | 1101.40 | 805.69 |
| AVIF 4 MP 8-bit | 276.34 | 224.82 | -18.6% | 282.63 | 226.33 |
| AVIF 12 MP 10-bit | 969.82 | 753.95 | -22.3% | 975.21 | 761.19 |
| JPEG XL 12 MP lossy | 186.22 | 189.66 | +1.8% | 202.31 | 200.39 |
| JPEG XL 24 MP lossless | 664.00 | 661.57 | -0.4% | 668.42 | 679.18 |
| BMP 12 MP | 7.83 | 7.71 | -1.6% | 8.00 | 7.84 |
| BMP 48 MP | 30.43 | 30.26 | -0.6% | 30.77 | 32.29 |
| JPEG 256 px | 19.28 | 19.16 | -0.6% | 19.49 | 20.79 |
| PNG 256 px | 47.74 | 47.39 | -0.7% | 49.87 | 47.58 |
| WebP 256 px | 280.57 | 276.03 | -1.6% | 286.72 | 284.87 |
| HEIC 256 px | 226.93 | 187.34 | -17.4% | 230.85 | 192.35 |
| AVIF 256 px | 278.84 | 227.69 | -18.3% | 285.83 | 237.84 |
| JPEG XL 256 px | 189.68 | 191.45 | +0.9% | 192.18 | 198.75 |
| GIF 256 px | 1.59 | 1.64 | +3.0% | 1.61 | 1.69 |
| Animated WebP 256 px | 13.63 | 14.03 | +2.9% | 14.17 | 14.20 |
| APNG 256 px | 7.90 | 7.95 | +0.6% | 7.98 | 8.15 |
| BMP 256 px | 7.92 | 7.76 | -2.1% | 8.19 | 7.90 |
| GIF 800 x 600 | 3.45 | 3.34 | -3.3% | 3.51 | 3.45 |
| Animated WebP 1080p | 49.65 | 49.97 | +0.6% | 51.65 | 52.33 |
| APNG 1080p | 35.07 | 34.80 | -0.8% | 35.59 | 35.38 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 59.106 ms
200 MP, 600004112 bytes, peak read 480000, 256px 65.4273 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 201.871 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 101.134 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51939903180](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51939903180) · Cobalt 100 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 17443.4, 18225.2, 18332.1, 17435.8.
Peak working set in MiB for the entire benchmark in that order was 592.9, 590.0, 589.7, 587.0. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.2 | Median 1.3.3 | Time change | p95 1.3.2 | p95 1.3.3 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 69.36 | 68.41 | -1.4% | 71.19 | 69.79 |
| JPEG 24 MP progressive | 171.72 | 170.49 | -0.7% | 177.09 | 173.21 |
| JPEG 48 MP baseline | 144.59 | 139.69 | -3.4% | 146.36 | 142.51 |
| PNG 4 MP RGB | 9.10 | 8.91 | -2.0% | 9.16 | 8.98 |
| PNG 12 MP RGBA | 62.72 | 62.74 | +0.0% | 63.02 | 63.27 |
| WebP 4 MP lossless | 6.66 | 6.66 | -0.1% | 6.69 | 6.70 |
| WebP 12 MP lossy | 219.03 | 218.86 | -0.1% | 221.70 | 220.17 |
| HEIC 12 MP 8-bit | 259.39 | 225.88 | -12.9% | 261.79 | 226.76 |
| HEIC 48 MP 10-bit | 968.84 | 838.68 | -13.4% | 971.23 | 840.56 |
| AVIF 4 MP 8-bit | 257.70 | 213.17 | -17.3% | 257.96 | 213.58 |
| AVIF 12 MP 10-bit | 872.21 | 691.92 | -20.7% | 873.41 | 693.32 |
| JPEG XL 12 MP lossy | 176.14 | 175.43 | -0.4% | 176.64 | 178.73 |
| JPEG XL 24 MP lossless | 449.45 | 448.95 | -0.1% | 460.68 | 452.06 |
| BMP 12 MP | 6.27 | 6.48 | +3.3% | 6.41 | 6.51 |
| BMP 48 MP | 26.01 | 25.84 | -0.6% | 26.34 | 26.99 |
| JPEG 256 px | 21.35 | 21.26 | -0.4% | 21.40 | 21.45 |
| PNG 256 px | 57.33 | 57.63 | +0.5% | 58.44 | 57.89 |
| WebP 256 px | 223.40 | 222.42 | -0.4% | 224.77 | 223.66 |
| HEIC 256 px | 282.46 | 248.64 | -12.0% | 283.46 | 249.54 |
| AVIF 256 px | 263.09 | 218.54 | -16.9% | 266.29 | 218.98 |
| JPEG XL 256 px | 179.59 | 183.95 | +2.4% | 180.28 | 187.36 |
| GIF 256 px | 1.02 | 1.20 | +17.5% | 1.08 | 1.22 |
| Animated WebP 256 px | 13.38 | 13.45 | +0.5% | 13.70 | 13.58 |
| APNG 256 px | 7.59 | 7.57 | -0.3% | 7.68 | 7.61 |
| BMP 256 px | 8.19 | 8.23 | +0.5% | 8.33 | 8.47 |
| GIF 800 x 600 | 2.85 | 2.93 | +2.8% | 2.91 | 3.06 |
| Animated WebP 1080p | 34.55 | 34.84 | +0.8% | 34.73 | 34.89 |
| APNG 1080p | 26.17 | 26.32 | +0.5% | 26.41 | 26.40 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 65.3557 ms
200 MP, 600004112 bytes, peak read 480000, 256px 79.9739 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 228.175 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 114.488 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51939903180](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51939903180) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 22016.4, 24096.4, 24047.5, 24600.9.
Peak working set in MiB for the entire benchmark in that order was 1083.3, 1097.2, 1097.4, 1097.0. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.2 | Median 1.3.3 | Time change | p95 1.3.2 | p95 1.3.3 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 62.22 | 45.87 | -26.3% | 130.59 | 54.95 |
| JPEG 24 MP progressive | 144.93 | 153.46 | +5.9% | 181.47 | 183.18 |
| JPEG 48 MP baseline | 101.41 | 103.56 | +2.1% | 148.95 | 137.06 |
| PNG 4 MP RGB | 5.54 | 6.59 | +18.9% | 6.31 | 8.44 |
| PNG 12 MP RGBA | 64.77 | 85.48 | +32.0% | 84.66 | 101.36 |
| WebP 4 MP lossless | 3.91 | 5.49 | +40.4% | 4.41 | 6.19 |
| WebP 12 MP lossy | 115.13 | 116.97 | +1.6% | 161.70 | 133.72 |
| HEIC 12 MP 8-bit | 172.23 | 181.13 | +5.2% | 199.28 | 187.17 |
| HEIC 48 MP 10-bit | 699.53 | 563.17 | -19.5% | 913.18 | 727.51 |
| AVIF 4 MP 8-bit | 226.52 | 143.99 | -36.4% | 262.60 | 174.70 |
| AVIF 12 MP 10-bit | 682.08 | 455.20 | -33.3% | 869.31 | 507.64 |
| JPEG XL 12 MP lossy | 107.66 | 141.40 | +31.3% | 136.43 | 191.29 |
| JPEG XL 24 MP lossless | 445.08 | 423.41 | -4.9% | 562.05 | 538.38 |
| BMP 12 MP | 4.06 | 3.24 | -20.2% | 4.25 | 3.42 |
| BMP 48 MP | 11.67 | 11.74 | +0.5% | 13.82 | 14.78 |
| JPEG 256 px | 22.81 | 18.10 | -20.7% | 26.75 | 21.19 |
| PNG 256 px | 66.28 | 55.90 | -15.7% | 78.20 | 64.07 |
| WebP 256 px | 137.07 | 112.90 | -17.6% | 154.48 | 130.44 |
| HEIC 256 px | 194.35 | 124.79 | -35.8% | 262.38 | 157.16 |
| AVIF 256 px | 188.37 | 137.97 | -26.8% | 215.74 | 149.75 |
| JPEG XL 256 px | 112.84 | 127.84 | +13.3% | 161.45 | 149.08 |
| GIF 256 px | 0.55 | 0.75 | +37.1% | 0.64 | 0.86 |
| Animated WebP 256 px | 7.05 | 7.39 | +4.9% | 8.15 | 7.82 |
| APNG 256 px | 6.26 | 8.23 | +31.4% | 7.92 | 9.32 |
| BMP 256 px | 4.61 | 4.33 | -6.2% | 4.85 | 5.17 |
| GIF 800 x 600 | 3.49 | 3.02 | -13.6% | 3.68 | 3.75 |
| Animated WebP 1080p | 30.62 | 27.95 | -8.7% | 38.28 | 29.28 |
| APNG 1080p | 29.47 | 28.05 | -4.8% | 35.44 | 29.57 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 35.7543 ms
200 MP, 600004112 bytes, peak read 480000, 256px 41.631 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 171.244 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 87.5801 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The [same Apple silicon runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51939903180) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.3.3, 1.3.2, 1.3.2, 1.3.3 order were 26950.4, 28776.6, 26294.1, 27379.9. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 23608.27 → 23893.12 (+1.2%) | 27828.23 → 27928.96 (+0.4%) | 93394.25 → 73794.32 (-21.0%) | 27535.35 → 27165.15 (-1.3%) |

| Case | Median 1.3.2 | Median 1.3.3 | Time change | p95 1.3.2 | p95 1.3.3 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 42.62 | 44.61 | +4.7% | 49.00 | 46.59 |
| JPEG 24 MP progressive | 118.78 | 122.36 | +3.0% | 134.21 | 162.65 |
| JPEG 48 MP baseline | 80.80 | 104.99 | +30.0% | 85.63 | 128.90 |
| PNG 4 MP RGB | 5.07 | 6.36 | +25.4% | 5.85 | 7.10 |
| PNG 12 MP RGBA | 56.41 | 57.64 | +2.2% | 63.09 | 64.23 |
| WebP 4 MP lossless | 3.53 | 3.93 | +11.4% | 3.64 | 4.01 |
| WebP 12 MP lossy | 88.25 | 114.13 | +29.3% | 96.99 | 133.98 |
| HEIC 12 MP 8-bit | 151.29 | 128.02 | -15.4% | 161.11 | 156.47 |
| HEIC 48 MP 10-bit | 584.69 | 428.98 | -26.6% | 629.55 | 519.97 |
| AVIF 4 MP 8-bit | 188.54 | 116.40 | -38.3% | 210.25 | 121.77 |
| AVIF 12 MP 10-bit | 562.03 | 411.66 | -26.8% | 609.26 | 438.41 |
| JPEG XL 12 MP lossy | 102.84 | 99.69 | -3.1% | 115.02 | 104.74 |
| JPEG XL 24 MP lossless | 458.37 | 481.02 | +4.9% | 565.29 | 539.94 |
| BMP 12 MP | 3.27 | 3.96 | +20.8% | 3.74 | 4.50 |
| BMP 48 MP | 10.85 | 11.62 | +7.1% | 12.40 | 14.13 |
| JPEG 256 px | 16.03 | 19.28 | +20.3% | 18.36 | 19.94 |
| PNG 256 px | 56.02 | 53.69 | -4.2% | 61.05 | 60.07 |
| WebP 256 px | 105.45 | 104.74 | -0.7% | 118.38 | 117.21 |
| HEIC 256 px | 153.08 | 138.25 | -9.7% | 163.98 | 161.25 |
| AVIF 256 px | 172.68 | 132.12 | -23.5% | 184.04 | 147.82 |
| JPEG XL 256 px | 107.19 | 104.62 | -2.4% | 112.91 | 109.63 |
| GIF 256 px | 0.80 | 0.86 | +7.9% | 0.84 | 0.89 |
| Animated WebP 256 px | 6.86 | 6.89 | +0.5% | 7.74 | 6.96 |
| APNG 256 px | 6.52 | 6.19 | -4.9% | 7.18 | 6.62 |
| BMP 256 px | 3.93 | 4.62 | +17.6% | 4.96 | 5.40 |
| GIF 800 x 600 | 2.49 | 2.82 | +13.2% | 2.83 | 2.98 |
| Animated WebP 1080p | 26.33 | 32.55 | +23.6% | 29.46 | 36.49 |
| APNG 1080p | 23.40 | 33.02 | +41.1% | 32.13 | 36.11 |

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51939903180) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.2, 1.3.3, 1.3.3, 1.3.2 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.2 sum (ms) | 1.3.3 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1585.63 | 1546.16 | -2.5% | +6.8% |
| 96 px | 10 | 710.55 | 600.80 | -15.4% | -6.9% |
| 128 px | 10 | 712.03 | 632.48 | -11.2% | -2.6% |
| 256 px | 10 | 698.54 | 585.56 | -16.2% | -11.8% |
| 512 px | 10 | 695.11 | 635.79 | -8.5% | -0.9% |
| 1024 px | 10 | 764.52 | 702.02 | -8.2% | -2.6% |
| All thumbnails | 50 | 3580.75 | 3156.66 | -11.8% | -5.0% |

Maximum individual process peak RSS in execution order (MiB) was 382.9, 383.1, 383.2, 381.7. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.2 → 1.3.3 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.38 → 0.34 | 24.83 → 22.17 | 22.26 → 26.55 | 23.51 → 21.73 | 32.19 → 38.91 | 63.21 → 68.29 |
| JPEG 24 MP progressive | 158.62 → 163.92 | — | — | — | — | — |
| JPEG 48 MP baseline | 129.04 → 116.06 | — | — | — | — | — |
| PNG 4 MP RGB | 0.09 → 0.10 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.51 → 0.74 | 56.24 → 60.32 | 54.32 → 61.61 | 60.64 → 65.22 | 61.10 → 68.55 | 76.77 → 74.60 |
| WebP 4 MP lossless | 0.16 → 0.21 | — | — | — | — | — |
| WebP 12 MP lossy | 0.22 → 0.20 | 130.53 → 96.62 | 111.45 → 101.68 | 118.86 → 97.44 | 98.58 → 103.16 | 103.83 → 112.67 |
| HEIC 12 MP 8-bit | 0.10 → 0.10 | 197.60 → 148.53 | 216.88 → 174.91 | 188.28 → 129.61 | 181.11 → 147.85 | 189.45 → 146.24 |
| HEIC 48 MP 10-bit | 715.75 → 644.86 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.08 → 0.05 | 172.60 → 137.46 | 182.11 → 131.25 | 176.69 → 140.98 | 192.97 → 139.65 | 177.39 → 142.86 |
| AVIF 12 MP 10-bit | 0.15 → 0.16 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.14 → 0.15 | 103.83 → 112.22 | 102.63 → 112.27 | 104.61 → 106.11 | 101.07 → 107.52 | 109.61 → 110.00 |
| JPEG XL 24 MP lossless | 534.87 → 551.83 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.49 → 0.65 | 0.66 → 0.50 | 1.26 → 0.89 | 1.63 → 1.30 | 0.31 → 0.29 |
| Animated WebP 1080p | — | 8.79 → 8.10 | 8.36 → 8.46 | 9.41 → 8.41 | 9.86 → 10.12 | 12.77 → 12.53 |
| APNG 1080p | — | 7.36 → 6.67 | 6.26 → 6.47 | 6.39 → 6.42 | 7.80 → 8.18 | 10.07 → 10.23 |
| BMP 12 MP | 9.78 → 14.06 | 8.28 → 8.06 | 7.10 → 8.76 | 8.89 → 8.75 | 8.80 → 10.55 | 21.11 → 24.31 |
| BMP 48 MP | 35.75 → 53.38 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51939903180) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.3, 1.3.2, 1.3.2, 1.3.3 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.2 sum (ms) | 1.3.3 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1513.93 | 1287.30 | -15.0% | -2.3% |
| 96 px | 10 | 731.34 | 607.00 | -17.0% | -12.2% |
| 128 px | 10 | 720.65 | 632.22 | -12.3% | -6.8% |
| 256 px | 10 | 765.60 | 630.78 | -17.6% | -9.3% |
| 512 px | 10 | 750.36 | 665.29 | -11.3% | -5.4% |
| 1024 px | 10 | 830.73 | 715.95 | -13.8% | -5.5% |
| All thumbnails | 50 | 3798.69 | 3251.24 | -14.4% | -7.9% |

Maximum individual process peak RSS in execution order (MiB) was 381.8, 381.7, 381.9, 381.7. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.2 → 1.3.3 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.37 → 0.37 | 26.58 → 18.00 | 21.40 → 18.20 | 21.64 → 18.06 | 32.49 → 31.39 | 54.34 → 55.89 |
| JPEG 24 MP progressive | 189.47 → 158.79 | — | — | — | — | — |
| JPEG 48 MP baseline | 140.85 → 125.46 | — | — | — | — | — |
| PNG 4 MP RGB | 0.17 → 0.16 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.93 → 0.75 | 80.40 → 77.58 | 72.61 → 69.34 | 85.91 → 71.95 | 89.96 → 82.33 | 97.37 → 98.37 |
| WebP 4 MP lossless | 0.29 → 0.18 | — | — | — | — | — |
| WebP 12 MP lossy | 0.25 → 0.26 | 153.76 → 143.10 | 150.60 → 159.70 | 159.18 → 146.13 | 143.27 → 148.75 | 152.46 → 143.37 |
| HEIC 12 MP 8-bit | 0.08 → 0.10 | 166.96 → 131.56 | 179.75 → 131.67 | 198.10 → 149.73 | 188.25 → 152.32 | 202.29 → 141.86 |
| HEIC 48 MP 10-bit | 682.42 → 548.24 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.07 → 0.07 | 178.96 → 121.26 | 173.86 → 136.44 | 185.37 → 128.20 | 174.64 → 130.40 | 186.41 → 135.81 |
| AVIF 12 MP 10-bit | 0.14 → 0.16 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.13 → 0.12 | 104.06 → 95.25 | 101.74 → 95.92 | 94.02 → 94.60 | 95.79 → 93.93 | 100.80 → 101.33 |
| JPEG XL 24 MP lossless | 457.07 → 390.62 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.39 → 0.38 | 0.41 → 0.41 | 0.55 → 0.55 | 0.71 → 0.72 | 0.27 → 0.27 |
| Animated WebP 1080p | — | 8.02 → 7.92 | 7.98 → 7.73 | 8.14 → 8.33 | 10.38 → 8.84 | 14.20 → 11.57 |
| APNG 1080p | — | 6.24 → 5.82 | 6.23 → 5.93 | 6.09 → 6.60 | 7.78 → 7.53 | 8.71 → 9.66 |
| BMP 12 MP | 8.79 → 13.12 | 5.96 → 6.12 | 6.06 → 6.88 | 6.61 → 6.62 | 7.09 → 9.08 | 13.88 → 17.82 |
| BMP 48 MP | 32.89 → 48.90 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.3.3) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51942745568) · [Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.3.3)

The publication job verified the tag against the exported production tree, the contents of the three source packages, the installer payloads and the six uploaded digests. The 1.3.2 update parser selected the correct installer URL, SHA-256 and size for each Windows architecture from the published release metadata. With 1.3.3 as the installed version, it reported no newer release.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.3.3-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.3/ClassicPhotoViewer-1.3.3-Windows-ARM64-source.zip) | 1,662,478 | `b5a08227259ffc8b1ac95279cc0277cea9fede6e03010264049965f0f97a573b` |
| [ClassicPhotoViewer-1.3.3-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.3/ClassicPhotoViewer-1.3.3-Windows-x64-AMD64-source.zip) | 1,665,803 | `7da43f757a3f909e71f2ee2683dd3f04e0a98de63d3c45f6ff43d29093badc5d` |
| [ClassicPhotoViewer-1.3.3-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.3/ClassicPhotoViewer-1.3.3-macOS-Apple-silicon-arm64-source.zip) | 1,506,752 | `84a0e7855a1859496f6ef6b078682bebabca120d4bb22f331c79a1b5c866088d` |
| [ClassicPhotoViewer-1.3.3-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.3/ClassicPhotoViewer-1.3.3-macOS-Apple-silicon-arm64.pkg) | 5,822,329 | `2e3bd822772567358ff4f727816156ddc1aaa0aaf9614cafb69063124f1d6f6b` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.3/ClassicPhotoViewerSetup-arm64.exe) | 12,281,856 | `8427906443fe833532296369e770c8c44c7a38cb3c62996878298f233d4b58ed` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.3/ClassicPhotoViewerSetup.exe) | 13,196,288 | `2435f4da38ab1fef0a3a0a5cc5213b09f4e1e0e3fada88703a9f69797ddc483b` |
