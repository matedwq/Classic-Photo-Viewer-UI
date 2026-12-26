# Stage 40 · Colour and HDR · 1.3.5

[Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage40-1.3.5) · [Production sources](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.3.5) · [Installers](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.3.5) · [Roadmap](ROADMAP_AFTER_1.3.0.md)

The three applications and their shell components use the same native C++23 colour transforms. The shipped benchmark remains CPV-2. No external colour management engine or image codec is required.

## Changes and verification

- **Printer profiles.** JPEG, TIFF, JPEG XR and boxed JPEG 2000 can use four-channel ICC A2B tables before the black separation is lost. The reader supports bounded mft1, mft2 and mAB tables, Lab and XYZ connection spaces, tetrahedral CMY interpolation and interpolation across K. The JPEG path distinguishes named CMYK, Adobe-inverted CMYK and YCCK. TIFF uses direct ink coverage. Unsupported or malformed optional ink profiles retain the subtractive approximation.
- **A real colour correction.** The [Skia yellow target](https://raw.githubusercontent.com/google/skia/ed53657fbdf540530b1acbdb8e50031f6f346263/resources/images/cmyk_yellow_224_224_32.jpg) on line 1261 of the manifest has a nominal RGB of (224, 224, 32). Its previous result was (216, 252, 4). The new result is (225, 224, 32). Both display and thumbnail fingerprints matched the corrected 32 × 32 uniform image. The largest channel difference from the nominal target fell from 28 to 1.
- **RGB profiles.** [Stage tests](../tests/stage40_tests.cpp) check Display P3, Adobe RGB, ProPhoto RGB and Rec. 2020 primary matrices against reference red and green responses, plus alpha, black and white. Nine additional profiles covering these families in ICC v2 and v4 were replayed on Linux AMD64. The two revisions gave identical fingerprints for 65,536 RGB samples per profile, including varying alpha. Shared TRC tags are tabulated once. Matrix-profile PNGs can reuse the exact interpolated curve value for each integer input code, retaining the source depth.
- **HDR.** MPF offsets can include up to 4 KiB of zero alignment before the referenced gain image. The HDR decoder now derives the SDR rendition when the base is HDR. For a full-size JPEG gain plane the decoder evaluates the same nonlinear formula for every possible code in advance. Other resolutions retain bilinear sampling before the nonlinear transform. Three additional gain-map JPEGs retained their SDR and linear output fingerprints at 4× headroom. The [gain-map and wavelet tests](../tests/stage29_tests.cpp) exercise ISO and XMP metadata, inverse gain, offsets, padding bounds and split JPEG XT residuals. The [PNG reference tests](../tests/png_color_tests.cpp) check PQ and HLG luminance, 16-bit code separation, alpha and SDR consistency.
- **Other colour paths.** JPEG XR accepts matching integer grayscale and ink profiles. A separate 32 × 32 integer gray XR test with a linear profile matched conversion of its decoded samples. The [additional XR check](../tools/stage40_xr.cpp) uses 8-bit and 16-bit grayscale and CMYKDIRECT patterns with the same Skia ink profile. All four outputs matched on Linux AMD64. To repeat it, compile this C++23 program with the project's source and generated include directories, link the release codec and pass the JPEG from manifest line 1261.
- **JPEG XT.** The decoder accepts compatible brand lists with a single supported residual interpretation. In the 63-file XT replay, all base images matched 1.3.4. Four inputs also yielded matching linear HDR buffers. The other 59 used the base image only.
- **Wavelet images.** JP2 and HTJ2K can use gray ICC profiles, enumerated sYCC or CMYK where supported. Boxed signed gray samples from both wavelet decoders verify the curve mapping.
- **OpenEXR.** The decoder derives a transform from nonstandard RGB chromaticities and uses Bradford white adaptation. The [EXR test](../tests/professional_tests.cpp) checks cinema P3, a neutral white and negative or above-white primary contributions.

## Limits

The tests check numeric output and application integration on hosted systems. No physical Windows HDR or Apple EDR panel was available for a measured luminance, gamut or visual display check. The new tables cover common device-to-PCS profiles. DeviceLink, spot colours, arbitrary multi-ink transforms, soft proofing and all possible ICC rendering intents are outside this path. Unsupported JPEG XT residual coding, wavelet coding tools and OpenEXR variants still have limits. Reduced previews can use an embedded image with different colour metadata. The timing results do not guarantee an improvement on every machine.

## Colour and HDR timings

Elapsed milliseconds for a generated 1,024 × 1,024 image through the production linear display decoder. Lower is better. Both revisions use the same [test program](../tests/stage40_timing.cpp) with generated input and memory-resident buffers. Each run warms up once and takes the median of nine decodes. The table averages two run medians per version in reference, candidate, candidate, reference order. Generation and output fingerprinting are outside the timer. These probes are separate from CPV-2.

The JPEG contains a uniform base and a same-size monochrome gain map at gamma 1.8 and 4× requested headroom. The PNG is an RGB gradient with P3 primaries and a linear curve. The cases target the two optimized paths. Results do not predict performance on every photo.

| System | Gain map 1.3.4 → 1.3.5 | Time change | ICC PNG 1.3.4 → 1.3.5 | Time change |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 34.321 → 23.329 | -32.0% | 49.822 → 34.861 | -30.0% |
| Windows ARM64 | 26.080 → 16.079 | -38.3% | 57.243 → 40.438 | -29.4% |
| macOS arm64 | 29.771 → 14.277 | -52.0% | 38.289 → 23.993 | -37.3% |

Within each platform the combined 64-bit fingerprints of the BGRA image and all linear RGBA float bit patterns matched for both cases across both runs of each version.

## Performance summary

CPV-2 Standard with automatic scheduling and SIMD, in points. Higher is better. Each pair compares 1.3.4 with 1.3.5 on the same host. The table uses the arithmetic mean of every completed automatic run per version in this qualification. For Apple silicon it includes both test orders. The tables below show the two orders separately. Hosted CPUs are shared. Treat small changes and differences between test orders with caution.

| Platform | Runs per version | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2 | 14,413.0 → 14,416.8 (+0.03%) | 17,879.7 → 17,937.3 (+0.32%) | 61,246.4 → 61,879.4 (+1.03%) | 17,019.1 → 17,046.0 (+0.16%) |
| Windows ARM64 | 2 | 15,974.0 → 16,025.6 (+0.32%) | 18,769.9 → 18,926.9 (+0.84%) | 83,977.2 → 83,734.8 (-0.29%) | 19,164.3 → 19,224.2 (+0.31%) |
| macOS Apple silicon (arm64) | 4 | 18,463.0 → 18,468.0 (+0.03%) | 25,551.8 → 25,540.2 (-0.05%) | 83,229.0 → 91,484.5 (+9.92%) | 22,124.6 → 22,353.0 (+1.03%) |

## Interpreting the results

The main time savings are in full-resolution JPEG gain maps and matrix-profile PNGs. The CPV-2 cases cover a wider mix. CPV-2 itself and its input generation are unchanged. A difference of a few tenths of a percent on two runs is weak evidence of a general speed change.

Windows AMD64 improved 0.2% overall and ARM64 improved 0.3%. Individual cases moved both ways. On AMD64 the standard 12 MP and 48 MP JPEG medians took about 3% longer. ARM64 had one 113.57 ms warmed start among ten samples, increasing its p95 from 56.91 ms. The other nine launches took 51.93–55.58 ms.

On the separate Apple silicon file replay the sum of the 18 median first-open times fell 4.1%. Median time across all 72 opens fell from 178.82 to 169.12 ms and p95 from 1,126.04 to 1,046.71 ms. The one public WebP went from 196.38 to 210.98 ms (+7.4%). The main Apple run also recorded a slower GIF display preparation loop (1.93 to 2.62 ms for all twelve frames). This is an isolated presentation measurement. It does not measure the delay between frames.

Across all four automatic CPV-2 runs per version on Apple M1 (Virtual), the overall score increased 1.0%. Photo and thumbnail scores changed by under 0.1%. The animation score rose 9.9%. The 12 MP lossy WebP took 3.2% longer, its thumbnail 1.7% longer and the PNG thumbnail 12.6% longer. Lossless WebP took 22.0% less time and animated WebP took 13.4% less. The thumbnail score moved in opposite directions in the two orders. These shared-host differences cannot all be attributed to the colour changes.

The first-open results also depend on the input set. On 15 generated CPV-2 files, the sum of mean first opens increased 5.1% while the sum of repeat medians fell 1.1%. This comparison uses a different workload from the 18 public files above. The 50 Quick Look requests took 2.1% longer in one order and 3.5% less time in the other. The tests do not establish a uniform improvement in first-open or thumbnail latency.

### Selected CPV-2 timings on Apple silicon

The table uses the mean of the reported per-run medians and p95 values for each CPV-2 case on Apple M1 (Virtual). Each version has 4 runs. A negative time change means less time. The two run orders and all other cases appear below.

| Input | 1.3.4 ms | 1.3.5 ms | Time change | p95 ms, 1.3.4 → 1.3.5 |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 63.84 | 62.04 | -2.8% | 71.65 → 74.48 |
| JPEG 24 MP progressive | 167.52 | 174.28 | +4.0% | 181.81 → 235.20 |
| JPEG 48 MP baseline | 146.05 | 127.08 | -13.0% | 214.13 → 197.57 |
| PNG 4 MP RGB | 9.17 | 7.98 | -13.0% | 10.45 → 9.56 |
| PNG 12 MP RGBA | 76.76 | 77.83 | +1.4% | 82.66 → 86.44 |
| WebP 4 MP lossless | 4.09 | 3.19 | -22.0% | 5.07 → 4.13 |
| WebP 12 MP lossy | 120.99 | 124.83 | +3.2% | 143.02 → 143.81 |
| JPEG 256 px | 18.41 | 18.01 | -2.2% | 19.57 → 19.99 |
| PNG 256 px | 55.41 | 62.38 | +12.6% | 70.10 → 71.81 |
| WebP 256 px | 115.33 | 117.30 | +1.7% | 123.57 → 126.32 |
| GIF 800 x 600 | 2.97 | 2.98 | +0.4% | 4.79 → 4.55 |
| Animated WebP 1080p | 21.57 | 18.68 | -13.4% | 25.91 → 24.33 |
| APNG 1080p | 33.23 | 28.98 | -12.8% | 41.80 → 32.83 |

## Opening files on Apple silicon

The 15 files contain the generated CPV-2 photo streams written to disk under extensionless names. The two orders each contribute two runs per version. Each run starts a separate process per input. The first open includes the file read and production Media constructor with an empty viewer cache. The filesystem cache stays enabled. Repeated opens can use the viewer cache. A repeat is the median of the next five opens. The test excludes executable launch, display conversion to Core Graphics and drawing. Full image dimensions and CRC32 agree on every open. Quick Look checks all output bytes independently.

Each input below shows the mean of four first opens and the mean of four repeat medians in milliseconds. The total is a sum across the 15 inputs. The total percentage compares the sums. Negative percentages mean less time.

| Input | First 1.3.4 | First 1.3.5 | Change | Repeat 1.3.4 | Repeat 1.3.5 | Change |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 50.290 | 62.795 | +24.867% | 0.519 | 0.513 | -1.134% |
| JPEG 24 MP progressive | 149.300 | 154.003 | +3.150% | 147.877 | 146.419 | -0.986% |
| JPEG 48 MP baseline | 107.367 | 104.207 | -2.943% | 111.679 | 109.137 | -2.276% |
| PNG 4 MP RGB | 19.830 | 19.451 | -1.915% | 0.081 | 0.080 | -1.793% |
| PNG 12 MP RGBA | 61.808 | 62.878 | +1.732% | 0.741 | 0.663 | -10.592% |
| WebP 4 MP lossless | 12.959 | 7.204 | -44.412% | 0.172 | 0.150 | -13.199% |
| WebP 12 MP lossy | 125.126 | 117.365 | -6.203% | 0.197 | 0.215 | +9.316% |
| HEIC 12 MP 8-bit | 176.924 | 179.726 | +1.584% | 0.098 | 0.090 | -7.866% |
| HEIC 48 MP 10-bit | 575.109 | 549.764 | -4.407% | 515.780 | 493.830 | -4.256% |
| AVIF 4 MP 8-bit | 137.476 | 137.062 | -0.300% | 0.063 | 0.087 | +36.963% |
| AVIF 12 MP 10-bit | 445.301 | 433.353 | -2.683% | 0.161 | 0.223 | +38.634% |
| JPEG XL 12 MP lossy | 126.445 | 136.405 | +7.877% | 0.150 | 0.152 | +0.956% |
| JPEG XL 24 MP lossless | 598.190 | 752.978 | +25.876% | 571.758 | 582.375 | +1.857% |
| BMP 12 MP | 28.564 | 37.163 | +30.101% | 15.184 | 15.548 | +2.396% |
| BMP 48 MP | 93.282 | 90.848 | -2.610% | 61.770 | 61.479 | -0.472% |
| **Total** | 2707.971 | 2845.202 | +5.068% | 1426.232 | 1410.961 | -1.071% |

The following table keeps the four runs separate. Runs 1 and 2 put the new version first in the four-process comparison for each file. Runs 3 and 4 put the old version first. Each cell is a sum over the 15 inputs in milliseconds. The median gives the middle of the four run totals. Relative variation is the population standard deviation divided by the mean.

| Operation | Version | Run 1 | Run 2 | Run 3 | Run 4 | Median | Relative variation |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| First | 1.3.4 | 2612.73 | 2741.27 | 2822.17 | 2655.71 | 2698.49 | 2.97% |
| First | 1.3.5 | 3135.08 | 2602.57 | 2875.51 | 2767.64 | 2821.58 | 6.80% |
| Repeat | 1.3.4 | 1386.05 | 1485.26 | 1357.23 | 1476.39 | 1431.22 | 3.90% |
| Repeat | 1.3.5 | 1433.32 | 1437.96 | 1335.16 | 1437.40 | 1435.36 | 3.10% |

## First opens on public files

[Separate Apple silicon run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51963813827) · [Measurement tool](../tools/stage38_first.cpp) · [Input manifest](../tests/compatibility_corpus.jsonl)

Each input is identified by its one-based manifest line and verified against its SHA-256 before opening. Four separate processes per input and version use the two orders ABBA and BAAB. A is 1.3.4 and B is 1.3.5. The timer includes reading the local file and constructing the macOS viewer’s Media object up to the first image. It excludes launching the executable, drawing to the screen and verifying the entire BGRA surface. The operating system file cache remains enabled. All eight results for each file had the same dimensions and pixel SHA-256. RSS measures the peak for each separate process just after opening, including process overhead.

The rows show medians in milliseconds and peak RSS in MiB across four runs. The total time adds the per-file medians. The last row uses the largest measured RSS in each version.

| Line | File | Dimensions | 1.3.4 ms | 1.3.5 ms | Change | Peak RSS 1.3.4 → 1.3.5 |
| ---: | --- | --- | ---: | ---: | ---: | ---: |
| 1190 | JPG | 4032 × 3024 | 171.60 | 173.54 | +1.1% | 61.2 → 61.2 |
| 1187 | JPG | 4608 × 3456 | 156.30 | 138.76 | -11.2% | 75.3 → 75.2 |
| 1220 | JPG | 4080 × 3072 | 112.29 | 126.41 | +12.6% | 60.5 → 60.5 |
| 1235 | JPG | 4032 × 3024 | 100.66 | 93.91 | -6.7% | 56.6 → 56.6 |
| 1280 | JPG | 3264 × 2448 | 58.71 | 57.56 | -2.0% | 38.2 → 38.1 |
| 1915 | HEIC | 3024 × 4032 | 604.20 | 600.94 | -0.5% | 97.4 → 97.1 |
| 1887 | HEIC | 4032 × 3024 | 609.23 | 588.78 | -3.4% | 96.5 → 96.0 |
| 1888 | HEIC | 3024 × 4032 | 594.45 | 574.51 | -3.4% | 143.1 → 142.7 |
| 1899 | HEIC | 3024 × 4032 | 1233.13 | 1093.40 | -11.3% | 95.2 → 95.2 |
| 1909 | HEIC | 3000 × 4000 | 145.68 | 152.05 | +4.4% | 138.1 → 138.1 |
| 1986 | AVIF | 2048 × 858 | 603.29 | 561.33 | -7.0% | 51.6 → 61.7 |
| 2048 | AVIF | 6400 × 2880 | 913.12 | 896.75 | -1.8% | 181.5 → 173.2 |
| 1977 | AVIF | 3078 × 2048 | 253.50 | 255.18 | +0.7% | 77.8 → 77.8 |
| 2041 | AVIF | 2048 × 858 | 180.42 | 166.16 | -7.9% | 33.6 → 35.6 |
| 1479 | PNG | 2048 × 1641 | 60.48 | 59.14 | -2.2% | 34.2 → 34.1 |
| 1485 | PNG | 2048 × 858 | 28.05 | 28.03 | -0.1% | 14.4 → 14.4 |
| 1708 | WEBP | 3648 × 2736 | 196.38 | 210.98 | +7.4% | 85.4 → 85.5 |
| 2158 | JXL | 2268 × 1512 | 138.77 | 131.09 | -5.5% | 63.4 → 62.7 |
| | **Total** | | **6160.28** | **5908.53** | **-4.1%** | 183.1 → 177.3 |

Across all 72 opens per version, the median was 178.82 → 169.12 ms and nearest-rank p95 was 1126.04 → 1046.71 ms. The sample emphasises HEIC, AVIF and phone JPEGs. These timings depend on the chosen files and the host.

## Release qualification

[Qualified revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/b59cdcc2862a86fa5e4db77e01c708e5431f29e525e42cf5c5dc0d0c8f51886d) · [Windows and Linux](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51963813789) · [Apple silicon](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51965627078) · [Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51963813841)

The first Apple job timed out in the queue for macOS 26. The replacement used macOS 15 on Apple silicon. Only the [host label](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/404ebf9a4aba7fe70e5542279927b65385fc2b9b57c62c6f584d8850b62da01f) changed. Production sources, compiler options, the deployment target and the test suite were identical.

The installer targets are Windows x64, Windows ARM64 and Apple silicon. Linux runs the portable regression suite on both CPU architectures. The last two columns show one synthetic 16,000 × 12,500 grayscale JPEG and a 1,027 × 513 corner region, timed separately in milliseconds. They measure a generated fixture in a test process, without disk I/O or window presentation.

| Platform | CTest passed | Failed | Skipped | Overview ms | Region ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 191 | 0 | 0 | 765.65 | 2.33 |
| Windows ARM64 | 191 | 0 | 0 | 1282.67 | 2.04 |
| macOS Apple silicon (arm64) | 187 | 0 | 0 | 573.73 | 4.28 |
| Linux AMD64 | 185 | 0 | 0 | 759.08 | 2.63 |
| Linux ARM64 | 185 | 0 | 0 | 741.64 | 1.29 |

The Windows checks exercise install and cleanup, update selection, viewer and diagnostic windows, report export, Explorer components and the benchmark UI. The Apple run checks the AppKit bundle, Quick Look extension, native architecture and package contents. The three platform source builds exclude development fixtures. The release gate checks the tag's production files, the architecture and embedded Windows payloads, and the six uploaded digests. The macOS app carries an ad hoc signature. The package is unsigned and has no Apple notarisation. The Windows installers are unsigned. Hosted checks cannot cover every physical monitor, local policy or shell cache.

### Compatibility replay

The [compatibility corpus](../tests/compatibility_corpus.jsonl) covered 2,736 entries (2,736 distinct SHA-256 digests, 35.71 GB). All expected classifications matched. Both display and thumbnail succeeded for 2,718 entries. These include 25 partial images, 5 base results and 2 posters. The animation pass checked 12,123 frame records. These are compatibility outcomes. Pixel equivalence was tested separately.

The 18 remaining rejections are unchanged from 1.3.4. Five HEICs hit a container range, box size, item information, location or HEVC coefficient check. Nine JPEG XL files hit directory, prefix, split, brand, reference or size limits. Three GIFs and one APNG were rejected by their stream parsers. Some are negative fixtures. This is not an estimate of the share of valid photos that fail in everyday use.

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

* The Linux AMD64 comparison used both native builds on the same 200 JPEG, 100 PNG and 100 WebP files from the compatibility corpus. The output dimensions and 64-bit pixel fingerprints matched on 399 full images and their 256-pixel thumbnails. The profiled CMYK yellow target on line 1261 changed on both paths as detailed above. Two damaged files (lines 1223 and 1480) used the production partial-image path in both versions. The same checks also matched for all 36 public HEIC, AVIF and JPEG XL inputs listed in the [stage 26 comparison](STAGE_26.md). The inputs were verified against their SHA-256 digests.
* The 1,002-file Internet set matched the expected first-image and thumbnail results at all five sizes. There were 979 readable files, including partial and poster results, and 23 expected rejections.
* The 273-file set matched 257 readable cases and 16 known rejections.
* WebP animation set — 300 successful cases with 17,403 frames.
* YouTube certification WebP set — 13 successful cases with 337 frames.

The native media test verified the 28 pinned display, animation and thumbnail results. The 2,736-entry replay used the same release codec as the colour tests.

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

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.3.4 ports tree at [ad52290](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/ad52290b1dd4b5d96bed3e2cc4ac75ef13628896203ca702e53a2743f20d2cc7). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.3.4, 1.3.5, 1.3.5, 1.3.4. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.3.5 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 14412.99 → 14416.79 (+0.0%) | 17879.65 → 17937.27 (+0.3%) | 61246.44 → 61879.45 (+1.0%) | 17019.10 → 17045.97 (+0.2%) |
| Windows ARM64 | 15974.03 → 16025.58 (+0.3%) | 18769.86 → 18926.88 (+0.8%) | 83977.19 → 83734.77 (-0.3%) | 19164.30 → 19224.21 (+0.3%) |
| macOS Apple silicon (arm64) | 15508.70 → 15741.66 (+1.5%) | 24742.36 → 23617.21 (-4.5%) | 81535.08 → 93842.46 (+15.1%) | 19153.74 → 19596.99 (+2.3%) |

## Variation between runs

CPV-2 scores are points. Each cell below is the population standard deviation divided by the mean of the two runs for that version. Two runs provide a check on variability, without establishing statistical significance. Signed changes in the throughput table include slower cases.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2.03% → 0.80% | 0.67% → 0.52% | 0.02% → 0.50% | 1.69% → 0.64% |
| Windows ARM64 | 0.16% → 0.03% | 0.48% → 0.40% | 0.04% → 0.66% | 0.08% → 0.13% |
| macOS Apple silicon (arm64) | 13.36% → 4.59% | 3.43% → 3.65% | 3.62% → 2.00% | 10.69% → 4.24% |

## Targeted decoder timings

Times in milliseconds, 1.3.4 → 1.3.5. Lower times are better. The [targeted run](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/ad52290b1dd4b5d96bed3e2cc4ac75ef13628896203ca702e53a2743f20d2cc7/tests/stage33_focus.cpp) used unchanged CPV-2 inputs in memory. PNG and 8-bit HEIC use 12 MP sources. Each animation has 12 frames at 800 × 600 for GIF and 1,920 × 1,080 for WebP and APNG. Each entry is the average of two nine-sample medians in baseline, candidate, candidate, baseline order. Each process warmed the decoder first and compared the pixel fingerprint of every measured result with its warm-up. The four fingerprints also had to match between processes for each case on each platform. Image generation, verification and display are outside the timed intervals. The animation tests time decoding and compositing. They exclude playback delays.

| Platform | PNG 256 px | HEIC 256 px | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 50.39 → 50.03 (-0.7%) | 205.22 → 211.04 (+2.8%) | 3.56 → 3.68 (+3.5%) | 41.89 → 41.81 (-0.2%) | 36.86 → 36.46 (-1.1%) |
| Windows ARM64 | 60.46 → 60.66 (+0.3%) | 247.92 → 249.49 (+0.6%) | 3.26 → 3.25 (-0.4%) | 29.04 → 28.98 (-0.2%) | 25.21 → 25.29 (+0.3%) |
| macOS arm64 | 62.23 → 55.12 (-11.4%) | 165.88 → 138.28 (-16.6%) | 3.56 → 2.98 (-16.3%) | 21.91 → 21.40 (-2.3%) | 32.21 → 38.59 (+19.8%) |

## Large streaming thumbnails

Elapsed time in milliseconds for a single native 256-pixel thumbnail of generated 24-bit BMP data, 1.3.4 → 1.3.5. The reader generated constant scanlines in memory. These tests exercise the complete reduction, check every output byte and enforce a 512 KiB limit per read. They exclude physical disk latency. The single timing pair is indicative only.

| Platform | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 51.26 → 52.61 (+2.6%) | 65.31 → 65.37 (+0.1%) | 109.17 → 101.77 (-6.8%) | 201.36 → 206.21 (+2.4%) |
| Windows ARM64 | 63.58 → 65.67 (+3.3%) | 80.68 → 80.83 (+0.2%) | 114.25 → 114.41 (+0.1%) | 228.04 → 227.85 (-0.1%) |
| macOS arm64 | 34.68 → 43.86 (+26.5%) | 55.04 → 50.71 (-7.9%) | 121.54 → 109.66 (-9.8%) | 197.43 → 240.28 (+21.7%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.3.4 → 1.3.5 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 66.59 → 64.97 | 68.00 → 66.39 | 73.23 → 70.14 |
| Windows ARM64 | 65.48 → 53.77 | 53.29 → 53.53 | 56.91 → 113.57 |
| macOS arm64 | 545.95 → 249.54 | 267.41 → 207.65 | 350.66 → 259.28 |

The native 1.3.5 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.87 | 7.92 | 7.92 | 970.41 |
| Windows ARM64 | 9.38 | 9.43 | 9.43 | 624.461 |
| macOS arm64 | 8.17 | 8.22 | 9.92 | 432.632 |

## Binary sizes

KiB, 1.3.4 → 1.3.5. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6798.5 → 6810.0 | 4639.5 → 4650.5 | 12910.0 → 12933.0 | 458.5 → 458.5 |
| Windows ARM64 | 6353.5 → 6363.0 | 4210.5 → 4220.0 | 12022.0 → 12041.0 | 458.0 → 458.0 |
| macOS arm64 | 5975.8 → 5661.8 | 5377.1 → 5083.2 | 5708.4 → 5587.4 | — |

## Animation and thumbnail rendering

Times in microseconds, 1.3.4 → 1.3.5. Lower is better. Both versions ran the same [timing code](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/ad52290b1dd4b5d96bed3e2cc4ac75ef13628896203ca702e53a2743f20d2cc7/tests/stage28_render.cpp) on the same host in old, new, new, old order. Each entry averages two process medians after a warm-up. Every displayed pixel contributed to the verification hash outside the timed intervals. Sequence fingerprints agreed across the four runs on each system. These tests exclude file I/O, entropy decoding, display uploads, scheduling and monitor refresh.

### Changing frames

Each process advanced 32 frames and recorded the last 31 execution times. APNG used three different 1280 × 720 full-size SOURCE frames with PREVIOUS disposal and loop resets. The Lottie solid layer changed position on a 512 × 512 canvas. SVG translated 16 quadratic paths on the same canvas size. Direct APNG presentation reuses the existing pixel buffers. Sub-microsecond results primarily reflect control flow and timer resolution. Where the measured time rounded to zero the percentage is omitted.

| Platform | APNG playback | Lottie motion | SVG motion |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.100 → 0.100 (+0.00%) | 431.150 → 430.950 (-0.05%) | 946.900 → 929.150 (-1.87%) |
| Windows ARM64 | 0.100 → 0.050 (-50.00%) | 225.850 → 225.650 (-0.09%) | 764.750 → 765.550 (+0.10%) |
| macOS Apple silicon (arm64) | 0.104 → 0.104 (+0.00%) | 124.521 → 119.896 (-3.71%) | 477.625 → 472.834 (-1.00%) |

### Canvas, holds and thumbnails

The six historical cases use nine measured samples per process. The APNG canvas test copies into an independent canvas, even when the source is full-size. GIF uses an opaque palette frame. WebP overlays a mixed-alpha patch on a base frame. Lottie and SVG advance the clock through fixed positions. These hold times illustrate avoided work and do not predict continuous motion. The SVG thumbnail case parses and renders a fresh 128-pixel image.

| Platform | GIF | APNG canvas | WebP | Lottie hold | SVG hold | SVG thumbnail |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 268.300 → 273.350 (+1.88%) | 134.850 → 137.450 (+1.93%) | 338.250 → 353.200 (+4.42%) | 0.100 → 0.100 (+0.00%) | 0.050 → 0.050 (+0.00%) | 176.850 → 177.250 (+0.23%) |
| Windows ARM64 | 331.250 → 330.250 (-0.30%) | 111.900 → 113.750 (+1.65%) | 425.450 → 424.400 (-0.25%) | 0.100 → 0.150 (+50.00%) | 0.050 → 0.000 (timer limit) | 219.800 → 220.600 (+0.36%) |
| macOS Apple silicon (arm64) | 315.229 → 309.542 (-1.80%) | 111.958 → 86.083 (-23.11%) | 283.750 → 265.833 (-6.31%) | 0.062 → 0.104 (+66.40%) | 0.042 → 0.062 (+48.81%) | 96.459 → 90.145 (-6.54%) |

### Opaque thumbnail reduction

The 12 MP cases reduce 4,000 × 3,000 rows to 256 × 192 using the shell area filter. The timing includes accumulator setup and filtering of padded BGR and BGRX rows. It excludes decoding and IO. Lower times in microseconds are better.

| Platform | BGR | BGRX |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 5004.050 → 4975.100 (-0.58%) | 5377.500 → 5412.050 (+0.64%) |
| Windows ARM64 | 4087.600 → 4085.950 (-0.04%) | 4166.750 → 4208.700 (+1.01%) |
| macOS Apple silicon (arm64) | 2161.312 → 2503.750 (+15.84%) | 2866.333 → 2539.396 (-11.41%) |

## Apple silicon GIF display preparation

The native 12-frame, 800 × 600 GIF in CPV-2 was decoded before timing. Each process measured sixteen loops after a warm-up and retained all twelve original images for the lifetime check. The timer includes advancement and creation of the Core Graphics image for each frame. It excludes entropy decoding, drawing to a window, delays and the pixel check. The final column gives the ratio of mean loop medians. All times are milliseconds for a complete loop.

| Order | 1.3.4 | 1.3.5 | Time change |
| --- | ---: | ---: | ---: |
| 1.3.4 first | 1.9059 | 2.2317 | +17.1% |
| 1.3.5 first | 1.9534 | 3.0108 | +54.1% |
| Both orders | 1.9296 | 2.6213 | +35.8% |

## Per-case results


### Windows x64 (AMD64)

[Actions run 51963813789](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51963813789) · AMD EPYC 9V74 80-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 16732.2, 16936.1, 17155.8, 17306.0.
Peak working set in MiB for the entire benchmark in that order was 583.8, 584.0, 584.2, 584.2. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.4 | Median 1.3.5 | Time change | p95 1.3.4 | p95 1.3.5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 55.66 | 57.55 | +3.4% | 61.86 | 61.22 |
| JPEG 24 MP progressive | 195.87 | 194.83 | -0.5% | 207.17 | 204.83 |
| JPEG 48 MP baseline | 153.76 | 158.91 | +3.3% | 156.75 | 167.23 |
| PNG 4 MP RGB | 10.86 | 11.00 | +1.3% | 11.68 | 11.12 |
| PNG 12 MP RGBA | 59.38 | 59.69 | +0.5% | 59.90 | 60.09 |
| WebP 4 MP lossless | 6.37 | 6.44 | +1.1% | 6.46 | 6.51 |
| WebP 12 MP lossy | 267.80 | 267.86 | +0.0% | 269.84 | 270.71 |
| HEIC 12 MP 8-bit | 206.63 | 192.11 | -7.0% | 217.68 | 220.14 |
| HEIC 48 MP 10-bit | 898.92 | 844.90 | -6.0% | 926.99 | 891.01 |
| AVIF 4 MP 8-bit | 228.16 | 239.13 | +4.8% | 240.88 | 251.50 |
| AVIF 12 MP 10-bit | 763.60 | 765.97 | +0.3% | 770.73 | 777.34 |
| JPEG XL 12 MP lossy | 186.80 | 187.83 | +0.6% | 187.31 | 191.47 |
| JPEG XL 24 MP lossless | 658.13 | 659.14 | +0.2% | 673.29 | 667.33 |
| BMP 12 MP | 8.01 | 8.14 | +1.6% | 8.08 | 8.53 |
| BMP 48 MP | 31.30 | 31.36 | +0.2% | 32.70 | 31.84 |
| JPEG 256 px | 19.25 | 19.41 | +0.9% | 19.55 | 19.53 |
| PNG 256 px | 50.60 | 50.22 | -0.7% | 50.76 | 50.50 |
| WebP 256 px | 272.90 | 273.93 | +0.4% | 280.63 | 277.03 |
| HEIC 256 px | 190.99 | 195.67 | +2.5% | 206.68 | 198.93 |
| AVIF 256 px | 229.70 | 231.05 | +0.6% | 235.14 | 237.15 |
| JPEG XL 256 px | 192.38 | 190.75 | -0.8% | 197.20 | 192.59 |
| GIF 256 px | 1.64 | 1.63 | -0.6% | 1.66 | 1.65 |
| Animated WebP 256 px | 12.30 | 12.16 | -1.1% | 13.65 | 12.90 |
| APNG 256 px | 8.53 | 8.21 | -3.8% | 9.15 | 9.53 |
| BMP 256 px | 7.80 | 7.78 | -0.3% | 8.05 | 7.92 |
| GIF 800 x 600 | 3.45 | 3.31 | -3.9% | 3.50 | 3.56 |
| Animated WebP 1080p | 41.52 | 42.10 | +1.4% | 42.26 | 44.06 |
| APNG 1080p | 37.09 | 36.89 | -0.5% | 38.11 | 37.95 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 52.6141 ms
200 MP, 600004112 bytes, peak read 480000, 256px 65.3716 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 206.205 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 101.766 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51963813789](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51963813789) · Cobalt 100 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 19148.5, 19249.8, 19198.7, 19180.1.
Peak working set in MiB for the entire benchmark in that order was 589.2, 588.9, 588.9, 586.8. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.4 | Median 1.3.5 | Time change | p95 1.3.4 | p95 1.3.5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 64.27 | 63.19 | -1.7% | 65.22 | 64.44 |
| JPEG 24 MP progressive | 156.28 | 155.58 | -0.4% | 156.83 | 157.80 |
| JPEG 48 MP baseline | 125.32 | 119.23 | -4.9% | 125.80 | 120.00 |
| PNG 4 MP RGB | 8.51 | 8.57 | +0.7% | 8.59 | 8.62 |
| PNG 12 MP RGBA | 58.62 | 58.66 | +0.1% | 59.12 | 59.15 |
| WebP 4 MP lossless | 6.05 | 5.98 | -1.0% | 6.09 | 6.00 |
| WebP 12 MP lossy | 204.87 | 204.77 | -0.0% | 205.18 | 205.93 |
| HEIC 12 MP 8-bit | 224.09 | 225.25 | +0.5% | 224.85 | 226.05 |
| HEIC 48 MP 10-bit | 838.57 | 849.64 | +1.3% | 841.84 | 858.73 |
| AVIF 4 MP 8-bit | 212.87 | 214.67 | +0.8% | 215.01 | 215.08 |
| AVIF 12 MP 10-bit | 691.61 | 696.77 | +0.7% | 692.37 | 698.51 |
| JPEG XL 12 MP lossy | 175.68 | 175.23 | -0.3% | 176.04 | 176.81 |
| JPEG XL 24 MP lossless | 449.99 | 451.84 | +0.4% | 460.52 | 453.84 |
| BMP 12 MP | 6.41 | 6.40 | -0.1% | 6.50 | 6.57 |
| BMP 48 MP | 26.02 | 26.00 | -0.1% | 26.77 | 26.93 |
| JPEG 256 px | 20.83 | 20.95 | +0.6% | 20.89 | 20.99 |
| PNG 256 px | 59.88 | 59.64 | -0.4% | 60.01 | 59.77 |
| WebP 256 px | 208.13 | 208.05 | -0.0% | 208.82 | 209.46 |
| HEIC 256 px | 248.20 | 249.22 | +0.4% | 249.37 | 249.50 |
| AVIF 256 px | 218.55 | 219.59 | +0.5% | 218.82 | 220.12 |
| JPEG XL 256 px | 179.23 | 178.85 | -0.2% | 181.43 | 180.14 |
| GIF 256 px | 1.02 | 0.96 | -6.2% | 1.06 | 1.00 |
| Animated WebP 256 px | 12.02 | 12.02 | +0.0% | 12.09 | 12.11 |
| APNG 256 px | 7.21 | 7.28 | +1.0% | 7.28 | 7.45 |
| BMP 256 px | 8.31 | 7.99 | -3.8% | 8.52 | 8.17 |
| GIF 800 x 600 | 2.84 | 2.82 | -0.7% | 2.96 | 2.90 |
| Animated WebP 1080p | 29.09 | 29.29 | +0.7% | 29.17 | 29.84 |
| APNG 1080p | 24.93 | 25.15 | +0.9% | 25.14 | 25.25 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 65.6723 ms
200 MP, 600004112 bytes, peak read 480000, 256px 80.8286 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 227.851 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 114.413 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51965627078](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51965627078) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 17106.1, 18766.4, 20427.6, 21201.3.
Peak working set in MiB for the entire benchmark in that order was 1105.4, 1118.5, 1128.7, 1133.2. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.4 | Median 1.3.5 | Time change | p95 1.3.4 | p95 1.3.5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 82.15 | 69.53 | -15.4% | 92.77 | 82.01 |
| JPEG 24 MP progressive | 200.58 | 198.60 | -1.0% | 220.70 | 292.18 |
| JPEG 48 MP baseline | 183.47 | 152.65 | -16.8% | 257.62 | 276.79 |
| PNG 4 MP RGB | 10.95 | 8.74 | -20.2% | 12.91 | 11.51 |
| PNG 12 MP RGBA | 87.80 | 93.64 | +6.6% | 92.93 | 107.35 |
| WebP 4 MP lossless | 5.06 | 3.35 | -33.7% | 6.70 | 4.81 |
| WebP 12 MP lossy | 130.46 | 143.42 | +9.9% | 167.89 | 179.54 |
| HEIC 12 MP 8-bit | 191.96 | 182.64 | -4.9% | 226.68 | 213.04 |
| HEIC 48 MP 10-bit | 651.79 | 805.23 | +23.5% | 813.65 | 1016.75 |
| AVIF 4 MP 8-bit | 174.03 | 189.21 | +8.7% | 225.46 | 220.94 |
| AVIF 12 MP 10-bit | 647.40 | 684.20 | +5.7% | 886.18 | 778.67 |
| JPEG XL 12 MP lossy | 186.32 | 165.95 | -10.9% | 236.47 | 210.73 |
| JPEG XL 24 MP lossless | 553.18 | 678.53 | +22.7% | 753.66 | 770.79 |
| BMP 12 MP | 5.60 | 6.77 | +20.9% | 6.38 | 8.92 |
| BMP 48 MP | 34.60 | 33.57 | -3.0% | 90.19 | 103.48 |
| JPEG 256 px | 17.08 | 19.78 | +15.8% | 17.75 | 23.20 |
| PNG 256 px | 59.55 | 73.18 | +22.9% | 82.69 | 77.49 |
| WebP 256 px | 115.64 | 128.90 | +11.5% | 128.85 | 143.93 |
| HEIC 256 px | 157.76 | 169.94 | +7.7% | 168.91 | 199.40 |
| AVIF 256 px | 187.33 | 185.92 | -0.7% | 253.11 | 197.57 |
| JPEG XL 256 px | 165.73 | 154.26 | -6.9% | 204.47 | 186.93 |
| GIF 256 px | 0.93 | 0.84 | -9.5% | 1.49 | 1.21 |
| Animated WebP 256 px | 7.16 | 6.19 | -13.6% | 8.95 | 8.67 |
| APNG 256 px | 7.15 | 8.33 | +16.5% | 8.12 | 10.50 |
| BMP 256 px | 4.48 | 5.06 | +12.9% | 5.13 | 5.86 |
| GIF 800 x 600 | 3.02 | 2.94 | -2.6% | 6.51 | 4.89 |
| Animated WebP 1080p | 22.28 | 17.88 | -19.7% | 28.32 | 21.03 |
| APNG 1080p | 33.69 | 28.58 | -15.2% | 48.44 | 33.45 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 43.858 ms
200 MP, 600004112 bytes, peak read 480000, 256px 50.7148 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 240.281 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 109.661 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The [same Apple silicon runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51965627078) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.3.5, 1.3.4, 1.3.4, 1.3.5 order were 24540.5, 25128.0, 25062.8, 25677.5. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 21417.32 → 21194.44 (-1.0%) | 26361.16 → 27463.14 (+4.2%) | 84922.83 → 89126.60 (+5.0%) | 25095.39 → 25108.96 (+0.1%) |

| Case | Median 1.3.4 | Median 1.3.5 | Time change | p95 1.3.4 | p95 1.3.5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 45.52 | 54.55 | +19.8% | 50.52 | 66.96 |
| JPEG 24 MP progressive | 134.46 | 149.97 | +11.5% | 142.92 | 178.22 |
| JPEG 48 MP baseline | 108.63 | 101.50 | -6.6% | 170.64 | 118.36 |
| PNG 4 MP RGB | 7.39 | 7.21 | -2.4% | 8.00 | 7.60 |
| PNG 12 MP RGBA | 65.71 | 62.03 | -5.6% | 72.38 | 65.54 |
| WebP 4 MP lossless | 3.11 | 3.02 | -3.1% | 3.44 | 3.45 |
| WebP 12 MP lossy | 111.52 | 106.24 | -4.7% | 118.16 | 108.07 |
| HEIC 12 MP 8-bit | 126.48 | 138.12 | +9.2% | 172.89 | 169.27 |
| HEIC 48 MP 10-bit | 483.85 | 533.71 | +10.3% | 514.42 | 590.23 |
| AVIF 4 MP 8-bit | 148.04 | 142.23 | -3.9% | 159.40 | 151.55 |
| AVIF 12 MP 10-bit | 447.12 | 434.72 | -2.8% | 470.30 | 494.13 |
| JPEG XL 12 MP lossy | 118.80 | 128.61 | +8.3% | 133.66 | 144.08 |
| JPEG XL 24 MP lossless | 579.50 | 540.17 | -6.8% | 729.38 | 606.02 |
| BMP 12 MP | 7.14 | 5.90 | -17.4% | 8.85 | 6.98 |
| BMP 48 MP | 25.05 | 23.77 | -5.1% | 43.66 | 36.50 |
| JPEG 256 px | 19.74 | 16.24 | -17.7% | 21.39 | 16.78 |
| PNG 256 px | 51.26 | 51.57 | +0.6% | 57.51 | 66.12 |
| WebP 256 px | 115.02 | 105.69 | -8.1% | 118.28 | 108.71 |
| HEIC 256 px | 140.12 | 125.36 | -10.5% | 174.89 | 127.01 |
| AVIF 256 px | 135.15 | 128.84 | -4.7% | 151.20 | 129.79 |
| JPEG XL 256 px | 117.80 | 115.98 | -1.5% | 137.79 | 118.68 |
| GIF 256 px | 1.29 | 1.18 | -8.2% | 1.56 | 1.47 |
| Animated WebP 256 px | 5.71 | 5.68 | -0.5% | 6.05 | 6.05 |
| APNG 256 px | 6.94 | 6.91 | -0.4% | 9.21 | 8.34 |
| BMP 256 px | 4.73 | 5.38 | +13.7% | 5.34 | 5.54 |
| GIF 800 x 600 | 2.92 | 3.02 | +3.5% | 3.06 | 4.20 |
| Animated WebP 1080p | 20.86 | 19.47 | -6.7% | 23.51 | 27.62 |
| APNG 1080p | 32.76 | 29.39 | -10.3% | 35.17 | 32.21 |

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51965627078) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.4, 1.3.5, 1.3.5, 1.3.4 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.4 sum (ms) | 1.3.5 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1416.81 | 1386.28 | -2.2% | +6.4% |
| 96 px | 10 | 616.87 | 648.93 | +5.2% | -0.1% |
| 128 px | 10 | 606.30 | 686.74 | +13.3% | +3.1% |
| 256 px | 10 | 641.59 | 656.99 | +2.4% | +0.4% |
| 512 px | 10 | 676.28 | 640.11 | -5.3% | -4.8% |
| 1024 px | 10 | 727.78 | 705.62 | -3.0% | -8.1% |
| All thumbnails | 50 | 3268.81 | 3338.39 | +2.1% | -2.0% |

Maximum individual process peak RSS in execution order (MiB) was 383.9, 384.7, 384.9, 383.9. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.4 → 1.3.5 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.54 → 0.46 | 16.28 → 17.06 | 17.09 → 19.56 | 16.88 → 16.48 | 29.30 → 28.83 | 46.92 → 47.00 |
| JPEG 24 MP progressive | 138.24 → 140.45 | — | — | — | — | — |
| JPEG 48 MP baseline | 97.11 → 95.09 | — | — | — | — | — |
| PNG 4 MP RGB | 0.06 → 0.09 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.71 → 0.68 | 49.90 → 49.12 | 50.04 → 49.27 | 51.32 → 50.66 | 56.75 → 54.66 | 64.57 → 63.41 |
| WebP 4 MP lossless | 0.17 → 0.17 | — | — | — | — | — |
| WebP 12 MP lossy | 0.20 → 0.19 | 132.71 → 114.04 | 125.30 → 117.97 | 130.59 → 117.50 | 116.48 → 108.11 | 120.64 → 122.65 |
| HEIC 12 MP 8-bit | 0.08 → 0.09 | 131.58 → 141.62 | 136.14 → 137.31 | 132.64 → 137.99 | 142.77 → 136.72 | 154.66 → 145.84 |
| HEIC 48 MP 10-bit | 525.73 → 477.88 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.08 → 0.11 | 135.75 → 150.19 | 132.79 → 176.71 | 143.32 → 136.88 | 161.84 → 134.03 | 145.86 → 139.19 |
| AVIF 12 MP 10-bit | 0.14 → 0.27 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.17 → 0.18 | 126.93 → 153.76 | 121.49 → 162.86 | 142.18 → 173.65 | 140.04 → 149.09 | 149.58 → 145.21 |
| JPEG XL 24 MP lossless | 573.17 → 595.76 | — | — | — | — | — |
| GIF 800 x 600 | — | 1.04 → 0.85 | 1.00 → 0.72 | 1.19 → 1.34 | 2.34 → 1.93 | 0.76 → 0.47 |
| Animated WebP 1080p | — | 7.38 → 7.29 | 7.61 → 7.33 | 7.51 → 7.61 | 8.71 → 9.72 | 13.28 → 11.00 |
| APNG 1080p | — | 7.80 → 7.39 | 7.18 → 7.56 | 7.55 → 6.84 | 8.64 → 8.64 | 10.90 → 10.62 |
| BMP 12 MP | 14.92 → 14.60 | 7.50 → 7.60 | 7.65 → 7.44 | 8.41 → 8.04 | 9.41 → 8.39 | 20.59 → 20.22 |
| BMP 48 MP | 65.46 → 60.28 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51965627078) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.5, 1.3.4, 1.3.4, 1.3.5 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.4 sum (ms) | 1.3.5 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1435.65 | 1435.64 | -0.0% | -1.8% |
| 96 px | 10 | 706.51 | 636.17 | -10.0% | -3.2% |
| 128 px | 10 | 637.13 | 643.27 | +1.0% | +3.9% |
| 256 px | 10 | 676.58 | 659.31 | -2.6% | +1.8% |
| 512 px | 10 | 672.83 | 665.50 | -1.1% | +1.1% |
| 1024 px | 10 | 776.24 | 743.71 | -4.2% | -3.7% |
| All thumbnails | 50 | 3469.28 | 3347.97 | -3.5% | -0.1% |

Maximum individual process peak RSS in execution order (MiB) was 384.4, 384.1, 383.9, 384.9. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.4 → 1.3.5 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.49 → 0.56 | 16.47 → 17.40 | 17.39 → 17.81 | 17.90 → 19.45 | 29.65 → 25.96 | 68.95 → 46.19 |
| JPEG 24 MP progressive | 157.52 → 152.39 | — | — | — | — | — |
| JPEG 48 MP baseline | 126.25 → 123.18 | — | — | — | — | — |
| PNG 4 MP RGB | 0.10 → 0.07 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.77 → 0.65 | 64.72 → 63.20 | 64.48 → 60.69 | 72.80 → 64.17 | 81.94 → 65.20 | 87.80 → 81.05 |
| WebP 4 MP lossless | 0.17 → 0.13 | — | — | — | — | — |
| WebP 12 MP lossy | 0.19 → 0.24 | 109.38 → 112.31 | 106.97 → 112.34 | 100.38 → 114.59 | 100.33 → 124.28 | 107.88 → 113.14 |
| HEIC 12 MP 8-bit | 0.11 → 0.09 | 209.82 → 161.89 | 165.73 → 168.10 | 194.39 → 170.41 | 168.06 → 164.21 | 196.89 → 178.33 |
| HEIC 48 MP 10-bit | 505.83 → 509.78 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.05 → 0.06 | 135.10 → 131.45 | 135.17 → 140.62 | 124.93 → 130.81 | 130.29 → 142.01 | 137.30 → 140.37 |
| AVIF 12 MP 10-bit | 0.18 → 0.18 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.13 → 0.13 | 148.76 → 127.29 | 125.48 → 120.63 | 142.88 → 135.29 | 134.87 → 114.28 | 132.20 → 137.70 |
| JPEG XL 24 MP lossless | 570.34 → 568.99 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.62 → 0.63 | 0.64 → 0.82 | 1.19 → 1.32 | 1.58 → 1.92 | 0.40 → 0.40 |
| Animated WebP 1080p | — | 6.96 → 7.30 | 6.72 → 6.63 | 6.68 → 6.86 | 8.40 → 9.53 | 11.97 → 12.89 |
| APNG 1080p | — | 7.15 → 6.63 | 7.09 → 6.69 | 7.61 → 7.08 | 8.73 → 8.20 | 12.63 → 11.71 |
| BMP 12 MP | 15.44 → 16.50 | 7.53 → 8.06 | 7.46 → 8.93 | 7.82 → 9.33 | 8.98 → 9.91 | 20.23 → 21.92 |
| BMP 48 MP | 58.08 → 62.68 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.3.5) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51969964647)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files matched. The Windows updater selected the corresponding setup file for each architecture from 1.3.4 and skipped the update from 1.3.5.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.3.5-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.5/ClassicPhotoViewer-1.3.5-Windows-ARM64-source.zip) | 1670671 | `dbc9ea6ef1bfc67ebe3cab6af4aea3efce4e66e60c3e7bb16f5b453d4eb80407` |
| [ClassicPhotoViewer-1.3.5-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.5/ClassicPhotoViewer-1.3.5-Windows-x64-AMD64-source.zip) | 1673258 | `b144e46a9ce9031adc1d707d1b350975997e39143abfb6d9b66e8699d7f60301` |
| [ClassicPhotoViewer-1.3.5-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.5/ClassicPhotoViewer-1.3.5-macOS-Apple-silicon-arm64-source.zip) | 1514975 | `73df5c7f310003a09f3aa6e86781dd3cad1e45959ad9036ef279fbe5fac4dfed` |
| [ClassicPhotoViewer-1.3.5-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.5/ClassicPhotoViewer-1.3.5-macOS-Apple-silicon-arm64.pkg) | 5721476 | `8bcfe7128e8396105f0f7eb192899ddb195ebbcf9a68d23fe1c2f373d0600936` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.5/ClassicPhotoViewerSetup-arm64.exe) | 12329984 | `b84522e982dcd16f6bb19e0acaf80e4210527d13eac4b6852a98058a20bd13fa` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.5/ClassicPhotoViewerSetup.exe) | 13243392 | `c994889ccad6251ad3275f2ce97777924761cda25ae925d5fa8ebabc5b206452` |
