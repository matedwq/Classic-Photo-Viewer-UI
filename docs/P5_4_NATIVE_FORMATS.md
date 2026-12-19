# Classic Photo Viewer UI 0.1.4 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.4) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/4074c6042618632092a03e86c266ecab9973ac92078ba46bc87b5452a42457a7)

## Compatibility changes

- Standalone JPEG now tolerates up to 64 KiB of intervening data between header segments before the first scan. Embedded streams retain strict parsing. A synthetic baseline 1024 × 768, 8-bit, 4:2:0 JPEG reproduced a two-byte gap after COM before DQT at offset 91. The previous release rejected both operations. The new viewer and 256-pixel thumbnail decoder accepted it. Four padding patterns on 100 JPEGs gave 400 pixel-exact comparisons to unmodified inputs for both operations. The original confidential image was never collected.
- AV1 supports more timing and operating-point headers, selected single-point decoder models, temporal IDs and positive AVIS media edit rates from 1/16 to 16. Arbitrary layer graphs, fragmented tracks, reverse edits and layered decoder models remain unsupported. Limits include 1,024 samples and 4 Mi pixels per predictive frame.
- JPEG XR adds selected fixed-point, half and single precision gray, RGB and alpha layouts. Linear samples render to 8-bit sRGB. The decoder handles shifted chroma and separate band counts on interleaved planes. CMYK and arbitrary quantizer changes are still outside the supported set.
- SVG and SVGZ add local alpha and luminance masks, offsets, flood, merge, color matrices, selected composites, approximate Gaussian blur and drop shadows at the requested resolution. Complex CSS, filter regions, object bounds and color interpolation can differ from browser rendering. Scripts and external references remain disabled.
- Sony SRF and Sigma X3F still use sensor data for full-size detail. When a camera rendition is present, the viewer accepts a monotone tone correction only when it improves the fit on held-out samples. The median per-image mean absolute RGB difference to the camera preview fell from 10.31 to 7.78 on a 0–255 scale across 2 SRF and 16 X3F images. Nine improved and nine were unchanged. This comparison uses the same camera previews that guide rendering. Independent color accuracy remains unverified.

## Regression coverage

The viewer and thumbnail DLL use project C++23 decoders. Independent tools are used offline for testing. The following sets overlap and include expected rejections.

- 156 local CTest tests passed. All 2,736 [compatibility cases](../tests/compatibility_corpus.jsonl) matched their expected results, including updated AVIF expectations. There were 2,302 displayed images including eight previews, and 2,294 thumbnails. The two remaining JPEG display rejections were a malformed AC run and the progressive memory budget.
- The 1,071 professional cases yielded 963 displayed images and 975 thumbnails. The separate public format replay had 256 successes for both operations and 17 expected rejections.
- All 100 X3F and two SRF files in the [camera set](../tests/p52_sensors.csv) opened and returned thumbnails.
- All 300 animated WebP files opened and returned thumbnails. Pixel and timing comparisons passed for all 17,403 frames. All 13 YTLR inputs opened and returned thumbnails, with 337 frames checked across the seven animations.
- Nine public AVIF animations played through 124 frames. Additional tests covered independent and predictive AVIS, frame IDs, temporal IDs, edit rates and streaming playback.
- 1,200 JPEG XR cases passed, including [66 additional linear profiles and sample combinations](../tests/p54_jxr.py). A separate 2,100-case raster suite checked full images and 13- and 256-pixel thumbnails.

## Timings

Median milliseconds per operation in Linux x64 release builds. The two builds alternated order over 12 measured trials per file after warm-up. Inputs were already in memory. The [native probe](../tests/compatibility_probe.cpp) excludes file reads, process startup, Explorer scheduling and shell caching. Small differences can reflect system load. These samples do not represent every file in each format.

| Format | Files | Open 0.1.3 | Open 0.1.4 | Thumbnail 0.1.3 | Thumbnail 0.1.4 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG | 15 | 6.69 | 6.65 | 3.69 | 3.72 |
| Sony SRF | 2 | 71.09 | 71.71 | 12.57 | 6.48 |
| Sigma X3F | 6 | 371.39 | 388.69 | 14.33 | 10.13 |
| SVG wrappers | 3 | 7.34 | 6.64 | 8.09 | 7.83 |
| JPEG XR 2048 × 1536 | 1 | 191.44 | 177.60 | 77.18 | 76.58 |
| JPEG XR 4096 × 3072 | 1 | 768.69 | 710.81 | 24.02 | 23.01 |
| AVIF primary | 9 | 1.85 | 1.87 | 1.76 | 1.76 |

A separate 48-frame AVIF test gave the same output checksum. First-frame time changed from 16.85 to 14.47 ms. One loop including the checksum changed from 753.38 to 702.96 ms.

## Release checks

[Camera and professional formats](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50454529607) · [Upgrade and Properties](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50454529510) · [Full qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50454529596) · [Audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50461728262) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50461822205)

The [release record](../tests/native_release_stage.json) contains per-format counts, timings, source identifiers and the hashes of all five downloads.
