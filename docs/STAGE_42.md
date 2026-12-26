# Classic Photo Viewer UI 1.3.7 • Stage 42

[Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage42-1.3.7) · [Roadmap](ROADMAP_AFTER_1.3.0.md#42--less-common-formats) · [Installation and build instructions](RELEASE_1.3.7_README.md)

Windows AMD64, Windows ARM64 and Apple silicon share the project's C++23 decoders. The viewer, thumbnail providers, file dialogs and registration lists now recognise 239 extensions. Nine are new to the registry. The two HEIF sequence suffixes route to the existing container and track decoder. No third-party image library, platform codec or network component is required for decoding.

## Changes affecting speed

* Apple silicon uses the system worker pool for small independent HEIF batches as well as larger batches and animation frames. Completion is synchronous. Only work scheduling uses the OS. The C++ decoder still reconstructs the planes and displays the same samples. ARM64 builds cache CPU capacity.
* ARM64 thumbnail filtering accumulates adjacent groups of source pixels independently. PNG Sub uses four vector prefix sums before adding carries on RGBA scanlines. For short DEFLATE copies, a full vector load and store are allowed only with sufficient history and space in the current row. Only the declared length advances the stream.
* GIF reads 48 bits per refill where eight source bytes remain. The extra high bits are discarded. Lossless WebP reuses already decoded prefix symbols when reading runs and cache references. Both retain bounded scalar handling near the end of the input.
* CPV-2 inputs, settings, weights and scoring are unchanged. The timing data below separates benchmark points from elapsed time for individual operations.

## Rare formats and drawing tests

[664 distinct inputs with provenance and results](stage42-formats.jsonl) · [C++ replay tool](../tools/stage42_replay.cpp) · [Small deterministic tests](../tests/stage42_tests.cpp)

The Linux AMD64 replay exercised full image decoding and five independent seekable thumbnail requests at 96, 128, 256, 512 and 1024 px. Of 664 files, 576 produced an image and all five thumbnails. All 88 rejections failed both paths. A visible drawing can omit unsupported entities. A first frame does not establish playback compatibility. Files from earlier public sets may recur in the general regression totals.

| Format | Files | Image and five thumbnails | Scope and observed limits |
| --- | ---: | ---: | --- |
| Kodak DC25 K25 | 6 | 6 | The sensor strip and SubIFD produced four 493 × 373 and two 320 × 240 images. Small requests may reuse the 80 × 60 RGB preview. The colour transform was estimated from these six captures and their previews. There is no independent calibration set. |
| QOIR | 13 | 13 | Four tile modes, history, LZ4 blocks, channel deltas, opacity rules and reduced bit depth. All six lossless files with paired PNGs matched full dimensions and 64-bit pixel checksums. Embedded profile rendering remains limited. |
| Seattle FilmWorks | 9 | 9 | 93A JPEG and 94A marker remapping with default Huffman tables. First picture only. There was no complete 98A example. |
| Structured Fax File | 10 | 10 | Monochrome CAPI fax pages, including repeated white lines and zero-length runs. All ten public files had a single page. A separate two-page fixture combining the first two records returned each original page checksum. Other coding modes remain unverified. |
| HP-GL and PLT | 143 | 139 | Pen moves, relative coordinates, scaling, rectangles, curves, circles and arcs. Two label-only plots, one without geometry and one with invalid arc values failed. Text, fills and device commands remain limited. PLT here means HP-GL. |
| ASCII DXF | 249 | 202 | Basic planar geometry with layers, blocks, polylines, curves and splines. Empty sections, Civil 3D entities, text and hatch drawings account for many failures. Binary DXF, dimensions, 3D projection, full styles and layouts are outside this renderer. |
| HEIF tracks | 21 | 21 | Six complete first plays, 53 frames. Fifteen poster cases detailed below. |
| BPG | 5 | 5 | Still image check. General animation compatibility is unverified. |
| FLIF | 3 | 1 | One still decoded. Two animated interlaced streams failed. |
| EMF | 100 | 78 | Existing drawing subset. 22 rejections. |
| WMF | 100 | 90 | Existing drawing subset. 10 rejections. |
| Casio CAM | 5 | 2 | Existing CAM reader. These samples do not establish BAY support. |

The six new decoder families account for 379 readable files out of 430. HP-GL and DXF rasterise directly at the requested thumbnail scale. The viewer renders a white canvas with an antialiased stroke layer, up to 2048 pixels on the long edge. Neither renderer is suitable for verifying dimensions or print fidelity. The format detector requires a pen command boundary so that scientific PDS image headers still reach the correct reader.

### HEICS and HEIFS

The test set contains genuine HEIF tracks from the [Nokia conformance corpus](https://github.com/imazen/codec-corpus/tree/370c70db1afef36792b0234814801e5d9a0968b4/heic-conformance/valid/nokia-conformance). These files have the .heic suffix. No original camera files carrying the new .heics or .heifs suffixes were available. Registration tests cover both aliases. The viewer selects the decoder from the bytes.

C001, C026, C029, C032, C036 and C038 played through. Six other samples have unsupported track structures. Five encounter predictive sample adaptive offset coding, three use unsupported inter transform partitions and one combines different prediction sources. These are poster results. Playback used the [HEIF test](../tests/p56_heif_probe.cpp) with the same five thumbnail sizes as the replay. Each size also compared in-memory and stream results.

### Evidence and open items

* [Kodak DC25](https://sembiance.com/fileFormatSamples/image/kodakK25/), [FilmWorks](https://sembiance.com/fileFormatSamples/image/seattleFilmWorks/) and [fax files](https://sembiance.com/fileFormatSamples/image/structuredFax/) came from public format collections. The [QOIR format specification](https://github.com/nigeltao/qoir/blob/ce7b583beb123d897c4f20e436a2cb9d6d40e477/doc/qoir_file_format.md) and example files provided the wire format and six reference pairs. Of the new decoders, only HP-GL and DXF reached the target of 100 examples. The manifest excludes bare signatures, renamed duplicates and test-generated data.
* The checked [raw.pixls.us](https://raw.pixls.us/) catalogue contained 2,020 records. No verified full-resolution examples established Casio BAY, Phase One CAP, OBM, Pentax PTX or PXN support. The [EIP metadata sample](https://github.com/exiftool/exiftool/blob/e326221318b6a720bc2009e9594a32975968f3da/t/images/CaptureOne.eip) contains a 576-byte IIQ entry. It cannot validate a camera image. An EIP reader would need to locate the actual camera payload, validate its boundaries and decode it without a general archive interface. Rawzor RWZ still lacks a verified compression specification and matching sample. All seven remain unregistered.
* [JPEG AI](https://jpeg.org/jpegai/) uses a learned decoder specified in ISO/IEC 6048-1 and ITU-T T.840.1. A project-owned decoder would need the entropy reader, model parameter and licence verification, deterministic inference and reconstruction, then a bounded memory plan for intermediate tensors and conformance testing against known output pixels. A lower-resolution thumbnail path would need separate equivalence and resource checks. There is no JPEG AI decoder in this release.

### Reproduction

Build the development tree in Release mode. Link tools/stage42_replay.cpp against cpv_thumbnail_core and cpv_codec in that order. Feed the bytes of one manifest entry to standard input after verifying size and SHA-256. Output lists geometry, a 64-bit base-131 checksum of BGRA bytes and elapsed microseconds for the display followed by the five thumbnail sizes. A dash marks a failed operation. Code 1 indicates at least one rejection. A second pass produced identical geometry and checksums for the 643 non-track samples. The stream test excludes file download and includes hashing. The controlled platform timings below are the basis for speed comparisons.

## Performance summary

CPV-2 Standard with automatic scheduling and SIMD, in points. Higher is better. Each pair compares 1.3.6 with 1.3.7 on the same host. The table uses the arithmetic mean of every completed automatic run per version in this qualification. The Apple silicon row uses both orders on macOS 26. A second host running macOS 15 is reported separately. The tables below show the two orders separately. Hosted CPUs are shared. Treat small changes and differences between test orders with caution.

| Platform | Runs per version | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2 | 17,225.0 → 18,031.4 (+4.68%) | 23,103.0 → 23,161.0 (+0.25%) | 84,289.3 → 84,421.9 (+0.16%) | 20,789.7 → 21,574.2 (+3.77%) |
| Windows ARM64 | 2 | 16,364.6 → 16,353.2 (-0.07%) | 19,854.8 → 19,972.7 (+0.59%) | 83,951.4 → 83,939.1 (-0.01%) | 19,647.8 → 19,648.1 (+0.00%) |
| macOS Apple silicon (arm64) | 4 | 23,380.6 → 23,525.7 (+0.62%) | 25,011.5 → 29,332.4 (+17.28%) | 81,343.7 → 101,506.0 (+24.79%) | 26,621.3 → 27,806.7 (+4.45%) |

### How to read the measurements

* The macOS 26 and 15 hosts both reported an Apple M1 virtual CPU. The upper table uses the macOS 26 build that was packaged. The final section gives the second build's results. Each host ran 1.3.6 and 1.3.7 four times per version, twice in each run order. The two environments have different absolute speeds. Only within-host changes are compared.
* Both hosts improved in all three animation timings. For animated WebP, the mean of per-run medians fell from 22.52 to 14.09 ms on macOS 26 and from 17.79 to 15.56 ms on macOS 15. GIF and APNG playback also improved. This measures decode work. The viewer continues to respect frame delays.
* Thumbnail scores improved on both hosts. On macOS 26, GIF, animated WebP and APNG thumbnail times fell by 30.3%, 28.9% and 27.8%. A few cases went the other way, including AVIF at +2.7% and JPEG at +2.3%. On macOS 15, GIF and APNG thumbnails took less time while HEIC (+10.1%), AVIF (+10.3%), PNG (+6.8%), JPEG XL (+2.3%) and WebP (+1.2%) took longer. The aggregate score is not a prediction of the time to open a folder of HEIC files.
* The file-based Quick Look test covered ten images at five sizes. Combining both run orders, the sum of the case medians fell 0.75% on macOS 26 and 3.17% on macOS 15. On macOS 26 the two orders differed (+2.6% and −3.6%). For the 12 MP PNG at 256 px, repeat medians rose 2.4% on macOS 26 and 1.7% on macOS 15. Its macOS 26 p95 increased from 68.76 ms to 96.64 ms.
* Full-size JPEG showed a slowdown in CPV-2 on macOS 26, including 12.4% for the 12 MP baseline case. Other tests, including BMP, varied despite little or no code change in the format itself. Contention and ordering affect these hosted measurements. The file tests include I/O and use separate inputs.
* On Windows AMD64 Overall rose 3.77%. On Windows ARM64 the overall score was practically unchanged. The ARM64 photo and animation scores moved by −0.07% and −0.01%, respectively. Small differences are within the observed variation.

The [supplementary public-file job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51989193149) did not acquire a hosted Apple silicon runner. The separate public first-open comparisons on 18 photos, 100 PNG thumbnails and 100 WebP opens have no macOS results for this release. The completed Quick Look checks used generated files, and the public-file pixel replays ran on Linux AMD64.

### Selected CPV-2 timings on Apple silicon

The table uses the mean of the reported per-run medians and p95 values for each CPV-2 case on Apple M1 (Virtual). Each version has 4 runs. A negative time change means less time. The two run orders and all other cases appear below.

| Input | 1.3.6 ms | 1.3.7 ms | Time change | p95 ms, 1.3.6 → 1.3.7 |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 45.93 | 51.61 | +12.4% | 53.60 → 67.69 |
| JPEG 24 MP progressive | 119.78 | 140.64 | +17.4% | 132.31 → 181.87 |
| JPEG 48 MP baseline | 90.84 | 103.46 | +13.9% | 110.75 → 115.82 |
| PNG 4 MP RGB | 6.77 | 5.80 | -14.3% | 15.76 → 7.68 |
| PNG 12 MP RGBA | 67.71 | 64.56 | -4.6% | 78.09 → 99.73 |
| WebP 4 MP lossless | 2.07 | 1.67 | -19.6% | 5.30 → 2.85 |
| WebP 12 MP lossy | 90.78 | 92.31 | +1.7% | 102.46 → 108.09 |
| JPEG 256 px | 18.69 | 19.12 | +2.3% | 20.88 → 22.10 |
| PNG 256 px | 63.33 | 60.42 | -4.6% | 73.25 → 70.08 |
| WebP 256 px | 100.51 | 98.42 | -2.1% | 109.93 → 107.77 |
| HEIC 256 px | 148.10 | 137.20 | -7.4% | 165.50 → 151.99 |
| AVIF 256 px | 157.61 | 161.83 | +2.7% | 173.48 → 178.00 |
| JPEG XL 256 px | 132.50 | 126.09 | -4.8% | 155.78 → 141.10 |
| GIF 256 px | 1.26 | 0.88 | -30.3% | 1.50 → 1.03 |
| Animated WebP 256 px | 5.02 | 3.57 | -28.9% | 7.63 → 4.67 |
| APNG 256 px | 7.93 | 5.73 | -27.8% | 10.06 → 7.08 |
| BMP 256 px | 6.93 | 4.59 | -33.7% | 9.32 → 5.28 |
| GIF 800 x 600 | 3.53 | 3.05 | -13.7% | 5.02 → 3.62 |
| Animated WebP 1080p | 22.52 | 14.09 | -37.4% | 28.04 → 18.33 |
| APNG 1080p | 31.23 | 29.06 | -7.0% | 38.96 → 32.70 |

### PNG from a file on Apple silicon

The 12 MP RGBA file went through the thumbnail function used by Quick Look. The table combines both run orders. Each cell shows milliseconds for 1.3.6 → 1.3.7 and the relative time change. The first request at each size runs in a process that has already opened the photo. The two right columns average the per-run medians and p95 values from nine additional requests at 256 px and five at each other size. All fifty thumbnail outputs from the ten-file test set matched byte for byte across versions in both orders.

| Edge | First request | Repeat median | Repeat p95 |
| --- | ---: | ---: | ---: |
| 96 px | 63.76 → 69.50 (+9.0%) | 58.96 → 63.53 (+7.7%) | 64.04 → 68.80 (+7.4%) |
| 128 px | 62.56 → 60.90 (-2.7%) | 66.04 → 61.32 (-7.1%) | 73.82 → 68.27 (-7.5%) |
| 256 px | 60.05 → 62.32 (+3.8%) | 61.65 → 63.16 (+2.4%) | 68.76 → 96.64 (+40.5%) |
| 512 px | 63.64 → 69.22 (+8.8%) | 61.28 → 64.19 (+4.8%) | 65.67 → 74.09 (+12.8%) |
| 1024 px | 77.69 → 84.58 (+8.9%) | 78.58 → 82.73 (+5.3%) | 83.98 → 88.78 (+5.7%) |

## Opening files on Apple silicon

The 15 files contain the generated CPV-2 photo streams written to disk under extensionless names. The two orders each contribute two runs per version. Each run starts a separate process per input. The first open includes the file read and production Media constructor with an empty viewer cache. The filesystem cache stays enabled. Repeated opens can use the viewer cache. A repeat is the median of the next five opens. The test excludes executable launch, display conversion to Core Graphics and drawing. Full image dimensions and CRC32 agree on every open. Quick Look checks all output bytes independently.

Each input below shows the mean of four first opens and the mean of four repeat medians in milliseconds. The total is a sum across the 15 inputs. The total percentage compares the sums. Negative percentages mean less time.

| Input | First 1.3.6 | First 1.3.7 | Change | Repeat 1.3.6 | Repeat 1.3.7 | Change |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 76.934 | 85.998 | +11.782% | 0.415 | 0.484 | +16.795% |
| JPEG 24 MP progressive | 190.054 | 199.230 | +4.828% | 141.159 | 148.365 | +5.105% |
| JPEG 48 MP baseline | 146.968 | 153.196 | +4.238% | 105.064 | 109.610 | +4.327% |
| PNG 4 MP RGB | 20.208 | 19.692 | -2.553% | 0.121 | 0.124 | +2.371% |
| PNG 12 MP RGBA | 68.025 | 73.521 | +8.079% | 0.634 | 0.761 | +20.043% |
| WebP 4 MP lossless | 9.395 | 15.154 | +61.302% | 0.243 | 0.179 | -26.323% |
| WebP 12 MP lossy | 97.873 | 111.981 | +14.414% | 0.197 | 0.236 | +19.767% |
| HEIC 12 MP 8-bit | 193.717 | 178.880 | -7.659% | 0.091 | 0.090 | -1.113% |
| HEIC 48 MP 10-bit | 728.023 | 640.897 | -11.968% | 636.014 | 601.507 | -5.426% |
| AVIF 4 MP 8-bit | 175.351 | 198.380 | +13.133% | 0.110 | 0.120 | +8.908% |
| AVIF 12 MP 10-bit | 521.486 | 505.913 | -2.986% | 0.194 | 0.198 | +2.058% |
| JPEG XL 12 MP lossy | 164.287 | 150.290 | -8.520% | 0.139 | 0.153 | +10.524% |
| JPEG XL 24 MP lossless | 633.505 | 576.195 | -9.046% | 558.690 | 522.005 | -6.566% |
| BMP 12 MP | 26.114 | 27.562 | +5.545% | 13.968 | 14.125 | +1.120% |
| BMP 48 MP | 101.019 | 91.038 | -9.880% | 51.163 | 49.576 | -3.102% |
| **Total** | 3152.957 | 3027.926 | -3.966% | 1508.202 | 1447.533 | -4.023% |

The following table keeps the four runs separate. Runs 1 and 2 put the new version first in the four-process comparison for each file. Runs 3 and 4 put the old version first. Each cell is a sum over the 15 inputs in milliseconds. The median gives the middle of the four run totals. Relative variation is the population standard deviation divided by the mean.

| Operation | Version | Run 1 | Run 2 | Run 3 | Run 4 | Median | Relative variation |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| First | 1.3.6 | 3513.06 | 3123.10 | 3122.88 | 2852.79 | 3122.99 | 7.46% |
| First | 1.3.7 | 3443.89 | 3064.88 | 2904.44 | 2698.50 | 2984.66 | 9.02% |
| Repeat | 1.3.6 | 1579.46 | 1646.36 | 1392.04 | 1414.94 | 1497.20 | 7.14% |
| Repeat | 1.3.7 | 1544.70 | 1581.46 | 1324.70 | 1339.27 | 1441.98 | 8.04% |

## Release qualification

[Qualified revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/82f63e2807a2870f6ad03b556ec64059c4417d8adbcc13867a7836d585c94c39) · [Windows and portable regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51986485587) · [Apple silicon tests and package](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51987233444) · [Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51986485595)

The installer targets are Windows x64, Windows ARM64 and Apple silicon. The macOS 26 run uses the macOS 15 deployment target. Only workflow configuration changed between the linked source revision and the macOS run. Linux runs the portable regression suite on both CPU architectures. The last two columns show one synthetic 16,000 × 12,500 grayscale JPEG and a 1,027 × 513 corner region, timed separately in milliseconds. They measure a generated fixture in a test process, without disk I/O or window presentation.

| Platform | CTest passed | Failed | Skipped | Overview ms | Region ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 193 | 0 | 0 | 610.57 | 1.92 |
| Windows ARM64 | 193 | 0 | 0 | 1322.01 | 2.30 |
| macOS Apple silicon (arm64) | 189 | 0 | 0 | 767.96 | 4.22 |
| Linux AMD64 | 187 | 0 | 0 | 836.99 | 2.25 |
| Linux ARM64 | 187 | 0 | 0 | 747.84 | 1.28 |

The Windows checks exercise install and cleanup, update selection, viewer and diagnostic windows, report export, Explorer components and the benchmark UI. The Apple run checks the AppKit bundle, Quick Look extension, native architecture and package contents. The three platform source builds exclude development fixtures. The release gate checks the tag's production files, the architecture and embedded Windows payloads, and the six uploaded digests. The macOS app carries an ad hoc signature. The package is unsigned and has no Apple notarisation. The Windows installers are unsigned. Hosted checks cannot cover every physical monitor, local policy or shell cache.

### Compatibility replay

The [compatibility corpus](../tests/compatibility_corpus.jsonl) covered 2,736 entries (2,736 distinct SHA-256 digests, 35.71 GB). All expected classifications matched. Both display and thumbnail succeeded for 2,718 entries. These include 25 partial images, 5 base results and 2 posters. The animation pass checked 12,123 frame records. These are compatibility outcomes. Pixel equivalence was tested separately.

The 18 remaining rejections are unchanged from 1.3.6. Five HEICs hit a container range, box size, item information, location or HEVC coefficient check. Nine JPEG XL files hit directory, prefix, split, brand, reference or size limits. Three GIFs and one APNG were rejected by their stream parsers. Some are negative fixtures. This is not an estimate of the share of valid photos that fail in everyday use.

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

* The Linux AMD64 comparison used both native builds on the same 200 JPEG, 100 PNG and 100 WebP files from the compatibility corpus. The output dimensions and 64-bit pixel fingerprints matched on all 400 full images and their 256-pixel thumbnails. Two damaged files (lines 1223 and 1480) used the production partial-image path in both versions. The same checks also matched for all 36 public HEIC, AVIF and JPEG XL inputs listed in the [stage 26 comparison](STAGE_26.md). The inputs were verified against their SHA-256 digests.
* The 1,002-file Internet set matched the expected first-image and thumbnail results at all five sizes. There were 979 readable files, including partial and poster results, and 23 expected rejections.
* The 273-file set matched 257 readable cases and 16 known rejections.
* WebP animation set — 300 successful cases with 17,403 frames.
* YouTube certification WebP set — 13 successful cases with 337 frames.

A separate 1.3.6 versus 1.3.7 playback comparison matched all 300 animated WebP streams. SHA-256 covered image data, dimensions, frame timing and playback state, including three passes for a total of 52,209 displayed frames.

The native media test verified the 28 pinned display, animation and thumbnail results. The 2,736-entry replay used the same release codec as the format tests.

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

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.3.6 ports tree at [02b85e1](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/02b85e1637706a8a864080ccec28bad1a05c9c63e2c31ea252c4f4c2ce02ee8d). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.3.6, 1.3.7, 1.3.7, 1.3.6. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.3.7 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 17224.98 → 18031.40 (+4.7%) | 23102.95 → 23161.00 (+0.3%) | 84289.35 → 84421.91 (+0.2%) | 20789.74 → 21574.18 (+3.8%) |
| Windows ARM64 | 16364.64 → 16353.21 (-0.1%) | 19854.77 → 19972.67 (+0.6%) | 83951.39 → 83939.09 (0.0%) | 19647.80 → 19648.13 (+0.0%) |
| macOS Apple silicon (arm64) | 23114.82 → 22468.60 (-2.8%) | 23377.41 → 27608.91 (+18.1%) | 75642.97 → 102055.24 (+34.9%) | 25983.43 → 26646.01 (+2.6%) |

## Variation between runs

CPV-2 scores are points. Each cell below is the population standard deviation divided by the mean of the two runs for that version. Two runs provide a check on variability, without establishing statistical significance. Signed changes in the throughput table include slower cases.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2.15% → 0.11% | 0.14% → 0.79% | 0.57% → 2.12% | 1.65% → 0.20% |
| Windows ARM64 | 0.14% → 0.11% | 0.41% → 0.52% | 0.01% → 0.76% | 0.07% → 0.22% |
| macOS Apple silicon (arm64) | 9.71% → 1.14% | 9.75% → 8.65% | 7.40% → 14.73% | 6.07% → 1.44% |

## Targeted decoder timings

Times in milliseconds, 1.3.6 → 1.3.7. Lower times are better. The [targeted run](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/02b85e1637706a8a864080ccec28bad1a05c9c63e2c31ea252c4f4c2ce02ee8d/tests/stage33_focus.cpp) used unchanged CPV-2 inputs in memory. PNG and 8-bit HEIC use 12 MP sources. Each animation has 12 frames at 800 × 600 for GIF and 1,920 × 1,080 for WebP and APNG. Each entry is the average of two nine-sample medians in baseline, candidate, candidate, baseline order. Each process warmed the decoder first and compared the pixel fingerprint of every measured result with its warm-up. The four fingerprints also had to match between processes for each case on each platform. Image generation, verification and display are outside the timed intervals. The animation tests time decoding and compositing. They exclude playback delays.

| Platform | PNG 256 px | HEIC 256 px | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 44.42 → 44.83 (+0.9%) | 176.34 → 176.38 (+0.0%) | 2.78 → 2.65 (-4.7%) | 29.89 → 29.09 (-2.7%) | 28.18 → 27.46 (-2.5%) |
| Windows ARM64 | 56.78 → 57.37 (+1.0%) | 254.15 → 254.12 (-0.0%) | 3.24 → 3.30 (+2.0%) | 28.69 → 27.97 (-2.5%) | 25.35 → 25.70 (+1.4%) |
| macOS arm64 | 57.67 → 60.54 (+5.0%) | 143.93 → 149.59 (+3.9%) | 3.10 → 3.01 (-2.9%) | 17.10 → 15.98 (-6.6%) | 42.47 → 28.51 (-32.9%) |

## Large streaming thumbnails

Elapsed time in milliseconds for a single native 256-pixel thumbnail of generated 24-bit BMP data, 1.3.6 → 1.3.7. The reader generated constant scanlines in memory. These tests exercise the complete reduction, check every output byte and enforce a 512 KiB limit per read. They exclude physical disk latency. The single timing pair is indicative only.

| Platform | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 33.89 → 36.41 (+7.4%) | 43.43 → 43.48 (+0.1%) | 75.34 → 72.25 (-4.1%) | 146.81 → 142.66 (-2.8%) |
| Windows ARM64 | 63.29 → 65.92 (+4.2%) | 77.68 → 78.67 (+1.3%) | 113.10 → 112.68 (-0.4%) | 225.63 → 225.96 (+0.1%) |
| macOS arm64 | 38.27 → 44.43 (+16.1%) | 57.12 → 52.02 (-8.9%) | 88.24 → 91.75 (+4.0%) | 179.35 → 170.53 (-4.9%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.3.6 → 1.3.7 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 63.27 → 64.87 | 56.89 → 57.35 | 60.59 → 67.37 |
| Windows ARM64 | 60.98 → 54.43 | 51.81 → 54.08 | 55.08 → 57.78 |
| macOS arm64 | 1342.60 → 865.27 | 618.58 → 467.84 | 945.91 → 767.89 |

The native 1.3.7 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.84 | 7.89 | 7.90 | 699.293 |
| Windows ARM64 | 9.39 | 9.43 | 9.43 | 618.739 |
| macOS arm64 | 6.31 | 6.31 | 6.31 | 658.153 |

## Binary sizes

KiB, 1.3.6 → 1.3.7. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6842.0 → 6892.5 | 4682.5 → 4731.0 | 12997.5 → 13099.0 | 458.5 → 460.0 |
| Windows ARM64 | 6398.0 → 6445.0 | 4254.0 → 4300.5 | 12110.5 → 12206.5 | 458.0 → 459.0 |
| macOS arm64 | 5701.7 → 6040.2 | 5123.2 → 5425.7 | 5624.2 → 5775.5 | — |

## Animation and thumbnail rendering

Times in microseconds, 1.3.6 → 1.3.7. Lower is better. Both versions ran the same [timing code](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/02b85e1637706a8a864080ccec28bad1a05c9c63e2c31ea252c4f4c2ce02ee8d/tests/stage28_render.cpp) on the same host in old, new, new, old order. Each entry averages two process medians after a warm-up. Every displayed pixel contributed to the verification hash outside the timed intervals. Sequence fingerprints agreed across the four runs on each system. These tests exclude file I/O, entropy decoding, display uploads, scheduling and monitor refresh.

### Changing frames

Each process advanced 32 frames and recorded the last 31 execution times. APNG used three different 1280 × 720 full-size SOURCE frames with PREVIOUS disposal and loop resets. The Lottie solid layer changed position on a 512 × 512 canvas. SVG translated 16 quadratic paths on the same canvas size. Direct APNG presentation reuses the existing pixel buffers. Sub-microsecond results primarily reflect control flow and timer resolution. Where the measured time rounded to zero the percentage is omitted.

| Platform | APNG playback | Lottie motion | SVG motion |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.000 → 0.000 (timer limit) | 328.250 → 332.650 (+1.34%) | 694.750 → 694.600 (-0.02%) |
| Windows ARM64 | 0.050 → 0.100 (+100.000%) | 230.100 → 232.400 (+1.00%) | 770.350 → 774.550 (+0.55%) |
| macOS Apple silicon (arm64) | 0.416 → 0.479 (+15.01%) | 164.438 → 178.771 (+8.72%) | 652.480 → 758.062 (+16.18%) |

### Canvas, holds and thumbnails

The six historical cases use nine measured samples per process. The APNG canvas test copies into an independent canvas, even when the source is full-size. GIF uses an opaque palette frame. WebP overlays a mixed-alpha patch on a base frame. Lottie and SVG advance the clock through fixed positions. These hold times illustrate avoided work and do not predict continuous motion. The SVG thumbnail case parses and renders a fresh 128-pixel image.

| Platform | GIF | APNG canvas | WebP | Lottie hold | SVG hold | SVG thumbnail |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 197.100 → 204.500 (+3.75%) | 117.150 → 124.250 (+6.06%) | 317.350 → 320.200 (+0.90%) | 0.000 → 0.000 (timer limit) | 0.050 → 0.000 (timer limit) | 135.350 → 134.500 (-0.63%) |
| Windows ARM64 | 332.450 → 332.250 (-0.06%) | 113.500 → 111.150 (-2.07%) | 424.850 → 421.450 (-0.80%) | 0.150 → 0.050 (-66.67%) | 0.050 → 0.100 (+100.000%) | 222.150 → 221.700 (-0.20%) |
| macOS Apple silicon (arm64) | 351.666 → 324.229 (-7.80%) | 155.250 → 187.375 (+20.69%) | 388.416 → 453.166 (+16.67%) | 0.667 → 0.709 (+6.30%) | 0.104 → 0.208 (+99.04%) | 122.166 → 120.645 (-1.25%) |

### Opaque thumbnail reduction

The 12 MP cases reduce 4,000 × 3,000 rows to 256 × 192 using the shell area filter. The timing includes accumulator setup and filtering of padded BGR and BGRX rows. It excludes decoding and IO. Lower times in microseconds are better.

| Platform | BGR | BGRX |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 4505.050 → 4597.450 (+2.05%) | 5025.350 → 4961.950 (-1.26%) |
| Windows ARM64 | 4024.950 → 4009.700 (-0.38%) | 4025.250 → 4086.900 (+1.53%) |
| macOS Apple silicon (arm64) | 4313.396 → 3430.959 (-20.46%) | 4907.875 → 4490.083 (-8.51%) |

## Apple silicon GIF display preparation

The native 12-frame, 800 × 600 GIF in CPV-2 was decoded before timing. Each process measured sixteen loops after a warm-up and retained all twelve original images for the lifetime check. The timer includes advancement and creation of the Core Graphics image for each frame. It excludes entropy decoding, drawing to a window, delays and the pixel check. The final column gives the ratio of mean loop medians. All times are milliseconds for a complete loop.

| Order | 1.3.6 | 1.3.7 | Time change |
| --- | ---: | ---: | ---: |
| 1.3.6 first | 1.5410 | 1.7695 | +14.8% |
| 1.3.7 first | 1.5700 | 1.5003 | -4.4% |
| Both orders | 1.5555 | 1.6349 | +5.1% |

## Per-case results


### Windows x64 (AMD64)

[Actions run 51986485587](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51986485587) · AMD EPYC 9V45 96-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 20447.6, 21618.0, 21530.4, 21131.9.
Peak working set in MiB for the entire benchmark in that order was 584.4, 584.0, 583.9, 584.1. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.6 | Median 1.3.7 | Time change | p95 1.3.6 | p95 1.3.7 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 46.96 | 46.00 | -2.0% | 61.77 | 46.47 |
| JPEG 24 MP progressive | 151.22 | 151.51 | +0.2% | 158.67 | 157.49 |
| JPEG 48 MP baseline | 131.52 | 132.63 | +0.8% | 140.52 | 146.93 |
| PNG 4 MP RGB | 10.05 | 9.94 | -1.1% | 10.41 | 10.20 |
| PNG 12 MP RGBA | 53.42 | 53.71 | +0.5% | 54.36 | 53.85 |
| WebP 4 MP lossless | 5.99 | 5.41 | -9.7% | 6.08 | 5.58 |
| WebP 12 MP lossy | 139.31 | 142.52 | +2.3% | 161.82 | 151.58 |
| HEIC 12 MP 8-bit | 176.13 | 146.51 | -16.8% | 179.78 | 150.32 |
| HEIC 48 MP 10-bit | 786.73 | 646.34 | -17.8% | 795.83 | 671.69 |
| AVIF 4 MP 8-bit | 191.75 | 193.02 | +0.7% | 219.73 | 197.08 |
| AVIF 12 MP 10-bit | 643.15 | 648.68 | +0.9% | 683.45 | 683.91 |
| JPEG XL 12 MP lossy | 151.40 | 149.28 | -1.4% | 165.27 | 165.24 |
| JPEG XL 24 MP lossless | 508.68 | 481.67 | -5.3% | 521.02 | 494.52 |
| BMP 12 MP | 7.36 | 7.29 | -1.0% | 7.57 | 7.42 |
| BMP 48 MP | 31.09 | 27.01 | -13.1% | 37.75 | 28.22 |
| JPEG 256 px | 15.65 | 15.39 | -1.7% | 18.29 | 15.60 |
| PNG 256 px | 44.46 | 44.45 | -0.0% | 44.87 | 46.12 |
| WebP 256 px | 146.99 | 145.00 | -1.4% | 153.22 | 147.55 |
| HEIC 256 px | 159.98 | 152.72 | -4.5% | 162.31 | 158.58 |
| AVIF 256 px | 194.33 | 195.71 | +0.7% | 213.47 | 202.00 |
| JPEG XL 256 px | 152.86 | 156.14 | +2.1% | 161.50 | 172.13 |
| GIF 256 px | 1.12 | 1.27 | +13.3% | 1.17 | 1.34 |
| Animated WebP 256 px | 8.85 | 8.56 | -3.3% | 8.98 | 9.24 |
| APNG 256 px | 6.62 | 6.59 | -0.5% | 8.12 | 6.75 |
| BMP 256 px | 7.26 | 6.84 | -5.7% | 7.42 | 7.64 |
| GIF 800 x 600 | 2.48 | 2.54 | +2.6% | 2.81 | 2.60 |
| Animated WebP 1080p | 29.75 | 29.00 | -2.5% | 30.06 | 31.26 |
| APNG 1080p | 27.59 | 27.53 | -0.2% | 28.45 | 28.27 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 36.4085 ms
200 MP, 600004112 bytes, peak read 480000, 256px 43.4762 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 142.665 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 72.2517 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51986485587](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51986485587) · Cobalt 100 · 4 logical processors · 16373 MiB · NEON

Individual Overall scores in execution order were 19634.5, 19605.2, 19691.1, 19661.1.
Peak working set in MiB for the entire benchmark in that order was 591.2, 588.0, 589.8, 589.5. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.6 | Median 1.3.7 | Time change | p95 1.3.6 | p95 1.3.7 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 64.03 | 64.12 | +0.1% | 65.83 | 64.84 |
| JPEG 24 MP progressive | 157.23 | 157.70 | +0.3% | 164.87 | 158.27 |
| JPEG 48 MP baseline | 125.18 | 125.53 | +0.3% | 125.78 | 126.68 |
| PNG 4 MP RGB | 8.50 | 8.66 | +2.0% | 8.51 | 8.72 |
| PNG 12 MP RGBA | 59.17 | 58.98 | -0.3% | 59.88 | 59.23 |
| WebP 4 MP lossless | 5.90 | 5.69 | -3.6% | 5.93 | 5.74 |
| WebP 12 MP lossy | 124.23 | 123.83 | -0.3% | 125.10 | 124.08 |
| HEIC 12 MP 8-bit | 228.37 | 229.88 | +0.7% | 230.10 | 231.51 |
| HEIC 48 MP 10-bit | 859.44 | 863.32 | +0.5% | 864.21 | 866.62 |
| AVIF 4 MP 8-bit | 219.18 | 218.55 | -0.3% | 219.56 | 218.86 |
| AVIF 12 MP 10-bit | 711.04 | 706.57 | -0.6% | 711.47 | 708.60 |
| JPEG XL 12 MP lossy | 176.37 | 176.57 | +0.1% | 177.05 | 177.34 |
| JPEG XL 24 MP lossless | 452.22 | 451.31 | -0.2% | 454.80 | 455.18 |
| BMP 12 MP | 6.40 | 6.50 | +1.6% | 6.48 | 6.90 |
| BMP 48 MP | 25.91 | 26.04 | +0.5% | 26.72 | 26.72 |
| JPEG 256 px | 20.95 | 21.11 | +0.8% | 20.98 | 21.18 |
| PNG 256 px | 56.47 | 56.29 | -0.3% | 56.63 | 56.42 |
| WebP 256 px | 128.92 | 127.18 | -1.3% | 129.62 | 127.98 |
| HEIC 256 px | 251.79 | 253.59 | +0.7% | 252.07 | 254.20 |
| AVIF 256 px | 224.56 | 222.84 | -0.8% | 224.76 | 222.94 |
| JPEG XL 256 px | 179.69 | 180.12 | +0.2% | 180.35 | 180.77 |
| GIF 256 px | 0.98 | 0.95 | -3.5% | 1.04 | 1.00 |
| Animated WebP 256 px | 11.91 | 11.65 | -2.2% | 12.08 | 11.72 |
| APNG 256 px | 7.30 | 7.41 | +1.6% | 7.39 | 7.50 |
| BMP 256 px | 7.97 | 7.89 | -1.0% | 8.19 | 7.95 |
| GIF 800 x 600 | 2.85 | 2.92 | +2.4% | 2.90 | 2.99 |
| Animated WebP 1080p | 28.60 | 27.54 | -3.7% | 28.74 | 27.74 |
| APNG 1080p | 25.27 | 25.64 | +1.5% | 25.44 | 25.76 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 65.9168 ms
200 MP, 600004112 bytes, peak read 480000, 256px 78.6665 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 225.958 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 112.684 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51987233444](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51987233444) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 24406.7, 26263.1, 27028.9, 27560.1.
Peak working set in MiB for the entire benchmark in that order was 1093.1, 1097.1, 1099.0, 1097.5. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.6 | Median 1.3.7 | Time change | p95 1.3.6 | p95 1.3.7 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 46.40 | 58.88 | +26.9% | 57.10 | 88.00 |
| JPEG 24 MP progressive | 114.00 | 147.72 | +29.6% | 130.03 | 198.81 |
| JPEG 48 MP baseline | 91.89 | 116.63 | +26.9% | 127.16 | 128.21 |
| PNG 4 MP RGB | 6.27 | 5.86 | -6.5% | 6.68 | 9.44 |
| PNG 12 MP RGBA | 67.47 | 68.24 | +1.1% | 80.00 | 124.40 |
| WebP 4 MP lossless | 2.23 | 1.70 | -23.8% | 8.49 | 3.89 |
| WebP 12 MP lossy | 90.79 | 96.78 | +6.6% | 106.50 | 124.80 |
| HEIC 12 MP 8-bit | 148.63 | 139.55 | -6.1% | 186.73 | 153.31 |
| HEIC 48 MP 10-bit | 526.90 | 551.85 | +4.7% | 649.86 | 605.00 |
| AVIF 4 MP 8-bit | 157.41 | 138.50 | -12.0% | 180.95 | 183.60 |
| AVIF 12 MP 10-bit | 520.27 | 525.89 | +1.1% | 643.88 | 609.62 |
| JPEG XL 12 MP lossy | 136.62 | 114.64 | -16.1% | 154.32 | 127.86 |
| JPEG XL 24 MP lossless | 471.30 | 488.77 | +3.7% | 704.67 | 682.32 |
| BMP 12 MP | 4.59 | 3.54 | -22.9% | 7.29 | 4.15 |
| BMP 48 MP | 16.51 | 14.46 | -12.4% | 17.71 | 18.04 |
| JPEG 256 px | 19.63 | 19.39 | -1.2% | 23.73 | 20.65 |
| PNG 256 px | 69.08 | 60.05 | -13.1% | 83.98 | 75.50 |
| WebP 256 px | 111.51 | 100.45 | -9.9% | 124.38 | 116.37 |
| HEIC 256 px | 159.45 | 141.74 | -11.1% | 183.18 | 158.22 |
| AVIF 256 px | 176.46 | 188.19 | +6.6% | 206.97 | 204.94 |
| JPEG XL 256 px | 145.89 | 133.65 | -8.4% | 184.46 | 153.97 |
| GIF 256 px | 1.26 | 1.10 | -12.8% | 1.66 | 1.33 |
| Animated WebP 256 px | 5.28 | 3.76 | -28.9% | 9.46 | 5.82 |
| APNG 256 px | 8.70 | 5.91 | -32.0% | 12.50 | 6.75 |
| BMP 256 px | 7.20 | 4.59 | -36.2% | 10.55 | 5.48 |
| GIF 800 x 600 | 3.97 | 3.28 | -17.5% | 5.36 | 3.97 |
| Animated WebP 1080p | 25.05 | 14.95 | -40.3% | 33.42 | 18.32 |
| APNG 1080p | 32.30 | 25.24 | -21.9% | 35.71 | 30.61 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 44.4268 ms
200 MP, 600004112 bytes, peak read 480000, 256px 52.0178 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 170.529 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 91.7476 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The [same Apple silicon runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51987233444) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.3.7, 1.3.6, 1.3.6, 1.3.7 order were 28460.1, 26659.7, 27858.5, 29474.7. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 23646.45 → 24582.74 (+4.0%) | 26645.57 → 31055.91 (+16.6%) | 87044.50 → 100956.73 (+16.0%) | 27259.12 → 28967.41 (+6.3%) |

| Case | Median 1.3.6 | Median 1.3.7 | Time change | p95 1.3.6 | p95 1.3.7 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 45.47 | 44.35 | -2.5% | 50.11 | 47.37 |
| JPEG 24 MP progressive | 125.56 | 133.56 | +6.4% | 134.59 | 164.93 |
| JPEG 48 MP baseline | 89.78 | 90.30 | +0.6% | 94.33 | 103.42 |
| PNG 4 MP RGB | 7.27 | 5.75 | -21.0% | 24.84 | 5.93 |
| PNG 12 MP RGBA | 67.94 | 60.89 | -10.4% | 76.17 | 75.06 |
| WebP 4 MP lossless | 1.92 | 1.64 | -14.6% | 2.11 | 1.82 |
| WebP 12 MP lossy | 90.77 | 87.83 | -3.2% | 98.42 | 91.37 |
| HEIC 12 MP 8-bit | 132.33 | 131.56 | -0.6% | 133.90 | 146.85 |
| HEIC 48 MP 10-bit | 500.91 | 511.22 | +2.1% | 529.42 | 545.38 |
| AVIF 4 MP 8-bit | 139.02 | 145.72 | +4.8% | 153.56 | 157.43 |
| AVIF 12 MP 10-bit | 464.34 | 456.64 | -1.7% | 507.91 | 516.75 |
| JPEG XL 12 MP lossy | 108.03 | 106.93 | -1.0% | 111.60 | 117.76 |
| JPEG XL 24 MP lossless | 511.69 | 540.59 | +5.6% | 574.69 | 562.61 |
| BMP 12 MP | 4.09 | 4.00 | -2.3% | 4.50 | 4.81 |
| BMP 48 MP | 14.60 | 14.02 | -4.0% | 16.38 | 16.61 |
| JPEG 256 px | 17.74 | 18.85 | +6.3% | 18.02 | 23.55 |
| PNG 256 px | 57.58 | 60.79 | +5.6% | 62.52 | 64.66 |
| WebP 256 px | 89.51 | 96.39 | +7.7% | 95.49 | 99.18 |
| HEIC 256 px | 136.75 | 132.66 | -3.0% | 147.82 | 145.76 |
| AVIF 256 px | 138.76 | 135.46 | -2.4% | 139.98 | 151.06 |
| JPEG XL 256 px | 119.10 | 118.54 | -0.5% | 127.10 | 128.23 |
| GIF 256 px | 1.26 | 0.66 | -47.8% | 1.34 | 0.73 |
| Animated WebP 256 px | 4.76 | 3.38 | -29.0% | 5.81 | 3.53 |
| APNG 256 px | 7.16 | 5.54 | -22.6% | 7.62 | 7.41 |
| BMP 256 px | 6.65 | 4.59 | -31.0% | 8.09 | 5.08 |
| GIF 800 x 600 | 3.09 | 2.82 | -8.7% | 4.67 | 3.27 |
| Animated WebP 1080p | 19.98 | 13.23 | -33.8% | 22.67 | 18.35 |
| APNG 1080p | 30.17 | 32.89 | +9.0% | 42.21 | 34.78 |

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51987233444) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.6, 1.3.7, 1.3.7, 1.3.6 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.6 sum (ms) | 1.3.7 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1403.49 | 1331.99 | -5.1% | +2.5% |
| 96 px | 10 | 573.32 | 627.74 | +9.5% | +2.4% |
| 128 px | 10 | 587.27 | 624.28 | +6.3% | +0.1% |
| 256 px | 10 | 577.06 | 578.54 | +0.3% | -3.9% |
| 512 px | 10 | 620.21 | 613.96 | -1.0% | -2.2% |
| 1024 px | 10 | 671.00 | 661.73 | -1.4% | -6.0% |
| All thumbnails | 50 | 3028.86 | 3106.25 | +2.6% | -2.0% |

Maximum individual process peak RSS in execution order (MiB) was 383.0, 381.8, 381.7, 383.0. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.6 → 1.3.7 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.41 → 0.49 | 18.13 → 22.18 | 19.02 → 23.25 | 18.44 → 20.66 | 29.90 → 35.83 | 51.21 → 54.50 |
| JPEG 24 MP progressive | 117.20 → 132.91 | — | — | — | — | — |
| JPEG 48 MP baseline | 90.87 → 95.78 | — | — | — | — | — |
| PNG 4 MP RGB | 0.11 → 0.11 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.53 → 0.56 | 52.62 → 56.53 | 54.06 → 55.75 | 56.49 → 54.28 | 55.97 → 60.26 | 72.59 → 78.95 |
| WebP 4 MP lossless | 0.17 → 0.16 | — | — | — | — | — |
| WebP 12 MP lossy | 0.19 → 0.20 | 89.94 → 82.68 | 88.55 → 94.38 | 90.60 → 84.29 | 85.56 → 86.74 | 97.20 → 88.95 |
| HEIC 12 MP 8-bit | 0.11 → 0.11 | 135.46 → 141.52 | 131.75 → 137.25 | 127.50 → 133.33 | 141.14 → 135.02 | 139.77 → 140.42 |
| HEIC 48 MP 10-bit | 527.77 → 513.07 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.14 → 0.16 | 139.66 → 184.46 | 155.88 → 157.10 | 145.75 → 140.19 | 154.32 → 152.03 | 147.96 → 150.39 |
| AVIF 12 MP 10-bit | 0.21 → 0.19 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.14 → 0.16 | 117.09 → 121.07 | 117.08 → 138.08 | 116.70 → 126.17 | 126.94 → 120.08 | 122.79 → 113.92 |
| JPEG XL 24 MP lossless | 599.03 → 523.06 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.94 → 0.80 | 0.65 → 0.56 | 1.23 → 0.98 | 1.68 → 1.54 | 0.43 → 0.34 |
| Animated WebP 1080p | — | 5.36 → 5.89 | 5.27 → 5.37 | 5.51 → 5.28 | 6.98 → 6.28 | 9.01 → 8.56 |
| APNG 1080p | — | 6.56 → 5.52 | 6.51 → 5.41 | 6.26 → 5.83 | 8.48 → 7.46 | 11.25 → 8.83 |
| BMP 12 MP | 13.73 → 13.99 | 7.56 → 7.10 | 8.50 → 7.14 | 8.58 → 7.53 | 9.25 → 8.72 | 18.79 → 16.87 |
| BMP 48 MP | 52.88 → 51.05 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51987233444) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.7, 1.3.6, 1.3.6, 1.3.7 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.6 sum (ms) | 1.3.7 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1612.91 | 1563.08 | -3.1% | +2.5% |
| 96 px | 10 | 665.36 | 671.39 | +0.9% | -0.0% |
| 128 px | 10 | 701.15 | 656.85 | -6.3% | -5.7% |
| 256 px | 10 | 684.85 | 697.04 | +1.8% | -1.4% |
| 512 px | 10 | 698.72 | 633.97 | -9.3% | -3.3% |
| 1024 px | 10 | 786.29 | 750.43 | -4.6% | -4.4% |
| All thumbnails | 50 | 3536.37 | 3409.69 | -3.6% | -3.0% |

Maximum individual process peak RSS in execution order (MiB) was 381.9, 383.1, 383.1, 381.8. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.6 → 1.3.7 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.42 → 0.48 | 27.47 → 26.56 | 25.11 → 24.71 | 25.32 → 24.13 | 39.04 → 36.96 | 74.32 → 66.35 |
| JPEG 24 MP progressive | 165.12 → 163.82 | — | — | — | — | — |
| JPEG 48 MP baseline | 119.25 → 123.44 | — | — | — | — | — |
| PNG 4 MP RGB | 0.13 → 0.14 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.73 → 0.96 | 65.31 → 70.53 | 78.01 → 66.89 | 66.82 → 72.04 | 66.58 → 68.13 | 84.57 → 86.51 |
| WebP 4 MP lossless | 0.32 → 0.20 | — | — | — | — | — |
| WebP 12 MP lossy | 0.20 → 0.27 | 93.17 → 91.84 | 90.26 → 89.01 | 98.03 → 91.93 | 88.49 → 92.60 | 115.84 → 112.22 |
| HEIC 12 MP 8-bit | 0.07 → 0.07 | 163.74 → 162.44 | 172.02 → 166.42 | 160.33 → 176.98 | 169.02 → 142.33 | 174.37 → 164.62 |
| HEIC 48 MP 10-bit | 744.26 → 689.95 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.08 → 0.08 | 163.60 → 187.51 | 198.70 → 172.76 | 189.44 → 198.02 | 195.28 → 156.06 | 177.63 → 161.05 |
| AVIF 12 MP 10-bit | 0.18 → 0.20 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.14 → 0.14 | 131.44 → 113.32 | 117.55 → 118.38 | 124.29 → 113.95 | 115.48 → 113.34 | 120.33 → 120.55 |
| JPEG XL 24 MP lossless | 518.35 → 520.95 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.52 → 0.68 | 0.59 → 0.54 | 0.97 → 0.96 | 1.38 → 1.60 | 0.36 → 0.33 |
| Animated WebP 1080p | — | 6.73 → 5.08 | 5.57 → 5.20 | 6.02 → 5.21 | 7.08 → 6.34 | 9.85 → 8.34 |
| APNG 1080p | — | 6.27 → 5.81 | 6.28 → 5.92 | 6.50 → 5.75 | 7.98 → 7.62 | 10.42 → 10.22 |
| BMP 12 MP | 14.21 → 14.26 | 7.12 → 7.61 | 7.07 → 7.02 | 7.12 → 8.08 | 8.38 → 8.99 | 18.61 → 20.24 |
| BMP 48 MP | 49.44 → 48.11 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.

## Second Apple silicon host • macOS 15

The [macOS 15 build](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51986485587) passed 189 tests in addition to the main matrix. The shipping package uses the macOS 26 build targeting macOS 15. These runs on a separate VM are kept separate from that build’s results. The same CPU name can describe hosts with different system load, memory pressure and compiler versions.

| Platform | Runs per version | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS Apple silicon (arm64) | 4 | 21,361.7 → 22,755.0 (+6.52%) | 27,643.8 → 28,109.9 (+1.69%) | 89,882.0 → 103,311.7 (+14.94%) | 25,282.1 → 26,968.7 (+6.67%) |

### Selected CPV-2 timings on Apple silicon

The table uses the mean of the reported per-run medians and p95 values for each CPV-2 case on Apple M1 (Virtual). Each version has 4 runs. A negative time change means less time. The two run orders and all other cases appear below.

| Input | 1.3.6 ms | 1.3.7 ms | Time change | p95 ms, 1.3.6 → 1.3.7 |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 52.64 | 42.72 | -18.8% | 61.40 → 51.73 |
| JPEG 24 MP progressive | 142.47 | 125.56 | -11.9% | 186.44 → 145.80 |
| JPEG 48 MP baseline | 110.64 | 104.45 | -5.6% | 133.47 → 120.93 |
| PNG 4 MP RGB | 7.38 | 7.85 | +6.4% | 7.88 → 9.03 |
| PNG 12 MP RGBA | 71.45 | 63.19 | -11.6% | 74.91 → 69.44 |
| WebP 4 MP lossless | 2.57 | 2.36 | -8.2% | 3.53 → 2.43 |
| WebP 12 MP lossy | 94.51 | 86.09 | -8.9% | 104.38 → 91.99 |
| JPEG 256 px | 17.94 | 17.36 | -3.2% | 18.80 → 18.62 |
| PNG 256 px | 52.45 | 56.03 | +6.8% | 54.68 → 59.55 |
| WebP 256 px | 93.21 | 94.33 | +1.2% | 98.64 → 100.13 |
| HEIC 256 px | 136.82 | 150.62 | +10.1% | 152.13 → 179.36 |
| AVIF 256 px | 139.11 | 153.38 | +10.3% | 149.10 → 162.27 |
| JPEG XL 256 px | 127.88 | 130.77 | +2.3% | 144.29 → 153.16 |
| GIF 256 px | 1.13 | 0.94 | -16.7% | 1.54 → 1.46 |
| Animated WebP 256 px | 5.43 | 5.46 | +0.6% | 5.78 → 6.21 |
| APNG 256 px | 8.64 | 7.04 | -18.5% | 15.45 → 8.76 |
| BMP 256 px | 4.89 | 4.73 | -3.3% | 5.30 → 5.57 |
| GIF 800 x 600 | 3.00 | 2.91 | -2.9% | 3.98 → 3.29 |
| Animated WebP 1080p | 17.79 | 15.56 | -12.5% | 19.72 → 17.64 |
| APNG 1080p | 33.11 | 28.30 | -14.5% | 37.78 → 32.20 |

### PNG from a file on Apple silicon

The 12 MP RGBA file went through the thumbnail function used by Quick Look. The table combines both run orders. Each cell shows milliseconds for 1.3.6 → 1.3.7 and the relative time change. The first request at each size runs in a process that has already opened the photo. The two right columns average the per-run medians and p95 values from nine additional requests at 256 px and five at each other size. All fifty thumbnail outputs from the ten-file test set matched byte for byte across versions in both orders.

| Edge | First request | Repeat median | Repeat p95 |
| --- | ---: | ---: | ---: |
| 96 px | 54.14 → 51.60 (-4.7%) | 55.82 → 52.66 (-5.7%) | 58.27 → 57.03 (-2.1%) |
| 128 px | 51.50 → 51.88 (+0.7%) | 58.24 → 53.61 (-7.9%) | 75.72 → 58.45 (-22.8%) |
| 256 px | 51.51 → 55.30 (+7.4%) | 52.21 → 53.08 (+1.7%) | 57.44 → 59.29 (+3.2%) |
| 512 px | 63.39 → 55.99 (-11.7%) | 60.23 → 58.33 (-3.1%) | 70.53 → 67.18 (-4.8%) |
| 1024 px | 85.74 → 73.94 (-13.8%) | 85.32 → 80.69 (-5.4%) | 111.04 → 89.89 (-19.0%) |

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51986485587) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.6, 1.3.7, 1.3.7, 1.3.6 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.6 sum (ms) | 1.3.7 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1211.93 | 1193.02 | -1.6% | -0.6% |
| 96 px | 10 | 531.62 | 541.98 | +1.9% | -0.4% |
| 128 px | 10 | 548.88 | 542.41 | -1.2% | -3.1% |
| 256 px | 10 | 547.93 | 546.48 | -0.3% | -3.4% |
| 512 px | 10 | 559.93 | 558.02 | -0.3% | -3.0% |
| 1024 px | 10 | 639.14 | 622.15 | -2.7% | -4.4% |
| All thumbnails | 50 | 2827.51 | 2811.03 | -0.6% | -2.9% |

Maximum individual process peak RSS in execution order (MiB) was 384.4, 383.7, 384.6, 383.4. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.6 → 1.3.7 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.44 → 0.50 | 16.33 → 18.62 | 17.45 → 16.28 | 16.58 → 16.37 | 25.94 → 24.70 | 44.60 → 43.51 |
| JPEG 24 MP progressive | 134.06 → 132.56 | — | — | — | — | — |
| JPEG 48 MP baseline | 93.36 → 99.16 | — | — | — | — | — |
| PNG 4 MP RGB | 0.06 → 0.05 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.63 → 0.60 | 47.44 → 48.04 | 48.22 → 48.39 | 48.44 → 50.59 | 50.66 → 50.70 | 63.94 → 62.48 |
| WebP 4 MP lossless | 0.14 → 0.15 | — | — | — | — | — |
| WebP 12 MP lossy | 0.17 → 0.17 | 84.49 → 85.41 | 92.26 → 85.32 | 93.70 → 81.57 | 89.17 → 87.72 | 100.06 → 92.83 |
| HEIC 12 MP 8-bit | 0.08 → 0.09 | 120.13 → 129.94 | 123.54 → 132.03 | 125.31 → 138.41 | 123.69 → 129.61 | 129.46 → 146.09 |
| HEIC 48 MP 10-bit | 493.38 → 478.10 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.06 → 0.05 | 136.26 → 136.68 | 138.06 → 138.25 | 137.78 → 142.03 | 138.54 → 138.11 | 140.56 → 141.48 |
| AVIF 12 MP 10-bit | 0.12 → 0.15 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.10 → 0.11 | 111.17 → 108.23 | 113.12 → 106.55 | 109.55 → 102.11 | 112.13 → 108.65 | 131.20 → 108.53 |
| JPEG XL 24 MP lossless | 419.50 → 416.06 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.50 → 0.45 | 0.50 → 0.47 | 0.66 → 0.61 | 0.90 → 0.84 | 0.34 → 0.33 |
| Animated WebP 1080p | — | 5.01 → 5.43 | 5.11 → 5.48 | 5.27 → 4.76 | 6.26 → 6.25 | 7.97 → 7.18 |
| APNG 1080p | — | 5.52 → 5.02 | 5.62 → 4.94 | 5.67 → 5.03 | 7.12 → 6.02 | 8.61 → 7.53 |
| BMP 12 MP | 13.46 → 12.93 | 4.78 → 4.16 | 5.00 → 4.71 | 4.98 → 5.00 | 5.52 → 5.40 | 12.40 → 12.20 |
| BMP 48 MP | 56.35 → 52.35 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51986485587) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.7, 1.3.6, 1.3.6, 1.3.7 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.6 sum (ms) | 1.3.7 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1336.17 | 1245.22 | -6.8% | +0.2% |
| 96 px | 10 | 589.87 | 629.74 | +6.8% | +2.6% |
| 128 px | 10 | 691.36 | 589.07 | -14.8% | -8.2% |
| 256 px | 10 | 622.13 | 606.99 | -2.4% | -0.5% |
| 512 px | 10 | 674.80 | 643.72 | -4.6% | -4.9% |
| 1024 px | 10 | 777.19 | 706.03 | -9.2% | -1.0% |
| All thumbnails | 50 | 3355.36 | 3175.55 | -5.4% | -2.5% |

Maximum individual process peak RSS in execution order (MiB) was 384.1, 384.4, 384.1, 383.7. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.6 → 1.3.7 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.46 → 0.50 | 17.94 → 18.83 | 17.58 → 18.52 | 18.28 → 19.62 | 26.95 → 31.04 | 52.90 → 47.28 |
| JPEG 24 MP progressive | 136.87 → 126.67 | — | — | — | — | — |
| JPEG 48 MP baseline | 92.91 → 102.88 | — | — | — | — | — |
| PNG 4 MP RGB | 0.09 → 0.10 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.77 → 0.99 | 64.21 → 57.28 | 68.27 → 58.84 | 55.98 → 55.58 | 69.80 → 65.96 | 106.70 → 98.90 |
| WebP 4 MP lossless | 0.45 → 0.49 | — | — | — | — | — |
| WebP 12 MP lossy | 0.21 → 0.22 | 94.52 → 114.24 | 108.37 → 99.20 | 103.64 → 100.05 | 99.99 → 103.13 | 108.48 → 106.43 |
| HEIC 12 MP 8-bit | 0.07 → 0.07 | 148.41 → 160.23 | 154.48 → 143.57 | 177.75 → 147.72 | 153.34 → 154.80 | 148.74 → 161.49 |
| HEIC 48 MP 10-bit | 525.98 → 475.89 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.12 → 0.08 | 131.57 → 137.18 | 193.39 → 135.79 | 137.36 → 150.40 | 177.98 → 136.83 | 180.66 → 137.96 |
| AVIF 12 MP 10-bit | 0.14 → 0.14 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.11 → 0.13 | 114.74 → 124.49 | 130.81 → 115.52 | 110.28 → 116.15 | 123.09 → 130.52 | 147.88 → 121.68 |
| JPEG XL 24 MP lossless | 511.42 → 469.45 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.55 → 0.62 | 0.59 → 0.62 | 0.92 → 1.16 | 1.55 → 1.33 | 0.40 → 0.65 |
| Animated WebP 1080p | — | 5.62 → 5.23 | 5.75 → 4.83 | 5.87 → 5.42 | 6.56 → 6.74 | 9.09 → 8.63 |
| APNG 1080p | — | 6.68 → 5.57 | 6.60 → 5.58 | 6.60 → 5.26 | 7.60 → 6.88 | 8.55 → 9.03 |
| BMP 12 MP | 14.67 → 14.06 | 5.63 → 6.08 | 5.52 → 6.59 | 5.44 → 5.63 | 7.95 → 6.48 | 13.79 → 13.99 |
| BMP 48 MP | 51.90 → 53.56 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.3.7) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51991121871)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files matched. The Windows updater selected the corresponding setup file for each architecture from 1.3.6 and skipped the update from 1.3.7.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.3.7-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.7/ClassicPhotoViewer-1.3.7-Windows-ARM64-source.zip) | 1691653 | `46224dc55f300c2030381cc0817494debab4111be7138eda77683be1ef0f2678` |
| [ClassicPhotoViewer-1.3.7-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.7/ClassicPhotoViewer-1.3.7-Windows-x64-AMD64-source.zip) | 1693808 | `951cba924caa24e3b7efce1abfdfc4a42ebe03d9721b76ef6234d4da66930654` |
| [ClassicPhotoViewer-1.3.7-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.7/ClassicPhotoViewer-1.3.7-macOS-Apple-silicon-arm64-source.zip) | 1536005 | `b626c537bec0a3aa8218351734d57c8371ec541be5e1e2f3fa4e01c9e0096eb8` |
| [ClassicPhotoViewer-1.3.7-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.7/ClassicPhotoViewer-1.3.7-macOS-Apple-silicon-arm64.pkg) | 5914146 | `94049bd4abf5c72364969c5a94973a0f95d37e81557f806b06cea8186779060d` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.7/ClassicPhotoViewerSetup-arm64.exe) | 12499456 | `bef8211649f48355103e86a2e7d67e41f360c9177524d8b1bb506358fa30d27a` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.7/ClassicPhotoViewerSetup.exe) | 13413376 | `8a2de75481bd4b373527ca81b19977bcc521e6e06d90262db0a281e0b5fc5992` |
