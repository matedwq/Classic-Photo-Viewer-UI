# Classic Photo Viewer UI 0.2.5 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.2.5) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/f971c7113b1e36ea9a7a2f212b39cf43397bc3ac8c8f2da292424ba560d7df4b)

[Full regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50658618640) · [Windows installation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50658618604) · [RAW and professional formats](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50658618680) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50667530520) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50667699003)

## Native document previews and comics

PgUp and PgDn move between pages. Left and right still select files. A book owns the original byte buffer and renders the selected page on demand. Document pages never enter the animation timer. The viewer and thumbnail DLL share the project's C++23 readers. The release requires no external document engine, browser, downloaded font or system codec.

### Public files

[The public manifest](../tests/p65_documents_corpus.jsonl) lists source URLs, SHA-256 digests, dimensions and results. Each row is one distinct file. The columns count first pages or previews and 256 px thumbnails. They do not measure complete document fidelity. This input set includes rejection tests, non-page resources, encrypted content and misleading extensions. None of these 668 inputs produced a first page or thumbnail in 0.2.4.

| Extension | Inputs | Display | Thumbnail |
| --- | ---: | ---: | ---: |
| AI | 73 | 67 | 68 |
| CBR | 6 | 3 | 3 |
| CBZ | 27 | 19 | 19 |
| DJVU | 32 | 30 | 30 |
| EPS | 100 | 68 | 68 |
| PDF | 100 | 77 | 77 |
| PS | 230 | 40 | 40 |
| XPS | 100 | 88 | 88 |
| ALL | 668 | 392 | 393 |

The rows follow file extensions. One .xps sample identified itself as OpenXPS. No separate .oxps collection was available. Fewer than 100 public inputs were available for AI, DjVu, CBZ, CBR or OXPS. A separate synthetic matrix used 100 small fixtures each for PDF, AI, EPS, PS, XPS, OXPS, CBZ, CBR and DjVu. All 900 produced the expected dimensions and pixel hashes for both paths. These solid-color and constant-background checks exercise encoding, container parsing and geometry. They are not additional real-world files.

- An independent offline renderer provided reference pixels for 30 DjVu first pages. Eighteen matched exactly, and each page had a mean absolute RGB difference below 1 on the 0–255 scale. The two remaining files were directory streams without local pages. Readers handle bundled pages, selected shared dictionaries, JB2, IW44, fax masks and supported foreground palettes. Unusual combinations, color profiles and external resources can still differ or fail.
- PDF and Illustrator previews use the available page tree, selected content streams, vector shapes, text approximations and raster objects. Fonts, masks, gradients, transparency, inline images, JBIG2, encryption and complex page structures can limit the result. The PostScript reader recognizes common drawing commands and simple aliases. It cannot reproduce general programs. Of 190 rejected PS inputs, 117 lacked a leading %! header. Some inputs are libraries and fragments.
- XPS and OXPS support selected FixedPage paths, glyph strings and image brushes. Exact font metrics and some transforms and resources are unavailable. Package references stay within the archive. No document actions or scripts execute.
- Comic support covers selected JPEG, PNG, GIF, BMP and WebP pages, stored or Deflate ZIP members and a subset of RAR 4/5. Encrypted and split archives, unsupported compression and absent page data can fail. An archive cover cannot establish that every page will decode. Page, byte, recursion and work limits apply.
- The streaming and snapshot tests agreed on all 668 outcomes, including thumbnail and first-page hashes where present. AddressSanitizer and UndefinedBehaviorSanitizer covered the new paths on the same set.

### Thumbnail timing

The comparison uses 58 public inputs and two generated eight-page archives. Each family contributes up to eight public files in SHA-256 order with output larger than 256 pixels on at least one axis and up to 16 megapixels. The reference uses the same build with direct document reduction and selective archive reads disabled. Both paths request a 256 px thumbnail. Values are median aggregate milliseconds over six alternating runs on one logical CPU in a shared Linux environment. The input stream was in memory. Shell startup, cold storage and Explorer caching are excluded.

| Family | Inputs | Full render, ms | Target size, ms | Speedup |
| --- | ---: | ---: | ---: | ---: |
| AI | 8 | 168.15 | 22.94 | 7.33× |
| CBR | 3 | 27.86 | 24.80 | 1.12× |
| CBZ | 9 | 358.33 | 91.03 | 3.94× |
| DJVU | 8 | 853.83 | 181.66 | 4.70× |
| EPS | 8 | 44.29 | 5.43 | 8.15× |
| PDF | 8 | 56.38 | 3.83 | 14.72× |
| PS | 8 | 65.40 | 3.54 | 18.45× |
| XPS | 8 | 73.26 | 20.59 | 3.56× |
| ALL | 60 | 1662.43 | 356.47 | 4.66× |

The first-page hashes agreed across both timing paths. A thumbnail rendered at its target size can differ from one downsampled after rendering. On the two stored eight-page archives, reading the directory and cover requested about 1.44 MB each instead of 11.52 MB and produced identical thumbnail pixels.

A separate comparison against 0.2.4 used 18 alternating rounds on 400 PNG, APNG, GIF and WebP samples. All recorded outcomes and available hashes agreed. The following values cover successful paths only.

| Operation | Files | 0.2.4, ms | 0.2.5, ms |
| --- | ---: | ---: | ---: |
| Thumbnail | 395 | 2176.43 | 2132.79 |
| Display | 290 | 2818.11 | 2806.20 |

### Regression

- Linux CTest passed 158 of 158 tests. The compatibility replay matched all 2,736 expected outcomes, including known unsupported or malformed inputs. It displayed 2,688 files and returned 2,686 thumbnails.
- The professional corpus displayed 1,038 of 1,071 files and returned 1,039 thumbnails. The additional comparisons preserved the expected outcomes on 454 RAW inputs, 514 layered documents, 588 HDR and film files, 877 texture inputs, 441 legacy-format files and 1,689 vector and animation files.
- Pixel comparisons covered 17,403 frames from 300 animated WebP files and 337 frames from seven YTLR animations. Nine public AVIF tracks played 124 frames. JPEG checks covered 400 header gap variants and 144 coding groups. TIFF checks matched 3,412 cases and rejected 237 malformed inputs.
- The Windows integration job passed the focused tests, UI checks and all-users migration, including the 0.2.4 upgrade in a Unicode path with thumbnails and the exact file type selection preserved.
