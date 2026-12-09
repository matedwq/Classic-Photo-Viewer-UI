# Текущее состояние проекта

**2026-12-09 — P2.1c.3a Native CMYK/YCCK core, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.1c.2b, run 48303223082](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48303223082) SUCCESS, source 9f67845da7d64a6fe758b650841af8ab500e0ae9b8a0bc1e90483452adecc90a. Windows/Linux 11/11; SOF1 12/12 equivalent BGRA, 6/6 analytical, 206 rejects, WIC extended 3/3, mixed multiscan/SOF1 read-only and ACL/ADS PASS, PE AMD64 PASS. EXE 732160 bytes (715 KiB), [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48303223082/artifacts/16284722082). Previous gates PASS. Optional Linux oracle and manual visual/legacy OS pending.

## Release

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) published successfully via run 48297251962. Main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87, production-only source; published EXE 721408 bytes, baseline JPEG/BMP only. Do not automatically merge development or modify release. Private artwork distribution only pending rights check.

## Current work

P2.1c.3a expands component arrays to four; Adobe APP14 transform 0 inverted CMYK and transform 2 YCCK, named non-Adobe CMYK with conventional polarity. Reject ambiguous non-Adobe identifiers/unsupported transforms. Existing sequential/progressive geometry and memory budgets reused. 40 analytical constant-plane cases across single/multiple scans and progressive modes; malformed prefix/transform cases. Export eight Adobe fixtures for subsequent independent comparison. CI pending. No independent four-component color oracle or CMYK-specific GUI ACL gate yet; next P2.1c.3b independent qualification before SIMD. ICC color management deferred P6; 12-bit JPEG and wide DQT SOF2 not supported.

## Persistent constraints

C++23 native x64 AMD64, single EXE, static CRT, Win32/GDI display, no runtime external codec/WIC/GDI+/MFC. File/View and seven controls, English tooltips, strict read-only. Independent codec implementations, no JPEGSnoop source copying. Generated Microsoft artwork not committed; no public release before rights review. CLI commands one line. No user PNG support yet (internal native PNG exists). P1 qualified automatically; actual old OS launch, visible desktop parity and per-monitor DPI pending.
