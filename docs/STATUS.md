# Текущее состояние проекта

**2026-12-09 — P2.1c.3b Independent CMYK/YCCK and GUI Qualification, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.1c.3a, run 48305093327](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48305093327) SUCCESS, source baabf66e58c64dc4f6967de5f36b1fd607ca0cc1a0db2f604c49d9c7e64b99f4. Windows/Linux 12/12, CMYK/YCCK 40/40 analytical, 459 malformed rejected, existing WIC/UI/Read-Only/ACL/ADS and AMD64 PE32+ PASS. EXE 734208 bytes (717 KiB), [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48305093327/artifacts/16285461383).

## Release

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) published successfully via run 48297251962. Main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87, production-only source; published EXE 721408 bytes, baseline JPEG/BMP only. Do not automatically merge development or modify release. Private artwork distribution only pending rights check.

## Current work

P2.1c.3b: mandatory portable independent RGB reference for two locally generated libjpeg JPEGs (13x9 Adobe CMYK SOF0, 19x15 Adobe YCCK SOF2 2x2 Y/K, restart interval 2); textured AC, odd sizes. Local Pillow 12.3.0 generated expected RGB, embedded zlib-compressed reference with FNV checks for JPEG/reference, fixed max/mean channel gates 4/1 and 8/2. Generator retained test-only. Both platforms run 13th CTest; no external runtime or runner dependency. Separate mixed CMYK/YCCK GUI read-only and ACL/ADS snapshots. CI pending, production decoder unchanged. Independent non-Adobe CMYK oracle and broad photo corpus remain open; ICC P6. Next P2.1d.1 AVX2 IDCT after PASS.

## Persistent constraints

C++23 native x64 AMD64, single EXE, static CRT, Win32/GDI display, no runtime external codec/WIC/GDI+/MFC. File/View and seven controls, English tooltips, strict read-only. Independent codec implementations, no JPEGSnoop source copying. Generated Microsoft artwork not committed; no public release before rights review. CLI commands one line. No user PNG support yet (internal native PNG exists). P1 qualified automatically; actual old OS launch, visible desktop parity and per-monitor DPI pending.
