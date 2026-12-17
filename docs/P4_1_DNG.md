# Digital Negative in Classic Photo Viewer UI 0.0.7

[Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.7) · [Production source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/7171f92059e5a08780ec14289a8cc4990eaf1434c2eb94f78ea84ce00cb775b6) · [Supported profiles and limits](RELEASE_0.0.7_README.md#digital-negative-dng-in-007)

## Implementation

The [DNG reader](../src/dng.cpp) recognizes the DNGVersion tag, walks
bounded TIFF directories and selects the full sensor raster. The
[SOF3 decoder](../src/raw_jpeg.cpp) handles lossless predictors and
interleaved samples. The [RAW renderer](../src/raw.cpp) uses three sensor
rows for bilinear Bayer interpolation. It applies the active-area phase,
black and white levels, white balance and camera matrices, then outputs
oriented 8-bit sRGB. LinearRaw can also hold monochrome or three-channel
data. Unspecified optional BaselineExposure encoded as 0/0 defaults to
zero EV. Invalid denominators in required calibration data are rejected.

[Explorer thumbnails](../src/thumbnail_decode.cpp) may use a validated JPEG
preview. Without an adequate preview, the sensor image must fit the shell
limits. The viewer always uses the sensor path. File associations remain
opt-in for the new extension during upgrade. The maintenance executable
remains installed for repair and removal.

## Independent comparisons

The [test reader](../tests/dng_reference.py) pins three public inputs by
revision and SHA-256. LibRaw via rawpy, Pillow, tifffile and NumPy run
only in qualification. No test photos or external codecs ship with the
application. The [sensor comparator](../tests/dng_compare.cpp) checks
every channel. The [display reference](../tests/dng_display.py) computes
the Bayer render independently from LibRaw samples and metadata.

| Input | Comparison | Result |
| --- | --- | --- |
| 14-bit packed Bayer color chart | 2,231,616 samples | Exact |
| 12-bit iPhone 12 Pro LinearRaw with lossless JPEG tiles | 36,578,304 samples after linearization | Exact |
| 8-bit Canon EOS 6D lossy DNG, before polynomial mapping | 2,996,352 channels vs Pillow | Mean absolute error 0.0215, peak 3 of 255 |
| Same lossy DNG after mapping | 16-bit values vs LibRaw | Mean absolute error 1.89, peak 1,523 of 65,535 |
| Bayer chart after crop and color conversion | 1,734 × 1,156 RGB vs NumPy | Mean absolute error 0.0167, peak 1 of 255 |

The JPEG differences are amplified by the nonlinear map. The rendered
chart check targets the documented display pipeline. Camera-specific
creative processing and proprietary source formats are outside P4.1.

## Qualification and measurements

[Independent run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49975578533) · [Windows integration](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49975578720) · [Full qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49975579510)

- [Native tests](../tests/dng_tests.cpp) cover 1,600 combinations of Bayer
  phase, depth, byte order, orientation and compression. Additional cases
  cover SOF3 predictors, crop, calibration, rotated corner positions,
  preview choice, signature dispatch, metadata, truncation and invalid tags.
- Hosted Ubuntu 24.04 passed 145 native tests and 5 thumbnail tests.
  DNG synthetic and real cases passed ASan, UBSan and leak detection.
  The instrumented AV1/AVIF and thumbnail suites passed 54 and 5 tests.
- Hosted Windows 2022 passed 150 native and 6 thumbnail tests.
  The 34 installer cases and upgrades from 0.0.5.1 through 0.0.5.4 and
  0.0.6 passed. The UI probe opened a Unicode .DNG path by drag and drop,
  checked pixels, inspected properties and checksums and returned to BMP.
- In ten measured launches per version on the same Windows runner, the
  median was 54.39 ms for 0.0.7 and 54.67 ms for 0.0.6 after warm-up.
  These timings cover the focused viewer builds and are within run-to-run
  variation.
- The local Linux GCC 14.2 -O2 renderer measured 173 ms at 3840 × 2160 and
  513 ms at 6000 × 4000, median of three synthetic 14-bit Bayer runs.
  These measurements exclude file access, unpacking and screen drawing.

[Release audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49985881324) · [Publisher](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49986007688) · [SHA-256](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.0.7/SHA256SUMS.txt)

The clean main branch and 0.0.7 tag resolved to 7171f92059e5a08780ec14289a8cc4990eaf1434c2eb94f78ea84ce00cb775b6.
All 331 production paths and the five release asset sizes and hashes
were checked. [Release record](../tests/native_release_stage.json).
