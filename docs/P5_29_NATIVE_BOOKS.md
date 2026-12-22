# Stage 13 · Books and scans · 0.6.5 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.6.5) · [Qualified development source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/bd3cf94005b6d867bd10719457cac142aadce816107103a8a7d054bdeab1dc51) · [Clean main commit](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/de544e494df4bf6e8b8bacaeb13a38ecea9968f3a81a1e1ec19b3ac63afa7f66)

[Full Linux and Windows](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51141878425) · [Windows integration](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51141878422) · [Windows upgrade](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51141878559) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51163512866) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51163822928)

## What changed

**0.6.3** covers embedded TrueType and CFF fonts, OpenType wrappers, horizontal CID widths, variable-width CMap codes, cidchar, cidrange, bfchar and bfrange. Source codes, character IDs and UTF-16 destinations are tracked separately. Embedded outlines remain the first choice. The fallback can display Cyrillic. Packed image and mask samples, PNG and TIFF predictors, color keys, interpolated alpha and matte removal extend the passive PDF display list.

**0.6.4** adds the T.88 Annex B standard tables, collective symbol bitmaps, Huffman text and single-symbol arithmetic refinements to the project JBIG2 decoder. The JPEG 2000 reader supports RESET contexts and repeated component defaults. PDF scans support additional filter wrappers. The shell can rasterize large virtual pages directly at thumbnail size. DjVu resolves named shared dictionaries in supported bundled directories. XPS follows document references, page order and numbered package fragments. Repeated XPS brushes reuse the decoded image.

**0.6.5** retains up to three unrotated book overviews and associated drawing data under a 64 MiB history budget. An oversized entry bypasses history. The current document, decoder scratch storage and tile queue have separate budgets. Changes of file invalidate history. Snapshot verification surrounds navigation. Cancelling pending zoom work leaves finished tiles available for the same page, source epoch, rotation, scale, DPI and display mode. Missing page slots remain addressable. The viewer may advance past missing sheets among the first four pages. Checksums and malformed compressed data still cause failures. Page Up and Page Down turn pages. Previous, Next and the corresponding arrows switch files.

## Regression

[Public input manifest](../tests/p529_books.jsonl) includes 2,179 distinct SHA-256 values, URLs, byte lengths, baseline outcomes and current reference hashes. No private books or page images are included. Public PDF data includes 220 previously tracked cases and 1,827 new distinct documents from Mozilla PDF.js, PDFium, Apache PDFBox and veraPDF. These collections include intentionally malformed test cases.

| Format | Distinct | First page 0.6.2 | First page 0.6.5 | Thumbnail 0.6.2 | Thumbnail 0.6.5 |
|---|---:|---:|---:|---:|---:|
| PDF | 2,047 | 1,860 | 1,886 | 1,859 | 1,887 |
| XPS | 100 | 88 | 96 | 88 | 96 |
| DjVu | 32 | 30 | 30 | 30 | 30 |

The development probe in tests/p61_layers_probe.cpp takes newline-separated local paths on stdin and attempts both a 256-pixel stream thumbnail and the first page independently. Hashes record rendered BGRA, including alpha. A successful preview can contain only part of a page. No prior open or thumbnail success was lost on these inputs. One PDF yields a thumbnail only. Both rejected DjVu inputs are external indexes. Four XPS inputs remain unreadable, including an unpackaged reference and complex drawing cases.

- All 3,479 pages in eleven PDFs and one FB2 rendered in both directions. Each return visit matched the original native page hash. Of these, 107 pages also underwent comparison with independent MuPDF renders at 1.5×, reduced to one third for comparison. Median mean absolute RGB difference was 1.281 out of 255. Lowest correlation was 0.9681. There were no fallback text runs on those 107 pages.
- Two 101 × 317 regions on each of the 107 pages yielded 30 differing channel bytes across 6,851,638 pixels. The automated zoom test also compares four rotations and an oversized virtual canvas. The history move and retrieval test preserved all 107 buffers and matched fresh decoding. Median fresh preparation took 120.25 ms. The median history operation alone took 861 ns, excluding file checks, drawing and screen refresh.
- Among 40 changed public PDF and XPS first pages compared to the independent renderer, mean absolute error decreased on 29 and increased on 10. Changes below 0.001 are rounded. In particular the JPX matte fixture gives half-transparent white over gray when the green and blue matte contributions are removed. The independent renderer retains a tint. A synthetic XPS transform case and the book comparisons cannot establish exact rendering for all producers.
- Local CTest passed 158 of 158. All 2,736 compatibility outcomes matched, including 2,711 opens and thumbnails. The professional replay covered 1,071 samples with 1,038 displays and 1,039 thumbnails. The 1,002-case internet replay matched at five sizes, including 977 readable inputs. All 1,689 vector and animation replay records matched.
- All 17,403 frames in 300 animated WebP files and 337 animated certification frames matched. GIF timing matched on 6,125 frames, with 6,106 visible matches. APNG covered 97 sequences including partial recovery. TIFF dispatch covered 3,412 exact checks and 237 expected rejections. See [machine-readable results](../tests/native_release_stage.json) for additional checks and asset digests.

## Timings in milliseconds

Linux Release, same machine, 328 distinct previously readable local inputs with thumbnails. Alternating builds, first pass excluded, five warm passes per input. The probe reads the source into memory before timing. It generates the thumbnail first and then separately renders page one. Additional decoding can cost time and a faster median does not imply every document is faster.

| Format | Inputs | Version | Thumbnail median | Thumbnail p95 | Page median | Page p95 |
|---|---:|---|---:|---:|---:|---:|
| PDF | 210 | 0.6.2 | 0.665 | 12.432 | 1.159 | 50.973 |
| PDF | 210 | 0.6.5 | 0.712 | 14.562 | 1.194 | 64.544 |
| DjVu | 30 | 0.6.2 | 14.741 | 80.493 | 41.693 | 300.537 |
| DjVu | 30 | 0.6.5 | 13.825 | 82.460 | 39.258 | 305.569 |
| XPS | 88 | 0.6.2 | 2.377 | 20.047 | 3.144 | 45.210 |
| XPS | 88 | 0.6.5 | 2.134 | 18.009 | 3.119 | 41.754 |

Windows x64 direct COM calls, five per size per file. The audit compared all five output hashes at each size and rechecked the input hashes after the run. Table entries are medians and exclude Explorer cache and process startup.

| Public PDF | 96 | 128 | 256 | 512 | 1024 |
|---|---:|---:|---:|---:|---:|
| issue9418.pdf | 4.26 | 4.45 | 5.33 | 8.08 | 15.3 |
| jp2k-resetprob.pdf | 1.53 | 1.58 | 1.48 | 1.49 | 1.47 |
| bitmap-symbol-symhuff-texthuff.pdf | 2.39 | 2.98 | 6.43 | 12.9 | 26.8 |

## Remaining limits

Documents remain passive previews. Unsupported fonts, vertical writing, predefined or inherited maps, complex scripts and missing glyphs can give incomplete text. Some shading, filters, blends, encrypted files, custom JBIG2 tables and aggregates, JPEG 2000 component overrides, DjVu external resources and XPS brushes remain limited. Page limits, decode work and memory bounds apply. A first visit to a large page can still block while its overview is prepared. Tile rendering is asynchronous. No third-party decoder or system imaging backend was added to the application or thumbnail provider.
