# Native image decoding in 0.1.3

The viewer and Explorer thumbnail provider use the project's own C++23 decoders. Reference tools used for test fixtures and comparisons stay outside the released binaries.

## What changed

- AVIF playback now starts long animations after decoding the first displayed frame. When the timeline exceeds 4 Mi pixels of decoding work, the player retains compressed data and reference pictures and prefetches one frame. Small animations can still reuse decoded frames. Explorer reads a still image without running the timeline.
- AV1 adds support for frame IDs, error-resilient prediction, forced prediction segments, short reference signaling, reference scaling, selected super-resolution streams and separate frame header and tile groups. The layered still-image path accepts nested spatial operating points with a single temporal layer and supported integer size ratios. The player applies normal-rate edits, decoding dependencies before the requested range.
- JPEG XR adds unsigned 16-bit monochrome and RGB input with selected alpha layouts, co-sited 4:2:0 and 4:2:2, and overlap across soft tile boundaries. The display output is 8-bit. Suitable indexed streams can supply 1/16 or 1/4 resolution thumbnails from lower frequency bands.
- SVG and SVGZ add local instances with bounded recursion, shape clipping in user space, simple class and ID rules, focal radial gradients, repeat and reflect spread modes, alignment and improved opacity handling. The thumbnail renderer works at the requested size.
- Sony SRF and Sigma X3F can use a reduced camera preview to estimate a global linear color transform. The renderer checks the fit on a reserved quarter of its sampled regions and falls back to the previous transform if the fit fails. Full-size image detail comes from decoded sensor samples. The stacked sensor path also reduces per-pixel overhead. Explorer can use a small camera preview directly.

## Remaining limits

AVIS playback is bounded to 1,024 samples, 512 Mi pixels of total decoding work and 4 Mi pixels per predictive frame. Fragmented tracks, rate changes, multiple temporal layers and arbitrary layer graphs remain outside the supported profile. When possible, the viewer labels a poster or base layer fallback. The test set does not exhaust every spatial layout or prediction combination.

JPEG XR floating-point and CMYK data, arbitrary quantizer changes, nonzero chroma centering and mismatched interleaved bands remain unsupported. SVG implements a subset of CSS, text and animation. Filters, masks, external resources and scripts remain unavailable. Camera color and exposure are approximate.

## Regression results

- All 155 local CTest cases passed. The compatibility corpus matched all 2,736 expected results, including partial decodes and known unsupported inputs. There were 2,302 displayed images and 2,294 thumbnails. The professional set returned 963 images and 975 thumbnails across 1,071 files. A separate public set returned both image and thumbnail for 256 files with 17 expected rejections. Results across overlapping sets are reported separately.
- Nine public AVIF timelines played 124 frames. The generated suite covered 300 independent and predictive sequences and nine additional sequences with tiles, grain or adaptive quantization. The [new playback tests](../tests/p53_avif.py) verified 72 streaming frames at 768 × 480 with 40 ms delays and 15 frames across three error-resilient sequences. The 72-frame timeline exceeds the 0.1.2 eager decoding limit.
- JPEG XR passed 1,134 display and thumbnail cases. The [234 additional cases](../tests/p53_jxr.py) include 72 unsigned 16-bit inputs and 162 sampling, overlap and tile variants. The separate generated raster suite covered 2,100 cases at full size and two thumbnail sizes.
- Three supplied static SVG samples retained their earlier pixels. The supplied animated SVG showed visible changes at sampled times and returned to its initial image at 12 seconds. Private inputs are excluded from the repository.
- All [300 WebP animations](../tests/p52_webp.csv) opened and returned thumbnails. All 17,403 first-loop frames matched the independent reference in pixels and timing. The [13 YTLR files](../tests/p52_ytlr.csv) also opened and supplied thumbnails. Seven were animated with 337 matching frames.
- All 100 X3F and two SRF files in the [camera manifest](../tests/p52_sensors.csv) opened and supplied thumbnails. On the 20-file sensor subset the raw arrays remained unchanged from 0.1.2. Both SRF files and 14 of 18 X3F files matched the independent sensor reference exactly. Four Quattro files retain differences in interpolation and focus-point handling.

## Measured decoding time

Release builds of 0.1.2 and 0.1.3 ran in alternating order on the same Linux x64 host. Each sample had a warm-up and five measured trials per build. The table gives medians in milliseconds across all timed trials per group. The input was already in memory. Timings exclude disk reads, process launch, Explorer scheduling and its cache. Small differences can reflect host load. Numbers from one input should not be extrapolated to the whole format.

| Input | Files | Open 0.1.2 | Open 0.1.3 | Thumbnail 0.1.2 | Thumbnail 0.1.3 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Sony SRF | 2 | 73.19 | 75.59 | 12.40 | 13.14 |
| Sigma X3F | 6 | 566.64 | 415.18 | 13.70 | 15.96 |
| Supplied SVG wrappers | 3 | 15.71 | 6.93 | 12.72 | 8.70 |
| JPEG XR 2048 × 1536 | 1 | 198.63 | 187.72 | 79.00 | 84.19 |
| AVIF primary image | 1 | 13.41 | 13.17 | 12.10 | 12.15 |

The first-image and 256-pixel thumbnail columns use [compatibility_probe](../tests/compatibility_probe.cpp). The improvement is strongest for X3F display and SVG. SRF display took an extra 2.4 ms. Only SVG showed a clear thumbnail speedup in this sample. The JPEG XR thumbnail remained the slowest in this comparison.

The separate playback measurement used a 48-frame, 768 × 480, 25 fps monochrome sequence built like the long track in the [AVIF test](../tests/p53_avif.py). Timing starts with compressed data in memory and stops when the playback object has its first image. The median fell from 858.39 to 15.65 ms. Both runs returned the same frame count, total delay (1,920 ms) and rolling pixel checksum. With no display sleeps and including a checksum of each frame, median loop processing time fell from 937.54 to 708.12 ms. Peak process resident memory fell from 78.1 to 18.0 MiB. These numbers describe playback, separate from poster decoding above.

## Camera preview comparison

For 18 files with a JPEG guide, the test compared a 32 × 24 box-filtered camera preview and sensor render, excluding two cells on each side and using the closest quarter-turn orientation. The median of the per-file mean absolute RGB differences on a 0–255 scale fell from 24.24 to 10.31. Both SRF files and 14 of 16 X3F files improved. The two remaining differences were unchanged. This measures agreement with an in-camera rendition also used to estimate the transform. It cannot establish independent color accuracy. The two SRF files are a limited sample.

## Repeating the checks

The [previous suite](P5_2_NATIVE_FORMATS.md) describes the camera, WebP and AVIF probes. Build the test programs against the current C++ libraries. For the additional offline checks, use FFmpeg with libaom, the JPEG XR reference tools, NumPy, Pillow and tifffile. These tools are excluded from the viewer and thumbnail provider.

```sh
ctest --test-dir build --output-on-failure
python tests/p53_avif.py build/p51_animation_probe
python tests/p53_jxr.py build/p51_raster_probe
python tests/p52_sensors.py build/compatibility_probe --fetch
```

## Qualification and distribution

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.3) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/672e155e00863664dcf55fdf69dc0b551dc2b01463e585a155bf1622566d70d6)

[Camera tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50438825564) · [Upgrade tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50438825547) · [Full qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50438825584) · [Audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50446203654) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50446294893)

The [release record](../tests/native_release_stage.json) includes the qualified revision, clean source tree, public asset hashes, per-format compatibility totals and test run identifiers.
