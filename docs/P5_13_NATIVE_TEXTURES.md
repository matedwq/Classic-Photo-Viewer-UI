# Classic Photo Viewer UI 0.2.3 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.2.3) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/dd233b78e68988ec2ed8df68ad5e7f0d487c4100739960f2081a59ef3dbbf492)

[Full regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50632485180) · [Windows installation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50632485263) · [RAW and professional formats](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50632485264) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50642816350) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50642958939)

## Textures in 0.2.3

The viewer and Explorer provider share the project's native C++23 texture readers. The new extensions are KTX, KTX2, ASTC, PVR, PKM, VTF, BLP, WAL, WAD and Basis. DDS gains signed and unsigned BC6H and additional surface layouts. The registry covers 125 extensions. Setup keeps the existing association selection during upgrades. Its ownership and recovery records allow up to 640 registry values and keys per list, enough for the entire selection.

### Public inputs

[Corpus and outcomes](../tests/p63_texture_corpus.jsonl) lists sources, byte counts, SHA-256 identities, viewer results and 256 px thumbnail checksums. Deduplication used file contents. The inputs include game assets, encoder tests, intentionally malformed fixtures and files without container headers. The table measures this collection only. We found fewer than 100 distinct inputs for Basis, PKM, WAD and WAL.

| Family | Inputs | Display | Thumbnail |
| --- | ---: | ---: | ---: |
| ASTC | 100 | 78 | 78 |
| Basis | 87 | 52 | 52 |
| BLP | 100 | 100 | 100 |
| DDS | 115 | 111 | 111 |
| KTX | 104 | 100 | 100 |
| KTX2 | 104 | 93 | 93 |
| PKM | 33 | 33 | 33 |
| PVR | 104 | 98 | 98 |
| VTF | 104 | 104 | 104 |
| WAD | 15 | 14 | 14 |
| WAL | 11 | 11 | 11 |
| **Total** | **877** | **794** | **794** |

Seekable and in-memory thumbnail paths produced identical results on all 877 inputs. A second pass with address and undefined-behaviour instrumentation on the texture readers, JPEG and thumbnail dispatch reproduced the results.

### Performance and fidelity

The probe alternated the order of 0.2.2 and 0.2.3 over six paired runs. Each measurement is the median total for the same 73 DDS inputs that already opened in 0.2.2. The stream runs in memory, excluding disk access, Explorer cache effects and window startup.

| Metric | 0.2.2 | 0.2.3 | Reduction |
| --- | ---: | ---: | ---: |
| Display decode | 49.677 ms | 23.525 ms | 52.6% |
| Thumbnail decode | 93.419 ms | 12.604 ms | 86.5% |
| Thumbnail bytes read | 13,685,312 | 3,750,172 | 72.6% |

On the same 73 inputs, median process peak RSS across six Linux runs was 8,934 KiB before and 8,386 KiB after. The full 877-input run peaked at 26,228 KiB. These totals include the probe and its in-memory file buffers.

All 73 base-level display checksums matched. For 22 thumbnails, selecting an authored mip changed the result. Extracting each selected level and decoding it with 0.2.2 reproduced the new thumbnail exactly. The viewer always uses the base level. The thumbnail path seeks to the smallest suitable stored level on supported DDS, KTX, KTX2, BLP, PVR and VTF layouts. Large independent rows can share up to four workers for display and two for thumbnails.

Offline comparisons used independent reference decoders only during testing. No external decoder ships with the program.

- All 114,688 generated BC6H blocks across 14 modes and both signedness variants matched the reference after conversion to SDR.
- For 74 standalone LDR ASTC files and 10 ASTC slices in Basis, maximum channel difference was one 8-bit code. PKM (33) and PVRTC1 (27) matched exactly.
- ETC2 and EAC checks used 4,096 blocks per profile. Punch-through alpha comparisons ignored hidden colour under fully transparent pixels.
- Reference RGB comparisons for 46 ETC1S and UASTC inputs differed by at most one code. The native Zstandard reader matched decompressed bytes on 31 public and 100 generated streams.

### Limits

The viewer shows the first surface and the first readable WAD texture. It does not navigate faces or play texture sequences. HDR textures use a clipped sRGB display transform. ASTC expects a 2D footprint and sufficient container information. The standalone survey includes 16 headerless streams, five 3D cases and one invalid fixture. The DDS survey includes three DX10 headers with an unspecified pixel format and one unsupported alpha-only surface. The four rejected KTX files use PVRTC2. Two KTX2 inputs explicitly test invalid slice or padding data. Some Basis variants including XUASTC, XUBC7 and intermediate HDR 6×6 remain unsupported. Other gaps include PVRTC2, external codebooks, custom game palettes, arbitrary swizzles and some packed vendor layouts. Zstandard requires a supported single frame without a dictionary.

### Regression

- Linux CTest passed 158 of 158 tests. The compatibility replay matched all 2,736 expected outcomes, including known unsupported or malformed inputs. It displayed 2,688 files and returned 2,686 thumbnails.
- The professional corpus displayed 1,038 of 1,071 files and returned 1,039 thumbnails. The additional comparisons preserved the expected outcomes on 454 RAW inputs, 514 layered documents, 588 HDR and film files and 1,689 vector animations.
- Pixel comparisons covered 17,403 frames from 300 animated WebP files and 337 frames from seven YTLR animations. Nine public AVIF tracks played 124 frames. JPEG checks covered 400 header gap variants and 144 coding groups. TIFF checks matched 3,412 cases and rejected 237 malformed inputs.
- The Windows integration job passed 16 tests, the Properties and Checksums dialog smoke test and all-users migration, including the 0.2.2 upgrade in a Unicode path with thumbnails and the exact file type selection preserved.
