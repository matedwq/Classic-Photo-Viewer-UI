# JPEG XL in Classic Photo Viewer UI 0.0.6

Released 2026-12-17 · [Windows AMD64](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.6) · [Production tree](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/9ee844a4caf9aace3cb3d236475511a3abc036a6c349d4572ca3210cb5ba0fc7) · [Supported profiles](RELEASE_0.0.6_README.md#jpeg-xl-in-006)

## Implementation

The viewer and the optional Explorer extension share the same C++23 sources.
The production build uses neither libjxl nor a system codec. The [public
codec entry points](../src/jxl.hpp) support header inspection, display
frames and timed playback. The [reader](../src/jxl.cpp) assembles raw or
boxed data, checks the frame directory and applies orientation. [Entropy
decoding](../src/jxl_coding.cpp) covers hybrid integers, prefix coding, ANS,
context maps and backward copies. [Modular](../src/jxl_modular.cpp) supplies
prediction and transforms for both encoding modes. [VarDCT](../src/jxl_vardct.cpp)
reconstructs LF and HF groups with [block transforms](../src/jxl_transform.cpp)
and [display conversion](../src/jxl_display.cpp).

The implementation follows JPEG XL Parts 1 and 2. Numerical constants and
field semantics were cross-checked against [jxl-oxide](https://github.com/tirr-c/jxl-oxide/tree/672a9466247b5591097215ac64ecbe72c7ebc9a6/crates).
The release README carries the numerical table provenance and MIT notice.
The [test-only oracle](../tests/jxl_oracle.cpp) uses public libjxl APIs for
independent coding and decoding. The production CMake targets exclude the
test binary. Standard RGB and grayscale JPEG test inputs were generated with
[Pillow](../tests/jxl_make_jpeg.py).

## Acceptance results

[Full qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49959022208) used GitHub-hosted Ubuntu 24.04 and
Windows 2022. No attached Linux runner was required. A separate clean build verified the production
sources and payloads.

| Check | Result |
| --- | --- |
| Linux native | 144 passed |
| Windows native | 149 passed |
| JPEG XL | 75 files and 79 frames on each platform |
| JPEG XL instrumentation | ASan, UBSan and leak checks passed on the same corpus and truncation tests |
| AV1 and AVIF instrumentation | 54 passed |
| Thumbnail suites | 5 Linux, 5 instrumented Linux and 6 Windows passed |
| Installer | 34 cases passed, zero forced viewer shutdowns |
| Live upgrades | 0.0.5.1 through 0.0.5.4 to 0.0.6 passed |

The [fixture comparator](../tests/jxl_verify.cpp) checks every RGBA pixel,
frame dimensions, timing and finite loop termination. It requires exact
8-bit lossless channels and exact alpha. Other color samples tolerate one
8-bit level. For linear, PQ and HLG ramps, an independent formula maps
the reference samples to the SDR target. The 75 fixtures include 64 still
images varying encoding, precision, orientation, grayscale and alpha, two
three-frame animations, two progressive AC streams, four JPEG recompressions
and three transfer ramps. The independent hosted encoder and decoder were
libjxl 0.7.0. Local development also exercised 0.11.2.

The Windows probe opened a Unicode .JXL path by drop, compared the lossless
ramp, opened Properties and Checksums and returned to BMP. Setup was tested
with a Unicode path, selected extensions, thumbnail settings, repair and
removal. Existing file association choices survive upgrade. The release
retains the installed maintenance executable.

## Additional measurements

Local Linux checks used GCC 14.2 with -O2 and FFmpeg 7.1.6. A separate
247-file sweep compared RGB, with 143 exact results and 104 within one
level per channel. Three in-memory decodes of a synthetic testsrc2 frame
encoded with effort 7 and distance 1 took a median 562 ms at 1920 × 1080
and 2379 ms at 3840 × 2160. These are development measurements on one CPU,
excluding file reads and display. The thumbnail path resizes a bounded
decoded frame. It does not provide a reduced-resolution VarDCT pass.

## Publication

[Audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49968871816) · [Publisher](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49969101772) · [Hashes](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.0.6/SHA256SUMS.txt)

The branch main and tag 0.0.6 both resolved to 9ee844a4caf9aace3cb3d236475511a3abc036a6c349d4572ca3210cb5ba0fc7.
The tree contains 325 files. The five uploaded assets matched the
audited sizes and SHA-256 digests. The [machine-readable release record](../tests/native_release_stage.json)
lists the exact identities.
