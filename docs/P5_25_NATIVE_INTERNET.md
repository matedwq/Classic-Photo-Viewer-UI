# Stage 9 · Internet images and document navigation · 0.5.3

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.5.3) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/6a6c4de85e7d5beb12c21844fa6f317e85fc94b6184407820c6b339bcc6cbf03) · [Test record](../tests/native_release_stage.json) · [Roadmap](ROADMAP_AFTER_0.5.0.md)

Qualified development revision [603c7fefaf15](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/603c7fefaf153cab6f64b8049e950f6aecddfd81c608bd6e668de7d56a3a46c8). Stable source has 441 files. Production code is project C++23, including codecs, compositing and thumbnail extraction. Other implementations serve only as offline test references.

## 0.5.1 · Navigation and common raster formats

Only **Page Up** and **Page Down** turn pages. They stay in the document at either boundary. **Previous**, **Next**, **Left** and **Right** switch supported files in cyclic folder order. Ctrl+Left/Right and Shift+wheel still switch files. A failed page keeps its cursor and permits both kinds of navigation. The Windows integration test drops a three-page PDF beside a BMP, crosses an unreadable middle page, checks boundaries and leaves the book with toolbar commands and keyboard accelerators.

- JPEG accepts additional standalone lossless monochrome frames and an empty comment followed by a valid marker. Optional malformed metadata no longer hides some valid thumbnails. The strict decoder remains separate. The viewer only reduces eligible large baseline JPEGs beyond the previous combined memory limit. Both the title and diagnostic report distinguish overviews.
- PNG tolerates selected misplaced or out-of-range transparency keys on the display path. BMP adds a short OS/2 header and checks embedded JPEG/PNG geometry before presentation.
- TIFF adds WebP blocks, palette transparency, BT.709 conversion and additional grayscale cases. Ignore unneeded extra planar bands. A strip missing the end marker can contribute only if every expected output byte is present and no complete code remains.

## 0.5.2 · Modern codecs

- HEIF and AVIF accept additional unsigned pixel information. AVIF handles selected shared dependencies, missing alpha item size with a matching master, matching alpha transforms applied once and a still sequence with unspecified level. Shared tiles remain subject to geometry and reference checks. Tests cover layer selection, supported grids, transforms, predictive references, color and fallback.
- JPEG XL avoids concatenation when one final fragment contains the entire codestream. JPEG XR accepts more dimension and orientation tags. Existing suites check reconstruction, extra channels, filters, color and quantization within the supported subset.
- JPEG 2000 supports additional PCRL and CPRL packet orders with aligned precinct origins and SOP/EPH markers. Tests include the existing bounded HT profile. Forty independent lossless images across grayscale, alpha, RGB, RGBA and 16-bit paths matched exactly.

## 0.5.3 · Motion

- Reuse GIF restore buffers. Skip unnecessary blending in opaque APNG runs and redundant WebP clears. HEIF playback takes ownership of the input after the first frame succeeds, preserving fallback if it fails.
- AVIF and HEIF can use multiple media boxes, compact sample sizes and selected fragmented timelines. The fragment reader limits offsets to media payloads and accepts one explicit run per track fragment, contiguous timing and at most 1,024 samples. JPEG XL carries fractional milliseconds forward.
- The results below separate playback from opening a poster. An accepted first image alone does not certify a full sequence.

## Additional public files

[Reproducible input list with per-file outcomes](../tests/p525_internet_corpus.jsonl). The 1,002 SHA-256 distinct public fixtures total 38,422,836 bytes. They come from upstream test and example collections including Pillow, Go, libavif, libheif, Wuffs, image-rs, libjxl testdata and libjpeg-turbo. The list excludes hashes already in the 2,736-file compatibility replay. It contains deliberately malformed cases, very small images and related variants. These figures measure this sample only.

| Family | Files | Open in 0.5.0 | Open in 0.5.3 | 256 px in 0.5.0 | 256 px in 0.5.3 |
| --- | ---: | ---: | ---: | ---: | ---: |
| AVIF | 62 | 52 | 60 | 52 | 60 |
| BMP | 63 | 54 | 57 | 54 | 57 |
| GIF | 35 | 35 | 35 | 35 | 35 |
| HEIF | 1 | 1 | 1 | 1 | 1 |
| JP2 | 19 | 12 | 12 | 12 | 12 |
| JPEG | 146 | 143 | 145 | 139 | 145 |
| JXL | 4 | 4 | 4 | 4 | 4 |
| PNG | 525 | 522 | 524 | 521 | 524 |
| TIFF | 106 | 92 | 98 | 92 | 98 |
| WEBP | 41 | 41 | 41 | 41 | 41 |
| Total | 1,002 | 956 | 977 | 951 | 977 |

All previous opening and thumbnail successes were retained. Of 977 first images, 14 were partial and two were posters. The 25 remaining rejections include malformed or incomplete streams, inconsistent AVIF dependencies and unsupported TIFF and JPEG 2000 variants. The 977 positives worked at all five sizes, giving 4,885 successful requests out of 5,010. Direct pixel checksums matched 0.5.0 on 928 common strict image decodes and all 951 existing thumbnails at 256 px. This comparison excludes newly supported images and fallback-only opens from the strict image count.

Newly accepted transparent rotation, palette alpha and lossless grayscale examples matched independent visible references exactly. A shared alpha case, signed and floating-point TIFF normalization, chroma interpolation and color rendering can differ between readers. No blanket pixel-equivalence claim follows from successful decoding.

To replay with an existing build, use the following command from the project root. The script validates input sizes and hashes, uses temporary downloads and checks both positive and negative results.

```
python tests/p525_replay.py build/compatibility_probe --fetch --all-sizes
```

## Performance

The following measurements use 256 px stream thumbnails and strict first images on one Linux logical CPU. Each pair gives 0.5.0 / 0.5.3 warm median milliseconds on the same input. Six alternating processes per build each measured one first call and five subsequent calls. Inputs include the lower median by pixel area per family with comparable results and selected larger examples. Load and scheduling vary. Small times are sensitive to rounding. First calls, p95, bytes read, pixel hashes and process peak RSS are in the test record.

| Sample hash prefix | Open, ms | 256 px, ms |
| --- | ---: | ---: |
| 69a5e7171e.avif | 14.393 / 14.857 | 14.505 / 14.573 |
| 5399212665.bmp | 0.001 / 0.001 | 0.002 / 0.001 |
| ba123d1f03.gif | 0.057 / 0.058 | 0.044 / 0.044 |
| 58c297d017.gif | 12.200 / 12.504 | 15.556 / 16.858 |
| 825853d55a.heif | 1.534 / 1.444 | 1.497 / 1.499 |
| e6c85abfbf.jp2 | 0.822 / 0.870 | 0.854 / 0.851 |
| cf03dbf986.jpeg | 0.492 / 0.504 | 0.532 / 0.505 |
| aef49d1d1e.jpg | 59.473 / 59.279 | 11.585 / 11.561 |
| 70f753c0de.jxl | 0.262 / 0.259 | 0.258 / 0.277 |
| d68bcd4f63.png | 0.060 / 0.060 | 0.061 / 0.061 |
| 907e1fa863.png | 35.842 / 36.834 | 40.949 / 41.951 |
| 488db8a3cd.tif | 0.024 / 0.024 | 0.026 / 0.027 |
| 6144e85767.tiff | 34.276 / 35.715 | 60.819 / 61.374 |
| 54716827ca.webp | 0.854 / 0.764 | 0.943 / 0.913 |
| 08cf3c48b7.webp | 55.094 / 51.605 | 57.285 / 53.804 |

These are individual examples. Some paths take longer and others improve. The CPU targets in the roadmap remain goals.

The median of the 15 candidate/baseline ratios was 1.00 for both opening and thumbnails. For the larger WebP the thumbnail fell from 57.28 to 53.80 ms. For the larger GIF it rose from 15.56 to 16.86 ms.

### Animation playback

Each build ran four times per file, alternating on one CPU, with decoded output discarded. The measurements include startup and first playback in a native probe. Ratios compare per-file medians, then take the median across files. The limits on this host make small differences inconclusive.

| Format | Files | 0.5.3 / 0.5.0 |
| --- | ---: | ---: |
| GIF | 135 | 0.999 |
| APNG | 97 | 0.999 |
| WebP | 300 | 1.002 |

### Synthetic baseline JPEG

Flat monochrome scans provide known geometry and pixel values. Each output sample was checked. Values are medians over five fresh processes per size. The last column is the highest process RSS including all five thumbnails and display. The source is cached. These are not timings for typical color photos.

| MP | Display | Display, ms | 256 px, ms | Peak MiB |
| ---: | --- | ---: | ---: | ---: |
| 48 | 8000x6000 | 295.412 | 27.322 | 236.0 |
| 100 | 6250x4000 | 402.363 | 59.048 | 132.1 |
| 200 | 8000x6250 | 941.697 | 118.334 | 259.7 |

The 48 MP source is full resolution. The larger two show a labeled 1/2 scale overview. Reduced IDCT does not restore full detail at high zoom. Input bytes, scan count, dimensions, memory and work limits still apply.

### Windows Explorer component

Qualified DLL in a fresh COM test process for each request. Median milliseconds over five calls per size for each public AVIF. The check also verifies a stable bitmap per case and that the input is unchanged. Actual Explorer caching and UI overhead are outside this measurement.

| File | 96 | 128 | 256 | 512 | 1024 |
| --- | ---: | ---: | ---: | ---: | ---: |
| abc_color_irot_alpha_irot.avif | 19.878 | 19.998 | 20.000 | 20.019 | 20.046 |
| alpha_noispe.avif | 3.102 | 3.085 | 3.107 | 3.123 | 3.111 |
| extended_pixi.avif | 0.289 | 0.299 | 0.279 | 0.292 | 0.285 |

## Regression and publication

- 158 local CTest cases passed. The 2,736-entry compatibility suite checks expected results including negative cases. It records 2,710 first images and 2,710 thumbnails. The professional replay has 1,071 cases, 1,038 displays and 1,039 thumbnails. Collections can overlap.
- 144 JPEG coding groups, 400 header variants and 63 JPEG XT SDR base checks. TIFF had 3,412 exact dispatch cases and 237 expected rejections. There were 2,048 orientation checks, 900 synthetic scientific images and 1,200 specialist pixel cases. The vector and animation replay compared 1,689 outcomes.
- The 300 animated WebP inputs matched all 17,403 reference frames. Seven YTLR animations matched another 337 frames. In 135 GIFs all 6,125 frame delays matched and 6,106 frames matched visibly. Nineteen differences across five files were unchanged from 0.5.0. They involve canvas expansion beyond declared bounds, background and disposal.
- Of 100 APNG cases, 97 played with 905 frames including 18 recovered sequences. Maximum channel difference was one. Two yielded posters and one was rejected. Nine public AVIF tracks played 124 frames. Three generated sets of 100 sequences each passed BGRA and timing checks for independent, predictive and predictive YUV420 AVIF. Six HEIF sequences yielded 53 frames in one play. The broader HEIC replay includes 180 opens out of 187 with two base layers. JPEG XL has 91 first images and thumbnails in 100 cases.
- [Linux and Windows qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51027038354) · [Focused integration](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51027038345) · [All-users upgrade](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51027038356) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51044941428) · [Stable publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51045244378)

The tested profiles cover a subset of the specifications. Predictive HEVC, complex AV1 references, some JPEG XL, JPEG XR and HTJ2K variants, damaged tails and unusual color profiles still have limits. A poster, partial recovery or overview is not a full decode. The 50,000-file goal spans multiple stages.
