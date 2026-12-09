# Текущее состояние проекта

**2026-12-09 — P2.2c.1 Native APNG Frame Decoder, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.2b.1, run 48333650034](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48333650034) SUCCESS, source 6bf173deeadcda515345cf1ef1adc2e9da2b1aa609cafb4946c4ae863935a8b3. Windows/Linux 17/17, PNG dispatch52/52, Adam7 156/156, WIC/zlib52/52 each. PNG light/black actual-size alpha painting and source BGRA preservation PASS, mixed PNG/BMP/JPEG navigation/slideshow PASS, normal and denied ACL snapshots9/9 each, ACL12/12 and ADS3/3. Prior graphics/JPEG gates and AMD64 PE32+ PASS. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48333650034/artifacts/16298987983). [PNG ACL](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48333650034/artifacts/16298464124).

## Release

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) published successfully via run 48297251962. Main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87, production-only source; published EXE 721408 bytes, baseline JPEG/BMP only. Do not automatically merge development or modify release. Private artwork distribution only pending rights check.

## Current work

P2.2c.1 native APNG frame decoder src/apng.hpp/.cpp: strict CRC/chunk/sequence/control validation, default image included or separate poster, IDAT/fdAT streams, frame rectangles, play count, rational delays (zero denominator=100), dispose/blend enums (first PREVIOUS normalized to BACKGROUND). Reuses qualified static PNG decoder via bounded synthetic PNG per rectangle in memory, including palette/tRNS/Adam7. Limits: input/per-frame buffers64MiB, max4096 frames, cumulative retained decoded rectangles/poster128MiB (not total peak memory). 18th CTest, eight analytical combinations (poster/default frame, RGBA/indexed, Adam7/noninterlaced), malformed structure and prefix tests. Static dispatcher still rejects APNG until composition/playback qualification. No independent APNG decoder oracle yet. CI pending. Next P2.2c.2 composition SOURCE/OVER and disposal, independent oracle; P2.2c.3 GUI animation/timing, then final PNG/APNG qualification. Interactive dialog/drop and legacy OS launch remain pending. Main/release unchanged.

## Persistent constraints

C++23 native x64 AMD64, single EXE, static CRT, Win32/GDI display, no runtime external codec/WIC/GDI+/MFC. File/View and seven controls, English tooltips, strict read-only. Independent codec implementations, no JPEGSnoop source copying. Generated Microsoft artwork not committed; no public release before rights review. CLI commands one line. User static PNG GUI/read-only qualified. APNG rectangle decoder under qualification, not yet enabled in GUI. P1 qualified automatically; actual old OS launch, visible desktop parity and per-monitor DPI pending.
