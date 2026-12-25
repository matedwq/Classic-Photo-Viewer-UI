# Classic Photo Viewer UI 1.0.6 · Stage 27

[Roadmap](ROADMAP_AFTER_1.0.0.md) · [Previous qualification](STAGE_26.md) · [Format inventory](FORMAT_AUDIT_1.0.0.md)

Windows x64 (AMD64), Windows ARM64 and macOS Apple silicon (arm64) share the same project-owned C++23 sensor decoder and renderer. The installed binaries have no new codec dependencies. External tools mentioned here ran only during offline testing.

## 1.0.4 · Profiles and unpacking

* Added 39 camera and mode records, six CR2 records and three Raspberry Pi module descriptions. These are mode counts. Some describe another size, aspect ratio, bit depth or compression option on a previously supported body.
* Added Canon EOS 2000D, 800D, Kiss X9 and M3 and PowerShot G1 X Mark III and G9 X Mark II records. The lookup checks the camera ID, model, colour data version and length before reading the white balance table.
* Added Sony FX2, RX1R III, α1 II, α9 III and ZV-E10 II modes. The same padded geometry can carry either a Bayer mosaic or reduced 4:2:2 data. The encoded depth and packing distinguish them. The α1 II uses two possible origins for the 4320 × 2880 crop.
* Extended Nikon Z50 II support to full-width and widescreen NEFs, including high-efficiency streams. The Z fc reader checks for packed 12-bit pairs with an exact row footprint when compression metadata has no predictor table.
* Extended Panasonic RW2, OM System ORF and Fujifilm X-M5 coverage. The RW2 v8 reader validates the full two-dimensional stripe grid before parallel decoding. It bounds entropy reads by the next physical stripe even when the declared trailer crosses that boundary. A larger sensor budget applies only to the 16296 × 10856 S1R II layout at 14 bits.
* The legacy Raspberry Pi camera app records a JPEG followed by Bayer data. Model, length and sensor header checks distinguish this from ordinary JPEGs. IMX477 uses MIPI RAW12, IMX219 and OV5647 use RAW10. The viewer skips sensor padding and applies the sensor phase, black level, colour transform and capture gains. The thumbnail reader checks the remote block header before fetching the JPEG prefix. It does not have to read the full sensor payload.

## 1.0.5 · Bayer and X-Trans

Bayer rows use alternating specialized green and chromatic sites. Edge decisions compare same-channel differences in linear light. The full X-Trans stencil repeats over 36 phases and five buffered rows. At red and blue sites the renderer precomputes distances to the nearest green brackets. It interpolates along a distinct edge, accounting for asymmetric spacing. Ambiguous neighbourhoods retain the wider filter. No new step reduces the frame dimensions for speed.

## 1.0.6 · Stacked sensors, colour and orientation

Quattro uses its full-density blue layer to guide interpolation of the two sparse layers. A contrast check in each sparse channel limits colour transfer from blue-only detail. Sampled sites stay intact. Per-row orientation offsets extend the direct rendering path to rotated and mirrored photos. Tests compare all eight orientations on four Bayer phases, X-Trans and a sparse Quattro fixture, including odd active-area offsets for CFA images.

Colour is a display rendering. Camera-specific processing such as local tone curves, noise reduction and lens shading can differ from the manufacturer's software. Foveon colour estimation remains approximate. Sparse channels and reduced in-camera modes contain less information than a full three-channel capture. Unsupported modes can still use an embedded preview. A preview alone is never counted as a successful sensor decode.

## Real camera files

The Linux x86-64 camera survey used 171 distinct public files from [raw.pixls.us](https://raw.pixls.us/), with 89 distinct camera identifiers. Each download was verified by SHA-256. The same native probe exercised sensor unpacking, the viewer and the seekable thumbnail stream. A JPEG-only input with a DNG suffix was excluded from the sensor count. It still opened as a JPEG. The survey deliberately focused on unhandled modes, so its percentages do not estimate the camera market.

| Result on the same files | 1.0.3 | 1.0.6 |
| --- | ---: | ---: |
| Successful full sensor unpacks | 109 | 171 |
| Previously readable sensor streams with identical words | 109 | 109 |

The 62 additions cover 30 camera identifiers. The viewer opened every one from sensor data. The 256 px thumbnail path used a camera JPEG in all 62 cases.

| Additional sensor decodes | Files |
| --- | ---: |
| Sony ARW | 21 |
| Panasonic RW2 | 17 |
| Raspberry Pi RAW | 7 |
| Canon CR2 | 6 |
| OM System ORF | 5 |
| Nikon NEF | 5 |
| Fujifilm RAF | 1 |

[Per-file manifest and sensor hashes](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/stage27/1.0.6/docs/stage27-camera.csv) · [X3F and SRF checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/stage27/1.0.6/docs/stage27-stacked.csv) · [Offline probe](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/stage27/1.0.6/tests/p60_raw_probe.cpp)

* An external reference decoder agreed on 161 complete unprocessed arrays, including the original storage padding where applicable. Two OV5647 cases agreed on every active site after excluding the row padding. The three-channel Nikon COOLSCAN IV ED output matched the external RGB values after expanding the upper eight bits by 257 and dropping the unused fourth channel.
* For DC-S1RM2 sample 7724, the external decoder rejected the layout. A separate scalar C++ checker walked individual bits at absolute file positions and predicted each sample directly from neighbours. It matched all 176,909,376 samples across eight stripes. The same checker matched the independent reference on two single-band 96 MP captures. This is an internal cross-check.
* Six Nikon Z50 II and Z6 III files (7764, 7766, 7769, 7770, 7811, 7815) had no independent array reference. Native opening, sensor geometry, deterministic rendering and thumbnail output are covered. Three of these files already had working sensor decodes in 1.0.3.
* The second optimisation pass reuses Quattro columns, handles two-site midpoints directly, specializes common X-Trans tap counts and preserves the contiguous upright Bayer path. It passed a byte comparison against the first Stage 27 renderer on 224 deterministic inputs, including arbitrary samples, all orientations, crops and odd output sizes. The two passes also agreed on full-image and thumbnail fingerprints across the 171 files and the additional 100 X3F and two SRF inputs.

## Verification

[Optimised revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/b341eced1a15947f2d00e09d70e4c4aa023be8b9affca16e6cc62989da90905d) · [Apple runner revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/0ea15a9aa75c7ec701a17e3282de1304a7c3b906936f3ab857554fe3a158c24a). The two trees have identical C++ code, platform projects, CMake configuration and tests. The Apple workflow ran separately after runner allocation timeouts. It uses the same source files and performs packaging after the test pass.

| Platform | Tests | Job |
| --- | ---: | --- |
| Windows x64 (AMD64) | 177 | [Native suite](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51735998751/job/159935690076) |
| Windows ARM64 | 177 | [Native suite](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51735998751/job/159935690019) |
| macOS Apple silicon arm64 | 172 | [Native suite, application and package](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51738120153/job/159942449977) |
| Linux x86-64 and arm64 | 171 each | [x86-64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51735998751/job/159935689759) and [arm64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51735998751/job/159935690074) |

The [Windows source kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51735998987) and the Apple silicon kit were built independently. The suites cover shared decoder code on the listed hosted CPUs. Explorer and Finder behaviour can depend on machine policy, local caches and installed extensions. We did not test every GPU, camera firmware, camera setting, processor generation or monitor.

### Offline comparisons

The complete public compatibility run was repeated after renderer tuning. The specialist comparisons cover the shared Stage 27 sources. The last tuning change only touched the RAW rendering loop. The extra camera replay compares that change directly.

* The document set retained the same display and thumbnail fingerprints across 668 files. Of these, 417 were readable and 418 returned a thumbnail.
* The layer and painting set retained 533 readable files and thumbnails out of 536, including 32 preview results. All reported fingerprints matched 1.0.3.
* All 109 public MIFF, MPO and JPS samples opened with thumbnails. Generated cases included 100 MIFF, 100 QTIF and 100 Type 1 CALS files. A second CALS encoder changed the binary test pattern on conversion. Decoding those files with a separate reference reader confirmed the viewer’s raster on all 100 encoded files.
* The 12 HEIC, 12 AVIF and 12 JPEG XL pairs retained the same image and thumbnail fingerprints. Separate AVIF checks exercised rotation and both mirror axes.

These additional checks ran on Linux x86-64. The sets overlap. Some include deliberately invalid or unsupported data. A matching rejection counts toward compatibility, but does not count as an opened file.

| Suite | Result |
| --- | --- |
| General compatibility | The reference outcomes matched on all 2,736 inputs. 2,718 were readable and 18 were known failures. The animation probe visited 12,123 frames. A separate set of 1,002 inputs matched at five thumbnail sizes, with 979 readable including partial images and posters. Another public set retained 257 readable and 16 expected rejections. |
| Professional and scientific | 1,071 inputs produced 1,038 displays and 1,039 thumbnails. All 1,962 specialist comparisons and 1,797 five-size thumbnail comparisons matched 1.0.3. Further coverage included 1,200 specialist pixel cases, 900 scientific and medical cases, 63 JPEG XT base images with thumbnails, 40 JP2 checks and 102 X3F and SRF files. |
| Raster and HDR | 144 JPEG groups, 3,412 exact TIFF matches and 237 malformed TIFF rejections. 2,100 generated rasters checked for display and two thumbnail sizes. JPEG XR suites included 66 linear images. Other checks covered ICC and transfer ramps, EXR B44, B44A, DWAA and DWAB, multipart and deep data, ACES and exchange primaries. |
| Animation | 135 GIF and 100 APNG playback logs matched. Three suites of 100 AVIS sequences and a 72-frame streaming test passed pixel and timing checks. The WebP checks covered 300 animations with 17,403 frames and seven additional YTLR animations with 337 frames. |
| Vectors and motion | 1,689 inputs yielded 1,546 matching readable files and the same 143 known failures. The playback probe visited 76,479 frames. Frame counts, durations and reported image and thumbnail fingerprints matched 1.0.3. |

## Time to render the same sensor rasters

Both builds used the same offline C++ chart generator. Each 2048 × 1536 frame contains a monochrome step chart and a textured colour gradient. Portrait rotates the Bayer chart by 90°. Generation, file I/O, sensor unpacking and checks are outside this timer. One warm-up precedes five renders. Repetitions within each build must be pixel-identical. The result is the mean of two medians in milliseconds, ordered 1.0.3, 1.0.6, 1.0.6, 1.0.3. Lower is faster. The chart uses directional Bayer in both versions. This isolates rendering and does not predict every camera workload.

| Platform | Bayer | Portrait | X-Trans | Foveon | Quattro |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 27.46 → 26.61 (-3.1%) | 37.83 → 29.52 (-22.0%) | 45.91 → 46.77 (+1.9%) | 20.55 → 20.63 (+0.4%) | 33.86 → 25.66 (-24.2%) |
| Windows ARM64 | 18.63 → 19.18 (+2.9%) | 27.91 → 19.76 (-29.2%) | 34.68 → 38.66 (+11.5%) | 14.44 → 14.43 (-0.1%) | 23.07 → 16.33 (-29.2%) |
| macOS arm64 | 19.77 → 19.45 (-1.6%) | 27.23 → 16.99 (-37.6%) | 35.13 → 31.92 (-9.2%) | 14.18 → 14.68 (+3.6%) | 20.55 → 15.56 (-24.3%) |

The chart check sums absolute green-channel differences from the interior of each flat patch. It excludes crossing edges, outer borders, the textured half and the rotated timing case. A zero error only establishes that the smooth patches reached the vertical edge in this pattern. The test does not establish colour accuracy for all scenes.

All three runners measured the same change in the chart error. The X-Trans sum went from 2,775,360 to zero, and the Quattro sum went from 4,805,136 to zero. On Windows the X-Trans edge reconstruction increased render time. This release retains that reconstruction on all three platforms. The Quattro and portrait cases took less time on all three hosts.

## Opening camera files on Linux x86-64

The native Release probes ran on one four-CPU Linux host using resident input. Each file was tested in the order 1.0.3, 1.0.6, 1.0.6, 1.0.3 and then the reverse. A second pass reversed both file order and version order. Each cell shows the median of eight timings per version in milliseconds. First the seekable stream produces a 256 px thumbnail. Then the viewer decodes from memory. The probe excludes program launch, file transfer and hashing. These timings illustrate file-specific costs. The three Windows and macOS comparisons above use their own CPU and scheduler.

| Format | Input SHA-256 prefix | Viewer pixels | Open 1.0.3 | Open 1.0.6 | Thumb 1.0.3 | Thumb 1.0.6 | Bytes read 1.0.3 → 1.0.6 |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| NEF | d7df224b3535427a | 7378×4924 | 477.23 | 669.58 | 4.28 | 4.71 | 327,696 → 327,696 |
| CR3 | 04f90e1d836c7efb | 4000×6000 | 675.96 | 407.50 | 108.67 | 113.76 | 6,242,202 → 6,242,202 |
| ARW | 8c70c020d0fdec94 | 2608×3880 | 242.84 | 282.09 | 14.92 | 14.35 | 668,592 → 668,592 |
| CR2 | 2e2ead3926383a4b | 5472×3648 | 565.21 | 726.40 | 79.83 | 70.82 | 2,712,040 → 2,712,040 |
| ORF | 93ba141f0ad3c18f | 3720×2800 | 284.77 | 351.01 | 12.48 | 14.29 | 415,261 → 415,261 |
| RAF | cc53a906503d65be | 4952×3288 | 259.97 | 392.11 | 19.55 | 17.22 | 630,801 → 630,801 |
| RW2 | 8c0406cf4078b9a0 | 4592×3072 | 161.28 | 231.77 | 16.55 | 17.00 | 527,376 → 527,376 |
| PEF | 04a738904a642abe | 3284×4950 | 461.32 | 445.88 | 44.06 | 38.17 | 1,383,733 → 1,383,733 |
| ARW | c16cae99d26a2f8a | 4640×3088 | 249.98 | 241.17 | 12.74 | 14.38 | 634,265 → 634,265 |
| ORF | 318e35647d93b2c5 | 8170×6132 | 1902.27 | 1884.86 | 24.04 | 22.30 | 943,341 → 943,341 |
| X3F | ea436ba459a7478d | 2266×1510 | 220.23 | 235.60 | 6.75 | 11.40 | 8,103,024 → 8,103,024 |
| X3F | c6823f88e7dae554 | 6208×4160 | 992.88 | 786.83 | 18.06 | 17.35 | 15,140,125 → 15,140,125 |
| RAW | 1cf00a1c4fc14dc1 | 4056×3040 JPEG → 4056×3040 RAW | 165.21 | 233.57 | 102.66 | 84.56 | 24,498,694 → 5,787,944 |
| RAW | c5ade50cc6345930 | 2592×1944 JPEG → 2592×1944 RAW | 64.32 | 80.67 | 41.83 | 36.73 | 8,817,789 → 2,413,983 |
| RAW | 375894180c4da0d8 | 720×480 JPEG → 3280×2464 RAW | 4.78 | 116.52 | 11.56 | 5.75 | 10,479,543 → 209,625 |

The sum of per-file medians on the 12 comparable full sensor decodes was 6493.94 → 6654.78 ms (+2.5%) for the viewer and 361.94 → 355.76 ms (-1.7%) for thumbnails. The Raspberry Pi JPEG and RAW paths do different work, even when their dimensions match. They are excluded from this summary.

All 15 thumbnail fingerprints matched across both versions. In the IMX219 case, 1.0.3 displayed the 720 × 480 JPEG. The new version renders 3280 × 2464 from sensor data while reading about 2% of the file for the thumbnail.

| Sum of per-file medians for the 12 comparable cases | Display (ms) | Thumbnail (ms) |
| --- | ---: | ---: |
| Forward | 6890.89 → 6925.36 (+0.5%) | 366.38 → 352.50 (-3.8%) |
| Reverse | 6609.05 → 6775.22 (+2.5%) | 372.63 → 371.22 (-0.4%) |
| Pooled | 6493.94 → 6654.78 (+2.5%) | 361.94 → 355.76 (-1.7%) |

A few cases varied considerably at this CPU quota. The four single-pass timings for the first NEF in 1.0.3 ranged from 382 to 1046 ms. The CR3 case and the larger X3F took less time in the pooled comparison. The RAF, RW2 and CR2 cases took longer. Additional edge work applies on more Bayer modes than in 1.0.3. These file-specific comparisons include the complete sensor pipeline and do not isolate its individual steps.

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.0.3 → 1.0.6 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 65.28 → 65.76 | 61.74 → 63.39 | 64.97 → 68.63 |
| Windows ARM64 | 62.34 → 55.70 | 52.76 → 51.82 | 78.30 → 62.81 |
| macOS arm64 | 845.03 → 421.24 | 405.09 → 334.95 | 742.67 → 382.30 |

The native 1.0.6 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.89 | 7.89 | 835.958 |
| Windows ARM64 | 9.38 | 9.42 | 9.42 | 790.558 |
| macOS arm64 | 6.31 | 6.31 | 6.31 | 533.851 |

## Binary sizes

KiB, 1.0.3 → 1.0.6. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6448.5 → 6472.0 | 4397.0 → 4421.0 | 12316.0 → 12363.5 | 457.5 → 457.5 |
| Windows ARM64 | 6020.5 → 6041.5 | 3985.0 → 4006.5 | 11462.0 → 11504.5 | 457.0 → 457.0 |
| macOS arm64 | 5262.7 → 5583.0 | 4710.7 → 5030.6 | 5231.9 → 5377.9 | — |

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.0.3 ports tree at [5c3a4df](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/5c3a4df617370d128f5b37446b7e28040e16c53aaada46aa8731aff5b475d66e). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.0.3, 1.0.6, 1.0.6, 1.0.3. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.0.6 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 11550.71 → 11502.71 (-0.4%) | 13803.89 → 13743.18 (-0.4%) | 21487.34 → 21230.21 (-1.2%) | 12511.21 → 12449.24 (-0.5%) |
| Windows ARM64 | 13039.03 → 13054.66 (+0.1%) | 13425.83 → 13509.37 (+0.6%) | 22482.91 → 22378.46 (-0.5%) | 13809.41 → 13824.74 (+0.1%) |
| macOS Apple silicon (arm64) | 15455.58 → 16871.52 (+9.2%) | 15457.56 → 17286.18 (+11.8%) | 23928.39 → 28273.05 (+18.2%) | 16138.79 → 17785.47 (+10.2%) |

## Per-case results

### Windows x64 (AMD64)

[Actions run 51735998751](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51735998751) · AMD EPYC 9V74 80-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 12369.8, 12431.8, 12466.7, 12652.6.
Peak working set in MiB for the entire benchmark in that order was 584.4, 584.1, 584.1, 584.2. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.0.3 | Median 1.0.6 | Time change | p95 1.0.3 | p95 1.0.6 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 55.15 | 55.14 | -0.0% | 57.28 | 63.01 |
| JPEG 24 MP progressive | 200.34 | 200.93 | +0.3% | 213.59 | 208.18 |
| JPEG 48 MP baseline | 147.83 | 147.54 | -0.2% | 156.65 | 159.28 |
| PNG 4 MP RGB | 20.80 | 21.82 | +4.9% | 21.94 | 21.98 |
| PNG 12 MP RGBA | 70.72 | 70.70 | -0.0% | 73.51 | 72.90 |
| WebP 4 MP lossless | 28.24 | 28.27 | +0.1% | 28.31 | 28.40 |
| WebP 12 MP lossy | 268.61 | 267.92 | -0.3% | 273.12 | 273.47 |
| HEIC 12 MP 8-bit | 255.70 | 252.57 | -1.2% | 257.89 | 260.20 |
| HEIC 48 MP 10-bit | 980.95 | 967.22 | -1.4% | 983.74 | 972.89 |
| AVIF 4 MP 8-bit | 281.73 | 283.66 | +0.7% | 286.04 | 285.42 |
| AVIF 12 MP 10-bit | 958.77 | 963.10 | +0.5% | 967.70 | 968.74 |
| JPEG XL 12 MP lossy | 185.51 | 186.07 | +0.3% | 191.29 | 193.44 |
| JPEG XL 24 MP lossless | 652.12 | 668.32 | +2.5% | 658.40 | 692.60 |
| BMP 12 MP | 7.72 | 7.73 | +0.1% | 7.79 | 8.49 |
| BMP 48 MP | 30.10 | 29.87 | -0.7% | 30.36 | 31.70 |
| JPEG 256 px | 18.65 | 18.73 | +0.4% | 20.52 | 19.10 |
| PNG 256 px | 62.80 | 63.04 | +0.4% | 63.10 | 68.39 |
| WebP 256 px | 274.31 | 274.01 | -0.1% | 279.34 | 278.80 |
| HEIC 256 px | 245.23 | 261.90 | +6.8% | 251.46 | 269.04 |
| AVIF 256 px | 287.18 | 287.03 | -0.1% | 290.95 | 292.81 |
| JPEG XL 256 px | 191.59 | 191.20 | -0.2% | 198.77 | 196.82 |
| GIF 256 px | 2.94 | 2.93 | -0.3% | 2.96 | 2.96 |
| Animated WebP 256 px | 28.28 | 28.13 | -0.5% | 29.77 | 31.43 |
| APNG 256 px | 10.90 | 10.22 | -6.2% | 11.18 | 10.27 |
| BMP 256 px | 10.17 | 10.66 | +4.8% | 10.27 | 10.97 |
| GIF 800 x 600 | 13.29 | 13.42 | +1.0% | 14.93 | 13.73 |
| Animated WebP 1080p | 142.97 | 144.10 | +0.8% | 153.05 | 158.01 |
| APNG 1080p | 64.68 | 65.87 | +1.8% | 67.48 | 70.65 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 68.4335 ms
200 MP, 600004112 bytes, peak read 480000, 256px 105.729 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 486.237 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 239.125 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51735998751](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51735998751) · Cobalt 100 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 13801.5, 13793.2, 13856.3, 13817.3.
Peak working set in MiB for the entire benchmark in that order was 582.2, 580.4, 584.4, 583.7. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.0.3 | Median 1.0.6 | Time change | p95 1.0.3 | p95 1.0.6 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 68.75 | 68.67 | -0.1% | 70.48 | 71.49 |
| JPEG 24 MP progressive | 169.61 | 170.72 | +0.7% | 170.09 | 172.89 |
| JPEG 48 MP baseline | 144.66 | 143.20 | -1.0% | 147.21 | 158.33 |
| PNG 4 MP RGB | 9.32 | 9.39 | +0.7% | 9.40 | 9.41 |
| PNG 12 MP RGBA | 72.00 | 71.80 | -0.3% | 72.38 | 71.93 |
| WebP 4 MP lossless | 27.98 | 27.97 | -0.0% | 28.05 | 28.02 |
| WebP 12 MP lossy | 218.36 | 219.58 | +0.6% | 218.69 | 219.89 |
| HEIC 12 MP 8-bit | 257.19 | 256.28 | -0.4% | 257.90 | 258.93 |
| HEIC 48 MP 10-bit | 966.44 | 963.31 | -0.3% | 968.41 | 965.97 |
| AVIF 4 MP 8-bit | 258.82 | 257.54 | -0.5% | 259.49 | 258.38 |
| AVIF 12 MP 10-bit | 878.56 | 872.69 | -0.7% | 891.65 | 873.85 |
| JPEG XL 12 MP lossy | 175.29 | 174.47 | -0.5% | 175.67 | 176.80 |
| JPEG XL 24 MP lossless | 449.21 | 449.25 | +0.0% | 451.08 | 451.89 |
| BMP 12 MP | 6.10 | 6.15 | +0.7% | 6.17 | 6.29 |
| BMP 48 MP | 25.46 | 25.27 | -0.7% | 25.90 | 26.38 |
| JPEG 256 px | 21.01 | 21.09 | +0.4% | 21.13 | 21.18 |
| PNG 256 px | 80.87 | 80.10 | -0.9% | 81.03 | 80.46 |
| WebP 256 px | 226.19 | 226.84 | +0.3% | 228.19 | 229.52 |
| HEIC 256 px | 282.98 | 282.02 | -0.3% | 284.09 | 282.52 |
| AVIF 256 px | 265.50 | 264.25 | -0.5% | 266.33 | 264.74 |
| JPEG XL 256 px | 182.93 | 188.09 | +2.8% | 185.54 | 189.54 |
| GIF 256 px | 3.74 | 3.73 | -0.2% | 3.79 | 3.78 |
| Animated WebP 256 px | 31.68 | 31.45 | -0.7% | 31.81 | 31.64 |
| APNG 256 px | 9.74 | 9.57 | -1.7% | 10.08 | 9.63 |
| BMP 256 px | 8.65 | 8.21 | -5.1% | 8.85 | 8.57 |
| GIF 800 x 600 | 20.99 | 21.32 | +1.5% | 21.83 | 22.25 |
| Animated WebP 1080p | 110.60 | 110.65 | +0.1% | 111.05 | 110.90 |
| APNG 1080p | 46.19 | 46.12 | -0.2% | 47.34 | 47.57 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 63.5014 ms
200 MP, 600004112 bytes, peak read 480000, 256px 78.0132 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 226.912 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 113.131 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51738120153](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51738120153) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 15542.4, 17947.6, 17623.4, 16735.2.
Peak working set in MiB for the entire benchmark in that order was 1111.5, 1112.9, 1112.8, 1112.9. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.0.3 | Median 1.0.6 | Time change | p95 1.0.3 | p95 1.0.6 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 54.35 | 52.06 | -4.2% | 65.21 | 57.22 |
| JPEG 24 MP progressive | 151.19 | 143.63 | -5.0% | 168.42 | 158.83 |
| JPEG 48 MP baseline | 120.94 | 110.29 | -8.8% | 160.71 | 119.61 |
| PNG 4 MP RGB | 7.38 | 7.65 | +3.6% | 9.17 | 10.47 |
| PNG 12 MP RGBA | 92.54 | 85.20 | -7.9% | 101.67 | 89.96 |
| WebP 4 MP lossless | 13.94 | 14.32 | +2.7% | 14.97 | 15.87 |
| WebP 12 MP lossy | 132.82 | 113.27 | -14.7% | 149.95 | 125.20 |
| HEIC 12 MP 8-bit | 239.89 | 220.87 | -7.9% | 291.24 | 277.09 |
| HEIC 48 MP 10-bit | 887.71 | 761.35 | -14.2% | 936.99 | 906.21 |
| AVIF 4 MP 8-bit | 241.59 | 203.35 | -15.8% | 270.98 | 259.45 |
| AVIF 12 MP 10-bit | 890.40 | 768.64 | -13.7% | 1004.01 | 815.61 |
| JPEG XL 12 MP lossy | 147.64 | 123.15 | -16.6% | 155.95 | 146.88 |
| JPEG XL 24 MP lossless | 530.72 | 467.01 | -12.0% | 643.08 | 508.00 |
| BMP 12 MP | 4.15 | 3.47 | -16.4% | 4.83 | 4.27 |
| BMP 48 MP | 14.79 | 12.69 | -14.2% | 16.65 | 14.13 |
| JPEG 256 px | 23.76 | 22.28 | -6.2% | 26.20 | 26.00 |
| PNG 256 px | 115.65 | 99.84 | -13.7% | 117.81 | 109.67 |
| WebP 256 px | 139.52 | 123.59 | -11.4% | 215.49 | 161.95 |
| HEIC 256 px | 232.08 | 210.92 | -9.1% | 260.28 | 232.31 |
| AVIF 256 px | 254.01 | 219.66 | -13.5% | 275.14 | 239.52 |
| JPEG XL 256 px | 146.44 | 134.32 | -8.3% | 158.00 | 142.67 |
| GIF 256 px | 3.09 | 2.47 | -20.3% | 3.67 | 2.92 |
| Animated WebP 256 px | 17.51 | 15.97 | -8.8% | 24.61 | 16.99 |
| APNG 256 px | 10.55 | 11.65 | +10.4% | 13.30 | 13.23 |
| BMP 256 px | 7.25 | 5.97 | -17.7% | 7.93 | 9.58 |
| GIF 800 x 600 | 19.58 | 14.55 | -25.7% | 22.33 | 17.67 |
| Animated WebP 1080p | 69.23 | 70.54 | +1.9% | 96.60 | 90.29 |
| APNG 1080p | 66.50 | 55.77 | -16.1% | 72.24 | 58.50 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 43.0221 ms
200 MP, 600004112 bytes, peak read 480000, 256px 53.9817 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 179.129 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 89.3049 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The [same Apple silicon runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51738120153) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.0.6, 1.0.3, 1.0.3, 1.0.6 order were 17762.7, 17552.2, 18536.1, 19128.6. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 17095.76 → 17439.27 (+2.0%) | 17373.14 → 18247.54 (+5.0%) | 28884.85 → 29268.31 (+1.3%) | 18044.13 → 18445.69 (+2.2%) |

| Case | Median 1.0.3 | Median 1.0.6 | Time change | p95 1.0.3 | p95 1.0.6 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 51.60 | 50.37 | -2.4% | 54.03 | 58.21 |
| JPEG 24 MP progressive | 144.63 | 144.85 | +0.2% | 156.58 | 177.55 |
| JPEG 48 MP baseline | 105.79 | 109.26 | +3.3% | 112.98 | 118.84 |
| PNG 4 MP RGB | 6.64 | 7.65 | +15.1% | 6.99 | 9.41 |
| PNG 12 MP RGBA | 82.79 | 79.01 | -4.6% | 90.60 | 89.26 |
| WebP 4 MP lossless | 14.92 | 14.33 | -3.9% | 19.62 | 15.16 |
| WebP 12 MP lossy | 122.82 | 112.61 | -8.3% | 138.94 | 125.50 |
| HEIC 12 MP 8-bit | 212.78 | 180.23 | -15.3% | 235.40 | 194.81 |
| HEIC 48 MP 10-bit | 768.79 | 709.58 | -7.7% | 893.13 | 791.72 |
| AVIF 4 MP 8-bit | 191.95 | 263.30 | +37.2% | 210.20 | 292.65 |
| AVIF 12 MP 10-bit | 668.82 | 647.32 | -3.2% | 745.69 | 733.73 |
| JPEG XL 12 MP lossy | 104.78 | 104.06 | -0.7% | 113.56 | 113.43 |
| JPEG XL 24 MP lossless | 541.97 | 491.53 | -9.3% | 649.49 | 524.10 |
| BMP 12 MP | 4.47 | 4.00 | -10.5% | 5.04 | 4.15 |
| BMP 48 MP | 14.86 | 11.80 | -20.6% | 18.61 | 16.27 |
| JPEG 256 px | 24.70 | 18.31 | -25.9% | 27.63 | 18.92 |
| PNG 256 px | 100.47 | 95.81 | -4.6% | 139.48 | 100.19 |
| WebP 256 px | 117.01 | 114.51 | -2.1% | 134.94 | 125.10 |
| HEIC 256 px | 193.06 | 198.93 | +3.0% | 208.63 | 209.87 |
| AVIF 256 px | 198.86 | 186.15 | -6.4% | 212.69 | 197.00 |
| JPEG XL 256 px | 122.74 | 117.68 | -4.1% | 134.02 | 130.01 |
| GIF 256 px | 2.92 | 2.15 | -26.4% | 3.17 | 2.37 |
| Animated WebP 256 px | 14.98 | 15.51 | +3.5% | 17.68 | 17.61 |
| APNG 256 px | 10.25 | 10.31 | +0.6% | 10.72 | 12.32 |
| BMP 256 px | 7.06 | 8.39 | +18.8% | 8.04 | 9.28 |
| GIF 800 x 600 | 14.21 | 14.73 | +3.7% | 15.16 | 17.45 |
| Animated WebP 1080p | 62.77 | 65.40 | +4.2% | 65.04 | 75.15 |
| APNG 1080p | 57.41 | 52.01 | -9.4% | 63.50 | 56.46 |

## Interpreting the measurements

The CPV-2 suite measures popular formats and excludes camera RAW. Its Overall scores changed by less than 1% on Windows. The Apple M1 virtual machine measured +10.2% in the first run and +2.2% when reversed. The variation on that host was substantial. The scores do not establish an equivalent speedup for Finder or for RAW decoding. Warm-file time on macOS changed by +0.5% for photos and +2.7% for thumbnails (summed times -1.5% and +7.4%) in the first pass and +1.5% for photos and +1.2% for thumbnails (summed times -1.4% and -2.7%) in the reverse pass. Negative changes indicate a shorter wait. The first file test preceded the last RAW rendering optimisation. All 50 thumbnail cases matched byte for byte in both comparisons.

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51733086721) on a separate Apple silicon machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.0.3, 1.0.6, 1.0.6, 1.0.3 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.0.3 sum (ms) | 1.0.6 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 3265.13 | 3217.64 | +0.5% |
| 96 px | 10 | 934.89 | 949.77 | -4.9% |
| 128 px | 10 | 886.99 | 987.69 | +9.0% |
| 256 px | 10 | 940.19 | 1033.81 | +2.9% |
| 512 px | 10 | 960.57 | 1040.64 | +4.6% |
| 1024 px | 10 | 1019.11 | 1079.53 | +2.5% |
| All thumbnails | 50 | 4741.75 | 5091.43 | +2.7% |

Maximum individual process peak RSS in execution order (MiB) was 384.0, 384.8, 384.1, 384.3. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.0.3 → 1.0.6 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 49.49 → 51.69 | 18.34 → 16.53 | 17.01 → 16.57 | 17.75 → 17.05 | 31.52 → 32.24 | 55.67 → 52.86 |
| JPEG 24 MP progressive | 164.53 → 158.62 | — | — | — | — | — |
| JPEG 48 MP baseline | 104.51 → 103.20 | — | — | — | — | — |
| PNG 4 MP RGB | 5.93 → 5.97 | — | — | — | — | — |
| PNG 12 MP RGBA | 86.35 → 83.50 | 82.67 → 80.81 | 78.16 → 78.91 | 91.33 → 87.21 | 97.31 → 98.30 | 104.67 → 99.32 |
| WebP 4 MP lossless | 13.40 → 13.75 | — | — | — | — | — |
| WebP 12 MP lossy | 139.76 → 134.83 | 159.32 → 126.22 | 169.02 → 151.05 | 158.30 → 140.62 | 133.26 → 133.19 | 134.34 → 149.09 |
| HEIC 12 MP 8-bit | 242.21 → 285.57 | 260.33 → 280.10 | 228.30 → 275.99 | 249.95 → 290.38 | 257.19 → 274.23 | 285.64 → 248.29 |
| HEIC 48 MP 10-bit | 720.19 → 674.62 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 260.27 → 267.47 | 245.95 → 272.62 | 232.40 → 291.57 | 252.35 → 310.27 | 264.17 → 300.68 | 242.65 → 334.39 |
| AVIF 12 MP 10-bit | 728.83 → 710.41 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 134.81 → 125.36 | 134.10 → 140.51 | 128.05 → 137.44 | 130.00 → 146.93 | 131.73 → 155.64 | 143.18 → 141.09 |
| JPEG XL 24 MP lossless | 539.28 → 522.30 | — | — | — | — | — |
| GIF 800 x 600 | — | 3.10 → 2.16 | 2.31 → 3.27 | 2.59 → 2.39 | 2.82 → 2.83 | 1.53 → 1.53 |
| Animated WebP 1080p | — | 15.11 → 14.64 | 14.76 → 14.61 | 15.95 → 15.76 | 16.73 → 17.50 | 19.15 → 19.46 |
| APNG 1080p | — | 8.95 → 9.07 | 9.48 → 9.30 | 10.45 → 10.32 | 11.81 → 11.37 | 13.97 → 13.88 |
| BMP 12 MP | 13.99 → 14.93 | 7.02 → 7.12 | 7.50 → 8.98 | 11.53 → 12.88 | 14.03 → 14.67 | 18.33 → 19.62 |
| BMP 48 MP | 61.57 → 65.40 | — | — | — | — | — |

This run preceded the final RAW-only tuning pass. Individual timings depend on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51738120153) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.0.6, 1.0.3, 1.0.3, 1.0.6 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.0.3 sum (ms) | 1.0.6 sum (ms) | Relative time |
| --- | ---: | ---: | ---: | ---: |
| Photo | 15 | 3255.16 | 3208.37 | +1.5% |
| 96 px | 10 | 830.61 | 826.73 | +5.2% |
| 128 px | 10 | 870.03 | 848.39 | -0.3% |
| 256 px | 10 | 877.73 | 879.23 | -1.8% |
| 512 px | 10 | 974.67 | 935.80 | +3.0% |
| 1024 px | 10 | 1016.03 | 956.77 | +0.3% |
| All thumbnails | 50 | 4569.08 | 4446.92 | +1.2% |

Maximum individual process peak RSS in execution order (MiB) was 381.9, 381.8, 383.2, 381.7. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.0.3 → 1.0.6 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 77.08 → 65.29 | 30.26 → 28.16 | 25.12 → 24.57 | 27.66 → 28.27 | 47.87 → 41.53 | 74.10 → 74.08 |
| JPEG 24 MP progressive | 130.38 → 163.43 | — | — | — | — | — |
| JPEG 48 MP baseline | 99.33 → 107.85 | — | — | — | — | — |
| PNG 4 MP RGB | 5.89 → 6.83 | — | — | — | — | — |
| PNG 12 MP RGBA | 88.88 → 83.97 | 90.38 → 85.43 | 95.28 → 87.33 | 102.80 → 89.56 | 113.72 → 108.69 | 108.91 → 118.84 |
| WebP 4 MP lossless | 12.23 → 12.45 | — | — | — | — | — |
| WebP 12 MP lossy | 99.89 → 114.05 | 106.81 → 124.58 | 119.85 → 117.44 | 113.69 → 111.11 | 119.79 → 139.86 | 125.49 → 123.18 |
| HEIC 12 MP 8-bit | 212.95 → 202.78 | 230.96 → 219.97 | 223.25 → 229.54 | 214.93 → 223.36 | 234.28 → 236.78 | 235.78 → 234.92 |
| HEIC 48 MP 10-bit | 817.40 → 817.74 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 204.46 → 217.40 | 205.20 → 212.34 | 227.17 → 223.67 | 216.75 → 230.49 | 271.29 → 219.80 | 254.93 → 207.82 |
| AVIF 12 MP 10-bit | 753.33 → 678.91 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 160.28 → 122.08 | 122.01 → 113.95 | 135.72 → 122.02 | 152.16 → 148.29 | 133.29 → 130.35 | 153.52 → 129.52 |
| JPEG XL 24 MP lossless | 547.43 → 566.88 | — | — | — | — | — |
| GIF 800 x 600 | — | 2.15 → 4.72 | 2.41 → 3.89 | 2.85 → 2.82 | 3.73 → 5.96 | 2.85 → 3.44 |
| Animated WebP 1080p | — | 22.78 → 17.86 | 16.56 → 20.72 | 21.65 → 21.16 | 19.67 → 22.08 | 24.07 → 25.95 |
| APNG 1080p | — | 12.53 → 10.85 | 12.81 → 10.62 | 13.24 → 11.87 | 15.81 → 13.36 | 15.55 → 13.94 |
| BMP 12 MP | 9.39 → 10.68 | 7.54 → 8.87 | 11.87 → 8.59 | 12.01 → 12.29 | 15.22 → 17.39 | 20.84 → 25.07 |
| BMP 48 MP | 36.25 → 38.02 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.
