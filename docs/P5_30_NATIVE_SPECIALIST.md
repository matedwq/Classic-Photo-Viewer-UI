# Stage 14 · Specialist formats · 0.6.8 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.6.8) · [Qualified development source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/d9ef47e8d2ea685a411eec0c96e91a8f40abfa20be7abc34555b714903686f11) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/6b1d33301ab100c6b900b7fc7c99f0b81450fcff21e9d1a91232d129b22c9828)

[Full qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51257009004) · [Windows viewer](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51257009109) · [Windows upgrades](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51257009046) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51269537618) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51269809220)

## Viewer and Explorer

**0.6.6** adds DEC SIXEL color bands, Softimage PIC channel packets, Wavefront RLA color and matte planes and compatible RPF records. The Targa parser checks the headers of VDA, ICB and VST files. The registry contains 208 extensions. The upgrade preserves a user's earlier file selection. Photo CD overview images can be paged individually. FlashPix can read additional JPEG tiles and copies a decoded tile by row. PICT handles additional QuickDraw patterns, arcs and reserved records. WPG 1 supports simple line, rectangle, ellipse and polygon geometry.

**0.6.7** exposes volume slices for DDS, KTX, KTX2, PVR and VTF, accounting for depth changes across mip levels. New 3D ASTC block modes use simplex interpolation. Direct KTX2 levels can read just the requested surface. The standalone Basis stream path can fetch a selected direct block payload when its descriptor fits the prefix. PVRTC2 reuses neighboring words. Volume slices are pages. No video playback was added.

**0.6.8** adds DICOM extended offsets, encapsulated uncompressed data and JPEG frames split across fragments, 1D FITS, CZI float color, complex and 32-bit grayscale, scalar CIFTI-2 matrices, 64-bit integer, planar color and complex NRRD, IMOD byte flags and transposed MRC in-plane axes. A signed or unsigned 8/16-bit intensity scan can determine extrema before rescaling. OME-TIFF accepts reduced SubIFDs with zero flags. GeoTIFF recognizes transformation and scale/tie-point metadata and can carry missing-data information into reduced directories. Aperio selection avoids more macro images.

## Comparison with 0.6.5

Both cores read identical bytes. A successful preview is counted as a display, including one BPG preview. The counts describe the test sets, which include invalid inputs, unsupported profiles, non-image data and repeated samples. Each displayed input produced a 256 px thumbnail.

| Survey | Inputs | 0.6.5 | 0.6.8 |
|---|---:|---:|---:|
| Legacy | 441 | 366 | 371 |
| Textures | 877 | 804 | 809 |
| Scientific | 352 | 254 | 256 |
| Additional specialist | 292 | 282 | 282 |
| Total | 1,962 | 1,706 | 1,718 |

The 12 additions comprise five 3D ASTC files, four QuickDraw pictures, a FlashPix image, a one-axis FITS and a CIFTI-2 matrix. No previous success was lost. Among previously readable inputs, the display and thumbnail checksums changed for two QuickDraw pictures with additional drawing operations and two CIFTI matrices previously presented as individual 1×1 planes.

[New pinned samples](../tests/p530_specialist.jsonl) include 57 distinct additional streams. 51 opened and produced thumbnails. These comprise 29/34 PIC, 16/16 RLA, 5/6 SIXEL and 1/1 WPG. Four negative PIC fixtures and a file with conflicting packet data were rejected. One SIXEL download contains console log text and a fragment with no opening sequence. Seven KDE PIC variants matched the three corresponding PNG references for full display and the 256 px thumbnail. Public reference inputs remain at their source URLs. The viewer never downloads a codec.

- The 725 readable inputs in the texture page test yielded 4,368/4,368 surfaces. The five 3D ASTC volumes contributed 70 slices. A separate test process with astcenc 5.2.0 matched all 160,160 channel bytes in sRGB mode. The maximum difference in linear LDR mode was one 8-bit step. This reference tool has no role in the product build or at runtime.
- 1,797 successful rows including repeats were checked at 96, 128, 256, 512 and 1,024 px. All 8,985 thumbnail checksums matched across the two stage 14 builds.
- Local Release CTest passed 158/158. The public compatibility replay matched 2,736/2,736 expected outcomes with 2,711 readable files and 2,711 thumbnails. The professional replay produced 1,038 displays and 1,039 thumbnails from 1,071 files. All 1,689 earlier vector outcomes were preserved.
- 900 scientific fixtures and 1,200 additional analytic fixtures matched their expected pixels. TIFF dispatch matched 3,412 cases and rejected 237 malformed inputs. The 1,002-file internet survey matched all expected outcomes with 977 readable inputs across five sizes.
- 17,403 frames of 300 animated WebP files and 337 animated certification frames matched. All 6,125 GIF delays matched, with 6,106 visible frame matches, unchanged from 0.6.5. See the [machine-readable record](../tests/native_release_stage.json) for more checks and the five release hashes.

## Timing

Linux Release core on one logical CPU, input resident in memory. Each fresh process made one first request and five warm repeats. Versions alternated over 18 process pairs. The table reports warm medians in milliseconds. Each 256 px stream request ran before full decoding. The output checksums matched in each pair. Small changes in either direction were observed. These single-file measurements do not predict a folder refresh time.

| Sample SHA-256 prefix | Type | Thumbnail 0.6.5 | Thumbnail 0.6.8 | Display 0.6.5 | Display 0.6.8 |
|---|---|---:|---:|---:|---:|
| c4bcc0bc | FITS | 4.8760 | 2.3705 | 4.8335 | 2.3065 |
| f442e8a6 | FITS | 7.2895 | 7.0465 | 4.1625 | 4.0765 |
| 8401811f | PCD | 1.1465 | 1.1565 | 1.9725 | 1.9625 |
| 209db3c9 | NII | 0.3785 | 0.2560 | 0.3615 | 0.2410 |
| a6b5c64f | KTX2 | 0.3295 | 0.2560 | 0.2400 | 0.2370 |
| 891bccdb | PVR | 3.3760 | 3.3010 | 44.6165 | 43.0310 |
| 53f7448a | CZI | 14.2145 | 14.4925 | 11.8980 | 12.0340 |
| 5ef05a69 | PICT | 1.8525 | 1.8570 | 1.7570 | 1.7740 |
| 8486e229 | ASTC | 0.1190 | 0.1230 | 0.1130 | 0.1180 |
| c75f1bfe | FPX | 2.1555 | 2.1160 | 17.4605 | 17.0145 |

The KTX2 sample a6b5c64f required 266,256 bytes for a thumbnail, down from 1,576,976. The signed FITS sample c4bcc0bc was measured again after the integer extrema change. The record also includes a separate six-process series with first-request time, warm median, p95, stream bytes and process peak RSS.

The Windows audit used the actual release DLL through COM. Each cell shows the median of five requests in milliseconds with identical output hashes across those requests.

| Sample | 96 | 128 | 256 | 512 | 1024 |
|---|---:|---:|---:|---:|---:|
| snake.six | 8.212 | 8.396 | 9.213 | 11.617 | 9.452 |
| ginsu_rgb_nc10.rla | 5.205 | 5.379 | 6.558 | 5.987 | 6.221 |
| astone64.pic | 0.379 | 0.370 | 0.376 | 0.371 | 0.387 |

## Known limits

- [Rawzor](https://www.rawzor.com/rawzor/) describes its compressor. No verifiable bitstream specification and representative RWZ photo were located. RWZ is unregistered. RPF color records have synthetic coverage only. No independent RPF photo or original VDA, ICB and VST collection was available. Auxiliary render passes, exact pattern fills, complex WPG drawings, high-resolution Photo CD residuals and some FlashPix and PICT layouts remain limited.
- Headerless ASTC blocks, some DDS and legacy PVR identifiers, newer Basis XUASTC and HDR supercompression schemes, sparse layers and vendor encodings remain limited. Certain PVRTC2 palette modes are approximate.
- Medical previews are for visual inspection only. The application does not establish anatomical orientation or diagnostic validity. CIFTI matrices represent numeric values, CZI tiles can be separate pages and some compressed data, slide layouts, tables and transfer syntaxes are unsupported. Deliberately damaged inputs such as the OpenSlide unreadable.svs fixture can still be rejected.
