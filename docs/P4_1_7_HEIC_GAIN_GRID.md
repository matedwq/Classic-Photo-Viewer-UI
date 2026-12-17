# P4.1.7 — HEIC auxiliary grids in 0.0.7.2 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.7.2) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/b228e9570fccd03c9249303af35839e7caf29359efcbfc5be60412f48338c528) · [Full checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50006109745) · [Windows upgrade](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50006109851) · [Audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50023212578) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50026016797)

## Compatibility change

Version 0.0.7.1 expected a direct monochrome HEVC image for the Apple
HDR gain map. A second grid attached to the master through an auxiliary
reference caused rejection before the viewer could display the photograph.

The viewer now accepts a flat grid under the recognized Apple gain-map
identifier. The ordinary grid checks verify the descriptor, dimensions,
tile coverage, work limits and dependencies. The HEVC configurations
must declare consistent monochrome 8-bit or 10-bit tiles. Any declared
pixel depths must agree. Only the verified gain reference is removed
from the SDR view of the graph. Straight alpha remains separate.

The viewer displays the base SDR image with the existing color conversion.
It does not decode the enhancement pixels, verify their entire compressed
stream or reconstruct HDR highlights. Unknown auxiliary types, nested grids,
shared derived parents and premultiplied alpha remain unsupported.

## Local validation

- Eight originals passed native decoding, image property inspection and the
  HEIC decoder run under AddressSanitizer and UndefinedBehaviorSanitizer.
  The thumbnail path produced 24 results at target edges 96, 256 and 512.
- Three previously failing photos each displayed at 2268 × 4032 with a
  separate 1134 × 2016 gain map arranged in three columns and four rows.
  All 120 primary tiles matched FFmpeg YUV samples exactly. Comparison with
  an independent RGB conversion using Little CMS for ICC processing found
  a maximum channel difference of one code value out of 255.
- The previous five images retained byte-identical BGRA output and all
  240 primary tiles matched the earlier independent YUV references.
- The originals stayed local. CI uses synthetic fixtures.

## Release checks

- Four HEVC cases cover wavefront row decoding, scaling lists and 8/10-bit
  images. Adding the synthetic gain grid preserved every SDR pixel.
  The graph tests rejected 16 invalid or unsupported cases.
- Linux passed 146 native tests, 54 instrumented AV1/AVIF tests, five
  thumbnail tests and five instrumented thumbnail tests. The HEIC cases
  also passed with ASan and UBSan.
- Windows x64 passed 151 native tests, six thumbnail tests and 34 installer
  scenarios. The all-users upgrade from 0.0.7.1 kept the custom Unicode
  path, selected extensions and thumbnail provider.
- The clean production tree contains 333 files. The release audit and
  publication agree on the source tree, commit and all five downloads.
  [Release evidence](../tests/native_release_stage.json) records their SHA-256 values.
