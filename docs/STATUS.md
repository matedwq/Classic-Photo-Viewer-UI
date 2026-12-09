# Текущее состояние проекта

**2026-12-09 — P2.3a.2b GIF Background Disposal Correction, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.3a.1, run 48342046300](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48342046300) SUCCESS, source 0fdf0e98857af71661c4a8547eccf7993610974092892c17949269678aa6fe83. Windows/Linux 21/21; LZW9/9, rectangles2/2, 116 malformed/truncated rejected; independent Pillow static GIF2/2 exact. All earlier JPEG/PNG/APNG, About, ACL, graphics and AMD64 gates PASS. EXE769536 bytes (751.5 KiB), [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48342046300/artifacts/16303828284), [oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48342046300/artifacts/16302588649).

## Release

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) published successfully via run 48297251962. Main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87, production-only source; published EXE 721408 bytes, baseline JPEG/BMP only. Do not automatically merge development or modify release. Private artwork distribution only pending rights check.

## Current work

P2.3a.2 run [48346967930](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48346967930) FAILED independent animated GIF oracle; both CTest22/22 PASS, Windows job PASS, Linux static GIF oracle2/2 PASS. Last fully qualified checkpoint remains P2.3a.1. Downloaded failed artifact 16305519053 and compared locally with Pillow12.3.0: finite first three canvases exact, fourth 9 pixels transparent vs Pillow opaque black (18 differences over two cycles). Locally decoded each raw rectangle independently with Pillow12.3.0, composed via logical-screen background and binary alpha; old policy reproduced complete failed BGRA byte-for-byte. GIF89a section18 background index refers to GLOBAL color table; section23 disposal2 restores background, transparent source pixels do not modify destination. https://giflib.sourceforge.net/gifstandard/GIF89a.html . For finite/once opaque screen global background RGB20,190,80; Pillow whole-GIF black differs from specified screen background in exactly nine coordinates in frame4, repeated twice. Independent spec-policy hashes computed locally for all 3 original unchanged GIFs; infinite transparent case exact original Pillow hash. P2.3a.2b corrects clear color to initial screen policy (later transparent delta must not clear opaque screen), explicit analytical regression, mandatory exact independently derived 24 canvas hash checks and original Pillow hashes with precisely documented 18-pixel delta in each opaque fixture; no tolerance. Optional reproduction tool uses Pillow12.3.0 only, not native output. New CI pending, no GUI integration until PASS. GIF loop absent once, zero infinite, N extra repeats, single frame static, delay 0/1cs=100ms, user-input ignored. Transparent initial screen policy retained. Limits unchanged. Next P2.3b GUI/read-only. Main/release unchanged.

## Persistent constraints

C++23 native x64 AMD64, single EXE, static CRT, Win32/GDI display, no runtime external codec/WIC/GDI+/MFC. File/View/About and seven controls, English tooltips, strict read-only. Independent codec implementations, no JPEGSnoop source copying. Generated Microsoft artwork not committed; no public release before rights review. CLI commands one line. User static PNG GUI/read-only qualified. Static PNG and APNG final qualification PASS. GIF LZW/rectangle core qualified; composition/playback model in CI, no GUI dispatch yet. P1 qualified automatically; actual old OS launch, visible desktop parity and per-monitor DPI pending.
