# Classic Photo Viewer UI 0.2.4 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.2.4) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/4ba4a83488308315a463f4d065ba0aaca444bc2cc6a9966222e2787be43c7bd7)

[Full regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50646407631) · [Windows installation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50646407608) · [RAW and professional formats](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50646407601) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50654570199) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50654726849)

## Native JPEG and legacy formats in 0.2.4

The viewer and thumbnail provider now share native C++23 readers for additional JPEG formats, BPG, a subset of FLIF, Photo CD, FlashPix, QuickDraw raster records, IFF bitmaps, MacPaint and monochrome mobile images. Setup offers 146 extensions and preserves previous selections on upgrade. No external decoders, model downloads, OLE activation or browser rendering are required at runtime.

### Public inputs

[Source list and outcomes](../tests/p64_legacy_corpus.jsonl) records the SHA-256, source URL, dimensions when available, first image result and thumbnail checksums. This is a mixed set of 441 distinct inputs from 45 public repositories. It includes invalid tests, signature fragments and other file types. Only the IFF extension reached 100 distinct inputs, including non-bitmap forms. The goal of 100 real examples per new format remains open. Generated fixtures are separate.

| Extension | Inputs | Display | 256 px thumbnail |
| --- | ---: | ---: | ---: |
| BPG | 24 | 24 | 24 |
| FLIF | 15 | 1 | 1 |
| FPX | 47 | 44 | 44 |
| IFF | 100 | 63 | 63 |
| ILBM | 27 | 23 | 23 |
| JLS | 29 | 21 | 21 |
| JPF | 3 | 3 | 3 |
| JPM | 2 | 1 | 1 |
| JPX | 2 | 1 | 1 |
| JXS | 7 | 6 | 6 |
| LBM | 4 | 4 | 4 |
| MAC | 14 | 12 | 12 |
| MJ2 | 2 | 1 | 1 |
| OTB | 1 | 0 | 0 |
| PCD | 30 | 26 | 26 |
| PCT | 18 | 14 | 14 |
| PICT | 64 | 22 | 22 |
| WBMP | 52 | 32 | 32 |
| ALL | 441 | 298 | 298 |

The 0.2.3 probe displayed one input, a PNG with a PICT extension. The 298 successful first views include that PNG, 35 QuickDraw raster records, 26 Photo CD Base images, one JPM main image and one BPG poster. They do not establish complete file playback or page fidelity. Of 143 rejected inputs, 14 are signature fragments, 25 are malformed tests or inconsistent headers, 29 are other IFF forms and four contain other data. There are 58 unsupported variants and 13 rejections with no final classification. The only .otb file in this set is a font. The Nokia checks below use generated bitmaps.

### Performance and independent checks

Six paired runs alternated order on a single pinned CPU. Times are median totals from in-memory C++ probes on Linux. They exclude disk, window startup and the Windows shell cache. Timing is sensitive to machine load.

| Photo CD, 26 images | Full Base path | Stored-level path |
| --- | ---: | ---: |
| 256 px thumbnails | 96.17 ms | 26.51 ms |
| Bytes requested | 109,306,272 | 3,940,768 |
| Full display | 46.30 ms | 48.38 ms |

The baseline is the same decoder with stored-level selection and direct seeking disabled. The previous release did not decode Photo CD. Thumbnail time fell by 72.4% and read volume by 96.4%. The smaller stored pictures yield different thumbnail pixels. All full display hashes matched. Full display was 4.5% slower in this run.

A second six-pair comparison against **0.2.3** used 400 existing PNG, APNG, GIF and WebP inputs. The 395 successful thumbnails took 2,345 ms in 0.2.3 and 2,201 ms in 0.2.4. The 290 successful direct still-image decodes took 3,000 and 2,950 ms respectively. Outcomes and successful pixel hashes matched. This direct decoder benchmark omits the animation playback paths, which have separate regression checks.

- All 441 stream results matched the snapshot path. A second run with address and undefined-behaviour instrumentation on the changed readers and dispatch reproduced the results.
- All 21 decoded JPEG-LS files and six decoded JPEG XS files matched independent samples after scaling to the 8-bit display range. Six JPEG 2000 RGB codestreams were within one code value per channel. All 200 frames of the eight-second MJ2 clip matched independent YUV decoding with the same RGB conversion.
- Seven generated grayscale FLIF images and the public solid-color FLIF matched expected pixels. Another 100 generated WBMP and 100 Nokia OTA images matched the expected bitmap pixels and produced thumbnails.

### Scope and limitations

JPEG AI remains deferred. There is no qualified project decoder or validated model and stream set. FLIF support is experimental, with one successful public input. Interlaced and animated FLIF are unsupported. BPG animation displays a poster. JPEG XS covers selected full-sampling short-packet 5/3 profiles. JPEG-LS omits subsampled layouts. JPX displays a first codestream and JPM a main color image. Arbitrary layers, compound pages, embedded RGB profile conversion and additional video tracks are outside this reader.

QuickDraw renders a supported raster record and skips vector-only drawings. FlashPix handles selected tiled JPEG and raw layouts. IFF coverage centers on ILBM and PBM. Photo CD stops at Base and uses Base/4 or Base/16 for small thumbnails. WBMP expects type 0 with a zero fixed header. See the release README for the supported profiles.

### Regression

- Linux CTest passed 158 of 158 tests. The compatibility replay matched all 2,736 expected outcomes, including known unsupported or malformed inputs. It displayed 2,688 files and returned 2,686 thumbnails.
- The professional corpus displayed 1,038 of 1,071 files and returned 1,039 thumbnails. The additional comparisons preserved the expected outcomes on 454 RAW inputs, 514 layered documents, 588 HDR and film files, 877 texture inputs and 1,689 vector and animation files. One rejected .wmf with a QuickDraw header gained a more specific error message.
- Pixel comparisons covered 17,403 frames from 300 animated WebP files and 337 frames from seven YTLR animations. Nine public AVIF tracks played 124 frames. JPEG checks covered 400 header gap variants and 144 coding groups. TIFF checks matched 3,412 cases and rejected 237 malformed inputs.
- The Windows integration job passed 16 tests, the Properties and Checksums dialog smoke test and all-users migration, including the 0.2.3 upgrade in a Unicode path with thumbnails and the exact file type selection preserved.
