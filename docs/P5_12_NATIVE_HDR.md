# Classic Photo Viewer UI 0.2.2 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.2.2) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/fb10cffcc756ece80f1477575f5ca1a434e7946a44536e9c1b71a6d485231813)

[Full regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50619641565) · [Windows installation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50619641537) · [RAW and professional formats](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50619641541) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50627823054) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50627963519)

## HDR and film

The viewer, setup and Explorer provider now recognise 115 extensions, including
ACES, RGBE and XYZE. The [release notes](RELEASE_0.2.2_README.md) describe
supported layouts, the optional HDR window and remaining limits.
All production decoding, compositing, colour conversion and thumbnail code is
project C++23. Windows Direct3D and DXGI present the scRGB surface.

For EXR and Radiance, **View > HDR and layers** offers exposure compensation
and a shoulder for SDR highlights. SDR clipping remains the default. The optional
full-screen FP16 path requires HDR enabled on a compatible display. The linear
buffer was tested numerically. Luminance on a physical HDR monitor was not
measured. ACES input primaries and white adaptation do not reproduce an entire
studio grading pipeline. Deep images are flattened in depth order without
splitting intersecting volume intervals.

## Qualification

The [professional corpus](../tests/professional_corpus.jsonl) contains 588 EXR,
Radiance, DPX and Cineon inputs. All 252 EXR and 115 Radiance files are
originals. DPX and Cineon include 13 and 8 originals respectively, plus
100 derived samples each. Display and 256 px thumbnail coverage rose
from 502 to 559. All 57 additions were EXR. Six other EXR failures changed
diagnostic wording. Source digests, previous failures, new dimensions and
thumbnail results were checked before updating the manifest. The remaining
29 inputs include malformed data and unsupported compression profiles.

The [offline reference check](../tests/p62_hdr_oracle.py) uses the
[display probe](../tests/p61_layers_probe.cpp) and
[linear pixel probe](../tests/p62_hdr_probe.cpp). OpenEXR and NumPy are
test tools only. All 128 generated B44, B44A, DWAA and DWAB images produced
thumbnails. Display buffers differed from independently converted reference
pixels by at most one 8-bit level per channel. Separate checks verified
multipart selection with different data windows, deep scanlines and tiles
with five unsorted samples per pixel, and AP0 and AP1 conversion against a
matrix derived from the chromaticities and Bradford adaptation.

## Performance

Four alternating pairs of runs used the same C++ probe on data already
in memory. Times are medians of the per-pass sums on files processed by
both builds. They exclude file loading, output hashing, GUI and Explorer.
All 502 previously successful image and thumbnail fingerprints matched
across all eight runs. These figures describe this sample set and host.

| Format | Opened with thumbnail | Compared | Display ms, 0.2.1 → 0.2.2 | Time saved | Thumbnail ms, 0.2.1 → 0.2.2 | Time saved |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| EXR | 230/252 | 173 | 1454.72 → 584.44 | 59.8% | 985.24 → 633.85 | 35.7% |
| Radiance | 115/115 | 115 | 975.58 → 238.45 | 75.6% | 331.96 → 166.60 | 49.8% |
| DPX | 109/113 | 109 | 203.44 → 66.28 | 67.4% | 223.16 → 116.68 | 47.7% |
| Cineon | 105/108 | 105 | 315.10 → 47.92 | 84.8% | 298.61 → 93.58 | 68.7% |

Independent EXR strips can run concurrently. Thumbnails use fewer workers,
prefer suitable mip levels and skip unnecessary DWA transforms. RGBE and
film readers reuse transfer tables and unpack common layouts directly.

## Regression

* All 158 local CTest cases passed. ASan and UBSan exercised the updated
  readers on 588 corpus files and 128 generated EXR files.
* All 2,736 compatibility outcomes matched, including expected failures.
  The run produced 2,688 displays and 2,686 thumbnails. The separate
  professional set produced 1,038 displays and 1,039 thumbnails on 1,071
  files. All 514 document and sprite results matched the previous release.
* The vector and animation replay matched 1,689 outcomes across 76,479
  frames. Pixel checks covered 17,403 frames from 300 WebP animations
  plus 337 YTLR frames. HEIF checks included six sequences.
* All 454 camera inputs retained their sensor, display and thumbnail
  outcomes. The separate sensor run checked 100 X3F and two SRF files.
  JPEG checks covered 400 header-gap variants and 144 coding groups.
  TIFF checks matched 3,412 generated cases and rejected 237 malformed inputs.
