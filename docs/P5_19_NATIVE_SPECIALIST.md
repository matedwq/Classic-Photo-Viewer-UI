# Classic Photo Viewer UI 0.3.5 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.3.5) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/7e7b0f18290446377c67e5b60f04a1f4918a404ea2271d84c8cb85af707ab287)

[Full regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50781878632) · [Windows installation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50781878637) · [RAW and professional formats](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50781878640) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50796406171) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50796691832)

## Stage 3 results

The viewer, Explorer provider and installer use the project's native C++23 implementation. Independent readers, encoders and scripts were used only for offline comparison. No new extension, codec dependency or video association was added.

These are separate surveys. They overlap, and include corrupt, incomplete, non-image and unsupported inputs. A successful opening can include a marked preview. A matched negative test is not an opening. See [the machine-readable qualification record](../tests/native_release_stage.json) for dimensions, sensor and raster checks and timing distributions.

| Survey | Files | Opened in 0.3.2 | Opened in 0.3.5 | Thumbnails in 0.3.2 | Thumbnails in 0.3.5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Compatibility | 2,736 | 2,692 | 2,697 | 2,692 | 2,697 |
| Camera survey | 454 | 369 | 377 | 390 | 394 |
| Layers and compositions | 514 | 506 | 511 | 506 | 511 |
| Scientific and microscopy | 352 | 247 | 252 | 247 | 252 |
| Legacy images | 441 | 298 | 319 | 298 | 319 |
| Textures | 877 | 794 | 795 | 794 | 795 |
| HDR and film | 588 | 559 | 559 | 559 | 559 |
| Document survey | 668 | 398 | 398 | 399 | 399 |

### 0.3.3 · Camera data

- The compatibility set now opens the sensor image and builds a thumbnail for all 104 DNGs. Five previous rejections and seven preview-only results changed. Added per-site calibration tables, bad-site lists, additional monochrome layouts, strip and tile compatibility and high-depth CinemaDNG. Checked the 12 changed public files by SHA-256. Their expected results are in [compatibility_updates.json](../tests/compatibility_updates.json).
- The separate [454-file camera survey](../tests/p60_raw_corpus.jsonl) gained 17 sensor results, from 340 to 357. Eight used to fail and nine showed a preview. Twelve other inputs open as ordinary images, eight remain previews and 77 are rejected. The survey includes unusual and out-of-scope files. Thumbnail support is independent.
- Checked the additional sensor paths for the Canon EOS RP, Nikon 1 J1 and D100, Panasonic GH5S, Leica V-Lux 5, C-Lux and D-Lux 7, Hasselblad Lunar and L2D-20c, Fujifilm GFX100S and GFX50S II, Phase One P65+ and P40+, Sigma fp and Blackmagic Pocket Cinema Camera 4K. Sixteen new sensor results matched independent decoded words exactly. For the Blackmagic DCT stream, the mean absolute sample difference on the 16-bit scale was about 0.0021. Quantization, bad-site correction, chosen active area and color processing are separate from sensor unpacking. Color calibration remains an approximation to camera rendering.
- The separate 12 DNG retests included seven exact independent sensor matches, two DJI defect-correction differences, and two small IDCT differences. The offline reference rejected the large linear RGB DNG. Its dimensions, native viewer, reduced thumbnail and four-row predictor continuity were tested separately. The reduced path stores four source rows plus a quarter-width, quarter-height RGB buffer. The full-resolution viewer retains all samples.
- Replayed the existing X-Trans, NEF, ARW, CR3, SRF and X3F checks. A conventional JPEG preview can still serve Explorer independently of sensor decoding. The first Windows Canon download was incomplete. The pinned SHA-256 rejected it and the rerun passed without any change to the expected hashes.

### 0.3.4 · Layers and large images

- Five additional PSD/PSB composites render. Multichannel files use a screen proof with supported RGB or Lab swatches and a process-color fallback. Duotones use the gray plate. Neither is a print simulation. Two truncated Photoshop files and a zero-frame Aseprite sample remain rejections.
- For a MyPaint ORA with a placeholder merge, every output pixel matched the independently repeated 64×64 background across 3456×3008 pixels. Visible spectral pigment blending is outside this path. For a legacy KRA, the group, selection and mask path now yields 1000×753 in place of the square 256-pixel preview. A separate floating-point composition of the source tiles agreed within one level for 99.9976% of channel samples. There are isolated differences, and the embedded preview differs substantially. These two files retain conservative preview labels.
- Verified the grouped opacity, gray/alpha mask and inversion with a small known-pixel fixture, including premultiplied thumbnail output. Native groups have bounded depth, canvas area and cumulative tile work. Unhandled layers can fall back to a labelled preview when available. No prior XCF result changed.

### 0.3.5 · Specialist files

- Five additional 16-bit FITS table images open with Rice or gzip tile decoding. Two encodings of the same M13 image gave identical output. An additional 104 scientific files matched their 0.3.2 outcomes, with 89 openings and thumbnails. Generated pixel checks passed for 100 cases each of CZI, DICOM, FITS, NIfTI 1 and 2, compressed NIfTI, MRC, NRRD and IMG. Remaining survey misses include unsupported FITS payloads, DICOM transfer or data layouts, maps and non-images. Use only for visual inspection.
- Added 15 RGFX, three ILBM and three DEEP openings, plus a DDS alpha-only opacity map. Unhandled profiles still include some PICT, FlashPix, FLIF, Basis and KTX2 encodings. Headerless or ambiguous payloads are not identified by guessing image dimensions.
- AddressSanitizer and UndefinedBehaviorSanitizer instrumentation of the changed decoding units completed a 2,196-file pass and 104 additional scientific comparisons. The 2,196 inputs cover the four specialist and layered surveys plus 12 DNGs. The original files were kept outside the repository.

## Timing and memory

Same machine, AMD EPYC 9V74 virtual CPU, GCC 14.2 Release builds. Input in memory, alternating builds, six measurements per file, medians per file followed by the median and nearest-rank p95 across files. The four surveys use 24 evenly selected paths each from the SHA-sorted intersection with unchanged opening and thumbnail results. Background regression work was running. These measurements include decoder work and exclude disk, Explorer scheduling and window creation. Small differences can be noise.

| Set | Thumbnail 256 px, 0.3.2 p50 / p95 ms | 0.3.5 p50 / p95 ms | Open, 0.3.2 p50 / p95 ms | 0.3.5 p50 / p95 ms |
| --- | ---: | ---: | ---: | ---: |
| Layers | 0.024 / 5.865 | 0.028 / 5.579 | 0.043 / 15.281 | 0.039 / 13.870 |
| Legacy | 0.852 / 22.191 | 0.839 / 17.826 | 0.291 / 22.632 | 0.235 / 20.125 |
| Textures | 0.073 / 2.156 | 0.070 / 2.075 | 0.073 / 8.542 | 0.074 / 7.954 |
| Scientific | 0.092 / 32.275 | 0.166 / 36.510 | 0.100 / 37.982 | 0.129 / 31.723 |
| Seven DNGs formerly shown as previews | 34.289 / 212.720 | 32.012 / 195.338 | 184.236 / 752.155 | 1127.882 / 7507.053 |

The seven DNG viewer timings compare different output quality. Rendering the sensor costs more than displaying an embedded preview. Peak process RSS for that batch rose from 228,056 to 739,264 KiB. The two-file DNG reduction batch went from 126,376 to 86,180 KiB. The other survey batches showed little change in peak RSS. The timing record includes 128 and 512 px results.

In eight additional alternating warm runs, the Leica M8 256 px thumbnail went from 232.6 to 60.5 ms. The reduced Bayer thumbnail integrates sensor sites before display conversion, so its pixels differ from downsizing a fully developed photo. Mean absolute difference across all BGRA bytes at 128, 256 and 512 px was 2.25 of 255. Full-resolution sensor words were unchanged. No universal thumbnail target is claimed. Direct Windows COM samples at 256 px took 6.54 and 7.26 ms for the Nikon D3/D700 pair, and 233.66 ms for the Canon 5DS. The scientific thumbnail tail and heavy RAW files still need attention.

## Regression and publication

- Local CTest passed 158 of 158. The 2,736 compatibility outcomes matched expected display and thumbnail results, including known rejections. The separate professional replay matched all 1,071 expectations with 1,038 openings and 1,039 thumbnails. The 1,689 vector and animation outcomes matched the previous release.
- All 17,403 decoded frames in the 300-file animated WebP set and 337 frames in seven animated YouTube samples matched independent reference pixels. APNG replay covered 88 sequences, 893 frames and nine recovered animations, with a maximum channel difference of one. AVIF, JPEG XL and JPEG XR checks and 20 lossless JP2 comparisons also ran.
- Tested 400 JPEG header variants and 144 coding groups. TIFF dispatch matched 3,412 exact checks and rejected 237 malformed inputs. Compared 718 PDF and 860 FB2 page raster hashes against 0.3.2 locally. No private document was placed in a public test corpus.
- The focused Windows runs passed 26 and 16 tests respectively, including native COM, viewer actions, setup and migration. The machine upgrade from 0.3.2 preserved the selected formats and verified removal of an obsolete provider copy. Existing zoom targets remain open, particularly 4K presentation.
- All 235 Linux steps and 129 Windows steps of the full workflow passed. The release uses the same tested EXE, setup and provider. The source manifest covers 434 files. The publication check compares the main and tag commits, release asset sizes and hashes, the four SHA256SUMS entries and the contents of the published source archive.
