# Текущее состояние проекта

**2026-12-09 — P2.2a.1 Native PNG Color & Bit Depth, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.1d.3a, run 48317575233](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48317575233) SUCCESS, source 41291d3256775c11199b706ee7bbff5f014153108f7daf41098fa54ebd541b1d. P2.1 JPEG closed in qualified scope: Windows/Linux 16/16; 8/8 generated full-image auto/scalar exact both, 4/4 large baseline/progressive pairs exact, Windows independent/exported corpus 43/43 auto/scalar exact plus WIC large4/4 (max error3). 4033x3025 baseline synthetic Windows 551.58 -> 302.005 ms, Linux405.514 ->227.506 ms; WIC large 446.437 ->272.148 ms Windows. Timings exclude IO/render. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48317575233/artifacts/16292236663), [report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48317575233/artifacts/16293975710). AMD64 confirmed. Physical old CPU/OS, camera corpus, 12-bit JPEG, wide DQT SOF2, ICC remain open; interpolation optimization deferred P5.

## Release

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) published successfully via run 48297251962. Main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87, production-only source; published EXE 721408 bytes, baseline JPEG/BMP only. Do not automatically merge development or modify release. Private artwork distribution only pending rights check.

## Current work

P2.2a.1 extends native PNG decoder to all 15 legal noninterlaced color/depth combinations: grayscale 1/2/4/8/16, RGB8/16, indexed1/2/4/8, gray-alpha8/16, RGBA8/16. Packed MSB-first samples, big-endian 16-bit samples scaled to BGRA8 with nearest integer, source-depth tRNS, palette alpha/default opacity, strict PLTE/tRNS order/size and index checks. Filters use byte-rounded pixel stride. Existing 64MiB per-buffer limit remains (not a combined peak guarantee); no user dispatch yet. 17th CTest 26 analytical combinations including transparency, malformed and prefix rejects. Mandatory Linux independent stdlib zlib PNG fixture encoder verifies 26 files, all five filters, odd packed rows and split IDAT, exact expected BGRA. Original graphic WIC119/119 regression retained. CI pending. Next P2.2a.2 Adam7 and independent decoder qualification, then P2.2b PNG GUI/Read-Only and P2.2c APNG. No ICC/gamma transforms or HDR preservation yet; APNG still rejected.

## Persistent constraints

C++23 native x64 AMD64, single EXE, static CRT, Win32/GDI display, no runtime external codec/WIC/GDI+/MFC. File/View and seven controls, English tooltips, strict read-only. Independent codec implementations, no JPEGSnoop source copying. Generated Microsoft artwork not committed; no public release before rights review. CLI commands one line. No user PNG support yet (internal native PNG exists). P1 qualified automatically; actual old OS launch, visible desktop parity and per-monitor DPI pending.
