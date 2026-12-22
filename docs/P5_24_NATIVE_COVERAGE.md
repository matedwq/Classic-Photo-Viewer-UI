# Classic Photo Viewer UI 0.5.0 · Document fidelity and performance

[Windows release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.5.0) · [Supported profiles](RELEASE_0.5.0_README.md) · [Test record](../tests/native_release_stage.json) · [Additional public cases](../tests/p524_pdf_corpus.jsonl)

Stage 8 groups 0.4.8 through 0.5.0. Production code uses the project's own C++23 readers, rasterizer and thumbnail provider. Reference tools are used only in testing.

## 0.4.8 · Document rendering

- PDF and PDF-based AI now map horizontal CID characters through embedded CFF charsets and the correct font dictionary, including local subroutines. They honor CID widths, TrueType glyph maps and escaped encoding names. Previously, glyph indices could point to unrelated characters. Empty appearance streams no longer obscure page content.
- Improvements include indexed LZW, row predictors, resampling gray soft masks, some embedded JPX and JBIG2 images, regular arithmetic halftones, clipped axial gradients and dash patterns. Repeated one-bit masks share raster data. Compact rectangular clips keep 4 × 4 subpixel coverage without a full mask per rectangle.
- Zoom uses the cached scale with the greatest relevant coverage while a sharper region is pending. EPS supports rectangular clips and constant opacity, XPS supports solid opacity masks and XML character references, and SVG applies group opacity after composition. Monochrome DjVu thumbnails accumulate ink coverage in scan order.
- Four private PDFs now open and have thumbnails. All 107 pages rendered in both directions with stable page hashes. Embedded text no longer took the fallback path on these pages. The previously rejected document used references beyond its declared 8 KiB history. The PDF reader permits the standard 32 KiB DEFLATE history while retaining output limits, distance validation and checksum checks. No book data is included in the public test set.
- On reduced views of all 107 pages the median per-page mean absolute RGB difference against an independent renderer was 1.281/255, the maximum was 4.682/255 and the minimum correlation was 0.9681. Small details and outlines can differ. Two adjacent region samples per page differed from full-page rendering in 42 channel bytes across 6,851,638 sampled pixels on four pages. This is a sampled comparison. It cannot establish exact equivalence at every zoom.
- Another 3,372 pages across seven PDFs and one FB2 book rendered in both directions. One older PDF had 109 changed page images. Repeat navigation was deterministic.

## 0.4.9 · Survey and failure handling

Diagnostic reports distinguish document indexing and rendering and give the indexed page count when available. They omit page contents, paths and private metadata. They test the initial image and native thumbnail. Document previews and recovery remain subject to size, work and recursion budgets.

| Survey | Files | Display 0.4.7 → 0.5.0 | Thumbnail 0.4.7 → 0.5.0 |
| --- | ---: | ---: | ---: |
| Existing documents | 668 | 401 → 406 | 402 → 407 |
| Additional public PDF | 120 | 104 → 111 | 103 → 110 |
| HDR | 588 | 559 → 559 | 559 → 559 |
| Layers | 514 | 511 → 511 | 511 → 511 |
| Legacy | 441 | 366 → 366 | 366 → 366 |
| Scientific | 352 | 254 → 254 | 254 → 254 |
| Textures | 877 | 804 → 804 | 804 → 804 |

The first survey gained four PDFs and one AI. Its other first-image and thumbnail comparisons recorded 60 and 79 raster changes respectively. No previous success was lost. The five non-document surveys retained their raster hashes. The 120 additional Mozilla PDF.js regression cases are distinct by SHA-256 from the original 100 PDFs. Across those 220 PDFs, 200 opened and 199 had thumbnails. A successful initial render is a preview and does not guarantee complete content or correct later pages. The added set still includes nine display failures and one further thumbnail failure (issue9418.pdf). Remaining cases include protected documents, unsupported stream filters, JPX, indexed color, mesh shading and JBIG2 combinations. Custom font mappings, missing fonts, arbitrary PostScript procedures, some blends and filters remain limited.

## 0.5.0 · Timing

Each pair shows 0.4.7 / 0.5.0. A dash marks a previously unsupported input. Six processes per input and build alternated on one logical CPU. The first column per operation is the median first call. The next two show the median and 95th percentile of 30 warm calls. Times are in milliseconds. Data was in memory and OS caches were retained. Bytes count thumbnail stream reads at 256 px. Peak RSS covers the whole Linux probe, including both operations.

| Public input | Thumb first | Thumb median | Thumb p95 | Display first | Display median | Display p95 | Bytes read | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| DDS dd30aa41 | 0.268 / 0.251 | 0.136 / 0.134 | 0.884 / 0.348 | 3.572 / 4.088 | 2.587 / 2.187 | 13.529 / 3.250 | 36,880 / 36,880 | 12.2 / 12.2 |
| CZI 53f7448a | 14.424 / 14.278 | 13.591 / 13.720 | 15.360 / 38.621 | 11.773 / 11.964 | 11.466 / 11.491 | 12.571 / 26.886 | 1,735,468 / 1,735,468 | 12.5 / 12.5 |
| PDF d471ac | — / 7.640 | — / 6.950 | — / 9.521 | — / 65.555 | — / 60.279 | — / 70.721 | — / 21,575 | — / 12.5 |
| PDF 5ba3f0 | — / 5.606 | — / 5.284 | — / 7.856 | — / 24.078 | — / 22.744 | — / 51.502 | — / 1,622 | — / 12.5 |
| PDF fd4106 | — / 12.542 | — / 11.590 | — / 15.513 | — / 32.880 | — / 32.440 | — / 58.797 | — / 37,546 | — / 12.5 |
| PDF 6c0b6eeb | 10.594 / 10.797 | 9.336 / 9.400 | 10.824 / 13.885 | 26.169 / 27.504 | 23.837 / 24.372 | 29.786 / 35.225 | 3,263 / 3,263 | 12.5 / 12.5 |
| XPS 1edfae87 | 3.159 / 3.413 | 2.796 / 2.778 | 5.489 / 3.744 | 5.055 / 4.232 | 3.684 / 3.586 | 6.649 / 5.020 | 32,755 / 32,755 | 12.5 / 12.5 |
| AI b88b05aa | 1.621 / 2.529 | 0.919 / 1.636 | 2.033 / 3.582 | 11.966 / 5.490 | 10.239 / 4.369 | 19.059 / 7.193 | 1,609,166 / 1,609,166 | 12.5 / 12.5 |
| EPS ba4017a6 | 0.755 / 0.813 | 0.525 / 0.542 | 1.060 / 0.679 | 1.698 / 1.476 | 1.365 / 1.266 | 2.308 / 3.585 | 12,449 / 12,449 | 12.5 / 12.5 |
| DJVU 959d0f62 | 36.056 / 36.694 | 34.701 / 29.227 | 39.819 / 40.559 | 95.031 / 100.410 | 87.751 / 91.935 | 113.753 / 121.726 | 14,287 / 14,287 | 169.3 / 169.4 |
| EXR f1d1c1b3 | 1.498 / 1.472 | 0.247 / 0.239 | 0.313 / 0.284 | 0.239 / 0.251 | 0.228 / 0.227 | 0.264 / 0.253 | 15,051 / 15,051 | 12.5 / 12.5 |

Some inputs take longer, particularly where more artwork is rendered. One private document became faster while another needed substantially more time to render the previously incorrect content. The measurements describe individual files. They cannot predict a uniform speedup.

### Windows thumbnail provider

Median GetThumbnail time in milliseconds from five fresh processes per cell against the qualified x64 DLL. Each direct COM request used a read-only stream. All 75 DIBs passed geometry and alpha checks and repeated pixels were stable. Process launch, bitmap readback and Explorer cache lookup are outside the timed call. The separate shell test covers registration and cache behavior.

| Public PDF | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: |
| perf_images_stencil_masks.pdf | 9.006 | 8.661 | 10.219 | 16.047 | 38.693 |
| issue19326.pdf | 5.655 | 5.785 | 15.345 | 41.542 | 38.590 |
| bitmap-halftone-grid.pdf | 2.888 | 3.347 | 6.716 | 13.627 | 26.237 |

## Regression evidence

- All 158 local CTest cases passed. All 2,736 distinct compatibility inputs matched recorded outcomes, with 2,710 images and 2,710 thumbnails, 20 partial results, two posters and two base-layer results. The professional replay had 1,038 displays and 1,039 thumbnails in 1,071 cases. The tables below report cases per suite. Sets can overlap and include known negatives and derived inputs.
- Native thumbnail testing at 96, 128, 256, 512 and 1024 px covered 520 documents with successful initial display and thumbnail, including the four private PDFs. All 2,600 requests succeeded.
- The vector and animation survey retained 1,545 successes and 144 rejections among 1,689 files. Seven SVG/SVGZ snapshots changed with group opacity. The original exact comparison flagged these differences. Status, frame count and timing were checked separately. A development regression affecting Lottie frame budgets was corrected before qualification.
- 300 animated WebPs opened with thumbnails and matched all 17,403 reference frames. The 13 YTLR cases include seven animations with 337 exact frames. All 6,125 GIF delays matched, with 6,106 matching visible frames. The prior GIF and APNG comparison results were unchanged. The APNG check included 97 sequences and 905 frames, with 18 recoveries and at most one channel level of difference. Nine public AVIF tracks played 124 frames.
- 2,048 orientation checks matched. TIFF had 3,412 exact dispatch cases and 237 malformed inputs rejected. JPEG included 144 coding groups and 400 header-gap checks. Additional tests included 63 JPEG XT bases, 20 exact JPEG 2000 comparisons, 900 generated scientific cases and 1,200 generated specialist cases.
- [Windows integration](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51000114799), [machine upgrade](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51000114671) and [full Linux and Windows qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51000114768) passed for 7ec3b157555c. The focused run initially timed out waiting for updater cleanup. An unchanged retry passed. The first Linux environment stalled during dependency setup and the job was restarted.
- [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51020021200) and [publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51020325627) used the qualified artifacts. All five downloads were checked by SHA-256 and the source ZIP matched all 441 clean files. The release tag and main were verified against the [same commit](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/3eef08cfffc0ae2b3bec4f8e6ab3ddd483d6f16f6c7fcb80db3d941f6058bc74).

### Compatibility replay

| Group | Cases | Display | Thumbnails |
| --- | ---: | ---: | ---: |
| cr2 | 104 | 104 | 104 |
| cr3 | 100 | 100 | 100 |
| nef | 104 | 104 | 104 |
| nrw | 174 | 174 | 174 |
| arw | 100 | 100 | 100 |
| raf | 100 | 100 | 100 |
| orf | 100 | 100 | 100 |
| pef | 100 | 100 | 100 |
| rw2 | 100 | 100 | 100 |
| srw | 100 | 100 | 100 |
| dng | 104 | 104 | 104 |
| jpg | 200 | 200 | 200 |
| png | 100 | 100 | 100 |
| apng | 100 | 99 | 99 |
| gif | 100 | 97 | 97 |
| webp | 100 | 100 | 100 |
| heic | 187 | 180 | 180 |
| avif | 100 | 99 | 99 |
| jxl | 100 | 91 | 91 |
| bmp | 100 | 95 | 95 |
| tiff | 100 | 100 | 100 |
| bigtiff | 120 | 120 | 120 |
| animated-gif | 135 | 135 | 135 |
| animated-webp | 108 | 108 | 108 |

### Professional replay

| Group | Cases | Display | Thumbnails |
| --- | ---: | ---: | ---: |
| psd | 164 | 162 | 163 |
| psb | 150 | 150 | 150 |
| exr | 252 | 230 | 230 |
| hdr | 115 | 115 | 115 |
| tga | 169 | 167 | 167 |
| dpx | 113 | 109 | 109 |
| cin | 108 | 105 | 105 |

The [roadmap](ROADMAP_AFTER_0.3.5.md) corpus goals remain open. In particular, 200 JPEGs, 100 PNGs, 135 animated GIFs, 300 separately checked animated WebPs and 100–174 cases per common camera extension do not meet the longer-term targets. Generated cases and repeated measurements are excluded from estimates of new real-world coverage.
