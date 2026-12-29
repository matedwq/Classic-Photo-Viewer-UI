# Stage 64 · Classic Photo Viewer UI 1.5.9

[Download 1.5.9](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.5.9) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage64-1.5.9) · [Roadmap](ROADMAP_AFTER_1.5.0.md) · [Build instructions](RELEASE_1.5.9_README.md#build-the-self-contained-source)

Classic Photo Viewer UI 1.5.9 targets Windows x64 (AMD64), Windows ARM64 and macOS 15 or later on Apple silicon (arm64). All viewer, decoder, thumbnail and benchmark changes use original native C++23. The default CPV-2 benchmark, optional CPV-3 suite and scoring rules are unchanged.

## Findings

* **macOS 15 frame deadlines.** The extended 1,152-transition comparison reduced the 99th percentile of frame lateness from 24.71 to 2.19 ms. Delays above 5 ms fell from 29 to 7. In a separate 144-transition run of the shipping build, median lateness fell from 0.629 to 0.415 ms. The same short check on macOS 26 went from 0.398 to 0.422 ms. All measured sequences kept their original frame indices and image fingerprints.
* **macOS 15 file thumbnails.** The ten-input qualification set went from 379.17 to 363.35 ms for first requests at 256 px and from 11.29 to 10.75 ms for repeats. Across the five sizes first requests took 4.8% less time and repeats took 4.3% more. A separate four-file Quick Look test that fits the cache went from 170.02 to 1.62 ms per repeated round on macOS 15, and 146.35 to 0.85 ms on macOS 26. The gains on this working set do not predict the time for a new folder.
* **Throughput.** CPV-2 Overall changed by +0.8% on Windows AMD64 and −0.3% on Windows ARM64 in the final build. Across eight pairs on each Mac generation, Overall changed by +3.18% on macOS 15 and +0.84% on macOS 26. Synthetic thumbnail and animation scores fell 3.07% and 1.14% on macOS 15, and 9.96% and 0.72% on macOS 26. CPV-2 times fresh in-memory decoder work. The file cache and window presentation are outside that measurement.
* **Compatibility.** The previous scientific and texture set gained two FITS files and one DICOM file, preserving all existing output fingerprints. Of 145 additional real inputs and pairs, 90 now produce all six outputs. The public compatibility replay confirmed 2,647 recorded outcomes. It could not verify 89 RAW originals.
* **Qualification.** All 1,276 registered tests ran without errors or skips. The Windows and macOS binaries retain their architecture labels. The three source packages were rebuilt independently. The two Windows installers and both macOS package builds were checked against their component binaries. The macOS 15 build supplies the public package.

## What changed

### Playback and thumbnails

* On macOS 15, [AppKit presentation](../ports/macos-arm64/main.cpp) can put a prepared SDR frame directly on the image layer. At 1∶1 it uses source pixels. When fitting a frame it uses the existing high-quality scaler under the existing memory limits. Rotation, HDR and unsupported geometry keep the regular drawing path. Frame deadlines and the source sequence remain unchanged.
* [Quick Look](../ports/macos-arm64/media.hpp) can retain up to four eligible results in the same 16 MiB total payload budget. A hit requires the same requested edge, input length and every byte of the file, including metadata. Reading and checking the input is timed. A hit returns the previous native bitmap without re-encoding or resizing. Files that do not fit use the ordinary decoding path.
* [GIF playback](../src/gif_playback.cpp) combines adjacent changed spans before expanding their palette indices. On Apple silicon, [GIF](../src/gif.cpp) and [animated WebP](../src/webp_animation.cpp) can use the machine’s decode capacity within the frame and scratch limits. [HEIF and AVIF thumbnails](../src/thumbnail_decode.cpp) use the available core budget for in-process requests and retain the shell queue limits.

### Textures, scientific images and microscopy

* [Texture decoding](../src/texture.inc) reuses identical compressed blocks within the same decode. KTX2 can identify direct ASTC data through its data format descriptor when the Vulkan format is undefined. [DDS](../src/extra_formats.cpp) distinguishes the associated alpha of DXT2 and DXT4 from straight alpha. Existing Basis and KTX2 routes remain profile-dependent.
* [FITS](../src/scientific_volume.inc) skips the per-group parameter words for random groups. The [plane renderer](../src/scientific.cpp) shares immutable transfer tables and parallelises sufficiently large rows for full and reduced images. This covers FITS, XISF and supported microscope data including CZI and ND2. [TIFF](../src/tiff.cpp) recognises namespaced OME metadata and padded Aperio slide descriptions.
* [Leica LIF](../src/scientific_stacks.inc) locates referenced memory blocks and reads uncompressed acquisition planes on demand. Channels can be browsed separately. Image Cytometry Standard covers raw and gzip samples in single-file ICS and local ICS/IDS pairs. The [pair reader](../src/scientific_pair.hpp) resolves a sibling with the same stem. It ignores paths supplied by the file. Selecting either half needs its partner for paired layouts. An isolated stream without the partner cannot generate a paired thumbnail.
* [DICOM](../src/scientific_dicom.inc) adds selected single-channel predictive lossless JPEG frames under transfer syntaxes .57 and .70. [JPEG-LS](../src/jpeg_ls.inc) accepts selected component mapping tables. These are viewing functions only. The software is unsuitable for clinical diagnosis.
* [PGF](../src/scientific_pgf.inc) decodes selected grayscale and RGB pyramids, stopping at the needed resolution for thumbnails. [NITF 2.0, 2.1 and NSIF 1.0](../src/scientific_nitf.inc) support selected raster image segments. The viewer recognises explicit channel labels, block masks and palettes. [WSQ](../src/scientific_wsq.inc) reconstructs grayscale images using the odd-length symmetric transform. There is no biometric matching.
* The registry now has **257 extensions**, adding `.lif`, `.ics`, `.ids`, `.pgf`, `.ntf`, `.nitf` and `.wsq`. These names do not imply every profile or a stand-alone thumbnail for sidecars. [Native stage tests](../tests/stage64_tests.cpp) exercise full images, thumbnails, selected plane values, mapping tables and malformed input.

## Camera timings

The [paired camera job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52562606013) tests the six [Kodak K25 captures](stage60-colour.json) and [26 additional RAW files](stage60-camera-inputs.jsonl). The latter cover nine formats using copies verified by size and SHA-256 against the [1.5.4 ledger](stage59-cameras.csv). This is the same 26-file set as in the 1.5.8 timing report. The measurements compare the two versions running on the same machine with the same samples. Absolute times from different jobs can vary with the host.

The camera probe runs A B B A B A A B on each file. Each value is the geometric mean of per-file medians, in ms. Lower values are faster. File transfer, loading the file into memory and output hashing are excluded. The thumbnail request uses a 256 px bound and precedes full display.

| System | K25 open | K25 thumbnail | Other RAW open | Other RAW thumbnail |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 1.702 → 1.683 (-1.1%) | 2.451 → 2.549 (+4.0%) | 237.821 → 238.902 (+0.5%) | 16.124 → 16.142 (+0.1%) |
| Windows ARM64 | 2.438 → 2.445 (+0.3%) | 3.200 → 3.198 (-0.1%) | 164.509 → 164.752 (+0.1%) | 19.193 → 19.282 (+0.5%) |
| macOS 15 arm64 | 1.390 → 1.347 (-3.1%) | 1.839 → 1.930 (+4.9%) | 197.586 → 199.139 (+0.8%) | 15.073 → 15.376 (+2.0%) |
| macOS 26 arm64 | 1.375 → 1.371 (-0.2%) | 1.883 → 1.821 (-3.3%) | 171.936 → 171.073 (-0.5%) | 13.522 → 13.627 (+0.8%) |

All 26 sensor hashes agreed with the saved sensor buffers on all hosts. Within each comparison both versions produced the same display and thumbnail fingerprints. The six K25 captures matched the calibrated 1.5.8 reference for both versions. The [time and digest records](stage64-camera-timings.json) include the individual measurements.

## New real-file coverage

The [public image ledger](stage64-images.jsonl) records the source, byte count and SHA-256 for each input, including both halves of the four pairs. Each result lists the display and 96, 128, 256, 512 and 1,024 px thumbnails in that order. A dash means no bitmap. The [same native probe](../tools/stage42_replay.cpp) ran on local AMD64 with 1.5.8 and 1.5.9 and compared memory and stream outputs. The paired rows use the header and payload joined in memory. The URLs identify test material and are not required at runtime.

| Input | Files or pairs | Display and five thumbnails in 1.5.8 | Display and five thumbnails in 1.5.9 |
| --- | ---: | ---: | ---: |
| Leica LIF | 3 | 0 | 3 |
| ICS + IDS | 4 | 0 | 4 |
| PGF | 1 | 0 | 1 |
| WSQ | 2 | 0 | 2 |
| NITF 2.0 | 24 | 0 | 13 |
| NITF 2.1 | 91 | 0 | 54 |
| NSIF 1.0 | 20 | 0 | 13 |
| **Total** | **145** | **0** | **90** |

The 55 remaining NITF and NSIF files include 14 without image segments. In the other 41 the first segment codes were C8 (23), C1 (7), C3 (5), NC (2), M4 (2), I1 (1) and M3 (1). A code identifies the first segment and does not establish the reason for every failure. These cases remain visible in the ledger. The NSIF samples check signature detection. The unrelated .nsf extension is not registered.

### Independent image comparisons

* For 61 eight-bit NITF/NSIF first images a separate lab comparison used GDAL 3.10.3 samples. It applied palette lookup, selected the first plane for unlabeled multispectral data, converted YCbCr, scaled seven valid bits and mapped one grayscale ICC curve (gamma 461/256) to sRGB where applicable. **57 matched exactly**. Three had a maximum channel delta of one unit and one JPEG segment had a maximum delta of three. Four encodings of the same indexed image produced identical full-size pixels, whether the colour table was in the NITF header alone or duplicated in JP2.
* The two halves of each real ICS pair were opened separately with the viewer’s resolver. Both produced identical joined bytes. The 20 planes across those four inputs decoded at full size and at 96 and 256 px. These are file-path tests, not anonymous shell stream results.
* The real 538 × 358 PGF matched all 577,812 BGR channel values of an independent lab decode. A separate [generated PGF set](stage64-pgf-checks.csv) includes 120 grayscale and RGB files with varying sizes, quality and pyramid depth from two reference binary versions. All 120 matched the reference BGR values and produced five thumbnails. These files are excluded from the real-file counts. The implementation follows the [format description](https://libpgf.org/wp-content/uploads/2023/03/PGF_Details.pdf) and [wavelet paper](https://libpgf.org/wp-content/uploads/2023/03/PGF_stamm_wscg02.pdf).
* Against the [published WSQ reference image](https://raw.githubusercontent.com/mhshams/jnbis/4905b61a9be466bbaf16bcff5cbde82e7095531b/src/test/resources/samples/wsq/sample.png), 338,980 of 338,990 grayscale samples matched exactly. The other ten differed by one level. The reference PNG SHA-256 is `05e1561ac0b244a0f31675949f4553d6d760c8bafbaf136256bb3d7cf970c021`. The [WSQ specification](https://fbibiospecs.fbi.gov/file-repository/wsq_gray-scale_specification_version_3_1_final.pdf) describes more filter arrangements. The reader has no WSQ certification.

Independent binaries were used only as external test references. The application, plugins, installers, exported code and native tests do not include or call these codecs. The small real PGF, LIF, ICS and WSQ sets do not establish universal support.

## Existing scientific and texture samples

The public [texture](../tests/p63_texture_corpus.jsonl), [scientific](../tests/p66_scientific_corpus.jsonl), [XISF](stage43-xisf.jsonl) and [legacy](../tests/p64_legacy_corpus.jsonl) manifests identify the inputs. The [change list](stage64-scientific-changes.csv) includes differences in dimensions or BGRA fingerprints at all six output sizes. The table counts bitmaps, including any partial results. Failure to display does not establish a corrupt input.

| Family | Files | Full 1.5.8 → 1.5.9 | 96 px | 256 px | Changed files |
| --- | ---: | ---: | ---: | ---: | ---: |
| astc | 100 | 83 → 83 | 83 → 83 | 83 → 83 | 0 |
| basis | 87 | 52 → 52 | 52 → 52 | 52 → 52 | 0 |
| czi | 4 | 4 → 4 | 4 → 4 | 4 → 4 | 0 |
| dcm | 147 | 113 → 114 | 113 → 114 | 113 → 114 | 1 |
| dds | 115 | 112 → 112 | 112 → 112 | 112 → 112 | 0 |
| fits | 154 | 109 → 111 | 109 → 111 | 109 → 111 | 2 |
| jls | 29 | 23 → 23 | 23 → 23 | 23 → 23 | 0 |
| ktx | 104 | 104 → 104 | 104 → 104 | 104 → 104 | 0 |
| ktx2 | 104 | 93 → 93 | 93 → 93 | 93 → 93 | 0 |
| map | 19 | 2 → 2 | 2 → 2 | 2 → 2 | 0 |
| nii | 10 | 10 → 10 | 10 → 10 | 10 → 10 | 0 |
| nii.gz | 100 | 100 → 100 | 100 → 100 | 100 → 100 | 0 |
| nrrd | 15 | 15 → 15 | 15 → 15 | 15 → 15 | 0 |
| ome.tif | 1 | 1 → 1 | 1 → 1 | 1 → 1 | 0 |
| ome.tiff | 3 | 3 → 3 | 3 → 3 | 3 → 3 | 0 |
| svs | 3 | 2 → 2 | 2 → 2 | 2 → 2 | 0 |
| xisf | 198 | 187 → 187 | 186 → 186 | 186 → 186 | 0 |
| **Total** | 1,193 | 1,013 → 1,016 | 1,012 → 1,015 | 1,012 → 1,015 | 3 |

Two FITS random-group inputs from Astropy and the FO-DICOM GH184 lossless JPEG example now display and generate five thumbnails each. No previously displayed output in these 1,193 comparisons changed dimensions or BGRA fingerprint.

## File timing on local AMD64

The [paired measurements](stage64-paired-images.jsonl) cover selected files from the scientific and texture sets. Each row stores pairs of full display and 256 px streamed thumbnail times in microseconds. In each family the eligible inputs were sorted by pixel count and SHA-256 and sampled at the quarter, half and three-quarter positions, omitting duplicate selections. A control had to display at all six sizes in 1.5.8, have 0.38–17 MP and use fewer than 40 million bytes. Only the families in the table were timed.

The [replay tool](../tools/stage42_replay.cpp) ran as a new process each time, in ABBA BAAB, BAAB ABBA and ABBA BAAB order per file. Input reads are outside the timer. The timed operations include computing a fingerprint. All six pixel fingerprints and dimensions matched. Values are geometric means of per-file medians, in milliseconds. A small sample does not predict a folder-wide gain.

| Family | Files | Full 1.5.8 → 1.5.9 | Thumbnail 1.5.8 → 1.5.9 |
| --- | ---: | ---: | ---: |
| BASIS | 3 | 15.202 → 16.352 (+7.6%) | 9.701 → 9.800 (+1.0%) |
| CZI | 2 | 23.503 → 19.289 (-17.9%) | 25.315 → 25.274 (-0.2%) |
| DICOM | 3 | 45.015 → 52.605 (+16.9%) | 40.263 → 48.586 (+20.7%) |
| DDS | 3 | 12.432 → 11.695 (-5.9%) | 0.738 → 0.697 (-5.6%) |
| FITS | 3 | 12.045 → 12.208 (+1.4%) | 4.886 → 4.407 (-9.8%) |
| KTX | 3 | 14.802 → 13.721 (-7.3%) | 1.033 → 1.243 (+20.3%) |
| KTX2 | 3 | 24.012 → 21.123 (-12.0%) | 8.431 → 7.998 (-5.1%) |
| XISF | 3 | 34.758 → 32.080 (-7.7%) | 18.947 → 20.856 (+10.1%) |

The local results vary by input. CZI, DDS, KTX2 and XISF opened faster on this selection. The three DICOM files took 16.9% longer to open and 20.7% longer for a 256 px thumbnail. Two of the three DICOM inputs regressed and one improved. Basis display and KTX and XISF thumbnails were also slower. The sample is too small to extrapolate to all files of a format.

### Limits and investigation

* These are bounded subsets. NITF does not implement the complete military or geospatial specification. The viewer renders selected raster segments, ignores overlays and does not interpret mission metadata. Some compressed blocks, palettes, masks and multiband layouts are unsupported. PGF is limited to selected 8-bit, non-ROI grayscale and RGB files. LIF must have a supported memory layout. Proprietary compression, external scientific storage, unusual axes and some microscopy stacks remain unsupported. Image Cytometry Standard refers to microscopy data. Calendar files that also use `.ics` do not contain this raster format.
* Coverage varies by texture format, compression mode, transform, extent and container. Raw ASTC blocks without trustworthy dimensions, extended Basis encodings, unusual DDS layouts and some KTX2 descriptors still fail. The DICOM and JPEG-LS readers do not cover every transfer syntax, mapping or component arrangement. Some older planar and compressed image formats still need original test data. Existing limitations in [1.5.8](STAGE_63.md) still apply outside these changes.
* **JPEG AI** is a separate coding system from AVIF and JPEG XL. The investigation checked [core coding](https://www.itu.int/rec/T-REC-T.840.1), [profiles](https://www.itu.int/rec/T-REC-T.840.2), [conformance](https://www.itu.int/rec/T-REC-T.840.4), the [reference listing](https://jpeg.org/jpegai/software.html) and the [ISO/IEC 6048-4 conformance data](https://standards.iso.org/iso-iec/6048/-4/ed-1/en/). The published reference software is separate from implementation and distribution rights for all models and patents. No implementation rights are inferred here. The public data archive had 64,839,218 bytes and SHA-256 `9a335ef575424a38435b6a66ce28ed9b4446e0e68055c4c19cfc2ba6e92c0d54`. All [36 unmodified .jai inputs](stage64-jpeg-ai.jsonl) were rejected for full display and all five thumbnail sizes on both versions. There were twelve each in the base, high and simple sets. No JPEG AI code, model or test payload is included.
* **ECW and MrSID** remain unsupported. Three [ECW](https://download.osgeo.org/gdal/data/ecw/) and four [MrSID](https://download.osgeo.org/gdal/data/mrsid/) controls are recorded separately in the [ledger](stage64-images.jsonl). None produced an image or thumbnail. The documented [ECW SDK](https://gdal.org/en/stable/drivers/raster/ecw.html) and [MrSID SDK](https://gdal.org/en/stable/drivers/raster/mrsid.html) have their own licensing requirements. No SDK was integrated. These controls and the JPEG AI inputs are excluded from the positive counts.

## Interleaved Quick Look requests

The [native file test](../tools/stage64_scrub.cpp) calls the Quick Look provider’s thumbnail function directly, without the Finder or OS thumbnail cache. Four generated inputs fit the byte budget together. Each process visits the four files nine times at 256 px, then changes the requested edge. The timer includes file access, comparison and returning the bitmap. Input generation, pixel verification and file creation are outside the timer. This is a repeated folder workload. The first visit and unrelated first-file measurements are separate.

Four processes per version ran in the order ABBA BAAB, with A denoting 1.5.8. Times in milliseconds are medians of the process medians. A round comprises all four visits. The hash for each input matched across versions and the in-process checks compared the pixel buffers byte for byte.

| macOS | File | First 1.5.8 | First 1.5.9 | Repeat 1.5.8 | Repeat 1.5.9 | Repeat time |
|---|---|---:|---:|---:|---:|---:|
| 15.8.3 | JPEG 12 MP | 19.545 | 17.912 | 22.054 | 0.451 | -98.0% |
| 15.8.3 | PNG 4 MP RGB | 5.267 | 4.965 | 4.695 | 0.086 | -98.2% |
| 15.8.3 | PNG 12 MP RGBA | 41.006 | 37.230 | 41.949 | 0.829 | -98.0% |
| 15.8.3 | WebP 12 MP | 99.745 | 94.398 | 98.785 | 0.220 | -99.8% |
| 15.8.3 | **Four files** | 165.030 | 154.418 | 170.015 | 1.623 | -99.0% |
| 26.7.3 | JPEG 12 MP | 22.405 | 17.597 | 20.636 | 0.250 | -98.8% |
| 26.7.3 | PNG 4 MP RGB | 5.686 | 3.978 | 4.328 | 0.049 | -98.9% |
| 26.7.3 | PNG 12 MP RGBA | 35.885 | 31.815 | 38.781 | 0.418 | -98.9% |
| 26.7.3 | WebP 12 MP | 81.782 | 74.722 | 80.351 | 0.128 | -99.8% |
| 26.7.3 | **Four files** | 148.408 | 128.134 | 146.351 | 0.852 | -99.4% |

### Extended presentation check on macOS 15

A [separate timing job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52558034914) used the same playback code and AppKit entry point on a separate macOS 15.8.3 runner (Apple M1 (Virtual)). It started 16 processes per version in four blocks of A B B A B A A B. Each process ran two loops of each animation. All 1,152 transitions per version matched the index and pixel CRC of the original check. No frame changed early. The table keeps the two measurements separate. Each format has 384 observations per build. The last column counts process pairs where the median delay was lower in 1.5.9.

| Animation | Median lateness ms | p95 ms | p99 ms | Over 5 ms | Lower medians out of 16 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF | 0.117 → 0.095 | 1.934 → 0.778 | 80.874 → 2.167 | 13 → 1 | 8 |
| Animated WebP | 0.123 → 0.128 | 1.645 → 1.175 | 18.524 → 3.592 | 10 → 3 | 7 |
| APNG | 0.123 → 0.115 | 1.181 → 1.326 | 8.722 → 3.234 | 6 → 3 | 10 |
| **Combined** | 0.120 → 0.112 | 1.608 → 1.168 | 24.709 → 2.187 | 29 → 7 | 9 |

## Documents and drawings

The [public manifest](stage53-documents.jsonl) pins the source URLs, lengths and SHA-256 digests. The local AMD64 build read each source again and compared the results with those recorded for 1.5.8. For every available first page and thumbnail the [native probe](../tools/stage42_replay.cpp) records the dimensions and a fingerprint of all BGRA bytes. At 96, 128, 256, 512 and 1,024 pixels the in-memory and streamed thumbnail paths must agree byte for byte. A changed output means a different size or fingerprint at one or more sizes.

| Format | Files | First image 1.5.8 → 1.5.9 | All five thumbnails | Changed files | Lost outputs |
| --- | ---: | ---: | ---: | ---: | ---: |
| PDF | 2,047 | 1,892 → 1,892 | 1,892 → 1,892 | 0 | 0 |
| DjVu | 179 | 81 → 81 | 81 → 81 | 0 | 0 |
| JBIG2 | 50 | 42 → 42 | 42 → 42 | 0 | 0 |
| PS | 230 | 40 → 40 | 40 → 40 | 0 | 0 |
| EPS | 100 | 68 → 68 | 68 → 68 | 0 | 0 |
| XPS | 100 | 99 → 99 | 99 → 99 | 0 | 0 |
| DXF | 249 | 209 → 209 | 209 → 209 | 0 | 0 |
| EMF | 100 | 78 → 78 | 78 → 78 | 0 | 0 |
| WMF | 100 | 90 → 90 | 90 → 90 | 0 | 0 |
| **Total** | 3,155 | 2,599 → 2,599 | 2,599 → 2,599 | 0 | 0 |

The replay contains incomplete documents, unsupported features and format probes. 556 files still did not produce a first image. This check cannot establish visual accuracy on every page. It does not treat an unavailable result as a displayed page.

The [navigation probe](../tools/stage63_pages.cpp) checked 260 documents. The 61 multipage cases accounted for 427 page requests at 384 px. The indexed reader and a fresh reader produced identical outputs at each visit, including repeats and direction changes. All counts matched 1.5.8.

## First photo and thumbnail latency

Each of the two Apple qualification jobs runs the [file probe](../tools/stage25_mac_io.cpp) in a fresh process per input. The probe measures the first construction of the viewer's Media object. The timer excludes process startup, UI painting and synthetic data generation. OS file caches are left intact. A separate AppKit comparison below measures launch through first display.

Each file runs in both orders, BA AB and AB BA, with A denoting 1.5.8. The display dimensions and CRCs match, and each complete thumbnail at each size is compared byte for byte. For thumbnails the first request is recorded separately from the median of nine repeats at 256 pixels and five repeats at the other sizes. The table sums the median time for each input and edge across the four process pairs. It also shows individual run sums for context. Lower times are better.

### macOS 15 · Apple silicon

| Operation | Inputs × edges | 1.5.8 → 1.5.9, ms | Four sums for 1.5.8 | Four sums for 1.5.9 |
|---|---:|---:|---:|---:|
| First open | 15 | 1231.136 → 1257.059 (+2.1%) | 1344.9 / 1213.9 / 1319.4 / 1105.7 | 1679.9 / 1267.3 / 1254.1 / 1141.6 |
| First thumbnail, 256 px | 10 | 379.173 → 363.345 (-4.2%) | 402.4 / 429.7 / 364.1 / 356.8 | 456.1 / 373.7 / 377.0 / 337.9 |
| Repeated thumbnail, 256 px | 10 | 11.285 → 10.745 (-4.8%) | 11.3 / 11.4 / 11.4 / 9.9 | 11.5 / 10.3 / 12.3 / 9.4 |
| First request at each size | 50 | 1968.163 → 1873.717 (-4.8%) | 2072.3 / 2086.0 / 1910.3 / 1908.4 | 2006.8 / 1873.1 / 1968.0 / 1854.3 |
| Repeated request at each size | 50 | 65.944 → 68.797 (+4.3%) | 63.0 / 69.7 / 72.3 / 61.3 | 69.8 / 68.3 / 75.4 / 62.9 |

| Input | First open, ms | First thumbnail at 256 px, ms | Repeat at 256 px, ms |
|---|---:|---:|---:|
| JPEG 12 MP baseline | 54.857 → 62.915 (+14.7%) | 20.088 → 17.725 (-11.8%) | 0.253 → 0.274 (+8.1%) |
| JPEG 24 MP progressive | 169.707 → 181.322 (+6.8%) | — | — |
| JPEG 48 MP baseline | 67.437 → 68.561 (+1.7%) | — | — |
| PNG 4 MP RGB | 20.055 → 20.496 (+2.2%) | — | — |
| PNG 12 MP RGBA | 37.217 → 36.581 (-1.7%) | 32.892 → 35.361 (+7.5%) | 0.493 → 0.488 (-1.0%) |
| WebP 4 MP lossless | 8.789 → 5.444 (-38.1%) | — | — |
| WebP 12 MP lossy | 85.767 → 87.049 (+1.5%) | 98.392 → 91.028 (-7.5%) | 0.061 → 0.075 (+23.7%) |
| HEIC 12 MP 8-bit | 93.276 → 87.362 (-6.3%) | 90.794 → 80.639 (-11.2%) | 0.019 → 0.017 (-12.1%) |
| HEIC 48 MP 10-bit | 292.921 → 309.229 (+5.6%) | — | — |
| AVIF 4 MP 8-bit | 112.221 → 101.925 (-9.2%) | 93.462 → 96.327 (+3.1%) | 0.021 → 0.021 (-1.3%) |
| AVIF 12 MP 10-bit | 191.719 → 193.681 (+1.0%) | — | — |
| JPEG XL 12 MP lossy | 31.188 → 30.297 (-2.9%) | 23.831 → 23.484 (-1.5%) | 0.038 → 0.039 (+3.6%) |
| JPEG XL 24 MP lossless | 30.220 → 35.299 (+16.8%) | — | — |
| GIF 800 x 600 | — | 0.950 → 1.316 (+38.4%) | 0.018 → 0.020 (+8.1%) |
| Animated WebP 1080p | — | 4.386 → 4.739 (+8.0%) | 2.579 → 2.896 (+12.3%) |
| APNG 1080p | — | 7.112 → 6.200 (-12.8%) | 0.554 → 0.519 (-6.4%) |
| BMP 12 MP | 8.048 → 8.864 (+10.1%) | 7.264 → 6.527 (-10.1%) | 7.249 → 6.396 (-11.8%) |
| BMP 48 MP | 27.713 → 28.034 (+1.2%) | — | — |

### macOS 26 · Apple silicon

| Operation | Inputs × edges | 1.5.8 → 1.5.9, ms | Four sums for 1.5.8 | Four sums for 1.5.9 |
|---|---:|---:|---:|---:|
| First open | 15 | 1294.322 → 1289.664 (-0.4%) | 1230.1 / 1081.1 / 1551.1 / 1338.7 | 1457.6 / 1011.6 / 1486.1 / 1338.3 |
| First thumbnail, 256 px | 10 | 347.706 → 350.036 (+0.7%) | 330.3 / 335.8 / 365.8 / 376.1 | 393.3 / 337.1 / 386.9 / 369.4 |
| Repeated thumbnail, 256 px | 10 | 7.754 → 8.720 (+12.5%) | 7.6 / 10.3 / 7.6 / 8.4 | 9.9 / 10.0 / 8.7 / 7.7 |
| First request at each size | 50 | 1782.763 → 1823.908 (+2.3%) | 1710.3 / 1636.2 / 1902.9 / 1991.7 | 1738.6 / 1636.0 / 2007.7 / 2022.8 |
| Repeated request at each size | 50 | 54.327 → 55.852 (+2.8%) | 51.9 / 64.8 / 50.9 / 56.2 | 58.8 / 71.0 / 53.4 / 50.7 |

| Input | First open, ms | First thumbnail at 256 px, ms | Repeat at 256 px, ms |
|---|---:|---:|---:|
| JPEG 12 MP baseline | 55.361 → 77.935 (+40.8%) | 18.817 → 21.097 (+12.1%) | 0.134 → 0.143 (+6.6%) |
| JPEG 24 MP progressive | 187.535 → 169.726 (-9.5%) | — | — |
| JPEG 48 MP baseline | 75.485 → 79.012 (+4.7%) | — | — |
| PNG 4 MP RGB | 19.807 → 24.643 (+24.4%) | — | — |
| PNG 12 MP RGBA | 38.383 → 49.691 (+29.5%) | 39.099 → 43.059 (+10.1%) | 0.386 → 0.408 (+5.5%) |
| WebP 4 MP lossless | 9.554 → 12.530 (+31.2%) | — | — |
| WebP 12 MP lossy | 98.613 → 106.351 (+7.8%) | 79.240 → 90.208 (+13.8%) | 0.116 → 0.085 (-26.6%) |
| HEIC 12 MP 8-bit | 95.661 → 80.267 (-16.1%) | 73.047 → 64.283 (-12.0%) | 0.019 → 0.020 (+2.6%) |
| HEIC 48 MP 10-bit | 305.709 → 291.243 (-4.7%) | — | — |
| AVIF 4 MP 8-bit | 102.460 → 102.525 (+0.1%) | 89.319 → 84.855 (-5.0%) | 0.024 → 0.023 (-2.5%) |
| AVIF 12 MP 10-bit | 172.446 → 168.835 (-2.1%) | — | — |
| JPEG XL 12 MP lossy | 42.533 → 39.209 (-7.8%) | 28.615 → 27.529 (-3.8%) | 0.047 → 0.046 (-2.9%) |
| JPEG XL 24 MP lossless | 39.036 → 46.997 (+20.4%) | — | — |
| GIF 800 x 600 | — | 3.913 → 1.537 (-60.7%) | 0.024 → 0.023 (-2.1%) |
| Animated WebP 1080p | — | 4.054 → 3.877 (-4.4%) | 1.965 → 1.969 (+0.2%) |
| APNG 1080p | — | 6.398 → 5.916 (-7.5%) | 0.299 → 0.295 (-1.4%) |
| BMP 12 MP | 9.771 → 9.292 (-4.9%) | 5.204 → 7.675 (+47.5%) | 4.740 → 5.709 (+20.4%) |
| BMP 48 MP | 41.967 → 31.409 (-25.2%) | — | — |

### Additional comparison on a separate host

The [supplemental run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52559818110) also used AB, BA, BA and AB order, switching versions between batches of files. Only the macOS 26 repetition is included below. An extra macOS 15 job remained queued at the reporting cutoff. The release job above completed all four process pairs on macOS 15 and compared thumbnail buffers and image CRCs. Arithmetic means and per-input p95 results are listed later.

### macOS 26.7.3 · Apple silicon

| Operation | Inputs × edges | 1.5.8 → 1.5.9, ms | Four sums for 1.5.8 | Four sums for 1.5.9 |
|---|---:|---:|---:|---:|
| First open | 15 | 1652.789 → 1341.270 (-18.8%) | 2412.0 / 1359.7 / 2107.9 / 1342.5 | 1656.0 / 1396.2 / 1358.6 / 1177.7 |
| First thumbnail, 256 px | 10 | 493.949 → 405.901 (-17.8%) | 631.0 / 502.7 / 543.5 / 409.5 | 463.1 / 411.1 / 420.3 / 335.1 |
| Repeated thumbnail, 256 px | 10 | 11.193 → 9.823 (-12.2%) | 12.2 / 10.5 / 10.5 / 11.6 | 10.3 / 10.0 / 11.1 / 9.6 |
| First request at each size | 50 | 2173.069 → 1897.439 (-12.7%) | 2461.7 / 2008.3 / 2540.2 / 1953.8 | 2130.8 / 2028.2 / 1991.7 / 1678.5 |
| Repeated request at each size | 50 | 72.386 → 57.679 (-20.3%) | 80.3 / 70.8 / 74.9 / 71.5 | 62.2 / 53.6 / 76.9 / 55.3 |

| Input | First open, ms | First thumbnail at 256 px, ms | Repeat at 256 px, ms |
|---|---:|---:|---:|
| JPEG 12 MP baseline | 77.709 → 58.728 (-24.4%) | 25.086 → 22.875 (-8.8%) | 0.339 → 0.170 (-50.0%) |
| JPEG 24 MP progressive | 234.838 → 189.062 (-19.5%) | — | — |
| JPEG 48 MP baseline | 118.163 → 79.395 (-32.8%) | — | — |
| PNG 4 MP RGB | 7.570 → 6.814 (-10.0%) | — | — |
| PNG 12 MP RGBA | 51.685 → 44.716 (-13.5%) | 42.684 → 50.360 (+18.0%) | 0.537 → 0.342 (-36.3%) |
| WebP 4 MP lossless | 3.802 → 3.403 (-10.5%) | — | — |
| WebP 12 MP lossy | 102.164 → 91.165 (-10.8%) | 111.709 → 103.728 (-7.1%) | 0.063 → 0.068 (+7.2%) |
| HEIC 12 MP 8-bit | 111.006 → 73.219 (-34.0%) | 93.511 → 75.109 (-19.7%) | 0.039 → 0.019 (-50.8%) |
| HEIC 48 MP 10-bit | 374.579 → 344.661 (-8.0%) | — | — |
| AVIF 4 MP 8-bit | 137.954 → 103.388 (-25.1%) | 160.140 → 102.890 (-35.8%) | 0.044 → 0.024 (-45.5%) |
| AVIF 12 MP 10-bit | 241.935 → 198.000 (-18.2%) | — | — |
| JPEG XL 12 MP lossy | 41.571 → 30.785 (-25.9%) | 34.274 → 26.534 (-22.6%) | 0.081 → 0.051 (-36.7%) |
| JPEG XL 24 MP lossless | 45.926 → 38.717 (-15.7%) | — | — |
| GIF 800 x 600 | — | 1.235 → 1.287 (+4.2%) | 0.024 → 0.023 (-0.8%) |
| Animated WebP 1080p | — | 8.129 → 9.111 (+12.1%) | 2.243 → 2.051 (-8.5%) |
| APNG 1080p | — | 9.991 → 6.903 (-30.9%) | 0.550 → 0.294 (-46.6%) |
| BMP 12 MP | 19.314 → 13.118 (-32.1%) | 7.189 → 7.105 (-1.2%) | 7.272 → 6.781 (-6.8%) |
| BMP 48 MP | 84.575 → 66.098 (-21.8%) | — | — |

## Regression coverage

### Native tests

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 216 | 0 |
| Windows ARM64 | 216 | 0 |
| macOS 15 arm64 | 212 | 0 |
| Linux x64 | 210 | 0 |
| Linux ARM64 | 210 | 0 |
| macOS 26 arm64 | 212 | 0 |
| **Total** | **1276** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

The [Windows and Linux jobs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52566931268), [macOS 15 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52566931272) and [macOS 26 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52566931264) ran on the release revision. The [Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52566931247) and the two Apple jobs rebuilt the standalone exports independently.

### Public and retained inputs

The supplemental jobs ran the relevant code from this stage. The final change extends NITF 2.0 parsing and its tests. Public RAW and vector jobs do not use NITF. Counts from overlapping sets should not be added together.

* The [public replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52562605853) flagged 314 files for local follow-up. Of [2,736 distinct entries](../tests/compatibility_corpus.jsonl), 2,422 matched on GitHub Actions. The RAW server was unavailable for 257 entries. Another 57 transfers from DPReview failed. Local copies and alternate sources with the recorded byte lengths and SHA-256 digests reproduced 225 more outcomes. **2,647 of 2,736** entries were verified. The [follow-up ledger](stage64-public-rechecks.csv) includes the remaining 89 unavailable originals from raw.pixls.us. They are the same 57 DNG, 16 CR3, four NEF, three ORF, three RW2, two ARW, two RAF, one CR2 and one PEF entries that could not be checked in 1.5.8. They are excluded from the verified count.

* All 1,443 [vector and motion inputs](stage51-vectors.jsonl) reproduced the expected results in the [native replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52562605865), including the updated [SVG controls](stage63-vector-changes.json).
* The [2,653 raster files](stage58-holdout.jsonl) reproduced the [earlier outcomes](stage58-outcomes.tsv), including 16 partial displays and 76 known rejections.
* The [playback comparison](../tools/stage48_playback.cpp) checked 112,439 frames across 681 GIF, 651 animated WebP and 532 APNG inputs from the [first](stage48-motion.jsonl), [additional](stage48-additional.jsonl) and [later](stage55-motion.jsonl) manifests. It compared pixels, frame timing, order and the loop boundary against serial playback. The 1,864 files also went through the thumbnail replay.
* The [79 AVIF and 27 JPEG XL files](stage47-public.jsonl) matched 1.5.8 at six sizes. A further 187 HEIC and 100 JPEG XL comparisons retained six and nine full-image rejections respectively. The latter set also passed a scalar check. The sequence tests covered nine AVIF, eight animated JPEG XL and two progressive stills. At 4×, 8× and 16×, 131 [zoom checks](../tools/stage57_zoom.cpp) matched adjacent tiles with a single request. Two known AVIF grid rejections remained.
* All [106 ND2 comparisons](stage54-nd2.jsonl) retained their earlier outcomes. Scientific and texture results are broken down above.
* The [256 artwork checks](stage52-artwork.jsonl) and the replay of 558 retained layered inputs reproduced their 1.5.8 outcomes. This includes expected failures, merged images and previews. These totals are not counts of full layer support.

* The [HDR comparison](../tools/stage61_reference.cpp) replayed 63 JPEG XT inputs and three gain-map JPEGs. The eight HDR results retained the linear float fingerprints and checked display headroom values from 1.5.8.

### Additional cross-platform checks

The [HDR and SVGA job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52562605904) used four processes in ABBA order for each gain-map pair. The checks compare old and new pixel fingerprints on the same architecture. In the [SVGA set](stage61-svga-all.jsonl), all 111 animations produced visible thumbnails and their four-frame fingerprints agreed on the four Windows and Apple hosts.

| System | RGB map 1∶1, ms | RGB map 1∶4, ms | SVGA 192 px median / p95, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 31.389 → 31.542 (+0.5%) | 94.021 → 93.626 (-0.4%) | 6.11 / 121.23 |
| Windows ARM64 | 22.398 → 22.540 (+0.6%) | 56.895 → 55.159 (-3.1%) | 4.98 / 60.10 |
| macOS 15 arm64 | 17.330 → 15.225 (-12.1%) | 59.018 → 53.619 (-9.1%) | 3.60 / 34.42 |
| macOS 26 arm64 | 12.911 → 14.134 (+9.5%) | 45.139 → 47.203 (+4.6%) | 3.48 / 34.12 |

The [animation check](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52558034897) compares 12-frame generated sequences. Values are median times in milliseconds, including preparation and playback. For each probe and build there are 34 trials across two processes in ABBA order. Frame fingerprints were equal between versions on each host. Hosted workloads can vary between jobs.

| Host | Path | GIF | WebP | APNG |
|---|---|---:|---:|---:|
| Windows x64 (AMD64) | Viewer | 2.236 → 2.301 (+2.9%) | 13.803 → 15.473 (+12.1%) | 31.757 → 30.880 (-2.8%) |
| Windows x64 (AMD64) | Eager decode | 2.193 → 2.381 (+8.6%) | 8.518 → 11.537 (+35.5%) | 24.186 → 28.299 (+17.0%) |
| Windows ARM64 | Viewer | 1.758 → 1.792 (+1.9%) | 9.078 → 9.068 (-0.1%) | 26.796 → 26.987 (+0.7%) |
| Windows ARM64 | Eager decode | 1.975 → 1.931 (-2.2%) | 5.502 → 5.496 (-0.1%) | 24.868 → 24.938 (+0.3%) |
| macOS 15 arm64 | Viewer | 1.836 → 1.855 (+1.1%) | 9.695 → 10.312 (+6.4%) | 25.440 → 24.485 (-3.8%) |
| macOS 15 arm64 | Eager decode | 1.915 → 1.734 (-9.5%) | 9.992 → 11.220 (+12.3%) | 23.972 → 26.078 (+8.8%) |
| macOS 26 arm64 | Viewer | 1.242 → 1.118 (-10.0%) | 6.037 → 6.203 (+2.7%) | 21.417 → 20.630 (-3.7%) |
| macOS 26 arm64 | Eager decode | 1.106 → 1.531 (+38.5%) | 4.938 → 4.974 (+0.7%) | 29.971 → 19.077 (-36.4%) |

## Performance across platforms

Each job ran both versions on the same host. Higher scores and rates are better. Lower times and memory usage are better. A small change on a hosted runner may reverse on another run. Presentation measurements describe the hosted window server. They cannot establish physical display latency.

### CPV-2 Standard

The reference is 1.5.8. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.5.9. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 9V45 96-Core Processor | 28507.38 → 29026.57 (+1.8%) | 35845.23 → 35669.03 (-0.5%) | 197348.87 → 185038.53 (-6.2%) | 35393.21 → 35660.58 (+0.8%) | 538.11 → 538.15 (+0.0%) |
| Windows ARM64 | Cobalt 100 | 27905.07 → 27818.08 (-0.3%) | 30205.46 → 30114.44 (-0.3%) | 184723.85 → 183786.21 (-0.5%) | 33978.70 → 33866.34 (-0.3%) | 544.73 → 544.11 (-0.1%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 31590.13 → 35096.50 (+11.1%) | 38465.71 → 36492.20 (-5.1%) | 162569.42 → 158163.89 (-2.7%) | 37930.60 → 40919.53 (+7.9%) | 808.21 → 812.38 (+0.5%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 41859.97 → 44385.70 (+6.0%) | 50375.64 → 45759.57 (-9.2%) | 228232.67 → 247117.49 (+8.3%) | 50364.18 → 52793.35 (+4.8%) | 902.45 → 902.83 (+0.0%) |

### Variation in CPV-2 animation scores

These are all individual scores, rounded to the nearest point. The first group ran in the order 1.5.8, 1.5.9, 1.5.9, 1.5.8. Mac hosts also ran a second group with the order reversed. Each column lists a version’s runs in chronological order. Neither the fastest nor the slowest run was discarded.

| Host | 1.5.8 | 1.5.9 |
| --- | ---: | ---: |
| Windows AMD64 | 190,303, 204,395 | 181,331, 188,746 |
| Windows ARM64 | 183,688, 185,760 | 185,295, 182,277 |
| macOS 15 | 180,580, 157,563, 161,662, 150,473 | 168,116, 151,812, 147,114, 165,613 |
| macOS 26 | 197,131, 239,916, 191,024, 284,860 | 269,665, 211,761, 284,195, 222,850 |

### Windows repeatability

Two earlier builds of this stage ran the same CPV-2 comparison. Subsequent production changes were confined to NITF and identifying a JP2 palette. The GIF, animated WebP and APNG implementations and the test inputs are identical in all three jobs. Each line compares two runs per version on one hosted machine. Only the last pair of jobs built the release packages.

| Test | Host | Thumbnails | Animation | Overall |
| --- | --- | ---: | ---: | ---: |
| [First](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52562605924) | AMD64 | 28,099 → 28,205 (+0.4%) | 149,511 → 146,569 (-2.0%) | 28,722 → 28,899 (+0.6%) |
| [Second](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52565117478) | AMD64 | 20,238 → 20,291 (+0.3%) | 93,344 → 96,005 (+2.9%) | 19,478 → 19,706 (+1.2%) |
| [Final](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52566931268) | AMD64 | 35,845 → 35,669 (-0.5%) | 197,349 → 185,039 (-6.2%) | 35,393 → 35,661 (+0.8%) |
| [First](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52562605924) | ARM64 | 28,645 → 29,265 (+2.2%) | 174,979 → 175,999 (+0.6%) | 32,951 → 33,025 (+0.2%) |
| [Second](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52565117478) | ARM64 | 30,102 → 29,187 (-3.0%) | 178,872 → 181,650 (+1.6%) | 34,176 → 34,129 (-0.1%) |
| [Final](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52566931268) | ARM64 | 30,205 → 30,114 (-0.3%) | 184,724 → 183,786 (-0.5%) | 33,979 → 33,866 (-0.3%) |

### Extra CPV-2 comparison on macOS 15

A [second job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52559818314) ran the same tests with four more pairs on a separate macOS 15 host. Each set used the order A B B A B A A B, with A denoting 1.5.8. The last row gives the arithmetic means of all eight scores per version. These measurements are from virtual machines. The timing of physical displays is outside this test.

| Set | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| First job | 31,590 → 35,097 (+11.10%) | 38,466 → 36,492 (-5.13%) | 162,569 → 158,164 (-2.71%) | 37,931 → 40,920 (+7.88%) |
| Second job | 30,333 → 29,676 (-2.17%) | 34,261 → 34,001 (-0.76%) | 158,986 → 159,739 (+0.47%) | 36,223 → 35,590 (-1.75%) |
| All pairs | 30,962 → 32,386 (+4.60%) | 36,363 → 35,247 (-3.07%) | 160,778 → 158,952 (-1.14%) | 37,077 → 38,255 (+3.18%) |

### Extra CPV-2 comparison on macOS 26

A [second job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52559818160) ran the same tests with four more pairs on a separate macOS 26 host. Each set used the order A B B A B A A B, with A denoting 1.5.8. The last row gives the arithmetic means of all eight scores per version. These measurements are from virtual machines. The timing of physical displays is outside this test.

| Set | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| First job | 41,860 → 44,386 (+6.03%) | 50,376 → 45,760 (-9.16%) | 228,233 → 247,117 (+8.27%) | 50,364 → 52,793 (+4.82%) |
| Second job | 41,107 → 40,524 (-1.42%) | 47,108 → 42,019 (-10.80%) | 253,696 → 231,342 (-8.81%) | 49,952 → 48,365 (-3.18%) |
| All pairs | 41,483 → 42,455 (+2.34%) | 48,742 → 43,889 (-9.96%) | 240,965 → 239,230 (-0.72%) | 50,158 → 50,579 (+0.84%) |

## Animation presentation on Apple silicon

The [AppKit check](../tools/stage55_clock.cpp) records each assignment of the front image in an instrumented build. The probe reads the index carried by the published surface since the worker can already be ahead of it. Pixel readback and checksums run after timing. It holds playback paused, then records when the front image changes relative to its scheduled deadline over two full loops. Both versions run twice each in A B B A order on each OS. Each row covers 48 transitions per version. The checks reject early transitions, missing frames, a changed frame while paused or mismatched frame CRCs across builds or loops. These are application publication times on hosted Macs. Physical panel scanout, refresh cadence and power use are outside this measurement. Lower is better.

| Host | Animation | Median lateness ms | p95 ms | Over 5 ms |
| --- | --- | ---: | ---: | ---: |
| macOS 15 | GIF | 0.618 → 0.491 (-20.7%) | 2.167 → 1.750 (-19.3%) | 1 → 0 |
| macOS 15 | WebP | 0.637 → 0.313 (-50.8%) | 1.800 → 0.804 (-55.3%) | 0 → 0 |
| macOS 15 | APNG | 0.611 → 0.489 (-20.0%) | 1.944 → 1.553 (-20.1%) | 0 → 0 |
| macOS 15 | **Combined** | 0.629 → 0.415 (-34.1%) | 2.058 → 1.594 (-22.6%) | 1 → 0 |
| macOS 26 | GIF | 0.342 → 0.446 (+30.5%) | 1.284 → 1.948 (+51.8%) | 0 → 0 |
| macOS 26 | WebP | 0.623 → 0.700 (+12.5%) | 1.634 → 2.040 (+24.9%) | 0 → 0 |
| macOS 26 | APNG | 0.271 → 0.301 (+10.8%) | 1.029 → 1.460 (+41.9%) | 1 → 0 |
| macOS 26 | **Combined** | 0.398 → 0.422 (+6.1%) | 1.515 → 1.895 (+25.1%) | 1 → 0 |

### Preparation and memory

The [split measurement](../tools/stage55_motion.cpp) uses the same three 12-frame CPV-2 sequences in native C++. Each version runs in four processes with nine measurements per sequence per process. The table compares the 1.5.8 and 1.5.9 viewer paths, including compact-frame expansion. Prepare includes the player and the first image. Active time sums preparation and the next eleven advances inside each run, with no waiting, drawing or hashing on the clock. RSS is the median resident size sampled with the player alive after the last frame. It includes allocator state from earlier sequences. CPV-2 timing in the separate table uses the public decoders and the unchanged benchmark rules. Both paths must match every recorded image digest. Expanding compact rows shifts some work to later frames on the worker queue. Percentage changes are omitted for baselines below 0.01 ms.

| Host | Sequence | Prepare ms | Eleven advances ms | Active median ms | Active p95 ms | RSS MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | GIF | 0.633 → 0.624 (-1.5%) | 0.561 → 0.601 (+7.1%) | 1.191 → 1.202 (+1.0%) | 1.950 → 2.322 (+19.1%) | 17.766 → 17.664 (-0.6%) |
| macOS 15 | WebP | 5.979 → 6.194 (+3.6%) | 2.181 → 2.398 (+9.9%) | 8.211 → 8.838 (+7.6%) | 10.960 → 13.837 (+26.3%) | 87.133 → 91.758 (+5.3%) |
| macOS 15 | APNG | 17.615 → 17.588 (-0.2%) | 1.836 → 1.997 (+8.8%) | 19.592 → 19.718 (+0.6%) | 25.018 → 23.901 (-4.5%) | 138.828 → 142.281 (+2.5%) |
| macOS 26 | GIF | 0.528 → 0.592 (+12.1%) | 0.400 → 0.400 (-0.1%) | 0.931 → 1.008 (+8.3%) | 4.775 → 2.423 (-49.3%) | 11.062 → 11.055 (-0.1%) |
| macOS 26 | WebP | 4.595 → 4.192 (-8.8%) | 1.656 → 1.271 (-23.3%) | 6.324 → 5.559 (-12.1%) | 19.602 → 10.798 (-44.9%) | 75.078 → 74.516 (-0.7%) |
| macOS 26 | APNG | 17.955 → 19.600 (+9.2%) | 1.261 → 1.487 (+18.0%) | 19.467 → 21.101 (+8.4%) | 30.978 → 47.691 (+54.0%) | 108.961 → 109.531 (+0.5%) |

## Paired frame handoff on macOS 26

The [macOS 26.7.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52566931264) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 54.851 → 43.484 (-20.7%) | 69.379 → 59.768 (-13.9%) | 6 |
| PNG 12 MP | 38.571 → 39.434 (+2.2%) | 54.145 → 64.428 (+19.0%) | 4 |
| WebP 12 MP | 79.410 → 78.202 (-1.5%) | 96.072 → 107.476 (+11.9%) | 2 |
| GIF | 1.983 → 1.929 (-2.7%) | 4.432 → 3.347 (-24.5%) | 3 |
| Animated WebP | 9.188 → 10.345 (+12.6%) | 14.045 → 13.352 (-4.9%) | 3 |
| APNG | 25.574 → 24.992 (-2.3%) | 52.364 → 38.096 (-27.2%) | 4 |
| GIF decoder | 1.076 → 1.052 (-2.2%) | 2.567 → 1.643 (-36.0%) | 4 |
| WebP animation decoder | 4.555 → 5.037 (+10.6%) | 8.718 → 8.478 (-2.8%) | 2 |
| APNG decoder | 22.443 → 19.725 (-12.1%) | 45.285 → 28.667 (-36.7%) | 6 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 0.553 → 0.583 (+5.4%) | 1.372 → 1.304 (-5.0%) | 0.047 → 0.042 (-11.0%) |
| Animated WebP | 4.179 → 4.253 (+1.8%) | 0.003 → 0.004 (+29.8%) | 4.776 → 5.645 (+18.2%) |
| APNG | 21.122 → 19.921 (-5.7%) | 0.003 → 0.004 (+18.2%) | 4.614 → 4.739 (+2.7%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.5.8 → 1.5.9 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 53.28 → 53.33 | 53.47 → 54.20 | 60.99 → 61.62 |
| Windows ARM64 | 59.95 → 50.78 | 49.40 → 49.97 | 55.24 → 54.72 |
| macOS 15 arm64 | 444.72 → 218.62 | 211.53 → 178.93 | 231.46 → 206.60 |
| macOS 26 arm64 | 1107.48 → 595.32 | 830.78 → 789.15 | 933.68 → 938.42 |

The native 1.5.9 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.89 | 7.89 | 640.492 |
| Windows ARM64 | 9.40 | 9.45 | 9.45 | 607.198 |
| macOS 15 arm64 | 6.44 | 8.03 | 9.86 | 396.521 |
| macOS 26 arm64 | 6.28 | 6.28 | 6.28 | 584.465 |

## Binary sizes

KiB, 1.5.8 → 1.5.9. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism. The size comparison uses the 1.5.8 package from macOS 15 and the 1.5.9 package from macOS 15. Each startup comparison uses the same host and toolchain for both versions.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7129.5 → 7183.0 | 5003.5 → 5053.5 | 13612.0 → 13718.0 | 462.0 → 463.0 |
| Windows ARM64 | 6813.0 → 6864.5 | 4670.0 → 4718.0 | 12949.0 → 13051.0 | 462.0 → 463.0 |
| macOS 15 arm64 | 6230.2 → 6289.2 | 5542.7 → 5585.7 | 5962.7 → 6012.2 | — |

## Time to first display

The [test entry point](../tools/stage52_paint.cpp) calls the original AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The test uses a disposable checkout. The release contains no timing entry point. The command-line test supplies a file at process entry. The deferred test supplies the name through a test environment variable and requests the file immediately after AppKit finishes launching. Earlier tests which passed the file on the command line could let AppKit request it ahead of the test callback. This version checks that there has been no earlier request. Compare versions within this run. It reports both the total time and the portion after the request. The ready-window test pumps the event loop for 350 ms before requesting the first file. For each scenario and input, eight fresh processes run in a balanced order. Each cell gives the median of four times in ms per version. Timing starts inside the C++ entry point and ends when the AppKit display call returns. The filesystem cache stays enabled. This excludes earlier loader work and physical monitor latency.

The summary is the geometric mean of 15 per-file medians. A separate pooled p95 uses the nearest rank across the 60 individual times per build and scenario. The additional GIF row covers its first frame and stays outside both aggregates. Lower times are better.

### macOS 15 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52566931272)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 217.34 → 175.25 (-19.36%) | 222.91 → 189.53 (-14.98%) | 65.86 → 59.53 (-9.61%) | 62.43 → 60.29 (-3.42%) |
| JPEG 24 MP progressive | 281.09 → 253.79 (-9.71%) | 330.94 → 318.88 (-3.64%) | 173.37 → 188.18 (+8.54%) | 162.23 → 169.92 (+4.74%) |
| JPEG 48 MP baseline | 222.62 → 206.50 (-7.24%) | 244.08 → 221.68 (-9.18%) | 85.64 → 85.13 (-0.59%) | 86.49 → 84.03 (-2.84%) |
| PNG 4 MP RGB | 219.60 → 176.12 (-19.80%) | 268.70 → 207.98 (-22.60%) | 62.45 → 55.09 (-11.78%) | 11.18 → 9.94 (-11.07%) |
| PNG 12 MP RGBA | 216.71 → 174.95 (-19.27%) | 230.68 → 181.99 (-21.11%) | 62.59 → 59.57 (-4.82%) | 69.40 → 62.11 (-10.50%) |
| WebP 4 MP lossless | 216.05 → 179.21 (-17.05%) | 239.06 → 178.19 (-25.46%) | 46.69 → 45.81 (-1.89%) | 6.71 → 6.72 (+0.04%) |
| WebP 12 MP lossy | 223.07 → 197.45 (-11.49%) | 246.95 → 220.45 (-10.73%) | 102.03 → 102.95 (+0.90%) | 98.62 → 97.72 (-0.92%) |
| HEIC 12 MP 8-bit | 220.94 → 198.19 (-10.30%) | 234.65 → 210.87 (-10.13%) | 93.99 → 91.77 (-2.36%) | 87.76 → 93.00 (+5.98%) |
| HEIC 48 MP 10-bit | 446.42 → 410.70 (-8.00%) | 510.78 → 479.77 (-6.07%) | 355.54 → 350.35 (-1.46%) | 322.50 → 352.73 (+9.37%) |
| AVIF 4 MP 8-bit | 213.96 → 190.60 (-10.92%) | 223.80 → 225.80 (+0.90%) | 93.78 → 107.70 (+14.84%) | 112.28 → 111.06 (-1.08%) |
| AVIF 12 MP 10-bit | 325.93 → 296.18 (-9.13%) | 356.97 → 311.85 (-12.64%) | 206.58 → 191.30 (-7.40%) | 227.31 → 222.50 (-2.12%) |
| JPEG XL 12 MP lossy | 225.28 → 209.47 (-7.02%) | 216.83 → 191.86 (-11.52%) | 50.68 → 59.10 (+16.63%) | 43.48 → 39.75 (-8.58%) |
| JPEG XL 24 MP lossless | 227.14 → 198.56 (-12.58%) | 240.07 → 203.23 (-15.35%) | 72.36 → 67.54 (-6.67%) | 51.05 → 49.57 (-2.91%) |
| GIF 800 x 600 | 205.03 → 176.40 (-13.96%) | 205.82 → 184.44 (-10.39%) | 49.35 → 50.48 (+2.31%) | 3.99 → 5.12 (+28.37%) |
| BMP 12 MP | 215.28 → 187.62 (-12.85%) | 215.35 → 178.58 (-17.07%) | 47.83 → 47.38 (-0.96%) | 15.78 → 15.32 (-2.94%) |
| BMP 48 MP | 214.25 → 194.91 (-9.03%) | 223.06 → 202.34 (-9.29%) | 60.06 → 63.57 (+5.85%) | 38.78 → 41.34 (+6.59%) |
| **Geometric mean** | 240.05 → 210.38 (-12.36%) | 258.94 → 225.63 (-12.86%) | 87.02 → 86.70 (-0.36%) | 59.75 → 58.86 (-1.48%) |
| **Pooled p95** | 437.54 → 403.65 (-7.74%) | 495.95 → 469.38 (-5.36%) | 338.81 → 342.31 (+1.03%) | 316.62 → 329.95 (+4.21%) |

The 64 launches with a command-line file generated 64 open requests in 1.5.8 and 64 in 1.5.9. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

### macOS 26 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52566931264)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 365.03 → 252.45 (-30.84%) | 434.34 → 358.60 (-17.44%) | 153.76 → 131.73 (-14.33%) | 123.96 → 132.17 (+6.63%) |
| JPEG 24 MP progressive | 420.54 → 356.04 (-15.34%) | 592.71 → 502.03 (-15.30%) | 302.48 → 276.70 (-8.52%) | 294.55 → 276.05 (-6.28%) |
| JPEG 48 MP baseline | 449.79 → 396.81 (-11.78%) | 1155.75 → 1129.24 (-2.29%) | 282.02 → 265.00 (-6.03%) | 320.51 → 371.24 (+15.83%) |
| PNG 4 MP RGB | 266.90 → 240.81 (-9.77%) | 266.44 → 277.36 (+4.10%) | 59.23 → 67.41 (+13.80%) | 53.72 → 56.16 (+4.55%) |
| PNG 12 MP RGBA | 403.95 → 302.62 (-25.09%) | 411.84 → 358.45 (-12.96%) | 168.99 → 135.13 (-20.04%) | 154.58 → 141.07 (-8.74%) |
| WebP 4 MP lossless | 274.43 → 203.45 (-25.86%) | 370.64 → 293.65 (-20.77%) | 107.66 → 72.22 (-32.92%) | 43.70 → 52.76 (+20.72%) |
| WebP 12 MP lossy | 278.40 → 277.10 (-0.47%) | 501.33 → 408.36 (-18.54%) | 188.27 → 161.78 (-14.07%) | 183.82 → 182.64 (-0.64%) |
| HEIC 12 MP 8-bit | 286.02 → 315.52 (+10.31%) | 407.51 → 349.92 (-14.13%) | 172.97 → 129.85 (-24.93%) | 175.62 → 218.08 (+24.17%) |
| HEIC 48 MP 10-bit | 1494.10 → 1272.83 (-14.81%) | 1577.88 → 1592.49 (+0.93%) | 572.23 → 552.97 (-3.37%) | 654.47 → 601.38 (-8.11%) |
| AVIF 4 MP 8-bit | 320.34 → 295.81 (-7.66%) | 397.04 → 343.63 (-13.45%) | 159.38 → 120.29 (-24.53%) | 176.51 → 164.65 (-6.72%) |
| AVIF 12 MP 10-bit | 559.89 → 450.05 (-19.62%) | 564.11 → 497.48 (-11.81%) | 326.49 → 271.53 (-16.83%) | 255.88 → 243.74 (-4.75%) |
| JPEG XL 12 MP lossy | 458.91 → 397.88 (-13.30%) | 377.42 → 329.09 (-12.80%) | 124.13 → 113.74 (-8.37%) | 74.28 → 71.07 (-4.33%) |
| JPEG XL 24 MP lossless | 479.72 → 451.37 (-5.91%) | 396.21 → 331.51 (-16.33%) | 181.45 → 151.78 (-16.35%) | 152.56 → 146.45 (-4.01%) |
| GIF 800 x 600 | 355.65 → 273.46 (-23.11%) | 264.88 → 260.44 (-1.68%) | 53.19 → 48.19 (-9.41%) | 28.50 → 19.94 (-30.05%) |
| BMP 12 MP | 318.92 → 278.43 (-12.70%) | 314.60 → 268.55 (-14.64%) | 116.11 → 93.16 (-19.76%) | 191.36 → 176.80 (-7.61%) |
| BMP 48 MP | 592.36 → 488.54 (-17.53%) | 531.38 → 418.59 (-21.23%) | 274.51 → 228.68 (-16.70%) | 345.04 → 359.04 (+4.06%) |
| **Geometric mean** | 414.22 → 356.55 (-13.92%) | 488.97 → 426.71 (-12.73%) | 184.59 → 157.22 (-14.82%) | 170.66 → 172.60 (+1.14%) |
| **Pooled p95** | 1387.57 → 984.58 (-29.04%) | 1266.92 → 1576.16 (+24.41%) | 455.14 → 512.09 (+12.51%) | 624.52 → 554.87 (-11.15%) |

The 64 launches with a command-line file generated 64 open requests in 1.5.8 and 64 in 1.5.9. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

## Apple silicon file and thumbnail latency

The interleaved comparison uses the [desktop file interfaces](../tools/stage25_mac_io.cpp) in fresh processes. The four generated CPV-2 files are identical for both versions. No input generation, comparison, process start or drawing time is in these measurements. OS cache stays on. For each file the two builds alternate in a balanced order with six processes per version. The JPEG XL decoding changes in this run are identical to the release. Subsequent scientific container changes are included in full regression.

Each cell shows 1.5.8 → 1.5.9 in milliseconds unless noted. First open includes reading the file. Repeat uses the next five opens in the same process. A 64 MiB decoded-image budget means the large files generally require another decode. The first thumbnail measurement at each size is a cache miss. Repeat times include rereading and comparing the complete compressed file before returning a cached bitmap. A new Quick Look process or another file can prevent reuse.

### macOS 15

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52566931272)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 68.83 → 74.98 (+8.93%) | 83.99 → 88.13 (+4.92%) | 0.0731 → 0.0835 (+14.21%) | 175.56 → 167.49 (-4.60%) |
| HEIC 48 MP, 10-bit | 300.01 → 292.22 (-2.60%) | 351.95 → 300.56 (-14.60%) | 295.3195 → 301.0545 (+1.94%) | 357.30 → 356.16 (-0.32%) |
| JPEG XL 12 MP, VarDCT | 23.52 → 24.03 (+2.14%) | 28.71 → 27.47 (-4.33%) | 0.1433 → 0.1579 (+10.16%) | 121.80 → 126.95 (+4.22%) |
| JPEG XL 24 MP, Modular | 31.35 → 32.26 (+2.89%) | 32.58 → 33.81 (+3.77%) | 30.1959 → 30.7315 (+1.77%) | 108.70 → 108.75 (+0.05%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 74.47 → 76.30 (+2.45%) | 101.55 → 86.70 (-14.62%) | 0.0132 → 0.0151 (+13.86%) | 0.0677 → 0.0732 (+8.15%) |
| HEIC 12 MP, 8-bit | 128 | 72.17 → 75.92 (+5.20%) | 85.87 → 101.56 (+18.27%) | 0.0168 → 0.0139 (-17.37%) | 0.0762 → 0.0812 (+6.53%) |
| HEIC 12 MP, 8-bit | 256 | 71.93 → 76.41 (+6.23%) | 85.51 → 86.42 (+1.06%) | 0.0164 → 0.0179 (+9.27%) | 0.0919 → 0.0876 (-4.76%) |
| HEIC 12 MP, 8-bit | 512 | 76.01 → 73.97 (-2.69%) | 100.95 → 78.75 (-22.00%) | 0.0293 → 0.0314 (+7.18%) | 0.1299 → 0.1540 (+18.59%) |
| HEIC 12 MP, 8-bit | 1024 | 79.39 → 79.40 (+0.02%) | 85.52 → 84.25 (-1.48%) | 0.2640 → 0.2336 (-11.53%) | 0.3428 → 0.3328 (-2.93%) |
| JPEG XL 12 MP, VarDCT | 96 | 26.82 → 26.25 (-2.13%) | 27.34 → 29.98 (+9.67%) | 0.0366 → 0.0377 (+3.08%) | 0.1390 → 0.1796 (+29.24%) |
| JPEG XL 12 MP, VarDCT | 128 | 26.61 → 26.12 (-1.84%) | 30.88 → 27.66 (-10.43%) | 0.0464 → 0.0392 (-15.62%) | 0.1341 → 0.1457 (+8.60%) |
| JPEG XL 12 MP, VarDCT | 256 | 27.29 → 27.09 (-0.74%) | 36.49 → 30.50 (-16.40%) | 0.0398 → 0.0417 (+4.76%) | 0.1526 → 0.2151 (+40.94%) |
| JPEG XL 12 MP, VarDCT | 512 | 28.78 → 27.19 (-5.54%) | 33.46 → 31.73 (-5.18%) | 0.0534 → 0.0674 (+26.26%) | 0.2056 → 0.2055 (-0.07%) |
| JPEG XL 12 MP, VarDCT | 1024 | 31.58 → 35.06 (+10.99%) | 40.98 → 44.48 (+8.54%) | 0.3832 → 0.3323 (-13.29%) | 0.4778 → 0.4836 (+1.22%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### macOS 26

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52566931264)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 63.63 → 65.09 (+2.30%) | 70.82 → 71.06 (+0.33%) | 0.0973 → 0.0821 (-15.67%) | 136.63 → 137.09 (+0.34%) |
| HEIC 48 MP, 10-bit | 281.03 → 298.85 (+6.34%) | 315.20 → 325.01 (+3.11%) | 233.5230 → 233.2695 (-0.11%) | 346.72 → 346.75 (+0.01%) |
| JPEG XL 12 MP, VarDCT | 27.39 → 24.54 (-10.44%) | 34.67 → 29.68 (-14.41%) | 0.1417 → 0.1400 (-1.16%) | 111.23 → 112.88 (+1.48%) |
| JPEG XL 24 MP, Modular | 31.92 → 36.17 (+13.31%) | 57.31 → 42.63 (-25.62%) | 27.5125 → 25.2777 (-8.12%) | 108.48 → 107.89 (-0.54%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 55.67 → 53.97 (-3.04%) | 67.72 → 60.92 (-10.04%) | 0.0163 → 0.0175 (+7.02%) | 0.0911 → 0.0932 (+2.26%) |
| HEIC 12 MP, 8-bit | 128 | 56.37 → 52.13 (-7.53%) | 73.20 → 56.15 (-23.29%) | 0.0161 → 0.0166 (+3.37%) | 0.1026 → 0.0836 (-18.46%) |
| HEIC 12 MP, 8-bit | 256 | 57.67 → 58.11 (+0.76%) | 73.61 → 64.65 (-12.17%) | 0.0183 → 0.0208 (+13.89%) | 0.0921 → 0.0974 (+5.74%) |
| HEIC 12 MP, 8-bit | 512 | 54.16 → 54.45 (+0.54%) | 85.54 → 58.97 (-31.07%) | 0.0302 → 0.0298 (-1.38%) | 0.1986 → 0.2368 (+19.21%) |
| HEIC 12 MP, 8-bit | 1024 | 58.98 → 60.77 (+3.02%) | 63.95 → 65.82 (+2.93%) | 0.0845 → 0.0849 (+0.54%) | 0.1711 → 0.1570 (-8.25%) |
| JPEG XL 12 MP, VarDCT | 96 | 20.77 → 25.38 (+22.19%) | 25.14 → 32.26 (+28.33%) | 0.0445 → 0.1072 (+140.60%) | 0.1247 → 0.2525 (+102.44%) |
| JPEG XL 12 MP, VarDCT | 128 | 23.07 → 25.32 (+9.76%) | 33.33 → 32.41 (-2.76%) | 0.0585 → 0.0717 (+22.59%) | 0.1902 → 0.1579 (-16.98%) |
| JPEG XL 12 MP, VarDCT | 256 | 24.24 → 24.27 (+0.12%) | 26.18 → 29.60 (+13.06%) | 0.0442 → 0.0431 (-2.45%) | 0.1742 → 0.1450 (-16.80%) |
| JPEG XL 12 MP, VarDCT | 512 | 25.41 → 26.07 (+2.59%) | 35.73 → 31.94 (-10.62%) | 0.0676 → 0.0612 (-9.43%) | 0.1886 → 0.2373 (+25.84%) |
| JPEG XL 12 MP, VarDCT | 1024 | 38.92 → 30.56 (-21.49%) | 49.28 → 48.28 (-2.02%) | 0.1450 → 0.1458 (+0.53%) | 0.5748 → 0.4885 (-15.02%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### Public HEIC and JPEG XL files on macOS 15

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52566931272) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 299.21 → 261.60 (-12.57%) | 8.47 → 10.10 (+19.34%) | 0.3064 → 0.3348 (+9.25%) |
| HEIC 381c81913d9f | 8000×6000 | 1084.34 → 1028.60 (-5.14%) | 1063.90 → 1098.72 (+3.27%) | 1059.3000 → 1073.1400 (+1.31%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 268.15 → 275.98 (+2.92%) | 279.58 → 271.25 (-2.98%) | 0.2480 → 0.2785 (+12.29%) |
| HEIC d4ca85af5574 | 4032×3024 | 613.92 → 594.96 (-3.09%) | 9.05 → 8.51 (-5.94%) | 9.0063 → 9.1264 (+1.33%) |
| HEIC 183072b6bdb7 | 3024×4032 | 889.98 → 901.43 (+1.29%) | 909.07 → 879.17 (-3.29%) | 894.5405 → 896.2045 (+0.19%) |
| HEIC 4a604f5f28de | 3000×4000 | 155.17 → 148.78 (-4.12%) | 4.76 → 4.77 (+0.18%) | 5.0421 → 4.5599 (-9.56%) |
| HEIC 6a185aa94b51 | 7008×4672 | 2087.57 → 2147.08 (+2.85%) | 116.59 → 112.41 (-3.59%) | 116.9200 → 112.5710 (-3.72%) |
| HEIC 7d677d740f93 | 3024×4032 | 621.44 → 661.67 (+6.47%) | 610.92 → 648.23 (+6.11%) | 620.8390 → 637.9255 (+2.75%) |
| JXL 69d2f377330a | 2268×1512 | 476.98 → 486.48 (+1.99%) | 477.10 → 467.28 (-2.06%) | 0.6402 → 0.7201 (+12.49%) |
| JXL e1772c603a30 | 2268×1512 | 436.33 → 477.14 (+9.35%) | 459.47 → 454.12 (-1.16%) | 0.7259 → 0.6243 (-14.00%) |
| JXL a30abf0a98a7 | 2268×1512 | 481.40 → 489.64 (+1.71%) | 491.88 → 479.98 (-2.42%) | 0.7798 → 0.6838 (-12.31%) |
| JXL b86339533a63 | 2268×1512 | 576.90 → 587.30 (+1.80%) | 567.88 → 592.39 (+4.32%) | 0.6064 → 0.6190 (+2.08%) |
| JXL f626d866323d | 2268×1512 | 475.50 → 467.78 (-1.62%) | 481.48 → 485.58 (+0.85%) | 0.7596 → 0.8823 (+16.15%) |
| JXL fc2f06a2c3ef | 2268×1512 | 182.31 → 202.15 (+10.88%) | 20.95 → 20.06 (-4.24%) | 0.2740 → 0.2201 (-19.64%) |
| JXL 9ecb01bed20c | 2268×1512 | 156.36 → 156.70 (+0.22%) | 160.15 → 153.41 (-4.21%) | 0.2380 → 0.2335 (-1.87%) |
| JXL 0ff5da49a712 | 2268×1512 | 97.30 → 94.23 (-3.16%) | 103.77 → 101.59 (-2.10%) | 0.2380 → 0.2511 (+5.52%) |
| **HEIC geometric mean** | 8 inputs | 559.25 → 550.36 (-1.59%) | 95.67 → 96.98 (+1.37%) | 26.4193 → 26.8225 (+1.53%) |
| **JXL geometric mean** | 8 inputs | 305.68 → 313.46 (+2.54%) | 237.92 → 234.56 (-1.41%) | 0.4750 → 0.4645 (-2.20%) |

### Public HEIC and JPEG XL files on macOS 26

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52566931264) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 165.46 → 178.25 (+7.73%) | 7.87 → 7.77 (-1.20%) | 0.2246 → 0.2432 (+8.26%) |
| HEIC 381c81913d9f | 8000×6000 | 989.30 → 1055.44 (+6.69%) | 1017.47 → 1134.20 (+11.47%) | 1040.0200 → 1086.6800 (+4.49%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 273.60 → 308.43 (+12.73%) | 263.11 → 241.51 (-8.21%) | 0.3168 → 0.3042 (-3.97%) |
| HEIC d4ca85af5574 | 4032×3024 | 626.69 → 615.29 (-1.82%) | 8.31 → 8.02 (-3.42%) | 8.1540 → 8.1018 (-0.64%) |
| HEIC 183072b6bdb7 | 3024×4032 | 952.95 → 868.00 (-8.91%) | 851.35 → 828.68 (-2.66%) | 847.4770 → 828.4195 (-2.25%) |
| HEIC 4a604f5f28de | 3000×4000 | 183.69 → 187.85 (+2.26%) | 3.95 → 4.01 (+1.48%) | 3.8244 → 3.7921 (-0.84%) |
| HEIC 6a185aa94b51 | 7008×4672 | 2171.30 → 2034.03 (-6.32%) | 109.45 → 120.37 (+9.97%) | 114.0415 → 113.2750 (-0.67%) |
| HEIC 7d677d740f93 | 3024×4032 | 709.22 → 704.92 (-0.61%) | 636.69 → 645.73 (+1.42%) | 600.4295 → 621.7925 (+3.56%) |
| JXL 69d2f377330a | 2268×1512 | 540.41 → 635.82 (+17.66%) | 494.17 → 588.07 (+19.00%) | 2.4846 → 1.8487 (-25.59%) |
| JXL e1772c603a30 | 2268×1512 | 537.84 → 540.91 (+0.57%) | 510.43 → 499.62 (-2.12%) | 1.4761 → 1.7635 (+19.47%) |
| JXL a30abf0a98a7 | 2268×1512 | 566.61 → 524.80 (-7.38%) | 549.46 → 501.77 (-8.68%) | 0.8996 → 0.8637 (-3.99%) |
| JXL b86339533a63 | 2268×1512 | 655.39 → 618.29 (-5.66%) | 616.30 → 620.37 (+0.66%) | 2.1160 → 1.5793 (-25.36%) |
| JXL f626d866323d | 2268×1512 | 547.93 → 547.24 (-0.13%) | 473.94 → 513.63 (+8.37%) | 1.4612 → 1.3832 (-5.34%) |
| JXL fc2f06a2c3ef | 2268×1512 | 253.12 → 253.84 (+0.28%) | 27.60 → 22.38 (-18.92%) | 0.2281 → 0.1554 (-31.89%) |
| JXL 9ecb01bed20c | 2268×1512 | 173.76 → 201.03 (+15.69%) | 152.36 → 162.64 (+6.75%) | 0.2454 → 0.2308 (-5.93%) |
| JXL 0ff5da49a712 | 2268×1512 | 111.05 → 112.00 (+0.85%) | 101.29 → 101.79 (+0.49%) | 0.2095 → 0.2239 (+6.86%) |
| **HEIC geometric mean** | 8 inputs | 543.07 → 549.78 (+1.24%) | 89.45 → 90.27 (+0.92%) | 24.5957 → 24.8222 (+0.92%) |
| **JXL geometric mean** | 8 inputs | 361.07 → 369.71 (+2.39%) | 253.86 → 254.15 (+0.11%) | 0.7669 → 0.6866 (-10.47%) |

## Opening files through the Apple viewer

The [file probe](../tools/stage25_mac_io.cpp) opens each input through the viewer’s native Media constructor. Each case ran in both orders, one alternating group per input. This is a different measurement from decoding the entire in-memory CPV-2 suite or starting the viewer and drawing through AppKit. Times are in ms. SD is the population standard deviation across four run medians. The repeated p95 is the mean of the slowest of five opens in each run.

### macOS 15 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 54.84 → 63.69 (+16.1%) | 0.55 → 0.49 (-9.6%) | 0.79 → 0.61 (-22.7%) | 0.07 → 0.02 |
| JPEG 24 MP progressive | 164.33 → 186.75 (+13.6%) | 149.36 → 158.06 (+5.8%) | 170.87 → 188.15 (+10.1%) | 14.53 → 12.39 |
| JPEG 48 MP baseline | 67.43 → 68.54 (+1.6%) | 71.42 → 65.40 (-8.4%) | 77.75 → 75.62 (-2.7%) | 17.23 → 12.00 |
| PNG 4 MP RGB | 20.50 → 19.96 (-2.7%) | 0.08 → 0.07 (-13.9%) | 0.11 → 0.11 (-0.4%) | 0.02 → 0.01 |
| PNG 12 MP RGBA | 37.92 → 42.51 (+12.1%) | 0.70 → 0.84 (+19.5%) | 0.74 → 1.08 (+46.0%) | 0.03 → 0.05 |
| WebP 4 MP lossless | 10.48 → 7.90 (-24.6%) | 0.15 → 0.16 (+9.4%) | 0.23 → 0.30 (+30.1%) | 0.02 → 0.04 |
| WebP 12 MP lossy | 85.96 → 87.16 (+1.4%) | 0.22 → 0.20 (-6.0%) | 0.31 → 0.29 (-6.4%) | 0.04 → 0.02 |
| HEIC 12 MP 8-bit | 94.70 → 88.87 (-6.2%) | 0.08 → 0.10 (+23.8%) | 0.16 → 0.15 (-8.1%) | 0.03 → 0.01 |
| HEIC 48 MP 10-bit | 295.99 → 325.16 (+9.9%) | 292.44 → 308.53 (+5.5%) | 316.88 → 336.32 (+6.1%) | 5.42 → 38.91 |
| AVIF 4 MP 8-bit | 107.10 → 104.03 (-2.9%) | 0.08 → 0.11 (+47.0%) | 0.09 → 0.19 (+99.7%) | 0.02 → 0.01 |
| AVIF 12 MP 10-bit | 195.68 → 191.37 (-2.2%) | 0.17 → 0.17 (-3.8%) | 0.26 → 0.20 (-23.8%) | 0.02 → 0.01 |
| JPEG XL 12 MP lossy | 40.53 → 31.90 (-21.3%) | 0.14 → 0.15 (+6.8%) | 0.18 → 0.18 (-3.3%) | 0.01 → 0.02 |
| JPEG XL 24 MP lossless | 29.84 → 37.65 (+26.2%) | 28.85 → 30.49 (+5.7%) | 31.58 → 32.14 (+1.8%) | 1.84 → 2.10 |
| BMP 12 MP | 9.99 → 19.85 (+98.6%) | 7.59 → 7.73 (+1.8%) | 9.72 → 9.62 (-1.0%) | 0.51 → 0.63 |
| BMP 48 MP | 30.67 → 60.37 (+96.8%) | 25.35 → 25.87 (+2.1%) | 32.51 → 35.65 (+9.7%) | 2.77 → 2.82 |

### macOS 26 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 64.04 → 76.69 (+19.8%) | 0.41 → 0.35 (-14.0%) | 0.83 → 0.94 (+12.9%) | 0.08 → 0.03 |
| JPEG 24 MP progressive | 182.18 → 180.50 (-0.9%) | 144.90 → 156.07 (+7.7%) | 168.39 → 183.83 (+9.2%) | 15.89 → 31.67 |
| JPEG 48 MP baseline | 78.00 → 79.86 (+2.4%) | 55.34 → 64.22 (+16.0%) | 64.43 → 73.72 (+14.4%) | 5.63 → 12.56 |
| PNG 4 MP RGB | 19.77 → 23.71 (+19.9%) | 0.10 → 0.10 (+4.6%) | 0.15 → 0.16 (+2.9%) | 0.01 → 0.03 |
| PNG 12 MP RGBA | 40.87 → 52.62 (+28.8%) | 0.50 → 0.53 (+4.4%) | 0.95 → 0.89 (-6.2%) | 0.01 → 0.06 |
| WebP 4 MP lossless | 10.11 → 13.67 (+35.3%) | 0.22 → 0.17 (-24.9%) | 0.33 → 0.22 (-32.9%) | 0.05 → 0.03 |
| WebP 12 MP lossy | 96.46 → 99.95 (+3.6%) | 0.20 → 0.21 (+7.0%) | 0.25 → 0.33 (+32.2%) | 0.02 → 0.03 |
| HEIC 12 MP 8-bit | 96.42 → 81.46 (-15.5%) | 0.09 → 0.14 (+46.7%) | 0.15 → 0.18 (+14.3%) | 0.01 → 0.05 |
| HEIC 48 MP 10-bit | 306.89 → 279.60 (-8.9%) | 244.12 → 244.77 (+0.3%) | 260.88 → 284.99 (+9.2%) | 39.47 → 24.42 |
| AVIF 4 MP 8-bit | 100.58 → 98.93 (-1.6%) | 0.08 → 0.08 (-0.8%) | 0.10 → 0.11 (+10.5%) | 0.01 → 0.02 |
| AVIF 12 MP 10-bit | 175.16 → 168.01 (-4.1%) | 0.17 → 0.16 (-7.4%) | 0.19 → 0.17 (-8.9%) | 0.02 → 0.01 |
| JPEG XL 12 MP lossy | 40.02 → 38.62 (-3.5%) | 0.17 → 0.14 (-14.6%) | 0.26 → 0.27 (+6.0%) | 0.04 → 0.01 |
| JPEG XL 24 MP lossless | 38.38 → 43.54 (+13.4%) | 25.43 → 26.46 (+4.1%) | 29.47 → 31.39 (+6.5%) | 7.27 → 6.19 |
| BMP 12 MP | 9.44 → 22.92 (+142.8%) | 4.51 → 4.48 (-0.7%) | 5.44 → 5.40 (-0.8%) | 1.23 → 0.45 |
| BMP 48 MP | 41.95 → 63.32 (+51.0%) | 17.54 → 17.54 (-0.0%) | 19.66 → 22.34 (+13.6%) | 3.45 → 2.22 |

### macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.5.8 → 1.5.9. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 | 1246.0 → 1335.7 (+7.20%) | 577.2 → 598.4 (+3.67%) | 11.0 → 10.9 (-1.14%) | 66.6 → 69.1 (+3.82%) |
| macOS 26 | 1300.2 → 1323.4 (+1.78%) | 493.8 → 515.4 (+4.38%) | 8.5 → 9.1 (+7.38%) | 56.0 → 58.5 (+4.57%) |

## Navigation in large folders

The [folder test](../tools/stage53_folder.cpp) populates a separate temporary folder for each run with 10,000 supported file names in eight formats, 1,000 unsupported files and 100 directories named like images. The files are empty. The test measures the native selectors without file decoding. It checks both neighbours, wraparound in both directions and list updates after insertion and rename. Windows may reuse its directory index while the change watch remains valid. The Mac reader scans the folder and keeps the two nearest entries.

The [Windows job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52558034912) and both Apple jobs run the two versions twice each in balanced order. In milliseconds, the first column is the mean first lookup, followed by the median and nearest-rank p95 of the 80 following lookups per version. The last column averages the first lookup after each change. Neither selector changed in this release. These first lookups are too variable to establish a change in performance.

| Host | First | Following | Following p95 | After change |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 23.2033 → 6.1142 | 0.0008 → 0.0008 | 0.0010 → 0.0010 | 3.8400 → 4.5261 |
| Windows ARM64 | 5.0252 → 5.0789 | 0.0013 → 0.0010 | 0.0025 → 0.0013 | 4.3533 → 4.2751 |
| macOS 15 arm64 | 19.0085 → 16.5192 | 16.2159 → 15.8973 | 20.5983 → 17.5431 | 16.6331 → 18.0298 |
| macOS 26 arm64 | 17.0759 → 17.7708 | 15.7470 → 15.3224 | 21.3312 → 16.5416 | 16.7534 → 16.5449 |

## Large raster and animation checks

The [large raster test](../tests/large_raster_tests.cpp) streams generated 24-bit BMP input. The table shows a single 256 px thumbnail request per size and version in ms. Maximum read size did not increase and stayed at or below 510,000 bytes. The same suite verifies full-size crops, an overview and viewport access. These single timings indicate scale and can vary substantially.

| Host | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 33.95 → 35.22 | 43.05 → 42.72 | 70.74 → 70.85 | 140.96 → 142.05 |
| Windows ARM64 | 61.99 → 67.85 | 79.21 → 79.33 | 114.21 → 113.67 | 226.85 → 227.38 |
| macOS 15 arm64 | 39.13 → 47.00 | 50.23 → 48.89 | 94.42 → 71.79 | 180.39 → 158.39 |
| macOS 26 arm64 | 70.22 → 53.06 | 66.00 → 57.25 | 112.12 → 123.13 | 237.83 → 228.69 |

The [frame test](../tests/stage28_render.cpp) times in-memory rendering. Each value in ms is the average of the two per-run medians. Pixel fingerprints matched in every rendering, focus and colour probe. This measures rendering cost separately from playback pacing.

| Host | GIF | APNG | WebP | SVG motion | Lottie motion |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.196 → 0.192 | 0.099 → 0.094 | 0.297 → 0.284 | 0.826 → 0.823 | 0.263 → 0.186 |
| Windows ARM64 | 0.362 → 0.363 | 0.107 → 0.107 | 0.419 → 0.411 | 0.973 → 0.956 | 0.060 → 0.059 |
| macOS 15 arm64 | 0.320 → 0.311 | 0.081 → 0.076 | 0.261 → 0.267 | 0.507 → 0.501 | 0.066 → 0.066 |
| macOS 26 arm64 | 0.329 → 0.311 | 0.091 → 0.096 | 0.297 → 0.295 | 0.538 → 0.496 | 0.083 → 0.070 |

In the [Apple surface test](../tests/stage34_apple.cpp), the animation player advances through 12 GIF frames. The test retains the first 12 surfaces across 16 further loops, releases the player and verifies all retained pixels. Values are the median of four per-run medians and of four per-run maxima, in ms per loop.

| Host | Median | Maximum |
| --- | ---: | ---: |
| macOS 15 arm64 | 0.315 → 0.318 | 0.929 → 1.051 |
| macOS 26 arm64 | 0.394 → 0.378 | 1.345 → 1.681 |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The HEIC and AVIF thumbnail cases are 12 MP and 4 MP respectively, both 8-bit. JPEG XL is 12 MP lossy. The labels correspond to CPV-2 inputs 4, 7, 9 and 11. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | PNG 96 px | 34.76 → 33.62 (-3.3%) | 0.55 → 0.49 (-11.5%) | 0.81 → 0.72 (-11.2%) | 0.17 → 0.04 |
| macOS 15 arm64 | PNG 128 px | 34.86 → 34.43 (-1.3%) | 0.51 → 0.50 (-2.2%) | 0.74 → 0.71 (-4.0%) | 0.04 → 0.03 |
| macOS 15 arm64 | PNG 256 px | 33.17 → 36.21 (+9.2%) | 0.49 → 0.49 (+0.7%) | 0.76 → 0.72 (-4.3%) | 0.04 → 0.05 |
| macOS 15 arm64 | PNG 512 px | 35.99 → 34.58 (-3.9%) | 0.58 → 0.58 (+0.3%) | 0.86 → 0.83 (-4.1%) | 0.08 → 0.05 |
| macOS 15 arm64 | PNG 1024 px | 35.69 → 36.78 (+3.1%) | 0.93 → 0.93 (+0.4%) | 1.15 → 1.23 (+6.2%) | 0.16 → 0.06 |
| macOS 15 arm64 | HEIC 96 px | 87.99 → 75.69 (-14.0%) | 0.0142 → 0.0131 (-7.846%) | 0.0650 → 0.0746 (+14.881%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 128 px | 88.29 → 80.50 (-8.8%) | 0.0172 → 0.0164 (-4.846%) | 0.0929 → 0.0811 (-12.740%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 256 px | 92.12 → 78.36 (-14.9%) | 0.0255 → 0.0171 (-32.951%) | 0.0884 → 0.0965 (+9.229%) | 0.01 → 0.00 |
| macOS 15 arm64 | HEIC 512 px | 90.08 → 77.82 (-13.6%) | 0.0363 → 0.0317 (-12.465%) | 0.16 → 0.17 (+5.4%) | 0.01 → 0.00 |
| macOS 15 arm64 | HEIC 1024 px | 95.68 → 85.22 (-10.9%) | 0.39 → 0.32 (-18.5%) | 0.52 → 0.51 (-3.1%) | 0.08 → 0.08 |
| macOS 15 arm64 | AVIF 96 px | 97.45 → 97.23 (-0.2%) | 0.0272 → 0.0264 (-3.061%) | 0.0855 → 0.1066 (+24.707%) | 0.01 → 0.01 |
| macOS 15 arm64 | AVIF 128 px | 101.84 → 99.46 (-2.3%) | 0.0199 → 0.0361 (+80.841%) | 0.0774 → 0.1043 (+34.796%) | 0.00 → 0.02 |
| macOS 15 arm64 | AVIF 256 px | 99.02 → 100.39 (+1.4%) | 0.0218 → 0.0213 (-2.152%) | 0.0997 → 0.1305 (+30.867%) | 0.00 → 0.00 |
| macOS 15 arm64 | AVIF 512 px | 104.42 → 98.02 (-6.1%) | 0.0418 → 0.0569 (+36.191%) | 0.16 → 0.18 (+14.5%) | 0.01 → 0.03 |
| macOS 15 arm64 | AVIF 1024 px | 117.49 → 104.74 (-10.8%) | 0.45 → 0.39 (-13.4%) | 0.70 → 0.46 (-34.1%) | 0.11 → 0.05 |
| macOS 15 arm64 | JPEG XL 96 px | 23.79 → 24.88 (+4.6%) | 0.0667 → 0.0386 (-42.217%) | 0.21 → 0.14 (-33.1%) | 0.04 → 0.01 |
| macOS 15 arm64 | JPEG XL 128 px | 24.68 → 24.53 (-0.6%) | 0.0398 → 0.0454 (+14.168%) | 0.14 → 0.16 (+17.2%) | 0.01 → 0.01 |
| macOS 15 arm64 | JPEG XL 256 px | 24.15 → 23.46 (-2.9%) | 0.0388 → 0.0421 (+8.453%) | 0.19 → 0.19 (+2.6%) | 0.00 → 0.01 |
| macOS 15 arm64 | JPEG XL 512 px | 23.71 → 23.87 (+0.7%) | 0.0585 → 0.0542 (-7.403%) | 0.22 → 0.22 (+0.8%) | 0.00 → 0.00 |
| macOS 15 arm64 | JPEG XL 1024 px | 32.44 → 28.56 (-12.0%) | 0.29 → 0.30 (+2.6%) | 0.43 → 0.46 (+6.8%) | 0.02 → 0.03 |
| macOS 26 arm64 | PNG 96 px | 47.52 → 39.75 (-16.4%) | 0.42 → 0.31 (-26.3%) | 0.64 → 0.78 (+22.4%) | 0.17 → 0.02 |
| macOS 26 arm64 | PNG 128 px | 41.98 → 36.94 (-12.0%) | 0.38 → 0.32 (-17.2%) | 0.65 → 0.82 (+26.5%) | 0.10 → 0.06 |
| macOS 26 arm64 | PNG 256 px | 41.89 → 41.57 (-0.8%) | 0.46 → 0.39 (-14.6%) | 1.12 → 0.89 (-20.9%) | 0.19 → 0.06 |
| macOS 26 arm64 | PNG 512 px | 40.80 → 37.84 (-7.2%) | 0.61 → 0.36 (-41.4%) | 0.82 → 0.85 (+3.9%) | 0.22 → 0.06 |
| macOS 26 arm64 | PNG 1024 px | 46.33 → 42.25 (-8.8%) | 0.51 → 0.62 (+22.7%) | 0.99 → 0.99 (+0.5%) | 0.03 → 0.20 |
| macOS 26 arm64 | HEIC 96 px | 75.04 → 62.71 (-16.4%) | 0.0345 → 0.0165 (-52.252%) | 0.1366 → 0.0723 (-47.050%) | 0.02 → 0.00 |
| macOS 26 arm64 | HEIC 128 px | 79.52 → 61.75 (-22.3%) | 0.0197 → 0.0166 (-15.873%) | 0.0995 → 0.0722 (-27.444%) | 0.00 → 0.00 |
| macOS 26 arm64 | HEIC 256 px | 73.24 → 68.85 (-6.0%) | 0.0199 → 0.0267 (+34.732%) | 0.0901 → 0.1230 (+36.599%) | 0.00 → 0.01 |
| macOS 26 arm64 | HEIC 512 px | 71.48 → 73.98 (+3.5%) | 0.0486 → 0.0341 (-29.888%) | 0.25 → 0.22 (-10.5%) | 0.03 → 0.01 |
| macOS 26 arm64 | HEIC 1024 px | 77.61 → 79.38 (+2.3%) | 0.23 → 0.12 (-46.3%) | 0.45 → 0.21 (-52.4%) | 0.15 → 0.03 |
| macOS 26 arm64 | AVIF 96 px | 84.93 → 99.93 (+17.7%) | 0.0196 → 0.0239 (+21.698%) | 0.0942 → 0.1151 (+22.180%) | 0.00 → 0.00 |
| macOS 26 arm64 | AVIF 128 px | 84.84 → 90.56 (+6.7%) | 0.0196 → 0.0190 (-2.872%) | 0.1030 → 0.0882 (-14.362%) | 0.00 → 0.00 |
| macOS 26 arm64 | AVIF 256 px | 88.75 → 85.95 (-3.2%) | 0.0241 → 0.0419 (+73.845%) | 0.0918 → 0.2161 (+135.394%) | 0.00 → 0.03 |
| macOS 26 arm64 | AVIF 512 px | 89.07 → 90.80 (+1.9%) | 0.0410 → 0.0463 (+12.990%) | 0.16 → 0.13 (-15.0%) | 0.01 → 0.01 |
| macOS 26 arm64 | AVIF 1024 px | 85.95 → 102.20 (+18.9%) | 0.12 → 0.15 (+22.2%) | 0.56 → 0.63 (+11.7%) | 0.02 → 0.03 |
| macOS 26 arm64 | JPEG XL 96 px | 29.35 → 23.22 (-20.9%) | 0.0989 → 0.0598 (-39.545%) | 0.23 → 0.17 (-22.9%) | 0.04 → 0.03 |
| macOS 26 arm64 | JPEG XL 128 px | 24.28 → 23.71 (-2.3%) | 0.0593 → 0.0538 (-9.308%) | 0.16 → 0.15 (-8.6%) | 0.03 → 0.03 |
| macOS 26 arm64 | JPEG XL 256 px | 28.22 → 26.39 (-6.5%) | 0.0457 → 0.0648 (+41.806%) | 0.15 → 0.29 (+96.0%) | 0.00 → 0.04 |
| macOS 26 arm64 | JPEG XL 512 px | 22.42 → 24.80 (+10.6%) | 0.0584 → 0.0998 (+70.857%) | 0.17 → 0.25 (+40.8%) | 0.01 → 0.07 |
| macOS 26 arm64 | JPEG XL 1024 px | 32.14 → 31.50 (-2.0%) | 0.20 → 0.14 (-30.6%) | 0.47 → 0.55 (+16.7%) | 0.12 → 0.02 |

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. Throughput is in GPix/s. Both versions report the recorded rate directly in this unit. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 40.49 → 42.41 (+4.8%) | 41.01 → 43.76 (+6.7%) | 0.24 → 3.41 | 0.296411 → 0.284759 (-3.9%) |
| JPEG 24 MP progressive | 147.79 → 148.70 (+0.6%) | 158.17 → 167.08 (+5.6%) | 1.15 → 3.71 | 0.162399 → 0.161499 (-0.6%) |
| JPEG 48 MP baseline | 97.77 → 97.12 (-0.7%) | 110.71 → 107.75 (-2.7%) | 1.13 → 0.06 | 0.490999 → 0.494221 (+0.7%) |
| PNG 4 MP RGB | 9.33 → 9.69 (+3.9%) | 9.48 → 10.86 (+14.6%) | 0.02 → 0.11 | 0.428791 → 0.412760 (-3.7%) |
| PNG 12 MP RGBA | 50.47 → 51.30 (+1.7%) | 51.67 → 72.43 (+40.2%) | 0.11 → 0.58 | 0.237778 → 0.233944 (-1.6%) |
| WebP 4 MP lossless | 2.09 → 2.10 (+0.2%) | 2.30 → 2.13 (-7.2%) | 0.01 → 0.01 | 1.911149 → 1.907280 (-0.2%) |
| WebP 12 MP lossy | 93.03 → 91.50 (-1.7%) | 94.93 → 97.57 (+2.8%) | 1.23 → 0.25 | 0.129009 → 0.131153 (+1.7%) |
| HEIC 12 MP 8-bit | 84.05 → 72.25 (-14.0%) | 86.30 → 74.97 (-13.1%) | 11.15 → 0.32 | 0.145321 → 0.166092 (+14.3%) |
| HEIC 48 MP 10-bit | 365.54 → 323.01 (-11.6%) | 382.37 → 353.95 (-7.4%) | 42.68 → 0.76 | 0.133128 → 0.148602 (+11.6%) |
| AVIF 4 MP 8-bit | 122.98 → 122.43 (-0.5%) | 125.07 → 139.15 (+11.3%) | 0.55 → 0.85 | 0.032525 → 0.032673 (+0.5%) |
| AVIF 12 MP 10-bit | 268.82 → 254.73 (-5.2%) | 309.39 → 265.86 (-14.1%) | 1.00 → 2.04 | 0.044641 → 0.047112 (+5.5%) |
| JPEG XL 12 MP lossy | 22.74 → 23.46 (+3.2%) | 23.57 → 24.54 (+4.1%) | 0.25 → 0.65 | 0.527840 → 0.511809 (-3.0%) |
| JPEG XL 24 MP lossless | 59.83 → 59.33 (-0.8%) | 65.32 → 64.24 (-1.7%) | 4.59 → 0.67 | 0.403543 → 0.404536 (+0.2%) |
| BMP 12 MP | 6.35 → 6.64 (+4.7%) | 6.92 → 7.35 (+6.1%) | 0.04 → 0.31 | 1.890564 → 1.810302 (-4.2%) |
| BMP 48 MP | 24.39 → 24.14 (-1.0%) | 26.22 → 28.03 (+6.9%) | 0.10 → 0.31 | 1.967879 → 1.988449 (+1.0%) |
| JPEG 256 px | 13.69 → 13.96 (+2.0%) | 14.71 → 14.21 (-3.4%) | 0.06 → 0.01 | 0.003590 → 0.003520 (-1.9%) |
| PNG 256 px | 38.41 → 39.07 (+1.7%) | 43.73 → 39.44 (-9.8%) | 0.38 → 0.26 | 0.001280 → 0.001258 (-1.7%) |
| WebP 256 px | 97.19 → 98.21 (+1.1%) | 104.14 → 111.81 (+7.4%) | 0.17 → 2.38 | 0.000506 → 0.000501 (-1.0%) |
| HEIC 256 px | 80.87 → 80.88 (+0.0%) | 90.42 → 97.74 (+8.1%) | 1.60 → 1.77 | 0.000608 → 0.000608 (-0.0%) |
| AVIF 256 px | 125.03 → 123.89 (-0.9%) | 134.15 → 127.59 (-4.9%) | 0.05 → 0.79 | 0.000524 → 0.000529 (+0.9%) |
| JPEG XL 256 px | 27.33 → 27.66 (+1.2%) | 30.84 → 28.78 (-6.7%) | 0.09 → 0.25 | 0.001798 → 0.001777 (-1.2%) |
| GIF 256 px | 1.07 → 1.04 (-2.7%) | 1.12 → 1.07 (-4.3%) | 0.02 → 0.00 | 0.045804 → 0.047069 (+2.8%) |
| Animated WebP 256 px | 5.24 → 5.21 (-0.6%) | 5.48 → 5.37 (-2.0%) | 0.18 → 0.00 | 0.007038 → 0.007074 (+0.5%) |
| APNG 256 px | 5.60 → 5.57 (-0.6%) | 5.73 → 5.62 (-1.9%) | 0.10 → 0.05 | 0.006580 → 0.006616 (+0.5%) |
| BMP 256 px | 6.43 → 6.69 (+4.1%) | 6.56 → 7.40 (+12.8%) | 0.02 → 0.33 | 0.007643 → 0.007362 (-3.7%) |
| GIF 800 x 600 | 1.43 → 1.68 (+17.3%) | 1.66 → 1.81 (+8.9%) | 0.13 → 0.11 | 4.051641 → 3.437147 (-15.2%) |
| Animated WebP 1080p | 6.43 → 6.55 (+1.9%) | 6.67 → 6.78 (+1.6%) | 0.01 → 0.08 | 3.868902 → 3.798618 (-1.8%) |
| APNG 1080p | 17.30 → 17.50 (+1.1%) | 17.52 → 20.25 (+15.6%) | 0.26 → 0.16 | 1.438656 → 1.422351 (-1.1%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 57.49 → 57.66 (+0.3%) | 57.67 → 58.20 (+0.9%) | 0.20 → 0.29 | 0.208728 → 0.208111 (-0.3%) |
| JPEG 24 MP progressive | 155.90 → 156.69 (+0.5%) | 156.80 → 158.45 (+1.1%) | 0.40 → 0.34 | 0.153942 → 0.153173 (-0.5%) |
| JPEG 48 MP baseline | 86.91 → 84.98 (-2.2%) | 93.62 → 86.11 (-8.0%) | 2.84 → 0.14 | 0.552889 → 0.564838 (+2.2%) |
| PNG 4 MP RGB | 8.41 → 8.51 (+1.1%) | 8.48 → 8.64 (+1.9%) | 0.01 → 0.05 | 0.475382 → 0.470231 (-1.1%) |
| PNG 12 MP RGBA | 55.65 → 56.06 (+0.8%) | 55.85 → 56.49 (+1.1%) | 0.16 → 0.01 | 0.215652 → 0.214042 (-0.7%) |
| WebP 4 MP lossless | 1.79 → 1.83 (+2.6%) | 1.80 → 1.85 (+2.8%) | 0.01 → 0.05 | 2.240635 → 2.184199 (-2.5%) |
| WebP 12 MP lossy | 82.72 → 82.56 (-0.2%) | 83.42 → 82.78 (-0.8%) | 0.01 → 0.08 | 0.145067 → 0.145345 (+0.2%) |
| HEIC 12 MP 8-bit | 92.90 → 93.88 (+1.1%) | 93.87 → 95.15 (+1.4%) | 0.39 → 0.08 | 0.129179 → 0.127819 (-1.1%) |
| HEIC 48 MP 10-bit | 396.00 → 395.25 (-0.2%) | 397.00 → 408.05 (+2.8%) | 0.03 → 1.24 | 0.121212 → 0.121444 (+0.2%) |
| AVIF 4 MP 8-bit | 147.05 → 147.07 (+0.0%) | 148.79 → 147.37 (-1.0%) | 0.03 → 0.06 | 0.027202 → 0.027198 (-0.0%) |
| AVIF 12 MP 10-bit | 284.34 → 283.87 (-0.2%) | 286.78 → 284.28 (-0.9%) | 0.03 → 0.16 | 0.042203 → 0.042273 (+0.2%) |
| JPEG XL 12 MP lossy | 22.68 → 22.89 (+0.9%) | 23.23 → 23.22 (-0.0%) | 0.28 → 0.01 | 0.529164 → 0.524271 (-0.9%) |
| JPEG XL 24 MP lossless | 33.72 → 34.84 (+3.3%) | 34.83 → 36.43 (+4.6%) | 0.79 → 0.07 | 0.712194 → 0.688917 (-3.3%) |
| BMP 12 MP | 6.10 → 6.01 (-1.5%) | 6.19 → 6.21 (+0.4%) | 0.11 → 0.06 | 1.968835 → 1.998502 (+1.5%) |
| BMP 48 MP | 25.30 → 24.90 (-1.6%) | 25.86 → 25.27 (-2.3%) | 0.03 → 0.04 | 1.897190 → 1.927824 (+1.6%) |
| JPEG 256 px | 18.98 → 19.31 (+1.7%) | 19.07 → 19.35 (+1.5%) | 0.01 → 0.62 | 0.002590 → 0.002548 (-1.6%) |
| PNG 256 px | 66.41 → 66.50 (+0.1%) | 66.84 → 66.99 (+0.2%) | 0.22 → 0.04 | 0.000740 → 0.000739 (-0.1%) |
| WebP 256 px | 85.96 → 85.95 (-0.0%) | 86.54 → 86.38 (-0.2%) | 0.04 → 0.02 | 0.000572 → 0.000572 (+0.0%) |
| HEIC 256 px | 100.31 → 100.16 (-0.1%) | 102.01 → 100.56 (-1.4%) | 0.06 → 0.08 | 0.000490 → 0.000491 (+0.2%) |
| AVIF 256 px | 152.72 → 153.02 (+0.2%) | 153.36 → 153.39 (+0.0%) | 0.06 → 0.13 | 0.000429 → 0.000428 (-0.2%) |
| JPEG XL 256 px | 25.41 → 25.51 (+0.4%) | 26.10 → 25.79 (-1.2%) | 0.05 → 0.13 | 0.001934 → 0.001926 (-0.4%) |
| GIF 256 px | 0.89 → 0.89 (-0.5%) | 0.93 → 0.92 (-0.8%) | 0.01 → 0.00 | 0.055181 → 0.055434 (+0.5%) |
| Animated WebP 256 px | 6.11 → 6.16 (+0.8%) | 6.34 → 6.41 (+1.2%) | 0.02 → 0.03 | 0.006037 → 0.005988 (-0.8%) |
| APNG 256 px | 9.42 → 9.67 (+2.6%) | 9.74 → 9.77 (+0.3%) | 0.08 → 0.01 | 0.003912 → 0.003811 (-2.6%) |
| BMP 256 px | 7.33 → 7.17 (-2.2%) | 8.20 → 7.56 (-7.7%) | 0.12 → 0.00 | 0.006705 → 0.006851 (+2.2%) |
| GIF 800 x 600 | 1.40 → 1.45 (+3.8%) | 1.45 → 1.57 (+7.9%) | 0.02 → 0.04 | 4.112442 → 3.963212 (-3.6%) |
| Animated WebP 1080p | 5.51 → 5.48 (-0.6%) | 5.56 → 5.83 (+5.0%) | 0.01 → 0.02 | 4.513967 → 4.541769 (+0.6%) |
| APNG 1080p | 25.04 → 24.65 (-1.6%) | 25.34 → 27.94 (+10.3%) | 0.01 → 0.00 | 0.993835 → 1.009643 (+1.6%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 48.98 → 41.22 (-15.8%) | 53.70 → 47.63 (-11.3%) | 2.03 → 6.42 | 0.245417 → 0.299036 (+21.8%) |
| JPEG 24 MP progressive | 161.28 → 141.31 (-12.4%) | 182.10 → 149.33 (-18.0%) | 6.72 → 15.13 | 0.149063 → 0.171743 (+15.2%) |
| JPEG 48 MP baseline | 83.42 → 73.70 (-11.7%) | 120.25 → 91.61 (-23.8%) | 10.27 → 4.14 | 0.584366 → 0.653336 (+11.8%) |
| PNG 4 MP RGB | 6.01 → 5.71 (-5.0%) | 7.61 → 5.96 (-21.7%) | 0.21 → 0.41 | 0.666606 → 0.704733 (+5.7%) |
| PNG 12 MP RGBA | 42.86 → 36.66 (-14.5%) | 47.21 → 41.28 (-12.6%) | 1.96 → 1.36 | 0.280519 → 0.327779 (+16.8%) |
| WebP 4 MP lossless | 1.86 → 1.50 (-18.9%) | 2.27 → 1.92 (-15.4%) | 0.14 → 0.29 | 2.167244 → 2.773319 (+28.0%) |
| WebP 12 MP lossy | 92.54 → 81.32 (-12.1%) | 119.90 → 86.36 (-28.0%) | 6.39 → 6.62 | 0.130332 → 0.148500 (+13.9%) |
| HEIC 12 MP 8-bit | 80.45 → 74.51 (-7.4%) | 97.40 → 87.85 (-9.8%) | 5.51 → 8.98 | 0.149874 → 0.163230 (+8.9%) |
| HEIC 48 MP 10-bit | 337.58 → 317.09 (-6.1%) | 355.68 → 354.39 (-0.4%) | 28.96 → 22.85 | 0.143200 → 0.152108 (+6.2%) |
| AVIF 4 MP 8-bit | 101.35 → 94.34 (-6.9%) | 105.11 → 102.00 (-3.0%) | 5.54 → 7.91 | 0.039591 → 0.042679 (+7.8%) |
| AVIF 12 MP 10-bit | 224.22 → 212.05 (-5.4%) | 246.76 → 226.55 (-8.2%) | 17.15 → 11.79 | 0.053829 → 0.056761 (+5.4%) |
| JPEG XL 12 MP lossy | 23.23 → 24.65 (+6.1%) | 25.49 → 34.44 (+35.1%) | 1.21 → 2.61 | 0.517923 → 0.492206 (-5.0%) |
| JPEG XL 24 MP lossless | 30.50 → 31.49 (+3.3%) | 32.79 → 40.02 (+22.0%) | 1.29 → 3.38 | 0.788335 → 0.771354 (-2.2%) |
| BMP 12 MP | 7.23 → 6.36 (-12.0%) | 8.74 → 8.31 (-5.0%) | 1.39 → 1.31 | 1.721497 → 1.956445 (+13.6%) |
| BMP 48 MP | 28.74 → 26.28 (-8.5%) | 49.87 → 31.84 (-36.2%) | 2.52 → 2.22 | 1.683243 → 1.839050 (+9.3%) |
| JPEG 256 px | 18.32 → 19.34 (+5.6%) | 19.71 → 22.59 (+14.6%) | 1.68 → 2.04 | 0.002706 → 0.002570 (-5.0%) |
| PNG 256 px | 39.58 → 34.94 (-11.7%) | 43.87 → 40.28 (-8.2%) | 3.14 → 2.14 | 0.001250 → 0.001412 (+13.0%) |
| WebP 256 px | 89.48 → 89.41 (-0.1%) | 99.94 → 93.86 (-6.1%) | 3.82 → 6.47 | 0.000550 → 0.000553 (+0.4%) |
| HEIC 256 px | 84.59 → 84.17 (-0.5%) | 94.39 → 97.19 (+3.0%) | 9.30 → 6.32 | 0.000588 → 0.000587 (-0.1%) |
| AVIF 256 px | 100.53 → 114.25 (+13.6%) | 107.96 → 123.96 (+14.8%) | 6.84 → 13.02 | 0.000655 → 0.000582 (-11.2%) |
| JPEG XL 256 px | 26.89 → 26.70 (-0.7%) | 29.02 → 30.45 (+4.9%) | 1.76 → 1.28 | 0.001835 → 0.001845 (+0.5%) |
| GIF 256 px | 0.94 → 1.13 (+19.8%) | 1.22 → 1.32 (+8.3%) | 0.24 → 0.24 | 0.056098 → 0.045401 (-19.1%) |
| Animated WebP 256 px | 4.09 → 4.32 (+5.8%) | 4.55 → 5.24 (+15.2%) | 0.50 → 0.67 | 0.009167 → 0.008765 (-4.4%) |
| APNG 256 px | 5.59 → 6.65 (+19.0%) | 6.13 → 8.58 (+40.1%) | 0.35 → 0.95 | 0.006624 → 0.005669 (-14.4%) |
| BMP 256 px | 4.76 → 5.25 (+10.2%) | 5.19 → 5.90 (+13.7%) | 0.34 → 0.19 | 0.010371 → 0.009372 (-9.6%) |
| GIF 800 x 600 | 1.36 → 1.33 (-2.5%) | 1.66 → 1.62 (-2.5%) | 0.25 → 0.29 | 4.380085 → 4.533352 (+3.5%) |
| Animated WebP 1080p | 9.08 → 9.68 (+6.5%) | 11.50 → 12.21 (+6.2%) | 0.57 → 0.88 | 2.750262 → 2.591149 (-5.8%) |
| APNG 1080p | 23.72 → 24.78 (+4.4%) | 28.12 → 28.36 (+0.8%) | 2.97 → 1.28 | 1.064967 → 1.006915 (-5.5%) |

### macOS 26 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 39.52 → 37.06 (-6.2%) | 51.77 → 38.99 (-24.7%) | 8.71 → 11.37 | 0.321228 → 0.348366 (+8.4%) |
| JPEG 24 MP progressive | 152.32 → 122.76 (-19.4%) | 184.84 → 139.25 (-24.7%) | 15.38 → 10.94 | 0.159267 → 0.197236 (+23.8%) |
| JPEG 48 MP baseline | 70.41 → 52.89 (-24.9%) | 93.92 → 63.30 (-32.6%) | 12.45 → 6.84 | 0.706127 → 0.922889 (+30.7%) |
| PNG 4 MP RGB | 4.73 → 4.29 (-9.3%) | 5.58 → 4.61 (-17.4%) | 0.23 → 0.51 | 0.847053 → 0.943358 (+11.4%) |
| PNG 12 MP RGBA | 33.49 → 38.65 (+15.4%) | 36.32 → 54.74 (+50.7%) | 1.17 → 3.70 | 0.358758 → 0.313305 (-12.7%) |
| WebP 4 MP lossless | 0.72 → 0.40 (-44.3%) | 0.90 → 0.92 (+2.1%) | 0.38 → 0.01 | 7.098209 → 9.993131 (+40.8%) |
| WebP 12 MP lossy | 81.83 → 80.20 (-2.0%) | 91.89 → 90.39 (-1.6%) | 9.24 → 6.61 | 0.148429 → 0.150668 (+1.5%) |
| HEIC 12 MP 8-bit | 72.76 → 68.15 (-6.3%) | 84.08 → 114.21 (+35.8%) | 12.88 → 7.47 | 0.170276 → 0.178218 (+4.7%) |
| HEIC 48 MP 10-bit | 267.43 → 272.52 (+1.9%) | 327.01 → 322.26 (-1.5%) | 31.47 → 27.34 | 0.181803 → 0.178049 (-2.1%) |
| AVIF 4 MP 8-bit | 92.70 → 88.30 (-4.7%) | 107.41 → 107.94 (+0.5%) | 10.32 → 5.51 | 0.043705 → 0.045472 (+4.0%) |
| AVIF 12 MP 10-bit | 185.87 → 203.62 (+9.5%) | 228.50 → 250.19 (+9.5%) | 22.07 → 26.49 | 0.065534 → 0.060079 (-8.3%) |
| JPEG XL 12 MP lossy | 17.87 → 21.81 (+22.1%) | 22.47 → 26.03 (+15.8%) | 4.06 → 5.87 | 0.703275 → 0.593427 (-15.6%) |
| JPEG XL 24 MP lossless | 20.98 → 22.22 (+5.9%) | 26.25 → 25.99 (-1.0%) | 2.93 → 4.05 | 1.168305 → 1.116123 (-4.5%) |
| BMP 12 MP | 3.48 → 3.75 (+7.9%) | 4.09 → 4.18 (+2.3%) | 0.80 → 0.57 | 3.613429 → 3.275864 (-9.3%) |
| BMP 48 MP | 13.04 → 14.38 (+10.3%) | 16.11 → 16.65 (+3.3%) | 2.00 → 1.93 | 3.765267 → 3.406326 (-9.5%) |
| JPEG 256 px | 19.76 → 22.07 (+11.7%) | 21.43 → 28.24 (+31.8%) | 2.86 → 3.48 | 0.002534 → 0.002285 (-9.8%) |
| PNG 256 px | 36.87 → 40.90 (+10.9%) | 40.79 → 46.61 (+14.3%) | 8.56 → 4.33 | 0.001394 → 0.001217 (-12.7%) |
| WebP 256 px | 70.13 → 88.41 (+26.1%) | 78.47 → 106.55 (+35.8%) | 3.88 → 10.49 | 0.000703 → 0.000564 (-19.7%) |
| HEIC 256 px | 55.45 → 66.92 (+20.7%) | 66.21 → 75.08 (+13.4%) | 3.62 → 7.83 | 0.000890 → 0.000745 (-16.4%) |
| AVIF 256 px | 91.39 → 101.40 (+11.0%) | 117.61 → 116.85 (-0.6%) | 12.14 → 12.59 | 0.000729 → 0.000655 (-10.1%) |
| JPEG XL 256 px | 20.57 → 21.69 (+5.5%) | 22.82 → 28.11 (+23.2%) | 5.38 → 3.99 | 0.002525 → 0.002352 (-6.8%) |
| GIF 256 px | 0.65 → 0.52 (-19.9%) | 0.76 → 0.58 (-23.2%) | 0.28 → 0.14 | 0.088504 → 0.100823 (+13.9%) |
| Animated WebP 256 px | 1.84 → 2.05 (+11.4%) | 2.43 → 2.37 (-2.4%) | 0.23 → 0.33 | 0.020363 → 0.018423 (-9.5%) |
| APNG 256 px | 5.16 → 5.64 (+9.4%) | 6.11 → 7.28 (+19.2%) | 1.13 → 1.77 | 0.007458 → 0.007053 (-5.4%) |
| BMP 256 px | 3.92 → 4.76 (+21.5%) | 4.51 → 5.71 (+26.6%) | 1.06 → 1.94 | 0.013290 → 0.012123 (-8.8%) |
| GIF 800 x 600 | 1.14 → 0.98 (-14.2%) | 1.61 → 2.12 (+31.6%) | 0.20 → 0.17 | 5.219839 → 6.114054 (+17.1%) |
| Animated WebP 1080p | 5.20 → 4.84 (-7.1%) | 6.87 → 6.81 (-0.9%) | 1.40 → 0.58 | 5.147243 → 5.230828 (+1.6%) |
| APNG 1080p | 19.08 → 18.13 (-5.0%) | 31.91 → 21.00 (-34.2%) | 2.04 → 2.65 | 1.319771 → 1.403204 (+6.3%) |

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.5.9) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52585511581)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.5.8 and skipped the update from 1.5.9.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.5.9-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.9/ClassicPhotoViewer-1.5.9-Windows-ARM64-source.zip) | 1875537 | `3647947ceacb955f36e4dbb173479b07d2f5a2ef9d6c26782140b7f443689841` |
| [ClassicPhotoViewer-1.5.9-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.9/ClassicPhotoViewer-1.5.9-Windows-x64-AMD64-source.zip) | 1876589 | `4a3bb7d5e40a6149d4cb263b8fe9598a6184abfe78356d01ad7f9bdb065e0212` |
| [ClassicPhotoViewer-1.5.9-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.9/ClassicPhotoViewer-1.5.9-macOS-Apple-silicon-arm64-source.zip) | 1727992 | `14b52bc89e0f378ac8303a49abac92ece2d758d2c5a5985de0c6a3d10c31be2c` |
| [ClassicPhotoViewer-1.5.9-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.9/ClassicPhotoViewer-1.5.9-macOS-Apple-silicon-arm64.pkg) | 6156445 | `6413886b6f6b4cc8940baa82a66fd853369b5b44c36e1fec4558964d42d566b0` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.9/ClassicPhotoViewerSetup-arm64.exe) | 13364224 | `fac3cc6fcab6431ce0ae9013b6ba7347fc2424038af16b0a7fe8954a115acc28` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.9/ClassicPhotoViewerSetup.exe) | 14047232 | `1df04d84428621e5a832a06374024d5b54db97ed2cc48a081eff4fec9c8d56c5` |
