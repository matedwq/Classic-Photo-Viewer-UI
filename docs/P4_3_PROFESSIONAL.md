# Classic Photo Viewer UI 0.0.9 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.9) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/2af54595d102abfa8d3148a14d4d6960bc572b090a677f9324a5d54d122111e9) · [Full qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50251627592) · [Windows COM](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50251627582) · [Upgrade](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50251627545) · [Audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50264498209) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50264657239)

## What changed

The production viewer and optional Explorer provider share native C++23 decoders.
The seven new file types support manual navigation, file selection, Properties,
checksums and optional associations. Setup migrates the previous association
selection, including installations made with 0.0.8.2. No external decoder is
required at runtime. See the [release README](RELEASE_0.0.9_README.md) for the
supported profiles, display conversions and resource limits.

## Professional survey

Each row includes both positive and negative cases. The last two columns measure
256-pixel thumbnail decoding with the native Linux probe, with the input already
in memory. They exclude file I/O, Explorer, shell caching and process startup.
Timings depend on hardware and load.

| Format | Files | Original downloads | Displayed | Thumbnails | Median ms | P90 ms |
|---|---:|---:|---:|---:|---:|---:|
| PSD | 164 | 164 | 152 | 162 | 0.29 | 1.45 |
| PSB | 150 | 50 | 142 | 144 | 4.48 | 8.58 |
| EXR | 252 | 252 | 173 | 173 | 1.88 | 28.22 |
| HDR | 115 | 115 | 115 | 115 | 4.54 | 8.15 |
| TGA | 169 | 69 | 167 | 167 | 2.30 | 4.11 |
| DPX | 113 | 13 | 109 | 109 | 4.29 | 7.36 |
| CIN | 108 | 8 | 105 | 105 | 5.17 | 8.77 |
| Total | 1,071 | 671 | 963 | 975 | | |

The [manifest](../tests/professional_corpus.jsonl) pins the source URLs,
digests, encoding parameters and expected outcomes. All 1,071 inputs had
different SHA-256 digests. The survey includes 671 original files and 400
fixtures encoded from public photographs using ImageMagick 7.1.1-43 Q16
(100 each for PSB, TGA, DPX and CIN). Those fixtures exercise specific
encodings. They cannot represent the full variety of authoring applications.

Of the 108 inputs without a display raster, 19 Photoshop documents lack a
merged composite and one is truncated. A resource thumbnail can still be
available. The 79 EXR rejections include deep and multipart images,
unsupported channels, compression and sampling, budget limits and damaged
data. Two TGA files are truncated. Four DPX and three CIN files have
unsupported packing or channel layouts, exceed geometry limits or are
truncated. The viewer displays SDR and does not composite Photoshop layers.

The test-only checks included independent comparisons with Pillow, ImageMagick
and OpenEXR, and an ASan/UBSan run over the professional survey and 27 PNGs.
The Windows COM fixture set covers the seven types and a large static PNG at
96, 256 and 512 pixels. Private photos and documents were tested locally
and are absent from the survey and release.

## Additional regressions

- Five 24.5 MP HEICs contain both an Apple auxiliary gain map and an ISO
  tone-map item referencing that same map and the primary. All five produced
  full 4284 × 5712 SDR images. Pixels matched the previous decoder on copies
  with only the optional tone-map relationship removed. Against independent
  libheif output converted from the embedded profile to sRGB, the mean absolute
  channel difference per image was below 0.32 on an 8-bit scale. Properties,
  checksums and all 15 thumbnail requests passed. For a 512-pixel request,
  the provider returned the native 312 × 416 preview without upscaling.
- Three earlier HEICs and 29 JPEGs produced byte-identical display pixels and
  96 thumbnails compared with 0.0.8.2.
- A 4784 × 4822 non-interlaced PNG exceeded the previous pixel limit. All
  92,273,792 BGRA bytes matched Pillow. Row streaming also allows a reduced
  shell bitmap. Of 26 damaged PNG inputs, 22 yielded partial images and
  thumbnails. Four lacked a usable PNG header.
- All 2,736 historical cases matched the pinned outcomes, including the
  expected rejections. The probes displayed 2,258 images or animations
  and produced 2,249 thumbnails. Animation coverage included 135 GIFs
  and 108 WebPs with 12,123 frames. All 1,082 camera RAW cases across
  ten extensions produced images and thumbnails. DNG is counted separately.
- The focused Windows run passed 23 tests. All 24 COM fixture outputs
  matched expected pixels. Machine-level upgrades from 12 older releases
  preserved the custom path, selected associations and thumbnail settings.

## Full regression

The full Linux run passed 149 native tests and five thumbnail tests.
Instrumented builds also passed three DNG, 54 AV1/AVIF and five thumbnail
checks. Windows passed 154 native tests, six thumbnail tests and the 35-case
installer upgrade suite. The Windows HEIF benchmark passed all 12 cases.
The clean production source, viewer, Setup and provider were verified
against the successful run before publication.

## Reproduction

Use this development branch to build the test probes. The production source
archive contains the viewer, installer and provider without the test harness.
The surveys fetch third-party files over HTTPS and verify their hashes. The
compatibility replay can download about 35.7 GB. The professional replay also
requires the indicated ImageMagick version to recreate derived fixtures in
an empty cache. Omit `--fetch` to use existing local copies.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target compatibility_probe animated_corpus
python tests/professional_replay.py build survey-cache --fetch --summary results.json
python tests/compatibility_replay.py build --fetch
```

The [release record](../tests/native_release_stage.json) lists the exact
development revision, qualification and publication runs, clean source tree,
asset sizes, checksums and per-format outcomes.
