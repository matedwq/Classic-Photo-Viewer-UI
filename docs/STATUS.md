# Текущее состояние проекта

**2026-12-09 — P2.2b.1 Static PNG GUI Integration & Read-Only, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.2a.2, run 48332000308](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48332000308) SUCCESS, source bef4d8eed1b80af9cf7d32d5046e3104d64f536504c8bddecb57fec1f2548f89. Windows/Linux 17/17; native Adam7 156/156, noninterlaced26/26, 11569 invalid/truncated rejected, independent Linux zlib52/52 and Windows WIC52/52 PASS. Original graphic WIC119/119 exact, JPEG and read-only/ACL/ADS regressions PASS, PE AMD64 confirmed. EXE741376 bytes (724 KiB), [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48332000308/artifacts/16300151402), [WIC](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48332000308/artifacts/16299122529).

## Release

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) published successfully via run 48297251962. Main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87, production-only source; published EXE 721408 bytes, baseline JPEG/BMP only. Do not automatically merge development or modify release. Private artwork distribution only pending rights check.

## Current work

P2.2b.1: PNG signature dispatch, .png case-insensitive navigation/open dialog, common read-only file input/CLI/drop path. Generalize existing alpha compositing from graphic preview to all loaded translucent images; detect alpha once per load, composite temporary display buffer over existing light background or black in fullscreen, leave straight BGRA source unchanged, rotations preserve alpha. No new menu controls or dependencies. 52 signature-dispatch checks for both interlace modes. Separate Windows PNG mixed fixture (RGBA8 noninterlaced, corrupt PNG, uppercase indexed Adam7 with tRNS, BMP, JPEG), operation/actual-size GDI alpha painting on light/black backgrounds, navigation/slideshow and read-only/ACL/ADS snapshots. CI pending. APNG still rejected, static PNG 64MiB per-buffer limit, BGRA8, no ICC/gamma/HDR. Alpha compositing allocates a temporary image-sized buffer only for translucent images. Interactive file dialog/drop/old OS and camera corpus not independently exercised yet. Next APNG core after static qualification.

## Persistent constraints

C++23 native x64 AMD64, single EXE, static CRT, Win32/GDI display, no runtime external codec/WIC/GDI+/MFC. File/View and seven controls, English tooltips, strict read-only. Independent codec implementations, no JPEGSnoop source copying. Generated Microsoft artwork not committed; no public release before rights review. CLI commands one line. User static PNG enabled in development, pending GUI CI; APNG not yet supported. P1 qualified automatically; actual old OS launch, visible desktop parity and per-monitor DPI pending.
