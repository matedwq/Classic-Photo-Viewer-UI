# Текущее состояние проекта

**2026-12-09 — P2.4a.1 Native Classic TIFF Baseline, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.3c.1 run 48352718226](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48352718226) SUCCESS, source dba9de78a06e95041a0c915490b4deff1ee4396740547e58f3d8297ec1c76d7c. Windows/Linux 23/23; GIF17/17 independent static, 24/24 animated, 14 invalid, 4096 frame limit; 5000 cycles/20000 exact canvases, Linux stress RSS17152KiB, elapsed84–85ms. Windows 40/40 real timer events twice, nominal2400ms actual2797/2796ms (+16.5%); finite12/12 twice, 828/797ms. Alpha normal/fullscreen, read-only11/11, ACL6+6, ADS3/3 PASS. Prior mandatory gates PASS, optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48352718226/artifacts/16308970944), [GIF final report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48352718226/artifacts/16306759852). GIF qualified within scope; relative timer drift deferred to P6; plain text and pixel aspect ratio unsupported, not universal GIF support.

## Current work

P2.4a.1 independent classic TIFF II/MM, bounded first IFD, SHORT/LONG inline and external arrays, uncompressed chunky strips, 8-bit grayscale WhiteIsZero/BlackIsZero and RGB to opaque top-down BGRA. First IFD only, orientation1, 256MiB input/output limits, 4096 IFD entries, 1048576 strips. No GUI dispatch yet. 24th CTest with analytical gray cases/truncations; mandatory Linux independent struct-based TIFF generator 37 exact including 1024x768 and 18 malformed/unsupported cases. This is an analytical oracle, not external decoder parity. CI pending. Next P2.4a.2 independent WIC/libtiff and baseline extensions (palette, packed samples, 16-bit, alpha/planar as appropriate); then PackBits/LZW/DEFLATE, tiles, BigTIFF, JPEG compression, GUI/read-only, multipage model per plan. Scope will be subdivided by actual tests; no unsupported format claims.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no WIC/GDI+/external codec in production. File/View/About, seven controls, English tooltips, strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.
