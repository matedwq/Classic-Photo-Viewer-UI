# Classic Photo Viewer UI 0.4.1 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.4.1) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/e2bb0767118724148455baef22927a225e4365887c1c3146b75780c9dee07cac) · [Supported subsets](RELEASE_0.4.1_README.md) · [Test record](../tests/native_release_stage.json)

[Full regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50831681457) · [Windows upgrade](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50831681442) · [Camera integration](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50831681433) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50849940384) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50850242051)

## What changed

The Windows x64 viewer and Explorer provider use project-written C++23. All reference tools below ran separately during testing. The installer adds GPR and MDC at the end of the association list, preserving the earlier 172 choices. The portable viewer, thumbnail DLL and installer have no external codec requirement.

### 0.3.9 · Consumer and professional cameras

- Native sensor decoding now covers two additional Canon CIFF layouts (PowerShot Pro70 and G1) and four additional CR2 examples. The complementary color sensors need a different reconstruction from a conventional Bayer camera.
- Additional Nikon layouts include D1X rectangular photosites, Nikon 1 V1, D810 Small RAW and COOLSCAN IV ED and V ED RGB scans. Additional Panasonic and Leica files include DMC-L10, DMC-FZ50 and D-LUX 3. A high-resolution OM-3 ORF now develops from its sensor.
- Existing paths were replayed for CR3 including C-RAW, reduced Canon CR2, Nikon HE, Sony compressed RAW, Fuji X-Trans and GFX, Olympus and Panasonic. The table measures actual layouts. It does not establish support for every sRAW, mRAW, HE, HE★, lossless or lossy variant.

### 0.4.0 · Digital backs and less common sensors

- Five additional Phase One IIQ sensors and a Leaf MOS were decoded, including indexed high-resolution rows and alternating field order. Rechecked Hasselblad, Sigma X3F, Leica and Pentax.
- GoPro GPR supports selected VC-5 Bayer streams from HERO5, HERO6, HERO7, HERO8 Black and FUSION. Decode the four wavelet channels independently. Omit unneeded synthesis levels for small thumbnails. A separate full development path retains all levels.
- Minolta RD 175 MDC reconstructs the CCD fields. Kodak C603 RAW uses the verified Hebe header, RGGB phase, dimensions, white balance and embedded 256-entry linearization table. Files with no trustworthy layout identifier are rejected.
- **Open items** include Kodak K25, Casio BAY and CAP. No authenticated model-specific samples for these three suffixes were available in the checked public collections. They have no new extension association. Some IIQ Sv2 and other compression modes, 150 MP backs over the working limit, untagged CHDK and generic sensor dumps remain outside the qualified set. A Sony ILCE-7M5 example has preview-only display.

### 0.4.1 · Sensor reconstruction and mobile DNG

- Four matched exposures inside selected Pentax PEF and DNG files are aligned in linear sensor space before color conversion. Two green samples help identify movement. In mismatched areas the decoder interpolates from the first exposure. Movement, registration and camera-specific tone curves can still produce differences. No automatic merge across separate files. Explorer uses a preview or one reduced exposure.
- A Galaxy SM-S901E DNG contains a single modular JPEG XL strip. All 36,000,000 unsigned RGB16 samples matched a separate linear reference before applying the DNG display transform. The seekable thumbnail read about 2.1 MB of 43 MB. Two Galaxy S23-series files use JPEG restart padding in their previews. At 256 px the viewer reads about 7.7 and 8.4 MB for these thumbnails. The S23+ preview now uses reduced JPEG IDCT. Its median thumbnail time dropped from 1,041 to 151 ms with identical full-image pixels.
- Independent strips and tiles can decode concurrently with a maximum of four workers. Native-endian uncompressed 16-bit rows use a contiguous copy. Other byte orders retain explicit conversion.
- The [72-file DNG survey](../tests/p521_dng_corpus.jsonl) covers Apple, Samsung, Google and Pentax. All 72 now develop and have thumbnails. Six previously returned a preview and two lacked thumbnails. The 66 previous full-image fingerprints are unchanged. There are 39 additional sources outside the two main surveys. Five Pentax DNGs and six PEFs exercised in-file Pixel Shift. Camera model and suffix alone do not prove coverage of every Apple ProRAW or Samsung Expert RAW option.
- Color and highlights are display approximations. Gains and matrices depend on the recorded mode. Matching packed words cannot establish an exact manufacturer rendering. Some white balance, complementary filter, infrared, high-efficiency, D810 tone response, wavelet, lens and motion corrections need additional reference data.

## RAW evidence

[Source manifest](../tests/p60_raw_corpus.jsonl) · [New results keyed by source ID](../tests/p521_camera_results.jsonl) · [Native input probe](../tests/p60_raw_probe.cpp)

Replay the unmodified input with the matching SHA-256 through the probe on standard input. Use its --samples mode to hash the little-endian sensor words. A missing sensor hash can still correspond to an ordinary decoded image. The PEF sensor comparison uses IFD0, while the viewer separately combines the four exposures. The viewer column excludes preview-only results. The arrows compare 0.3.8 with 0.4.1.

| Suffix | Files | Sensor | Viewer | 256 px |
| --- | ---: | ---: | ---: | ---: |
| 3FR | 6 | 6 → 6 | 6 → 6 | 6 → 6 |
| ARW | 42 | 41 → 41 | 41 → 41 | 42 → 42 |
| CR2 | 38 | 31 → 35 | 31 → 35 | 35 → 35 |
| CR3 | 35 | 35 → 35 | 35 → 35 | 35 → 35 |
| CRW | 17 | 1 → 3 | 1 → 3 | 1 → 3 |
| DCR | 5 | 5 → 5 | 5 → 5 | 5 → 5 |
| DNG | 24 | 23 → 23 | 24 → 24 | 24 → 24 |
| FFF | 11 | 11 → 11 | 11 → 11 | 11 → 11 |
| GPR | 5 | 0 → 5 | 0 → 5 | 0 → 5 |
| IIQ | 35 | 15 → 20 | 19 → 24 | 35 → 35 |
| KDC | 5 | 5 → 5 | 5 → 5 | 5 → 5 |
| MDC | 1 | 0 → 1 | 0 → 1 | 0 → 1 |
| MOS | 4 | 3 → 4 | 3 → 4 | 3 → 4 |
| NEF | 45 | 40 → 45 | 40 → 45 | 42 → 45 |
| ORF | 24 | 23 → 24 | 23 → 24 | 24 → 24 |
| ORI | 19 | 19 → 19 | 19 → 19 | 19 → 19 |
| PEF | 6 | 6 → 6 | 6 → 6 | 6 → 6 |
| RAF | 36 | 36 → 36 | 36 → 36 | 36 → 36 |
| RAW | 49 | 10 → 17 | 17 → 24 | 18 → 24 |
| RW2 | 35 | 35 → 35 | 35 → 35 | 35 → 35 |
| RWL | 12 | 12 → 12 | 12 → 12 | 12 → 12 |
| **Total** | **454** | **357 → 388** | **369 → 400** | **394 → 412** |

Preview-only results fell from 8 to 1. Full rejections fell from 77 to 53. All 357 prior sensor fingerprints are unchanged. Of the 31 new sensor outputs, 22 matched the independent unpacked buffers exactly. The two COOLSCAN comparisons match on all RGB channels after ignoring reference padding. Nikon 1 V1 was compared on the active region. On D810 Small RAW the largest channel difference from the independent decoder was 16 units. The five GPR files passed structural, reconstruction and thumbnail checks without an independent exact sensor reference. Every request at 96, 128, 256, 512 and 1024 px succeeded across 41 selected inputs (205 requests).

## PDF opening and page navigation

- The toolbar and Left/Right arrows turn pages in books. PgUp/PgDn still work. Ctrl+Left/Right and Shift+wheel select another file. Ordinary photo navigation still wraps.
- The stream reader recognizes counted CR, LF and CRLF line endings while validating the compressed data. Additional paths cover sampled separation tints, gray data, WinAnsi CFF subsets, blank pages and word-aligned Group 4 fax data. Read-only support includes a subset of Standard V2/R3 documents that authorize an empty user password.
- Four privately supplied books had 289, 502, 335 and 160 pages. Earlier 256 px page rendering failed on 282, 348 and 334 pages of the first three and could not load the fourth. Every page now renders at the normal viewer size and at 256 px. Forward and reverse playback produced identical pixels for each of the 1,286 pages. Twenty selected pages were compared with Poppler. On the affected CFF page the average absolute channel error on a 64 × 64 reduction fell from 12.5 to 2.92 out of 255. These checks do not establish typographic equivalence.
- Two previous PDFs (400 and 318 pages) and an 860-page FB2 also passed forward and backward traversal. No private files, titles or contents are in the test repository. Complex PDF fonts, masks, print effects, unsupported encryption and damaged page objects can still differ or fail.

## Performance

Same Linux x64 host, native optimized builds, alternating order. These are decode timings outside the Windows shell. File system, antivirus, Explorer caching and screen presentation can change the user-visible time.

The 20 largest DNGs in the pinned survey had identical full-image fingerprints. For each file and build there was a cache eviction hint on one initial run, then three warm runs. Median / p95 including the file read changed from **525 / 2,060 ms** to **486 / 1,847 ms**, within the 500 / 2,000 ms goals in this run. Decode alone changed from 501 / 2,039 to 469 / 1,821 ms. Peak RSS was 699.1 / 699.4 MiB.

Selected warm medians in milliseconds with normal scheduling, three repetitions after the initial pass. The JPEG used for an Explorer thumbnail is distinct from the full-image path.

| Model | Display pixels | Open | 256 px | Thumbnail source |
| --- | ---: | ---: | ---: | --- |
| HERO5 Black | 4000 × 3000 | 233.9 | 17.7 | gpr-wavelet |
| HERO6 Black | 4000 × 3000 | 244.3 | 22.4 | gpr-wavelet |
| HERO7 Black | 4000 × 3000 | 233.7 | 23.8 | gpr-wavelet |
| HERO8 Black | 4000 × 3000 | 225.8 | 22.2 | gpr-wavelet |
| GoPro FUSION | 3104 × 3000 | 158.4 | 13.3 | gpr-wavelet |
| Minolta RD 175 | 1534 × 986 | 19.7 | 6.0 | camera-bayer-reduced |
| Kodak C603 | 2864 × 2152 | 37.1 | 15.8 | camera-bayer-reduced |
| Nikon D810 Small RAW | 3680 × 2456 | 166.1 | 30.7 | camera-small-jpeg |
| OM System OM-3 | 8170 × 6132 | 1079.2 | 23.8 | camera-jpeg-preview |
| Pentax K-70 DNG | 6000 × 4000 | 781.0 | 78.7 | dng-jpeg-preview |
| Pentax K-1 PEF | 7376 × 4932 | 1256.1 | 104.1 | camera-jpeg-preview |
| Pentax K-1 DNG | 7360 × 4912 | 1068.0 | 103.5 | dng-jpeg-preview |
| Pentax K-1 Mark II DNG | 7360 × 4912 | 1268.5 | 114.2 | dng-jpeg-preview |
| Galaxy S23 | 8160 × 6120 | 2124.2 | 163.6 | dng-jpeg-preview |
| Galaxy S23 Ultra | 8160 × 6120 | 2069.5 | 176.0 | dng-jpeg-preview |
| Galaxy S23+ | 6120 × 8160 | 1496.6 | 150.9 | dng-jpeg-preview |
| Galaxy SM-S901E | 3000 × 4000 | 810.0 | 50.4 | dng-jpeg-preview |

The separate single-core comparison uses one initial and five warm passes, including all five thumbnail sizes. Values below are median / p95 in milliseconds. The recorded comparisons include dimensions, pixel fingerprints, read counts and thumbnail paths. All 116 inputs matched on these measures.

| Sample group | Files | Open 0.3.8 | Open 0.4.1 | 256 px 0.3.8 | 256 px 0.4.1 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Nikon | 2 | 335.96 / 544.79 | 312.14 / 526.39 | 4.59 / 7.83 | 5.01 / 6.07 |
| 48MP | 2 | 3968.94 / 4992.92 | 3942.86 / 4579.48 | 3762.27 / 4910.18 | 3642.03 / 4789.98 |
| Canon | 1 | 1359.39 / 1512.47 | 1298.44 / 1395.56 | 158.24 / 171.60 | 154.84 / 186.39 |
| Leica | 1 | 160.16 / 199.85 | 172.71 / 241.77 | 17.67 / 20.58 | 19.86 / 29.86 |
| DNG | 2 | 226.02 / 497.79 | 231.25 / 465.46 | 42.02 / 67.02 | 40.41 / 73.34 |
| jpg | 12 | 115.99 / 438.45 | 95.32 / 463.60 | 31.27 / 42.12 | 30.66 / 46.55 |
| png | 12 | 9.44 / 70.08 | 10.09 / 49.20 | 10.38 / 66.01 | 10.39 / 68.79 |
| gif | 12 | 19.30 / 201.74 | 19.65 / 210.41 | 2.28 / 10.05 | 2.05 / 11.27 |
| apng | 12 | 13.53 / 71.90 | 16.16 / 58.33 | 0.50 / 2.91 | 0.54 / 3.24 |
| webp | 12 | 12.37 / 341.51 | 10.83 / 378.01 | 4.37 / 361.22 | 4.13 / 367.68 |
| avif | 12 | 629.67 / 3737.59 | 662.65 / 3438.43 | 469.04 / 3136.90 | 541.67 / 3262.82 |
| jxl | 12 | 541.98 / 747.54 | 546.43 / 781.47 | 516.64 / 692.95 | 512.15 / 671.04 |
| heic | 12 | 857.59 / 1292.65 | 860.44 / 1211.32 | 54.59 / 1047.84 | 43.84 / 990.25 |
| bmp | 12 | 0.06 / 0.35 | 0.06 / 0.35 | 0.05 / 1.07 | 0.06 / 1.10 |

Normal scheduling on this host gave 4.87 ms for the D3/D700 pair, 26.34 ms for the Leica M8, 156.82 ms for the Canon 5DS and 2,603 ms for the 48 MP HEIC pair. Only the Nikon pair met its provisional thumbnail target on that run. The M8, 5DS and 48 MP HEIC goals are 15, 20 and 300 ms respectively. Some timings are slower, especially on individual files. Several groups contain only one or two files. Treat these results as measurements on this host.

## Regression and distribution

- All 2,736 compatibility results matched the reviewed expectations, including the updated Galaxy S23+ thumbnail path. There were 2,710 displayed files and 2,710 thumbnails. The results include 20 partial images, two APNG posters and two HEIF base layers. Expected failures still count as failures.
- The separate professional set had 1,038 displays and 1,039 thumbnails on 1,071 files. All 100 Sigma X3F and both Sony SRF tests passed. In the 668-file document set there were three new PDF displays, two changed renderings and no lost displays. Layered, scientific, legacy, texture and HDR surveys retained baseline coverage.
- The 300 animated WebP files matched 17,403 reference frames. The YTLR set matched 337 animated frames. On 135 GIFs all 6,125 frame delays matched and 6,106 frames matched visible reference pixels. The result counts are unchanged. Of 100 APNG cases, 97 returned animation covering 905 frames, two returned posters and one failed. The largest measured APNG channel difference was one. The 1,689 vector animation checks matched the prior outcomes.
- JPEG covered 400 header gap variants and 144 coding groups. TIFF matched 3,412 dispatch cases and rejected 237 malformed inputs. Twenty JPEG 2000 and 900 synthetic scientific comparisons matched. All 2,048 orientation comparisons were unchanged. ASan and UBSan exercised selected codec and document paths on 359 inputs locally. Local CTest passed 158 tests. CI also checked Linux, the clean Windows build, Windows integration and machine-wide upgrade from 0.3.8. Surveys can overlap.
- The independently audited archive contains 434 source files. The main branch and release tag identify the same source tree. The published assets and SHA-256 hashes are recorded in the test record above.
