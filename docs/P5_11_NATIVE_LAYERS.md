# Classic Photo Viewer UI 0.2.1 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.2.1) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/d3bf74126a5b468071174f2cbad9bb656477f3c9b0fc2a132f77311d59daf077)

[Full regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50609124997) · [Windows installation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50609124959) · [RAW and professional formats](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50609124961) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50617195435) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50617339438)

## Project images and sprites

The [release README](RELEASE_0.2.1_README.md) describes the rendering limits.
The viewer, installer and Explorer provider now recognise 112 extensions.
The ten additions are XCF, KRA, ORA, CLIP, PSPIMAGE, PSP, ASE, ASEPRITE,
AFPHOTO and PDN. The existing PSD and PSB handlers can now assemble raster
layers and selected solid fills. All production readers are project C++23.
No editor, system image codec, database engine or external parser is required.

## Document qualification

[514 distinct samples](../tests/p61_layers_corpus.jsonl) from 55 public
repositories are pinned by URL and SHA-256. No project media is redistributed.
The [offline C++ probe](../tests/p61_layers_probe.cpp) receives one local
file path per line, renders the first image, steps all timed sprite frames
and requests a 256 px thumbnail through the seekable stream interface.
Full means a document-size result, including saved merged images. Preview
means an explicitly labelled embedded picture. Neither is a claim of pixel
equivalence to a particular editor. Timings are from a warm Linux x64 run.

| Extension | Inputs | Full | Preview | Thumbnail | Median successful thumbnail, µs |
| --- | ---: | ---: | ---: | ---: | ---: |
| .afphoto | 2 | 0 | 2 | 2 | 3490 |
| .ase | 28 | 28 | 0 | 28 | 18 |
| .aseprite | 100 | 99 | 0 | 99 | 18 |
| .clip | 12 | 0 | 12 | 12 | 6814 |
| .kra | 59 | 58 | 1 | 59 | 670 |
| .ora | 29 | 28 | 1 | 29 | 32 |
| .pdn | 14 | 14 | 0 | 14 | 198.5 |
| .psb | 55 | 52 | 0 | 52 | 265 |
| .psd | 100 | 96 | 0 | 96 | 20.5 |
| .psp | 5 | 0 | 5 | 5 | 1065 |
| .pspimage | 10 | 10 | 0 | 10 | 2379.5 |
| .xcf | 100 | 100 | 0 | 100 | 429 |
| all | 514 | 485 | 21 | 506 | 132.5 |

51 animated projects played through 753 frames. One Aseprite negative
declares zero frames. Five Photoshop negatives use duotone or multichannel
colour and two have missing or truncated data. The 21 previews include
12 CLIP, two Affinity Photo, five PSP, a masked Krita project and a MyPaint
OpenRaster project using spectral mixing. These paths require an embedded
picture. Aseprite playback ignores tags. Colour, masks, groups, special
effects and blending may differ from the authoring application.

## Performance against 0.2.0

The same probe and release flags ran six alternating pairs on input already
in memory. Values are medians of per-pass totals over files successfully
processed by both builds. The comparison excludes file loading, output
hashing and GUI or Explorer overhead. All previously successful Photoshop
results retained their pixel fingerprints across all twelve runs.

| Operation | Inputs | 0.2.0, ms | 0.2.1, ms | Time reduction |
| --- | ---: | ---: | ---: | ---: |
| PSD and PSB display | 142 | 66.40 | 25.08 | 62.2% |
| PSD and PSB thumbnail | 145 | 33.58 | 25.20 | 25.0% |

Photoshop reuses PackBits row storage and horizontal sample indices and
specialises the 8-bit RGB path. The new layer paths brought display
coverage to 148 of 155 files and thumbnails to 148. The eight ZIP projects
served by selective reads needed 249,563 of 7,642,946 bytes in total.
The stream reader validates the directory, selected entries and CRCs.
XCF decompresses tiles on demand for the scaled grid. Aseprite reuses
linked image data and caches decompressed embedded tilesets.

## Regression

* Local CTest passed 158 of 158, including new layer-only PSD and PSB
  cases, saved composite preference, a Krita tile and truncated negatives.
  ASan and UBSan exercised the new readers and all 514 project inputs.
* The 2,736 compatibility outcomes matched the baseline, with 2,688
  displays and 2,686 thumbnails. The separate 1,071 professional inputs
  produced 981 displays and 982 thumbnails. Among 19 changed outcomes,
  18 formerly rejected documents opened and seven gained thumbnails.
  One pattern fill still fails with a more specific error. We verified
  the file digests, document dimensions, output buffers and previous
  thumbnail fingerprints before updating the regression manifest.
  The counts include known unsupported inputs and expected failures.
* The vector and animation replay matched all 1,689 previous outcomes
  across 76,479 frames. WebP checks compared 17,403 frames from 300
  animations plus 337 YTLR frames. HEIF checks included six sequences.
* The 454 camera files retained their recorded sensor, viewer and thumbnail
  outcomes. The separate sensor run covered another 100 X3F and two SRF
  cases. JPEG checks covered 400 header-gap variations and 144 coding
  groups. TIFF dispatch matched 3,412 generated cases and rejected 237
  malformed inputs.
