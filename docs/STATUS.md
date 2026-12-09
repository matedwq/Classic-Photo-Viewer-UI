# Текущее состояние проекта

**2026-12-09 — P2.4b.3 Native TIFF DEFLATE & Predictor2, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4b.2 run 48360662362](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48360662362) SUCCESS, source 5b579c281c20cfe1599e869d301681bd6e21991355f34278eb47e46c226b8a3f. Windows/Linux 26/26, LZW14/14 streams and2363 malformed/truncated; LZW170/170 TIFF (34+128+8), libtiff128 scanlines/8 raster,17 invalid, previous405/405, WIC6/6. All mandatory prior gates PASS, optional Pillow JPEG SKIP. EXE783360 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48360662362/artifacts/16311279535), [LZW oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48360662362/artifacts/16312303768).

## Current work

P2.4b.3 reuses native RFC1950 zlib/DEFLATE decoder for TIFF compression8/32946; exact strip output/checksum, 64MiB expanded single DEFLATE strip (existing pack::limit), 256MiB input/output and strip-group caps unchanged. Predictor2 horizontal differencing reversed per row and per sample at unsigned 8/16-bit source precision, II/MM, chunky/planar, LZW/DEFLATE. Predictor3, packed Predictor2, compressed FillOrder2 for LZW/DEFLATE, raw DEFLATE and legacy bit-reversed LZW deferred. New 27th CTest predictor16/16 and8 malformed; mandatory Linux 68 color +640 alpha/planar (5 modes) analytical with zlib/libtiff,640 libtiff scanlines and40 opaque raster; 40 libtiff-encoded TIFF; malformed zlib envelope/size/predictor/truncations and 64MiB cap; previous575 gates preserved. CI pending. Next P2.4c tiles, then BigTIFF/JPEG compression/GUI/final qualification. No production external codec and no TIFF GUI yet. CMYK/other outstanding layouts unchanged.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no external production codec. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.
