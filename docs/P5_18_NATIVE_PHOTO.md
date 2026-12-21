# Classic Photo Viewer UI 0.3.2 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.3.2) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/df9e8972689d87c81117b88400ead7304603374d916cd8eb20fa397b103097f1)

[Full regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50760261675) · [Windows installation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50760261710) · [RAW and professional formats](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50760261711) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50773164104) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50773458094)

## Stage 2 results

This [stage](ROADMAP_AFTER_0.2.6.md) groups 0.3.0, 0.3.1 and 0.3.2 into one release. The viewer and shell extension use project-native C++23. Independent reference programs were used only for verification. Standard videos and new archive handlers remain out of scope.

The starting point is the [0.2.9 qualification record](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/3380669/tests/native_release_stage.json). The [new record](../tests/native_release_stage.json) includes separate first-image and thumbnail results. The [pinned corpus](../tests/compatibility_corpus.jsonl) includes malformed inputs, negative controls and resource-limit cases. See [updated expected results](../tests/compatibility_updates.json) and [AVIF replay](../tests/p51_public_replay.csv). Test sets overlap and must not be added together.

### 0.3.0 — everyday and phone photos

| Group | Inputs | Views, before → after | Thumbnails, before → after |
|---|---:|---:|---:|
| JPEG | 200 | 199 → 200 | 199 → 200 |
| PNG | 100 | 100 → 100 | 100 → 100 |
| BMP | 100 | 91 → 91 | 91 → 91 |
| WebP | 100 | 100 → 100 | 100 → 100 |
| HEIC/HEIF | 187 | 169 → 171 | 167 → 171 |
| AVIF | 100 | 99 → 99 | 99 → 99 |
| GIF | 100 | 97 → 97 | 97 → 97 |
| APNG | 100 | 98 → 99 | 98 → 99 |
| JPEG XL | 100 | 91 → 91 | 91 → 91 |
| Entire replay, including other families | 2,736 | 2,688 → 2,692 | 2,686 → 2,692 |

All 2,736 expected outcomes matched. Counts include previews, posters and partial images. An open result alone does not guarantee accurate pixels, a full-resolution sensor decode or motion.

- HEIC now understands album group metadata and tolerates empty optional ICC metadata during display. The strict parser still rejects empty profiles. AVIF presentation groups keep their distinct unsupported result. Composite overlays still use full composition.
- The shell prioritizes embedded previews. For selected large opaque direct and tiled HEIC images without one, it averages 4×4 blocks after chroma reconstruction and SDR conversion. This avoids a full-size BGRA surface and preserves global interpolation across tile boundaries. The decoder still needs the native planes. Two approximately 48 MP examples took about 1.8 and 2.6 seconds for a 256 px thumbnail in a Linux survey run. They previously exceeded the shell raster limit. This path excludes opacity, ICC profiles, clean apertures, dimensions not divisible by four, and some chroma layouts.
- The JPEG display path can recover from entropy damage at the expected restart marker and reports a partial result. The thumbnail reader can ignore an incomplete optional Exif directory. Strict checks for corrupt orientation, wrong restart markers and invalid mixed fill remain. The JPEG suites include 400 header-gap variants and 144 coding groups.
- Remaining failures include the AVIF raster limit, unsupported HEIF mini or multilayer features, unsupported item graphs, oversized inputs and broken metadata or image data. The BMP negatives include invalid palettes and RLE, a missing blue mask, an unusual 64-bit layout and an OS/2 bitmap array. No general video, archive or external content loading was added.

### 0.3.1 — motion

- Of 100 APNG inputs, 79 passed strict playback and 9 more yielded recoverable sequences. Eight had previously produced only a poster. One short initial rectangle previously yielded no image. The 11 remaining posters are counted separately. One zero-frame file has no image data. Recovery preserves physical chunk order and checks CRCs, rectangle bounds and the compressed pixels. Strict validation still rejects inconsistent counters.
- The independent APNG comparison reconstructed each rectangle, canvas, blend and disposal in the first play, checked rational delay rounding, loop counts and the first repeat or stop. Of 893 displayed frames, 889 matched exactly. Four differed by at most one code level. The comparison used a 10 ms minimum delay. Recovered timing or order cannot establish the author's intent on a damaged file.
- The animated GIF and WebP replay exercised 12,123 frames, including 6,125 GIF frames. Separately, 17,403 WebP frames from 300 files and 337 frames from seven YTLR animations matched the independent references. Three corrupt static GIF survey entries still fail.
- Nine AVIF tracks played 124 frames. Additional cases exercised predictive AV1, order hints, reference motion vectors and adaptive quantization. The 1,689-case vector and motion replay retained its baseline results, including known rejections, across 76,479 frames. This covers ANI, MNG, animated SVG, Lottie, dotLottie and TGS. Playback results include frame order, timing and canvas checks where supported. Some scene features, profiles and inter-frame dependencies remain outside the implemented subsets.

### 0.3.2 — high precision and color

- JPEG XL reuses calculated transfer values for sufficiently large integer planes. Associated alpha, floating-point samples and ICC processing stay on their separate paths. The nine failed JPEG XL entries were also rejected by an independent JPEG XL 0.11.2 reference run. This does not establish support for every possible valid codestream.
- JPEG XR and JP2 can use the in-house RGB matrix and transfer-curve reader. Unsupported ICC types retain the nominal RGB fallback. JPEG 2000 adds equal unsigned component precision from 8 to 16 bits and selected trailing opacity layouts. Twenty independent lossless JP2 fixtures, including 16-bit grayscale and gray/RGB with alpha, matched all output bytes.
- Two eciRGB JPF files changed in the 441-entry legacy suite. Relative to a separate color-managed conversion of the old source samples, mean per-channel error fell from 3.70–5.17 to below 0.04 code levels. The other 439 results were unchanged. One 13-bit JPEG 2000 stream inside DICOM now renders and thumbnails. All 512×512 displayed grayscale samples matched an independent unsigned codestream conversion. Its signedness metadata conflicts with the stream. This is a visual preview and unsuitable for clinical interpretation.
- Tests covered 1,300 synthetic JPEG XR cases, scalar/SSE2 parity, 588 HDR and film results, HEVC SDR/PQ/HLG box filtering and independent JPEG XL reference cases. Output remains SDR BGRA8. Matrix conversion does not cover arbitrary ICC transforms or provide a hardware HDR output path.

### PDF and FictionBook

The PDF interpreter now reads selected embedded Type 1C fonts and Type 2 outlines, more TrueType mappings, sampled separation tints, indexed palettes, ICCBased channel counts and Flate-wrapped JPEG data. It resolves indirect lengths to disambiguate a final compressed CR byte from the stream delimiter. Reusable glyph paths stay in the page display list for zoom.

Two private PDFs rendered 400 and 318 pages. Independent 2× RGB comparisons gave median per-page mean absolute errors of 2.72 and 3.29 on a 0–255 scale, respectively. The largest per-page means were 7.03 and 4.62. These are page averages, not a guarantee about individual glyphs. All three private cover thumbnails rendered. No book data or text was committed.

UTF-8 FictionBook adds the 172nd extension. Local references can resolve to embedded images. The renderer uses its own basic lettering and reflows text with separate illustration pages. A private example yielded 860 nonempty pages and 357 illustrations at this layout. The shell can skip body layout when the book declares an embedded cover. Typography, punctuation, inline styles, other encodings and complex PDF graphics remain limited.

The 668-file document replay went from 397 to 398 opens and 398 to 399 thumbnails with no lost result. The PDF subset went from 82 to 83 opens in 100 inputs. Checked stream versus snapshot, sanitizer runs, 900 synthetic exact cases and tiled versus whole-page font rendering.

### Performance

Six alternating runs on Linux, with a common CPU affinity within each comparison. Values below are medians in milliseconds. The image rows measure the total for each stated selection. The document row measures the median per file across eight samples per family. The numbers include scheduling variability and exclude Windows GUI, disk startup and Explorer cache latency.

| Set | Open before → after | Thumbnail before → after |
|---|---:|---:|
| 91 JPEG XL | 60,365 → 57,683 | 54,516 → 53,991 |
| Two JPEG XL PQ/HLG samples | 189.4 → 164.8 | 197.7 → 168.6 |
| 80 small JPEG XR samples | 73.5 → 46.5 | 79.9 → 62.5 |
| PNG, GIF, APNG and WebP, 290 unchanged views and 395 unchanged thumbnails | 2,848 → 2,824 | 2,136 → 2,169 |
| 48 documents | 5.20 → 4.46 | 1.25 → 1.08 |

The mixed thumbnail run was 1.5% slower. The document 95th percentile rose from 123 to 190 ms for opening and from 28.9 to 33.8 ms at 256 px. AI thumbnails cost more when additional graphics are present. These remain performance targets. The benchmark confirms identical pixels for the compared image selections and does not establish universal speedups.

### Regression and distribution

Linux CTest passed 158 tests. Other checks include 454 camera inputs, 514 layered files, 877 textures, 456 scientific cases, 1,071 professional inputs and 3,412 TIFF dispatch comparisons with 237 malformed cases rejected. The 104 supplemental scientific checks include the new DICOM outcome. Public tests use pinned inputs or verified digests. Reference tools are test-only.

Windows qualification covers GUI interaction, Properties and Checksums, native Explorer COM thumbnails, read-only inputs, installer selections, all-users upgrades including 0.2.9, and the compact uninstaller. Distribution checks include a separate clean-source audit, matching release and main commit, five downloaded assets and byte verification of the 434 source files.
