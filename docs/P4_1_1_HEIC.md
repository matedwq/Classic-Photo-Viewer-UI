# HEIC compatibility in 0.0.7.1

[Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.7.1) · [Production sources](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/94e52c8cb4aca09a75bf3a881bc7a90aae8402775200d1387555eb6091e4c6e5) · [Scope](RELEASE_0.0.7.1_README.md#heic-compatibility-in-0071)

## Decoder changes

- [HEIF dependencies](../src/heif_alpha.cpp) distinguish a recognized Apple
  HDR enhancement from straight opacity. The viewer presents the SDR base
  image. Unknown auxiliary types and ambiguous relationships remain unsupported.
- [RGB ICC](../src/heif_icc.cpp) reads bounded matrix and tone curve tags,
  maps the D50 connection space to sRGB and preserves alpha. The preview
  and full-image paths share this conversion. Arbitrary lookup-table profiles
  and HDR output remain outside this release.
- [Inverse quantization](../src/hevc_dequant.cpp) resolves default, explicit
  and predicted intra scaling matrices and uses the PPS override when present.
- [Wavefront decoding](../src/hevc_integrated.cpp) initializes a fresh
  arithmetic decoder per row, carries the probability state from the second
  CTU of the previous row, resets quantization prediction and checks the
  number and termination of row subsets. Rows are processed in order.
- [Angular prediction](../src/hevc_intra_prediction.cpp) extends the
  reference array only as far as the lowest consumed index. This fixes
  an extra side-sample read detected locally under ASan.
- The installer embedder receives four numeric version components for both
  three- and four-part project version strings.

## Local comparisons

Five original HEIC inputs were processed locally on Linux. Four previously
failed and one was a working control. All five decoded after the changes,
including both portrait orientations. The originals remain outside the
repository, build service and release. Only aggregate results are recorded.

| Check | Result |
| --- | --- |
| HEVC picture samples | Exact Y, Cb and Cr on all 240 image tiles against FFmpeg 7.1.6 |
| Final RGB | At most one 8-bit step per channel against independent YUV conversion, orientation and LittleCMS, exact on the control |
| Thumbnails | 15 successful requests at edges 96, 256 and 512 |
| Local ASan and UBSan | Five full-resolution decodes passed after the angular reference correction |

The independent display calculation assembled the decoded planes into
a cropped grid before chroma interpolation and applied the embedded
profile and presentation rotation. These checks cover SDR presentation.
They do not claim HDR rendering or testing on a physical HDR display.

## Automated verification

[Full qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49989448279) · [Windows integration](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49989448295)

The [fixture generator](../tests/heic_rows.py) uses FFmpeg and x265 for
independent Main and Main10 streams. The [comparison](../tests/heic_rows.cpp)
checks all visible YUV samples, image dimensions, thumbnail extraction and
invalid WPP boundaries. Windows reuses the checksummed Linux fixtures.
The [color and matrix tests](../tests/heic_color_tests.cpp) include synthetic
RGB profiles, invalid ranges, prediction and matrix overrides.

| Suite | Passed |
| --- | --- |
| Linux native | 146 |
| Windows native | 151 |
| Linux thumbnails, regular and instrumented | 5 and 5 |
| Windows thumbnails | 6 |
| Instrumented AV1 and AVIF | 54 |
| HEIC row comparison | 4 of 4 on each OS and on Linux under ASan and UBSan |
| Installer | 34 cases plus separate verification of published-version upgrades |

The Windows machine test checked migration from 0.0.7 with the previous
installation folder, thumbnail option and file selection preserved.
The portable executable retains the native single-file distribution.

[Audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50001724776) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50001875237) · [SHA-256](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.0.7.1/SHA256SUMS.txt)

Both main and tag 0.0.7.1 resolved to 94e52c8cb4aca09a75bf3a881bc7a90aae8402775200d1387555eb6091e4c6e5. All 333
source paths and five asset digests were verified. The [release record](../tests/native_release_stage.json)
lists the exact build and artifact identities.
