# P4.1.9 — Classic Photo Viewer UI 0.0.7.4

[Source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/b2950c904e6a152209adcb3283c7a092fddd44aab853b5dd0e663d04c7c0aa5b) · [Windows checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50061667247) · [Windows x64 test build](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50061667247/artifacts/17121462768) · [User guide](RELEASE_0.0.7.4_README.md)

This is a development build. The latest stable version is 0.0.7.3.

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

## Windows SHA-256

| Component | Bytes | SHA-256 |
| --- | ---: | --- |
| Viewer | 3010560 | `5c12241e591be6074bef3a56574b282472aa747664ba21fcc653a248b22ec00b` |
| Setup | 5801984 | `1f248bddf5b6488b4c9eb5532cc95081fdc7914c02ed59a14910ade71ed1d764` |
| Removal tool | 438784 | `f69c0cd6315dbfb60b57424d475a0e274626bc0e485e9f5984cc6bbef891855a` |
| Thumbnail provider | 1351168 | `b55c7397f9f5e214126f3241c725b8dfe80d336ba7c5f47231b7ead4de04fd54` |
