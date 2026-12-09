# Текущее состояние проекта

**2026-12-09 — P2.4a.2b TIFF Alpha & Planar Configuration, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4a.2a run 48356621901](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48356621901) SUCCESS, source 6a6a7f4837d8c2fcc7ad7722b1a85ee21af861f092f30db0ecef635146e79c30. Windows/Linux 24/24; baseline TIFF37/37, extended52/52, WIC6/6 exact, 25 malformed and 496 truncated rejected. All mandatory prior gates PASS, optional Pillow JPEG SKIP. EXE783360 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48356621901/artifacts/16310597176), [color oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48356621901/artifacts/16310332058), [WIC oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48356621901/artifacts/16309578093).

## Current work

P2.4a.2b adds chunky/planar strip indexing, grayscale and RGB unsigned 8/16-bit associated/unassociated alpha, unpremultiplication in source precision then rounded BGRA8, zero-alpha associated black, preserves hidden straight color, rejects premultiplied samples above alpha. Associated WhiteIsZero, palette alpha, unspecified extras and packed alpha deferred; straight WhiteIsZero supported. All plane bounds/counts validated before output allocation; total strip limit retained. New mandatory Linux analytical oracle128 exact, libtiff128 scanline comparisons at original precision and 8 opaque RGB8 raster comparisons, 10 malformed rejects. libtiff is test-only, must be installed on runner; no silent skip. Existing WIC6 and analytical89 remain mandatory; no full external straight-alpha raster parity claim. CI pending; after PASS P2.4b.1 PackBits, then LZW/DEFLATE, tiles, BigTIFF, JPEG compression, GUI/read-only. CMYK and further color layouts remain open. First IFD, orientation1, input/output256MiB unchanged. No TIFF GUI yet.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no WIC/GDI+/external codec in production. File/View/About, seven controls, English tooltips, strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.
