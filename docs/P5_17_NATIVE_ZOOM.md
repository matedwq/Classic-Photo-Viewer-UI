# Classic Photo Viewer UI 0.2.9 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.2.9) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/c9665f888373091e7bfabc89491edfdc849d448b07165d94c6db511993650dfb)

[Full regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50734198848) · [Windows installation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50734198913) · [RAW and professional formats](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50734198844) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50745792623) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50746009309)

## Zoom for documents, scans and vector images

The first [combined stage](ROADMAP_AFTER_0.2.6.md) comprises 0.2.7, 0.2.8 and 0.2.9. Only 0.2.9 ships. No new video, archive or network handlers were added. The application, installer and Explorer extension continue to use project C++23 code. Independent renderers are used for testing only.

- **0.2.7** keeps the current page in the back buffer while a worker refines the visible area. Zoom follows the existing pointer anchor. The viewer retains the supported drawing commands, glyph outlines and resources for a page, avoiding another PDF parse on every wheel event. The worker interprets the retained SVG representation for each tile. It draws the tile nearest the pointer first and skips obsolete requests. A page change clears the cache. Source generation, page, rotation, DPI, scale and background all participate in reuse.
- **0.2.8** preserves native DjVu samples, including the decoded foreground and background. Larger pages have a separate reduced overview. TIFF and BigTIFF use a selected level and region reads with snapshot checks. PDF gains selected 1-bit images, stencils, Group 4 fax and grayscale soft masks. A zoomed raster cannot recover missing detail. The decoded scan and page resources can take additional memory beyond the cache.
- **0.2.9** extends the renderer to static SVG/SVGZ, XPS/OXPS and supported AI, EPS and PS previews. It handles selected TrueType outlines including compound glyphs, simple and Identity-H PDF strings, FixedPage font resources, opacity, transforms, clipping and static PDF annotation appearances. The viewer does not execute actions, hints or arbitrary PostScript. Animated SVG retains its existing timeline. Explorer requests a bounded poster without the interactive worker.

### Coverage and limits

First-page survey against the same 0.2.6 inputs. Extensions identify the survey groups. One XPS sample uses OpenXPS internally. Display and thumbnail success are measured independently. An opening preview does not establish full content fidelity.

| Extension | Files | Display before | Display now | Thumbnails before | Thumbnails now |
|---|---:|---:|---:|---:|---:|
| .ai | 73 | 67 | 67 | 68 | 68 |
| .cbr | 6 | 3 | 3 | 3 | 3 |
| .cbz | 27 | 19 | 19 | 19 | 19 |
| .djvu | 32 | 30 | 30 | 30 | 30 |
| .eps | 100 | 68 | 68 | 68 | 68 |
| .pdf | 100 | 77 | 82 | 77 | 82 |
| .ps | 230 | 40 | 40 | 40 | 40 |
| .xps | 100 | 88 | 88 | 88 | 88 |
| Total | 668 | 392 | 397 | 393 | 398 |

No prior open or thumbnail was lost. Five newly displayed PDF files produced non-white content. A previously blank PDF gained marks. The public survey includes malformed inputs, unsupported profiles and PostScript programs beyond the preview subset. Two DjVu directory streams have no local pages. The remaining failures stay recorded. The viewer can fall back to a simpler preview when rendering exceeds its limits. Complex scripts, character encodings, transparency groups, mask coordinates, filters and resource dictionaries may still differ from authoring applications. A filter extending beyond the overlap may show a boundary. No general PDF, XPS or PostScript compatibility is implied.

The 668 first pages were replayed with stream and snapshot inputs and with address and undefined behavior sanitizers. All 900 generated documents in nine families matched expected geometry and solid pixels. Tests compare tiled and whole-page rendering across four rotations, fractional edges, gradients, a circular shape, clipping, a thin line and transparency, including an oversized virtual page. A delayed worker verifies cancellation, source isolation and cache reuse. Additional tests cover page changes, a bilevel image, overlapping clipped shapes, annotations and hidden appearances.

A controlled embedded DejaVu Sans text sample rendered at 576 dpi differed from the Poppler reference by an average of 0.414 channel levels out of 255 in the text region. Plain and obfuscated FixedPage fonts gave identical pixels. A central crop at native resolution on each of 30 DjVu first pages matched an independent offline renderer exactly on 19. The largest page-crop mean absolute RGB error was 2.731 levels or less. The reference tool reported missing external resources on some pages. No private image or document text is included.

### Performance

Windows x64 CI, 96 DPI, offscreen GDI presentation of the same synthetic PDF, 20 alternating zooms per mode. The baseline uses the overview-only HALFTONE path in the same build. Timings include drawing into a DIB and a GDI blit. They exclude monitor refresh, physical input latency and file opening.

| Surface | Mode | Median ms | p95 ms | Sharp center after final zoom, ms |
|---|---|---:|---:|---:|
| 1920×1080 | Overview only | 5.4533 | 5.6716 | — |
| 1920×1080 | Background detail | 2.2434 | 3.4971 | 10.1409 |
| 3840×2160 | Overview only | 22.0334 | 23.3172 | — |
| 3840×2160 | Background detail | 16.7977 | 17.5037 | 27.773 |

The 4K p95 exceeds the provisional 16.7 ms target. This is a small synthetic scene. Physical multi-monitor changes, display refresh and every real-world combination of masks and fonts are outside the measurement.

A Linux replay of 23 PDF, XPS and AI pages at 8× compared 256, 512 and 1024 px tiles at a 1920×1080 viewport. Median time to the first tile was 0.60, 1.01 and 2.03 ms. Median total time was 25.03, 13.10 and 10.26 ms. Vector requests use 512 px for early feedback. Scan requests use 1024 px to reduce repeated reads. The cache allows 96 MiB of completed tiles, excluding the overview, source data, UI buffers and active work. The overview remains visible on failures or when detail exceeds budget.

Linux AMD64, 48 previously readable files, eight evenly spaced by digest per family, six alternating rounds against 0.2.6, in-memory first page with a fresh player. The table shows the median across per-file medians in milliseconds. Input reading is excluded. Shared-runner contention and test order affect timings.

| Family | Open before | Open now | 128 before | 128 now | 256 before | 256 now | 512 before | 512 now |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| .pdf | 8.394 | 3.444 | 0.647 | 0.672 | 0.806 | 0.823 | 1.404 | 1.623 |
| .xps | 4.217 | 2.931 | 0.443 | 1.884 | 0.57 | 2.075 | 1.146 | 2.849 |
| .ai | 14.649 | 31.567 | 1.527 | 2.616 | 1.784 | 4.589 | 2.674 | 12.011 |
| .ps | 6.091 | 0.747 | 0.187 | 0.21 | 0.3 | 0.377 | 0.825 | 1.155 |
| .eps | 5.947 | 2.989 | 0.431 | 0.399 | 0.558 | 0.729 | 1.392 | 1.7 |
| .djvu | 24.004 | 30.961 | 11.293 | 13.615 | 11.728 | 11.853 | 19.728 | 17.632 |
| all | 7.409 | 4.037 | 0.5 | 1.119 | 0.719 | 1.326 | 1.542 | 2.302 |

Additional glyph and clipping work costs time, especially in AI and XPS. Median first-page time improved across this selection, while median thumbnail time increased. Median process peak RSS changed from 184.0 to 192.5 MiB. These values cover decoding and thumbnail work, excluding the Windows interactive cache.

A separate 400-file PNG, APNG, GIF and WebP sample preserved the outcomes of 0.2.6. Across six alternating rounds, median aggregate times for the successful operations varied by +0.9% for opening and +2.3% for thumbnails.

### Regression

- Linux CTest passed all 158 tests. The compatibility replay matched all 2,736 expected outcomes including known failures. It displayed 2,688 files and returned 2,686 thumbnails. The professional corpus displayed 1,038 of 1,071 files and returned 1,039 thumbnails.
- Additional replays preserved expected outcomes for 454 camera files, 514 layered documents, 588 HDR and film files, 877 textures, 441 legacy images, 456 scientific samples and 1,689 vector and animation inputs. Counts across suites can overlap.
- Pixel comparisons covered 17,403 frames from 300 animated WebP files and 337 frames from seven YTLR animations. Nine AVIF tracks played 124 frames. JPEG checks covered 400 header-gap variants and 144 coding groups. TIFF matched 3,412 comparisons and rejected 237 malformed inputs.
- Windows checks included GUI interaction, Properties and Checksums, native Explorer COM thumbnails, read-only operation, installation and all-users migration from 0.2.6 with Unicode paths, thumbnails and file selection preserved. The independent audit covered the viewer, installer, thumbnail provider and 432 clean source files. All five published assets were downloaded and checked against the release manifest.
