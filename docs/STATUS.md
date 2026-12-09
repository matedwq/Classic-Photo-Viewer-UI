# Текущее состояние проекта

**2026-12-09 — P2.2c.3a APNG GUI Playback & About, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.2c.2, run 48336588018](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48336588018) SUCCESS, source fbb3ada9b9e27f91a134642436ed1720f41a89dfe938d9e4eb65b7a7558a933f. Windows/Linux 19/19; APNG rectangles8/8, 2789 rejects, canvas disposal/blend and 9 invalid cases PASS; mandatory independent rational/zlib oracle12/12 files, 216/216 complete canvases exact. Static PNG WIC52/52, graphics119/119 and previous JPEG/ACL gates PASS, AMD64 verified. EXE741376 bytes (724 KiB), [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48336588018/artifacts/16302296707), [oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48336588018/artifacts/16302060723).

## Release

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) published successfully via run 48297251962. Main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87, production-only source; published EXE 721408 bytes, baseline JPEG/BMP only. Do not automatically merge development or modify release. Private artwork distribution only pending rights check.

## Current work

P2.2c.3a: user-approved third top menu About after File/View. Native modal Win32 dialog, Segoe UI, original icon, generated CMake version 0.0.1.0, P2.2c.3a development label, Author matedwq, full MIT license read-only, explicit artwork exclusion. Seven toolbar controls unchanged. Automated About dialog field/style/icon and menu contract 3/3 + 6/6. APNG playback controller with rational delay rounded up and 10ms minimum, finite/infinite repeats and final frame retention. GUI content sniff, .apng extension, separate timer using shared unique generation IDs, starts first animation frame (not poster), transactional initial load, cancels on navigation/destroy, retains rotation across frames. Per-frame relative timer (no catch-up or precise wall-clock guarantee). 20th CTest portable playback; separate Windows APNG real WM_TIMER, stale IDs, loop/rotation, fullscreen/slideshow and read-only/ACL/ADS qualification. CI pending. Temporary full display copy remains; no independent third-party APNG decoder, long-run timing/drift or interactive desktop visual qualification yet. Next P2.2d final qualification after PASS. Main/release unchanged.

## Persistent constraints

C++23 native x64 AMD64, single EXE, static CRT, Win32/GDI display, no runtime external codec/WIC/GDI+/MFC. File/View/About and seven controls, English tooltips, strict read-only. Independent codec implementations, no JPEGSnoop source copying. Generated Microsoft artwork not committed; no public release before rights review. CLI commands one line. User static PNG GUI/read-only qualified. APNG frame/compose qualified, GUI playback in CI. P1 qualified automatically; actual old OS launch, visible desktop parity and per-monitor DPI pending.
