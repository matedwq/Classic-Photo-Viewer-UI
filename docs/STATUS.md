# Текущее состояние проекта

**2026-12-09 — P2.1c.2a Sequential Multiscan SOF0, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.1c.1b, run 48300578446](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48300578446) SUCCESS, source bd1afdc5fa25360123750defc8c4115dc0f864a6b40598f7096fb9560a64db2c. Windows/Linux 9/9; SOF2 paired BGRA 4/4, 2573 malformed/truncated rejected; WIC progressive 4/4 (max channel error 3, maximum mean 0.200206), baseline WIC 12/12, zlib24/24, BMP/Baseline/Progressive read-only and ACL/ADS PASS; PE AMD64/PE32+ PASS. Pillow and optional larger system libjpeg corpus SKIP (unavailable). EXE 731136 bytes (714 KiB), ZIP 569758 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48300578446/artifacts/16282393724). Original interactive reference Session 0 SKIP.

## Release

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) published successfully via run 48297251962. Main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87, production-only source; published EXE 721408 bytes, baseline JPEG/BMP only. Do not automatically merge development or modify release. Private artwork distribution only pending rights check.

## Current work

P2.1c.2a: native SOF0 sequential multiscan, accepts component subset per SOS, separates noninterleaved block geometry from interleaved MCU geometry, resets DC predictors/RST sequence per scan, permits intervening DQT/DHT/DRI, tracks completed components and rejects duplicates/missing components before final render at EOI. Combined output+sample planes 256 MiB, no coefficient storage for sequential. Three independently generated libjpeg pairs (444 three scans; 422 reverse order + restart; 420 two scans including grouped components + restart), local independent Pillow exact pair equality, verified FNV/length; malformed/truncated cases and mandatory independent WIC pair/absolute error checks. No additional runtime dependency. CI pending. SOF1, 16-bit quantization, CMYK/YCCK, larger progressive matrix, actual camera corpus and multiscan-specific GUI/ACL remain open. Next P2.1c.2 follow-up as needed, then P2.1c.3.

## Persistent constraints

C++23 native x64 AMD64, single EXE, static CRT, Win32/GDI display, no runtime external codec/WIC/GDI+/MFC. File/View and seven controls, English tooltips, strict read-only. Independent codec implementations, no JPEGSnoop source copying. Generated Microsoft artwork not committed; no public release before rights review. CLI commands one line. No user PNG support yet (internal native PNG exists). P1 qualified automatically; actual old OS launch, visible desktop parity and per-monitor DPI pending.
