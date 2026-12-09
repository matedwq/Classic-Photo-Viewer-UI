# Текущее состояние проекта

**2026-12-09 — P2.4b.2 Native TIFF LZW, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4b.1 run 48359265819](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48359265819) SUCCESS, source d0f08054c1aba7c5caa9949e6c64651ef6b98f7f42263ae3ca98e1e2b43ba4cd. Windows/Linux 25/25, PackBits256/256 exact and24 malformed; compressed TIFF188/188 (52+128+8), libtiff128 scanlines/8 raster, 17 invalid; previous uncompressed217/217, WIC6/6, all mandatory prior gates PASS. Optional Pillow JPEG SKIP. EXE783360 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48359265819/artifacts/16312172711), [PackBits oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48359265819/artifacts/16310758721). Documentation-only 1df2fcb records approved stable release checkpoint after P2.4.

## Current work

P2.4b.2 native TIFF LZW Compression5, MSB-first 9–12-bit early-change, Clear/EOI, KwKwK, bounded dictionary and output, exact strip size, reject missing EOI and trailing whole bytes. Legacy reversed LZW and FillOrder2 with LZW explicitly deferred; Predictor1 only. 26th CTest: 14 exact streams with width boundaries, full dictionary and reset, malformed/truncated tests. Linux LZW34 color +128 alpha/planar analytical, libtiff128 scanlines/8 opaque raster, 17 malformed, 8 independently libtiff-encoded 4097x7 random/repeated RGB/gray images to exercise width changes and resets. Previous None/PackBits gates remain mandatory. No production dependencies. CI pending; next P2.4b.3 DEFLATE/Predictor (including LZW Predictor2), then tiles, BigTIFF, JPEG compression, GUI/read-only, final qualification. CMYK and other outstanding layouts unchanged. No TIFF GUI yet.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no external production codec. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.
