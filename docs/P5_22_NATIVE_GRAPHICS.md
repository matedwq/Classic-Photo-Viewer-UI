# Classic Photo Viewer UI 0.4.4 · Graphics and HDR

[Windows release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.4.4) · [Supported profiles](RELEASE_0.4.4_README.md) · [Test record](../tests/native_release_stage.json)

This release combines work on color (0.4.2), layers (0.4.3) and professional images (0.4.4). It also fixes page navigation. Production decoders and thumbnails use project C++23. External implementations and datasets mentioned below are offline test references only.

## Page navigation

One 508-page PDF stopped on three pages in 0.4.1. A grayscale scan contained exactly 4,408,572 output samples and a final line ending in the compressed stream. The reader now permits one trailing line ending and continues to enforce sample counts. Two pages with dense outline coordinates exhausted the old token limit. Count coordinates and operations separately, keeping bounds on both. A page that still cannot render gets a message at the requested position so the reader can move on or back. The Windows test includes a broken page between readable pages.

All 508 pages rendered forward, backward and at a 256 px maximum edge. The checks also covered six earlier PDFs and one FB2. All 3,372 full pages (2,512 PDF and 860 FB2) matched their own reverse-pass fingerprints. This tests determinism and navigation, not visual identity with a reference reader. No private document, page image or page fingerprint is part of the release.

## Color and HDR

- Handle selected RGB input LUTs in ICC v2/v4 (mft1, mft2, mAB) and preserve additional precision for modular JPEG XL before display mapping. Compare nine [compact profiles](https://github.com/saucecontrol/Compact-ICC-Profiles) covering Adobe-compatible RGB, Display P3, ProPhoto and Rec.2020 with Little CMS. Each set of 65,536 RGB triples differed by at most one display level and retained alpha. This comparison covers the profiles tested. It does not establish full ICC conformance.
- In **View > HDR and layers**, combine supported MPF JPEG gain maps with the SDR image. Linear mean absolute differences from an independent decoder were 0.0189 and 0.0123 for the [two Apple fixtures](https://github.com/google/libultrahdr/tree/main/tests/data) and 0.00158 for a generated ISO 21496-1 ramp. Apple version 1 without declared headroom uses an estimate of three stops. Normal viewing and JPEG thumbnails retain the SDR primary.
- [ISO/IEC 18477-4 test streams](https://standards.iso.org/iso-iec/18477/-4/ed-1/en/ISO_IEC_18477-4_Ed-1.zip) exposed five zero-based YCbCr component layouts without JFIF. All 63 streams now open and return a thumbnail, up from 58. This is the SDR base only. The XT enhancement data is not applied.
- Support selected linear float32 DPX paths and expose linear DPX and Cineon output before display quantization. EXR B44, B44A, DWAA and DWAB comparisons covered 32 cases each, with a maximum error of one display level. Multipart, named layers, deep data and ACES AP0/AP1 passed the targeted checks.

## Layered files and thumbnails

Apply PSD/PSB group masks when reconstructing composites and honor opacity and blending on isolated OpenRaster groups. In a mixed 514-file survey, 511 displayed and returned thumbnails. This includes previews. PSD opened 98/100, PSB 55/55, XCF 100/100, KRA 59/59, ORA 29/29, Paint.NET 14/14 and PSPIMAGE 10/10. The survey includes 12 CLIP, two Affinity Photo and five PSP previews. Only a subset of proprietary structures can be interpreted.

Stream single-scan JPEG-LS and opaque JPEG XS thumbnail rows through the same area filter. JPEG XS still holds its wavelet planes. A separate size test used 96, 128, 256, 512 and 1024 px bounds on 32 files including the new PDF, a public HT codestream, three gain-map images, 21 JPEG-LS and six JPEG XS images. All 160 results were nonempty and stayed within the requested bounds.

## HTJ2K

Implement the HT cleanup, significance propagation and magnitude refinement paths from [ITU-T T.814](https://www.itu.int/rec/T-REC-T.814-201906-I/en). Accept supported single-layer LRCP, RLCP and co-sited RPCL streams in JHC and JPH. Use reduced wavelet reconstruction for thumbnails. Unsupported cases include mixed entropy coding, multiple HT sets and other progression orders.

The [offline comparison](../tests/p522_htj2k_oracle.py) exercises the same 240 generated streams in each wrapper. All 480 viewer and thumbnail pairs opened. All 192 reversible images per wrapper matched an independent decode exactly at display precision. In the other 48 per wrapper, 675 of 2,026,734 channel values differed by more than one level. Large differences occurred at clipping boundaries, including 255 versus 0. On a separate [OpenJPH sample](https://github.com/aous72/OpenJPH/blob/master/subprojects/js/html/test.j2c), 785,725 of 786,432 channel values matched exactly and 14 differed by more than one. Lossy pixel equivalence remains open.

## Remaining scope

There is no general 16-bit or floating-point path for every operation, universal ICC pipeline or verified physical HDR monitor result. PQ, HLG, HDR10 and phone-specific metadata support still depends on the container and profile. Apple and Samsung HEIF gain maps retain the SDR base. Native layer reconstruction for CLIP and Affinity Photo remains open. Corel PHOTO-PAINT CPT lacks a verified photo fixture and decoder. JPEG AI remains conditional on a suitable specification, model rights and independent streams. Unsupported profiles and partial results count separately from successful full rendering.

## Performance

Decode a 256 px thumbnail from memory on the same Linux x64 host, pinned to one logical CPU. Alternate build order for 30 pairs. Keep all other code fixed and change the extra-format implementation between 0.4.1 and 0.4.4. Report elapsed milliseconds per thumbnail. Each build contributed 120 warm JPEG-LS measurements and 1,050 warm readings per JPEG XS sample. First runs are excluded from warm medians and p95. All corresponding output fingerprints agreed.

| Source | Warm median before → after, ms | p95 before → after, ms | Peak process RSS before → after, MiB |
| --- | ---: | ---: | ---: |
| JPEG-LS 3840×2160, synthetic | 309.69 → 309.91 | 371.51 → 360.55 | 42.23 → 11.88 |
| JPEG XS 640×480, b88af | 10.30 → 9.89 | 15.74 → 13.63 | 12.25 → 12.25 |
| JPEG XS 640×480, e3942 | 10.44 → 10.26 | 15.21 → 14.30 | 12.50 → 12.38 |
| JPEG XS 640×480, f7cdd | 11.23 → 11.00 | 14.65 → 15.16 | 12.50 → 12.50 |
| JPEG XS 640×480, fc55e | 11.25 → 11.00 | 14.68 → 13.88 | 12.50 → 12.50 |

The main measured benefit for JPEG-LS was lower peak memory. Its first-run median fell from 336.31 to 307.52 ms. Its warm median was effectively unchanged. JPEG XS medians fell by about 2–4% but one p95 rose. Earlier unpinned trials varied in both directions. These figures exclude Explorer, file I/O and the Windows display.

## Regression

The sets overlap and include generated, partial, preview-only and unsupported data. Counts below describe separate checks.

- The 2,736-file compatibility replay matched all recorded outcomes. 2,710 displayed and returned thumbnails, including 20 partial images, two posters and two base layers. Known failures include one APNG, three GIF, seven HEIC, one AVIF, nine JPEG XL and five BMP inputs.
- Of 1,071 professional cases, 1,038 displayed and 1,039 returned thumbnails. On a separate 3,440-file comparison across layered images, HDR, legacy, scientific, texture and document formats, previously available image and thumbnail fingerprints remained unchanged. One additional DICOM opened. Its zero-index channels are explicitly RGB. The DICOM reference check was within one channel level. This viewer is not intended for medical diagnosis.
- Across 300 animated WebP files, all 17,403 frames matched. Seven more animations on the YTLR test page contributed 337 matching frames. In 135 GIF files, all 6,125 timings and 6,106 visible frame comparisons matched. The 1,689-file vector replay retained its results, including 76,479 animation frames.
- JPEG testing included 400 header padding cases, 144 coding groups and the [JPEG XT replay](../tests/p522_xt_base.py). TIFF dispatch produced 3,412 exact results and rejected 237 malformed cases. All 900 synthetic scientific checks matched. Additional checks covered HEIF, APNG, JPEG 2000, JPEG XR, RAW and 2,048 orientation cases.
- All 158 local CTest cases passed. The Windows [integration](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50859577524) and [upgrade](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50859577234) jobs ran 26 and 16 focused tests respectively. Windows UI probes confirmed page position and navigation past an unreadable page in both directions. Upgrade tests covered 36 versions including 0.4.1.
- The [full run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50859577456) passed all 154 Linux and 159 Windows native tests, plus five Linux and six Windows thumbnail tests. Sanitizer jobs passed three DNG, 54 AV1/AVIF and five thumbnail tests.
- The [independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50875993488) and [publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50876286853) verified the release assets. The [clean tree](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/4c099e460d0dfce4a5db73876adcb9414f1187849a973a38456d0865facbb491) contains 434 source files. The source archive was checked against the qualified revision and the downloaded Windows files against published SHA-256 digests.
