# Classic Photo Viewer UI 0.1.5 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.5) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/16c48a75850707e36eea8464743852b9e9d520edb198a68bac5592bd684bb925) · [Roadmap](ROADMAP_0.1.5-0.3.0.md) · [Release scope](RELEASE_0.1.5_README.md)

## What changed

- Project C++23 decoders support 12-bit Huffman DCT and 8-bit and 12-bit arithmetic sequential and progressive JPEG. Arithmetic probability states follow ITU-T T.81. Baseline AVI1 frames without DHT use tables K.3 to K.6. The display path converts to 8-bit BGRA. Progressive reconstruction releases coefficient storage as each plane is built.
- MPO, Ultra HDR JPEG and Motion Photo use the primary still. This release does not reconstruct HDR gain maps, play appended video or browse secondary MPO views.
- Setup offers 88 associations including JIF, JFI, MPO, HIF and AVIFS. The file signature selects the reader. Rechecked 25 each of JIF and JFI, 10 HIF, 9 AVIFS and 50 files with JPEG and PNG suffixes exchanged.
- APNG thumbnails use the default IDAT image without decoding later frames. An intact default image can be shown as a labelled poster after playback fails. GIF first-frame recovery tolerates stray block terminators. A truncated WebP can play a verified prefix once. Two ImageSharp fixtures retained 5 and 22 frames respectively. Recovery never reconstructs lost compressed bytes.
- Added selected OS/2, RLE and DIB layouts, AVIF YCgCo and SDR primary variants. Thumbnail Exif handling accepts unaligned directories and signed orientation values from 1 to 8. Larger DNGs without suitable embedded previews can render reduced sensor thumbnails within the 32 Mi sample limit.

## Regression

All 156 local CTests passed. The final reader replay matched every outcome in the 2,736-file SHA-256 checked corpus (35,712,662,275 bytes), including expected refusals. Separate counts include partial results, 19 APNG posters and 8 camera previews. There were 2,330 display results and 2,330 thumbnails, up from 2,302 and 2,294 in 0.1.4. The files in the two successful sets differ. One 7680 × 4320 progressive JPEG, eight bitmaps and 19 APNG posters account for the extra display results. Seven DNGs, eight bitmaps and 21 APNGs account for the extra thumbnails. The default image matched all pixels of the previous APNG path on 79 valid inputs. Two damaged APNGs lacked a usable default.

The most frequent remaining refusals in that corpus were in HEIC, BigTIFF, JPEG XL and TIFF. The corpus intentionally includes unsupported profiles, malformed files and resource-limit fixtures. These figures cannot predict the success rate on a typical photo collection. The separate professional suite matched 1,071 outcomes, with 963 display results and 975 thumbnails. The additional sensor replay passed on 100 X3F and two SRF files.

## Additional samples

| Set | Unique within set | Image available | Thumbnail available |
| --- | ---: | ---: | ---: |
| JPEG | 4025 | 4023 | 4023 |
| PNG | 1115 | 1115 | 1115 |
| APNG | 172 | 170 | 170 |
| GIF | 178 | 167 | 167 |
| WebP | 424 | 407 | 407 |
| AVIF | 507 | 478 | 478 |
| MPO | 7 | 7 | 7 |
| AndroidX JPEG | 7 | 5 | 6 |
| Animated GIF | 649 | 649 | 649 |
| Animated WebP | 487 | 487 | 487 |

The sets above are separate checks and may overlap the regression corpus. The first-image column includes partial images and posters. A successful first image alone does not establish full animation or HDR support. These are samples retrieved for the release. The larger corpus targets in the roadmap remain ongoing.

- JPEG includes 3,667 distinct TensorFlow Flowers images and 358 public image fixtures, including 42 successful Ultra HDR conformance samples. Two refusals involved invalid AC data and a file ending at the first scan header. MPO inputs came from Pillow. The AndroidX group includes a complete Pixel Motion Photo and Ultra HDR image plus five deliberately shortened files. Three of those five produced partial rows.
- Among 507 AVIF inputs with identical hashes before and after the AVIF changes, first-image and thumbnail successes increased from 462 to 478. The remaining 29 include unsupported derived images, color profiles, mismatched configuration and oversized inputs.
- The animated sets above are PokeAPI animated sprites (52,858 frames) and Google Noto Emoji (27,840 frames). Both used the native playback and thumbnail probe. Separately, an independent test reader verified every pixel, delay and loop count on 300 WebP animations (17,403 frames) and seven animated YTLR samples (337 frames). All 13 YTLR files passed display and thumbnail checks.
- Offline generated coverage included 144 JPEG groups at two precisions, three sampling layouts, three quality levels and two restart settings. Four coding variants in each group matched exactly at four reduction factors and thumbnail edges of 13, 128 and 256 pixels. On 100 other JPEG sources all 400 header gap variants matched the original display and thumbnail pixels. JPEG XR and AVIF regression included synthetic vectors and nine real AVIF tracks (124 frames). Independent encoders and readers only run in the test environment.

## Speed

Linux native probe medians in milliseconds. Each file had one warm-up and 12 measured runs in alternating version order. The input was already in memory. The thumbnail probe requested 256 pixels. These results exclude Explorer startup, disk and cache behavior. Small differences can reflect timing variation.

| Format | Files | Open 0.1.4 | Open 0.1.5 | Thumbnail 0.1.4 | Thumbnail 0.1.5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| APNG | 25 | 0.212 | 0.204 | 0.139 | 0.051 |
| JPEG | 15 | 6.957 | 7.064 | 3.781 | 3.796 |
| Sony SRF | 2 | 80.016 | 78.552 | 6.656 | 6.628 |
| Sigma X3F | 6 | 393.224 | 399.739 | 11.472 | 11.584 |
| SVG wrappers | 3 | 6.757 | 6.451 | 7.751 | 7.787 |
| JPEG XR 2048 × 1536 | 1 | 174.697 | 180.692 | 76.149 | 75.275 |
| JPEG XR 4096 × 3072 | 1 | 730.420 | 738.850 | 23.948 | 23.428 |
| AVIF primary | 9 | 1.847 | 1.882 | 1.758 | 1.697 |

The 25 APNG files were the first mutually supported cases in sorted corpus order. Median thumbnail time dropped by about 63%. JPEG remained close to baseline. Some other measurements went up, including JPEG XR opening. No universal speedup is claimed.

## Release checks

[Camera and professional formats](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50468474709) · [Properties and machine upgrades](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50468474761) · [Full Linux and Windows regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50468474745) · [Audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50477051449) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50477178255)

The candidate contains 378 clean source files. Rechecked the main commit and tag, the SHA-256 digests of all five public assets and the unpacked source against the qualified revision. [Recorded results and checksums](../tests/native_release_stage.json).
