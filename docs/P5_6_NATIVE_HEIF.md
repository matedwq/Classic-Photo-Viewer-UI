# Classic Photo Viewer UI 0.1.6 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.6) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/c400310de79b823f846c746a224734f58fc74fc0cc7dbfb5393679d1aee633e0)

[Full regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50487823036) · [Windows installation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50487823056) · [RAW and professional formats](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50487823052) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50495004320) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50495145791)

## HEIC and HEIF

The viewer and Explorer use the project's native C++23 decoders. No external codec, OS image decoder or additional runtime was introduced. Test encoders and independent reference readers run outside the products.

- HEVC intra pictures now cover additional 8, 10 and 12-bit monochrome, 4:2:0, 4:2:2 and 4:4:4 layouts. Independent slices, tiles and wavefront rows have explicit context and filtering boundaries. Transform skip and transquant bypass have separate reconstruction paths.
- HEIF adds flat overlays of direct items, more opacity and grid layouts, and matching grid colour profiles. Nonfragmented tracks of supported independent intra pictures play with sample timing. The viewer labels a fallback still as a poster when playback is unsupported.
- For tagged images, the display path converts supported Display P3 and BT.2020 primaries in linear light. PQ uses a 203 cd/m² reference white and HLG uses a nominal 1000 cd/m² display. The viewer compresses highlights for 8-bit sRGB. Recognized Apple and Samsung gain maps keep the SDR base. Native HDR monitor output and gain-map highlight reconstruction remain open.
- Seekable thumbnail streams with a complete front index can read just the index and the chosen linked image. Other layouts retain bounded fallback reads. Sparse transforms and reduced temporary storage also benefit the full decoder.

## Coverage and limits

On the same 187 HEIC inputs the number of successful first images rose from **38 to 169** and thumbnails from **39 to 167**. No previous success was lost in either check. These are file-level outcomes including supported fallback images. A first image does not imply full track playback.

Some inputs still exceed the shell budget of 16 megapixels without a usable preview, including two 48 MP masters. The viewer also limits decoded area. Unsupported cases include dependent slices, combined tiles and wavefronts, multilayer HEVC, PCM, separate colour planes, predictive P/B frames, auxiliary animated alpha and complex edit lists. Damaged or inconsistent inputs may fail both paths.

## Reconstruction and regression

- All active YUV samples matched an independent FFmpeg decode for 161 public coded items and 30 generated cases. These checks cover the first tested coded picture or tile in each file, including a 4:2:2 Sony camera image. They do not certify every tile of every grid.
- Separate tests compare nonlinear RGB before display conversion and sRGB after conversion. The first qualification run exposed a reference that compared displayed BT.2020 output to the pre-conversion colours. The corrected display reference checks the sampled transfer functions against their analytic equivalents, then requires exact output bytes. All 156 independent graphs passed. For 16 BT.2020 cases, the new display differential is recorded alongside the original libheif baseline. Input hashes, raw samples, geometry and opacity checks remain in force.
- Across 19 inputs at 96, 256 and 512 pixels, all 57 seekable thumbnails matched the in-memory path including alpha. Six supported independent sequences yielded 53 frames on their first play.
- Local CTest passed 156 of 156 tests. The hash-checked compatibility replay matched 2,736 of 2,736 expected outcomes including negative cases. It returned 2,461 first images and 2,458 thumbnails. The separate professional corpus covered 1,071 files with 963 displays and 975 thumbnails. The sensor replay opened and produced thumbnails for 100 X3F and two SRF files.
- All 300 animated WebP files and 13 YTLR files opened and produced thumbnails. Independent frame comparisons matched 17,403 frames and a further 337 frames from seven animated YTLR inputs. Nine real AVIF tracks played 124 frames.
- The JPEG suite covered 144 groups of four coding variants at four reduction factors and three thumbnail sizes. All 400 header-gap variants from 100 sources matched the original display and thumbnail. Additional suites covered JPEG XR, AVIF, animation, colour and camera formats.

## Performance

Linux, AMD EPYC 9V74, GCC 14.2. Native probe timings exclude Explorer startup. One warm-up pair per file was followed by 12 pairs alternating executable order. Results are arithmetic means of the per-file medians on inputs supported in both versions. The small sample and variable machine load limit generalization.

| Operation | Files | 0.1.5 | 0.1.6 |
| --- | ---: | ---: | ---: |
| First image | 11 | 305.86 ms | 299.79 ms |
| 256 px linked thumbnail | 6 | 11.41 ms | 10.05 ms |
| 256 px thumbnail from master | 5 | 376.09 ms | 375.40 ms |

The main gain is lower I/O. Across 13 linked 256 px thumbnails the seekable reader requested 894,882 bytes in total versus 35,008,381 bytes for complete reads, a 97.4% reduction. The Sony example needed 364,544 of 8,474,633 bytes. Thumbnail generation from a full master remains much slower, with little timing change in this sample.

[Detailed counts, benchmark inputs and asset hashes](../tests/native_release_stage.json)
