# Native formats and playback in 0.1.2

## Scope

Production code is project C++23. The offline fixtures use independent encoders, decoders and array comparisons. They are excluded from the portable build, Setup and Explorer provider.

- For WebP animations above 128 MiB of decoded rectangles the viewer retains compressed input and frame locations. It composites one rectangle at a time, with at most one additional rectangle being decoded in the background. Frame disposal and blending occur in presentation order. The eager decode API retains its original budget. The shell only decodes the first frame.
- Predictive AVIF now retains tile-specific contexts, segment maps, reference deltas and global motion. The global motion candidate is evaluated at the current block center. The chroma difference mask uses the same warped luma predictors as the visible picture. Film grain is applied to presentation copies. Predictive resizing, prediction-forcing segments, complex edits and unrestricted layer graphs are still outside the tested scope.
- JPEG XR supports selected tiled layouts and both separate and interleaved 8-bit alpha, including orientation and window cropping. Interleaved planes must use the same bands. Cross-tile overlap, subsampled color and higher bit depths remain unsupported.
- SVG and SVGZ accept a subset of embedded PNG and JPEG, local linear and centered radial gradients, simple Latin lettering, selected CSS rotation and SMIL motion and attribute changes. The animation clock uses 40 ms steps. This is a bounded image reader with no script execution, external fetches or general font and web layout engine.
- The viewer reads Sony DSC-F828 SRF and selected Sigma X3F sensor data. For Quattro, lower-resolution red and green planes are interpolated. The display white estimate and color transforms are approximate, especially for strongly colored scenes. Embedded JPEG and RGB can supply shell thumbnails. Some old cameras provide previews below the requested size. The shell keeps those at native size. A seekable X3F input with suitable previews can skip the sensor payload.
- The installer now knows 83 extensions. Setup retains previous registration choices, including configurations saved by 0.1.1.

## Test inputs and results

[WebP manifest](../tests/p52_webp.csv) lists 300 distinct public animations. The files include 290 Noto samples, nine GIPHY samples and one additional Google sample. The 0.1.1 viewer rejected two timelines due to the cumulative rectangle budget. All 300 opened, played and supplied a thumbnail in this revision, totaling 17,403 first-loop frames. The decoded BGRA pixels, frame delays and loop counts matched an independent reference for all 300 animations.

The [YTLR manual page](https://ytlr-cert.appspot.com/2019/manual/webp_animated.html) uses [13 additional files](../tests/p52_ytlr.csv). Seven are animations, six are still covers. The old viewer rejected animated_webp_720.webp. All 13 now open and supply thumbnails. All 337 animation frames matched an independent decoder in BGRA and delay. The 1280 × 720 animation has 48 frames.

The [RAW manifest](../tests/p52_sensors.csv) pins URLs, sizes and SHA-256 digests. It includes 100 distinct X3F files and two distinct SRF files. The SRF count is below the requested 100. Duplicate mirrors and JPEG conversions were excluded. The independent sensor comparison covered both Sony files and 18 X3F files. Four Quattro images use a different representation for interpolated samples and focus-point correction. Only the 14 matching X3F arrays and both SRF arrays are counted as exact.

Additional playback checks cover nine public AVIF tracks, 300 generated sequences and [nine 256 × 256 sequences](../tests/p52_predictive.py) with 45 frames covering multiple tiles, grain, global motion and adaptive quantization. The JPEG XR set contains 700 previous tests and [200 alpha images](../tests/p52_jxr.py). The 2,100-case generated raster suite covers image decoding and 13 and 256 pixel thumbnails. The supplied SVG samples were tested separately and are excluded from the public repository.

## Repeating the new checks

Build compatibility_probe and webp_playback_probe in a release configuration. The YTLR pixel comparison runs on Linux with Pillow as a test reference. The sensor script checks cached files named by SHA-256 plus extension or downloads and discards one uncached file at a time. The predictive and JPEG XR tests use the same probes as the [prior format suite](P5_1_NATIVE_FORMATS.md).

```sh
python tests/p52_webp.py build cache/webp --fetch
python tests/p52_webp.py build cache/ytlr --ytlr --fetch
python tests/p52_ytlr_pixels.py build/webp_playback_probe cache/ytlr
python tests/p52_ytlr_pixels.py build/webp_playback_probe cache/webp --webp
python tests/p52_sensors.py build/compatibility_probe --fetch
python tests/p52_predictive.py build/p51_animation_probe
python tests/p52_jxr.py build/p51_raster_probe
```

## Qualification and distribution

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.2) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/2cefc37e75a12d08ddfc37c179cfa35c78db14805a3718a14dd8adb6c0b7b609)

[Camera tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50365930395) · [Upgrade tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50365929532) · [Full qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50365929428) · [Audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50379142093) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50379362954)

The local native suite passed 155 of 155 tests. The compatibility replay matched the expected outcomes for 2,736 distinct files, including known rejections and partial decodes. It displayed 2,302 files and returned 2,294 thumbnails. The separate professional corpus displayed 963 of 1,071 files and returned 975 thumbnails, unchanged from 0.1.1. The earlier public format set returned both display and thumbnail for 256 of 273 files, with 17 expected rejections. The compatibility replay used revision b22904d. The final change only affected Sigma preview handling. All new RAW files were replayed on the qualified build.

On four X3F files, the median 256-pixel thumbnail decode time fell from 453.53 ms (b22904d) to 30.26 ms (a7892b9). Each executable ran five times on each file in interleaved order after warm-up. These timings measure the decoder on in-memory input. They exclude disk reads, Windows Explorer scheduling and its thumbnail cache.

The [release record](../tests/native_release_stage.json) includes the exact qualified revision, clean source tree, public asset hashes, per-format compatibility totals and test run identifiers.
