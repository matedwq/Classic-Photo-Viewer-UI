# Classic Photo Viewer UI 0.1.8 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.8) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/9951bc3ba143d8deba4273532ba945195c108dd9424b610883c61ad5c5dfc6c6)

[Full regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50532981153) · [Windows installation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50532981126) · [RAW and professional formats](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50532981145) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50541717283) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50541870288)

## TIFF and BigTIFF

Use **Page Up** and **Page Down** to turn pages inside one file. Left and Right continue to select adjacent files. The title includes the page position and, on supported maps, the EPSG identifier.

The viewer and Explorer provider use the project's own C++23 decoders. The TIFF reader accepts a byte span or a seekable read-only input. It reads classic and 64-bit directories, separates pages from reduced levels, validates orientation and alpha, and selects a compatible overview. A large image starts at an overview or an area reduction. Zoom requests source detail for the visible rectangle, with a small margin for panning. The file snapshot must still match before replacing a cached region.

The new paths include signed samples, wider unsigned and packed samples, binary16/32/64 floating point, byte-plane prediction, CIELab, unassociated CMYK alpha, legacy LZW, SGILog luminance, additional subsampled YCbCr and old baseline JPEG scans. Native block workers write disjoint output regions. Palette expansion, direct scanline conversion and SSE2 RGB16 rounding reduce per-pixel work.

### Coverage and limits

| Public corpus | Open 0.1.7 | Open 0.1.8 | Thumbnail 0.1.7 | Thumbnail 0.1.8 |
|---|---:|---:|---:|---:|
| TIFF | 47/100 | 100/100 | 45/100 | 100/100 |
| BigTIFF | 14/120 | 120/120 | 14/120 | 120/120 |

These counts describe [the pinned files](../tests/compatibility_corpus.jsonl). Opening means obtaining a first display raster, which may be a reduced view for a large source. It does not verify every page or prove exact colors on every new layout. All 61 previously decodable full rasters matched the old build byte for byte.

The corpus includes atypical and damaged files. One legacy Deflate stream ends at a sync flush without its final checksum. The display recovery path requires the complete expected raster length. Other compatibility cases include an exactly padded final strip and contiguous planar data with inconsistent counts where all plane boundaries can be verified. Sources remain unchanged.

Maps use a bounded survey of a compatible level for display contrast. The primary map's keys and no-data marker can apply to reduced directories. A regression test exercises signed map samples 0 and 1 that otherwise collapse to the same 8-bit tone. Ten map thumbnails that initially contained one tone now have 62 to 256 distinct gray values. This is an inspection aid, with no reprojection or calibrated scientific conversion. Display uses BGRA8 and unprofiled CMYK. Very large non-pyramidal images, damaged blocks, unusual legacy JPEG layouts and multiband data remain subject to [format and work limits](RELEASE_0.1.8_README.md).

### Native performance

Linux AMD EPYC 9V74, GCC 14.2 Release. Six alternating pairs per input using the [native compatibility probe](../tests/compatibility_probe.cpp). Values are means of per-file medians in milliseconds, with 95th percentiles in parentheses. The comparison includes files where both versions produced both results. It excludes process startup, disk I/O, Windows UI time and Explorer caching. The machine was shared with other tests. Some individual timings varied.

| Paired inputs | Open 0.1.7 | Open 0.1.8 | 256 px 0.1.7 | 256 px 0.1.8 |
|---|---:|---:|---:|---:|
| 45 TIFF | 1.920 (11.758) | 1.188 (5.329) | 2.301 (13.761) | 1.472 (6.609) |
| 14 small BigTIFF | 0.086 (0.179) | 0.059 (0.099) | 0.066 (0.157) | 0.039 (0.072) |

On eight newly supported large GeoTIFF inputs, the full raster probe averaged 212 ms and the thumbnail averaged 1.71 ms, with a maximum per-file median of 2.41 ms for thumbnails. A separate synthetic 8000 × 6000 grayscale TIFF with a 384 × 288 overview took 36.56 ms for the thumbnail before and 0.95 ms after. The full raster took 281.31 ms before and 74.97 ms after. The combined full-raster and thumbnail process peaked around 232 MiB in both versions on that fixture. Its full raster dominates memory use. This is separate from the viewer's bounded overview path.

### Regression

- All 157 local CTest tests passed. A stream regression checks that an oversized non-camera BMP is rejected after one signature read. TIFF direct and dispatched pixels agreed on 3,412 generated cases. All 237 malformed fixtures were rejected. The test suite includes independent reference readers, analytical pixels, all eight orientations, fax, strips, tiles, planar data, CMYK, alpha and compression tests.
- [Additional native tests](../tests/tiff_pages_tests.cpp) cover page navigation data, SubIFDs, viewport crops, exact fractional area reduction, map contrast, floating prediction and all 65,536 RGB16 channel values in both byte orders. A sparse BigTIFF fixture reads beyond 8 GiB and fails on access to the adjacent unselected tile. The new tests also passed with the TIFF and thumbnail paths instrumented by AddressSanitizer and UndefinedBehaviorSanitizer.
- The SHA-256 checked compatibility replay matched all 2,736 expected outcomes, including negative cases. It produced 2,687 first images and 2,686 thumbnails. The final map fix changed the expected thumbnail path for 22 BigTIFFs. For those files, checks confirmed the 200 × 283 reduced layer, 181 × 256 output, at least 125 tones and mean alpha within 0.21 of the master on a 0–255 scale. We updated those 22 expectations and replayed them. The professional image suite returned 963 displays and 975 thumbnails from 1,071 inputs.
- JPEG tests covered 400 header-gap cases and 144 groups of four coding variants. Native animated WebP and YTLR replay yielded 300 and 13 thumbnails. Independent pixel comparisons passed on 17,403 and 337 frames respectively. The sensor replay opened and generated thumbnails for 100 X3F and two SRF files.
- Windows upgrade testing included a live 0.1.7 installation with a Unicode path, thumbnails and selected associations. The [qualification record](../tests/native_release_stage.json) contains the exact source revision, audit and publication run identifiers, and download hashes.
