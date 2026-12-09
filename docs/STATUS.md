# Текущее состояние проекта

**2026-12-09 — P2.2d.1 Final PNG/APNG Qualification, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.2c.3a, run 48338843057](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48338843057) SUCCESS, source bc5a40b324b883e1df0f5c08cf76b2088df6331ad1eff0b05fd77fbe857b5aee. Windows/Linux 20/20; About native dialog fields/icon/read-only text PASS, menu3/3 commands6/6 toolbar7/7 English tips8/8. APNG playback real timer, finite loops, stale ID rejection, rotation, navigation, fullscreen/slideshow PASS; normal and ACL snapshot8/8, ACL12/12 ADS3/3. Independent rational canvas216/216, prior PNG/JPEG/graphics gates and AMD64 PASS. EXE769536 bytes (751.5 KiB), [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48338843057/artifacts/16301208158), [APNG ACL](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48338843057/artifacts/16302109648).

## Release

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) published successfully via run 48297251962. Main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87, production-only source; published EXE 721408 bytes, baseline JPEG/BMP only. Do not automatically merge development or modify release. Private artwork distribution only pending rights check.

## Current work

P2.2d.1 final PNG/APNG qualification. No codec algorithm changes. Linux mandatory Python stdlib/zlib large PNG oracle: 4033x3025 RGB8, 1921x1081 RGBA16, 1025x769 Adam7 RGBA8, all pixels SHA256 compared independently, timing diagnostic includes process and IO. Two stored APNGs encoded and decoded locally using Pillow12.3.0, source SHA256 and complete 2-cycle canvas SHA256 pinned, SOURCE and mixed disposal, included/separate poster, 16 full canvas checks; existing rational OVER oracle remains mandatory. Seven valid-CRC invalid/oversize PNG tests. Windows APNG fixture adds 05.APNG and measures all six actual timer deliveries for three finite loops, nominal792ms; generous 730–4000ms acceptance, elapsed logged, snapshots/ACL repeated. About stage label updated; version unchanged. CI pending. Next P2.3 native GIF after PASS. 64MiB individual PNG buffers, APNG 128MiB retained/4096 frames, BGRA8 reduction and relative Win32 timers remain; no high precision timing guarantee or third-party comparison of arbitrary alpha OVER. Old OS/interactive About appearance/real camera corpus/ICC deferred. Main/release unchanged.

## Persistent constraints

C++23 native x64 AMD64, single EXE, static CRT, Win32/GDI display, no runtime external codec/WIC/GDI+/MFC. File/View/About and seven controls, English tooltips, strict read-only. Independent codec implementations, no JPEGSnoop source copying. Generated Microsoft artwork not committed; no public release before rights review. CLI commands one line. User static PNG GUI/read-only qualified. Static PNG and APNG GUI qualified; final corpus/timing CI pending. P1 qualified automatically; actual old OS launch, visible desktop parity and per-monitor DPI pending.
