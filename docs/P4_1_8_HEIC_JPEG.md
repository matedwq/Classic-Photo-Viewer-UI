# P4.1.8 — HEIC and JPEG in 0.0.7.3 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.7.3) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/063c6744697f543a6de47573b74fbfac414fbeed059bd04efa01a7724809ffe5) · [Full checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50044946731) · [Windows upgrade](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50044946743) · [Audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50057946290) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50058161447)

## Behavior

HEVC coefficient processing reuses eight scan orders. Independent grid
tiles and color conversion can share up to six execution threads in the
viewer. The Explorer provider can borrow a free second slot while keeping
its per-host limit. Suitable embedded thumbnails still take priority.
Apple gain-map grids remain validated. The viewer displays the SDR base.

An empty Huffman table definition before progressive JPEG DC refinement
can be skipped when that scan reads raw bits. Scans that need a missing
table still fail. The maximized window and toolbar repaint before the
first image read to clear the original toolbar position.

## Local measurements

With three 2268 × 4032 HEIC files on the same Linux machine, warm median
full-image decode times per file fell from 1,220–1,352 ms in 0.0.7.2 to
346–356 ms. Nine thumbnail runs at requested sizes of 96, 256 and 512 px
took 620–771 ms compared with 1,267–1,578 ms. These measurements exclude
Explorer caching and Windows startup. All three full outputs and all nine
thumbnail outputs matched the prior version byte for byte.

The local JPEG set passed 29 full decodes and 87 thumbnail decodes.
Four synthetic HEVC wavefront streams covered 8- and 10-bit samples.
Private images are excluded from source and release assets.

## Release checks

Linux passed 146 native tests, 54 instrumented AV1/AVIF cases, five
thumbnail tests and five instrumented thumbnail tests. Windows passed
151 native tests, six thumbnail tests and 34 installer scenarios. The
0.0.7.2 upgrade preserved the custom folder, format choices and thumbnail
component. The qualified production tree contains 334 files.

[Release evidence](../tests/native_release_stage.json) records the qualified
revision, source tree, release commit and SHA-256 values for all five assets.
