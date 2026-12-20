# Classic Photo Viewer UI 0.2.6 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.2.6) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/fb1e70df1e2bd10133d24f145810655c70ba080760e09a07818ceb551f183a5c)

[Full regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50671577007) · [Windows installation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50671576973) · [RAW and professional formats](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50671577004) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50679652504) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50679814754)

## Native scientific images

The viewer, thumbnail DLL and diagnostic program share the project's C++23 readers. PgUp and PgDn select available planes. Manual file navigation and the animation timer retain their existing roles. This stage leaves document scaling and comic compression support unchanged.

**Use only for visual inspection.** Intensity mapping produces 8-bit display data. The viewer does not perform clinical measurements, reconstruct a patient coordinate system, register separate scans or reproject map coordinates. Use specialist software for those tasks. A successful preview establishes neither diagnostic accuracy nor correctness of later planes.

### Public input survey

The [manifest](../tests/p66_scientific_corpus.jsonl) records immutable URLs, SHA-256, dimensions and first-raster results. The first 352 files had 34 successes with 0.2.5 and 247 with 0.2.6, with no previously openable input lost. A second pass added 104 distinct files, stopping at 100 successful image and thumbnail pairs for DICOM and FITS. Stream and snapshot results matched on all 456 public inputs. The changed scientific, TIFF, scene, thumbnail and DEFLATE units were also exercised with AddressSanitizer and UndefinedBehaviorSanitizer on the 456 inputs and the 900 synthetic cases. The selection is intentionally biased and the figures cannot estimate success rates on arbitrary scans.

| Family | Distinct files | First image | 256 px thumbnail |
|---|---:|---:|---:|
| DICOM | 147 | 100 | 100 |
| NIfTI | 10 | 9 | 9 |
| NIfTI gzip | 100 | 100 | 100 |
| NRRD | 15 | 14 | 14 |
| MRC and other .map files | 19 | 2 | 2 |
| FITS | 154 | 100 | 100 |
| CZI | 4 | 4 | 4 |
| OME-TIFF | 4 | 4 | 4 |
| SVS | 3 | 2 | 2 |
| **Total** | **456** | **335** | **335** |

The .map group contains two MRC maps and 17 unrelated files. The corpus also includes non-image DICOM objects, FITS tables, deliberately invalid files and unsupported compression. The remaining failures include actual images such as some encapsulated JPEG and JPEG 2000 DICOM data and bzip2 NRRD.

Two additional public header and image pairs from [NiiVue](https://github.com/niivue/niivue/tree/63f1dbc2a89922ee51ee2964bbb94bb831f8a187/packages/niivue/demos/images) and [libvips](https://github.com/libvips/libvips/tree/5a91764cb8efa4a20c821ff976f04f67ada002fd/test/test-suite/images) produced matching first and last plane hashes from either extension. They contain 34 NIfTI and 63 Analyze planes respectively. Lookup uses a local same-stem sibling. An Explorer stream without a companion cannot supply a paired thumbnail. General .gz registration is excluded.

The separate generated matrix checked expected BGRA pixels and thumbnail pixels on 100 small examples each of NIfTI 1, NIfTI 2, compressed NIfTI, NRRD, MRC, FITS, DICOM, attached PDS3 and CZI. Tests cover byte order, numeric representations, plane order, windows and inversion. These fixtures are excluded from public file counts. The basic CZI reader presents uncompressed subblocks separately. It does not stitch mosaics. OME-TIFF, LSM, SVS and GeoTIFF rely on the available TIFF codecs. Large planes, unusual transfer syntaxes and external or compressed data can exceed the supported subset or resource limits.

### Speed and quality

The 256 px thumbnail comparison used six alternating rounds on one logical CPU under Linux. It covered 21 public inputs above 256 px and two generated 16-bit volumes. Both paths used in-memory streams. The reference disabled selective plane reads and direct scientific reduction in the same revision. Medians are for the sum of calls within a round. These are codec timings and exclude cold storage, Explorer and COM startup.

| Group | Files | Full first plane, ms | Optimized, ms |
|---|---:|---:|---:|
| CZI | 3 | 36.89 | 34.13 |
| DICOM | 3 | 8.39 | 4.16 |
| FITS | 7 | 49.52 | 28.00 |
| NIfTI gzip | 5 | 126.31 | 119.01 |
| NRRD | 3 | 66.71 | 44.54 |
| OME .tif | 1 | 2.19 | 2.31 |
| OME .tiff | 1 | 3.05 | 3.00 |
| **All** | **23** | **318.97** | **235.32** |

The two uncompressed volumes requested 1,643,052 of 18,874,452 bytes and 1,030,188 of 15,360,083 bytes, including repeated header reads. Full display hashes were identical. Exact target-grid integration matched all dimensions and 22 of 23 thumbnail hashes. A JPEG-compressed DICOM using reduced JPEG decoding differed by at most one byte level, with mean absolute channel error 0.013 out of 255. Compressed volumes can require full decompression, and individual timings can fluctuate.


On 400 existing public PNG, APNG, GIF and WebP inputs, all recorded outcomes and pixel fingerprints matched 0.2.5 across six alternating rounds. The median total time for 395 successful thumbnail calls was 2,239.18 ms in 0.2.5 and 2,249.84 ms in 0.2.6. The 290 successful display calls took 3,017.05 ms and 3,026.58 ms respectively. The small increases of 0.5% and 0.3% are within the range where shared-host load can influence the result.

### Regression

- Linux CTest passed 158 of 158 tests. The compatibility replay matched all 2,736 expected outcomes, including known unsupported or malformed inputs. It displayed 2,688 files and returned 2,686 thumbnails.
- The professional corpus displayed 1,038 of 1,071 files and returned 1,039 thumbnails. The additional comparisons preserved the expected outcomes on 454 RAW inputs, 514 layered documents, 588 HDR and film files, 877 texture inputs, 441 legacy-format files, 668 document and comic files and 1,689 vector and animation files.
- Pixel comparisons covered 17,403 frames from 300 animated WebP files and 337 frames from seven YTLR animations. Nine public AVIF tracks played 124 frames. JPEG checks covered 400 header gap variants and 144 coding groups. TIFF checks matched 3,412 cases and rejected 237 malformed inputs.
- The Windows integration job passed 16 tests, the Properties and Checksums dialog smoke test and all-users migration, including the 0.2.5 upgrade in a Unicode path with thumbnails and the exact file type selection preserved.

The standalone RAW comparison probe was built before the final change to the scientific thumbnail grid. The RAW decoders were unchanged. The vector comparison was repeated on the final revision. The complete compatibility replay and CI qualification use the final revision. One PICT input required an extra 540-byte signature probe. Its image and thumbnail pixels were unchanged.
