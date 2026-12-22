# Classic Photo Viewer UI 0.5.6 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.5.6) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/52dfdc5137d05397a3cfad1f1a873d00d8f6db540da384beb26456257f65d35b) · [Supported subsets](RELEASE_0.5.6_README.md) · [Test record](../tests/native_release_stage.json)

[Full regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51063348808) · [Windows camera integration](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51063348785) · [Windows upgrade](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51063348711) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51081534283) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51081891359)

## Stage 10

Open more Canon, Sony, Fujifilm, Olympus, Panasonic, Hasselblad, Leaf and Phase One files. View supported Insta360 X3 panoramas at full resolution. Explorer can use a matching camera preview or create a reduced image directly from supported packed pixels. Setup adds JPS, PNS, INSP and THM while preserving existing selections.

The Windows x64 viewer, Setup and optional Explorer handler use project-written C++23. Independent readers ran separately during qualification. They are absent from the product and its build dependencies. The new associations bring the registry to 194 extensions. This counts suffixes, including aliases.

### 0.5.4 · Camera modes

- Added packed Canon CHDK layouts and EOS 5D Mark IV sRAW and mRAW handling. Replayed CR3, C-RAW and Nikon NEF, including Z8 and Z9 samples. Decoding a sample does not establish support for every HE or HE★ mode.
- Sony lossless tiles include Bayer and subsampled 4:2:0 and 4:2:2 data. The 4:2:0 predictor keeps separate luma histories. Tests include ILCE-7RM5, ILCE-7M4 and ILCE-7M5. Compression 32766 remains limited to a labeled camera preview.
- Exercised X-Trans, GFX 100 compressed 16-bit RAF, OM-1 high-resolution images, Pentax K-1 PEF and DNG and DC-S5 high-resolution RW2. Some files already worked before this release.

### 0.5.5 · Medium format, older cameras and related formats

- Decode additional Phase One and Leaf IIQ rows with Sv2 and 16-bit compression. Row jobs have independent predictors and bounded output. Tested the IQ4 150MP with a 14,308 × 10,760 sensor and a 14,204 × 10,652 active image. The 256 px requests on IDs 3896 and 3900 read 974,864 bytes each from files over 160 MB. Tested Hasselblad X2D 100C and replayed the existing Leica and Sigma sets.
- Recognize selected bare layouts by dimensions, byte count and sampled structure or black borders. These include older Kodak C330 and C603/C643, Pentax and several action cameras. Reduced thumbnails can accumulate directly from packed data. Headerless identification is heuristic and can fail on flat, ambiguous or unfamiliar scenes.
- Seven independent files across INSP, JPS, PNS and THM opened and supplied all 35 thumbnails at 96, 128, 256, 512 and 1024 px. See the test record for sources, hashes, dimensions and paths. Stereo pairs and lens views retain their stored layout. The viewer does not synthesize depth, stitch or project panoramas.
- A 20,740,602-byte Insta360 X3 INSP originally failed at a terminal restart. Standalone display accepts the next expected restart immediately before EOI after the last complete baseline scan. Strict embedded JPEG checks remain. The 2:1 full-size camera path with a matching trailer has a 512 MiB combined plane and output cap. This example opens at 11,968 × 5,984. Across all RGB samples the largest difference from the independent Pillow JPEG read was one code value, with mean absolute difference 0.0169. All five seekable requests read 1,048,624 bytes each. The three small sizes used Exif and the two larger ones used the 1920 × 960 multipart APP2 JPEG. Memory and stream thumbnail pixels matched.
- No identified Kodak K25, Casio BAY or legacy CAP original could be verified. These three remain open and have no new associations. The large IIQ path still has a 256 MiB encoded input limit and a 150 Mi sensor-site limit.

### 0.5.6 · Development and color

- Use available camera matrices, black and white endpoints and shot white balance. Directional interpolation on the bare Bayer, IIQ and tiled Sony paths compares neighboring samples of the same color, retaining an isotropic estimate at ties. It can preserve a saturated edge but cannot recover details lost at capture.
- Precompute normalization for large uniform-level mosaics, supported linear DNG and merged Pentax frames. Spatial black deltas, gain maps and other spatial operations retain their dedicated handling. Multi-exposure merging remains limited to supported Pentax layouts. Camera color is approximate, particularly where the original lacks usable metadata. Apple ProRAW and Samsung Expert RAW coverage depends on the DNG layout.
- All four Canon reference sensors matched word for word. The rendered RGB comparison against the independent test calculation gave a peak difference of one code value out of 255 and mean absolute differences of 0.0094–0.0207. This comparison measures the implemented rendering model. It does not establish agreement with a camera manufacturer's own software.

## RAW evidence

[Per-file results](../tests/p526_camera_results.jsonl) · [Original survey](../tests/p60_raw_corpus.jsonl) · [Previous camera results](../tests/p521_camera_results.jsonl) · [DNG inputs](../tests/p521_dng_corpus.jsonl) · [C++ probe](../tests/p60_raw_probe.cpp)

The fixed survey compares with the archived 0.4.1 camera results. The performance table below uses a separate 0.5.3 build.

| Survey of 454 originals | Previous | 0.5.6 |
| --- | ---: | ---: |
| Sensor outputs | 388 | 445 |
| CRW sensors | 3 | 17 |
| CR2 sensors | 35 | 38 |
| Generic RAW sensors | 17 | 42 |
| IIQ sensors | 20 | 35 |
| Open excluding previews | 400 | 453 |
| Preview only | 1 | 1 |
| Open failed | 53 | 0 |
| 256 px thumbnails | 412 | 454 |

All 388 previous sensor hashes matched. Of the 57 additional sensor outputs, 47 matched independently unpacked words from rawpy, including all 15 additional IIQ cases. Ten had independent packing checks only. Across 72 DNG survey inputs both display and thumbnail fingerprints matched their recorded results. The extended set of 46 camera files gave 43 sensor outputs and three previews. In that set 38 matches to independent words are recorded. DC-S5 ID 4098 agrees for 8,016 of 8,018 stored rows. The reference supplies zeroes in the last two rows, where the project unpacks 24,080 differing words. This discrepancy is unresolved.

After removing five overlaps, 567 distinct SHA-256 inputs produced 555 sensor results, eight ordinary JPEGs under camera suffixes and four labeled ARW previews. All 567 produced 256 px thumbnails. The previews are IDs 8846, 8847, 8849 and 8850. The counts describe this corpus only.

For reproduction, build the two project libraries in Release mode. On Linux the probe can be linked with the following command.

```sh
c++ -std=c++23 -O3 -DNDEBUG -Isrc -Ibuild/generated tests/p60_raw_probe.cpp build/libcpv_thumbnail_core.a build/libcpv_codec.a -pthread -o build/camera-probe
```

Verify the original against the recorded SHA-256 before piping it to the probe. With `--samples`, hash standard output as little-endian 16-bit sensor words. A missing digest denotes an ordinary image or preview-only result. For PEF the probe checks the primary plane separately from the viewer's merging. Without flags the probe reports the stream thumbnail and viewer dimensions and BGRA fingerprints on standard error. The fingerprint starts at zero and updates by multiplying by 131 and adding each byte modulo 2^64. A missing independent check means only the project output is recorded. The manifest contains no original photos.

## Performance

Warm in-memory milliseconds on one Linux AMD64 host with matching Release flags. A fresh process times a 256 px seekable thumbnail followed by a viewer call. Exclude file reading, process launch and fingerprint calculation. After one warm-up per build, take the median of five runs per build in alternating order. Each run checks the recorded output for consistency. A failed open has no timing. The Sony preview timing measures a preview only.

| ID and model | Open 0.5.3 | Open 0.5.6 | 256 px 0.5.3 | 256 px 0.5.6 | Display fingerprint |
| --- | ---: | ---: | ---: | ---: | --- |
| 557 · PowerShot S3 IS | failed | 63.70 | failed | 15.48 | — |
| 747 · PowerShot SX40 HS | failed | 119.08 | failed | 25.26 | — |
| 590 · Kodak C330 | failed | 24.51 | failed | 8.48 | — |
| 3130 · Xplorer V | failed | 112.78 | failed | 25.77 | — |
| 1785 · D1X | 165.21 | 163.09 | 181.60 | 192.03 | same |
| 7797 · OM-3 | 1144.90 | 1349.69 | 26.95 | 26.48 | same |
| 3559 · iXM-100 | 1029.68 | 1285.19 | 29.93 | 25.85 | changed |
| 6697 · Galaxy S23 | 2214.24 | 2152.84 | 178.79 | 172.78 | same |
| 7150 · Galaxy S23+ | 1539.95 | 1759.81 | 142.20 | 182.92 | same |
| 2471 · K-1 | 1015.90 | 967.48 | 101.67 | 102.21 | same |
| 2474 · K-1 | 1182.16 | 869.91 | 113.04 | 106.54 | same |
| 8849 · ILCE-7M5 (preview) | 378.75 | 419.31 | 16.57 | 16.23 | same |

The iXM-100 rendering changed with the new IIQ processing. Sensor hashes and display fingerprints are independent. The K-1 DNG opened about 26% faster. Opening the iXM-100 and OM-3 files took about 25% and 18% longer respectively. The S23+ thumbnail took 183 ms versus 142 ms. A second five-run comparison pinned to a single logical CPU still showed the K-1 DNG improvement and the iXM-100 and OM-3 slowdowns. The S23+ thumbnail difference narrowed to 149 versus 143 ms. All display and thumbnail hashes were stable across the two measurement setups for each build. Both sets of measurements are in the test record. File layout, processor and scheduling affect these results.

### Windows Explorer provider

The independent Windows job called the exact release DLL through COM in a test process. Each of the 15 file and size combinations returned consistent bitmap hashes across five requests. These are median milliseconds per request, excluding Explorer cache and UI overhead. The test record also gives maxima and peak working set.

| File | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: |
| 557.crw | 13.45 | 13.44 | 15.18 | 23.84 | 50.27 |
| 590.raw | 5.42 | 5.78 | 8.03 | 16.54 | 14.62 |
| 747.cr2 | 31.37 | 32.66 | 33.37 | 44.72 | 105.13 |

## Regression and distribution

- All 158 local CTest cases passed. The Windows migration job checked upgrades from 40 previous versions including 0.5.3, keeping the chosen associations and thumbnail options in a Unicode installation path. The Linux and Windows qualification, camera integration and upgrade jobs are linked above.
- All 2,736 historical outcomes matched. There were 2,710 display and 2,710 thumbnail successes and 12,123 frames. Results include 20 partial recoveries, two posters and two base layers. There were 26 expected rejections.
- The professional survey gave 1,038 displays and 1,039 thumbnails on 1,071 files. All 1,689 vector outcomes matched. The additional 1,002 Internet fixtures matched at five sizes, with 977 readable including partial results and posters.
- Exact independent WebP checks covered 17,403 frames in 300 animations and 337 frames in seven YTLR animations. In the separate GIF comparison 6,106 of 6,125 visible frames and all delays matched the reference, unchanged from 0.5.3. The APNG comparison covered 905 frames in 97 sequences with a maximum channel difference of one.
- Additional checks covered 576 JPEG coding variants, 400 repaired header cases, 3,412 exact TIFF dispatch checks and 237 malformed TIFF rejections, 40 exact JPEG 2000 checks, 2,048 orientation cases and 900 scientific fixtures. The suites overlap and should not be summed.
- Verified 442 clean production files and all five release downloads. The main branch and release tag point to the audited commit. Tests, independent comparisons and reports stay on the development branch.
