# P4.1.9 — Classic Photo Viewer UI 0.0.7.4 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.7.4) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/0f478285bab89d3e5a6eb5116e3ca08cc487ca652de3268c2811b0552120bccf) · [Windows upgrade](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50094640088) · [Full checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50094640034) · [Audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50110269649) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50110485724)

## Cyclic manual navigation

Previous on the first readable photo opens the last. Next on the last
photo opens the first. Toolbar buttons, Left and Right keys and Shift +
wheel all use the same bounded search. The wheel alone zooms. With no
readable alternative the viewer retains the current photo, zoom and rotation.
The slideshow timer is independent of these manual commands.

## JPEG display

Direct opening, including startup and drag-and-drop, can display
the complete groups of rows above a broken sequential scan. Chroma
interpolation stops at the last available row. In progressive images
the viewer needs a complete DC pass for every component before it can
display a partial result. It can keep that result if the next table,
scan header, entropy stream or restart marker ends prematurely.

The title marks these previews with **[Partial JPEG]**. Missing samples
cannot be reconstructed. Visible data may itself be corrupt. Folder
navigation, thumbnails and embedded decoders retain strict validation.
The original file stays unchanged.

## Properties and installation

Properties uses fixed-height rows and accumulates wheel deltas. The
current system setting controls the step. The Windows probe checks
both edges, partial detents, selection and control bounds.

Setup contains a 438,784-byte native removal tool and
no longer installs another copy of the 5,801,984-byte Setup.
A validated installation record moves from the old file to the
machine registry. Removal deletes the record. Setup restores missing
components on update. There is no separate repair action.

When upgrading or uninstalling, cleanup matches legacy temporary files
against known provider hashes. Unrelated files stay in place. A mapped
provider that cannot be removed immediately can be moved to a unique
protected path, retried and scheduled for deletion at restart. An
exclusive lock blocking the move forces rollback. The Windows checks
cover unloading a real mapping and inspecting queued cleanup paths.
The runner did not reboot.

## Verification

- Linux passed all 150 CTest cases. Baseline, progressive and full JPEG
  tests also passed with AddressSanitizer and UndefinedBehaviorSanitizer.
- The 29 previously supplied JPEG files and their 87 thumbnails were
  byte-identical to the 0.0.7.3 outputs. All 145 simulated interruptions
  displayed labeled previews. These used prefixes of 25%, 50%, 75%, 99%
  and the entire file except EOI. The original files were excluded from Git.
- Generated sequential JPEG tests used 444 × 360, 1080 × 607, 1515 × 1228,
  1920 × 1080 and 2048 × 1152. The additional 18 inline previews did
  not include original file streams for individual verification.
- Windows passed 16 focused tests, including 35 installation
  scenarios. The machine test upgraded the published 0.0.7.3 package.
  The UI probe verified the partial-image warning, decoded height, source
  integrity, strict navigation, dialogs and eight client captures.

## Stable verification

An earlier run exposed a width mismatch on a 28-row AVIF properties
table. The final build sets the row height before measuring the client
area. All 25 image dialogs passed both the replay and the full run.
The focused test reran after a transient access error while polling a
temporary setup file. The full run passed on the first attempt at this
revision, including 151 native Windows tests, six thumbnail tests and
35 installer scenarios. The Linux jobs passed 146 native tests, 54
instrumented AV1/AVIF tests and two sets of five thumbnail tests.

[Release evidence](../tests/native_release_stage.json) lists the
336 production files by manifest hash and all five asset hashes.
