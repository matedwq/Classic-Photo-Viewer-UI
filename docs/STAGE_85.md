# Stage 85 · Classic Photo Viewer UI 1.8.0

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.8.0) · [Roadmap](ROADMAP_AFTER_1.7.0.md) · [Source under test](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/59ae68c0a80833bd3b23b3cad890411c67eb9cdde5d706f14eb4dc98cdda23d9)

Except for the three-version cycle comparison, the tables compare 1.7.9 → 1.8.0. Lower latency and memory are better. Higher GPix/s and benchmark scores are better. The viewer, thumbnail providers and benchmark use the project's own native C++ code. The CPV-2 default, CPV-3 option, benchmark inputs, timing scope and scoring are unchanged.

## What changed

* For large sequential JPEG images the small-thumbnail path can process several AC symbols together and distribute independent restart intervals across workers. The [byte checks](stage85-jpeg.csv) covered 200 originals and five sizes.
* DNG colour operations can use multiple gain maps and selected channels in file order. The 1,024 px sensor thumbnail memory control used 23.6% less peak resident memory. The whole-application CPV-2 memory results below were much closer.
* The macOS viewer can reuse filenames across repeated navigation requests and rechecks the directory when its contents change.

| Host | JPEG originals, 256 px, ms | JPEG CPV-2, 256 px, ms | RAW thumbnails, ms | RAW development, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 66.408 → 38.705 (-41.72%) | 12.998 → 11.917 (-8.32%) | 19.332 → 15.900 (-17.75%) | 248.567 → 247.345 (-0.49%) |
| Windows ARM64 | 53.785 → 29.984 (-44.25%) | 15.564 → 13.208 (-15.13%) | 16.664 → 13.303 (-20.17%) | 156.890 → 155.742 (-0.73%) |
| macOS 15 arm64 | 56.443 → 37.300 (-33.92%) | 13.472 → 12.965 (-3.76%) | 14.784 → 12.144 (-17.86%) | 223.290 → 220.855 (-1.09%) |
| macOS 26 arm64 | 55.068 → 33.807 (-38.61%) | 16.782 → 14.296 (-14.82%) | 13.770 → 11.383 (-17.33%) | 206.373 → 224.698 (+8.88%) |

The original JPEG panel uses the geometric mean of ten per-file medians with eight alternating pairs per file. The CPV-2 column uses the median of six per-process medians from the separate three-version experiment. The RAW columns cover the same 49 originals on each host. The two JPEG tests have different input sizes and compression, so their speed changes can differ. The separate macOS 26 test of first display was slower for JPEG files (+5.69% for 100 originals and +1.02% for ten large files). These timings include opening the file. The time to select both adjacent filenames in a large directory fell substantially on both Apple hosts. The first folder scan on macOS 15 and Windows took longer. The Windows selector itself did not change.

**Cycle objectives.** Compared with 1.7.9 the viewer binary shrank by 0.22–0.90%, depending on the build host. Across 1.7.0 → 1.8.0 it grew by 2.35–3.49%. The 5–10% size reduction and 20–30% memory reduction were missed. No host reached the aggregate 1.7.0 targets for photos, thumbnails or animation in this run. The 49-camera comparison has no three-version RAW baseline. It cannot substantiate a cycle-wide RAW throughput claim. Selected workload gains should not be extrapolated to other formats.

The three-version CPV-2 overall score changed by −0.23% on Windows AMD64, −0.22% on Windows ARM64, +4.31% on macOS 15 and +4.81% on macOS 26 relative to 1.7.9. The macOS 15 animation score fell 4.63%. On macOS 26 the overall score was still 7.96% lower than in 1.7.0. The separate macOS 26 two-version jobs measured overall changes of −2.66% and −4.20%. The sign varies with the run, so these measurements do not establish an overall speedup. See the separate paired sessions and per-case data below.

## [Full cycle on four systems](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320567)

The [test driver](../tools/stage85_cycle.py) rebuilds the three archived versions on each runner using one toolchain. It runs all six permutations of the three releases, with a separate process per invocation. Each version appears six times and twice in each position. The tables compare arithmetic means. The CPV-2 Standard scores measure throughput, where higher is better. Peak memory is the per-process high-water mark during this test. It includes benchmark generation. File sizes cover the viewer executable and the bundled thumbnail binary separately. They exclude the installer and debug symbols. Lower memory use and smaller files are better.

The [per-process data](stage85-cycle.csv) and [per-input medians and tails](stage85-cycle-cases.csv) cover every measured input. The subsequent two-version experiment uses different machines and a different order. Its percentages need not agree with these.

| Host | Metric | 1.7.0 | 1.7.9 | 1.8.0 | vs 1.7.0 | vs 1.7.9 |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | Photo | 18230.4 | 18421.7 | 18407.9 | +0.97% | -0.07% |
| Windows x64 (AMD64) | Thumbnail | 33946.2 | 37181.8 | 36667.7 | +8.02% | -1.38% |
| Windows x64 (AMD64) | Animation | 104423.6 | 100656.0 | 100562.9 | -3.70% | -0.09% |
| Windows x64 (AMD64) | Overall | 23095.7 | 23418.5 | 23365.4 | +1.17% | -0.23% |
| Windows x64 (AMD64) | Peak memory, MiB | 538.2 | 538.4 | 538.4 | +0.03% | -0.01% |
| Windows x64 (AMD64) | Viewer, MiB | 7.090 | 7.308 | 7.264 | +2.45% | -0.60% |
| Windows x64 (AMD64) | Thumbnail binary, MiB | 5.046 | 5.264 | 5.248 | +4.00% | -0.31% |
| Windows ARM64 | Photo | 28612.6 | 28481.5 | 28430.3 | -0.64% | -0.18% |
| Windows ARM64 | Thumbnail | 38554.3 | 40752.7 | 40600.3 | +5.31% | -0.37% |
| Windows ARM64 | Animation | 191029.2 | 199521.1 | 198641.3 | +3.98% | -0.44% |
| Windows ARM64 | Overall | 35640.5 | 35863.5 | 35782.8 | +0.40% | -0.22% |
| Windows ARM64 | Peak memory, MiB | 545.6 | 545.5 | 544.7 | -0.17% | -0.15% |
| Windows ARM64 | Viewer, MiB | 6.780 | 6.976 | 6.939 | +2.35% | -0.52% |
| Windows ARM64 | Thumbnail binary, MiB | 4.709 | 4.905 | 4.898 | +4.02% | -0.14% |
| macOS 15 arm64 | Photo | 37319.0 | 36089.5 | 37974.1 | +1.76% | +5.22% |
| macOS 15 arm64 | Thumbnail | 50875.3 | 53732.0 | 56373.5 | +10.81% | +4.92% |
| macOS 15 arm64 | Animation | 181494.2 | 192760.3 | 183833.7 | +1.29% | -4.63% |
| macOS 15 arm64 | Overall | 45074.6 | 44254.1 | 46160.1 | +2.41% | +4.31% |
| macOS 15 arm64 | Peak memory, MiB | 809.1 | 810.0 | 793.1 | -1.98% | -2.09% |
| macOS 15 arm64 | Viewer, MiB | 6.122 | 6.349 | 6.335 | +3.49% | -0.22% |
| macOS 15 arm64 | Thumbnail binary, MiB | 5.354 | 5.598 | 5.603 | +4.64% | +0.08% |
| macOS 26 arm64 | Photo | 49656.6 | 43080.5 | 44802.3 | -9.78% | +4.00% |
| macOS 26 arm64 | Thumbnail | 56247.7 | 50715.9 | 55179.0 | -1.90% | +8.80% |
| macOS 26 arm64 | Animation | 227615.3 | 213477.1 | 229604.1 | +0.87% | +7.55% |
| macOS 26 arm64 | Overall | 58460.1 | 51336.2 | 53807.8 | -7.96% | +4.81% |
| macOS 26 arm64 | Peak memory, MiB | 903.9 | 903.8 | 904.0 | +0.01% | +0.02% |
| macOS 26 arm64 | Viewer, MiB | 6.299 | 6.532 | 6.473 | +2.75% | -0.90% |
| macOS 26 arm64 | Thumbnail binary, MiB | 5.528 | 5.760 | 5.750 | +4.02% | -0.18% |

## Registry and coverage

The [extension audit](stage85-extensions.csv) covers all 259 entries. The public README lists each extension once. 258 entries are eligible for thumbnails. The .ids companion relies on its .ics header. The native tests exercise file picker groups, association bit positions and desktop selectors with uppercase filenames. The selectors also check .nii.gz, .xcf.gz and .xcf.bz2. The Apple bundle build derives its extension list from the registry.

The [inventory](stage85-inventory.json) follows the 1.7.0 counting method. The same manifests contain 22,359 distinct public hashes and 1,814 labelled camera and mode pairs. A URL filename audit found 6 extensions at 1,000 or more hashes, 52 at 100–999, 105 at 1–99 and 96 with no matching suffix. A URL may lack a suffix, contain a misleading one or serve an alias. These counts describe evidence and say nothing about acceptance of an individual input. The release replays below are separate, overlapping subsets.

The 50,000-file and 2,500-camera/mode goals remain open. This release also lacks evidence of 5,000 distinct animations and 500,000 independently verified frames. A registered format may still have unsupported profiles.

## Long sessions and folder navigation

The [native session test](../tests/stage85_tests.cpp) alternated 5,000 full opens and 5,000 thumbnails of JPEG, GIF, PNG and BMP images with 100 invalid requests. It compared dimensions and pixels across five thumbnail sizes. The [folder test](../tools/stage85_folder.cpp) created 10,000 supported names, 1,000 unrelated files and 100 directories with image suffixes. It checked both neighbours in both directions, wraparound, insertion and renaming.

The [navigation job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320656) ran 1.7.9, 1.8.0, 1.8.0, 1.7.9 on each runner. The paired columns give the medians of two first selections and 80 subsequent selections per version. The longer 1.8.0 session adds 10,000 selections after the initial 41. Times include selecting the next two paths. They exclude image loading. [Measurements](stage85-folders.json)

| Host | First selection, ms | Subsequent selections, ms | 1.8.0 long session median / p95, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 5.13525 → 9.84075 | 0.00080 → 0.00080 | 0.00070 / 0.00080 |
| Windows ARM64 | 5.34455 → 14.79230 | 0.00100 → 0.00100 | 0.00070 / 0.00080 |
| macOS 15 arm64 | 17.98120 → 24.62450 | 21.45090 → 0.02671 | 0.02142 / 0.05642 |
| macOS 26 arm64 | 22.85270 → 20.17345 | 17.15175 → 0.04213 | 0.02788 / 0.05892 |

On Apple silicon the viewer keeps one directory list for at most five seconds with a limit of 32,768 filenames and 1 MiB of name bytes. The first lookup still enumerates the directory. A file system event, directory identity change or expiry invalidates the list. Oversize or unwatched directories use the original bounded scan. The viewer avoids caching folders containing supported symbolic links.

## RAW

The third DNG opcode list supports required MapTable, MapPolynomial, DeltaPerRow, DeltaPerColumn, ScalePerRow and ScalePerColumn operations for supported Bayer and linear RGB sources. Corrections use active-area coordinates, selected channels and row and column pitch. The reader preserves their order relative to the gain maps and supported geometric warp. Stored sensor values are unchanged. Multiple gain maps may select individual channels or groups and apply different pitches. A supported vignette can follow earlier corrections. The native reader bounds map dimensions, plane numbers and correction count. Required operations outside the supported subset still fail explicitly.

For point corrections without geometric resampling the thumbnail renderer applies the same floating-point operations in the current output row. This removes a 12-byte temporary per reduced pixel. Warped images retain the intermediate raster for interpolation.

The [memory check](../tools/stage85_memory.cpp) starts from a deterministic 4,096 × 3,072 Bayer sensor with a two-by-two RGB gain map. A fresh Linux AMD64 process rendered each orientation at each size with a forced scalar policy, alternating version order. The SHA-256 of the complete BGRA raster matched on all 40 pairs. The table reports median process peak resident memory over the eight orientations. The [raw observations](stage85-memory.csv) include CPU time collected under concurrent test load, which is too variable for speed conclusions. Small peak differences are within allocator and process variation. This measures the corrected thumbnail path separately from the entire application.

| Edge, px | 1.7.9 peak RSS, MiB | 1.8.0 peak RSS, MiB | Change |
| ---: | ---: | ---: | ---: |
| 1024 | 38.15 | 29.14 | -23.63% |
| 512 | 29.15 | 26.90 | -7.72% |
| 256 | 26.88 | 26.26 | -2.32% |
| 128 | 26.26 | 26.14 | -0.42% |
| 96 | 26.15 | 26.16 | +0.05% |

The [stage tests](../tests/stage84_tests.cpp) use a synthetic Bayer capture to compare six ways of setting a channel to zero at full size and at 14 px, on each channel. They also check coordinates before and after an identity warp and reject invalid channel indices. These controls exercise specific operations. They are separate from the real camera regression and do not establish support for every camera or arbitrary combinations of mandatory opcodes.

The [sensor inventory](stage85-sensors.csv) covers 530 camera records. **522 records** (521 distinct inputs in 13 formats) matched the sensor reference and produced identical full-image and 256 px thumbnail fingerprints in 1.7.9 and 1.8.0. These include 103 DNGs. The 8 unavailable sources remain unverified. The original host returned HTTP 503 for seven DNG files and one PEF. This inventory overlaps the timed and public sets.

Files were checked by length and SHA-256 against the [original inventory](stage80-sensors.csv). The native probe recorded SHA-256 of unpacked samples against the stored sensor reference. Separate display checks compared dimensions, thumbnail source and rolling pixel digests. These checks used offline captures and a 230-record [supplementary replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53154033018) with the [same two camera probes](../tools/stage82_sensors.py). They test consistency on available inputs. The new correction operations were tested on explicitly constructed sensor planes. Colour accuracy on every camera, every proprietary compression mode and full DNG opcode coverage remain open.

| Host | Full sensor image, ms | 256 px RAW thumbnail, ms | 256 px JPEG preview path, ms | Faster thumbnails |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 248.567 → 247.345 (-0.49%) | 19.332 → 15.900 (-17.75%) | 16.586 → 13.337 (-19.59%) | 27/49 |
| Windows ARM64 | 156.890 → 155.742 (-0.73%) | 16.664 → 13.303 (-20.17%) | 14.653 → 11.396 (-22.23%) | 29/49 |
| macOS 15 arm64 | 223.290 → 220.855 (-1.09%) | 14.784 → 12.144 (-17.86%) | 12.780 → 10.211 (-20.10%) | 35/49 |
| macOS 26 arm64 | 206.373 → 224.698 (+8.88%) | 13.770 → 11.383 (-17.33%) | 11.479 → 9.417 (-17.96%) | 28/49 |

The [camera tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320636) used [49 real originals](stage80-camera-inputs.jsonl) with pinned lengths and SHA-256 values. The [comparison driver](../tools/stage81_cameras.py) ran the binaries in opposite orders on each file. The table gives geometric means of per-file averages. All 196 pairs matched in source selection, requested byte count, thumbnail dimensions, full dimensions and pixel hashes. The same 49 image and poster hashes also matched across the four hosts. Independent scalar runs also matched the candidate on each host. See [file-level timings and hashes](stage85-camera-comparison.csv). The JPEG column covers 44 files. Three GPR and two DNG files use other paths.

The [additional panel](stage85-additional.csv) covers 57 different files outside the 530-record inventory, including 32 RAW, 16 CRW, seven CR2, one MDC and one MOS. All 57 produced a full viewer image and a thumbnail, with identical size, thumbnail path and pixel fingerprints across both versions and the scalar control. See the [source manifest](stage80-additional.csv). These checks use retained input bytes on Linux AMD64.

The separate [mobile DNG panel](stage85-mobile.csv) includes 33 captures from [Temporarium](https://huggingface.co/datasets/Temporarium/HDR_Photos_VAE_Training_DNG) outside both inventories above. On Linux AMD64 the sensor SHA-256, developed image fingerprint, thumbnail route and thumbnail fingerprint agreed between builds for every file. This is a consistency test. It does not establish absolute colour accuracy.

A separate native test on each regression host compared 24 equivalent DNG correction sequences at full size and thumbnail edges of 9, 14, 36, 48 and 256 px. Scaling by 0.5 before adding 0.125 matched the polynomial 0.5x + 0.125. Reversing the order matched 0.5x + 0.0625 and produced a different image. The checks included ordered gain maps, a vignette, channel selection, row and column pitch, an identity warp, nonzero table endpoints and row and column corrections.

### Additional macOS 26 check

The first 49-camera comparison showed higher full-development latency on macOS 26, especially for DNG. A [new Apple worker](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53161297819) ran the same 49 inputs, alternating the two versions in ABBA then BAAB order twice per input, for eight pairs. All returned the same display and thumbnail fingerprints as the first comparison. The table uses geometric means of per-file medians. The shorter first comparison above uses per-file means. Both are retained to show the effect of different workers and repetition counts. [All paired readings](stage85-camera-repeat.csv)

| Files | Count | 256 px thumbnail, ms | Full development, ms |
| --- | ---: | ---: | ---: |
| All | 49 | 12.167 → 10.201 (-16.16%) | 188.035 → 183.225 (-2.56%) |
| DNG | 11 | 30.959 → 21.942 (-29.12%) | 432.764 → 421.667 (-2.56%) |
| Other RAW | 38 | 9.285 → 8.173 (-11.98%) | 147.722 → 143.946 (-2.56%) |

## Scientific, geospatial and texture images

The 1.8.0 native results were compared against the archived 1.7.9 [plane](stage84-planes.csv) and [stream](stage84-stream.csv) fingerprints. Dimensions, image fingerprints and acceptance must agree. The 105 GeoTIFF inputs were additionally run through both stream probes in this session. The compressed and uncompressed M13 FITS controls produced matching images.

### Paired plane replay

The [native probe](../tools/stage73_planes.cpp) requested each indexed plane at full size and again at 96, 128, 256, 512 and 1024 px on Linux AMD64. A plane counts after all six requests succeed. Open means at least one complete plane. The final column counts files with every indexed plane complete. All 30,531 previously complete planes retained identical dimensions and aggregate BGRA fingerprints at every size. The 30,531 complete planes in this version represent 152,655 reduced checks. The [per-file ledger](stage85-planes.csv) includes rejected inputs. 192 inputs without complete planes include damaged streams, unsupported encodings, non-image data and controls.

| Format | Inputs | Open 1.7.9 | Open 1.8.0 | No pixel data | Planes 1.7.9 | Planes 1.8.0 | All planes 1.8.0 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| ASTC | 100 | 83 | 83 | 0 | 148 | 148 | 83 |
| BASIS | 87 | 52 | 52 | 0 | 171 | 171 | 52 |
| CZI | 4 | 4 | 4 | 0 | 5 | 5 | 4 |
| DCM | 147 | 116 | 116 | 26 | 148 | 148 | 116 |
| DDS | 115 | 112 | 112 | 0 | 1,049 | 1,049 | 112 |
| FITS | 154 | 112 | 112 | 0 | 958 | 958 | 112 |
| ICS | 4 | 4 | 4 | 0 | 20 | 20 | 4 |
| JLS | 29 | 24 | 24 | 0 | 24 | 24 | 24 |
| KTX | 104 | 104 | 104 | 0 | 653 | 653 | 104 |
| KTX2 | 104 | 93 | 93 | 0 | 805 | 805 | 93 |
| LIF | 3 | 3 | 3 | 0 | 361 | 361 | 3 |
| MAP | 19 | 2 | 2 | 0 | 45 | 45 | 2 |
| ND2 | 106 | 106 | 106 | 0 | 15,303 | 15,303 | 106 |
| NII | 10 | 10 | 10 | 0 | 255 | 255 | 10 |
| NII.GZ | 100 | 100 | 100 | 0 | 7,767 | 7,767 | 100 |
| NITF | 135 | 89 | 89 | 0 | 125 | 125 | 89 |
| NRRD | 15 | 15 | 15 | 0 | 2,422 | 2,422 | 15 |
| OME.TIF | 1 | 1 | 1 | 0 | 15 | 15 | 1 |
| OME.TIFF | 3 | 3 | 3 | 0 | 56 | 56 | 3 |
| PGF | 1 | 1 | 1 | 0 | 1 | 1 | 1 |
| SVS | 3 | 2 | 2 | 0 | 2 | 2 | 2 |
| WSQ | 2 | 2 | 2 | 0 | 2 | 2 | 2 |
| XISF | 198 | 188 | 188 | 0 | 196 | 196 | 188 |
| **TOTAL** | 1,444 | 1,226 | 1,226 | 26 | 30,531 | 30,531 | 1,226 |

The [independent stream check](stage85-stream.csv) used the [thumbnail provider probe](../tools/stage42_replay.cpp) on all 1,338 non-ND2 inputs and the 105 geospatial controls. 1,225 of 1,443 supplied five thumbnails. The large flat stream option applied to inputs above 64 MiB. The 106 ND2 cases used the stack reader or the in-memory legacy directory in the plane replay. These panels overlap the general compatibility inventory.

### Additional format review

The [research ledger](stage85-research.csv) records 78 public inputs with their URLs, lengths and SHA-256 values. Both builds rejected all 78 in the viewer and five independent thumbnail requests. These are unsupported profiles. This test does not establish corruption. No new file associations were added. All decoding remains local and in native C++.

| Format | Technical review and remaining work |
| --- | --- |
| JPEG AI | [ISO/IEC 6048](https://jpeg.org/jpegai/) covers learned compression. [T.840.4](https://www.itu.int/rec/T-REC-T.840.4-202606-I/en) specifies conformance. The [reference software page](https://jpeg.org/jpegai/software.html) links to an implementation. Independently usable parameters, distribution terms, verified bitstreams and numerical reference outputs are still required for a native reader. |
| VVC in HEIF | [H.266](https://www.itu.int/rec/T-REC-H.266/en) requires a separate picture decoder. The 666-byte vvic case from [the container review](STAGE_78.md) failed at all sizes. The common mif1 brand provides no evidence that the payload is HEVC. |
| ECW | Six images were rechecked. The [Library of Congress](https://www.loc.gov/preservation/digital/formats/fdd/fdd000648.shtml) records partial disclosure. The [SDK route](https://gdal.org/en/stable/drivers/raster/ecw.html) would introduce a vendor dependency. A documented native wavelet reader and independent colour checks are missing. |
| MrSID | Six MG2 and MG3 files were rechecked. The [format description](https://www.loc.gov/preservation/digital/formats/fdd/fdd000031.shtml) and [developer information](https://www.extensis.com/support/developers) describe a vendor SDK. Header detection does not render a raster. |
| Rive | Replayed 57 public timelines and objects from the [earlier study](STAGE_81.md). The [runtime export guide](https://rive.app/docs/editor/exporting/exporting-for-runtime) describes authoring and export. A native parser still needs independent object, property, layout, interpolation and state machine validation. |
| SAI 1 | All eight legacy files were rechecked. The [vendor notes](https://www.systemax.jp/en/sai/faq_spec.html) and the [SAI2 specification](https://github.com/photopea/SAI2-specification) do not establish the SAI 1 layer format. |
| Casio BAY | The [capture guide](https://www.inweb.ch/foto/rawformat.html) and [QV series comparison](https://www.ixbt.com/digimage/casioraw.shtml) describe model-dependent layouts with 8- and 10-bit samples. A matching camera original and reference development are still needed. Synthetic packed rows cannot establish the mosaic phase or colour. |
| Phase One CAP | [PRONOM](https://pronom.nationalarchives.gov.uk/fmt/1060) lists CAP and CAPTURE. An original with verified pixels is still missing. Existing Phase One IIQ images exercise another container. |
| OBM | The search did not establish a camera, unambiguous file signature, layout and reference rendering for this label. |
| Pentax PTX | The [Pentax original collection](https://www.rawsamples.ch/index.php/en/pentax) and [packing description](https://www.panix.com/~johnf/raw/) cover PEF and DNG. No verified PTX capture was located. |
| PXN | The [Logitech Fotoman Pixtura attribution](https://github.com/KostaJovanovic/Universal-File-Analyser/blob/7cf8307b8d85f4c7529d4f200a350a300f673fc9/web/formats/id/pxn.html) is a lead. A verified original, sample packing, camera calibration and colour reference are missing. |
| Rawzor RWZ | The [vendor](https://rawzor.com/rawzor/) describes lossless storage. The public [signature](https://github.com/theseus-rs/file-type/blob/main/test_data/wikidata/wikidata-28205424-signature-0.rwz) has only six bytes. The [independent format notes](https://github.com/Hawkynt/PNGCrushCS/blob/eb0a56fd6ab5471b24c65a1ae315ca666cb8fbdf/docs/RAWZOR-SPEC.md) discuss headers and previews. No complete original pair was available for byte-exact restoration of the underlying sensor file. |

The table carries the technical references from the [1.7.9 review](STAGE_84.md). The new search of 81 public dataset listings and 14 public GitHub trees yielded no verified BAY, CAP, OBM, PTX, PXN or RWZ originals. Some raw.pixls.us requests still returned HTTP 503. These observations concern availability for this run.

## Large photos and pixel processing

Small JPEG thumbnails can use a 1 × 1 inverse transform for each 8 × 8 block. Only DC affects those samples. For eligible eight-bit baseline scans the decoder builds a 12-bit lookup table that groups AC Huffman codes and skips their magnitude bits after checking the available input and coefficient limit. Unhandled codes, byte stuffing and markers still use the bounded entropy reader. Independent restart intervals can now run in parallel at this scale. The transform, sample positions, colour conversion and output size stay the same.

The [native checks](../tests/stage85_tests.cpp) cover dense entropy streams with and without restart intervals, truncated data and agreement with a forced scalar decode. Separate controls exercise all five PNG filters and an odd-sized JPEG. The [early Apple experiment](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53152806113) is excluded from the release tables.

The [JPEG byte comparison](../tools/stage85_thumbnails.cpp) replayed all 200 JPEG entries in the [compatibility manifest](../tests/compatibility_corpus.jsonl) on Linux AMD64. For each original, it requested 96, 128, 256, 512 and 1,024 px from 1.7.9, 1.8.0 and forced scalar 1.8.0. The three outputs matched byte for byte including width, height and every BGRA byte. Of 1,000 requests per build, 1,000 returned pixels and 0 returned no image in all three modes. The [per-file ledger](stage85-jpeg.csv) gives each size and the SHA-256 over the five consecutive records (two little-endian 32-bit dimensions followed by pixels per record).

### First display with public originals

The [Apple replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320578) used separate processes for every request. Timing starts inside the [native helper](../tools/stage72_open.cpp) just before the viewer opens the file and ends when it has selected the first image. This includes reads and decoding. Process startup, hashing and display refresh are excluded. The OS file cache was left intact. Dimensions, the preview flag and a digest over all pixel bytes must match in both versions on the same host.

The [selection script](../tools/stage72_original.py) took the ten largest eligible files by byte length for each of six formats from the compatibility list. It timed eight alternating pairs per file. The second panel uses 100 JPEG, 100 PNG and 100 WebP originals from the existing holdout, with four alternating pairs per file. Both panels were fixed before timing. Rows show geometric means of file medians. A preview counts as a first image only. Downloads that failed digest or size verification cannot contribute to timings. [File-level comparisons](stage85-open.csv) identify each input and its outcome.

The two panels contain 360 distinct files. On both systems 358 opened with matching full-frame fingerprints, with no initial previews. The other two have expected partial results in the [compatibility updates](../tests/compatibility_updates.json). Both versions returned a partial image for tiger_3layer_3res_layer1.png and lossless_color_transform.webp, so both files are excluded from the timings. The WebP is three bytes shorter than the length recorded in its RIFF header.

| Apple host | Panel | File type | Timed / selected | Initial previews | First display, ms | Faster |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| 15.8.3 | large | JPG | 10/10 | 0 | 138.095 → 134.828 (-2.37%) | 7 |
| 15.8.3 | large | PNG | 9/10 | 0 | 10.111 → 10.052 (-0.58%) | 3 |
| 15.8.3 | large | WEBP | 9/10 | 0 | 10.005 → 9.524 (-4.81%) | 6 |
| 15.8.3 | large | HEIC | 10/10 | 0 | 767.381 → 765.799 (-0.21%) | 5 |
| 15.8.3 | large | AVIF | 10/10 | 0 | 258.462 → 259.841 (+0.53%) | 4 |
| 15.8.3 | large | JXL | 10/10 | 0 | 189.014 → 194.135 (+2.71%) | 3 |
| 15.8.3 | large | ALL | 58/60 | 0 | 96.819 → 96.095 (-0.75%) | 28 |
| 15.8.3 | original | JPEG | 100/100 | 0 | 4.810 → 4.916 (+2.20%) | 46 |
| 15.8.3 | original | PNG | 100/100 | 0 | 2.184 → 2.198 (+0.62%) | 51 |
| 15.8.3 | original | WEBP | 100/100 | 0 | 5.343 → 5.645 (+5.67%) | 44 |
| 15.8.3 | original | ALL | 300/300 | 0 | 3.829 → 3.936 (+2.81%) | 141 |
| 26.7.3 | large | JPG | 10/10 | 0 | 163.546 → 165.222 (+1.02%) | 4 |
| 26.7.3 | large | PNG | 9/10 | 0 | 12.940 → 13.630 (+5.34%) | 3 |
| 26.7.3 | large | WEBP | 9/10 | 0 | 11.997 → 11.603 (-3.28%) | 4 |
| 26.7.3 | large | HEIC | 10/10 | 0 | 848.126 → 840.220 (-0.93%) | 6 |
| 26.7.3 | large | AVIF | 10/10 | 0 | 305.038 → 305.558 (+0.17%) | 6 |
| 26.7.3 | large | JXL | 10/10 | 0 | 242.002 → 237.498 (-1.86%) | 6 |
| 26.7.3 | large | ALL | 58/60 | 0 | 116.384 → 116.393 (+0.01%) | 29 |
| 26.7.3 | original | JPEG | 100/100 | 0 | 5.444 → 5.753 (+5.69%) | 38 |
| 26.7.3 | original | PNG | 100/100 | 0 | 2.411 → 2.391 (-0.83%) | 51 |
| 26.7.3 | original | WEBP | 100/100 | 0 | 6.650 → 6.723 (+1.10%) | 51 |
| 26.7.3 | original | ALL | 300/300 | 0 | 4.436 → 4.522 (+1.95%) | 140 |

### Large JPEG and PNG buffers

The [four-host comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156321194) uses the same 20 large JPEG and PNG originals. The [native probe](../tools/stage84_photos.cpp) decodes bytes in memory, checks the full image and separately measures a 256 px thumbnail from the source bytes. The time excludes disk I/O, process startup and fingerprinting. Results are geometric means of per-file medians from eight alternating pairs per input. Complete inputs must agree in both versions and with the scalar control on all four hosts. Cases with no complete result in either build are excluded. See the [measurements and pixel fingerprints](stage85-photo-codecs.csv). These are separate tests from first display.

| Host | Format | Complete | Decode, ms | 256 px thumbnail, ms |
| --- | --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | JPG | 10/10 | 202.526 → 201.952 (-0.28%) | 66.408 → 38.705 (-41.72%) |
| Windows x64 (AMD64) | PNG | 9/10 | 13.017 → 13.055 (+0.29%) | 13.409 → 13.412 (+0.03%) |
| Windows ARM64 | JPG | 10/10 | 174.131 → 174.926 (+0.46%) | 53.785 → 29.984 (-44.25%) |
| Windows ARM64 | PNG | 9/10 | 12.292 → 12.308 (+0.13%) | 11.695 → 11.691 (-0.04%) |
| macOS 15 arm64 | JPG | 10/10 | 108.775 → 107.833 (-0.87%) | 56.443 → 37.300 (-33.92%) |
| macOS 15 arm64 | PNG | 9/10 | 12.056 → 11.503 (-4.59%) | 12.263 → 11.730 (-4.34%) |
| macOS 26 arm64 | JPG | 10/10 | 99.152 → 98.384 (-0.77%) | 55.068 → 33.807 (-38.61%) |
| macOS 26 arm64 | PNG | 9/10 | 9.985 → 10.098 (+1.13%) | 9.656 → 9.709 (+0.56%) |

### Transform controls

### WebP and JPEG XL

The lossless WebP decoder reuses signed colour coefficients across each block. It can process independent scanlines in parallel. On ARM64 it uses NEON for the green additions and for saturating JPEG XL modular channels to bytes. For compatible integer JPEG XL planes the viewer computes the final transfer value once per possible code. Matrix ICC, HDR and associated-alpha processing still follow their own paths.

The [C++ probe](../tools/stage83_transforms.cpp) uses three deterministic 1,603 × 1,001 inputs. The first two measure decoding a VP8L payload with two colour transforms and a modular JPEG XL codestream. The last one isolates conversion from decoded 12-bit planes. It excludes entropy decoding. Each comparison uses the same input and complete output digest for 32 alternating pairs after two warm-ups. The table gives the median on each system. The [raw measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320585) and [digests](stage85-transforms.csv) are independent of CPV-2.

| Host | VP8L, ms | Modular JPEG XL, ms | 12-bit JPEG XL colour only, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 6.180 → 6.069 (-1.79%) | 8.622 → 8.638 (+0.18%) | 7.561 → 7.398 (-2.16%) |
| Windows ARM64 | 2.316 → 2.311 (-0.21%) | 4.392 → 4.335 (-1.30%) | 4.657 → 4.626 (-0.66%) |
| macOS 15 arm64 | 2.135 → 2.399 (+12.37%) | 3.032 → 3.095 (+2.10%) | 3.557 → 3.395 (-4.55%) |
| macOS 26 arm64 | 1.775 → 1.728 (-2.67%) | 3.006 → 3.082 (+2.53%) | 3.325 → 3.342 (+0.50%) |

### Animated WebP

| Host | First frame, ms | Loop, ms | Faster loop medians |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 18.260 → 18.219 (-0.23%) | 77.815 → 78.070 (+0.33%) | 8/24 |
| Windows ARM64 | 12.717 → 12.715 (-0.02%) | 46.074 → 46.051 (-0.05%) | 14/24 |
| macOS 15 arm64 | 11.062 → 10.902 (-1.44%) | 54.808 → 53.778 (-1.88%) | 14/24 |
| macOS 26 arm64 | 9.510 → 9.664 (+1.62%) | 47.271 → 48.209 (+1.98%) | 6/24 |

Each row covers 24 animations and 1,267 frames with eight alternating pairs per input. These are geometric means of per-file medians. The loop time includes preparation and advancing the frame. It excludes display delays and verification. Workers may prepare future rectangles during readback.

### Apple timing controls

The GIF columns use 24 real files and the separate three-frame queue control. The last two columns cover 40 real file provider inputs. First means the first 256 px request in a process. The next four requests share that process.

| Host | GIF first frame, ms | GIF loop, ms | GIF rolling median, ms | First 256 px, ms | Four more sizes, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 1.889 → 1.859 (-1.60%) | 5.088 → 5.004 (-1.63%) | 1.483 → 1.480 (-0.21%) | 7.436 → 7.176 (-3.49%) | 6.120 → 5.863 (-4.20%) |
| macOS 26 | 1.470 → 1.471 (+0.05%) | 4.518 → 4.546 (+0.61%) | 1.025 → 1.110 (+8.30%) | 6.783 → 6.767 (-0.24%) | 5.442 → 5.422 (-0.37%) |

## Performance

The [scores](stage85-scores.csv) average the two ABBA runs of each version. The [28 individual cases](stage85-performance.csv) include GPix/s, the mean of process medians and the mean of p95 timings. The scalar control checks dispatch separately. Benchmarks generate their inputs in memory before timing. Hosted runners have variable load. Small changes in either direction can reflect scheduling. The data describe these machines and do not guarantee equal changes on other CPUs.

| Host and CPU | Photo score | Thumbnail score | Animation score | Overall score | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) · AMD EPYC 7763 64-Core Processor | 19504.7 → 20038.6 (+2.74%) | 34947.7 → 35216.0 (+0.77%) | 137173.7 → 137700.1 (+0.38%) | 25128.8 → 25707.6 (+2.30%) | 538.2 → 538.5 (+0.04%) |
| Windows ARM64 · Cobalt 100 | 29887.3 → 29751.1 (-0.46%) | 40782.2 → 41159.2 (+0.92%) | 212380.3 → 211994.9 (-0.18%) | 37510.0 → 37400.2 (-0.29%) | 543.8 → 545.8 (+0.37%) |
| macOS 15 arm64 · Apple M1 (Virtual) | 33993.0 → 34235.1 (+0.71%) | 49349.3 → 49631.0 (+0.57%) | 177098.1 → 168329.7 (-4.95%) | 41595.8 → 41651.4 (+0.13%) | 755.3 → 786.8 (+4.16%) |
| macOS 26 arm64 · Apple M1 (Virtual) | 56618.8 → 53748.2 (-5.07%) | 62254.3 → 68169.0 (+9.50%) | 258838.1 → 269055.7 (+3.95%) | 66407.4 → 64637.8 (-2.66%) | 904.0 → 904.0 (-0.00%) |

### Independent Apple repeat

Two [fresh Apple workers](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320587) rebuilt exactly the same two revisions. Each ran CPV-2 in ABBA then BAAB order. A denotes 1.7.9 and B denotes 1.8.0. These means of four scores per version are separate from the first measurements above. See [all 16 runs](stage85-apple-repeat.csv). Results from virtual machines include scheduling effects.

| System | Photo score | Thumbnail score | Animation score | Overall score |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | 31318 → 31212 (-0.34%) | 41056 → 48310 (+17.67%) | 156075 → 160035 (+2.54%) | 37744 → 38369 (+1.66%) |
| macOS 26 arm64 | 34960 → 32956 (-5.73%) | 48054 → 46143 (-3.98%) | 188205 → 209934 (+11.55%) | 42617 → 40825 (-4.20%) |





### CPV-2 timing controls

| Host | GIF 800 × 600, ms | GIF 256 px, ms | PNG 256 px, ms | HEIC 256 px, ms | AVIF 256 px, ms | JPEG XL 256 px, ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 1.867 → 1.865 (-0.10%) | 0.186 → 0.183 (-1.69%) | 53.168 → 53.258 (+0.17%) | 117.322 → 116.039 (-1.09%) | 196.919 → 197.810 (+0.45%) | 30.483 → 30.890 (+1.34%) |
| Windows ARM64 | 1.071 → 1.075 (+0.33%) | 0.250 → 0.239 (-4.46%) | 61.603 → 61.690 (+0.14%) | 96.166 → 97.233 (+1.11%) | 152.213 → 151.830 (-0.25%) | 19.522 → 19.674 (+0.78%) |
| macOS 15 arm64 | 1.133 → 1.270 (+12.11%) | 0.191 → 0.218 (+14.37%) | 39.193 → 33.793 (-13.78%) | 88.328 → 84.503 (-4.33%) | 114.910 → 99.448 (-13.46%) | 25.123 → 24.939 (-0.73%) |
| macOS 26 arm64 | 1.019 → 0.855 (-16.05%) | 0.185 → 0.109 (-40.89%) | 32.116 → 31.772 (-1.07%) | 58.136 → 55.422 (-4.67%) | 89.284 → 87.854 (-1.60%) | 23.013 → 16.692 (-27.47%) |

### Real animations

The [selector](../tools/stage77_motion.py) samples 24 GIF, 24 animated WebP and 24 APNG files across the retained test sets. The [native probe](../tools/stage77_motion.cpp) alternated reference and candidate, using eight pairs per input. It checked the decoded outputs and frame counts. Entries below are geometric means of per-file medians. The [individual results](stage85-real-motion.json) include all 72 file hashes and timings per host.

| Host and input | Frames | Thumbnail, ms | First frame, ms | Loop, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 GIF | 1233 | 0.440 → 0.430 (-2.23%) | 3.650 → 3.622 (-0.77%) | 8.871 → 8.589 (-3.19%) |
| Windows AMD64 WEBP | 1267 | 5.920 → 5.962 (+0.71%) | 18.260 → 18.219 (-0.23%) | 77.815 → 78.070 (+0.33%) |
| Windows AMD64 APNG | 1692 | 0.656 → 0.659 (+0.52%) | 40.168 → 39.936 (-0.58%) | 41.058 → 40.843 (-0.53%) |
| Windows AMD64 ALL | 4192 | 1.195 → 1.191 (-0.34%) | 13.885 → 13.813 (-0.52%) | 30.489 → 30.142 (-1.14%) |
| Windows ARM64 GIF | 1233 | 0.494 → 0.482 (-2.46%) | 2.857 → 2.888 (+1.08%) | 5.273 → 5.350 (+1.46%) |
| Windows ARM64 WEBP | 1267 | 4.944 → 4.955 (+0.22%) | 12.717 → 12.715 (-0.02%) | 46.074 → 46.051 (-0.05%) |
| Windows ARM64 APNG | 1692 | 0.851 → 0.858 (+0.84%) | 42.260 → 42.158 (-0.24%) | 42.990 → 42.893 (-0.23%) |
| Windows ARM64 ALL | 4192 | 1.277 → 1.271 (-0.48%) | 11.537 → 11.568 (+0.27%) | 21.859 → 21.944 (+0.39%) |
| macOS 15 GIF | 1233 | 0.296 → 0.280 (-5.39%) | 1.889 → 1.859 (-1.60%) | 5.088 → 5.004 (-1.63%) |
| macOS 15 WEBP | 1267 | 3.145 → 3.173 (+0.89%) | 11.062 → 10.902 (-1.44%) | 54.808 → 53.778 (-1.88%) |
| macOS 15 APNG | 1692 | 0.586 → 0.575 (-1.92%) | 35.507 → 35.458 (-0.14%) | 36.028 → 35.975 (-0.15%) |
| macOS 15 ALL | 4192 | 0.817 → 0.799 (-2.17%) | 9.054 → 8.958 (-1.06%) | 21.577 → 21.313 (-1.22%) |
| macOS 26 GIF | 1233 | 0.220 → 0.220 (+0.32%) | 1.470 → 1.471 (+0.05%) | 4.518 → 4.546 (+0.61%) |
| macOS 26 WEBP | 1267 | 2.399 → 2.377 (-0.91%) | 9.510 → 9.664 (+1.62%) | 47.271 → 48.209 (+1.98%) |
| macOS 26 APNG | 1692 | 0.555 → 0.559 (+0.85%) | 36.664 → 36.541 (-0.34%) | 37.188 → 37.075 (-0.30%) |
| macOS 26 ALL | 4192 | 0.664 → 0.664 (+0.08%) | 8.003 → 8.038 (+0.44%) | 19.952 → 20.104 (+0.76%) |

### Alternating in-memory controls

The [timing worker](../tools/stage70_interleave.cpp) ran 32 pairs per case. It checks the input and output outside the timer. Windows used three animated formats. Apple silicon also repeated ten thumbnail and three photo inputs. See [Windows pairs](stage85-interleave.json) and [Apple pairs](stage85-applepairs.json).

| Host and input | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| Windows AMD64 GIF | 2.078 → 2.094 (+0.77%) | 2.210 → 2.260 (+2.24%) | 14 |
| Windows AMD64 WebP | 10.051 → 9.815 (-2.34%) | 12.824 → 12.560 (-2.06%) | 24 |
| Windows AMD64 APNG | 25.332 → 25.307 (-0.10%) | 33.048 → 32.198 (-2.57%) | 19 |
| Windows ARM64 GIF | 1.372 → 1.354 (-1.35%) | 1.532 → 1.483 (-3.17%) | 18 |
| Windows ARM64 WebP | 5.042 → 4.935 (-2.12%) | 6.033 → 6.305 (+4.50%) | 23 |
| Windows ARM64 APNG | 18.773 → 18.866 (+0.50%) | 20.993 → 23.740 (+13.09%) | 9 |

| Host and task | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| macOS 15 GIF animation | 1.495 → 1.379 (-7.75%) | 2.122 → 2.282 (+7.55%) | 17 |
| macOS 15 Animated WebP animation | 6.689 → 7.567 (+13.13%) | 12.706 → 14.393 (+13.28%) | 17 |
| macOS 15 APNG animation | 20.896 → 21.963 (+5.11%) | 35.666 → 27.796 (-22.06%) | 15 |
| macOS 15 JPEG XL thumbnail | 27.683 → 26.720 (-3.48%) | 41.680 → 35.808 (-14.09%) | 21 |
| macOS 15 all animation cases | 5.934 → 6.120 (+3.13%) | — | — |
| macOS 15 all photo cases | 40.090 → 41.347 (+3.14%) | — | — |
| macOS 15 all thumbnail cases | 11.901 → 11.055 (-7.11%) | — | — |
| macOS 26 GIF animation | 1.226 → 1.127 (-8.09%) | 2.025 → 1.807 (-10.75%) | 17 |
| macOS 26 Animated WebP animation | 4.611 → 4.661 (+1.09%) | 6.006 → 6.074 (+1.12%) | 15 |
| macOS 26 APNG animation | 19.082 → 18.994 (-0.46%) | 20.928 → 22.181 (+5.99%) | 20 |
| macOS 26 JPEG XL thumbnail | 21.854 → 21.899 (+0.21%) | 24.798 → 27.526 (+11.00%) | 14 |
| macOS 26 all animation cases | 4.760 → 4.638 (-2.57%) | — | — |
| macOS 26 all photo cases | 43.763 → 43.309 (-1.04%) | — | — |
| macOS 26 all thumbnail cases | 9.644 → 9.602 (-0.43%) | — | — |

### Isolated first request

The [fresh-process test](../tools/stage78_first.py) made one 256 px request in each new [native worker](../tools/stage78_first.cpp). Timing begins inside the process before opening the file. It excludes executable launch, Finder scheduling and display. Each version ran eight times per file in balanced order. The result includes file access and decoding, with no previous thumbnails in the process. The operating system may have cached file bytes. The two versions agreed on the dimensions, alpha and pixel digest of every pair. The [same test](../tools/stage78_first.py) compared eight cached sizes with fresh stream decodes byte for byte. See the [per-file measurements](stage85-first.json).

The figures use the geometric mean of per-file medians. The 95th percentile pools all observations in each row. This set contains HEIC, JPEG XL, animated WebP and APNG.

| System and input | Files | First request, ms | p95, ms | Faster file medians |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 HEIC | 8 | 57.819 → 57.156 (-1.15%) | 1012.512 → 1033.091 (+2.03%) | 4 |
| macOS 15 JXL | 8 | 181.560 → 182.818 (+0.69%) | 502.414 → 524.643 (+4.42%) | 2 |
| macOS 15 WEBP | 12 | 2.776 → 2.691 (-3.05%) | 5.957 → 6.640 (+11.46%) | 8 |
| macOS 15 APNG | 12 | 0.727 → 0.747 (+2.73%) | 1.493 → 1.611 (+7.96%) | 5 |
| macOS 15 ALL | 40 | 7.866 → 7.849 (-0.21%) | 558.401 → 593.577 (+6.30%) | 19 |
| macOS 26 HEIC | 8 | 61.260 → 60.927 (-0.54%) | 1060.243 → 919.778 (-13.25%) | 4 |
| macOS 26 JXL | 8 | 182.875 → 181.385 (-0.81%) | 585.779 → 550.900 (-5.95%) | 3 |
| macOS 26 WEBP | 12 | 2.264 → 2.273 (+0.41%) | 4.316 → 6.119 (+41.78%) | 6 |
| macOS 26 APNG | 12 | 0.755 → 0.743 (-1.64%) | 1.325 → 1.339 (+1.06%) | 5 |
| macOS 26 ALL | 40 | 7.581 → 7.532 (-0.64%) | 559.391 → 547.362 (-2.15%) | 18 |

## Apple file provider and viewer on original files

The [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320602) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320601) jobs launched a fresh native helper for each input, build and trial in balanced order. The [probe](../tools/stage76_mac.cpp) calls the same file provider as the Quick Look extension. It times 256 px, an immediate repeat, then 96, 128, 512 and 1,024 px. File reads are included. The operating system file cache was not flushed. Finder, extension start-up and physical scanout are outside these numbers. Each animation then goes through the viewer with native row packing. Timing includes preparing and advancing one entire loop, excluding scheduled sleeps and verification. All six thumbnails and every displayed frame and delay contribute to the digest.

The [input selector](../tools/stage76_mac.py) checks lengths and SHA-256 on the 40 public inputs. The table uses geometric means of four-trial per-file medians in ms. The p95 column pools all first requests in the row. Peak resident memory in MiB covers the entire process for that file. [Per-file results](stage85-provider.json) include all timed sizes.

| Host | Public files | First 256 px, ms | First p95, ms | Repeat, ms | First frame, ms | Loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 8 HEIC | 55.928 → 57.471 (+2.8%) | 937.230 → 1137.154 (+21.3%) | 22.881 → 23.104 (+1.0%) | — | — | 123.8 → 123.9 (+0.1%) |
| macOS 15 | 8 JPEG XL | 157.971 → 149.697 (-5.2%) | 420.080 → 473.640 (+12.7%) | 0.236 → 0.244 (+3.4%) | — | — | 73.5 → 73.2 (-0.4%) |
| macOS 15 | 12 WebP | 2.589 → 2.405 (-7.1%) | 8.487 → 4.838 (-43.0%) | 0.088 → 0.078 (-11.3%) | 7.644 → 7.581 (-0.8%) | 41.378 → 40.710 (-1.6%) | 25.5 → 25.5 (-0.2%) |
| macOS 15 | 12 APNG | 0.725 → 0.706 (-2.7%) | 1.504 → 0.843 (-44.0%) | 0.032 → 0.030 (-6.0%) | 34.274 → 34.464 (+0.6%) | 34.753 → 34.946 (+0.6%) | 20.6 → 20.6 (-0.3%) |
| macOS 26 | 8 HEIC | 58.827 → 58.576 (-0.4%) | 981.149 → 1027.557 (+4.7%) | 23.359 → 23.402 (+0.2%) | — | — | 102.6 → 102.7 (+0.1%) |
| macOS 26 | 8 JPEG XL | 145.878 → 146.616 (+0.5%) | 445.029 → 416.331 (-6.4%) | 0.254 → 0.247 (-2.4%) | — | — | 70.9 → 70.8 (-0.1%) |
| macOS 26 | 12 WebP | 1.995 → 1.975 (-1.0%) | 6.581 → 4.148 (-37.0%) | 0.075 → 0.065 (-13.2%) | 5.791 → 5.678 (-2.0%) | 29.718 → 29.338 (-1.3%) | 23.2 → 22.9 (-1.3%) |
| macOS 26 | 12 APNG | 0.706 → 0.707 (+0.2%) | 0.847 → 0.842 (-0.6%) | 0.029 → 0.029 (-1.0%) | 35.038 → 35.057 (+0.1%) | 35.656 → 35.665 (+0.0%) | 21.5 → 21.5 (+0.0%) |

### Fixed inputs in the same file provider

The four CPV-2 inputs were generated in a separate process and used as files in the same test. A new helper was launched for each trial. Values are medians.

| Host | Input | First 256 px, ms | Immediate repeat, ms | Whole loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | HEIC | 77.274 → 88.481 (+14.5%) | 0.135 → 0.107 (-20.8%) | — | 101.5 → 105.1 (+3.5%) |
| macOS 15 | JPEG XL | 25.976 → 24.490 (-5.7%) | 0.184 → 0.158 (-14.4%) | — | 49.0 → 52.1 (+6.4%) |
| macOS 15 | WebP | 4.052 → 3.462 (-14.6%) | 1.614 → 1.567 (-2.9%) | 3.791 → 4.373 (+15.3%) | 57.4 → 57.5 (+0.2%) |
| macOS 15 | APNG | 5.318 → 4.977 (-6.4%) | 0.130 → 0.120 (-8.0%) | 20.732 → 20.153 (-2.8%) | 40.7 → 40.4 (-0.7%) |
| macOS 26 | HEIC | 70.130 → 70.596 (+0.7%) | 0.110 → 0.137 (+24.7%) | — | 57.2 → 57.2 (+0.0%) |
| macOS 26 | JPEG XL | 25.321 → 24.391 (-3.7%) | 0.145 → 0.192 (+32.6%) | — | 29.5 → 29.5 (+0.0%) |
| macOS 26 | WebP | 3.443 → 3.022 (-12.2%) | 2.333 → 2.184 (-6.4%) | 5.176 → 5.028 (-2.9%) | 58.4 → 58.3 (-0.1%) |
| macOS 26 | APNG | 4.672 → 4.863 (+4.1%) | 0.101 → 0.107 (+6.2%) | 19.188 → 19.155 (-0.2%) | 41.0 → 41.0 (-0.1%) |

### Multiple sizes from one original

| Host and format | Files | First 256 px, ms | First p95, ms | Repeat, ms | Four other sizes, ms | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 JXL | 8 | 157.971 → 149.697 (-5.24%) | 420.080 → 473.640 (+12.75%) | 0.236 → 0.244 (+3.36%) | 197.825 → 194.602 (-1.63%) | 73.486 → 73.223 (-0.36%) |
| macOS 15 HEIC | 8 | 55.928 → 57.471 (+2.76%) | 937.230 → 1137.154 (+21.33%) | 22.881 → 23.104 (+0.97%) | 930.790 → 920.615 (-1.09%) | 123.804 → 123.928 (+0.10%) |
| macOS 15 APNG | 12 | 0.725 → 0.706 (-2.65%) | 1.504 → 0.843 (-43.98%) | 0.032 → 0.030 (-5.98%) | 0.177 → 0.167 (-6.12%) | 20.636 → 20.580 (-0.27%) |
| macOS 15 WEBP | 12 | 2.589 → 2.405 (-7.12%) | 8.487 → 4.838 (-42.99%) | 0.088 → 0.078 (-11.27%) | 0.730 → 0.686 (-5.97%) | 25.519 → 25.472 (-0.19%) |
| macOS 26 JXL | 8 | 145.878 → 146.616 (+0.51%) | 445.029 → 416.331 (-6.45%) | 0.254 → 0.247 (-2.43%) | 174.653 → 180.819 (+3.53%) | 70.862 → 70.806 (-0.08%) |
| macOS 26 HEIC | 8 | 58.827 → 58.576 (-0.43%) | 981.149 → 1027.557 (+4.73%) | 23.359 → 23.402 (+0.19%) | 917.612 → 920.086 (+0.27%) | 102.562 → 102.669 (+0.10%) |
| macOS 26 APNG | 12 | 0.706 → 0.707 (+0.16%) | 0.847 → 0.842 (-0.62%) | 0.029 → 0.029 (-1.01%) | 0.166 → 0.162 (-2.43%) | 21.520 → 21.530 (+0.05%) |
| macOS 26 WEBP | 12 | 1.995 → 1.975 (-0.99%) | 6.581 → 4.148 (-36.97%) | 0.075 → 0.065 (-13.15%) | 0.577 → 0.570 (-1.24%) | 23.219 → 22.912 (-1.32%) |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.7.9 and B is 1.8.0. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage85-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320602)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 12.996 → 12.989 (-0.1%) | 12.653 → 12.755 (+0.8%) | 13.513 → 14.755 (+9.2%) | 3 |
| PNG | 33.806 → 32.324 (-4.4%) | 33.208 → 32.205 (-3.0%) | 42.108 → 37.279 (-11.5%) | 5 |
| WebP | 78.825 → 79.260 (+0.6%) | 80.608 → 77.867 (-3.4%) | 96.555 → 93.825 (-2.8%) | 4 |
| HEIC | 78.742 → 68.609 (-12.9%) | 71.124 → 68.884 (-3.1%) | 91.144 → 75.816 (-16.8%) | 5 |
| AVIF | 93.445 → 84.614 (-9.5%) | 86.606 → 85.516 (-1.3%) | 101.934 → 98.064 (-3.8%) | 5 |
| JPEG XL | 23.963 → 23.393 (-2.4%) | 20.391 → 23.005 (+12.8%) | 30.377 → 28.518 (-6.1%) | 4 |
| GIF | 0.191 → 0.207 (+8.3%) | 0.099 → 0.120 (+20.9%) | 0.197 → 0.286 (+44.9%) | 2 |
| Animated WebP | 2.178 → 2.253 (+3.5%) | 2.049 → 2.216 (+8.2%) | 3.659 → 2.793 (-23.7%) | 2 |
| APNG | 4.658 → 4.995 (+7.2%) | 4.628 → 4.614 (-0.3%) | 8.054 → 8.186 (+1.6%) | 4 |
| BMP | 4.734 → 5.082 (+7.3%) | 4.552 → 4.217 (-7.4%) | 5.932 → 5.391 (-9.1%) | 5 |
| **Geometric mean** | 11.879 → 11.823 (-0.5%) | 10.618 → 10.840 (+2.1%) | 14.887 → 14.407 (-3.2%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320601)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 13.207 → 14.324 (+8.5%) | 13.399 → 13.801 (+3.0%) | 15.015 → 18.390 (+22.5%) | 1 |
| PNG | 33.020 → 32.708 (-0.9%) | 33.320 → 32.902 (-1.3%) | 41.188 → 36.557 (-11.2%) | 5 |
| WebP | 75.150 → 78.385 (+4.3%) | 72.120 → 72.440 (+0.4%) | 92.677 → 83.744 (-9.6%) | 5 |
| HEIC | 64.879 → 63.999 (-1.4%) | 54.807 → 52.195 (-4.8%) | 75.465 → 61.597 (-18.4%) | 4 |
| AVIF | 86.206 → 84.313 (-2.2%) | 83.669 → 82.947 (-0.9%) | 104.442 → 93.688 (-10.3%) | 4 |
| JPEG XL | 18.233 → 18.747 (+2.8%) | 19.325 → 15.529 (-19.6%) | 27.401 → 24.400 (-11.0%) | 5 |
| GIF | 0.165 → 0.166 (+0.4%) | 0.104 → 0.104 (-0.3%) | 0.218 → 0.119 (-45.5%) | 5 |
| Animated WebP | 1.638 → 2.236 (+36.6%) | 1.428 → 1.946 (+36.3%) | 2.421 → 2.420 (-0.0%) | 0 |
| APNG | 4.206 → 4.812 (+14.4%) | 4.182 → 4.868 (+16.4%) | 4.807 → 5.154 (+7.2%) | 0 |
| BMP | 4.221 → 4.052 (-4.0%) | 3.856 → 3.955 (+2.6%) | 5.431 → 5.831 (+7.4%) | 3 |
| **Geometric mean** | 10.484 → 11.038 (+5.3%) | 9.626 → 9.849 (+2.3%) | 13.279 → 12.121 (-8.7%) | |

## Retained images on Apple silicon

The [surface probe](../tools/stage58_surface.cpp) opens three stills and three generated animations. For animations it keeps all 12 published pictures alive until the player has been released, then checks them. Each version ran in eight processes, alternating ABBA BAAB twice. Every process ran one warm-up and five timed iterations per input. The [individual results](stage85-held.json) separate decoding, advancing and creating Core Graphics images. Totals exclude verification and display delays. Component medians need not add up to the median total.

| System | Input | Decode, ms | Advance and publish, ms | Total median, ms | Total p95, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | JPEG | 34.647 → 33.123 (-4.40%) | — | 34.647 → 33.123 (-4.40%) | 45.794 → 43.577 (-4.84%) |
| macOS 15 | PNG | 39.388 → 36.109 (-8.33%) | — | 39.388 → 36.109 (-8.33%) | 49.714 → 53.205 (+7.02%) |
| macOS 15 | WebP | 84.172 → 77.803 (-7.57%) | — | 84.172 → 77.803 (-7.57%) | 105.672 → 106.238 (+0.54%) |
| macOS 15 | GIF | 1.770 → 1.751 (-1.06%) | 0.023 → 0.022 (-4.32%) | 1.796 → 1.773 (-1.26%) | 3.673 → 2.250 (-38.74%) |
| macOS 15 | Animated WebP | 3.757 → 3.374 (-10.20%) | 9.560 → 8.754 (-8.43%) | 13.087 → 12.726 (-2.76%) | 27.050 → 20.372 (-24.69%) |
| macOS 15 | APNG | 18.048 → 18.855 (+4.47%) | 8.430 → 9.126 (+8.25%) | 26.769 → 27.896 (+4.21%) | 39.654 → 35.618 (-10.18%) |
| macOS 26 | JPEG | 32.105 → 35.687 (+11.16%) | — | 32.105 → 35.687 (+11.16%) | 40.538 → 59.431 (+46.60%) |
| macOS 26 | PNG | 35.440 → 37.629 (+6.18%) | — | 35.440 → 37.629 (+6.18%) | 47.921 → 51.711 (+7.91%) |
| macOS 26 | WebP | 73.779 → 75.159 (+1.87%) | — | 73.779 → 75.159 (+1.87%) | 90.697 → 90.222 (-0.52%) |
| macOS 26 | GIF | 1.025 → 1.014 (-1.07%) | 0.029 → 0.027 (-5.05%) | 1.050 → 1.041 (-0.92%) | 1.425 → 1.300 (-8.77%) |
| macOS 26 | Animated WebP | 3.071 → 6.485 (+111.17%) | 4.592 → 4.583 (-0.19%) | 7.685 → 11.089 (+44.29%) | 10.853 → 16.512 (+52.15%) |
| macOS 26 | APNG | 18.783 → 19.942 (+6.17%) | 4.559 → 4.502 (-1.23%) | 23.961 → 24.664 (+2.94%) | 30.034 → 37.272 (+24.10%) |

### Sequential decoder control

The [single-playback test](../tools/stage55_motion.cpp) measured preparation plus frame advancement without the presentation queue. The median covers 36 repeats per version on each Apple host. The two versions agreed on the pixel digest. This control shows the difference between decoding one stream in a tight loop and preparing three frames ahead.

| Host | GIF, ms | WebP, ms | APNG, ms |
| --- | ---: | ---: | ---: |
| macOS 15 | 1.801 → 1.499 (-16.79%) | 4.328 → 3.930 (-9.20%) | 16.196 → 15.942 (-1.57%) |
| macOS 26 | 1.267 → 1.185 (-6.51%) | 4.579 → 6.509 (+42.16%) | 23.077 → 22.798 (-1.21%) |

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage85-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320602) | GIF | 1.483 → 1.480 (-0.2%) | 2.333 → 2.115 (-9.3%) | 0.027 → 0.026 (-3.2%) | 4 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320602) | WebP | 7.201 → 7.468 (+3.7%) | 9.418 → 24.192 (+156.9%) | 4.035 → 4.321 (+7.1%) | 2 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320602) | APNG | 20.862 → 20.656 (-1.0%) | 36.479 → 29.408 (-19.4%) | 4.182 → 4.061 (-2.9%) | 4 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320601) | GIF | 1.025 → 1.110 (+8.3%) | 1.325 → 1.628 (+22.9%) | 0.031 → 0.040 (+29.0%) | 3 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320601) | WebP | 7.208 → 9.705 (+34.6%) | 10.194 → 12.325 (+20.9%) | 3.900 → 3.904 (+0.1%) | 1 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320601) | APNG | 22.503 → 26.541 (+17.9%) | 36.039 → 30.547 (-15.2%) | 3.810 → 4.145 (+8.8%) | 1 |

## Viewer launch and focused timing

The [launch test](../tools/stage25_startup.py) opens the same generated 1920 × 1080 BMP in a fresh viewer process each time. Each job records the first launch of 1.7.9 and 1.8.0, then alternates them in five blocks of old, new, new, old. Windows measures the time to the window title containing the file name. The macOS measurement includes the full application self-test and exit. These are different operations. Compare versions only within a row. The first invocation can benefit from filesystem caching and is a single observation. [All launches](stage85-startup.json) are in milliseconds.

| Host | First, ms | Subsequent median, ms | Subsequent maximum, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 84.33 → 79.22 (-6.05%) | 81.24 → 81.24 (+0.00%) | 89.35 → 84.93 (-4.94%) |
| Windows ARM64 | 65.25 → 54.78 (-16.05%) | 52.33 → 52.96 (+1.20%) | 53.72 → 57.59 (+7.20%) |
| macOS 15 arm64 | 675.97 → 457.63 (-32.30%) | 229.90 → 200.29 (-12.88%) | 284.21 → 234.51 (-17.49%) |
| macOS 26 arm64 | 917.64 → 297.78 (-67.55%) | 566.87 → 385.45 (-32.00%) | 900.41 → 668.41 (-25.77%) |

The [focused decoder test](../tests/stage33_focus.cpp) ran twice per build. Each entry is the mean of the two process medians in milliseconds. Each workload produced one fingerprint across versions and architectures. [Inputs and fingerprints](stage85-repeat.json) accompany the table.

| Host | PNG thumbnail | HEIC thumbnail | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 52.907 → 53.271 (+0.69%) | 116.164 → 115.434 (-0.63%) | 2.240 → 2.137 (-4.57%) | 10.035 → 9.813 (-2.21%) | 25.931 → 25.646 (-1.10%) |
| Windows ARM64 | 61.934 → 62.647 (+1.15%) | 96.504 → 96.055 (-0.47%) | 1.487 → 1.424 (-4.26%) | 5.357 → 5.318 (-0.73%) | 22.960 → 22.676 (-1.24%) |
| macOS 15 arm64 | 34.804 → 32.158 (-7.60%) | 64.641 → 64.669 (+0.04%) | 1.178 → 0.925 (-21.46%) | 7.328 → 7.038 (-3.96%) | 20.012 → 20.091 (+0.39%) |
| macOS 26 arm64 | 34.957 → 41.838 (+19.69%) | 64.058 → 61.944 (-3.30%) | 1.075 → 1.029 (-4.29%) | 4.762 → 4.218 (-11.42%) | 18.845 → 18.177 (-3.54%) |

## Release checks

Release binaries and platform comparisons used the [final candidate](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/59ae68c0a80833bd3b23b3cad890411c67eb9cdde5d706f14eb4dc98cdda23d9). The first trial used size optimisation for camera_codec.cpp. Its [camera measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53154032829) showed longer development times, including RW2 and ORF, so the final configuration keeps speed optimisation for that module. The four Linux replay groups (corpus, vectors, loops and sensor inventory) used the [same C++ decoders](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/9c2563cc9ba045b6b7aea1730f0f478f612b3064d929ea0e0fc30ecb5c0ff518). The build flag change applies only to Windows and macOS. Reconfiguring the Linux release build required no object changes. The final candidate also ran the registered suite on both Linux architectures.

* The [Clang jobs on Linux x64 and ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320625) each ran 17 suites with AddressSanitizer and UndefinedBehaviorSanitizer. All 34 completed. Leak detection was disabled.
* [Windows AMD64 and ARM64, Linux x64 and ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320624), [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320602) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320601) ran 1,396 CTest invocations without failures or skips. Counts by host are Windows x64 (AMD64) 236, Windows ARM64 236, macOS 15 arm64 232, Linux x64 230, Linux ARM64 230, macOS 26 arm64 232. Linux validates the shared code. It has no release package.
* [The four animation shards](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53154033036), [the two full Windows checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320634) and the two Apple jobs each covered 681 GIF, 651 animated WebP and 532 APNG files. Each system checked 1,864 loops with 112,439 frames plus five thumbnail sizes, as well as the previous raster and regional checks. These sets overlap. Counts refer to separate tests.
* [Vector and animation checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53154032927) matched 1,443 recorded results and 111 SVGA controls.
* [The 2,736-file public regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53154032825) reproduced 2,422 recorded outcomes in the first pass. [The replay ledger](stage85-public-rechecks.csv) records the 314 remaining inputs, lengths, SHA-256 identifiers and mirror results. Rechecks brought the total to 2,651. The 85 missing originals were unavailable from the source and verified mirrors. They remain untested in this run. Reproduced outcomes include expected refusals.
* [Windows source kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53156320583) and the Apple jobs also compiled independently exported sources. [Installer lifecycle tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53161206678) covered installation of 1.7.9, upgrade to 1.8.0 and removal on four hosts. The Windows checks include Explorer registration. The Apple package includes the viewer and Quick Look extension. The public release contains three installers and three architecture-specific source kits only. The final source exports differ from the tested exports only in the README links to this report. All other files were compared byte for byte.

Windows packages are unsigned. The macOS application and Quick Look extension are ad hoc signed. The installer has no Developer ID signature or Apple notarization. The Windows ARM64 host does not measure a physical Snapdragon laptop. Apple measurements use virtual Apple silicon hosts. Manual interaction on individual devices remains outside these automated checks.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.8.0) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53167735643)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.7.9 and skipped the update from 1.8.0.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.8.0-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.0/ClassicPhotoViewer-1.8.0-Windows-ARM64-source.zip) | 1993930 | `6e24212572aca128cab9ed33913ad9cdbf42b4d3c3ea14cf0cf0d66bd5bb28b6` |
| [ClassicPhotoViewer-1.8.0-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.0/ClassicPhotoViewer-1.8.0-Windows-x64-AMD64-source.zip) | 1994604 | `89a6208e10a0ea1d91d7b35faef6428b05fcfa3471dae7c6ee0558e03285ae86` |
| [ClassicPhotoViewer-1.8.0-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.0/ClassicPhotoViewer-1.8.0-macOS-Apple-silicon-arm64-source.zip) | 1850510 | `e8d693ef5e81262bdca202f8ab2b3351ae89b5f6182307e73b4b34aa09bb0420` |
| [ClassicPhotoViewer-1.8.0-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.0/ClassicPhotoViewer-1.8.0-macOS-Apple-silicon-arm64.pkg) | 6357651 | `4ba5937596402c9f07bf74b6c5f0b4941293aa35e00cbf064e51e2b00eef9426` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.0/ClassicPhotoViewerSetup-arm64.exe) | 13917184 | `5779b7f2fa5364314c236daa5efc38b7ad82dc0adcbc6409c38645643f855aa5` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.8.0/ClassicPhotoViewerSetup.exe) | 14637568 | `854287b601eda6cab417427529b1173ba60703dac28fbb19dfbc6aa64872880f` |
