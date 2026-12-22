# Classic Photo Viewer UI 0.6.2 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.6.2) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/27c50ab2d127cf74a0c9672b8757b62f53e0f99e25cb00ebe9ee9599fccb4fac)

[Regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51114880817) · [RAW](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51114880910) · [Upgrade](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51114880877) · [Audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51134747810) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51135308640)

## Stage 12

The Windows x64 viewer, compact installer, uninstaller and Explorer thumbnail provider use project C++23. External tools were used for offline comparisons only. The installer recognizes 200 extensions and preserves previous file association and thumbnail selections. File counts below describe separate suites. Some inputs overlap.

### 0.6.0 · HDR and color

- Keep 16-bit grayscale, RGB and RGBA PNG samples until conversion. Decode optional RGB ICC profiles and full-range cICP in the project decoder. Linear scRGB goes to the existing FP16 Windows presentation path. SDR highlight mapping uses a 203 nit reference white for PQ and HLG. The linear surface uses 80 nits per unit. HLG uses a nominal 1,000 nit display.
- Nine RGB profiles covering Adobe-compatible, Display P3, ProPhoto and Rec.2020 v2/v4 transfer curves ran through the 16-bit PNG path. On 65,536 test colors per profile the maximum SDR channel difference from the independent color transform was 1 in 255. All alpha values matched. A 65,536-level neutral ramp for each of linear, sRGB, PQ and HLG had maximum absolute scRGB errors of 2.99e-8, 2.99e-8, 3.82e-6 and 4.77e-7. Hardware HDR luminance, gamut and screen appearance were not measured on a physical HDR display.
- Read supported Adobe XMP fields and ISO 21496-1 gain parameters. Apple and Samsung HEIC load the enhancement on demand. Ten local HEIC requests on nine distinct inputs produced a linear frame and a thumbnail. Two requests used the same 200 MP sample, displayed at 6120 × 8160 after orientation. A 2 × 2 box filter on aligned tiles avoids a full 200 MP allocation. Explorer selected its separate 512 px thumbnail. Three JPEG gain map inputs also produced the linear frame and a thumbnail.
- A legacy Apple map without explicit headroom uses a three-stop estimate. The gain stage still starts from a rendered SDR base. Some codecs still quantize before final presentation. Profile and layout limits remain, including arbitrary HDR10 metadata, unrecognized auxiliary layouts, unsupported ICC transforms, cropped or alpha-bearing oversized grids and device calibration.

### 0.6.1 · Professional artwork

- Added five contrast and burn modes to the common compositor, more Krita aliases and Paint Shop Pro blend codes. Existing verified group and mask paths are retained. CLIP can locate a preview following additional catalog columns. Affinity Photo selects the largest recognized thumbnail header. Their proprietary layer programs remain outside the renderer.
- [Corel samples](../tests/p528_corel.jsonl) list 18 unique public files with source revisions, lengths and hashes. Seven 24-bit CPT9 composites and 11 CDR previews opened and produced 256 px requests. Two CPT renders, 80 × 80 and 1914 × 903, matched the BGR samples in the corresponding public BMP exports exactly. The abort button differs from a related BMP in approximately 8.5% of channel values, including lettering. It is not counted as an exact match. The CPT reader skips tiles that contribute no thumbnail samples. It does not interpret arbitrary object lists. CDR requires a supported RIFF or ZIP page preview.
- In the [layered graphics replay](../tests/p61_layers_corpus.jsonl), 490 of 514 inputs rendered and 21 supplied previews. All 511 yielded thumbnails. Two incomplete Photoshop files and one zero-frame Aseprite file were rejected. Previews included 12 CLIP, two Affinity, five Paint Shop Pro, one Krita and one OpenRaster. A saved composite can hide unsupported effects. Layer compositing remains 8-bit.

### 0.6.2 · Film and exchange formats

- EXR adds linear Display P3 and Rec.2020 chromaticities alongside ACES AP0 and AP1. All 128 independent B44, B44A, DWAA and DWAB comparisons passed at a maximum difference of one display code. Multipart, named layers, deep depth ordering and ACES adaptation also passed.
- Tested 12-bit Cineon with both byte orders, three packing schemes and three channel arrangements. All 18 linear comparisons passed. Supported grayscale and planar RGB DPX can enter exposure mode. The separate 1,071-input professional replay produced 1,038 displayed images and 1,039 thumbnails. See the [record](../tests/native_release_stage.json) for per-format results and the split between real and generated files.
- All 63 ISO JPEG XT SDR bases and thumbnails opened. The base alpha samples of all eight Part 9 inputs matched separate decodes of the embedded alpha JPEG. Associated color and matte reversal in SDR are approximate. Residual and refinement streams are not reconstructed.
- Six of seven public JPEG XS files opened with thumbnails. The rejected stream uses a different header and subsampled layout. Additional sample-depth tests used nine generated variants from 8 to 16 bits. XS coverage is limited to supported single-column, full-sampling wavelet profiles.
- Added reference-grid RPCL ordering for single-tile subsampled JPEG 2000 and HT streams. The independent HT suite matched 384 lossless decodes exactly. Across 96 lossy decodes, 1,350 of 4,053,468 channel values differed by more than one code. These tests do not establish support for every HT coding mode.
- JPEG AI remains conditional. No verified combination of a complete implementable specification, distributable model rights and an independent test corpus was established for this release. No model or third-party runtime is shipped.

## Performance

Linux x64, alternating 0.5.9 and 0.6.2 builds after other local suites finished. Each batch reads the input into memory and times the 256 px thumbnail request first, then opening the image or playback. The table pools 20 measurements per file after one initial pass. Tiny fixtures and saved previews can give very short times. Timings exclude filesystem startup. The record also lists separate first-process medians, maximum process RSS in KiB and thumbnail input bytes. The first_process arrays list thumbnail and open medians in microseconds followed by peak RSS in KiB. File data may already be cached by the OS. RSS covers the whole probe. On common measured files the thumbnail and display fingerprints matched the previous build.

| Format | Files | 0.5.9 open ms | 0.6.2 open ms | 0.5.9 thumb ms | 0.6.2 thumb ms | 0.6.2 thumb p95 ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| .afphoto | 2 | 2.958 | 2.867 | 6.164 | 4.958 | 8.870 |
| .cdr | 11 | — | 0.024 | — | 0.132 | 0.447 |
| .cin | 11 | 0.567 | 0.554 | 1.049 | 1.003 | 2.689 |
| .clip | 12 | 6.477 | 6.176 | 8.820 | 8.171 | 14.772 |
| .cpt | 7 | — | 0.049 | — | 0.120 | 8.250 |
| .dpx | 11 | 0.550 | 0.536 | 1.026 | 1.000 | 2.627 |
| .exr | 10 | 0.147 | 0.155 | 0.203 | 0.197 | 12.662 |
| .jxs | 6 | 8.946 | 8.650 | 10.654 | 10.509 | 16.277 |
| .kra | 12 | 20.401 | 22.595 | 0.769 | 0.810 | 327.217 |
| .ora | 12 | 0.008 | 0.008 | 0.050 | 0.056 | 29.402 |
| .psb | 12 | 0.033 | 0.033 | 0.269 | 0.262 | 1.054 |
| .psd | 12 | 0.005 | 0.005 | 0.020 | 0.020 | 0.512 |
| .pspimage | 10 | 11.676 | 11.457 | 2.785 | 2.674 | 5.171 |
| .xcf | 12 | 0.435 | 0.436 | 0.462 | 0.448 | 5.391 |

These are small samples. The KRA median rose from 20.401 to 22.595 ms for opening and from 0.769 to 0.810 ms for thumbnails. The CLIP thumbnail median dropped from 8.820 to 8.171 ms. The roadmap targets of 300 per common professional format and 100 per rare format remain open.

### Windows Explorer

The qualified DLL produced 75 native COM results across three public CPT files. Repeated DIBs matched at each size. Median milliseconds for five requests at each size, with the largest measured process working set in MiB.

| Sample | 96 | 128 | 256 | 512 | 1024 | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| clean_bg.cpt | 6.133 | 6.338 | 7.092 | 10.391 | 22.816 | 14.6 |
| med_button.cpt | 0.320 | 0.309 | 0.311 | 0.318 | 0.319 | 6.4 |
| start_button.cpt | 0.430 | 0.416 | 0.429 | 0.429 | 0.429 | 5.9 |

## Regression and release

- All 158 local CTest cases passed. The 2,736 distinct compatibility inputs matched the recorded outcomes. There were 2,711 displayed images and 2,711 thumbnails, one more of each than 0.5.9. This includes 20 partial results, two posters and three base or overview results. The 25 expected rejections were one APNG, three GIF, six HEIC, one AVIF, nine JPEG XL and five BMP inputs.
- All 1,689 vector replay outcomes matched 0.5.9. The five-size Internet replay matched 1,002 expected outcomes with 977 readable inputs. The 220 TIFF and BigTIFF inputs opened with thumbnails. All 3,412 reference TIFF cases matched, with 237 malformed cases rejected.
- The animated WebP replay matched all 17,403 frames of 300 inputs and all 337 frames of seven YTLR animations. The GIF comparison matched 6,106 visible frames and all 6,125 delays in 135 files. Nineteen differences remain unchanged from 0.5.9. The 97 APNG sequences produced 905 frames with a maximum channel difference of one. The AVIF suites include 300 generated animations and nine public tracks.
- Linux and Windows qualification, focused camera checks, upgrade and uninstall completed successfully. The clean source inventory contains 445 files. The release audit checked source and binary identities before publication. All five downloaded assets matched the published inventory, and the release tag and main matched the audited commit at publication.
