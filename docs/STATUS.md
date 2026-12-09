# Текущее состояние проекта

**2026-12-09 — P2.4a.2a Extended TIFF Color / Independent Baseline WIC, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4a.1 run 48354632617](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48354632617) SUCCESS, source fa60d256b2c5189629a9126f882cd892dafb492e83151ba5bdb522e9d5dd6e88. Windows/Linux 24/24; grayscale4/4, 496 truncated rejected; analytical TIFF37/37, invalid18/18; all prior mandatory gates PASS, optional Pillow JPEG SKIP. EXE783360 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48354632617/artifacts/16309191997), [TIFF oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48354632617/artifacts/16309982543). GIF remains qualified with timing precision deferred P6.

## Current work

P2.4a.2a extends classic TIFF chunky strips: unsigned grayscale 1/2/4/8/16-bit, RGB 8/16 per sample, palette 1/2/4/8-bit with 16-bit ColorMap, row-aligned packed samples, FillOrder1/2 for packed depths, default BitsPerSample1, rounded BGRA8. 16-bit precision retained only during decode, not HDR presentation. Original baseline oracle remains mandatory. New independent analytical encoder 52 exact and 7 invalid; mandatory Windows WIC6/6 exact on baseline 8-bit grayscale/RGB II/MM (not external parity for all extended color yet). CI pending. Next P2.4a.2b alpha and planar strips plus broader external oracle; then PackBits/LZW/DEFLATE, tiles, BigTIFF, JPEG compression, GUI/read-only. First IFD, orientation1, input/output256MiB, strip and metadata limits unchanged. No TIFF GUI yet.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no WIC/GDI+/external codec in production. File/View/About, seven controls, English tooltips, strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.
