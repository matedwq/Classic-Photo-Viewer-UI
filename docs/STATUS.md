# Текущее состояние проекта

**2026-12-09 — P2.4c.1 Native Classic TIFF Tiles, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4b.3 run 48362028698](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48362028698) SUCCESS, source 832f8dc1f5a26fac17142accf2c7dd7476030c2828e267c4897a7bef17e1c8f6. Windows/Linux 27/27; Predictor16/16 +8 invalid; 748 new TIFF exact (68+640+40), libtiff640 scanlines/40 raster,25 malformed DEFLATE, previous575/575, WIC6/6. Total1323 TIFF. Prior mandatory gates PASS, optional Pillow JPEG SKIP. EXE783360 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48362028698/artifacts/16314370359), [DEFLATE oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48362028698/artifacts/16313436104).

## Current work

P2.4c.1 classic TIFF TileWidth/Length/Offsets/ByteCounts, independent tiles, row-major plane-major indexing, full padded edge decoding then visible crop, shared strips/tiles color/compression/Predictor2 pipeline. Tile dimensions multiples of16; reject mixed strips/tiles, missing/invalid arrays and ranges. Per expanded block-group cap256MiB, DEFLATE64MiB per block, aggregate padded decode work512MiB (also applied to strips), max1048576 block entries. First IFD only. Mandatory Linux tile oracle284 analytical exact and independent libtiff decoded tile bytes,32 libtiff-encoded TIFFs,14 malformed. Includes two geometries, II/MM, all existing compression IDs, Predictor2, packed grayscale/palette/RGB/alpha/planar. Existing27 CTest and all1323 strip corpus gates remain mandatory. CI pending; next P2.4d BigTIFF, then JPEG compression/GUI/final qualification. No TIFF GUI yet; CMYK, orientation other than1, legacy LZW, Predictor3, compressed FillOrder2 and other previously deferred layouts remain open. No production external codec.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no external production codec. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.
