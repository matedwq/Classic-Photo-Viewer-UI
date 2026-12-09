# Текущее состояние проекта

**2026-12-09 — P2.3b.1 GIF GUI Playback / Strict Read-Only, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.3a.2b run 48348979686](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48348979686) SUCCESS, source d51e92c20fa319b1960cbef073f5a2b522b46f0297a66ec7cd4e4e0b86326a38. Windows/Linux CTest22/22 each, GIF LZW9/9, rectangles2/2, 116 rejects, independent static2/2, animated3/3 files and 24/24 exact canvases. Original Pillow delta checks PASS: 18 pixels per opaque fixture across two cycles, zero in infinite transparent fixture, precise spec-policy global background. All mandatory previous gates including APNG GUI/ACL, WIC and AMD64 PASS; optional Pillow JPEG SKIP. EXE769536 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48348979686/artifacts/16306777443), [GIF canvas oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48348979686/artifacts/16306617466).

## Current work

P2.3b.1 integrates native GIF87a/89a into signature-based GUI load, File/Open, folder navigation and existing timer lifecycle via a variant of APNG/GIF playback. Single frame has no timer; infinite/finite/once follow qualified GIF model. No new decoder, runtime dependencies or UI layout changes. Portable dispatch regression and Windows real WM_TIMER, rotation, corrupt-load preservation, mixed GIF/BMP/APNG navigation, stale timer, slideshow, read-only and ACL/ADS snapshots are mandatory. Reuse immutable independent GIF fixtures with SHA256 checks. CI pending; no claim of GUI PASS until logs. Next P2.3c final GIF qualification after PASS, then P2.4 TIFF according to plan.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no WIC/GDI+/external codec in production. File/View/About, seven controls, English tooltips, strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.


P2.3b.1 run 48350885534 rejected before jobs (duplicate artifact YAML key); P2.3b.1a fixes workflow only, no codec or UI change. Qualification pending.
