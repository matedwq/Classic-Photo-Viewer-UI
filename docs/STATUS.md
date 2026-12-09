# Текущее состояние проекта

**2026-12-09 — P2.2c.2 Native APNG Canvas Composition, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.2c.1, run 48335380933](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48335380933) SUCCESS, source 0d00afe9ab66c2278e490e21ec4858ba293d582ad2ee2d4de4d43086908b545f. Windows/Linux 18/18; APNG rectangle8/8 exact, 2789 invalid/truncated rejected; static PNG WIC/zlib52/52 each, Adam7 156/156, original graphics119/119, previous JPEG/read-only/ACL/ADS and AMD64 gates PASS. EXE741376 bytes (724 KiB), [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48335380933/artifacts/16298989141), [APNG fixtures](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48335380933/artifacts/16302050793). APNG not linked into viewer yet.

## Release

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) published successfully via run 48297251962. Main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87, production-only source; published EXE 721408 bytes, baseline JPEG/BMP only. Do not automatically merge development or modify release. Private artwork distribution only pending rights check.

## Current work

P2.2c.2: src/apng_canvas.hpp/.cpp stateful straight BGRA8 canvas, SOURCE copies all channels, OVER exact integer alpha weighting with nearest rounding, transparent OVER preserves destination, NONE/BACKGROUND/PREVIOUS disposal before next frame, rectangle-only backup for PREVIOUS, reset to transparent black on new play, separate poster never initializes canvas. Validate frame bounds and storage before changing state; 64MiB canvas cap, up to two temporary rectangle buffers during transition (not a total memory cap). 19th CTest native_apng_canvas analytical sequences and nine invalid cases. Mandatory Linux independent Python stdlib/zlib APNG encoder and rational arithmetic canvas oracle: 12 RGBA8 files, 9 frames each, both poster modes, finite/infinite play metadata, mixed blend/dispose, two reset cycles, 216 full canvases exact. This is independent mathematical qualification, not a third-party decoder comparison. Timing/GUI not yet enabled; 16-bit source samples reduced to BGRA8 before composition, ICC deferred. CI pending. Next P2.2c.3 playback/timing and GUI read-only after PASS. Main/release unchanged.

## Persistent constraints

C++23 native x64 AMD64, single EXE, static CRT, Win32/GDI display, no runtime external codec/WIC/GDI+/MFC. File/View and seven controls, English tooltips, strict read-only. Independent codec implementations, no JPEGSnoop source copying. Generated Microsoft artwork not committed; no public release before rights review. CLI commands one line. User static PNG GUI/read-only qualified. APNG rectangle decoder qualified, canvas composition under qualification, not yet enabled in GUI. P1 qualified automatically; actual old OS launch, visible desktop parity and per-monitor DPI pending.
