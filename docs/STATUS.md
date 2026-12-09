# Текущее состояние проекта

**2026-12-09 — P2.3c.1 Final GIF Qualification, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.3b.1a run 48351040071](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48351040071) SUCCESS, source 5f9683b78ab203ba781f70282f881c332da1f3368367935e6e79ad629d18af4b. Windows/Linux 22/22, static GIF2/2, animated24/24 exact. Windows GIF GUI infinite, finite, once, static, rotation, fullscreen, failed load, stale timer, slideshow and mixed GIF/BMP/APNG PASS. Real finite timers 12/12 events both; nominal720ms, actual797/828ms. Read-only11/11 entries each, ACL6+6 requests and ADS3/3 unchanged. Optional Pillow JPEG SKIP; prior mandatory gates PASS. EXE783360 bytes (765 KiB), [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48351040071/artifacts/16307522447), [GIF read-only](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48351040071/artifacts/16307113202), [GIF ACL](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48351040071/artifacts/16308723446).

## Current work

P2.3c.1 adds 23rd CTest for 5000 infinite cycles/20000 analytically exact canvases. Mandatory Linux independent literal GIF encoder 16 palette/interlace cases plus 2048x1536 case, 14 malformed/limit cases, 4096-frame positive boundary, stress process peak RSS gate <128 MiB. Windows GUI real 40 timer events for 10 infinite cycles, binary alpha render exact against normal/fullscreen backgrounds, existing snapshot and ACL gates. No production codec or timer policy change. Long timer drift diagnostic, not a precision guarantee; peak RSS is not GUI memory or proof of no leaks. Existing pinned independent Pillow oracles remain mandatory. CI pending; after PASS close qualified GIF scope then P2.4 TIFF. Unsupported plain text, pixel aspect ratio not applied, 64MiB input/canvas, 128MiB retained rectangles, 4096 frames; no claim of universal GIF compatibility.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no WIC/GDI+/external codec in production. File/View/About, seven controls, English tooltips, strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.
