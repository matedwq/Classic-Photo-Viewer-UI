# Текущее состояние проекта

**2026-12-09 — P2.2a.2 Native PNG Adam7 & Independent Qualification, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.2a.1, run 48330094155](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48330094155) SUCCESS, source 9f35d1a59f62ccb3080b0710baf63bb21f0ad65f872a1e501450fab2913256f4. Windows/Linux 17/17; native PNG26/26 exact, 5723 malformed/truncated rejected, independent Linux Python/zlib26/26 exact. Original WIC graphics119/119 exact, 2219888 channels, JPEG full parity and existing read-only/ACL/ADS gates PASS, AMD64 PE32+ PASS. EXE740352 bytes (723 KiB), [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48330094155/artifacts/16299350633). [PNG oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48330094155/artifacts/16296804396).

## Release

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) published successfully via run 48297251962. Main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87, production-only source; published EXE 721408 bytes, baseline JPEG/BMP only. Do not automatically merge development or modify release. Private artwork distribution only pending rights check.

## Current work

P2.2a.2: Adam7 all legal static PNG colors/depths. Seven pass geometry with empty pass skip, exact cumulative filtered byte count bounded by 64MiB, per-pass independent previous rows and packed sample scatter into BGRA8. Existing noninterlaced path uses one pass. Native analytical 26 noninterlaced +156 Adam7 comparisons (six dimensions including 1x1,1x9,9x1,2x3,17x19), malformed pass size/filter/palette and prefix checks. Independent Linux stdlib zlib fixture matrix 52 (26 pairs) all filters. Mandatory Windows WIC independent decoder of 52 native-generated fixtures; visible channels and alpha exact for <=8-bit, max1 for 16-bit rounding; RGB hidden at alpha0 diagnostic only, exact native analytical gate preserved. Existing original graphics WIC119/119 unchanged. CI pending. 64MiB per-buffer limit remains, no user dispatch yet. Next P2.2b GUI/Read-Only, then APNG. ICC/gamma/HDR and real camera corpus deferred.

## Persistent constraints

C++23 native x64 AMD64, single EXE, static CRT, Win32/GDI display, no runtime external codec/WIC/GDI+/MFC. File/View and seven controls, English tooltips, strict read-only. Independent codec implementations, no JPEGSnoop source copying. Generated Microsoft artwork not committed; no public release before rights review. CLI commands one line. No user PNG support yet (internal native PNG exists). P1 qualified automatically; actual old OS launch, visible desktop parity and per-monitor DPI pending.
