# P8 · Classic Photo Viewer UI 0.0.5.3

The approved layout is variant 2 with the single divider from variant 3.
All four pages share a 476 × 260 logical client area at 96 DPI, Segoe UI
9 pt, a 10-unit inset, a bold heading, 124 × 25 text buttons and a title
icon. Setup retains the administrator prompt, the chosen folder and the
optional thumbnail provider. The native list has aligned extension and
description columns with a live selection count. Update keeps the editable
selection of a read-only address and a separate, keyboard-accessible copy
glyph. Download, verification and explicit Reload retain the same protocol.

## Scaling and artwork

Request per-monitor v2 before creating windows. Fall back to system DPI
when the API is unavailable. Refresh layout after default dialog handling
on a monitor change. Rebuild fonts from 9 pt and fixed logical coordinates
so repeated scaling never compounds rounding. Recompute the inspection
tables and regenerate their geometric title symbols at the new DPI.

The original toolbar includes two raster designs (96 and 120 DPI) and the
ICO includes a 256-pixel image. Redrawing those detailed assets as vectors
would change the approved appearance. Preserve both source blobs. Render
the divider, overlapping copy sheets and progress marks with native GDI.
For toolbar enlargement, interpolate from the original composite with
clamped cubic weights and cache one tile per button plus the panel.
Photo pixels do not use this filter. No external icon pack or SVG runtime.

## Verification

* The portable artwork test uses the embedded PNGs, four visual states,
  seven controls and twelve scales from 100% to 500%. It compares every
  cropped control with the corresponding rectangle in a complete render,
  checks native pixel identity and checks placement for 3840 × 2160,
  7680 × 4320 and 15360 × 8640.
* The Windows probes exercise the production controls at nine explicit DPI
  values and then restore the original DPI. They check font sizes, common
  buttons, clipping, overlap, the divider, modal behavior, clipboard and
  update states. The wizard covers selection changes, Back and cancellation.
* The machine test checks the published 0.0.5.1 migration, the 0.0.5.2
  all-users upgrade and a clean 0.0.5.3 installation on an isolated VM.
* Synthetic DPI and viewport tests do not reproduce physical monitor
  changes. On Windows 10 and 11, move the viewer and each modal dialog
  between displays while open, check fullscreen and restored size, and
  verify title icons, text, the file list and keyboard focus.

## Full qualification finding

The hosted Linux worker also ran the optional Pillow JPEG comparison.
A 1 × 19 4:2:0 input reproduced the same error with the previous stable
decoder. The full-resolution YCbCr path now replicates subsampled chroma
pairs when a row has only one or two samples. The original JPEG tolerances
remain in force. Cases at widths 2, 3, 4 and 5 exercise the boundary.
Reduced decoding, TIFF, CMYK and the normal-width path are unchanged.

## Published evidence — 2026-12-16

[Stable release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.5.3) · [Focused Windows run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49814543608) · [Full verification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49814543135) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49831796994)

- Qualified revision `a6e0ad897613e8be4d3750183efe3f0b8c27d5d93703f0a0f49705807a12598f`
- Main and tag at publication `cf36f5484b46c465601ccc0d5700c45ec8ee34e2fd27e3daaef82d10a76ef22f`
- Clean tree `da448b8d900f62936d1214c3ad88811654e48fc4cafa1e15ac0dfb8b8993b2e4` with 305 files
- Source manifest SHA-256 `dde84357da8ad5ec61efcccbd9ed4d8dc6d6abda080c89c2e0ae0b086af56615`
- Linux passed 141 native tests, 54 instrumented AV1/AVIF tests and two sets of five thumbnail tests.
- Windows passed 143 native tests and six thumbnail tests. The 34 installer scenarios required zero forced viewer closures. Upgrades from both 0.0.5.1 and 0.0.5.2 passed.
- The 1 × 19 case passed against both Pillow (mean error 0.10526) and WIC (0.05263). The complete comparisons passed 16/16 and 12/12 respectively.
- Hosted Ubuntu 24.04 completed all checks after the original self-hosted run stalled and the next one stopped without a retrievable log. The subsequent hosted run exposed the JPEG finding above. Only the final successful revision supplied the release files.
- All five published asset digests and lengths match the verified plan. Physical mixed-DPI display checks remain separate from simulated coverage.
