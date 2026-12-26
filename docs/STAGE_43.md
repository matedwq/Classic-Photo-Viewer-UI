# 1.3.8 · Scientific images, medical volumes and textures

[Stable downloads](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.3.8) · [Stage 43 branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage43-1.3.8) · [Roadmap](ROADMAP_AFTER_1.3.0.md) · [Native test vectors](../tests/stage43_tests.cpp)

## What changed

The same C++23 readers serve Windows AMD64, Windows ARM64 and macOS on Apple silicon. The registry adds **.xisf** across the viewer, file filters, diagnostic path and shell integrations. The release keeps CPV-2 data, timings policy and scoring intact.

* **Astrophotography.** [XISF](../src/scientific_xisf.inc) reads monolithic 1.0 images, multidimensional arrays and multiple top-level images. It supports UInt8/16/32/64, Float32/64, grayscale and RGB with optional alpha, planar and interleaved pixels, both byte orders, inline data, embedded Data elements, attachments, LZ4, LZ4HC, zlib, Zstandard, byte shuffling and subblocks. The reader does not authenticate XML signatures or verify XISF data block checksums. It does not resolve external references or entities. Complex XISF samples, distributed files, specialised colour spaces and arbitrary processing instructions remain outside this subset. A display is a conversion to the viewer's pixel format, without automatic astrophotography stretching.
* **Bounded reads.** The XISF XML header is limited to 16 MiB. An attached plane is limited to 64 × 1,024² pixels and an inline plane to 32 × 1,024². Decoded blocks have a 256 MiB limit with an exception up to 384 MiB for a single uncompressed attached RGB plane with four bytes per sample. Other image, working memory and shell read limits still apply. Large attachments may use the file's embedded thumbnail. The viewer decodes the master independently. Where enabled by the shell, standalone uncompressed UInt16 grayscale attachments can be reduced in strips of at most 32 rows. Tests compare fractional area weights and display rounding against a whole-plane render at five scales.
* **FITS and NIfTI.** A three-plane FITS cube with a spectral axis no longer defaults to RGB. The tiled FITS reader selects descriptors for the requested plane in supported GZIP_1, GZIP_2 and RICE_1 cubes with unit tile depth. NIfTI-1 and NIfTI-2 RGB and RGBA vector intent supports 8- and 16-bit unsigned channels across spatial slices and time. Page controls remain Page Up and Page Down.
* **Microscopy and medical images.** Selected CZI complex BGR subblocks display component magnitudes. DICOM adds YBR_PARTIAL_422, corrects MONOCHROME1 polarity on compressed paths and preserves grayscale JPEG-LS sample precision for signed interpretation, rescale and windowing. JPEG-LS includes gray plus alpha and selected integral subsampling in separate and line-interleaved scans. These are viewing features with no diagnostic certification. Whole-slide mosaics, proprietary compression and arbitrary medical presentation states remain incomplete.
* **Textures.** DDS adds packed 565, 5551 and 4444 DXGI formats and signed normalised channels. KTX2 extends signed normalised channels and 3D ASTC slice selection. Basis pages follow stored image and mip indices, including irregular pyramids. Unsupported compressed modes and headerless GPU payloads still occur.

### Thumbnail changes

* **HEIC.** A constant DC prediction can incorporate the HEVC residual directly, including the separate rounded boundary cases.
* **AVIF.** The DC intra predictor sums validated nominal edges with the same padding for truncated blocks. DC-only AV1 transforms can bypass the intermediate coefficient and residual buffers. The integer shortcut is checked against the general inverse transform for 19 geometries, 8/10/12 bits and six coefficient values per combination.
* **PNG on Apple silicon.** Inflation and strip reduction can overlap when a spare decoder lane is available. Two buffers share the 2 MiB strip budget. Each work item reduces several complete rows when space permits. Wide reductions use separate accumulators that widen before combining alpha-weighted columns. The worker is joined on completion and on errors. A 2,053 × 1,027 RGBA test checks every byte at three fractional scales against the serial scalar path. These changes preserve the original input detail and filtering rules.

### Formats investigated

| Format | Published evidence and decision for 1.3.8 |
| --- | --- |
| ECW | [Driver and SDK requirements](https://gdal.org/en/stable/drivers/raster/ecw.html) and [sample data](https://download.osgeo.org/gdal/data/ecw/). Free use of a vendor SDK in some desktop scenarios is distinct from permission or sufficient documentation to implement a standalone decoder. No verified independent specification was found. |
| MrSID | [Developer SDK](https://www.extensis.com/support/developers) and [MG2/MG3 samples](https://download.osgeo.org/gdal/data/mrsid/). SDK access alone does not establish independent bitstream coverage or redistribution terms. |
| WSQ | [NIST conformance procedure](https://www.nist.gov/programs-projects/wsq-certification-procedure) describes WSQ 3.1 and the decoder tests. [NBIS](https://www.nist.gov/services-resources/software/nist-biometric-image-software-nbis) is a reference resource. A project-owned implementation would need separate conformance testing and review of applicable rights. |

The roadmap calls for research on these formats. None is registered or bundled. No vendor decoder, third-party codec, system image decoder or reference implementation was included. This survey does not establish patent clearance.

## Specialist corpus

The Linux AMD64 comparison reads the [scientific set](../tests/p66_scientific_corpus.jsonl), [DDS, ASTC, KTX, KTX2 and Basis files](../tests/p63_texture_corpus.jsonl) and [JPEG-LS files](../tests/p64_legacy_corpus.jsonl). All 995 inputs have distinct verified hashes. Counts require a first image and all five thumbnail sizes. These collections include incomplete streams, test fixtures, metadata-only records and unsupported subtypes. They measure coverage of these particular inputs.

| Family | Files | 1.3.7 | 1.3.8 | Changed outputs or newly opened |
| --- | ---: | ---: | ---: | ---: |
| astc | 100 | 83 | 83 | 0 |
| basis | 87 | 52 | 52 | 0 |
| czi | 4 | 4 | 4 | 0 |
| dcm | 147 | 107 | 107 | 5 |
| dds | 115 | 112 | 112 | 0 |
| fits | 154 | 106 | 106 | 0 |
| jls | 29 | 21 | 23 | 2 |
| ktx | 104 | 104 | 104 | 0 |
| ktx2 | 104 | 93 | 93 | 0 |
| map | 19 | 2 | 2 | 0 |
| nii | 10 | 10 | 10 | 0 |
| nii.gz | 100 | 100 | 100 | 0 |
| nrrd | 15 | 15 | 15 | 0 |
| ome.tif | 1 | 1 | 1 | 0 |
| ome.tiff | 3 | 3 | 3 | 0 |
| svs | 3 | 2 | 2 | 0 |
| All | 995 | 815 | 817 | 7 |

The two new JPEG-LS successes are T8SSE0 and T8SSE3. Comparison against the [published conformance planes](https://github.com/team-charls/charls/tree/9c0a42b0d89432dbc4880b1e574711c9559198d8/test/data/conformance) gave maximum channel errors of 0 and 3 respectively, within each stream’s NEAR parameter. Six other JPEG-LS inputs in this set remain rejected.

Five DICOM cases changed. For each one, the first encapsulated JPEG-LS frame was independently decoded with FFmpeg in a test process, aligned to its stored bit depth and put in an uncompressed copy of the dataset. All five first-image and 25 thumbnail fingerprints matched the viewer’s own compressed path. The MR_small lossless file also matched the uncompressed big-endian and padded versions. No such reference tool ships in the product.

### XISF inputs

The [XISF manifest](stage43-xisf.jsonl) identifies 198 distinct public files (852.4 MB) by origin, byte size and SHA-256. The viewer produced an image and all five thumbnail sizes for 187. The set mixes real telescope data, small decoder examples and negative fixtures. The total includes test fixtures from multiple repositories and counts identical bytes only once. The columns in each array follow full display, 96, 128, 256, 512 and 1,024 px. The [native replay tool](../tools/stage42_replay.cpp) reads one verified input from stdin. Use its `--large-flat-stream` option for the XISF set. The remaining specialist tests used its default shell limits. Pixel fingerprints use BGRA bytes and an unsigned 64-bit accumulator starting at zero with multiplier 131. A dash marks rejection.

Nine signed XML fixtures have no display image. One deliberately damaged zlib stream and one file without a sample format were also rejected. A compatibility case with ASCII zeros in the XISF reserved field is included. Large tests include 9,576 × 6,388 compressed exposures, an 8,288 × 5,644 grayscale attachment and a 6,096 × 3,995 floating-point RGB frame with an embedded preview.

## Performance summary

CPV-2 Standard with automatic scheduling and SIMD, in points. Higher is better. Each pair compares 1.3.7 with 1.3.8 on the same host. The table uses the arithmetic mean of every completed automatic run per version in this qualification. The Apple silicon row uses both orders on macOS 26. A second host running macOS 15 is reported separately. The tables below show the two orders separately. Hosted CPUs are shared. Treat small changes and differences between test orders with caution.

| Platform | Runs per version | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2 | 10,415.7 → 11,211.6 (+7.64%) | 13,980.4 → 14,606.5 (+4.48%) | 45,452.4 → 46,083.6 (+1.39%) | 12,428.7 → 13,260.0 (+6.69%) |
| Windows ARM64 | 2 | 16,845.0 → 18,480.3 (+9.71%) | 20,246.4 → 21,051.5 (+3.98%) | 85,974.0 → 84,638.8 (-1.55%) | 20,195.2 → 21,799.8 (+7.95%) |
| macOS Apple silicon (arm64) | 4 | 21,750.8 → 22,712.1 (+4.42%) | 26,241.6 → 31,036.4 (+18.27%) | 101,208.0 → 106,243.7 (+4.98%) | 25,769.1 → 27,303.6 (+5.95%) |

### Files on Apple silicon

This table measures the file-backed thumbnail function used by Quick Look. The operating system file cache is warm and no Finder cache result is used. The 256 px columns average four per-run medians per version, split equally between forward and reverse order. The last column adds the five means at 96, 128, 256, 512 and 1,024 px. Times are milliseconds. A decrease means faster processing.

| Host | Source | 256 px, 1.3.7 | 256 px, 1.3.8 | Time change | Five sizes, 1.3.7 → 1.3.8 |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 26 | HEIC 12 MP | 157.27 | 113.99 | -27.5% | 799.26 → 561.16 (-29.8%) |
| macOS 26 | AVIF 4 MP | 142.12 | 133.85 | -5.8% | 725.02 → 648.53 (-10.6%) |
| macOS 26 | PNG 12 MP | 67.51 | 67.99 | +0.7% | 360.60 → 321.83 (-10.8%) |
| macOS 15 | HEIC 12 MP | 156.39 | 118.61 | -24.2% | 786.60 → 590.93 (-24.9%) |
| macOS 15 | AVIF 4 MP | 137.76 | 127.99 | -7.1% | 710.91 → 651.33 (-8.4%) |
| macOS 15 | PNG 12 MP | 56.64 | 52.34 | -7.6% | 299.11 → 267.37 (-10.6%) |

Sizes with higher mean latency in this run, including small differences within normal timing variation

* macOS 26 PNG 12 MP — 256 px (+0.7%).

These cases use generated images with fixed checksums. Results depend on image entropy, colour, scale and machine load. A warm request excludes launching Finder, loading the extension and fetching an image from cloud storage. CPV-2 exercises encoded data in memory. Both measurements are reported separately.

The first file-backed 256 px request got faster in all six format and host combinations. In the repeat tests, the macOS 26 PNG median rose by 0.48 ms while its p95 fell from 93.44 to 74.41 ms. The macOS 15 p95 increased for AVIF (+8.2%) and PNG (+2.4%). The separate in-memory CPV-2 thumbnail score rose 18.27% on macOS 26 and fell 8.42% on macOS 15. In particular, the macOS 15 CPV-2 PNG median rose 13.1%. The Windows ARM64 animation score dropped 1.55%. These are observations on shared runners. They do not establish a speedup for every input or machine.

### Selected CPV-2 timings on Apple silicon

The table uses the mean of the reported per-run medians and p95 values for each CPV-2 case on Apple M1 (Virtual). Each version has 4 runs. A negative time change means less time. The two run orders and all other cases appear below.

| Input | 1.3.7 ms | 1.3.8 ms | Time change | p95 ms, 1.3.7 → 1.3.8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 50.43 | 62.13 | +23.2% | 55.18 → 71.67 |
| JPEG 24 MP progressive | 142.39 | 153.09 | +7.5% | 151.72 → 168.08 |
| JPEG 48 MP baseline | 110.14 | 116.44 | +5.7% | 141.00 → 134.63 |
| PNG 4 MP RGB | 7.16 | 6.82 | -4.8% | 8.22 → 9.30 |
| PNG 12 MP RGBA | 65.74 | 64.03 | -2.6% | 85.29 → 72.39 |
| WebP 4 MP lossless | 1.83 | 2.33 | +27.4% | 3.00 → 3.20 |
| WebP 12 MP lossy | 100.19 | 101.75 | +1.6% | 136.74 → 108.73 |
| JPEG 256 px | 21.81 | 21.67 | -0.6% | 26.47 → 23.77 |
| PNG 256 px | 66.09 | 62.52 | -5.4% | 76.04 → 66.33 |
| WebP 256 px | 100.74 | 91.91 | -8.8% | 128.59 → 101.61 |
| HEIC 256 px | 158.22 | 100.39 | -36.6% | 175.10 → 111.25 |
| AVIF 256 px | 169.49 | 136.52 | -19.5% | 202.87 → 152.92 |
| JPEG XL 256 px | 140.79 | 127.82 | -9.2% | 174.25 → 146.92 |
| GIF 256 px | 1.06 | 0.90 | -15.2% | 1.17 → 1.16 |
| Animated WebP 256 px | 4.51 | 3.59 | -20.3% | 5.55 → 4.68 |
| APNG 256 px | 6.31 | 5.51 | -12.6% | 8.31 → 6.03 |
| BMP 256 px | 4.59 | 3.78 | -17.6% | 6.70 → 4.82 |
| GIF 800 x 600 | 3.08 | 2.52 | -18.1% | 3.94 → 3.24 |
| Animated WebP 1080p | 13.86 | 15.97 | +15.3% | 20.56 → 21.05 |
| APNG 1080p | 28.74 | 28.51 | -0.8% | 32.53 → 33.82 |

### HEIC, AVIF and PNG thumbnails from files on Apple silicon

The 12 MP HEIC (8-bit), 4 MP AVIF (8-bit) and 12 MP PNG (RGBA) files went through the thumbnail function used by Quick Look. The table combines both run orders. Each cell shows milliseconds for 1.3.7 → 1.3.8 and the relative time change. The first request at each size runs in a process that has already opened the photo. The two right columns average the per-run medians and p95 values from nine additional requests at 256 px and five at each other size. All fifty thumbnail outputs from the ten-file test set matched byte for byte across versions in both orders.

| Format and edge | First request | Repeat median | Repeat p95 |
| --- | ---: | ---: | ---: |
| HEIC 96 px | 150.09 → 121.99 (-18.7%) | 178.87 → 123.17 (-31.1%) | 193.63 → 141.44 (-27.0%) |
| HEIC 128 px | 141.82 → 97.80 (-31.0%) | 153.69 → 113.07 (-26.4%) | 184.80 → 146.21 (-20.9%) |
| HEIC 256 px | 167.22 → 139.38 (-16.7%) | 157.27 → 113.99 (-27.5%) | 206.85 → 139.79 (-32.4%) |
| HEIC 512 px | 156.04 → 113.40 (-27.3%) | 154.24 → 102.61 (-33.5%) | 172.05 → 115.54 (-32.8%) |
| HEIC 1024 px | 160.48 → 108.88 (-32.2%) | 155.19 → 108.32 (-30.2%) | 177.91 → 123.25 (-30.7%) |
| AVIF 96 px | 158.46 → 146.62 (-7.5%) | 149.20 → 129.35 (-13.3%) | 161.99 → 147.68 (-8.8%) |
| AVIF 128 px | 148.20 → 124.11 (-16.3%) | 145.38 → 126.54 (-13.0%) | 153.63 → 134.72 (-12.3%) |
| AVIF 256 px | 158.48 → 133.91 (-15.5%) | 142.12 → 133.85 (-5.8%) | 183.74 → 150.83 (-17.9%) |
| AVIF 512 px | 155.09 → 131.01 (-15.5%) | 142.46 → 128.12 (-10.1%) | 151.51 → 136.72 (-9.8%) |
| AVIF 1024 px | 142.83 → 133.27 (-6.7%) | 145.85 → 130.67 (-10.4%) | 183.17 → 145.48 (-20.6%) |
| PNG 96 px | 59.61 → 65.72 (+10.3%) | 70.28 → 67.61 (-3.8%) | 84.26 → 75.01 (-11.0%) |
| PNG 128 px | 68.26 → 71.71 (+5.1%) | 65.75 → 63.86 (-2.9%) | 75.08 → 75.06 (-0.0%) |
| PNG 256 px | 73.11 → 68.59 (-6.2%) | 67.51 → 67.99 (+0.7%) | 93.44 → 74.41 (-20.4%) |
| PNG 512 px | 63.19 → 59.24 (-6.2%) | 70.46 → 61.66 (-12.5%) | 79.76 → 64.75 (-18.8%) |
| PNG 1024 px | 87.81 → 66.39 (-24.4%) | 86.59 → 60.70 (-29.9%) | 98.43 → 62.71 (-36.3%) |

## Opening files on Apple silicon

The 15 files contain the generated CPV-2 photo streams written to disk under extensionless names. The two orders each contribute two runs per version. Each run starts a separate process per input. The first open includes the file read and production Media constructor with an empty viewer cache. The filesystem cache stays enabled. Repeated opens can use the viewer cache. A repeat is the median of the next five opens. The test excludes executable launch, display conversion to Core Graphics and drawing. Full image dimensions and CRC32 agree on every open. Quick Look checks all output bytes independently.

Each input below shows the mean of four first opens and the mean of four repeat medians in milliseconds. The total is a sum across the 15 inputs. The total percentage compares the sums. Negative percentages mean less time.

| Input | First 1.3.7 | First 1.3.8 | Change | Repeat 1.3.7 | Repeat 1.3.8 | Change |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 113.653 | 111.314 | -2.057% | 0.557 | 0.513 | -7.859% |
| JPEG 24 MP progressive | 307.787 | 314.578 | +2.207% | 154.077 | 161.833 | +5.034% |
| JPEG 48 MP baseline | 166.410 | 202.651 | +21.779% | 124.604 | 112.677 | -9.572% |
| PNG 4 MP RGB | 25.426 | 16.927 | -33.428% | 0.141 | 0.149 | +5.971% |
| PNG 12 MP RGBA | 83.216 | 88.891 | +6.818% | 0.749 | 0.697 | -6.902% |
| WebP 4 MP lossless | 12.453 | 7.713 | -38.060% | 0.186 | 0.163 | -12.712% |
| WebP 12 MP lossy | 108.553 | 128.035 | +17.947% | 0.207 | 0.197 | -4.716% |
| HEIC 12 MP 8-bit | 209.074 | 173.876 | -16.835% | 0.142 | 0.109 | -22.710% |
| HEIC 48 MP 10-bit | 794.249 | 575.335 | -27.562% | 541.768 | 348.235 | -35.722% |
| AVIF 4 MP 8-bit | 186.836 | 157.906 | -15.484% | 0.133 | 0.104 | -22.115% |
| AVIF 12 MP 10-bit | 571.492 | 519.105 | -9.167% | 0.186 | 0.211 | +13.294% |
| JPEG XL 12 MP lossy | 193.013 | 214.230 | +10.992% | 0.176 | 0.163 | -7.497% |
| JPEG XL 24 MP lossless | 694.224 | 660.904 | -4.800% | 554.461 | 539.245 | -2.744% |
| BMP 12 MP | 28.407 | 35.943 | +26.528% | 15.807 | 14.171 | -10.352% |
| BMP 48 MP | 155.284 | 165.646 | +6.673% | 60.632 | 56.354 | -7.056% |
| **Total** | 3650.076 | 3373.052 | -7.590% | 1453.826 | 1234.821 | -15.064% |

The following table keeps the four runs separate. Runs 1 and 2 put the new version first in the four-process comparison for each file. Runs 3 and 4 put the old version first. Each cell is a sum over the 15 inputs in milliseconds. The median gives the middle of the four run totals. Relative variation is the population standard deviation divided by the mean.

| Operation | Version | Run 1 | Run 2 | Run 3 | Run 4 | Median | Relative variation |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| First | 1.3.7 | 3442.20 | 3566.87 | 4143.76 | 3447.48 | 3507.17 | 7.93% |
| First | 1.3.8 | 3534.77 | 2683.43 | 3881.99 | 3392.03 | 3463.40 | 12.93% |
| Repeat | 1.3.7 | 1653.99 | 1510.05 | 1344.90 | 1306.36 | 1427.48 | 9.53% |
| Repeat | 1.3.8 | 1319.24 | 1220.82 | 1193.57 | 1205.65 | 1213.23 | 4.02% |

## Release qualification

[Qualified revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/8d284e012d994cb955b8c9d09ae9cb251119ad7d34588f093553f755451cd1d7) · [Windows and portable regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51997875583) · [Apple silicon tests and package](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51997875555) · [Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51997875570)

The installer targets are Windows x64, Windows ARM64 and Apple silicon. The macOS 26 run uses the macOS 15 deployment target. All jobs built the same revision. Linux runs the portable regression suite on both CPU architectures. The last two columns show one synthetic 16,000 × 12,500 grayscale JPEG and a 1,027 × 513 corner region, timed separately in milliseconds. They measure a generated fixture in a test process, without disk I/O or window presentation.

| Platform | CTest passed | Failed | Skipped | Overview ms | Region ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 194 | 0 | 0 | 955.90 | 2.96 |
| Windows ARM64 | 194 | 0 | 0 | 1300.04 | 1.97 |
| macOS Apple silicon (arm64) | 190 | 0 | 0 | 689.72 | 1.71 |
| Linux AMD64 | 188 | 0 | 0 | 583.64 | 1.59 |
| Linux ARM64 | 188 | 0 | 0 | 849.28 | 1.76 |

The Windows checks exercise install and cleanup, update selection, viewer and diagnostic windows, report export, Explorer components and the benchmark UI. The Apple run checks the AppKit bundle, Quick Look extension, native architecture and package contents. The three platform source builds exclude development fixtures. The release gate checks the tag's production files, the architecture and embedded Windows payloads, and the six uploaded digests. The macOS app carries an ad hoc signature. The package is unsigned and has no Apple notarisation. The Windows installers are unsigned. Hosted checks cannot cover every physical monitor, local policy or shell cache.

### Compatibility replay

The [compatibility corpus](../tests/compatibility_corpus.jsonl) covered 2,736 entries (2,736 distinct SHA-256 digests, 35.71 GB). All expected classifications matched. Both display and thumbnail succeeded for 2,718 entries. These include 25 partial images, 5 base results and 2 posters. The animation pass checked 12,123 frame records. These are compatibility outcomes. Pixel equivalence was tested separately.

The 18 remaining rejections are unchanged from 1.3.7. Five HEICs hit a container range, box size, item information, location or HEVC coefficient check. Nine JPEG XL files hit directory, prefix, split, brand, reference or size limits. Three GIFs and one APNG were rejected by their stream parsers. Some are negative fixtures. This is not an estimate of the share of valid photos that fail in everyday use.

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
* A focused [C++ comparison](../tools/stage42_replay.cpp) ran all 187 HEIC, 100 AVIF and 100 PNG inputs in the compatibility manifest on Linux AMD64. Across these 387 distinct inputs, both versions returned identical geometry and BGRA fingerprints for all 1,910 available thumbnails (382 files × five sizes) and all 379 successful direct full decodes. Five HEIC files were rejected throughout. The production fallback additionally gives base images for lines 1828 and 1925 and a partial PNG for line 1480. Those three fallbacks are excluded from the 379 direct comparisons. The Apple file tests below cover the separate NEON and dispatch paths.
* The 1,002-file Internet set matched the expected first-image and thumbnail results at all five sizes. There were 979 readable files, including partial and poster results, and 23 expected rejections.
* The 273-file set matched 257 readable cases and 16 known rejections.
* WebP animation set — 300 successful cases with 17,403 frames.
* YouTube certification WebP set — 13 successful cases with 337 frames.

A separate 1.3.7 versus 1.3.8 playback comparison matched all 300 animated WebP streams. SHA-256 covered image data, dimensions, frame timing and playback state, including three passes for a total of 52,209 displayed frames.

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

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.3.7 ports tree at [85a1040](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/85a10405542d8e8a09e7dbdd199c8e175a1cd8f27552355b497f90e184867662). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.3.7, 1.3.8, 1.3.8, 1.3.7. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.3.8 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 10415.69 → 11211.59 (+7.6%) | 13980.40 → 14606.47 (+4.5%) | 45452.44 → 46083.61 (+1.4%) | 12428.66 → 13259.96 (+6.7%) |
| Windows ARM64 | 16844.96 → 18480.27 (+9.7%) | 20246.44 → 21051.49 (+4.0%) | 85973.96 → 84638.85 (-1.6%) | 20195.17 → 21799.75 (+7.9%) |
| macOS Apple silicon (arm64) | 21481.23 → 22597.79 (+5.2%) | 24530.47 → 32426.06 (+32.2%) | 99280.28 → 118542.13 (+19.4%) | 25235.65 → 27641.94 (+9.5%) |

## Variation between runs

CPV-2 scores are points. Each cell below is the population standard deviation divided by the mean of the two runs for that version. Two runs provide a check on variability, without establishing statistical significance. Signed changes in the throughput table include slower cases.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 1.93% → 0.39% | 0.14% → 0.13% | 1.90% → 0.17% | 1.34% → 0.30% |
| Windows ARM64 | 0.28% → 0.11% | 0.46% → 0.34% | 0.19% → 0.09% | 0.29% → 0.06% |
| macOS Apple silicon (arm64) | 17.66% → 0.44% | 5.02% → 8.46% | 10.45% → 1.44% | 12.66% → 0.35% |

## Targeted decoder timings

Times in milliseconds, 1.3.7 → 1.3.8. Lower times are better. The [targeted run](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/85a10405542d8e8a09e7dbdd199c8e175a1cd8f27552355b497f90e184867662/tests/stage33_focus.cpp) used unchanged CPV-2 inputs in memory. PNG and 8-bit HEIC use 12 MP sources. Each animation has 12 frames at 800 × 600 for GIF and 1,920 × 1,080 for WebP and APNG. Each entry is the average of two nine-sample medians in baseline, candidate, candidate, baseline order. Each process warmed the decoder first and compared the pixel fingerprint of every measured result with its warm-up. The four fingerprints also had to match between processes for each case on each platform. Image generation, verification and display are outside the timed intervals. The animation tests time decoding and compositing. They exclude playback delays.

| Platform | PNG 256 px | HEIC 256 px | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 65.63 → 65.48 (-0.2%) | 248.97 → 188.17 (-24.4%) | 5.51 → 5.47 (-0.8%) | 52.07 → 52.45 (+0.7%) | 49.29 → 48.96 (-0.7%) |
| Windows ARM64 | 57.13 → 56.72 (-0.7%) | 248.71 → 176.01 (-29.2%) | 3.26 → 3.19 (-2.2%) | 27.35 → 27.52 (+0.6%) | 24.99 → 25.16 (+0.7%) |
| macOS arm64 | 57.36 → 61.92 (+8.0%) | 173.59 → 103.20 (-40.5%) | 3.10 → 2.80 (-9.5%) | 14.54 → 13.41 (-7.8%) | 41.93 → 30.28 (-27.8%) |

## Large streaming thumbnails

Elapsed time in milliseconds for a single native 256-pixel thumbnail of generated 24-bit BMP data, 1.3.7 → 1.3.8. The reader generated constant scanlines in memory. These tests exercise the complete reduction, check every output byte and enforce a 512 KiB limit per read. They exclude physical disk latency. The single timing pair is indicative only.

| Platform | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 63.01 → 77.04 (+22.3%) | 86.42 → 86.53 (+0.1%) | 141.96 → 143.28 (+0.9%) | 289.44 → 286.52 (-1.0%) |
| Windows ARM64 | 63.27 → 65.98 (+4.3%) | 77.79 → 78.31 (+0.7%) | 113.90 → 112.80 (-1.0%) | 225.22 → 225.63 (+0.2%) |
| macOS arm64 | 45.22 → 46.37 (+2.5%) | 64.57 → 50.33 (-22.1%) | 93.76 → 92.24 (-1.6%) | 204.86 → 183.01 (-10.7%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.3.7 → 1.3.8 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 83.61 → 78.96 | 76.98 → 80.10 | 81.17 → 90.17 |
| Windows ARM64 | 68.47 → 59.31 | 58.00 → 57.27 | 88.06 → 62.71 |
| macOS arm64 | 719.46 → 430.46 | 762.95 → 604.65 | 965.40 → 918.40 |

The native 1.3.8 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.91 | 7.91 | 1167.95 |
| Windows ARM64 | 9.38 | 9.43 | 9.43 | 617.718 |
| macOS arm64 | 6.31 | 6.31 | 6.31 | 557.832 |

## Binary sizes

KiB, 1.3.7 → 1.3.8. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6892.5 → 6932.0 | 4731.0 → 4770.5 | 13099.0 → 13177.5 | 460.0 → 459.5 |
| Windows ARM64 | 6445.0 → 6479.5 | 4300.5 → 4334.5 | 12206.5 → 12275.5 | 459.0 → 459.5 |
| macOS arm64 | 6040.2 → 6087.7 | 5425.7 → 5489.2 | 5775.5 → 5823.9 | — |

## Animation and thumbnail rendering

Times in microseconds, 1.3.7 → 1.3.8. Lower is better. Both versions ran the same [timing code](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/85a10405542d8e8a09e7dbdd199c8e175a1cd8f27552355b497f90e184867662/tests/stage28_render.cpp) on the same host in old, new, new, old order. Each entry averages two process medians after a warm-up. Every displayed pixel contributed to the verification hash outside the timed intervals. Sequence fingerprints agreed across the four runs on each system. These tests exclude file I/O, entropy decoding, display uploads, scheduling and monitor refresh.

### Changing frames

Each process advanced 32 frames and recorded the last 31 execution times. APNG used three different 1280 × 720 full-size SOURCE frames with PREVIOUS disposal and loop resets. The Lottie solid layer changed position on a 512 × 512 canvas. SVG translated 16 quadratic paths on the same canvas size. Direct APNG presentation reuses the existing pixel buffers. Sub-microsecond results primarily reflect control flow and timer resolution. Where the measured time rounded to zero the percentage is omitted.

| Platform | APNG playback | Lottie motion | SVG motion |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.100 → 0.150 (+50.00%) | 632.950 → 648.750 (+2.50%) | 1299.600 → 1246.900 (-4.06%) |
| Windows ARM64 | 0.100 → 0.100 (+0.00%) | 231.500 → 226.300 (-2.25%) | 770.900 → 765.850 (-0.66%) |
| macOS Apple silicon (arm64) | 0.396 → 0.354 (-10.61%) | 170.542 → 160.667 (-5.79%) | 599.312 → 632.458 (+5.53%) |

### Canvas, holds and thumbnails

The six historical cases use nine measured samples per process. The APNG canvas test copies into an independent canvas, even when the source is full-size. GIF uses an opaque palette frame. WebP overlays a mixed-alpha patch on a base frame. Lottie and SVG advance the clock through fixed positions. These hold times illustrate avoided work and do not predict continuous motion. The SVG thumbnail case parses and renders a fresh 128-pixel image.

| Platform | GIF | APNG canvas | WebP | Lottie hold | SVG hold | SVG thumbnail |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 246.800 → 275.450 (+11.61%) | 230.650 → 244.550 (+6.03%) | 569.800 → 635.050 (+11.45%) | 0.100 → 0.100 (+0.00%) | 0.050 → 0.050 (+0.00%) | 231.750 → 226.300 (-2.35%) |
| Windows ARM64 | 332.250 → 329.400 (-0.86%) | 117.500 → 121.450 (+3.36%) | 474.750 → 469.700 (-1.06%) | 0.150 → 0.150 (+0.00%) | 0.050 → 0.000 (timer limit) | 221.200 → 220.800 (-0.18%) |
| macOS Apple silicon (arm64) | 345.354 → 386.000 (+11.77%) | 112.521 → 82.479 (-26.70%) | 312.354 → 311.104 (-0.40%) | 0.374 → 0.271 (-27.64%) | 0.167 → 0.063 (-62.16%) | 135.021 → 120.895 (-10.46%) |

### Opaque thumbnail reduction

The 12 MP cases reduce 4,000 × 3,000 rows to 256 × 192 using the shell area filter. The timing includes accumulator setup and filtering of padded BGR and BGRX rows. It excludes decoding and IO. Lower times in microseconds are better.

| Platform | BGR | BGRX |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 6197.650 → 6222.600 (+0.40%) | 6472.750 → 6426.450 (-0.72%) |
| Windows ARM64 | 4372.700 → 4206.800 (-3.79%) | 4244.100 → 4330.750 (+2.04%) |
| macOS Apple silicon (arm64) | 3272.292 → 3219.604 (-1.61%) | 3835.126 → 4777.167 (+24.56%) |

## Apple silicon GIF display preparation

The native 12-frame, 800 × 600 GIF in CPV-2 was decoded before timing. Each process measured sixteen loops after a warm-up and retained all twelve original images for the lifetime check. The timer includes advancement and creation of the Core Graphics image for each frame. It excludes entropy decoding, drawing to a window, delays and the pixel check. The final column gives the ratio of mean loop medians. All times are milliseconds for a complete loop.

| Order | 1.3.7 | 1.3.8 | Time change |
| --- | ---: | ---: | ---: |
| 1.3.7 first | 1.5180 | 1.6894 | +11.3% |
| 1.3.8 first | 2.2845 | 1.8802 | -17.7% |
| Both orders | 1.9013 | 1.7848 | -6.1% |

## Per-case results


### Windows x64 (AMD64)

[Actions run 51997875583](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51997875583) · INTEL(R) XEON(R) PLATINUM 8573C · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 12262.2, 13219.7, 13300.2, 12595.1.
Peak working set in MiB for the entire benchmark in that order was 584.5, 584.1, 583.9, 583.9. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.7 | Median 1.3.8 | Time change | p95 1.3.7 | p95 1.3.8 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 75.87 | 76.44 | +0.8% | 76.21 | 84.85 |
| JPEG 24 MP progressive | 263.45 | 270.67 | +2.7% | 271.41 | 283.02 |
| JPEG 48 MP baseline | 220.36 | 239.49 | +8.7% | 240.12 | 248.27 |
| PNG 4 MP RGB | 16.14 | 15.91 | -1.4% | 16.76 | 16.08 |
| PNG 12 MP RGBA | 91.15 | 91.29 | +0.2% | 91.62 | 93.14 |
| WebP 4 MP lossless | 9.51 | 9.57 | +0.5% | 11.00 | 9.74 |
| WebP 12 MP lossy | 214.93 | 214.67 | -0.1% | 221.40 | 226.07 |
| HEIC 12 MP 8-bit | 241.44 | 178.83 | -25.9% | 244.35 | 179.76 |
| HEIC 48 MP 10-bit | 1100.82 | 849.22 | -22.9% | 1103.73 | 856.51 |
| AVIF 4 MP 8-bit | 338.33 | 263.13 | -22.2% | 340.00 | 270.26 |
| AVIF 12 MP 10-bit | 1202.68 | 940.66 | -21.8% | 1223.67 | 950.59 |
| JPEG XL 12 MP lossy | 263.59 | 261.02 | -1.0% | 265.97 | 263.64 |
| JPEG XL 24 MP lossless | 814.58 | 820.04 | +0.7% | 831.70 | 831.21 |
| BMP 12 MP | 18.28 | 18.19 | -0.5% | 18.85 | 18.28 |
| BMP 48 MP | 71.75 | 72.03 | +0.4% | 72.96 | 72.90 |
| JPEG 256 px | 23.24 | 23.04 | -0.9% | 25.52 | 23.09 |
| PNG 256 px | 65.25 | 65.92 | +1.0% | 66.04 | 67.02 |
| WebP 256 px | 224.65 | 222.14 | -1.1% | 226.72 | 233.70 |
| HEIC 256 px | 252.03 | 186.21 | -26.1% | 264.18 | 194.25 |
| AVIF 256 px | 295.55 | 265.48 | -10.2% | 298.76 | 272.80 |
| JPEG XL 256 px | 269.62 | 268.35 | -0.5% | 278.55 | 270.96 |
| GIF 256 px | 2.13 | 2.12 | -0.0% | 2.19 | 2.21 |
| Animated WebP 256 px | 17.45 | 17.41 | -0.2% | 17.63 | 18.14 |
| APNG 256 px | 11.77 | 11.63 | -1.2% | 13.83 | 12.06 |
| BMP 256 px | 11.77 | 11.79 | +0.2% | 11.91 | 12.03 |
| GIF 800 x 600 | 5.10 | 4.87 | -4.5% | 5.23 | 5.14 |
| Animated WebP 1080p | 52.37 | 52.55 | +0.3% | 54.62 | 56.65 |
| APNG 1080p | 48.72 | 48.65 | -0.2% | 50.37 | 49.90 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 77.0387 ms
200 MP, 600004112 bytes, peak read 480000, 256px 86.5284 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 286.52 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 143.278 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 51997875583](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51997875583) · Cobalt 100 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 20253.9, 21786.2, 21813.3, 20136.4.
Peak working set in MiB for the entire benchmark in that order was 593.2, 589.3, 589.0, 593.2. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.7 | Median 1.3.8 | Time change | p95 1.3.7 | p95 1.3.8 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 63.19 | 62.23 | -1.5% | 63.79 | 62.39 |
| JPEG 24 MP progressive | 152.17 | 151.32 | -0.6% | 159.90 | 152.13 |
| JPEG 48 MP baseline | 121.69 | 117.17 | -3.7% | 127.49 | 122.53 |
| PNG 4 MP RGB | 8.65 | 8.45 | -2.2% | 8.99 | 8.52 |
| PNG 12 MP RGBA | 56.88 | 56.43 | -0.8% | 57.55 | 57.55 |
| WebP 4 MP lossless | 5.52 | 5.55 | +0.5% | 5.65 | 5.64 |
| WebP 12 MP lossy | 121.71 | 121.59 | -0.1% | 124.00 | 122.39 |
| HEIC 12 MP 8-bit | 223.92 | 150.97 | -32.6% | 225.50 | 152.71 |
| HEIC 48 MP 10-bit | 838.67 | 548.01 | -34.7% | 843.55 | 561.85 |
| AVIF 4 MP 8-bit | 213.07 | 201.10 | -5.6% | 215.46 | 201.86 |
| AVIF 12 MP 10-bit | 690.93 | 650.59 | -5.8% | 692.08 | 653.27 |
| JPEG XL 12 MP lossy | 172.70 | 173.06 | +0.2% | 173.49 | 173.73 |
| JPEG XL 24 MP lossless | 445.51 | 443.02 | -0.6% | 448.14 | 444.79 |
| BMP 12 MP | 5.84 | 5.64 | -3.4% | 6.49 | 5.85 |
| BMP 48 MP | 23.15 | 23.33 | +0.8% | 23.84 | 24.87 |
| JPEG 256 px | 21.23 | 20.96 | -1.3% | 21.31 | 21.00 |
| PNG 256 px | 56.15 | 56.31 | +0.3% | 56.21 | 56.47 |
| WebP 256 px | 125.67 | 125.65 | -0.0% | 126.10 | 127.02 |
| HEIC 256 px | 248.15 | 174.02 | -29.9% | 248.71 | 174.46 |
| AVIF 256 px | 217.01 | 204.81 | -5.6% | 218.30 | 205.53 |
| JPEG XL 256 px | 176.40 | 176.20 | -0.1% | 177.16 | 177.15 |
| GIF 256 px | 0.98 | 0.97 | -1.1% | 1.00 | 1.00 |
| Animated WebP 256 px | 10.82 | 10.99 | +1.6% | 10.89 | 11.07 |
| APNG 256 px | 7.08 | 7.10 | +0.3% | 7.38 | 7.23 |
| BMP 256 px | 8.13 | 8.34 | +2.7% | 8.36 | 8.43 |
| GIF 800 x 600 | 2.85 | 2.95 | +3.5% | 3.12 | 3.27 |
| Animated WebP 1080p | 26.95 | 27.30 | +1.3% | 27.26 | 27.47 |
| APNG 1080p | 24.97 | 24.96 | -0.1% | 25.41 | 25.16 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 65.9822 ms
200 MP, 600004112 bytes, peak read 480000, 256px 78.3057 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 225.627 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 112.798 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 51997875555](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51997875555) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 22041.3, 27544.3, 27739.5, 28430.0.
Peak working set in MiB for the entire benchmark in that order was 1091.3, 1097.7, 1097.7, 1097.6. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.7 | Median 1.3.8 | Time change | p95 1.3.7 | p95 1.3.8 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 55.37 | 56.36 | +1.8% | 60.13 | 66.14 |
| JPEG 24 MP progressive | 149.43 | 153.56 | +2.8% | 153.31 | 171.88 |
| JPEG 48 MP baseline | 99.15 | 112.45 | +13.4% | 130.81 | 145.20 |
| PNG 4 MP RGB | 6.67 | 6.89 | +3.2% | 7.91 | 9.63 |
| PNG 12 MP RGBA | 66.63 | 65.35 | -1.9% | 95.89 | 68.63 |
| WebP 4 MP lossless | 1.91 | 2.46 | +28.3% | 2.82 | 2.88 |
| WebP 12 MP lossy | 105.97 | 106.28 | +0.3% | 132.43 | 115.20 |
| HEIC 12 MP 8-bit | 169.87 | 116.38 | -31.5% | 188.20 | 136.25 |
| HEIC 48 MP 10-bit | 693.80 | 463.36 | -33.2% | 877.39 | 547.08 |
| AVIF 4 MP 8-bit | 166.52 | 150.73 | -9.5% | 191.00 | 178.10 |
| AVIF 12 MP 10-bit | 622.08 | 458.49 | -26.3% | 644.89 | 521.72 |
| JPEG XL 12 MP lossy | 141.72 | 126.25 | -10.9% | 168.77 | 139.62 |
| JPEG XL 24 MP lossless | 577.87 | 497.67 | -13.9% | 681.93 | 575.56 |
| BMP 12 MP | 4.17 | 3.15 | -24.5% | 5.18 | 3.66 |
| BMP 48 MP | 13.14 | 14.20 | +8.1% | 14.75 | 16.02 |
| JPEG 256 px | 23.40 | 20.51 | -12.3% | 28.68 | 22.29 |
| PNG 256 px | 73.06 | 64.31 | -12.0% | 79.51 | 66.69 |
| WebP 256 px | 107.90 | 95.58 | -11.4% | 150.52 | 107.95 |
| HEIC 256 px | 163.85 | 99.44 | -39.3% | 191.67 | 108.54 |
| AVIF 256 px | 170.50 | 125.48 | -26.4% | 198.74 | 139.66 |
| JPEG XL 256 px | 148.95 | 119.07 | -20.1% | 195.07 | 139.64 |
| GIF 256 px | 1.24 | 0.61 | -50.7% | 1.40 | 0.73 |
| Animated WebP 256 px | 5.01 | 3.49 | -30.4% | 5.71 | 4.51 |
| APNG 256 px | 7.02 | 5.66 | -19.4% | 10.14 | 5.85 |
| BMP 256 px | 4.49 | 3.92 | -12.8% | 6.63 | 4.84 |
| GIF 800 x 600 | 3.49 | 2.43 | -30.5% | 5.03 | 2.64 |
| Animated WebP 1080p | 13.45 | 12.48 | -7.2% | 24.62 | 13.31 |
| APNG 1080p | 27.53 | 24.16 | -12.2% | 30.17 | 28.18 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 46.3737 ms
200 MP, 600004112 bytes, peak read 480000, 256px 50.3271 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 183.007 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 92.2357 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The [same Apple silicon runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51997875555) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.3.8, 1.3.7, 1.3.7, 1.3.8 order were 25433.3, 26593.2, 26011.9, 28497.3. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 22020.43 → 22826.31 (+3.7%) | 27952.64 → 29646.76 (+6.1%) | 103135.71 → 93945.32 (-8.9%) | 26302.57 → 26965.33 (+2.5%) |

| Case | Median 1.3.7 | Median 1.3.8 | Time change | p95 1.3.7 | p95 1.3.8 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 45.49 | 67.90 | +49.3% | 50.22 | 77.21 |
| JPEG 24 MP progressive | 135.34 | 152.62 | +12.8% | 150.14 | 164.27 |
| JPEG 48 MP baseline | 121.13 | 120.44 | -0.6% | 151.19 | 124.06 |
| PNG 4 MP RGB | 7.66 | 6.75 | -11.9% | 8.53 | 8.98 |
| PNG 12 MP RGBA | 64.85 | 62.71 | -3.3% | 74.69 | 76.15 |
| WebP 4 MP lossless | 1.75 | 2.21 | +26.4% | 3.19 | 3.53 |
| WebP 12 MP lossy | 94.41 | 97.21 | +3.0% | 141.04 | 102.26 |
| HEIC 12 MP 8-bit | 132.77 | 101.62 | -23.5% | 162.85 | 112.34 |
| HEIC 48 MP 10-bit | 599.65 | 372.46 | -37.9% | 657.64 | 424.34 |
| AVIF 4 MP 8-bit | 153.65 | 135.03 | -12.1% | 173.80 | 171.03 |
| AVIF 12 MP 10-bit | 501.65 | 448.51 | -10.6% | 540.04 | 522.34 |
| JPEG XL 12 MP lossy | 131.94 | 142.73 | +8.2% | 151.36 | 167.30 |
| JPEG XL 24 MP lossless | 642.31 | 580.89 | -9.6% | 767.24 | 646.46 |
| BMP 12 MP | 4.27 | 5.66 | +32.7% | 5.12 | 6.67 |
| BMP 48 MP | 17.67 | 14.50 | -17.9% | 19.90 | 16.86 |
| JPEG 256 px | 20.22 | 22.83 | +13.0% | 24.26 | 25.24 |
| PNG 256 px | 59.13 | 60.73 | +2.7% | 72.57 | 65.97 |
| WebP 256 px | 93.57 | 88.24 | -5.7% | 106.67 | 95.26 |
| HEIC 256 px | 152.60 | 101.33 | -33.6% | 158.54 | 113.96 |
| AVIF 256 px | 168.47 | 147.56 | -12.4% | 206.99 | 166.18 |
| JPEG XL 256 px | 132.63 | 136.56 | +3.0% | 153.43 | 154.20 |
| GIF 256 px | 0.89 | 1.19 | +34.2% | 0.94 | 1.58 |
| Animated WebP 256 px | 4.01 | 3.70 | -7.7% | 5.38 | 4.86 |
| APNG 256 px | 5.60 | 5.37 | -4.1% | 6.48 | 6.20 |
| BMP 256 px | 4.69 | 3.65 | -22.2% | 6.76 | 4.80 |
| GIF 800 x 600 | 2.66 | 2.61 | -1.9% | 2.85 | 3.83 |
| Animated WebP 1080p | 14.26 | 19.47 | +36.5% | 16.50 | 28.80 |
| APNG 1080p | 29.95 | 32.86 | +9.7% | 34.90 | 39.46 |

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51997875555) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.7, 1.3.8, 1.3.8, 1.3.7 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.7 sum (ms) | 1.3.8 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1325.63 | 1199.61 | -9.5% | -5.4% |
| 96 px | 10 | 600.75 | 561.17 | -6.6% | -3.7% |
| 128 px | 10 | 561.54 | 535.75 | -4.6% | -8.1% |
| 256 px | 10 | 588.72 | 573.90 | -2.5% | +0.9% |
| 512 px | 10 | 576.34 | 552.00 | -4.2% | -1.6% |
| 1024 px | 10 | 662.14 | 629.55 | -4.9% | -4.3% |
| All thumbnails | 50 | 2989.49 | 2852.37 | -4.6% | -3.4% |

Maximum individual process peak RSS in execution order (MiB) was 381.9, 381.8, 381.7, 381.9. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.7 → 1.3.8 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.48 → 0.54 | 25.48 → 28.95 | 22.96 → 21.58 | 22.20 → 22.36 | 33.93 → 31.72 | 58.71 → 66.51 |
| JPEG 24 MP progressive | 137.47 → 167.65 | — | — | — | — | — |
| JPEG 48 MP baseline | 125.84 → 96.72 | — | — | — | — | — |
| PNG 4 MP RGB | 0.14 → 0.16 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.53 → 0.58 | 57.61 → 58.62 | 53.75 → 56.54 | 58.22 → 60.55 | 55.33 → 54.24 | 69.78 → 54.03 |
| WebP 4 MP lossless | 0.20 → 0.17 | — | — | — | — | — |
| WebP 12 MP lossy | 0.20 → 0.20 | 89.51 → 95.61 | 86.24 → 89.96 | 86.13 → 95.48 | 84.12 → 85.01 | 92.71 → 92.02 |
| HEIC 12 MP 8-bit | 0.12 → 0.10 | 128.86 → 104.27 | 123.99 → 91.76 | 130.87 → 99.92 | 125.58 → 89.45 | 131.46 → 97.45 |
| HEIC 48 MP 10-bit | 509.17 → 358.65 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.09 → 0.09 | 162.68 → 127.02 | 141.01 → 121.24 | 144.34 → 136.47 | 138.22 → 126.50 | 142.34 → 132.29 |
| AVIF 12 MP 10-bit | 0.18 → 0.21 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.19 → 0.17 | 117.29 → 126.61 | 115.05 → 134.61 | 127.50 → 138.77 | 116.27 → 139.20 | 131.99 → 145.40 |
| JPEG XL 24 MP lossless | 477.91 → 513.09 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.74 → 0.54 | 1.11 → 0.49 | 0.92 → 0.98 | 1.85 → 1.45 | 0.58 → 0.38 |
| Animated WebP 1080p | — | 5.76 → 5.35 | 5.06 → 4.08 | 5.20 → 5.16 | 6.07 → 6.13 | 8.89 → 8.43 |
| APNG 1080p | — | 6.46 → 7.96 | 5.74 → 8.35 | 6.32 → 7.13 | 7.48 → 9.69 | 10.21 → 11.53 |
| BMP 12 MP | 14.57 → 13.43 | 6.34 → 6.25 | 6.65 → 7.14 | 7.01 → 7.09 | 7.50 → 8.62 | 15.47 → 21.51 |
| BMP 48 MP | 58.52 → 47.87 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51997875555) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.8, 1.3.7, 1.3.7, 1.3.8 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.7 sum (ms) | 1.3.8 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1582.02 | 1270.03 | -19.7% | -11.9% |
| 96 px | 10 | 713.18 | 626.54 | -12.1% | -2.8% |
| 128 px | 10 | 678.69 | 598.60 | -11.8% | +1.5% |
| 256 px | 10 | 669.98 | 593.65 | -11.4% | -3.3% |
| 512 px | 10 | 710.93 | 610.40 | -14.1% | +6.5% |
| 1024 px | 10 | 798.70 | 664.55 | -16.8% | -3.6% |
| All thumbnails | 50 | 3571.48 | 3093.74 | -13.4% | -0.4% |

Maximum individual process peak RSS in execution order (MiB) was 381.7, 383.0, 381.9, 381.7. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.7 → 1.3.8 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.63 → 0.49 | 29.40 → 23.71 | 23.60 → 22.58 | 25.09 → 23.99 | 42.02 → 41.33 | 78.07 → 74.41 |
| JPEG 24 MP progressive | 170.68 → 156.01 | — | — | — | — | — |
| JPEG 48 MP baseline | 123.37 → 128.64 | — | — | — | — | — |
| PNG 4 MP RGB | 0.14 → 0.14 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.97 → 0.81 | 82.95 → 76.59 | 77.76 → 71.19 | 76.79 → 75.44 | 85.60 → 69.09 | 103.40 → 67.38 |
| WebP 4 MP lossless | 0.17 → 0.16 | — | — | — | — | — |
| WebP 12 MP lossy | 0.22 → 0.20 | 87.99 → 111.54 | 95.72 → 103.48 | 87.61 → 100.48 | 95.98 → 114.83 | 94.90 → 113.60 |
| HEIC 12 MP 8-bit | 0.16 → 0.12 | 228.88 → 142.06 | 183.40 → 134.37 | 183.66 → 128.07 | 182.91 → 115.76 | 178.92 → 119.20 |
| HEIC 48 MP 10-bit | 574.36 → 337.82 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.17 → 0.12 | 135.72 → 131.69 | 149.76 → 131.83 | 139.91 → 131.23 | 146.71 → 129.74 | 149.37 → 129.04 |
| AVIF 12 MP 10-bit | 0.19 → 0.21 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.16 → 0.16 | 128.94 → 122.06 | 131.50 → 115.96 | 135.80 → 111.76 | 134.68 → 109.49 | 147.18 → 116.95 |
| JPEG XL 24 MP lossless | 631.01 → 565.40 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.56 → 0.87 | 0.60 → 0.94 | 1.31 → 1.24 | 1.62 → 4.20 | 0.38 → 0.72 |
| Animated WebP 1080p | — | 5.31 → 4.88 | 4.47 → 4.94 | 4.91 → 5.56 | 6.12 → 7.60 | 9.21 → 10.82 |
| APNG 1080p | — | 5.57 → 5.90 | 5.32 → 5.59 | 5.49 → 6.09 | 6.94 → 6.80 | 7.97 → 9.17 |
| BMP 12 MP | 17.05 → 14.91 | 7.87 → 7.23 | 6.56 → 7.71 | 9.41 → 9.79 | 8.36 → 11.55 | 29.30 → 23.26 |
| BMP 48 MP | 62.74 → 64.84 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.

## Second Apple silicon host • macOS 15

The [macOS 15 build](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51997875583) passed 190 tests in addition to the main matrix. The shipping package uses the macOS 26 build targeting macOS 15. These runs on a separate VM are kept separate from that build’s results. The same CPU name can describe hosts with different system load, memory pressure and compiler versions.

| Platform | Runs per version | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS Apple silicon (arm64) | 4 | 20,301.3 → 20,170.0 (-0.65%) | 27,681.7 → 25,351.8 (-8.42%) | 94,756.8 → 89,124.7 (-5.94%) | 24,415.1 → 23,912.9 (-2.06%) |

### Selected CPV-2 timings on Apple silicon

The table uses the mean of the reported per-run medians and p95 values for each CPV-2 case on Apple M1 (Virtual). Each version has 4 runs. A negative time change means less time. The two run orders and all other cases appear below.

| Input | 1.3.7 ms | 1.3.8 ms | Time change | p95 ms, 1.3.7 → 1.3.8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 50.44 | 56.44 | +11.9% | 68.39 → 64.39 |
| JPEG 24 MP progressive | 151.26 | 153.81 | +1.7% | 192.01 → 162.35 |
| JPEG 48 MP baseline | 125.22 | 125.83 | +0.5% | 170.66 → 139.10 |
| PNG 4 MP RGB | 8.37 | 8.93 | +6.7% | 9.09 → 12.08 |
| PNG 12 MP RGBA | 73.01 | 75.01 | +2.7% | 75.05 → 81.27 |
| WebP 4 MP lossless | 2.61 | 2.94 | +12.3% | 3.48 → 3.68 |
| WebP 12 MP lossy | 94.67 | 107.36 | +13.4% | 106.22 → 116.18 |
| JPEG 256 px | 20.40 | 20.84 | +2.2% | 21.40 → 22.98 |
| PNG 256 px | 57.61 | 65.16 | +13.1% | 65.92 → 76.67 |
| WebP 256 px | 97.81 | 111.24 | +13.7% | 109.06 → 124.88 |
| HEIC 256 px | 143.07 | 128.93 | -9.9% | 151.49 → 147.62 |
| AVIF 256 px | 152.79 | 149.67 | -2.0% | 162.58 → 156.25 |
| JPEG XL 256 px | 134.50 | 147.78 | +9.9% | 151.16 → 164.44 |
| GIF 256 px | 1.21 | 1.17 | -3.3% | 1.75 → 1.47 |
| Animated WebP 256 px | 5.01 | 5.42 | +8.1% | 5.79 → 7.41 |
| APNG 256 px | 5.88 | 7.59 | +29.1% | 7.03 → 8.64 |
| BMP 256 px | 3.68 | 5.08 | +38.0% | 4.14 → 6.06 |
| GIF 800 x 600 | 2.97 | 3.60 | +21.0% | 3.35 → 4.65 |
| Animated WebP 1080p | 16.86 | 17.65 | +4.7% | 18.90 → 21.71 |
| APNG 1080p | 31.87 | 29.97 | -5.9% | 37.62 → 34.74 |

### HEIC, AVIF and PNG thumbnails from files on Apple silicon

The 12 MP HEIC (8-bit), 4 MP AVIF (8-bit) and 12 MP PNG (RGBA) files went through the thumbnail function used by Quick Look. The table combines both run orders. Each cell shows milliseconds for 1.3.7 → 1.3.8 and the relative time change. The first request at each size runs in a process that has already opened the photo. The two right columns average the per-run medians and p95 values from nine additional requests at 256 px and five at each other size. All fifty thumbnail outputs from the ten-file test set matched byte for byte across versions in both orders.

| Format and edge | First request | Repeat median | Repeat p95 |
| --- | ---: | ---: | ---: |
| HEIC 96 px | 147.77 → 108.51 (-26.6%) | 151.28 → 115.07 (-23.9%) | 172.81 → 122.99 (-28.8%) |
| HEIC 128 px | 147.93 → 107.40 (-27.4%) | 162.18 → 121.83 (-24.9%) | 179.26 → 131.53 (-26.6%) |
| HEIC 256 px | 141.37 → 122.72 (-13.2%) | 156.39 → 118.61 (-24.2%) | 178.73 → 139.27 (-22.1%) |
| HEIC 512 px | 153.96 → 112.17 (-27.1%) | 156.23 → 115.05 (-26.4%) | 171.29 → 121.26 (-29.2%) |
| HEIC 1024 px | 143.58 → 115.98 (-19.2%) | 160.52 → 120.37 (-25.0%) | 167.55 → 149.07 (-11.0%) |
| AVIF 96 px | 146.32 → 135.12 (-7.7%) | 138.93 → 130.68 (-5.9%) | 150.63 → 142.30 (-5.5%) |
| AVIF 128 px | 149.16 → 149.14 (-0.0%) | 138.72 → 132.41 (-4.5%) | 155.41 → 144.08 (-7.3%) |
| AVIF 256 px | 137.25 → 135.81 (-1.0%) | 137.76 → 127.99 (-7.1%) | 144.21 → 156.00 (+8.2%) |
| AVIF 512 px | 146.90 → 175.02 (+19.1%) | 141.57 → 128.96 (-8.9%) | 150.03 → 152.80 (+1.8%) |
| AVIF 1024 px | 147.30 → 135.07 (-8.3%) | 153.93 → 131.29 (-14.7%) | 163.80 → 134.22 (-18.1%) |
| PNG 96 px | 55.41 → 59.32 (+7.1%) | 57.39 → 53.73 (-6.4%) | 60.58 → 58.31 (-3.8%) |
| PNG 128 px | 57.70 → 57.14 (-1.0%) | 57.53 → 55.30 (-3.9%) | 64.56 → 66.03 (+2.3%) |
| PNG 256 px | 60.91 → 53.65 (-11.9%) | 56.64 → 52.34 (-7.6%) | 62.97 → 64.47 (+2.4%) |
| PNG 512 px | 61.48 → 54.15 (-11.9%) | 55.53 → 52.42 (-5.6%) | 63.81 → 55.53 (-13.0%) |
| PNG 1024 px | 70.71 → 56.83 (-19.6%) | 72.02 → 53.59 (-25.6%) | 81.12 → 58.66 (-27.7%) |

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51997875583) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.7, 1.3.8, 1.3.8, 1.3.7 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.7 sum (ms) | 1.3.8 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1407.94 | 1315.72 | -6.5% | -9.1% |
| 96 px | 10 | 622.86 | 548.14 | -12.0% | -12.0% |
| 128 px | 10 | 603.55 | 548.78 | -9.1% | -10.5% |
| 256 px | 10 | 626.86 | 537.74 | -14.2% | -8.6% |
| 512 px | 10 | 626.30 | 575.05 | -8.2% | -6.9% |
| 1024 px | 10 | 729.19 | 631.94 | -13.3% | -12.7% |
| All thumbnails | 50 | 3208.77 | 2841.65 | -11.4% | -10.2% |

Maximum individual process peak RSS in execution order (MiB) was 384.1, 385.0, 384.4, 384.2. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.7 → 1.3.8 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.58 → 0.54 | 21.85 → 23.27 | 24.41 → 21.70 | 19.20 → 19.60 | 35.05 → 30.42 | 67.91 → 60.49 |
| JPEG 24 MP progressive | 145.37 → 142.63 | — | — | — | — | — |
| JPEG 48 MP baseline | 96.87 → 104.91 | — | — | — | — | — |
| PNG 4 MP RGB | 0.08 → 0.08 | — | — | — | — | — |
| PNG 12 MP RGBA | 1.00 → 0.74 | 56.78 → 52.96 | 55.26 → 53.73 | 55.15 → 52.29 | 56.04 → 49.41 | 71.00 → 51.71 |
| WebP 4 MP lossless | 0.21 → 0.19 | — | — | — | — | — |
| WebP 12 MP lossy | 0.23 → 0.18 | 92.95 → 89.49 | 87.79 → 89.00 | 96.10 → 89.55 | 89.40 → 94.16 | 96.44 → 96.23 |
| HEIC 12 MP 8-bit | 0.08 → 0.10 | 128.68 → 103.59 | 152.07 → 112.84 | 149.43 → 114.05 | 139.69 → 113.81 | 153.85 → 120.54 |
| HEIC 48 MP 10-bit | 499.30 → 372.71 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.09 → 0.09 | 138.15 → 131.46 | 129.96 → 124.46 | 132.56 → 126.23 | 141.64 → 124.16 | 163.05 → 126.01 |
| AVIF 12 MP 10-bit | 0.19 → 0.17 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.17 → 0.13 | 160.31 → 123.60 | 130.99 → 125.37 | 150.06 → 111.83 | 134.19 → 134.54 | 131.22 → 133.54 |
| JPEG XL 24 MP lossless | 548.74 → 605.90 | — | — | — | — | — |
| GIF 800 x 600 | — | 1.22 → 0.57 | 1.54 → 0.95 | 1.93 → 1.56 | 2.35 → 2.46 | 0.55 → 0.42 |
| Animated WebP 1080p | — | 8.87 → 7.77 | 6.65 → 6.29 | 7.56 → 7.18 | 9.92 → 8.12 | 11.95 → 10.73 |
| APNG 1080p | — | 6.62 → 6.69 | 6.95 → 7.03 | 6.47 → 6.85 | 9.33 → 9.43 | 11.91 → 11.42 |
| BMP 12 MP | 20.25 → 18.99 | 7.44 → 8.73 | 7.94 → 7.41 | 8.40 → 8.60 | 8.68 → 8.57 | 21.31 → 20.84 |
| BMP 48 MP | 94.78 → 68.34 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51997875583) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.8, 1.3.7, 1.3.7, 1.3.8 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.7 sum (ms) | 1.3.8 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1436.51 | 1301.75 | -9.4% | +0.9% |
| 96 px | 10 | 655.91 | 588.17 | -10.3% | -5.4% |
| 128 px | 10 | 679.55 | 602.79 | -11.3% | -5.9% |
| 256 px | 10 | 660.50 | 594.16 | -10.0% | -5.4% |
| 512 px | 10 | 688.91 | 601.05 | -12.8% | -6.0% |
| 1024 px | 10 | 764.00 | 665.48 | -12.9% | -8.4% |
| All thumbnails | 50 | 3448.87 | 3051.65 | -11.5% | -6.2% |

Maximum individual process peak RSS in execution order (MiB) was 384.5, 383.8, 383.8, 384.8. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.7 → 1.3.8 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.51 → 0.63 | 21.61 → 19.92 | 21.79 → 20.10 | 21.65 → 25.84 | 33.38 → 35.84 | 69.00 → 65.59 |
| JPEG 24 MP progressive | 181.58 → 160.69 | — | — | — | — | — |
| JPEG 48 MP baseline | 116.18 → 98.83 | — | — | — | — | — |
| PNG 4 MP RGB | 0.09 → 0.09 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.95 → 0.73 | 58.00 → 54.50 | 59.80 → 56.88 | 58.13 → 52.40 | 55.02 → 55.42 | 73.05 → 55.46 |
| WebP 4 MP lossless | 0.17 → 0.18 | — | — | — | — | — |
| WebP 12 MP lossy | 0.27 → 0.23 | 118.76 → 112.22 | 118.51 → 109.43 | 125.83 → 116.44 | 125.53 → 108.40 | 138.80 → 112.55 |
| HEIC 12 MP 8-bit | 0.07 → 0.12 | 173.87 → 126.56 | 172.28 → 130.81 | 163.36 → 123.17 | 172.78 → 116.28 | 167.19 → 120.20 |
| HEIC 48 MP 10-bit | 517.04 → 414.85 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.08 → 0.09 | 139.70 → 129.90 | 147.48 → 140.35 | 142.97 → 129.76 | 141.50 → 133.76 | 144.82 → 136.57 |
| AVIF 12 MP 10-bit | 0.17 → 0.18 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.14 → 0.16 | 124.39 → 125.21 | 139.90 → 125.40 | 127.05 → 125.81 | 135.03 → 126.48 | 133.46 → 136.78 |
| JPEG XL 24 MP lossless | 540.74 → 547.03 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.69 → 0.68 | 0.72 → 0.74 | 1.16 → 1.11 | 1.60 → 1.74 | 0.47 → 0.47 |
| Animated WebP 1080p | — | 6.28 → 6.10 | 6.04 → 6.22 | 6.66 → 6.21 | 7.74 → 7.54 | 9.29 → 9.01 |
| APNG 1080p | — | 6.28 → 6.40 | 6.33 → 6.40 | 6.39 → 6.08 | 8.12 → 7.65 | 10.07 → 10.15 |
| BMP 12 MP | 15.96 → 15.90 | 6.34 → 6.69 | 6.70 → 6.45 | 7.30 → 7.34 | 8.21 → 7.94 | 17.86 → 18.70 |
| BMP 48 MP | 62.55 → 62.06 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.3.8) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52001177675)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files matched. The Windows updater selected the corresponding setup file for each architecture from 1.3.7 and skipped the update from 1.3.8.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.3.8-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.8/ClassicPhotoViewer-1.3.8-Windows-ARM64-source.zip) | 1703480 | `7677154cc0c89cea502855bbf4bfd973bad15c339d77d77521728197dcb862fd` |
| [ClassicPhotoViewer-1.3.8-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.8/ClassicPhotoViewer-1.3.8-Windows-x64-AMD64-source.zip) | 1705650 | `91826be23ce2f0a20833e387ccf3d86c29281800cf7793fbbde09418b7bfc5be` |
| [ClassicPhotoViewer-1.3.8-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.8/ClassicPhotoViewer-1.3.8-macOS-Apple-silicon-arm64-source.zip) | 1547840 | `99ba80055a9cf9fe372254c786c5ed4e6ec2e9f5585b7d33dfcb98079b60833d` |
| [ClassicPhotoViewer-1.3.8-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.8/ClassicPhotoViewer-1.3.8-macOS-Apple-silicon-arm64.pkg) | 5963639 | `939fe580113eea1696b0ad7d87ba10683df035fca2199499703f53dafe7cd710` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.8/ClassicPhotoViewerSetup-arm64.exe) | 12570112 | `97ba8c460e182328f52598875eb1dee47c39408a1b8c43f328a265f0c7ab670a` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.8/ClassicPhotoViewerSetup.exe) | 13493760 | `b2320752acee02292801e4202716f706d6e737145349e2d2f257d87e314ca272` |
