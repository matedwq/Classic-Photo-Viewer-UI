# Classic Photo Viewer UI 0.4.7 · Specialist files

[Windows release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.4.7) · [Supported profiles](RELEASE_0.4.7_README.md) · [Test record](../tests/native_release_stage.json) · [Public sample manifest](../tests/p523_specialist_corpus.jsonl)

This release groups 0.4.5 through 0.4.7. All production readers, scaling and thumbnail paths use project C++23. External tools only supply test data and independent comparisons.

## 0.4.5 · Legacy images and brushes

- Added WPG bitmap records, grayscale CUT, VIFF, XV 332, one-dimensional T.4 fax and GIMP GBR, PAT and GIH assets. The viewer also indexes sampled Photoshop ABR tips. Page controls navigate the collection. Selecting a tip decodes its data on demand. Checked all 52 tips across four public collections in both directions.
- QuickDraw uses the existing native path engine for selected line, shape, polygon and text records. Maya CIMG handles raw and run-length tiles with 8-bit or 16-bit channels. Added IFF RGB8, Photo CD overview handling and FlashPix JPEG marker support.
- In the 441-file legacy survey, 366 displayed with thumbnails, up from 319. The gains were 37 PICT, six Maya IFF, two ILBM, one RGB8 and one Photo CD. The separate vector replay also gained a PICT file named with a WMF suffix.

## 0.4.6 · Texture inspection

Page navigation visits levels within a surface, then the next face or layer. The title shows the current selection. Hold Ctrl and press 1, 2, 3 or 4 to isolate red, green, blue or alpha. Ctrl+0 returns to color. Level selection for shell thumbnails stays independent of manual browsing.

- Added indexing for supported DDS, KTX, KTX2, Basis, PVR, VTF and BLP layouts. Standalone ASTC exposes its single surface. Fixed stale DDS tags, padded RGB rows, duplicate BLP slices and predictor groups on odd Basis block widths. Added predictive Basis array support and specialized PVRTC kernels by generation and block width.
- In the 877-file texture survey, 804 displayed with thumbnails, up from 795. Five PVR and four KTX files gained experimental PVRTC2 decoding. The indexed subset contained 720 readable inputs with 4,252 renderable surfaces and levels. 429 exposed more than one selection. The test checked page dimensions and successful raster creation. Only selected cases have independent color references.

## 0.4.7 · Scientific images and scans

- Added palette-indexed DICOM, compressed CZI subblocks, shuffled GZIP_2 FITS tiles, more Rice word sizes, binary NIfTI, hex and bzip2 NRRD and four-bit MRC. Improved OME description and reduced TIFF directory recognition and SVS associated-label handling. The scientific survey went from 253 to 254 of 352 with thumbnails. One additional attached bzip2 NRRD passed. This set includes non-image tables, unrelated MAP data, damaged inputs and unsupported profiles.
- Standalone JBIG uses single-resolution stripe decoding. JBIG2 supports selected generic, arithmetic symbol, text and refinement segments. The decoder can use its page buffer directly for the first full-size region. All 39 readable first pages in 50 distinct JBIG2 files matched an independent jbig2dec result across 246,074,448 pixels. The large 6,600 × 5,100 scan also passed thumbnail admission.
- These are visual inspection paths. Medical interpretation, diagnostic calibration, automatic slide stitching and arbitrary external references are outside their scope.

## Coverage and remaining limitations

The new public manifest records 291 distinct byte streams from six GitHub organizations after deduplication. 279 opened and produced thumbnails. Results by suffix are 192/192 PAT, 41/42 GBR, 3/3 GIH, 1/1 ABR, 39/50 JBIG2 and one each for JBIG, WPG and VIFF. The failed GBR is an eight-byte placeholder. The survey fell short of 100 independent samples per rare format. The [analytic test](../tests/p523_specialist_pixels.py) adds 100 generated inputs each for 12 profiles and checks full image and thumbnail pixels separately. Generated tests do not count as public files.

- Rawzor remains unsupported. A verifiable specification and representative input files are still needed. FLIF retains its limited non-interlaced path. WPG vector drawings, additional QuickDraw operations, color profiles and mixed layers, external CUT palettes, brush dynamics, high-resolution Photo CD residuals and some FlashPix layouts remain open.
- PVRTC2 local palette modes are approximate. Additional Basis and KTX2 supercompression, ASTC profiles, volume layers, sparse cubes and vendor layouts remain open.
- Eleven JBIG2 inputs did not decode. Additional Huffman, dictionary, halftone and embedded stream combinations remain open. Fax, JBIG, FITS, CZI, DICOM, GeoTIFF, OME-TIFF and SVS have profile and resource limits. File extensions alone cannot establish support.

## Performance

The table compares 0.4.4 / 0.4.7 in milliseconds. A dash marks an unavailable baseline. Six fresh processes ran per case in alternating order on a single logical CPU. Each measured the first request and five warm repeats. Input bytes were already in memory. First request refers to process state. The OS cache was left intact. Peak RSS covers the candidate process with both full display and thumbnail. Read counts refer to 256 px thumbnail stream requests. These are Linux native core measurements. The separate Windows Explorer checks cover behavior and installation.

| Sample and SHA-256 prefix | First thumbnail | Warm median | Warm p95 | Full median | Bytes read | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| DDS dd30aa41 | 0.215 / 0.205 | 0.127 / 0.130 | 0.193 / 0.269 | 2.070 / 2.082 | 36,880 | 11.7 |
| KTX2 ef964b50 | 0.398 / 0.366 | 0.222 / 0.210 | 0.290 / 0.291 | 7.867 / 7.149 | 13,074 | 19.7 |
| KTX d2430e0c | 2.314 / 2.019 | 1.990 / 1.673 | 3.193 / 1.990 | 31.798 / 26.960 | 349,772 | 12.0 |
| PVR 891bccdb | — / 3.312 | — / 3.198 | — / 3.820 | — / 42.581 | 47,632 | 15.1 |
| DCM 13d21761 | 1.105 / 1.095 | 0.969 / 0.993 | 1.318 / 1.202 | 2.814 / 2.769 | 9,844 | 12.1 |
| CZI 53f7448a | 13.518 / 15.104 | 13.172 / 13.351 | 15.099 / 17.356 | 10.593 / 11.296 | 1,735,468 | 12.1 |
| PICT e1462e46 | — / 0.703 | — / 0.551 | — / 0.738 | — / 5.035 | 2,468 | 12.4 |
| GBR 8a60747e | — / 1.804 | — / 1.748 | — / 2.011 | — / 0.676 | 1,049,183 | 12.1 |
| ABR 19f96c5b | — / 4.966 | — / 4.660 | — / 8.785 | — / 0.831 | 3,676,087 | 12.1 |
| JB2 3195e722 | — / 142.050 | — / 144.822 | — / 158.487 | — / 115.204 | 19,624 | 165.0 |
| PAT f7184c74 | — / 2.065 | — / 1.774 | — / 1.978 | — / 0.434 | 787,026 | 12.1 |

The sampled KTX PVRTC1 path improved after specialization. Other timings vary by case, with slight increases on some inputs. No universal speedup is claimed. All five common benchmark inputs preserved both pixel fingerprints. Across 1,703 readable legacy, scientific, brush, scan and texture inputs, all 8,515 thumbnail requests at 96, 128, 256, 512 and 1,024 px succeeded. The optimized kernels preserved each of these output fingerprints.

## Regression and release

These sets overlap. Totals describe individual checks.

- All 158 local CTest cases passed. All 2,736 compatibility outcomes matched, with 2,710 displays and thumbnails, including 20 partial images, two posters and two base layers. The professional replay had 1,038 displays and 1,039 thumbnails from 1,071 cases. The six comparison sets total 3,440 inputs and gained 57 displays with no losses or changes to previously decoded fingerprints.
- The independent animated WebP checks matched all 17,403 frames across 300 files and another 337 frames in seven YTLR animations. GIF matched all 6,125 delays and 6,106 visible frames across 135 inputs. The remaining 19 visible differences are unresolved. APNG covered 97 sequences and 905 frames, including 18 recovered frames. The vector and animation replay preserved 1,688 of 1,689 outcomes and added the PICT success.
- JPEG passed 400 header-gap checks, 144 coding groups and 63 JPEG XT SDR bases. JPEG 2000 passed 20 independent lossless cases. TIFF dispatch passed 3,412 pixel checks and rejected 237 invalid cases. The original 900 generated scientific checks and the additional 1,200 analytic examples passed. Seven PDF files and one FB2 file matched previous page fingerprints over all 3,372 pages in forward and reverse order.
- [Windows integration](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50979921325), [machine upgrade](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50979921421) and [full Linux and Windows qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50979921359) passed for revision 0993d3238e06. The [independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50993007700) and [publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50993171351) verified the qualified artifacts. All five downloads were checked against the release hashes and the source ZIP matched all 441 clean source files. The tag and main point to the [same commit](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/cfd169dc79b3ac7060f0927524ed724cce0963ff95db1bbef224a86c73bdd16e).
